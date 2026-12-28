from hashlib import sha256
import json
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch

import numpy as np

sys.path.insert(0,str(Path(__file__).resolve().parent))
import tone_detail as tone


D, N = '01234567', '89abcdef'


def block(tag, bright):
    color = struct.pack('<HHI', 65535 if bright else 0, 0, 0)
    return (b'\xff'+bytes(7) if tag == b'DXT5' else b'')+color


def texture(tag=b'DXT1', lit=(0,)):
    result = struct.pack('<4sII4sI', b'HD01', 32, 32, tag, 3)
    for i, size in enumerate((8, 4, 2)):
        result += b''.join(block(tag, i in lit and x == y == 1)
                           for y in range(size) for x in range(size))
    return result


def bundle(path, diffuse, normal=None):
    sub = path/'gfx_r01'
    sub.mkdir(parents=True)
    files = {}
    for key, data in ((D,diffuse), (N,normal or texture(b'DXT5'))):
        files[key+'.tex'] = dict(bytes=len(data),source=sha256(key.encode()).hexdigest(),
                                 result=sha256(data).hexdigest())
        (sub/(key+'.tex')).write_bytes(data)
    (path/'pack.json').write_text(json.dumps(dict(schema=1,files=files)))
    (path/'materials.json').write_text(json.dumps(dict(pairs=[dict(diffuse=D,normal=N)])))


class Detail(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.old = Path(tmp.name)/'old'
        self.new = Path(tmp.name)/'new'

    def test_removed_block_and_zero_energy(self):
        bundle(self.old, texture())
        bundle(self.new, texture(lit=(1,)))
        with patch.object(tone,'decode',wraps=tone.decode) as decoder:
            result = tone.compare(self.old,self.new)
        # 2 images per changed level. Neither normal nor the color tail is decoded.
        self.assertEqual(decoder.call_count,4)
        self.assertEqual(result['changed_diffuse'],1)
        self.assertEqual(result['all']['levels'],2)
        self.assertEqual(result['all']['changed_pixels'],32)
        top = result['mip0']
        self.assertEqual(top['visible'],32*32)
        self.assertEqual(top['rgb_max'],255)
        self.assertAlmostEqual(top['rgb_mae'],255/64)
        self.assertAlmostEqual(top['visible_luma_shift'],-255/64)
        self.assertAlmostEqual(result['lower']['rgb_mae'],255/16)
        for grid, side in (('native',32),('block4',8)):
            self.assertEqual(top[grid]['edges'],2*side*(side-1))
            self.assertEqual(top[grid]['lost_projection'],1.)
            self.assertEqual(top[grid]['rms_ratio'],0.)
            self.assertIsNone(top[grid]['cosine'])
            self.assertIsNone(result['lower'][grid]['lost_projection'])
        json.dumps(result,allow_nan=False)

    def test_identity_checks_without_decode(self):
        bundle(self.old, texture())
        bundle(self.new, texture())
        with patch.object(tone,'decode',side_effect=AssertionError):
            result = tone.compare(self.old,self.new)
        self.assertEqual(result['checked_pairs'],1)
        self.assertEqual(result['items'],[])
        self.assertIsNone(result['all']['rgb_mae'])

    def test_edge_magnitude_orientation_and_strip_boundary(self):
        x = np.arange(60,dtype=np.float64).reshape(10,6)
        for factor in (.5, 1., 2., -1.):
            g = tone.Gradient()
            for chunk in (x[:5],x[5:]):
                g.add(chunk,chunk*factor,np.ones_like(chunk,bool))
            result = tone.spatial(g.values)
            self.assertEqual(result['edges'],10*5+9*6)
            self.assertAlmostEqual(result['rms_ratio'],abs(factor))
            self.assertAlmostEqual(result['cosine'],1 if factor > 0 else -1)
            self.assertAlmostEqual(result['lost_projection'],1-min(1.,max(0.,factor)))

    def test_strip_size_does_not_change_metrics(self):
        bundle(self.old, texture(b'DXT5'))
        bundle(self.new, texture(b'DXT5',lit=()))
        expected = tone.compare(self.old,self.new)['mip0']
        with patch.object(tone,'STRIP',4):
            actual = tone.compare(self.old,self.new)['mip0']
        for scale in ('native','block4'):
            self.assertEqual(actual[scale]['edges'],expected[scale]['edges'])
            self.assertAlmostEqual(actual[scale]['rms'][0],expected[scale]['rms'][0])

    def test_alpha_mask_and_bc3_bit_equality(self):
        for tag in (b'DXT1',b'DXT5'):
            before = block(tag,False)*16
            after = bytearray(before)
            if tag == b'DXT1':
                after[40:48] = struct.pack('<HHI',0,65535,0xffffffff)
            else:
                after[81] = 17  # unused endpoint, same decoded pixels
            with self.assertRaisesRegex(tone.Invalid,'alpha'):
                tone.measure(before,bytes(after),16,16,tag)

    def test_perimeter_is_bit_exact(self):
        changed = bytearray(texture())
        changed[20] ^= 1
        bundle(self.old, texture())
        bundle(self.new, bytes(changed))
        with self.assertRaisesRegex(tone.Invalid,'Outer BC'):
            tone.compare(self.old,self.new)

    def test_normal_cannot_change(self):
        bundle(self.old, texture())
        bundle(self.new, texture(),normal=texture(b'DXT5',lit=()))
        with self.assertRaisesRegex(tone.Invalid,'Normal map'):
            tone.compare(self.old,self.new)

    def test_manifest_and_map_integrity(self):
        bundle(self.old,texture())
        bundle(self.new,texture())
        path = self.new/'pack.json'
        original = path.read_text()
        for field in ('source','result','bytes'):
            data = json.loads(original)
            data['files'][D+'.tex'][field] = 22 if field == 'bytes' else '0'*64
            path.write_text(json.dumps(data))
            with self.assertRaises(tone.Invalid):
                tone.compare(self.old,self.new)
        path.write_text(original)
        (self.new/'materials.json').write_text(json.dumps(dict(pairs=[dict(diffuse=N,normal=D)])))
        with self.assertRaisesRegex(tone.Invalid,'assignment'):
            tone.compare(self.old,self.new)

    def test_invalid_layout(self):
        for data in (b'',bytes(20),struct.pack('<4sII4sI',b'HD01',32,16,b'DXT5',7)):
            with self.assertRaises(tone.Invalid):
                tone.layout(data)
        bundle(self.old,texture()+b'x')
        bundle(self.new,texture()+b'x')
        with self.assertRaisesRegex(tone.Invalid,'mip layout'):
            tone.compare(self.old,self.new)

    def test_cli_no_paths(self):
        bundle(self.old,texture())
        bundle(self.new,texture(lit=()))
        result = subprocess.run([sys.executable,'-I','-B',str(Path(tone.__file__)),self.old,self.new],
                                text=True,capture_output=True,check=True)
        self.assertNotIn(str(self.old.parent),result.stdout)
        self.assertEqual(json.loads(result.stdout)['items'][0]['diffuse'],D)


if __name__ == '__main__':
    unittest.main()
