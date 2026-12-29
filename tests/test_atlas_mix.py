"""Small synthetic checks for the atlas-only factorial motion summaries."""
from itertools import product
from pathlib import Path
import sys
import unittest

sys.path.insert(0,str(Path(__file__).resolve().parent))
import atlas_mix as am


def sample(key, view, path, bits=10):
    bins = [am.mix.SAMPLES-1]+[0]*15
    bins[bits] += 1
    stats = [[1,8,8] if bits & 1<<b else [0,0,0] for b in range(4)]
    return dict(diffuse=key,normal=am.SELECTED[key],view=view,path=path,
                samples=am.mix.SAMPLES,repeat_changed=0,stats=stats,bins=bins)


class AtlasMix(unittest.TestCase):
    def test_control_and_holdout(self):
        rows = [sample(d,v,p,8 if v=='test' else 10)
                for d,v,p in product(am.SELECTED,am.mix.VIEWS,am.mix.PATHS)]
        result = am.aggregate(rows)
        self.assertEqual(result['matched']['new']['color_only'],18)
        self.assertEqual(result['matched']['count_interaction'],0)
        self.assertEqual(result['holdout']['new']['trial_only'],9)
        self.assertEqual(result['holdout']['count_interaction'],9)
        self.assertEqual(len(result['materials']),3)
        self.assertNotIn('e8a3f3e4',result['materials'])
        for bad in [rows[:-1],rows[:-1]+[rows[0]]]:
            with self.assertRaises(ValueError):
                am.aggregate(bad)

    def test_coincidences(self):
        rows = [sample('cd433d35','motion','mip',bits) for bits in (8,10,12,14,9,1)]
        out = am.tally(rows)
        self.assertEqual(out['new'],dict(trial_only=1,color_only=1,normal_only=1,both=1))
        self.assertEqual((out['retained'],out['added'],out['removed']),(1,4,1))
        self.assertEqual(out['trial']['delta_count'],3)

    def test_changed_reference_is_rejected(self):
        data = dict(reverse=[sample('cd433d35','motion','mip')],
                    high=[sample('839bd90c','motion','mid')])
        with self.assertRaises(ValueError):
            am.focus(data)


if __name__ == '__main__':
    unittest.main()
