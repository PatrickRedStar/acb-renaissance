"""Synthetic metadata and client-side controls. No game files or GPU."""
import json
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile
import unittest

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent/'tools'))
import motion_view as view


def save(path, doc):
    path.write_text(json.dumps(doc), encoding='utf-8')


def inputs(root, keys, result):
    bundle, matrix = root/'bundle', root/'matrix'
    bundle.mkdir(parents=True)
    matrix.mkdir()
    files, pairs = {}, []
    for i in keys:
        pair = dict(diffuse=f'{i:08x}', normal=f'{100+i:08x}', frames=int(i != 2), kind='stone',
                    private_label='PRIVATE_NAME</script>')
        pairs.append(pair)
        for role in ('diffuse', 'normal'):
            files[pair[role]+'.tex'] = dict(source='0'*64, result=result*64)
    save(bundle/'pack.json', dict(files=files))
    save(bundle/'materials.json', dict(pairs=pairs, summary=dict(pairs=len(pairs), files=2*len(pairs),
         observed=sum(p['frames'] for p in pairs))))
    for index, group in enumerate(view.m.batches(bundle), 1):
        lab = matrix/f'batch-{index:02d}'
        lab.mkdir()
        cases, verified, lines = [], [], []
        for pair in group:
            i = int(pair['diffuse'], 16)
            keys = {k: pair[k] for k in ('diffuse', 'normal')}
            case = {k: dict(key=value, role=k, original_sha256='0'*64, overlay_sha256=result*64,
                            format='DXT5', width=2048, height=2048, levels=12)
                    for k, value in keys.items()}
            cases.append(dict(case, tail=3))
            verified.append(dict(keys, kind=pair['kind'], observed=bool(pair['frames']), tail_mip=3,
                pixels=512**2, color_changed=12, xy_changed=15, lit_changed=22,
                peak=8, lit_rgb_mae=0.1, alpha_changed=0, far_changed=0, repeat_changed=0))
            for path in view.motion.PATHS:
                delta = (1 if i==1 else -1) * (-1 if path=='mid' else 1) if result=='b' else 0
                count = 2+delta
                lines.append(dict(keys, path=path, samples=196608, repeat_changed=0,
                                  base=[2, 20, 10], trial=[count, count*10, 10],
                                  added=max(0, delta), removed=max(0, -delta)))
        save(lab/'inputs.json', dict(private=True, side=512, cases=cases))
        save(lab/'verified.json', dict(probes=3072*len(group), fixed_BGRA=[0]*4, rows=verified))
        (lab/'motion.jsonl').write_text(''.join(json.dumps(r)+'\n' for r in lines))
    return bundle, matrix


