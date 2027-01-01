#!/usr/bin/env python3
"""Build File #1 natively on Windows x64 from an owned ISO, from source.

The Windows counterpart of tools/linux/build.py: the same pinned dependencies,
patches and local game generation, built with the pinned LLVM/MinGW UCRT
compiler. Players need nothing installed: the
compiler, CMake, Ninja, Git and the shader compiler are downloaded once from
their official releases, checked against pinned SHA-256 digests, and kept in
<build>/tools. Disc-derived code stays in build-windows/ (git-ignored).

--check builds everything that does not need a disc (CI): the tools, the
dependencies, the recompiler, the graphics library and the native libraries.
--cross DIR is for developers on Linux: it cross-compiles with an
llvm-mingw Linux toolchain in DIR and the system's cmake/ninja/git/glslang.
"""

import argparse
import hashlib
import importlib.util
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import urllib.request
import zipfile

ROOT = Path(__file__).resolve().parents[2]
# tools/linux/build.py holds the pinned revisions and patch logic shared by every
# source build; load it under its own name (both scripts are called build.py).
_spec = importlib.util.spec_from_file_location("reo_linux_build", ROOT / "tools/linux/build.py")
linux = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(linux)
run, sha = linux.run, linux.sha

# Official Windows x64 releases; digests are GitHub's published asset SHA-256.
TOOLS = {
    "llvm-mingw": ("https://github.com/mstorsjo/llvm-mingw/releases/download/20251216/"
                   "llvm-mingw-20251216-ucrt-x86_64.zip",
                   "2d96a4b758f7f8deaec5065833fe025aa53cfc5f704d0524002510984da0ccf4",
                   "llvm-mingw-20251216-ucrt-x86_64/bin"),
    "cmake": ("https://github.com/Kitware/CMake/releases/download/v3.31.10/cmake-3.31.10-windows-x86_64.zip",
              "13d1a463d7130df5339baedd63d8ae990aaf385062b2f42f372796143ae94086",
              "cmake-3.31.10-windows-x86_64/bin"),
    "ninja": ("https://github.com/ninja-build/ninja/releases/download/v1.13.2/ninja-win.zip",
              "07fc8261b42b20e71d1720b39068c2e14ffcee6396b76fb7a795fb460b78dc65", "."),
    "git": ("https://github.com/git-for-windows/git/releases/download/v2.56.1.windows.2/"
            "MinGit-2.56.1.2-64-bit.zip",
            "e9a9cad9be796c049d2bf709aadb728d85615011675b8e0c67548bda66f30d28", "cmd"),
    "glslang": ("https://github.com/KhronosGroup/glslang/releases/download/16.7.0/"
                "glslang-16.7.0-windows-x86_64-release.zip",
                "33ac52645145fe2f31f4d7bd451d9b5b8843a38d43efb8945aab49cc9fe28ae1", "bin"),
}
# Built from source: SPIRV-Tools publishes no Windows binaries (spirv-val validates shaders).
VULKAN_HEADERS = ("https://github.com/KhronosGroup/Vulkan-Headers.git",
                  "2cd90f9d20df57eac214c148f3aed885372ddcfe")  # v1.4.321
SPIRV_TOOLS = ("https://github.com/KhronosGroup/SPIRV-Tools.git",
               "340b4c41f92610d914abbf3754ba2354856a580f")  # v2026.5
SPIRV_HEADERS = ("https://github.com/KhronosGroup/SPIRV-Headers.git",
                 "fb1379425b16e58dcbdda7be0f8604a7f5cdce78")  # SPIRV-Tools v2026.5 DEPS
# Portable compile flags (exact floating point, wrapping overflow, no strict aliasing), plus the
# Windows 10 API level the runtime's DPI-aware window code needs.
FLAGS = ("-msse4.1 -fms-extensions -fno-fast-math -ffp-contract=off -fno-strict-aliasing "
         "-fwrapv -D_WIN32_WINNT=0x0A00 -DWINVER=0x0A00")
NATIVE_CAMERA_TARGETS = linux.NATIVE_CAMERA_TARGETS


