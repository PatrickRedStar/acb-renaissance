"""Synthetic batch routing and standalone worker argument checks (CPU only)."""
import hashlib
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
import material_batch as batch


# Source digests from the verified pair manifest. No texture data required.
SIGNED = {
    ('0567e7f1', 'aa5cbaed'): (
        'eb7d1c7d3309853f4fca1e4bb2a9e3be728373cd6201242c2ab31b2d1812b6dd',
        'd311a1d5cce8bfd3090ca13079ac7d4f2f795bf900a72ff63b810203f71e37f4'),
    ('b1ac1478', 'de07949b'): (
        'aebe91c6b605ae5a9660ec09b9af24e76cb7e13cf7027f34a7acca55388a0fc7',
        '5817c4c6495dd998f9df0b24d205b7e5b5f49fb0d2b2d1e2a58c47f3d307a893'),
}
OTHER = ('f1349b86', '678e2727')
PROFILE = ('8e294ee9', '6bd034a2')


def token(pair, kind, digests):
    text = ':'.join((*pair, kind, *digests))
    return hashlib.sha256(text.encode('ascii')).hexdigest()


class PanelPolicy(unittest.TestCase):
    def test_release_allowlist(self):
        expected = {token(pair, 'contour', hashes) for pair, hashes in SIGNED.items()}
        self.assertEqual(batch.PANEL_MIPS, expected)

    def exercise(self, pair, policy, expected=None, *, kind='contour',
                 changed=None, stale=False, trusted=True, selected=False, tone=False, use_tone=False):
        diffuse, normal = pair
        names = [key + '.tex' for key in pair]
        row = dict(kind=kind, diffuse=diffuse, normal=normal, frames=3, calls=7)
        if kind == 'contour':
            row.update(stem=batch.QUEUE['CONTOURS'][diffuse][1], signal='uncertain', invalid=0)
        job, = batch.select({'items': [row]})
        with tempfile.TemporaryDirectory() as tmp:
            out = Path(tmp)
            src = out / 'source'
            src.mkdir()
            (out / 'scratch').mkdir()
            (out / 'gfx_r01').mkdir()
            manifest = {}
            inputs = names + (['w_' + names[0]] if kind == 'contour' else [])
            for name in inputs:
                p = src / name
                p.write_bytes(b'0' * 20 + name.encode())
                manifest[name] = (p.stat().st_size, batch.sha(p))
            approved = token(pair, kind, [manifest[n][1] for n in names])
            if changed is not None:
                name = inputs[changed]
                p = src / name
                p.write_bytes(p.read_bytes()[:-1] + b'?')
                if not stale:
                    manifest[name] = (p.stat().st_size, batch.sha(p))
            current = token(pair, kind, [manifest[n][1] for n in names])
            selection = {diffuse: current} if selected else {}

            def worker(args, **kwargs):
                flags=([expected] if expected else [])+(['--firm-tone-all'] if use_tone else [])
                self.assertEqual(args[3:], [*pair, kind] + flags)
                for name in names:
                    (Path(args[2]) / name).write_bytes((src / name).read_bytes()[:-1] + b'!')
                return subprocess.CompletedProcess(args, 0, stdout='{}')

            # Only replace the allowlist. Source validation and token computation
            # both use the real implementation and the tiny fixture files.
            allow = frozenset([approved]) if trusted else batch.PANEL_MIPS
            filters={approved:'firm-tone-all'} if tone else batch.TONE_FILTERS
            with patch.object(batch,'TONE_FILTERS',filters), patch.object(batch, 'PANEL_MIPS', allow), patch.object(
                    batch.subprocess, 'run', side_effect=worker) as run:
                if stale:
                    with self.assertRaisesRegex(ValueError, 'Source mismatch'):
                        batch.prepare(job, src, manifest, out, policy, selection)
                    run.assert_not_called()
                    return
                result = batch.prepare(job, src, manifest, out, policy, selection)
                run.assert_called_once()
            self.assertEqual(result['status'], 'encoded')
            self.assertEqual(result.get('tone_filter'), 'firm-tone-all' if use_tone else None)
            self.assertIs(result.get('panel_mips', False), expected == '--panel-mips')
            self.assertIs(result['strong_mips'], expected == '--strong-mips')
            self.assertEqual(set(result['files']), set(names))
            self.assertEqual({p.name for p in (out / 'gfx_r01').iterdir()}, set(names))

    def test_tone_requires_both_sources_and_tuned_non_panel(self):
        options = dict(kind='profile',tone=True)
        self.exercise(PROFILE,'tuned',use_tone=True,**options)
        self.exercise(PROFILE,'tuned','--strong-mips',use_tone=True,selected=True,**options)
        for i in (0,1):
            self.exercise(PROFILE,'tuned',changed=i,**options)
        self.exercise(PROFILE,'base',**options)
        self.exercise(PROFILE,'strong','--strong-mips',**options)
        self.exercise(next(iter(SIGNED)),'tuned','--panel-mips',tone=True)

    def test_tuned_exact_pair_only(self):
        for pair in SIGNED:
            with self.subTest(pair=pair):
                self.exercise(pair, 'tuned', '--panel-mips')
                self.exercise(pair, 'tuned', '--panel-mips', selected=True)
                self.exercise(pair, 'tuned', trusted=False)

    def test_non_tuned_policy_never_filters_contours(self):
        for pair in SIGNED:
            for policy in ('base', 'strong'):
                with self.subTest(pair=pair, policy=policy):
                    self.exercise(pair, policy, selected=True)

    def test_other_contour_never_inherits_strong_selection(self):
        for policy in ('tuned', 'base', 'strong'):
            with self.subTest(policy=policy):
                self.exercise(OTHER, policy, trusted=False, selected=True)

    def test_revised_source_disables_panel_even_with_strong_selection(self):
        for pair in SIGNED:
            for i in (0, 1):
                with self.subTest(pair=pair, role=i):
                    self.exercise(pair, 'tuned', changed=i, selected=True)

    def test_unmanifested_change_stops_before_worker(self):
        for i in (0, 1, 2):
            with self.subTest(role=i):
                self.exercise(next(iter(SIGNED)), 'tuned', changed=i, stale=True)

    def test_ordinary_profile_uses_only_regular_policy(self):
        # Even a misplaced trusted token must never opt a profile into panel mode.
        self.exercise(PROFILE, 'base', kind='profile', selected=True)
        self.exercise(PROFILE, 'tuned', kind='profile')
        self.exercise(PROFILE, 'tuned', '--strong-mips', kind='profile', selected=True)
        self.exercise(PROFILE, 'strong', '--strong-mips', kind='profile')


