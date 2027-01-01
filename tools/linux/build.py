#!/usr/bin/env python3
"""Build File #1 natively on Linux x86-64 from an owned ISO (development only).

Mirrors tools/macos/build.py: the same pinned dependencies, runtime patches and
local game generation, with Linux choices for presentation (Vulkan through an
X11 surface, which also runs under XWayland), input (raylib/GLFW keyboard, SDL2
game controllers) and compilers (clang). The modern camera links a Release build
of game/native. Disc-derived code stays in git-ignored locations
(build-linux/ and the recomp/config/output* links).

--check builds everything that does not need a disc (CI), like
tools/windows/build.py --check: the recompiler, the graphics library and the
native gameplay libraries. --deps-only stops after fetching and patching.

--disc builds from a copy of the disc that is already imported (the launcher
passes its own in a release package) instead of importing --iso again.
Dependencies are fetched at their pinned commits without history.
"""

import argparse
import json
import os
from pathlib import Path
import platform
import shutil
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[2]
sys.path[:0] = [str(ROOT / "tools/local_build"), str(ROOT / "tools/macos")]
# Pinned revisions and the patch/receipt logic are shared with the macOS developer build.
from build import (ELFIO_PIN, GS_PIN, PS2_PIN, TOML11_PIN,  # noqa: E402
                   prepare, run, sha, source_state)
from generate_game import GAMES, generate  # noqa: E402
from generate_queue_control import generate as generate_queue  # noqa: E402
from import_iso import import_iso  # noqa: E402
from reconstruct_vu import reconstruct  # noqa: E402
from source_recipes import apply_plan  # noqa: E402

GRANITE_PIN = "16e7395f6a4858c1783dbf6f521f90b9d5f82ac5"
# PS2Recomp downloads these with CMake FetchContent, which keeps each one's whole history
# (raylib's is about 400 MB). The build fetches the same tagged commits itself, without history,
# and points FetchContent at them (fetched_sources). FetchContent name: (repository, commit, tag).
FETCHED = {
    "RAYLIB": ("https://github.com/raysan5/raylib.git", "c1ab645ca298a2801097931d1079b10ff7eb9df8", "5.5"),
    "FMT": ("https://github.com/fmtlib/fmt.git", "407c905e45ad75fc29bf0f9bb7c5c2fd3475976f", "12.1.0"),
    "RABBITIZER": ("https://github.com/Decompollaborate/rabbitizer.git",
                   "d5804fa488474830a47fbf9f3693048ec1e45589", "1.14.3"),
}
TOOLS = ("git", "cmake", "ninja", "clang", "clang++", "glslangValidator", "spirv-val")
# The shaders are compiled only with the game, so the no-disc check needs no shader tools.
CHECK_TOOLS = ("git", "cmake", "ninja", "clang", "clang++")
# game/native libraries behind the modern camera (recomp/overrides/native_camera and
# native_gameplay adapters); their dependencies build with them.
NATIVE_CAMERA_TARGETS = ("reo_native_gameplay_scenario", "reo_native_gameplay_world",
                         "reo_native_gameplay_actors")


def compilers():
    return {"CC": shutil.which("clang"), "CXX": shutil.which("clang++")}


GIB = 1024 ** 3
# One compile job may use this much memory: a unity batch of generated sources compiles in
# 0.5-1 GB (recomp/CMakeLists.txt), the larger unmerged files more. The reserve stays free
# for the desktop and the linker.
JOB_MEMORY, MEMORY_RESERVE = 3 * GIB // 2, 2 * GIB


def available_memory():
    """Physical memory free for new work in bytes (swap is not counted), or None if unknown."""
    if sys.platform == "win32":
        import ctypes

        class Status(ctypes.Structure):
            _fields_ = [("length", ctypes.c_ulong), ("load", ctypes.c_ulong),
                        ("total_physical", ctypes.c_ulonglong), ("available_physical", ctypes.c_ulonglong),
                        ("total_page_file", ctypes.c_ulonglong), ("available_page_file", ctypes.c_ulonglong),
                        ("total_virtual", ctypes.c_ulonglong), ("available_virtual", ctypes.c_ulonglong),
                        ("available_extended_virtual", ctypes.c_ulonglong)]
        status = Status(length=ctypes.sizeof(Status))
        return status.available_physical if ctypes.windll.kernel32.GlobalMemoryStatusEx(ctypes.byref(status)) else None
    try:
        with open("/proc/meminfo") as meminfo:
            for line in meminfo:
                if line.startswith("MemAvailable:"):
                    return int(line.split()[1]) * 1024
    except (OSError, ValueError, IndexError):
        pass
    return None