def download(url, digest, target):
    """Fetch url to target, accepting it only if its SHA-256 is digest."""
    partial = target.with_name(target.name + ".part")
    print("Downloading", url, flush=True)
    with urllib.request.urlopen(url, timeout=120) as response, partial.open("wb") as out:
        shutil.copyfileobj(response, out, 1024 * 1024)
    actual = file_sha(partial)
    if actual != digest:
        partial.unlink()
        raise RuntimeError(f"{url} has SHA-256 {actual}, expected {digest}")
    partial.replace(target)


def file_sha(path):
    with Path(path).open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def tool(cache, name):
    """The folder holding a pinned tool's programs, downloaded and unpacked once."""
    url, digest, programs = TOOLS[name]
    folder = cache / f"{name}-{digest[:12]}"
    if not (folder / ".complete").is_file():
        cache.mkdir(parents=True, exist_ok=True)
        archive = cache / f"{name}-{digest[:12]}.zip"
        if not archive.is_file() or file_sha(archive) != digest:
            download(url, digest, archive)
        staging = Path(tempfile.mkdtemp(prefix=f"unpack-{name}-", dir=cache))
        with zipfile.ZipFile(archive) as content:
            for member in content.infolist():
                path = (staging / member.filename).resolve()
                if not path.is_relative_to(staging.resolve()):
                    raise RuntimeError(f"{name} archive entry escapes its folder: {member.filename}")
            content.extractall(staging)
        (staging / ".complete").write_text(digest + "\n")
        if folder.exists():
            shutil.rmtree(folder)
        staging.rename(folder)
        archive.unlink()
    return (folder / programs).resolve()


RUNTIME_DLLS = ("libc++.dll", "libunwind.dll", "libwinpthread-1.dll")


class Toolchain:
    """Programs and environment for the build: pinned downloads, or --cross on Linux."""

    def __init__(self, args, build):
        self.cross = args.cross
        self.env = dict(os.environ)
        if self.cross:
            prefix = Path(args.cross).resolve() / "bin"
            self.cc, self.cxx = prefix / "x86_64-w64-mingw32-clang", prefix / "x86_64-w64-mingw32-clang++"
            self.toolchain_file = build / "mingw-cross.cmake"
            self.toolchain_file.write_text("\n".join([
                "set(CMAKE_SYSTEM_NAME Windows)", "set(CMAKE_SYSTEM_PROCESSOR AMD64)",
                f'set(CMAKE_C_COMPILER "{self.cc.as_posix()}")',
                f'set(CMAKE_CXX_COMPILER "{self.cxx.as_posix()}")',
                f'set(CMAKE_RC_COMPILER "{(prefix / "x86_64-w64-mingw32-windres").as_posix()}")',
                f'set(CMAKE_FIND_ROOT_PATH "{(prefix.parent / "x86_64-w64-mingw32").as_posix()}")',
                "set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)", "set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)",
                "set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)", ""]))
            self.glslang = shutil.which("glslangValidator")
            self.spirv_val = shutil.which("spirv-val")
            self.runtime = prefix.parent / "x86_64-w64-mingw32/bin"
            return
        if sys.platform != "win32":
            raise SystemExit("Run on Windows x64, or cross-compile from Linux with --cross")
        cache = Path(args.tools).resolve() if args.tools else build / "tools"
        paths = {name: tool(cache, name) for name in TOOLS}
        self.env["PATH"] = os.pathsep.join([str(paths[name]) for name in
                                            ("llvm-mingw", "cmake", "ninja", "git", "glslang")] +
                                           [os.environ.get("PATH", "")])
        os.environ["PATH"] = self.env["PATH"]  # git for the shared dependency helpers
        self.cc, self.cxx = paths["llvm-mingw"] / "clang.exe", paths["llvm-mingw"] / "clang++.exe"
        self.runtime = paths["llvm-mingw"].parent / "x86_64-w64-mingw32/bin"
        self.toolchain_file = None
        self.glslang = paths["glslang"] / "glslang.exe"
        self.spirv_val = None  # built by shader_tools()

    def cmake(self, source, binary, *options):
        # CMake reads backslashes in -D values as escapes: give every path forward slashes.
        options = [str(o).replace("\\", "/") if str(o).startswith("-D") else o for o in options]
        compilers = ([f"-DCMAKE_TOOLCHAIN_FILE={self.toolchain_file}"] if self.toolchain_file else
                     [f"-DCMAKE_C_COMPILER={self.cc.as_posix()}", f"-DCMAKE_CXX_COMPILER={self.cxx.as_posix()}"])
        run("cmake", "-S", source, "-B", binary, "-G", "Ninja", "-DCMAKE_BUILD_TYPE=Release",
            *compilers, f"-DCMAKE_C_FLAGS={FLAGS}", f"-DCMAKE_CXX_FLAGS={FLAGS}", *options, env=self.env)

    def build(self, binary, jobs, *targets):
        run("cmake", "--build", binary, "--target", *targets, "--parallel", jobs, env=self.env)


