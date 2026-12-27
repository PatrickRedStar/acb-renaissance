"""Offline recovery tests. Every test builds a new, tiny, artificial tree."""
import contextlib
import hashlib
import importlib.util
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import types
import unittest
from unittest.mock import patch

HERE = Path(__file__).resolve().parent
SCRIPT = (HERE.parent / "tools/package.py") if HERE.name == "tests" else HERE / "package.py"

def sha(p):
    return hashlib.sha256(p.read_bytes()).hexdigest()

def content(folder, names):
    files = {}
    for name in names:
        path = folder / name
        if path.is_file():
            files[name] = path.read_bytes()
        elif path.is_dir():
            for child in path.rglob("*"):
                if child.is_file():
                    files[str(child.relative_to(folder))] = child.read_bytes()
    return files

class OfflinePackage(unittest.TestCase):
    def setUp(self):
        stack = contextlib.ExitStack()
        self.addCleanup(stack.close)
        self.root = Path(stack.enter_context(tempfile.TemporaryDirectory(dir=HERE)))
        self.game = self.root / "fake"
        self.base = self.root / "stable"
        self.assets = self.root / "local" / "gfx_hd"
        # Import no real build module and resolve even Path.home() into our sandbox.
        mock_build = types.ModuleType("build")
        mock_build.ROOT = self.root
        mock_build.sha = sha
        spec = importlib.util.spec_from_file_location("offline_package", SCRIPT)
        mod = importlib.util.module_from_spec(spec)
        with patch.dict(sys.modules, {"build": mock_build}), patch.object(Path, "home", return_value=self.root):
            spec.loader.exec_module(mod)
        self.mod = mod
        mod.BASE, mod.VAULT, mod.GAME = self.base, self.assets.parent, self.game
        self.game.mkdir()
        self.base.mkdir()
        self.assets.mkdir(parents=True)
        self.save = self.game / ".acb-y6-backup"
        (self.game / "ACBSP.exe").write_bytes(b"fixture")
        (self.game / "gfx_hd").mkdir()
        for p in (self.game / "gfx_hd", self.assets):
            (p / "index.bin").write_bytes(b"test-index")
            (p / "fake.tex").write_bytes(b"before" if p != self.assets else b"fresh!")
        self.names = ("gfx_hd", "d3d9.dll", "dxvk.conf", "gfx_y6.dll", "gfx_auto.txt")
        for parent, value in ((self.game, b"old-"), (self.base, b"new-")):
            for n in self.names[1:]:
                (parent / n).write_bytes(b"gfx_y6.dll" if n == "gfx_auto.txt" else value + n.encode())
        self.before = content(self.game, self.names)
        self.new = content(self.base, self.names)
        self.new.update(content(self.assets.parent, ("gfx_hd",)))
        manifest = {n: {"sha256": sha(self.base / n)} for n in self.names[1:]}
        (self.base / "release.json").write_text(json.dumps({"files": manifest}))
        self.pgrep = 1

        def run(argv, *args, **kwargs):
            if argv[0] == "pgrep":
                return subprocess.CompletedProcess(argv, self.pgrep)
            if argv[0] == "cp":
                src, dst = map(Path, argv[-2:])
                assert src.resolve() == self.assets.resolve()
                assert dst.resolve().is_relative_to(self.root.resolve())
                shutil.copytree(src, dst)
                return subprocess.CompletedProcess(argv, 0)
            raise AssertionError("Unexpected subprocess")

        def check_hd(path, deep=False):
            assert path.resolve().is_relative_to(self.root.resolve())
            for f in ("fake.tex", "index.bin"):
                if (path / f).read_bytes() != (self.assets / f).read_bytes():
                    raise ValueError("HD fixture mismatch")
        stack.enter_context(patch.object(mod.subprocess, "run", side_effect=run))
        stack.enter_context(patch.object(mod, "check_hd", side_effect=check_hd))

    def restore(self):
        with self.mod.lock(self.game):
            self.mod.restore(self.game, self.assets)

    def undo(self):
        with self.mod.lock(self.game):
            self.mod.undo(self.game)

    def test_roundtrip(self):
        self.restore()
        self.assertEqual(content(self.game, self.names), self.new)
        self.assertEqual(content(self.save, self.names), self.before)
        self.undo()
        self.assertEqual(content(self.game, self.names), self.before)
        self.assertFalse(self.save.exists())

    def test_refusal(self):
        self.pgrep = 0
        with self.assertRaises(ValueError):
            self.restore()
        self.assertEqual(content(self.game, self.names), self.before)
        self.pgrep = 1
        (self.game / "gfx_auto.txt").write_bytes(b"other.dll")
        with self.assertRaises(ValueError):
            self.restore()
        self.assertEqual((self.game / "gfx_auto.txt").read_bytes(), b"other.dll")
        self.assertFalse(self.save.exists())

    def test_failed_rename_restores_bytes_and_allows_retry(self):
        rename = self.mod.os.rename
        failed = False
        def fail_once(src, dest, *args, **kwargs):
            nonlocal failed
            if not failed and dest == self.game / "d3d9.dll":
                failed = True
                raise OSError("simulated failure on second file")
            return rename(src, dest, *args, **kwargs)
        with patch.object(self.mod.os, "rename", side_effect=fail_once):
            with self.assertRaises(OSError):
                self.restore()
        self.assertTrue(failed)
        self.assertEqual(content(self.game, self.names), self.before)
        self.restore()
        self.assertEqual(content(self.game, self.names), self.new)

    def test_failed_receipt_never_strands_active_files(self):
        with patch.object(self.mod.os, "fsync", side_effect=OSError("simulated failure")):
            with self.assertRaises(OSError):
                self.restore()
        self.assertEqual(content(self.game, self.names), self.before)

    def test_second_roundtrip(self):
        self.restore()
        self.undo()
        self.restore()
        self.undo()
        self.assertEqual(content(self.game, self.names), self.before)

    def test_reject_modified_backup(self):
        self.restore()
        (self.save / "gfx_hd" / "fake.tex").write_bytes(b"broken")
        with self.assertRaises((OSError,ValueError)):
            self.undo()
        self.assertEqual(content(self.game, self.names), self.new)

    def test_reject_modified_install(self):
        self.restore()
        (self.game / "gfx_hd" / "fake.tex").write_bytes(b"broken")
        with self.assertRaises((OSError,ValueError)):
            self.undo()
        self.assertEqual((self.game/"gfx_hd"/"fake.tex").read_bytes(),b"broken")

    def test_links_and_nested_staging(self):
        target = self.game / "gfx_hd" / "fake.tex"
        target.unlink()
        target.symlink_to(self.assets / "fake.tex")
        with self.assertRaises(ValueError):
            self.restore()
        self.assertTrue(target.is_symlink())
        alias = self.root / "alias"
        alias.symlink_to(self.assets, target_is_directory=True)
        for dest in (self.assets / "inside", alias / "inside", self.base / "nested"):
            with self.assertRaises(ValueError):
                self.mod.stage(self.assets, dest)
            self.assertFalse(dest.exists())

    def test_no_previous_mod(self):
        for name in self.names[1:]:
            (self.game / name).unlink()
        shutil.rmtree(self.game / "gfx_hd")
        self.restore()
        self.assertEqual(content(self.game, self.names), self.new)
        self.undo()
        self.assertFalse(any((self.game / name).exists() for name in self.names))

    def test_game_opens_mid_swap(self):
        rename = self.mod.os.rename
        def start_on_hd(src, dst):
            rename(src, dst)
            if dst == self.game / "gfx_hd":
                self.pgrep = 0
        with patch.object(self.mod.os, "rename", side_effect=start_on_hd):
            with self.assertRaises(ValueError):
                self.restore()
        self.assertEqual(content(self.game, self.names), self.before)
        self.assertFalse(self.save.exists())

    def test_concurrent_update_to_selector_is_preserved(self):
        rename = self.mod.os.rename
        def update_during_swap(src, dst):
            rename(src, dst)
            if dst == self.game / "gfx_hd":
                (self.game / "gfx_auto.txt").write_bytes(b"other.dll")
        with patch.object(self.mod.os, "rename", side_effect=update_during_swap):
            with self.assertRaises(ValueError):
                self.restore()
        self.assertEqual(content(self.game, self.names), {**self.before, "gfx_auto.txt": b"other.dll"})

    def test_undo_rename_error_keeps_new_files_and_backup(self):
        self.restore()
        rename = self.mod.os.rename
        def error_on_restore(src, dst):
            if src == self.save / "dxvk.conf":
                raise OSError("simulated failure in undo")
            rename(src, dst)
        with patch.object(self.mod.os, "rename", side_effect=error_on_restore):
            with self.assertRaises(OSError):
                self.undo()
        self.assertEqual(content(self.game, self.names), self.new)
        self.assertEqual(content(self.save, self.names), self.before)
        self.undo()
        self.assertEqual(content(self.game, self.names), self.before)

    def test_changed_staged_file(self):
        stage = self.mod.stage
        def tamper(assets, dest):
            staged = stage(assets, dest)
            (dest / "gfx_y6.dll").write_bytes(b"edited")
            return staged
        with patch.object(self.mod, "stage", side_effect=tamper):
            with self.assertRaises(ValueError):
                self.restore()
        self.assertEqual(content(self.game, self.names), self.before)
        self.assertFalse(self.save.exists())

    def test_interrupted_undo_receipt_move(self):
        self.restore()
        rename = self.mod.os.rename
        def interrupt_after_move(src, dst):
            rename(src, dst)
            if src == self.save:
                raise KeyboardInterrupt
        with patch.object(self.mod.os, "rename", side_effect=interrupt_after_move):
            with self.assertRaises(KeyboardInterrupt):
                self.undo()
        self.assertEqual(content(self.game, self.names), self.new)
        self.assertEqual(content(self.save, self.names), self.before)
        self.undo()
        self.assertEqual(content(self.game, self.names), self.before)

    def test_verify_manifest_cannot_omit_a_module(self):
        (self.base / "release.json").write_text('{"files":{}}')
        with self.assertRaises(ValueError):
            self.restore()
        self.assertEqual(content(self.game, self.names), self.before)

if __name__ == "__main__":
    unittest.main()
