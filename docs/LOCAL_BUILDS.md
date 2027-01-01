# Local builds

Every release compiles the game on the player's computer from source and the player's
own disc. No package contains a game executable, generated game code or disc data.

## What a package holds

| Platform | Game source | Identity file | Build script |
| --- | --- | --- | --- |
| Windows x64 | `build-inputs.zip` | `distribution.json` (`gameSource`, `gameSourceSha256`) | `tools/windows/build.py` |
| Linux x64 | `game-source.zip` | `release.json` | `tools/linux/build.py` |
| macOS arm64 (not shipped for now) | `game-source.zip` | `release.json` | `tools/macos/build.py` |

The archive is the release commit's source (`git archive`), plus the launcher's game icon
and UTF-8 manifest for the Windows executable. The Windows name `build-inputs.zip` is the
one 1.x launchers require of an update, so they can update to a source package.
`tools/release/release.py` builds the packages; [CI](CI.md#releases) describes the release
workflow.

## What happens on Build game

1. The launcher checks the chosen ISO and imports its game data.
2. It unpacks the game source once into the data folder, named by the archive's SHA-256
   (`data/src/<8 hex digits>` on Windows, kept short; `data/game-source/<16>` on Linux).
   A partial unpack is never used, and a new release unpacks beside the old one; once its
   build succeeds, the older releases' copies are removed (each is about 1.3 GB once built;
   about 6 GB for releases before alpha.3, which kept a copy of the disc of their own). Unpacked
   files take the unpack time: ZIP times carry no time zone, and a file dated in the
   future would keep ninja from ever finishing. (Packages also store a time a day before
   the release commit, `release.py` `_zip_time`.)
3. It runs the platform's build script with `--iso`, and `--disc` naming the launcher's copy of
   the disc from step 1, so the build reads that copy instead of importing a second one (about
   4 GB). On Windows the launcher first
   provides the official embeddable Python 3.12 (players have no Python); the script then
   downloads the pinned LLVM/MinGW UCRT compiler, CMake, Ninja, MinGit and glslang from
   their official releases, checking each against a pinned SHA-256, and keeps them in the
   build folder. Linux uses the system's clang, cmake, ninja and glslang.
4. The script fetches the pinned dependencies (PS2Recomp, paraLLEl-GS, Granite, ELFIO,
   toml11, raylib, fmt, rabbitizer, and on Windows Vulkan-Headers and SPIRV-Tools), each at its
   pinned commit only, without history, applies `third_party/patches/`,
   generates the game code from the disc and compiles it, as many files at once as there are
   threads minus 2, fewer when free memory is short (about 1.5 GB a job). It writes
   `build-<os>/native-build.json`, which the launcher reads to find the game.
5. Launcher progress follows the script's stages and ninja steps. The full output is
   `build-<os>/launcher-build.log`; a failed build names it.

Completed builds are kept: later launches start the game directly. **Rebuild game** in
Game files runs the script again on the same source.

Where it all ends up, inside the data folder: the build is `src/<8>/build-windows/` on Windows
and `game-source/<16>/build-linux/` on Linux; the program is `game/recomp/reo_recomp(.exe)`
inside it, beside `launcher-build.log`, `native-build.json` and, on Windows, the downloaded build tools (`tools/`). Windows runs a copy of the program from
`data/game-cache/`. The README's
[Where Build game puts the game](../README.md#where-build-game-puts-the-game) has the full table.

On Windows the data folder path must stay at most 150 characters: the build nests deeply
below it, and Windows will not start a program whose path passes 259 characters. The Play
page explains when a folder is too deep.

Source packages build File #1. File #2 has no source build script on Windows or Linux
yet, so those packages show it as unavailable.

## Developers

Run the scripts directly from a checkout:

```bash
python3 tools/linux/build.py --iso '<your ISO>'
```

```powershell
python tools/windows/build.py --iso '<your ISO>'
```

`--check` builds everything that needs no disc (the **Windows build script** and **Linux
build script** workflows run it, on their own and inside **Prepare release**), and
`--deps-only` stops after fetching and patching the dependencies. `tools/windows/build.py --cross <llvm-mingw>`
cross-compiles the Windows game on Linux. [Building](BUILDING.md) covers the Visual Studio
build and the other options.