def git_settings():
    # Patches must apply byte for byte, and deep dependency paths exceed MAX_PATH.
    settings = {"core.autocrlf": "false", "core.longpaths": "true"}
    os.environ["GIT_CONFIG_COUNT"] = str(len(settings))
    for index, (key, value) in enumerate(settings.items()):
        os.environ[f"GIT_CONFIG_KEY_{index}"], os.environ[f"GIT_CONFIG_VALUE_{index}"] = key, value


def shader_tools(tools, build, jobs):
    """Vulkan-Headers for the SDK version check and, on Windows, spirv-val from source."""
    headers = build / "vulkan-headers"
    linux.prepare(headers, *VULKAN_HEADERS)
    if tools.spirv_val:
        return headers
    spirv_headers, spirv_tools = build / "spirv-headers", build / "spirv-tools-source"
    linux.prepare(spirv_headers, *SPIRV_HEADERS)
    linux.prepare(spirv_tools, *SPIRV_TOOLS)
    binary = build / "spirv-tools"
    tools.cmake(spirv_tools, binary, f"-DSPIRV-Headers_SOURCE_DIR={spirv_headers}",
                "-DSPIRV_SKIP_TESTS=ON", "-DSPIRV_WERROR=OFF", "-DSPIRV_TOOLS_BUILD_STATIC=ON",
                f"-DPython3_EXECUTABLE={sys.executable}")
    tools.build(binary, jobs, "spirv-val")
    tools.spirv_val = binary / "tools/spirv-val.exe"
    return headers


def vulkan_options(tools, headers, minimum):
    return [f"-DVulkan_INCLUDE_DIR={(headers / 'include').as_posix()}",
            f"-DREO_GLSLANG_VALIDATOR={Path(tools.glslang).as_posix()}",
            f"-DREO_SPIRV_VAL={Path(tools.spirv_val).as_posix()}", f"-DREO_VULKAN_SDK_MIN={minimum}"]


def ps2recomp(tools, build, ps2, elfio, toml11, jobs, targets):
    binary = build / "ps2recomp"
    tools.cmake(ps2, binary, "-DPS2X_BUILD_RECOMP=ON", "-DPS2X_BUILD_RUNTIME=ON",
                "-DPS2X_BUILD_ANALYZER=OFF", "-DPS2X_BUILD_TEST=OFF", "-DPS2X_BUILD_STUDIO=OFF",
                "-DFETCHCONTENT_UPDATES_DISCONNECTED=ON", f"-DFETCHCONTENT_SOURCE_DIR_ELFIO={elfio}",
                f"-DFETCHCONTENT_SOURCE_DIR_TOML11={toml11}", *linux.fetched_options(build))
    tools.build(binary, jobs, *targets)
    return binary


