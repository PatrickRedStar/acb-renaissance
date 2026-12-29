"""CPU-only synthetic reports for paired series comparison."""
from copy import deepcopy
import json
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parent))
import series_compare as compare


def fixture(proxy='a'):
    rows, memory, spans = [], [], []
    for group, (width, height) in enumerate(compare.series.SHAPES):
        size = (5592452, 11184868, 11184868, 22369668)[group]
        for j in range(6):
            index = 6*group+j
            frame = 51+group*17+3*(j//2)+j%2
            rows.append(dict(key=f'{0x7300d001+index:08x}', width=width, height=height,
                             mips=13 if group else 12, pair=index//2+1, frame=frame,
                             affected_frame=frame+1, uploaded_bytes=size,
                             phases_ms={k: 1.0 for k in compare.series.PHASES},
                             foreground_ms=10, upload_ms=11+j, interval_ms=24, gpu_ms=.1))
            spans.append(dict(frame=frame, first=index+10, last=index+10, ns=100000, delay=3))
        for pair in range(3):
            for phase in ('before', 'queued', 'drained'):
                memory.append(dict(group=group, pair=pair, phase=phase, free=8192,
                                   reserved=4096, committed=4096, largest_free=8192))
    return dict(mode='series', proxy_sha256=proxy*64, module_sha256='1'*64, fixture_sha256='2'*64,
                gpu=dict(version=3, groups=24, valid_groups=24, partial=False), spans=spans,
                checked_pixels_per_draw=76800, matched_frames=24, pairs=12, mips_verified=306,
                frames=118, address_space=dict(addressable=16384, samples=memory), series=rows)


class SeriesComparison(unittest.TestCase):
    def setUp(self):
        self.a, self.b = fixture(), fixture('b')

    def test_isolate_selector(self):
        self.b.update(proxy_sha256=self.a['proxy_sha256'], stage_off=False, zero_create=12, zero_release=12)
        self.a.update(stage_off=True, zero_create=0, zero_release=0)
        for i, r in enumerate(self.b['series']):
            r['phases_ms']['create_system' if i%2 else 'release_system'] = 0
            r['foreground_ms'] -= 1
        self.assertEqual(compare.compare(self.a, self.b)['comparison'], 'stage_off_to_on')
        with self.assertRaises(ValueError):
            compare.compare(self.b, self.a)
        self.b['series'][1]['phases_ms']['create_system'] = 1
        self.b['series'][1]['foreground_ms'] += 1
        with self.assertRaises(ValueError):
            compare.compare(self.a, self.b)

    def test_summary_and_privacy(self):
        self.a['private_path'] = self.b['series'][0]['phases_ms']['local'] = '/private/path'
        r = compare.compare(self.a, self.b)
        self.assertNotIn('/private/path', json.dumps(r, allow_nan=False))
        self.assertEqual((r['format'], r['bytes_in_queue_tests']), ('DXT5', 301991136))
        self.assertEqual(r['overall']['times']['upload_ms']['equal'], 24)
        self.assertEqual([(x['width'], x['height']) for x in r['layouts']], list(compare.series.SHAPES))
        self.assertEqual(r['layouts'][1]['repeats'][2]['pair'], 6)
        self.assertEqual(r['layouts'][2]['repeats'][0]['upload_ms']['baseline'], [11, 12])

    def test_paired_statistics_and_peak_move(self):
        for r, upload in zip(self.b['series'], (19, 12, 12, 12, 12, 12)):
            r['upload_ms'] = upload
        self.b['series'][0]['phases_ms']['lock'] = .5
        self.b['series'][0]['phases_ms']['copy'] = 1.5
        out = compare.compare(self.a, self.b)['layouts'][0]
        m = out['times']['upload_ms']
        self.assertEqual(m['delta'], dict(total=-2, peak=3, median=-1.5))
        self.assertEqual(m['paired_median_delta'], -1.5)
        self.assertEqual((m['lower'], m['equal'], m['higher']), (4, 1, 1))
        self.assertEqual(compare.paired([1, 100, 101], [50, 51, 102])['paired_median_delta'], 1)
        self.assertEqual(out['peak_upload']['baseline']['repeat'], 3)
        peak = out['peak_upload']['candidate']
        self.assertEqual((peak['repeat'], peak['position'], peak['phases_ms']['lock']), (1, 1, .5))

    def test_first_vs_second_per_pair_and_different_start_frames(self):
        for i, (row, span) in enumerate(zip(self.b['series'], self.b['spans'])):
            row['frame'] += 2
            row['affected_frame'] += 2
            span['frame'] += 2
            if i%2:
                row['phases_ms']['create_system'] = 0
                row['foreground_ms'] -= 1
                row['upload_ms'] -= 1
        r = compare.compare(self.a, self.b)
        self.assertEqual(r['by_position']['first']['times']['upload_ms']['equal'], 12)
        self.assertEqual(r['by_position']['second']['phases_ms']['create_system']['lower'], 12)
        for layout in r['layouts']:
            self.assertEqual(layout['by_position']['first']['times']['upload_ms']['equal'], 3)
            self.assertEqual(layout['by_position']['second']['phases_ms']['create_system']['lower'], 3)
            self.assertEqual(layout['by_position']['second']['times']['upload_ms']['delta']['total'], -3)
        self.assertEqual(r['overall']['times']['upload_ms']['delta']['total'], -12)
        self.assertEqual(r['overall']['times']['gpu_ms']['delta']['total'], 0)

    def test_mismatch_and_corruption(self):
        for path, bad in [
                (('proxy_sha256',), 'a'*64), (('module_sha256',), 'c'*64),
                (('fixture_sha256',), 'd'*64), (('gpu', 'partial'), True),
                (('mode',), 'bulk'), (('matched_frames',), 20), (('series', 6, 'width'), 4096),
                (('series', 1, 'pair'), 2), (('series', 6, 'format'), 'DXT1'),
                (('series', 2, 'uploaded_bytes'), 1), (('series', 3, 'frame'), 50),
                (('series', 7, 'affected_frame'), 20), (('series', 1, 'gpu_ms'), float('nan')),
                (('series', 1, 'interval_ms'), 1), (('series', 1, 'phases_ms', 'copy'), -1),
                (('series', 1, 'phases_ms', 'lock'), .7), (('spans', 2, 'first'), 11),
                (('spans', 1, 'ns'), 99999), (('spans', 1, 'frame'), 51),
                (('spans',), []),
                (('series', 1, 'key'), '7300d003')]:
            with self.subTest(path=path):
                target = changed = deepcopy(self.b)
                for k in path[:-1]:
                    target = target[k]
                target[path[-1]] = bad
                with self.assertRaises(ValueError):
                    compare.compare(self.a, changed)


if __name__ == '__main__':
    unittest.main()
