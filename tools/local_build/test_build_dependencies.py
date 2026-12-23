"""The source build keeps what it downloads and copies small: dependencies are fetched at their
pinned commits without history, and a release package builds from the launcher's disc copy
(--disc) instead of importing a second one."""

import hashlib
import importlib.util
from pathlib import Path
import re
import subprocess
import sys
import tempfile
import unittest
from unittest import mock

ROOT = Path(__file__).resolve().parents[2]


def load(name, path):
    spec = importlib.util.spec_from_file_location(name, path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


linux = load("reo_linux_build", ROOT / "tools/linux/build.py")
# prepare() and fetch_pinned() live in the macOS build script, which the Linux one imports.
shared = sys.modules[linux.prepare.__module__]


class FetchTests(unittest.TestCase):
    def test_a_new_dependency_is_fetched_at_its_pin_without_history(self):
        with tempfile.TemporaryDirectory() as scratch, mock.patch.object(shared, "run") as run:
            path = Path(scratch) / "dep"
            shared.fetch_pinned(path, "https://example.invalid/dep.git", "a" * 40)
        commands = [call.args for call in run.call_args_list]
        self.assertEqual(commands, [
            ("git", "init", "--quiet"),
            ("git", "remote", "add", "origin", "https://example.invalid/dep.git"),
            ("git", "fetch", "--depth", "1", "origin", "a" * 40),
            ("git", "checkout", "--quiet", "--detach", "a" * 40)])
        self.assertTrue(all(call.kwargs["cwd"] == path for call in run.call_args_list))

    def test_a_server_that_refuses_one_commit_gets_a_full_fetch(self):
        def refuse_shallow(*args, **kwargs):
            if "--depth" in args:
                raise subprocess.CalledProcessError(128, args)
        with tempfile.TemporaryDirectory() as scratch, mock.patch.object(shared, "run", side_effect=refuse_shallow) as run:
            shared.fetch_pinned(Path(scratch) / "dep", "https://example.invalid/dep.git", "b" * 40)
        commands = [call.args for call in run.call_args_list]
        self.assertIn(("git", "fetch", "origin"), commands)
        self.assertEqual(commands[-1], ("git", "checkout", "--quiet", "--detach", "b" * 40))

    def test_prepare_uses_the_shallow_fetch_for_a_new_checkout(self):
        with tempfile.TemporaryDirectory() as scratch, \
                mock.patch.object(shared, "fetch_pinned") as fetch, \
                mock.patch.object(shared.subprocess, "check_output", return_value=b"c" * 40 + b"\n"):
            path = Path(scratch) / "dep"
            shared.prepare(path, "https://example.invalid/dep.git", "c" * 40)
        fetch.assert_called_once_with(path, "https://example.invalid/dep.git", "c" * 40)

    def test_every_dependency_and_submodule_is_fetched_without_history(self):
        with tempfile.TemporaryDirectory() as scratch, \
                mock.patch.object(linux, "prepare") as prepare, \
                mock.patch.object(linux, "prepare_patched"), \
                mock.patch.object(linux, "run") as run:
            build = Path(scratch)
            linux.prepare_dependencies(build)
        prepared = {call.args[0]: call.args[1:3] for call in prepare.call_args_list}
        for name, (url, pin, _tag) in linux.FETCHED.items():
            self.assertEqual(prepared[build / f"ps2recomp/_deps/{name.lower()}-src"], (url, pin))
        submodules = [call.args for call in run.call_args_list if call.args[1] == "submodule"]
        self.assertEqual(len(submodules), 2)
        self.assertTrue(all(args[2:6] == ("update", "--init", "--depth", "1") for args in submodules))

    def test_cmake_uses_the_fetched_sources_instead_of_cloning_again(self):
        args = mock.Mock(jobs=2)
        with tempfile.TemporaryDirectory() as scratch, mock.patch.object(linux, "run") as run:
            build = Path(scratch)
            linux.ps2recomp(args, build, build / "ps2", build / "elfio", build / "toml11", {}, ["ps2_recomp"])
        configure = run.call_args_list[0].args
        for name in linux.FETCHED:
            self.assertIn(f"-DFETCHCONTENT_SOURCE_DIR_{name}={build / f'ps2recomp/_deps/{name.lower()}-src'}", configure)

    def test_pins_are_the_tags_ps2recomp_names(self):
        declared = {}
        for cmake in ("ps2xRecomp/CMakeLists.txt", "ps2xRuntime/CMakeLists.txt"):
            path = ROOT / "third_party/PS2Recomp" / cmake
            if not path.is_file():
                self.skipTest("third_party/PS2Recomp is not checked out")
            for name, tag in re.findall(r"FetchContent_Declare\(\s*(\w+)\s+GIT_REPOSITORY\s+\S+\s+GIT_TAG\s+\"?([\w.]+)\"?",
                                        path.read_text()):
                declared[name.upper()] = tag
        for name, (_url, _pin, tag) in linux.FETCHED.items():
            self.assertEqual(declared.get(name), tag, f"PS2Recomp now asks for another {name}: update FETCHED")


class ImportedDiscTests(unittest.TestCase):
    def disc(self, scratch, program=b"program", bin_name="BIN"):
        folder = Path(scratch) / "data"
        folder.mkdir()
        (folder / "SLUS_207.65").write_bytes(program)
        if bin_name:
            (folder / bin_name).mkdir()
        return folder

    def test_the_launchers_disc_copy_is_used_as_it_is(self):
        expected = hashlib.sha256(b"program").hexdigest()
        with tempfile.TemporaryDirectory() as scratch, mock.patch.dict(linux.GAMES["file1"], {"sha256": expected}):
            folder = self.disc(scratch, bin_name="bin")
            self.assertEqual(linux.imported_disc(folder), folder.resolve())

    def test_another_program_or_a_missing_overlay_folder_is_refused(self):
        expected = hashlib.sha256(b"program").hexdigest()
        with mock.patch.dict(linux.GAMES["file1"], {"sha256": expected}):
            with tempfile.TemporaryDirectory() as scratch:
                with self.assertRaisesRegex(RuntimeError, "another game program"):
                    linux.imported_disc(self.disc(scratch, program=b"other"))
            with tempfile.TemporaryDirectory() as scratch:
                with self.assertRaisesRegex(RuntimeError, "no BIN"):
                    linux.imported_disc(self.disc(scratch, bin_name=None))
            with tempfile.TemporaryDirectory() as scratch:
                with self.assertRaisesRegex(RuntimeError, "has no SLUS_207.65"):
                    linux.imported_disc(Path(scratch))

    @unittest.skipUnless(sys.platform == "linux", "the Linux build runs only on Linux")
    def test_disc_needs_the_iso_it_came_from(self):
        result = subprocess.run([sys.executable, ROOT / "tools/linux/build.py", "--deps-only", "--disc", "/nowhere"],
                                capture_output=True, text=True)
        self.assertEqual(result.returncode, 2)
        self.assertIn("--disc needs --iso", result.stderr)


if __name__ == "__main__":
    unittest.main()
