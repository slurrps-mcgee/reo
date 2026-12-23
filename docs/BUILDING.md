# Building on Windows

How the pieces fit together (launcher, game build, releases, updates) is in the
[How To Bible](HOW_TO_BIBLE.md); this page is the Windows developer setup. Linux is in
[LINUX.md](LINUX.md). Generated game code, GPU shader outputs and game captures always stay
local and are never committed.

Use a short checkout path, such as `C:\dev\reo`. Full recompilation is expensive; updating the launcher does not require rebuilding the game.

## Launcher

Requirements: Windows x64, .NET 10 SDK, Visual Studio 2022 with Desktop development with C++.

The build checks for a compatible SDK before compiling native helpers. It also
finds user SDK installations in `%USERPROFILE%\.dotnet`, `DOTNET_ROOT_X64` or
`DOTNET_ROOT` when an older system SDK is first on PATH. Install the SDK from
[Microsoft's .NET 10 downloads](https://dotnet.microsoft.com/download/dotnet/10.0);
the runtime alone cannot build the launcher.

```powershell
git clone --recurse-submodules https://github.com/slurrps-mcgee/reo.git
cd reo
powershell -NoProfile -ExecutionPolicy Bypass -File launcher/build.ps1
```

Open `StartLauncher.cmd`. The source checkout needs an already-built native executable. In **Game files**, choose your ISO; the launcher extracts its ELF and assets automatically without mounting. The native executable override is under **Developer options**. File #2 is not validated.

Game executables are never packaged. Every release compiles the game from source on
the player's computer: the launcher runs `tools/windows/build.py` (below) or
`tools/linux/build.py` against the player's own ISO. The Visual Studio build in this
section is for developers. See [local builds](LOCAL_BUILDS.md) for how packages do it.

```powershell
dotnet run --project launcher/cross-tests -c Release -- --windows-services-check
& ./launcher/bin/Release/net10.0/win-x64/Outbreak.Launcher.exe --headless-check build-launcher/local-captures
```

The Windows launcher build is self-contained and needs no separately installed
.NET runtime to run. Keep its output directory together, including the input adapter,
shaders and license notices. ISO mounting is not needed. Launcher and game-window
icons are original project artwork.

The opt-in Developer **Record slowdowns** feature also needs a native game rebuilt
with the live recorder hooks. Older game builds provide process-health evidence
only. See [live slowdown recording](LIVE_SLOWDOWN_CHECKER.md) for controls, evidence
limits, standalone analysis and synthetic checks.

## Native game

Requirements: Visual Studio 2022 C++ tools, CMake, Ninja, Python 3, the pinned PS2Recomp submodule, and your own NTSC-U game data. GPU builds additionally need Vulkan tooling and matching paraLLEl-GS libraries.

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File tools/setup_deps.ps1
cmake --build build-ninja --target reo-extract
./build-ninja/tools/iso_extract/reo-extract.exe '<your ISO>' game_data
./third_party/PS2Recomp/out/build/ps2xRecomp/Release/ps2_recomp.exe recomp/config/outbreak.toml
cmake --build build-ninja --target reo_recomp --parallel 6
```

The setup script fetches pinned dependencies and applies the local runtime patch series. Inspect it before running in an existing modified dependency checkout. Recompilation configurations, function maps, and overlay-generation tools are under `recomp/config/` and `tools/`. Additional overlay generation may be needed for the selected build; generated outputs are intentionally excluded from Git.

### Source build with the portable compiler (no Visual Studio)

`tools/windows/build.py` builds File #1 from source with nothing installed but Python 3.11+.
It is the Windows counterpart of `tools/linux/build.py` and uses the same pinned
dependencies and patches. On first use it downloads, from their official releases and
checked against pinned SHA-256 digests, the LLVM/MinGW UCRT compiler,
CMake, Ninja, MinGit and glslang, and builds `spirv-val` from pinned SPIRV-Tools. Everything
goes into `build-windows/` (git-ignored); `cmake/ReoWindowsMinGW.cmake` is the game's MinGW
configuration beside the MSVC one.

```powershell
python tools/windows/build.py --iso '<your ISO>'
```

`--jobs N` sets how many files compile at once. By default it is the number of threads minus 2,
and fewer when free memory is short (about 1.5 GB a job, with 2 GB left free), the same rule as
`tools/linux/build.py`; the build prints the number it chose. `--check` builds everything that
needs no disc (the recompiler, graphics library and native libraries); the **Windows build
script** workflow runs it. On Linux,
`--cross <llvm-mingw Linux toolchain>` cross-compiles the same build with the system's
cmake, ninja, git and Vulkan tools, and generates the game code with a Linux build of the
recompiler. The launcher runs this script for Windows release packages that carry
`game-source.zip` (see `launcher/SourceGameBuild.cs`). Gameplay on this build has not
been validated yet.

### Approved VU programs in source builds

An old locally generated VU factory may contain only an experimental table. In
that case normal play reports `[VU-WHOLE] mode=default programs=0`, even though
the current metadata admits optimized programs. Regenerate from the verified
owned ELF and current metadata rather than enabling the experimental table:

```powershell
python tools/local_build/reconstruct_vu.py --elf game_data/SLUS_207.65 --plan recomp/config/local_vu_images.json --output build-local-vu/file1
python tools/vu_whole_aot/generate.py --collection build-local-vu/file1 --out build-local-vu/file1/whole
$vuFactory = (Resolve-Path build-local-vu/file1/whole/reo_vu_whole_registered_generated.cpp).Path
cmake -S . -B build-ninja "-DREO_VU_WHOLE_FILE1_SOURCE=$vuFactory"
cmake --build build-ninja --target reo_recomp --parallel 6
```

Use a fresh output directory. Generated microcode and translated bodies remain
local. The File #1 factory uses only images and entries marked `enabledByDefault`
in that edition's metadata; unknown images retain the interpreter. File #2 has a
separate `REO_VU_WHOLE_FILE2_SOURCE` option and requires its own verified ELF and
`recomp/config/file2/local_vu_images.json`. These options override the legacy
shared `REO_VU_WHOLE_SOURCE` for one edition only. CMake warns when a supplied
legacy factory cannot provide approved defaults.

This restores existing approved CPU paths without changing the game clock,
rendering quality, or experimental rendering/VU settings. Verify the default
registration line, interpreter replay and the affected gameplay route after
changing a factory; a successful build alone is not a performance retest.

The ordinary target is `reo_recomp`; `reo` is the older scaffold. Experimental GPU builds depend on additional local source/library paths declared in `recomp/CMakeLists.txt`. They are not a turnkey clean-clone release pipeline. Do not reuse a private link script or mix objects compiled against different runtime interfaces.

Use the launcher for normal interactive play. Its settings are under `data/` beside the launcher by default, and both games share the selected memory card. The default card is `data/memory-cards/default/data`. Existing edition-specific cards remain available as named entries without moving their files. Change the shared storage folder under **Game files > Launcher storage**.

The launcher can start the separately licensed portable openSNAP component using
**Host server**. Source developers must first export that component; see
[networking](NETWORKING.md). Account creation
and credential entry are handled by the launcher, while authentication and room
management retain the original game protocol and menus.

### Formatting and documentation captures

Run `python tools/format_code.py --write` to apply the repository's clang-format
style to project-owned C/C++ and C#. Use it without `--write` to check. It
respects `.clang-format-ignore`: dependencies and generated game code retain
their original formatting. Shader assets and hash-pinned catalogues are kept
unchanged; Python, PowerShell, Markdown and XAML are not clang-format inputs.

Documentation screenshots must use the launcher's plain background and must not
include publisher artwork or game captures. Private screenshot paths stay ignored.

### Updater-compatible Windows releases

Windows packages use distribution format 2 (`installMode: local-build`) and carry the game
source (`build-inputs.zip`, named by `gameSource` in `distribution.json`) rather than a
game executable; the launcher compiles it with `tools/windows/build.py`. The archive
keeps the name 1.x updaters require. Old format-1 packages are refused by the updater.
GitHub's source archives are not installable updates.

**Check for updates** reads this repository's releases (`slurrps-mcgee/reo`). Prerelease
installations also see newer prereleases; stable installations stay on stable releases.
Tags are numeric versions such as `v2.0.0`, with a suffix such as `-rc2` for prereleases.
The whole update flow is in [the How To Bible](HOW_TO_BIBLE.md#7-in-launcher-updates).