def host_recompiler(build, ps2, elfio, toml11, jobs):
    """--cross: the game code is generated by a Linux build of the same recompiler
    (the Windows ps2_recomp.exe produces identical sources but needs Windows to run)."""
    binary = build / "ps2recomp-host"
    run("cmake", "-S", ps2, "-B", binary, "-G", "Ninja", "-DCMAKE_BUILD_TYPE=Release",
        "-DPS2X_BUILD_RECOMP=ON", "-DPS2X_BUILD_RUNTIME=OFF", "-DPS2X_BUILD_ANALYZER=OFF",
        "-DPS2X_BUILD_TEST=OFF", "-DPS2X_BUILD_STUDIO=OFF", "-DFETCHCONTENT_UPDATES_DISCONNECTED=ON",
        f"-DFETCHCONTENT_SOURCE_DIR_ELFIO={elfio}", f"-DFETCHCONTENT_SOURCE_DIR_TOML11={toml11}",
        *linux.fetched_options(build))
    run("cmake", "--build", binary, "--target", "ps2_recomp", "--parallel", jobs)
    return binary / "ps2xRecomp/ps2_recomp"


def link_generated(metadata, generated):
    """Point recomp/config/output* at the generated sources. Windows uses directory
    junctions, which need no administrator rights or Developer Mode (symlinks do)."""
    if sys.platform != "win32":
        return linux.link_generated(metadata, generated)
    import _winapi
    for name in ("output", "output_extra", "output_overlay", "output_ovl"):
        link, target = metadata / name, generated / name
        if link.exists() or link.is_junction():
            if not link.is_junction() or Path(os.readlink(link)).resolve() != target.resolve():
                raise RuntimeError(f"Existing generated directory preserved: {link}")
        else:
            target.mkdir(parents=True, exist_ok=True)
            _winapi.CreateJunction(str(target), str(link))


def graphics(args, tools, build, gs):
    binary = build / "graphics"
    tools.cmake(ROOT / "tools/parallel_gs_check", binary, f"-DPARALLEL_GS_SOURCE={gs}")
    tools.build(binary, args.jobs, "parallel_gs_check")
    return binary


def native(args, tools, build):
    binary = build / "native"
    tools.cmake(ROOT / "game/native", binary, "-DBUILD_TESTING=OFF")
    tools.build(binary, args.jobs, *NATIVE_CAMERA_TARGETS)
    return binary


def check(args, tools, build, ps2, gs, elfio, toml11):
    # The runtime needs catalogues generated from the disc, so only the recompiler builds here.
    ps2recomp(tools, build, ps2, elfio, toml11, args.jobs, ["ps2_recomp"])
    graphics(args, tools, build, gs)
    native(args, tools, build)
    print("Windows source build check passed (no disc needed):", build)