class WorkerArguments(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        tmp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(tmp.cleanup)
        cls.folder = Path(tmp.name)
        cls.exe = cls.folder / 'worker'
        subprocess.run(['g++', '-std=c++17', '-O0', '-Wall', '-Wextra', '-Werror',
                        batch.SRC / 'worker.cpp', '-o', cls.exe], check=True)

    def reject(self, kind, args, message, pair=PROFILE):
        with tempfile.TemporaryDirectory(dir=self.folder) as tmp:
            src, dst = Path(tmp) / 'src', Path(tmp) / 'out'
            src.mkdir()
            dst.mkdir()
            # Two small, opaque, constant BC levels. They are valid input
            # for a profile, but too small to be an approved contour layout.
            for key, fmt, block in (
                (pair[0], b'DXT1', struct.pack('<HHI', 0x8410, 0x7bef, 0)),
                (pair[1], b'DXT5', struct.pack('<BB6xHHI', 128, 128, 0xfc10, 0xfbf0, 0)),
            ):
                head = struct.pack('<4sII4sI', b'HD01', 256, 256, fmt, 1)
                (src / (key + '.tex')).write_bytes(head + block * 4096)
            run = subprocess.run([self.exe, src, dst, *pair, kind, *args], text=True,
                                 capture_output=True, timeout=10)
            self.assertEqual(run.returncode, 2, run.stderr)
            self.assertIn(message, run.stderr)
            self.assertEqual(list(dst.iterdir()), [])

    def test_profile_rejects_panel_switch(self):
        self.reject('profile', ['--panel-mips'], 'Panel filtering requires a verified contour')

    def test_panel_does_not_skip_pair_and_layout_gates(self):
        self.reject('contour', ['--panel-mips'], 'Unknown panel')
        self.reject('contour', ['--panel-mips'], 'Unexpected panel format', next(iter(SIGNED)))

    def test_conflicting_switches_are_rejected(self):
        self.reject('contour', ['--strong-mips', '--panel-mips'], 'Expected one optional mip policy')


if __name__ == '__main__':
    unittest.main()
