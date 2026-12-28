"""CPU checks for selecting paired regressions and changing private mip variants."""
from copy import deepcopy
from hashlib import sha256
import json
from pathlib import Path
import struct
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parent))
import mix_matrix as matrix

A = dict(diffuse='1200000a', normal='3400000b', frames=1)
B = dict(diffuse='5600000c', normal='7800000d', frames=0)


def series(*deltas):
    return [dict(A, path=name, base=[10, 160, 14], trial=[10+delta, 170, 15])
            for name, delta in zip(('near', 'mid', 'mip'), deltas)]


def texture(tag=b'DXT1', w=16, h=8):
    header = struct.pack('<4sII4sI', b'HD01', w, h, tag, 3)
    stride = 8 if tag == b'DXT1' else 16
    levels = []
    for i in range(3):
        blocks = ((w+3)//4)*((h+3)//4)
        levels.append(bytes([40+i])*(blocks*stride))
        w, h = max(1, w//2), max(1, h//2)
    return header+levels[0], b''.join(levels[1:])


def flip(blob, position):
    data = bytearray(blob)
    data[position] ^= 1
    return bytes(data)


class Match(unittest.TestCase):
    def test_require_the_same_path_in_both_sweeps(self):
        self.assertEqual(matrix.select(A, series(1,0,-1), series(0,1,-1)), [])
        self.assertEqual(matrix.select(A, series(0,0,0), series(1,1,1)), [])
        self.assertEqual(matrix.select(A, series(2,-1,1), series(1,1,4)), ['near','mip'])
        self.assertEqual(matrix.select(A, series(1,1,1), series(1,1,1)), ['near','mid','mip'])

    def test_mismatch_and_duplicate_paths(self):
        left = series(1,1,1)
        for changes in (dict(diffuse=B['diffuse']), dict(normal=B['normal']), dict(path='near')):
            right = deepcopy(left)
            right[1].update(changes)
            with self.assertRaises(ValueError):
                matrix.select(A, left, right)
        with self.assertRaises(ValueError):
            matrix.select(B, left, left)
        with self.assertRaises(ValueError):
            matrix.select(A, left[:2], left[:2])


class Variants(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.pack = self.root/'pack'
        self.overlay = self.pack/'gfx_r01'
        self.alternate = self.root/'variant'
        self.overlay.mkdir(parents=True)
        self.alternate.mkdir()
        self.manifest = {}
        for pair in (A, B):
            for role, fmt in (('diffuse', b'DXT1'), ('normal', b'DXT5')):
                name = pair[role]+'.tex'
                top, tail = texture(fmt)
                for folder in (self.overlay, self.alternate):
                    (folder/name).write_bytes(top+tail)
                self.manifest[name] = dict(source=sha256(flip(top+tail,20)).hexdigest(),
                                           result=sha256(top+tail).hexdigest())
        self.name = A['normal']+'.tex'
        self.original = self.overlay/self.name
        self.other = self.alternate/self.name
        self.boundary = len(texture(b'DXT5')[0])

    def adjust(self, pairs=(A,)):
        return matrix.adjust(self.pack, self.alternate, pairs, self.manifest)

    def test_color_study_restricts_changes_to_color(self):
        alt = self.alternate/(A['diffuse']+'.tex')
        data = alt.read_bytes()
        alt.write_bytes(flip(data,24))
        with self.assertRaises(ValueError):
            self.adjust()
        def experiment():
            return matrix.adjust(self.pack,self.alternate,[A],self.manifest,color_study=True)
        self.assertEqual(experiment()[alt.name]['result'],sha256(alt.read_bytes()).hexdigest())
        alt.write_bytes(flip(data,12))
        with self.assertRaisesRegex(ValueError,'color header'):
            experiment()
        alt.write_bytes(flip(data,24))
        self.other.write_bytes(flip(self.other.read_bytes(),self.boundary))
        with self.assertRaisesRegex(ValueError,'Normal changed'):
            experiment()

    def test_top_level_including_final_partial_block(self):
        # Both top levels extend beyond a 65536-byte read.
        for fmt in (b'DXT1', b'DXT5'):
            top, tail = texture(fmt, 513, 255)
            self.original.write_bytes(top+tail)
            self.other.write_bytes(top+flip(tail, 0))
            matrix.full_level_equal(self.original, self.other)
            for pos in (0, 4, 12, 16, 20, 65556, len(top)-1):
                self.other.write_bytes(flip(top+tail, pos))
                with self.subTest(fmt=fmt, pos=pos), self.assertRaises(ValueError):
                    matrix.full_level_equal(self.original, self.other)
            self.other.write_bytes(top[:-1])
            with self.assertRaises(ValueError):
                matrix.full_level_equal(self.original, self.other)

    def test_header_validation_even_when_identical(self):
        for w, fmt, levels in ((0,b'DXT1',3), (8193,b'DXT1',3), (8,b'DXT3',3), (8,b'DXT5',1)):
            data = struct.pack('<4sII4sI', b'HD01', w, 8, fmt, levels)+bytes(65536)
            self.original.write_bytes(data)
            self.other.write_bytes(data)
            with self.assertRaises(ValueError):
                matrix.full_level_equal(self.original, self.other)

    def test_adjust_one_map_preserves_source_and_other_maps(self):
        before = deepcopy(self.manifest)
        data = flip(self.original.read_bytes(), self.boundary)
        self.other.write_bytes(data)
        adjusted = self.adjust()
        expected = deepcopy(before)
        expected[self.name]['result'] = sha256(data).hexdigest()
        self.assertEqual(adjusted, expected)
        self.assertEqual(self.manifest, before)
        self.assertEqual(self.other.read_bytes(), data)

    def test_identical_rejected_per_pair(self):
        with self.assertRaises(ValueError):
            self.adjust()
        self.other.write_bytes(flip(self.original.read_bytes(), self.boundary))
        with self.assertRaises(ValueError):
            self.adjust([A, B])

    def test_substituted_overlay_or_bad_variant(self):
        data = self.original.read_bytes()
        for bad in (flip(data, 20), flip(data,self.boundary-1), data+b'X', data[:-1]):
            self.other.write_bytes(bad)
            with self.assertRaises(ValueError):
                self.adjust()
        self.original.write_bytes(flip(data, self.boundary))
        self.other.write_bytes(data)
        with self.assertRaises(ValueError):
            self.adjust()

    def test_linked_variant(self):
        self.other.rename(self.root/'target')
        (self.root/'target').write_bytes(flip(self.original.read_bytes(), self.boundary))
        self.other.symlink_to(self.root/'target')
        with self.assertRaises(ValueError):
            self.adjust()

    def test_duplicate_keys_rejected_while_building_catalog(self):
        # Duplicates are blocked by bundle enumeration before adjust.
        for duplicate in (A, dict(B, diffuse=A['normal']), dict(B, normal=A['normal'])):
            data = dict(pairs=[A, duplicate], summary=dict(files=4, pairs=2, observed=1))
            (self.pack/'materials.json').write_text(json.dumps(data))
            with self.assertRaisesRegex(ValueError, 'duplicate'):
                matrix.catalog(self.pack, self.root)

    def test_variant_cannot_substitute_reference_baseline(self):
        # Exercise only verify's additional source comparison. No launcher,
        # compiler, shader, game input or real laboratory is needed here.
        owner = self.root/'ref'
        owner.mkdir()
        samples = []
        for view in ('motion', 'cross', 'test'):
            samples.append(dict(A, view=view, path='near', stats=[[1,11,11]]*4,
                                bins=[196607]+[0]*14+[1]))
            if view != 'test':
                (owner/(view+'.jsonl')).write_text(json.dumps(dict(
                    A,path='near',base=[1,11,11],trial=[1,11,11],added=0,removed=0))+'\n')
        for filename in ('inputs.json', 'pack-results.jsonl', 'mix.jsonl'):
            (self.root/filename).write_text('{}\n')
        args = (self.root, [A], {matrix.key(A):owner}, self.manifest, True)
        with patch.object(matrix,'check_inputs',return_value={}), \
             patch.object(matrix.m,'measurements',return_value={'probes':3072}), \
             patch.object(matrix.mix,'validate',return_value=samples):
            summary, _ = matrix.verify(*args)
            self.assertEqual(summary['rows'], 3)
            for view in (0, 1):
                samples[view]['stats'][0] = [1,12,11]
                with self.assertRaises(ValueError):
                    matrix.verify(*args)
                samples[view]['stats'][0] = [1,11,11]
                samples[view]['stats'][3] = [1,12,12]
                with self.assertRaisesRegex(ValueError, 'near motion'):
                    matrix.verify(*args)
                samples[view]['stats'][3] = [1,11,11]
                samples[view]['bins'] = [196606,1]+[0]*6+[1]+[0]*7
                with self.assertRaisesRegex(ValueError, 'near motion'):
                    matrix.verify(*args)
                samples[view]['bins'] = [196607]+[0]*14+[1]


if __name__ == '__main__':
    unittest.main()
