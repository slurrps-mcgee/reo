"""Tests for tools/windows/build.py's pinned tool downloads (run anywhere: no network)."""

import hashlib
import importlib.util
import io
from pathlib import Path
import tempfile
import unittest
from unittest import mock
import zipfile

_spec = importlib.util.spec_from_file_location("reo_windows_build", Path(__file__).with_name("build.py"))
build = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(build)


def archive(members):
    data = io.BytesIO()
    with zipfile.ZipFile(data, "w") as content:
        for name, text in members.items():
            content.writestr(name, text)
    return data.getvalue()


class Response(io.BytesIO):
    def __enter__(self):
        return self

    def __exit__(self, *error):
        self.close()


class ToolDownloadTests(unittest.TestCase):
    def setUp(self):
        self.directory = tempfile.TemporaryDirectory()
        self.addCleanup(self.directory.cleanup)
        self.cache = Path(self.directory.name) / "tools"

    def pin(self, payload, programs="bin"):
        digest = hashlib.sha256(payload).hexdigest()
        return mock.patch.dict(build.TOOLS, {"fake": ("https://example.invalid/fake.zip", digest, programs)})

    def test_every_pin_is_an_https_release_with_a_sha256(self):
        for name, (url, digest, programs) in build.TOOLS.items():
            self.assertTrue(url.startswith("https://github.com/"), name)
            self.assertRegex(digest, r"^[0-9a-f]{64}$", name)
            self.assertTrue(programs)

    def test_tool_is_downloaded_verified_unpacked_and_reused(self):
        payload = archive({"bin/tool.exe": "binary"})
        with self.pin(payload), mock.patch.object(build.urllib.request, "urlopen",
                                                  return_value=Response(payload)) as fetch:
            folder = build.tool(self.cache, "fake")
            self.assertEqual((folder / "tool.exe").read_text(), "binary")
            self.assertEqual(build.tool(self.cache, "fake"), folder)
        self.assertEqual(fetch.call_count, 1)
        self.assertEqual([p.name for p in self.cache.iterdir()], [folder.parent.name])

    def test_a_download_with_the_wrong_sha256_is_refused_and_removed(self):
        payload = archive({"bin/tool.exe": "binary"})
        with self.pin(payload), mock.patch.object(build.urllib.request, "urlopen",
                                                  return_value=Response(payload + b"tampered")):
            with self.assertRaisesRegex(RuntimeError, "expected"):
                build.tool(self.cache, "fake")
        self.assertEqual(list(self.cache.iterdir()), [])

    def test_an_archive_entry_outside_its_folder_is_refused(self):
        payload = archive({"../escape.txt": "x"})
        with self.pin(payload), mock.patch.object(build.urllib.request, "urlopen",
                                                  return_value=Response(payload)):
            with self.assertRaisesRegex(RuntimeError, "escapes"):
                build.tool(self.cache, "fake")
        self.assertFalse((self.cache / "escape.txt").exists())

    def test_cmake_paths_use_forward_slashes(self):
        toolchain = build.Toolchain.__new__(build.Toolchain)
        toolchain.toolchain_file, toolchain.env = None, {}
        toolchain.cc, toolchain.cxx = Path("C:/llvm/bin/clang.exe"), Path("C:/llvm/bin/clang++.exe")
        with mock.patch.object(build, "run") as run:
            toolchain.cmake("src", "out", "-DSPIRV-Headers_SOURCE_DIR=D:\\a\\headers", "--fresh")
        command = [str(part) for part in run.call_args.args]
        self.assertIn("-DSPIRV-Headers_SOURCE_DIR=D:/a/headers", command)
        self.assertIn("--fresh", command)


if __name__ == "__main__":
    unittest.main()