def default_jobs(processors=None, available=None):
    """Compile jobs to run at once: one per thread but two, and no more than free memory holds
    at JOB_MEMORY each, so a build cannot run the machine out of memory. --jobs overrides it."""
    processors = processors or os.cpu_count() or 4
    jobs = max(1, processors - 2)
    if available is not None:
        jobs = min(jobs, (available - MEMORY_RESERVE) // JOB_MEMORY)
    return max(1, int(jobs))


def choose_jobs(requested):
    """--jobs as given, or default_jobs() for this machine, printed so a slow build explains itself."""
    if requested is not None:
        return requested
    available = available_memory()
    jobs = default_jobs(available=available)
    free = f"{available / GIB:.1f} GiB free memory" if available is not None else "free memory unknown"
    print(f"Compile jobs: {jobs} ({os.cpu_count() or 4} threads, {free}; --jobs overrides)", flush=True)
    return jobs


def disc_imports(build, default):
    """Where the disc import (about 4 GB) is kept. In a git worktree building into its default
    folder, that is the main checkout's (<checkout>/build-linux/imports), so the checkout and all of
    its worktrees share one copy; the launcher's runtime checks read the same copy through
    native-build.json. Anywhere else (the main checkout, --build elsewhere, a release package's
    unpacked source) it is the build folder's own imports/."""
    own = build / "imports"
    if build != default.resolve():
        return own
    try:
        common = Path(subprocess.check_output(
            ["git", "rev-parse", "--path-format=absolute", "--git-common-dir"],
            cwd=ROOT, text=True, stderr=subprocess.DEVNULL).strip())
    except (OSError, subprocess.CalledProcessError):
        return own
    checkout = common.parent
    if common.name != ".git" or checkout.resolve() == ROOT or not (checkout / "tools/linux/build.py").is_file():
        return own
    return checkout / default.name / "imports"


def imported_disc(folder):
    """--disc: a copy of the disc that is already imported (its data folder, such as the
    launcher's). The build reads only the game program and the BIN overlays from the disc, so it
    uses this copy instead of importing a second one (about 4 GB)."""
    folder = Path(folder).resolve()
    profile = GAMES["file1"]
    elf = folder / profile["elf"]
    if not elf.is_file():
        raise RuntimeError(f"--disc has no {profile['elf']}: {folder}")
    if sha(elf.read_bytes()) != profile["sha256"]:
        raise RuntimeError(f"--disc holds another game program than the supported File #1 v2.00 disc: {elf}")
    if not any(p.is_dir() and p.name.upper() == "BIN" for p in folder.iterdir()):
        raise RuntimeError(f"--disc has no BIN overlay folder: {folder}")
    return folder


def fetched_sources(build):
    """Where the dependencies in FETCHED are fetched (beside toml11, where FetchContent would put
    them), and the CMake options that make FetchContent use them."""
    return {name: build / f"ps2recomp/_deps/{name.lower()}-src" for name in FETCHED}


def fetched_options(build):
    return [f"-DFETCHCONTENT_SOURCE_DIR_{name}={path}" for name, path in fetched_sources(build).items()]


def fresh_folder(build, name):
    """build/name, emptied: a build reuses one folder instead of making a new one each run.
    Builds before this left a name-<random> folder every run; those are removed too."""
    for old in build.glob(name + "-*"):
        if old.is_dir() and not old.is_symlink():
            shutil.rmtree(old)
    folder = build / name
    if folder.is_symlink() or folder.is_file():
        folder.unlink()
    elif folder.exists():
        shutil.rmtree(folder)
    folder.mkdir()
    return folder


APPLIED = "reo-linux-applied-patches"


def prepare_patched(path, url, pin, patch_directory):
    """prepare(), and after the patch series changed (a pull), undo the series recorded
    when it was applied here and apply the current one. Local edits to the dependency
    still stop the build: undoing needs the tree exactly as the recorded series left it."""
    patches = sorted(patch_directory.glob("*.patch"))
    identity = sha(b"".join(p.name.encode() + p.read_bytes() for p in patches))
    if (path / ".git").exists():
        git_directory = Path(subprocess.check_output(
            ["git", "rev-parse", "--absolute-git-dir"], cwd=path).decode().strip())
        receipt, recorded = git_directory / "reo-macos-patches.json", git_directory / APPLIED
        saved = json.loads(receipt.read_text()) if receipt.exists() else None
        if saved and saved["patches"] != identity:
            applied = sorted(recorded.glob("*.patch")) if recorded.is_dir() else []
            if not applied or saved["source"] != source_state(path, applied):
                raise RuntimeError(f"Patches for {path} changed and its sources differ from the series "
                                   "applied earlier; preserve local edits, then clean that checkout")
            print(f"Patch series changed: re-applying to {path}", flush=True)
            for patch in reversed(applied):
                payload = patch.read_bytes().replace(b"\r\n", b"\n")
                run("git", "apply", "-R", "--check", "-", cwd=path, input=payload)
                run("git", "apply", "-R", "-", cwd=path, input=payload)
            if subprocess.run(["git", "diff", "--quiet"], cwd=path).returncode:
                raise RuntimeError(f"{path} is not clean after undoing the earlier patch series")
            for patch in patches:
                payload = patch.read_bytes().replace(b"\r\n", b"\n")
                run("git", "apply", "--check", "-", cwd=path, input=payload)
                run("git", "apply", "-", cwd=path, input=payload)
            receipt.write_text(json.dumps({"patches": identity, "source": source_state(path, patches)}, indent=2))
    prepare(path, url, pin, patch_directory)
    git_directory = Path(subprocess.check_output(
        ["git", "rev-parse", "--absolute-git-dir"], cwd=path).decode().strip())
    recorded = git_directory / APPLIED
    if sorted(p.name for p in recorded.glob("*.patch")) != [p.name for p in patches] or any(
            (recorded / p.name).read_bytes() != p.read_bytes() for p in patches):
        shutil.rmtree(recorded, ignore_errors=True)
        recorded.mkdir()
        for patch in patches:
            shutil.copyfile(patch, recorded / patch.name)


def prepare_dependencies(build):
    ps2 = ROOT / "third_party/PS2Recomp"
    gs = build / "parallel-gs-source"
    elfio = build / "elfio-source"
    prepare_patched(ps2, "https://github.com/sp00nznet/PS2Recomp.git", PS2_PIN,
                    ROOT / "third_party/patches/ps2recomp")
    prepare_patched(gs, "https://github.com/Arntzen-Software/parallel-gs.git", GS_PIN,
                    ROOT / "third_party/patches/parallel-gs")
    # Submodules at their recorded commits only, like prepare(): no history.
    run("git", "submodule", "update", "--init", "--depth", "1", "Granite", cwd=gs)
    granite = gs / "Granite"
    prepare_patched(granite, "https://github.com/Themaister/Granite.git", GRANITE_PIN,
                    ROOT / "third_party/patches/granite")
    run("git", "submodule", "update", "--init", "--depth", "1", "third_party/khronos/vulkan-headers",
        "third_party/volk", "third_party/rapidjson", "third_party/stb/stb", cwd=granite)
    prepare(elfio, "https://github.com/serge1/ELFIO.git", ELFIO_PIN)
    toml11 = build / "ps2recomp/_deps/toml11-src"
    prepare(toml11, "https://github.com/ToruNiina/toml11.git", TOML11_PIN)
    for name, path in fetched_sources(build).items():
        prepare(path, *FETCHED[name][:2])
    return ps2, gs, elfio, toml11


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--iso", type=Path)
    parser.add_argument("--jobs", type=int,
                        help="compile jobs at once (default: threads minus two, fewer when memory is low)")
    parser.add_argument("--build", type=Path, default=ROOT / "build-linux")
    parser.add_argument("--disc", type=Path,
                        help="the disc from --iso, already imported (a data folder, such as the launcher's): "
                             "built from instead of importing the disc again")
    parser.add_argument("--vulkan-min", default="1.4.304",
                        help="oldest Vulkan SDK (glslang/spirv-val) accepted for shader compilation")
    parser.add_argument("--deps-only", action="store_true",
                        help="fetch and patch the pinned dependencies, then stop")
    parser.add_argument("--check", action="store_true", help="build everything that needs no disc (CI)")
    args = parser.parse_args()
    if sys.platform != "linux" or platform.machine() not in ("x86_64", "AMD64"):
        parser.error("Run natively on Linux x86-64")
    if sys.version_info < (3, 11):
        parser.error("The developer build requires Python 3.11 or newer")
    if args.jobs is not None and args.jobs < 1:
        parser.error("--jobs must be positive")
    if args.deps_only and args.check:
        parser.error("Choose --deps-only or --check")
    if not (args.deps_only or args.check or args.iso):
        parser.error("--iso is required (the supported NTSC-U File #1 v2.00 disc)")
    if args.disc and not args.iso:
        parser.error("--disc needs --iso, the disc it was imported from")
    needed = ("git",) if args.deps_only else CHECK_TOOLS if args.check else TOOLS
    missing = [tool for tool in needed if not shutil.which(tool)]
    if missing:
        parser.error("Missing developer tools: " + ", ".join(missing) +
                     " (Fedora: sudo dnf install clang glslang spirv-tools vulkan-headers vulkan-loader-devel)")
    build = args.build.resolve()
    build.mkdir(parents=True, exist_ok=True)
    ps2, gs, elfio, toml11 = prepare_dependencies(build)
    if args.deps_only:
        print("Dependencies prepared in", build)
        return
    args.jobs = choose_jobs(args.jobs)
    if args.check:
        check(args, build, ps2, gs, elfio, toml11)
        return
    build_file1(args, build, ps2, gs, elfio, toml11)


def link_generated(metadata, generated):
    # Authored instrumentation retains its reviewed relative include paths (git-ignored links).
    for name in ("output", "output_extra", "output_overlay", "output_ovl"):
        link = metadata / name
        target = generated / name
        if link.exists() or link.is_symlink():
            if not link.is_symlink() or link.resolve() != target:
                raise RuntimeError(f"Existing generated directory preserved: {link}")
        else:
            link.symlink_to(target, target_is_directory=True)


def verify_generated(generated, elf, recompiler):
    record = json.loads((generated / "generation.json").read_text())
    if record["elfSha256"] != sha(elf.read_bytes()) or record["recompilerSha256"] != sha(recompiler.read_bytes()):
        raise RuntimeError("Generated sources belong to a different disc or recompiler; "
                           "preserve them and use a fresh build directory")
    for item in record["files"]:
        if sha((generated / item["path"]).read_bytes()) != item["sha256"]:
            raise RuntimeError("Generated source changed: " + item["path"])


def ps2recomp(args, build, ps2, elfio, toml11, env, targets):
    run("cmake", "-S", ps2, "-B", build / "ps2recomp", "-G", "Ninja",
        "-DCMAKE_BUILD_TYPE=Release", "-DPS2X_LINUX_XLIB_PRESENT=ON",
        "-DPS2X_BUILD_RECOMP=ON", "-DPS2X_BUILD_RUNTIME=ON",
        "-DPS2X_BUILD_ANALYZER=OFF", "-DPS2X_BUILD_TEST=OFF", "-DPS2X_BUILD_STUDIO=OFF",
        # The game links raylib statically; GLFW is pinned to X11 at run time (XWayland on Wayland).
        "-DGLFW_BUILD_WAYLAND=OFF", "-DGLFW_BUILD_X11=ON",
        # The runtime uses SSE4.1 intrinsics, which MSVC allows without a flag.
        "-DCMAKE_C_FLAGS=-msse4.1", "-DCMAKE_CXX_FLAGS=-msse4.1",
        "-DFETCHCONTENT_UPDATES_DISCONNECTED=ON", f"-DFETCHCONTENT_SOURCE_DIR_ELFIO={elfio}",
        f"-DFETCHCONTENT_SOURCE_DIR_TOML11={toml11}", *fetched_options(build), env=env)
    run("cmake", "--build", build / "ps2recomp", "--target", *targets, "--parallel", args.jobs)


def graphics(args, build, gs, env):
    run("cmake", "-S", ROOT / "tools/parallel_gs_check", "-B", build / "graphics", "-G", "Ninja",
        "-DCMAKE_BUILD_TYPE=Release", f"-DPARALLEL_GS_SOURCE={gs}", env=env)
    run("cmake", "--build", build / "graphics", "--target", "parallel_gs_check", "--parallel", args.jobs)


def native_libraries(args, build, env):
    native = build / "native"
    run("cmake", "-S", ROOT / "game/native", "-B", native, "-G", "Ninja",
        "-DCMAKE_BUILD_TYPE=Release", "-DBUILD_TESTING=OFF", env=env)
    run("cmake", "--build", native, "--target", *NATIVE_CAMERA_TARGETS, "--parallel", args.jobs)
    return native


def check(args, build, ps2, gs, elfio, toml11):
    # The runtime needs catalogues generated from the disc, so only the recompiler builds here.
    # The graphics check is built but not run: it needs a Vulkan GPU.
    env = dict(os.environ, **compilers())
    ps2recomp(args, build, ps2, elfio, toml11, env, ["ps2_recomp"])
    graphics(args, build, gs, env)
    native_libraries(args, build, env)
    print("Linux source build check passed (no disc needed):", build)


def build_file1(args, build, ps2, gs, elfio, toml11):
    env = dict(os.environ, **compilers())
    disc = imported_disc(args.disc) if args.disc else import_iso(args.iso, disc_imports(build, ROOT / "build-linux"))
    elf = disc / "SLUS_207.65"
    metadata = ROOT / "recomp/config"
    run(sys.executable, ROOT / "tools/local_build/generate_catalogues.py", "--elf", elf,
        "--manifest", metadata / "local_source_catalogues.json", "--output",
        ps2 / "ps2xRuntime/src/lib/local_source_catalogues")
    ps2recomp(args, build, ps2, elfio, toml11, env, ["ps2_recomp", "ps2_runtime"])
    graphics(args, build, gs, env)
    run(build / "graphics/parallel_gs_check", fresh_folder(build, "parallel-gs-controls"))
    recompiler = build / "ps2recomp/ps2xRecomp/ps2_recomp"
    generated = build / "generated"
    if generated.exists():
        verify_generated(generated, elf, recompiler)
    else:
        generate(recompiler, disc, metadata, generated, args.jobs)
    apply_plan(elf, generated, metadata / "local_source_recipes.json", ROOT)
    link_generated(metadata, generated)
    generate_queue(elf, metadata / "local_queue_control.json",
                   ROOT / "tools/parallel_gs_backend/resident_geometry/upstream/queue_control_body.inc")
    vu = build / "vu"
    if not vu.exists():
        reconstruct(elf, metadata / "local_vu_images.json", vu)
    whole = vu / "whole-registered"
    if not whole.exists():
        run(sys.executable, ROOT / "tools/vu_whole_aot/generate.py", "--collection", vu, "--out", whole)
    native = native_libraries(args, build, env)
    run("cmake", "-S", ROOT, "-B", build / "game", "-G", "Ninja", "-DCMAKE_BUILD_TYPE=Release",
        f"-DREO_LINUX_NATIVE_DIR={native}",
        f"-DPS2RECOMP_BUILD={build / 'ps2recomp'}", f"-DREO_RECOMP_CONFIG_ROOT={generated}",
        "-DREO_BUILD_GPU_GS=ON", f"-DREO_PARALLEL_GS_SOURCE={gs}",
        f"-DREO_PARALLEL_GS_BUILD={build / 'graphics'}", "-DREO_RECOMP_PCH=ON",
        f"-DREO_VULKAN_SDK_MIN={args.vulkan_min}",
        f"-DREO_VU_SPECIALIZED_SOURCE={vu / 'specialized/reo_vu_specialized_generated.cpp'}",
        f"-DREO_VU_WHOLE_SOURCE={whole / 'reo_vu_whole_registered_generated.cpp'}", env=env)
    run("cmake", "--build", build / "game", "--target", "reo_recomp", "--parallel", args.jobs)
    executable = build / "game/recomp/reo_recomp"
    record = {
        "format": 1, "iso": str(args.iso.resolve()), "data": str(disc),
        "executable": str(executable), "executableSha256": sha(executable.read_bytes()),
        "gameplayValidated": False, "performanceMeasured": False}
    # The launcher reads build-linux/native-build.json (launcher/shared/PlatformPaths.cs).
    (build / "native-build.json").write_text(json.dumps(record, indent=2))
    print("Native Linux build complete:", executable)


if __name__ == "__main__":
    main()
