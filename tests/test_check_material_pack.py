"""Synthetic BC blocks only. Run with python3 -B tests/test_check_material_pack.py."""
from contextlib import redirect_stderr, redirect_stdout
import hashlib
import io
import json
from pathlib import Path
import struct
import sys
import tempfile
import unittest
from unittest import mock

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
import check_material_pack as audit


def bc1(color=0x8410, other=0x840f, selectors=0):
    return struct.pack('<HHI', color, other, selectors)


def bc3(color=0x0400, alpha=128, second=0):
    return bytes((alpha, second)) + bytes(6) + bc1(color, 0)


class Pack(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        root = Path(temp.name)
        self.source, self.pack = root / 'gfx_hd', root / 'gfx_r01'
        self.source.mkdir()
        self.pack.mkdir()
        self.index, self.report = root / 'inventory.json', root / 'report.json'
        self.items = []

    def add(self, before=None, after=None, *, width=4, height=4, fmt='DXT1', role='diffuse'):
        before = before or [bc1()]
        after = after or [bc1(selectors=1)]
        head = struct.pack('<4sII4sI', b'HD01', width, height, fmt.encode(), len(before))
        old, new = head + b''.join(before), head + b''.join(after)
        key = f'{len(self.items)+1:08x}'
        name = key + '.tex'
        (self.source / name).write_bytes(old)
        (self.pack / name).write_bytes(new)
        self.items.append(dict(key=key, file=name, role=role, format=fmt, width=width,
                               height=height, bytes=len(old), header='ok', mips=len(before)))
        return name

    def run_cli(self, code):
        self.index.write_text(json.dumps(dict(schema=1, items=self.items)), encoding='utf-8')
        output, progress = io.StringIO(), io.StringIO()
        with redirect_stdout(output), redirect_stderr(progress):
            actual = audit.main([str(self.source), str(self.pack), str(self.report),
                                 '--inventory', str(self.index)])
        report = json.loads(self.report.read_text())
        self.assertEqual(actual, code, progress.getvalue())
        self.assertTrue(report['complete'])
        self.assertEqual(report['summary'], json.loads(output.getvalue()))
        n = len(report['files'])
        self.assertEqual(report['summary']['checked'], n)
        self.assertIn(f'[{n}/{n}]', progress.getvalue())
        return report['files']

    def test_hash_progress_and_unchanged_tail(self):
        name = self.add([bc1()] * 3, [bc1(selectors=1), bc1(), bc1()])
        self.add([bc3()], [bc3(color=0x0420)], fmt='DXT5', width=1, height=1)
        self.items.append(dict(key='00000001', file='w_00000001.tex', role='height_w'))
        original = audit.verify
        checkpoints = []

        def verify(*args):
            if args[1].name != name:
                checkpoints.append(json.loads(self.report.read_text()))
            return original(*args)

        with mock.patch.object(audit, 'verify', verify):
            row, second = self.run_cli(3)
        self.assertEqual(row['status'], 'pass')
        self.assertEqual(second['review'], ['channel_drift'])
        self.assertFalse(checkpoints[0]['complete'])
        self.assertEqual(checkpoints[0]['files'], [row])
        self.assertEqual(checkpoints[0]['summary']['checked'], 1)
        self.assertEqual(row['changed_pixels'], 1)
        self.assertEqual([x['bytes_changed'] for x in row['levels']], [True, False, False])
        self.assertEqual([x['pixels'] for x in row['levels']], [16, 4, 1])
        for folder, field in ((self.source, 'source_sha256'), (self.pack, 'new_sha256')):
            self.assertEqual(row[field], hashlib.sha256((folder / name).read_bytes()).hexdigest())

    def test_alpha_bits_even_if_unused_and_bc1_mask_on_small_mip(self):
        self.add([bc3()], [bc3(second=3)], fmt='DXT5')
        self.add([bc1(), bc1(0, 0xffff)], [bc1(), bc1(0, 0xffff, 3)])
        self.add([bc3()], [bc3(alpha=127)], fmt='DXT5')
        bits, mask, alpha = self.run_cli(1)
        self.assertEqual(bits['changed_pixels'], 0)
        self.assertEqual(bits['levels'][0]['alpha_blocks_changed'], 1)
        self.assertEqual(bits['errors'], ['bc3_alpha_changed'])
        self.assertEqual(mask['errors'], ['bc1_mask_changed'])
        self.assertEqual(mask['levels'][1]['mask_flips'], 1)
        self.assertEqual(mask['changed_pixels'], 1)
        self.assertEqual(alpha['changed_pixels'], 16)

    def test_normal_packing_growth_and_opposite_slopes(self):
        self.add([bc3(0x05e0)], [bc3(0x05e0, 255)], fmt='DXT5', role='normal')
        self.add([bc1(0x8400)], [bc1(0xffe0)], role='normal')
        self.add([bc3(alpha=210)], [bc3(alpha=45)], fmt='DXT5', role='normal')
        self.add([bc3()], [bc3(0x8400)], fmt='DXT5', role='normal')
        self.add([bc1(0xffe0) + bc1(0x8400)], [bc1(0x8400) + bc1(0xffe0)],
                 width=8, role='normal')
        ag, rg, opposite, red, moved = self.run_cli(3)
        self.assertEqual([ag['packing'], rg['packing']], ['AG', 'RG'])
        for row in (ag, rg):
            m = row['levels'][0]
            self.assertEqual(m['xy_outside_before'], 0)
            self.assertEqual(m['xy_outside_after'], 16)
            self.assertEqual(m['xy_outside_growth'], 16)
            self.assertEqual(m['xy_outside_added'], 16)
            self.assertIn('xy_outside_growth', row['review'])
        self.assertEqual(opposite['levels'][0]['opposing_xy'], 16)
        self.assertIn('opposing_xy', opposite['review'])
        self.assertEqual(red['changed_pixels'], 0)
        self.assertEqual(red['review'], ['no_pixel_change'])
        self.assertEqual(moved['levels'][0]['xy_outside_growth'], 0)
        self.assertEqual(moved['levels'][0]['xy_outside_added'], 16)
        self.assertIn('new_invalid_xy', moved['review'])

    def test_strip_boundary_and_unaligned_size(self):
        self.add([bc1()*33], [bc1()*32 + bc1(0xffff)], height=132)
        self.add([bc1()*2], [bc1() + bc1(0xffff)], width=5, height=3)
        for row, n, changed in zip(self.run_cli(3), (4, 3), (16, 3)):
            m = row['levels'][0]
            self.assertEqual(m['changed_pixels'], changed)
            self.assertEqual(m['outliers'], changed)
            self.assertEqual(m['new_edges'], n)
            self.assertEqual(m['new_block_edges'], n)
            self.assertEqual(m['new_wrap_edges'], n)
            self.assertIn('large_pixel_shifts', row['review'])

    def test_valid_diffuse(self):
        self.add()
        self.assertEqual(self.run_cli(0)[0]['status'], 'pass')

    def test_invalid_assignments_and_size_do_not_stop_report(self):
        self.add(role='specular')
        self.add(role='ui')
        self.add(after=[bc1()])
        self.add()
        self.items[-1]['sha256'] = '0'*64
        self.add()
        self.items[-1]['mips'] = 2
        name = self.add()
        with (self.pack / name).open('ab') as out:
            out.write(b'junk')
        name = self.add()
        with (self.pack / name).open('r+b') as out:
            out.write(b'HD02')
        (self.pack / 'deadbeef.tex').write_bytes(b'')
        (self.pack / 'fedcba98.tex').symlink_to(self.pack / name)
        (self.pack / 'w_00000001.tex').write_bytes(b'')
        self.assertEqual([r['errors'][0] for r in self.run_cli(1)], [
            'forbidden_role', 'forbidden_role', 'unchanged_file', 'source_hash_mismatch',
            'inventory_mismatch', 'size_mismatch', 'header_mismatch', 'unknown_key',
            'unexpected_file', 'unexpected_file'])

    def test_no_overwrite_unsafe_reports_or_ambiguous_inventory(self):
        self.add()
        self.run_cli(0)
        with self.assertRaises(FileExistsError):
            audit.check(self.source, self.pack, self.report, self.index)
        repo = self.report.parent / 'repo'
        (repo / '.git').mkdir(parents=True)
        for folder in (repo, self.pack, self.source):
            with self.assertRaises(ValueError):
                audit.check(self.source, self.pack, folder / 'other.json', self.index)
            self.assertFalse((folder / 'other.json').exists())
        self.index.write_text(json.dumps(dict(items=self.items * 2)))
        with self.assertRaisesRegex(ValueError, 'Ambiguous'):
            audit.inventory(self.index)


if __name__ == '__main__':
    unittest.main()
