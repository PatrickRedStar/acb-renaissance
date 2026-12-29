"""Synthetic selection and isolation tests. No compiler or lab is run."""
from copy import deepcopy
from hashlib import sha256
from itertools import product
import json
from pathlib import Path
import struct
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.path.insert(0,str(Path(__file__).resolve().parent))
import tone_study as study


def image(code):
    return struct.pack('<4sII4sI', b'HD01', 16, 16, b'DXT1', 3)+bytes([code])*168


def data():
    docs = dict(schema=1,flags=list(study.FLAGS),items=[])
    cases, rows = {}, []
    # The last pair regresses twice on near and once on mid, never together.
    patterns = [('near',),('mid','mip'),('near','mip'),('near',),('mid',),()]
    for i, paths in enumerate(patterns,1):
        c,n = f'{i:08x}',f'{i+100:08x}'
        case, files = {}, {}
        for role, k in [('diffuse', c),('normal', n)]:
            x, y = sha256(image(0)).hexdigest(), sha256(image(1)).hexdigest()
            files[k+'.tex'] = dict(source=x,result=y,bytes=len(image(0)))
            case[role] = dict(key=k,original_sha256=x,overlay_sha256=y)
        cases[c] = case
        docs['items'].append(dict(diffuse=c,normal=n,kind='contour' if i in (4,5) else 'stone',
                                  status='encoded',strong_mips=i==1,files=files))
        for view,path in product(('motion','cross','test'),('near','mid','mip')):
            hit = int(path in paths if i != 6 else path == ('mid' if view == 'test' else 'near'))
            rows.append(dict(diffuse=c,normal=n,view=view,path=path,samples=196608,
                             stats=[[3,40,12]]*3+[[3+hit,40+8*hit,12]],
                             bins=[196605-hit]+[0]*7+[hit]+[0]*6+[3],repeat_changed=0))
    return docs, cases, rows


class Selection(unittest.TestCase):
    def test_scoped_firm_and_extended(self):
        for mode, targets in [('scoped',['tone-near','tone-mips','tone-all']),
                              ('firm',['firm-tone-near','firm-tone-mips','firm-tone-all']),
                              ('all',['tone-all']), ('firm-all',['firm-tone-all'])]:
            tasks = study.plan(*data(),mode)
            self.assertEqual([x[-1] for x in tasks],targets)
            self.assertEqual([x[0]['diffuse'] for x in tasks],
                             [f'{i:08x}' for i in range(1,len(targets)+1)])

    def test_bad_calibration(self):
        for fault in ('flags','digest','normal','reuse','truncated','strong'):
            doc,cases,rows = data()
            item = doc['items'][0]
            if fault == 'flags':
                doc['flags'].append('-untrusted')
            if fault == 'digest':
                cases[item['diffuse']]['normal']['original_sha256'] = '0'*64
            if fault == 'normal':
                item['normal'] = 'eeeeeeee'
            if fault == 'reuse':
                doc['items'].append(deepcopy(item))
            if fault == 'truncated':
                rows.pop()
            if fault == 'strong':
                item['strong_mips'] = 1
            with self.subTest(fault=fault), self.assertRaises(ValueError):
                study.plan(doc,cases,rows,'scoped')


class Study(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        root = Path(tmp.name)
        fake = patch.object(study,'HERE',root/'project'/'tests')
        fake.start()
        self.addCleanup(fake.stop)
        self.batch = root/'material'/'batch.json'
        self.src, self.ref, self.out = root/'gfx_hd', root/'mix', root/'new'
        for p in (self.batch.parent, self.src, self.ref):
            p.mkdir()
        doc,self.cases,self.rows = data()
        self.batch.write_text(json.dumps(doc))
        for item in doc['items']:
            for name in item['files']:
                (self.src/name).write_bytes(image(0))
        self.args = [str(x) for x in (self.batch,self.src,self.ref,self.out)]+['--mode','scoped','--jobs','1']
        self.calls = []
        self.failure = None

    def fake_worker(self, args, **kwargs):
        _,_,folder,c,n,_ = args[:6]
        self.calls.append(args[6:])
        value = image(1 if c == '00000002' else 2)
        (folder/(c+'.tex')).write_bytes(b'wrong' if self.failure=='layout' else value)
        (folder/(n+'.tex')).write_bytes(image(5 if self.failure=='normal' else 1))
        return b'{"diffuse_blocks":8}'

    def offline(self):
        with patch.object(study.sel,'read',return_value=(self.cases,self.rows)), \
             patch.object(study.subprocess,'run') as compile_call, \
             patch.object(study.subprocess,'check_output',side_effect=self.fake_worker), \
             patch('builtins.print'):
            study.build(self.args)
        compile_call.assert_called_once()

    def test_only_changed_colors_and_original_policy(self):
        self.offline()
        self.assertEqual(self.calls,[['--strong-mips','--tone-near'],['--tone-mips'],['--tone-all']])
        self.assertEqual((self.out/'only.txt').read_text().split(),['--only','00000001','--only','00000003'])
        self.assertEqual(len(list((self.out/'maps').iterdir())),4)
        self.assertEqual(len(json.loads((self.out/'items.json').read_text())),2)
        self.assertEqual(self.out.stat().st_mode & 0o777, 0o700)

    def test_source_and_worker_errors_do_not_publish(self):
        for fault in ('normal','layout','source'):
            self.failure = fault
            if fault == 'source':
                (self.src/'00000001.tex').write_bytes(image(9))
            with self.assertRaises(ValueError):
                self.offline()
            self.assertFalse(self.out.exists())

    def test_guard_refusal_keeps_destination_unused(self):
        original = study.pack_guard.COMMANDS
        def decline(args):
            self.assertEqual(args, ['tone-study',*self.args])
            self.entry = Path(study.pack_guard.COMMANDS['tone-study'])
            self.assertTrue(self.entry.is_file())
            return 75
        with patch.object(study.pack_guard,'main',side_effect=decline), patch.object(study,'build') as run:
            self.assertEqual(study.main(self.args),75)
            run.assert_not_called()
        self.assertIs(study.pack_guard.COMMANDS,original)
        self.assertFalse(self.entry.exists())
        self.assertFalse(self.out.exists())

    def test_path_rejection(self):
        for target in (self.src/'new',self.ref/'new',self.batch.parent/'new',self.src):
            args = self.args[:]
            args[3] = str(target)
            with self.assertRaises(ValueError):
                study.arguments(args)
        self.out.symlink_to(self.src/'unused')
        with self.assertRaises(ValueError):
            study.arguments(self.args)


if __name__ == '__main__':
    unittest.main()