class MotionView(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        self.args = (*inputs(self.root/'old', [3, 1, 2], 'a'), *inputs(self.root/'new', [1, 2], 'b'))
        self.out = self.root/'motion.html'
        self.first = self.args[3]/'batch-01'

    def test_cli_shared_pairs_only(self):
        result = subprocess.run([sys.executable, '-I', '-B', view.__file__, *self.args, self.out],
                                capture_output=True, text=True, check=True)
        self.assertEqual(json.loads(result.stdout)['totals']['near'], [4, 4, 4])
        html = self.out.read_text(encoding='utf-8')
        self.assertEqual(re.findall(r'href="([^"]+)"', html),
                         ['materials.html#00000001', 'materials.html#00000002'])
        self.assertIn('data-near="2 2 3"', html)
        self.assertIn('data-mid="2 2 1"', html)
        for private in (str(self.root), 'PRIVATE_NAME', '0'*64, 'https:', 'http:', 'data:image/'):
            self.assertNotIn(private, html)
        with self.assertRaises(ValueError):
            view.publish(*self.args, self.out)
        self.assertEqual(self.out.read_text(encoding='utf-8'), html)

    def test_reject_changed_source_even_with_matching_local_manifest(self):
        path = self.args[2]/'pack.json'
        doc = json.loads(path.read_text())
        doc['files']['00000065.tex']['source'] = 'f'*64
        save(path, doc)
        path = self.first/'inputs.json'
        doc = json.loads(path.read_text())
        doc['cases'][0]['normal']['original_sha256'] = 'f'*64
        save(path, doc)
        with self.assertRaisesRegex(ValueError, 'Different source'):
            view.publish(*self.args, self.out)
        self.assertFalse(self.out.exists())

    def test_reject_different_baseline_or_incomplete_series(self):
        path = self.first/'motion.jsonl'
        lines = path.read_text().splitlines()
        for values in ([2, 21, 10], [2, 20, 11]):
            lines[0] = json.dumps(dict(json.loads(lines[0]), base=values))
            path.write_text('\n'.join(lines))
            with self.assertRaisesRegex(ValueError, 'Original motion differs'):
                view.compare(*self.args)
        path.write_text('\n'.join(lines[:-1]))
        with self.assertRaises(ValueError):
            view.compare(*self.args)

    def test_reject_stale_verified_and_missing_batch(self):
        path = self.first/'verified.json'
        doc = json.loads(path.read_text())
        doc['rows'][0]['repeat_changed'] = 1
        save(path, doc)
        with self.assertRaises(ValueError):
            view.compare(*self.args)
        self.first.rename(self.first.with_name('missing'))
        with self.assertRaisesRegex(ValueError, 'matrix batches'):
            view.compare(*self.args)

    def test_no_intersection(self):
        other = inputs(self.root/'unrelated', [5], 'a')
        with self.assertRaisesRegex(ValueError, 'No shared'):
            view.compare(*self.args[:2], *other)

    @unittest.skipUnless(shutil.which('node'), 'Optional JS control check requires node')
    def test_client_controls(self):
        # Exercise the actual inline script with a tiny DOM substitute.
        html = view.render(view.compare(*self.args))
        rows = [dict(re.findall(r'data-([a-z]+)="([^"]+)"', attrs))
                for attrs in re.findall(r'<tr (data-d=[^>]+)>', html)]
        script = html.split('<script>')[1].split('</script>')[0]
        harness = r'''
const assert=require('node:assert/strict');
function element(){
  return {style:{},value:'',addEventListener(key,handler){this[key]=handler},
          setAttribute(key,value){this[key]=value},querySelector(key){return this[key]??=element()}};
}
const elements=Object.fromEntries(['heading','sample','count','sort','query','observed','empty','data']
  .map(k=>[k,element()]));
elements.sort.value='growth';
const table=elements.data;
table.rows=fixture.map(dataset=>Object.assign(element(),{dataset,
  cells:Array.from({length:7},element),querySelectorAll:()=>Array.from({length:3},element)}));
table.replaceChildren=()=>{table.rows=[]};
table.appendChild=x=>table.rows.push(x);
const cards=['near','mid','mip'].map(path=>{
  const c=Object.assign(element(),{dataset:{path},meters:Array.from({length:3},element)});
  c.querySelectorAll=()=>c.meters;
  c.querySelector('.cap').firstChild={textContent:path};
  return c;
});
const document={getElementById:key=>elements[key],querySelectorAll:()=>cards,querySelector:element};
'''
        assertions = r'''
assert.equal(table.rows[0].dataset.d,'00000001');
assert.equal(table.rows[0].cells[5].textContent,'+1');
elements.sort.value='drop'; elements.sort.change();
assert.equal(table.rows[0].dataset.d,'00000002');
cards[1].click();
assert.equal(table.rows[0].dataset.d,'00000001');
assert.equal(elements.heading.textContent,'mid');
elements.observed.checked=true; elements.observed.change();
assert.equal(table.rows.length,1);
assert.equal(cards[1].meters[2].querySelector('b').textContent,'1');
elements.query.value='0x00000066'; elements.query.input();
assert.equal(elements.empty.hidden,false);
elements.observed.checked=false; elements.observed.change();
assert.equal(table.rows[0].dataset.d,'00000002');
assert.equal(elements.empty.hidden,true);
elements.query.value='#00000001'; elements.query.input();
assert.equal(table.rows[0].dataset.n,'00000065');
'''
        subprocess.run(['node', '-'], input='const fixture='+json.dumps(rows)+';'+harness+script+assertions,
                       text=True, check=True)


if __name__ == '__main__':
    unittest.main()
