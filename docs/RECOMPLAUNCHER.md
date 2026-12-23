# Installing through RecompLauncher

[RecompLauncher](https://recomplauncher.com) installs, sets up and updates PC recomps straight
from their GitHub releases. Every release of this project can be installed with it on Windows and
Linux: the player picks their own File #1 disc once, RecompLauncher runs our build step, and Play
starts the game. Nothing of the game is in the release; the build happens on the player's PC, as
it does with our own launcher.

RecompLauncher's own rules are in its
[developer guide](https://github.com/elripalda/RecompLauncher/blob/main/docs/DEVELOPERS.md) and
[Easy Setup inputs](https://github.com/elripalda/RecompLauncher/blob/main/docs/SETUP-INPUTS.md).
This page says how this project meets them.

## What the player sees

1. They install **RE: Outbreak Enhanced** from RecompLauncher's catalog. RecompLauncher downloads
   the Windows zip or the Linux AppImage from the newest release.
2. **Easy Setup** asks for their File #1 disc image (`.iso`). RecompLauncher refuses another
   disc straight away: it checks the disc's serial (`SLUS_207.65` in the disc's file system,
   `SLUS-20765`).
3. **Set Up** runs our build step (below) with a progress bar: it imports the disc and compiles
   the game. On Windows it downloads the build tools first (about 400 MB, kept in the game's data
   folder). On Linux it needs the build packages from [REQUIREMENTS.md](../REQUIREMENTS.md).
4. **Play** opens our launcher, which starts File #1 and closes when the game exits. All of the
   launcher's pages (Graphics, Controls, Mods, Co-op and the rest) are still there between games.

After each new release RecompLauncher runs the build step again before the next Play. When the
game for this release is already built, the step finishes at once.

## The release files

| File | System | What RecompLauncher does with it |
| --- | --- | --- |
| `RE-Outbreak-Enhanced-Windows-x64-<tag>.zip` | Windows | Unzips it and starts `Outbreak.Launcher.exe` |
| `RE-Outbreak-Enhanced-Linux-x64-<tag>.AppImage` | Linux | Unpacks it (it never mounts it) and starts its `AppRun` |
| `RE-Outbreak-Enhanced-Linux-x64-<tag>.zip` | Linux | Our own updater's package; RecompLauncher can install it too |

The system and processor words in each name are how RecompLauncher picks the file for a PC.
`tools/release/release.py appimage` makes the AppImage from the verified Linux zip:

- `usr/bin/` holds exactly the zip's files: the launcher, its controller bridge and the game source;
- `AppRun` starts `usr/bin/Outbreak.Launcher`;
- `recomplauncher.json`, a `.desktop` file and the icon sit at the root;
- it uses AppImage's [type-2 runtime](https://github.com/AppImage/type2-runtime), pinned by
  SHA-256 in `release.py`, with a zstd SquashFS.

`attach` checks the AppImage again before it goes into a release: the pinned runtime, the same
files as the zip, and the manifest. It does not check the executable bit, which `appimage` sets
and checks: workflow artifacts and release assets carry no file modes.

The controller bridge `libReo.Platform.so` is built in an `ubuntu:22.04` container, and CI fails
if it needs a glibc newer than 2.35. So the launcher runs on Ubuntu 22.04, Debian 12
and newer. The game itself is compiled on the player's PC, so it always matches their system.

## recomplauncher.json

The repository root's [`recomplauncher.json`](../recomplauncher.json) goes at the top of the
Windows zip and the Linux zip, and at the root of the AppImage. CI checks it against
RecompLauncher's schema rules that the launcher depends on (`launcher/cross-tests/RecompLauncherTests.cs`).

| Field | Value | Why |
| --- | --- | --- |
| `repo` | `slurrps-mcgee/reo` | Releases come from this repository |
| `inputs` | One input, `game`: a `.iso` checked for `SLUS_207.65` / `SLUS-20765` | Only File #1 v2.00 (NTSC-U) builds; RecompLauncher refuses another disc when it is picked |
| `prepare` | `--prepare --game={input:game}`, done when `{data}/recomplauncher-ready.json` exists | The windowless build step |
| `start` | `--play file1 --game={input:game}` | Play File #1. Naming the disc makes RecompLauncher ask for it again if it was moved: the game reads it while playing |
| `start.program` / `prepare.program` | `Outbreak.Launcher.exe`, the AppImage, `Outbreak.Launcher` | Whichever release file was installed |
| `saves`, `folders`, `actions` | `{data}/memory-cards`, `{data}/sessions`, `{data}/mods`, `{data}/texture-packs` | Backups, cloud saves and the Open buttons |
| `system` | Windows 10, glibc 2.35, Vulkan and disk-space notes | Shown on the game's page |

`dumps` (known good CRC32s) are left out: no Redump values have been checked for this disc.

## The build step: `--prepare`

`Outbreak.Launcher --prepare --game=<iso>` (`launcher/RecompLauncherSetup.cs`) does what Choose ISO
and Build game do in the window, with no window:

- **Progress** goes to standard output in UTF-8, as `progress <0..1> <text>`, whenever the import
  or the build moves on (at most one line a second for the same stage). The import fills the first
  tenth of the bar and the build the rest. RecompLauncher counts a step as stuck only after an
  hour with no output.
- **A wrong disc** prints `wrong-input game <reason>` and exits with code 2. RecompLauncher then
  shows the reason and asks for the disc again. A missing or unreadable file is reported the same way.
- **Already built** for this release from the same disc: it prints `progress 1 Already built` and
  exits with 0.
- **Finished:** it writes `recomplauncher-ready.json` last (version, game, disc and executable),
  and removes it before a new build starts. So a build that was cut short never looks finished.
- **Failure:** the reason is the last line, in words a player can act on, with a non-zero exit code.
  If our launcher window is open on the same data folder, it says to close it.

Exit codes: 0 done, 1 failed or cancelled, 2 wrong or missing disc, 3 incomplete download,
4 data folder in use or unusable, 5 data folder path too long (Windows).

## Where everything is written

RecompLauncher gives each game one data folder, `{data}`, passed as `RECOMPLAUNCHER_DATA`. When it
is set, the launcher uses it as its storage folder (`PlatformPaths.DataHome`, `Storage.Resolve`),
ahead of any storage folder chosen before. So settings, the imported disc, the build tools, the
compiled game, memory cards, mods, texture packs and logs all live there. RecompLauncher backs it
up, moves it and keeps it through updates. Nothing is written beside the program (`{install}`,
or `{install}/usr/bin` in the AppImage), which updates replace.

## Updates

RecompLauncher sets `RECOMPLAUNCHER=1`. Our launcher then turns off its own update check and its
Check for updates button ("Updates are managed by RecompLauncher"), and the setup guide does not
open by itself, since Easy Setup already asked for the disc. An AppImage started directly (outside
RecompLauncher) is a read-only mount: Check for updates opens the Releases page instead of
updating in place.

## Limits

- **File #1 only.** File #2 is not available yet (the 2.0 changes are still being ported to it), so
  the release offers only File #1.
  Once it can, add a second input and pack (`games`) for File #2 v1.05 (SLUS-20984).
- **Linux needs the build packages** (clang, cmake, ninja, glslang and the development
  libraries). That works with RecompLauncher's AppImage, `.deb`, Arch and Nix editions. The
  **Flatpak edition cannot see programs installed on the system**, so the build step fails there
  until the Linux build downloads its own tools the way the Windows build does.
- **ISO only.** RecompLauncher's PS2 standard also accepts CHD; our import reads ISO files.
- RecompLauncher's Big Picture mode starts our launcher window, not the game directly.

## Listing it

RE: Outbreak Enhanced is its own edition, listed on its own as **RE: Outbreak Enhanced**. It
does not replace RecompLauncher's existing **RE: Outbreak** entry, which points at the upstream
port (`Ninjacornix/reo`). Submit it at <https://recomplauncher.com/submit?platform=pc> with the
repository `slurrps-mcgee/reo`, after publishing a release made by **Prepare release**: the catalog
reads `recomplauncher.json` and the downloads from that release. Once the listing exists, point
the README badge at `https://recomplauncher.com/game/<id>`.

## Checking it

- `dotnet run --project launcher/cross-tests -c Release`: the `--prepare` arguments, progress and
  wrong-input lines, the data folder, and `recomplauncher.json` against the launcher.
- `python -B -m unittest discover -s tools/release -p 'test_*.py'`: the Linux zip's manifest,
  the pinned runtime, and the AppImage's files. The AppImage build test needs `squashfs-tools`,
  so it runs in CI.
- **Linux validation** and **Prepare release** build the AppImage, unpack it, run its `AppRun`
  with the headless UI check, and run `--prepare` without a disc, which must ask for one
  (`wrong-input`, exit 2).
- By hand, from a release folder or the unpacked AppImage:

  ```bash
  RECOMPLAUNCHER=1 RECOMPLAUNCHER_DATA=/tmp/reo-data ./Outbreak.Launcher --prepare --game=/path/to/File1.iso
  ```