def build_file1(args, tools, build, ps2, gs, elfio, toml11, headers):
    disc = (linux.imported_disc(args.disc) if args.disc
            else linux.import_iso(args.iso, linux.disc_imports(build, ROOT / "build-windows")))
    elf = disc / "SLUS_207.65"
    metadata = ROOT / "recomp/config"
    run(sys.executable, ROOT / "tools/local_build/generate_catalogues.py", "--elf", elf,
        "--manifest", metadata / "local_source_catalogues.json", "--output",
        ps2 / "ps2xRuntime/src/lib/local_source_catalogues")
    recomp_build = ps2recomp(tools, build, ps2, elfio, toml11, args.jobs, ["ps2_recomp", "ps2_runtime"])
    graphics_build = graphics(args, tools, build, gs)
    if not tools.cross:
        run(graphics_build / "parallel_gs_check.exe", linux.fresh_folder(build, "parallel-gs-controls"))
    recompiler = (host_recompiler(build, ps2, elfio, toml11, args.jobs) if tools.cross
                  else recomp_build / "ps2xRecomp/ps2_recomp.exe")
    generated = build / "generated"
    if generated.exists():
        linux.verify_generated(generated, elf, recompiler)
    else:
        linux.generate(recompiler, disc, metadata, generated, args.jobs)
    linux.apply_plan(elf, generated, metadata / "local_source_recipes.json", ROOT)
    link_generated(metadata, generated)
    linux.generate_queue(elf, metadata / "local_queue_control.json",
                         ROOT / "tools/parallel_gs_backend/resident_geometry/upstream/queue_control_body.inc")
    vu = build / "vu"
    if not vu.exists():
        linux.reconstruct(elf, metadata / "local_vu_images.json", vu)
    whole = vu / "whole-registered"
    if not whole.exists():
        run(sys.executable, ROOT / "tools/vu_whole_aot/generate.py", "--collection", vu, "--out", whole)
    native_build = native(args, tools, build)
    tools.cmake(ROOT, build / "game", f"-DREO_WINDOWS_NATIVE_DIR={native_build}",
                f"-DPS2RECOMP_BUILD={recomp_build}", f"-DREO_RECOMP_CONFIG_ROOT={generated}",
                "-DREO_BUILD_GPU_GS=ON", f"-DREO_PARALLEL_GS_SOURCE={gs}",
                f"-DREO_PARALLEL_GS_BUILD={graphics_build}", "-DREO_RECOMP_PCH=ON",
                f"-DREO_VU_SPECIALIZED_SOURCE={vu / 'specialized/reo_vu_specialized_generated.cpp'}",
                f"-DREO_VU_WHOLE_SOURCE={whole / 'reo_vu_whole_registered_generated.cpp'}",
                *vulkan_options(tools, headers, args.vulkan_min))
    tools.build(build / "game", args.jobs, "reo_recomp")
    executable = build / "game/recomp/reo_recomp.exe"
    # The game links the compiler's C++ runtime as DLLs; the launcher copies them from beside the
    # game into its run folder (launcher/GameSession.cs).
    for name in RUNTIME_DLLS:
        shutil.copyfile(tools.runtime / name, executable.parent / name)
    record = {
        "format": 1, "iso": str(args.iso.resolve()), "data": str(disc),
        "executable": str(executable), "executableSha256": sha(executable.read_bytes()),
        "toolchain": "llvm-mingw-20251216-ucrt", "gameplayValidated": False, "performanceMeasured": False}
    # The launcher reads build-windows/native-build.json (launcher/shared/PlatformPaths.cs).
    (build / "native-build.json").write_text(json.dumps(record, indent=2))
    print("Windows build complete:", executable)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--iso", type=Path)
    parser.add_argument("--jobs", type=int,
                        help="compile jobs at once (default: threads minus two, fewer when memory is low)")
    parser.add_argument("--build", type=Path, default=ROOT / "build-windows")
    parser.add_argument("--tools", type=Path, help="tool download cache (default: <build>/tools)")
    parser.add_argument("--vulkan-min", default="1.4.304")
    parser.add_argument("--deps-only", action="store_true", help="fetch tools and dependencies, then stop")
    parser.add_argument("--check", action="store_true", help="build everything that needs no disc (CI)")
    parser.add_argument("--cross", type=Path, help="developer: llvm-mingw Linux toolchain to cross-compile with")
    parser.add_argument("--disc", type=Path,
                        help="the disc from --iso, already imported (a data folder, such as the launcher's): "
                             "built from instead of importing the disc again")
    args = parser.parse_args()
    if sys.version_info < (3, 11):
        parser.error("The Windows build requires Python 3.11 or newer")
    if args.jobs is not None and args.jobs < 1:
        parser.error("--jobs must be positive")
    args.jobs = linux.choose_jobs(args.jobs)
    if not (args.deps_only or args.check or args.iso):
        parser.error("--iso is required (the supported NTSC-U File #1 v2.00 disc)")
    if args.disc and not args.iso:
        parser.error("--disc needs --iso, the disc it was imported from")
    if args.cross:
        missing = [t for t in ("git", "cmake", "ninja", "glslangValidator", "spirv-val") if not shutil.which(t)]
        if missing:
            parser.error("Missing developer tools for --cross: " + ", ".join(missing))
    build = args.build.resolve()
    build.mkdir(parents=True, exist_ok=True)
    git_settings()
    tools = Toolchain(args, build)
    ps2, gs, elfio, toml11 = linux.prepare_dependencies(build)
    headers = shader_tools(tools, build, args.jobs)
    if args.deps_only:
        print("Tools and dependencies prepared in", build)
        return
    if args.check:
        check(args, tools, build, ps2, gs, elfio, toml11)
    else:
        build_file1(args, tools, build, ps2, gs, elfio, toml11, headers)


if __name__ == "__main__":
    main()
