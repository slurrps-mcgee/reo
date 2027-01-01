# How to test every feature

This guide tests everything RE: Outbreak Enhanced has. Every feature and every bug fix this
edition adds to [Ninjacornix/reo](https://github.com/Ninjacornix/reo) has a section of its own:
PR #1 to PR #35 on [slurrps-mcgee/reo](https://github.com/slurrps-mcgee/reo/pulls), with
igorgum's online work that came in with PR #1 (see
[development/CHANGES.md](development/CHANGES.md)). Every launcher page and setting is tested
too, including those the launcher had before this edition. Each test says where the feature is,
the steps, what you should see and, where one exists, the automated check that covers it. Use it
on a downloaded release before calling it good, after a large merge, or to confirm a bug is
fixed. [Section 1](#1-this-release-v200-alpha3) lists what is new in this release, so you can
test that first.

- Features are in sections 3 to 12, by where you find them. A feature that a later pull request
  changed has a section for each change, named with its PR.
- Every bug fix is in [section 13](#13-every-bug-fix), newest first, with a table that indexes
  them.
- Release, CI and check tools for maintainers are in [section 14](#14-releases-and-ci-maintainers).
- [Section 15](#15-checklist) has one row for each section, to copy into a test report.

The launcher offers File #1 only for now (File #2 is shown as not available, PR #26), so test
everything with File #1 unless a step says otherwise.

## Contents

- [0. Before you start](#0-before-you-start)
- [1. This release: v2.0.0-alpha.3](#1-this-release-v200-alpha3)
- [2. 15-minute smoke test](#2-15-minute-smoke-test)
- [3. Install and launcher](#3-install-and-launcher)
- [4. Every launcher page and setting](#4-every-launcher-page-and-setting)
- [5. Controls](#5-controls)
- [6. Camera and aiming](#6-camera-and-aiming)
- [7. In-game settings](#7-in-game-settings)
- [8. HUD, partners and game options](#8-hud-partners-and-game-options)
- [9. Graphics](#9-graphics)
- [10. Main menu: QUIT GAME](#10-main-menu-quit-game)
- [11. Performance and diagnostics](#11-performance-and-diagnostics)
- [12. Online and quality of life](#12-online-and-quality-of-life)
- [13. Every bug fix](#13-every-bug-fix)
- [14. Releases and CI (maintainers)](#14-releases-and-ci-maintainers)
- [15. Checklist](#15-checklist)

## 0. Before you start

**You need:**

- your own File #1 disc image (NTSC-U v2.00, `SLUS_207.65`), a controller (Xbox layout is
  used below) and a keyboard and mouse;
- Windows 10/11 x64 or Linux x86-64 with a Vulkan GPU;
- for online tests, a second computer or a friend (three or four players for two of the fixes).

**Get a build:**

- *From a release* (what players get): on the
  [Releases page](https://github.com/slurrps-mcgee/reo/releases), download for the version you
  test:
  - Windows: `RE-Outbreak-Enhanced-Windows-x64-<version>.zip`. Extract it and run
    `Outbreak.Launcher.exe`.
  - Linux: `RE-Outbreak-Enhanced-Linux-x64-<version>.zip`. Install the build packages listed in
    [../REQUIREMENTS.md](../REQUIREMENTS.md), extract the zip and run `./Outbreak.Launcher`.
  - Linux through RecompLauncher: `RE-Outbreak-Enhanced-Linux-x64-<version>.AppImage` (see
    [RECOMPLAUNCHER.md](RECOMPLAUNCHER.md)).

  Compare each download with its `.sha256` file (`sha256sum <file>` on Linux,
  `Get-FileHash <file>` in PowerShell). Then choose the ISO and press **Build game**. The first
  build compiles the game on your computer, so it takes a while.
- *To test the update too,* keep the previous release installed and update it with **Check for
  updates** (see [Launcher updates from this project's releases](#launcher-updates-from-this-projects-releases-pr-21))
  instead of extracting the new zip.
- *From a checkout (Linux):*

  ```bash
  cmake --build build-linux/game --target reo_recomp --parallel 6
  ```

  ```bash
  dotnet publish launcher/desktop -c Release -r linux-x64 --self-contained -o build-launcher/linux-x64
  ```

**Keep your settings safe.** Tests change settings. Copy `settings.json` from the data folder
first (`~/.local/share/OutbreakEnhanced` on Linux, `data` beside the launcher on Windows) and put
it back afterwards. On Linux every copy of the launcher shares that folder; on Windows a zip
extracted to a new folder starts with its own `data`.

**Fast checks** (from a checkout; no disc needed, a few minutes; run them all on any branch):

```bash
c++ -std=c++17 -Wall -Wextra -Werror -I. tools/input_layout_check/modern_layout_check.cpp -o /tmp/modern-layout-check && /tmp/modern-layout-check
```

```bash
c++ -std=c++17 -Wall -Wextra -Werror -I. tools/game_rate_check/game_rate_check.cpp -o /tmp/game-rate-check && /tmp/game-rate-check
```

```bash
dotnet run --project tools/keyboard_input_check
```

```bash
dotnet run --project launcher/cross-tests
```

```bash
python3 tools/launcher/check_reference.py
```

```bash
python3 tools/publication_audit.py
```

```bash
python3 -m unittest discover -s tools/release -p 'test_*.py'
```

```bash
python3 -m unittest discover -s tools/local_build -p 'test_*.py'
```

**Runtime checks** (from a checkout) start the real game through the launcher, follow a scripted route into
gameplay and write `report.json` (`"passed": true` is a pass). Every check uses `tmp/checks/` in
the checkout, ignored by git (a worktree uses its main checkout's), printed as `Check folder: …`,
with the report and the last check's logs in `data/sessions/*/stderr.log`. The
game plays from the disc copy the build made, so a check copies nothing:

```bash
build-launcher/linux-x64/Outbreak.Launcher --runtime-check
```

- Each check starts with a fresh memory card and settings and replaces the last `report.json`
  and screenshots (`tmp/checks/data/play/file1/gpu-shot-*.bmp`). Run checks one after another: a second
  check started while one runs stops with a message. No new folder is needed for a run.
- The default check plays the Fixed camera at the 30 FPS cap. `REO_CHECK_FPS=60` plays at the
  60 FPS cap.
- Controllers plugged into the machine are ignored during a check. `REO_CHECK_CONTROLLERS=1` lets
  them reach the game.
- `REO_CHECK_PLAY_SECONDS=10..120` sets how long it keeps playing. Give a check with a pad script
  enough time to finish the script.
- Add `REO_GPU_SHOT_EVERY_SECONDS=1` for a screenshot each second
  (`tmp/checks/data/play/file1/gpu-shot-NN.bmp`).
- Every variable is listed in
  [development/ADDING_CHANGES.md](development/ADDING_CHANGES.md#runtime-checks-the-real-game-scripted).
- Pad script times count from the game's start. Gameplay starts at about 24.5 s, or about 44.6 s
  with `REO_GPU_SHOT_EVERY_SECONDS`; the first `[TEST-ROOM-SOAK] t=` line in the log has the
  exact time.

**The launcher build check** (from a checkout) visits every launcher page and, with your disc,
runs **Build game** and **Rebuild game** in a data folder of its own under `tmp/checks/`. Its
folder argument receives only the report and screenshots:

```bash
REO_CHECK_ISO_FILE1=/path/to/file1.iso REO_CHECK_REBUILD=1 build-launcher/linux-x64/Outbreak.Launcher --headless-check tmp/check-headless
```

Without `REO_CHECK_ISO_FILE1` it checks the pages only, in a few seconds.

## 1. This release: v2.0.0-alpha.3

This section is rewritten for each release, like `PATCH_NOTES.md`. On the downloaded release, test
these first, then run the smoke test (section 2) and go through the checklist (section 15).

**New and changed in alpha.3 (PR #33, PR #35):**

| Change | Test |
| --- | --- |
| The camera decides the control layout, in the launcher and in game | [The camera decides the control layout](#the-camera-decides-the-control-layout-pr-33) |
| Photos are saved in their true colours (they came out blue) | [Photos came out blue](#photos-came-out-blue-pr-33) |
| The FPS counter counts new pictures, so the 30 FPS cap reads 30 | [The FPS counter read 60 at the 30 FPS cap](#the-fps-counter-read-60-at-the-30-fps-cap-pr-33) |
| Windows: the 30 FPS cap shows each frame as drawn, without smoothed in-between frames | [The 30 FPS cap is the original game on Windows](#the-30-fps-cap-is-the-original-game-on-windows-pr-33) |
| Windows: the controller is read as each game update starts | [Windows reads the controller as each update starts](#windows-reads-the-controller-as-each-update-starts-pr-33) |
| The FPS cap tooltip says what 120, 150 and Unlimited do on Linux | [FPS cap tooltip](#fps-cap-tooltip-pr-14-pr-33) |
| Feature texts drop "File #1"; Game options points at MODERN SETTINGS | [Feature texts](#feature-texts-pr-33) |
| `report.py` latencies are one refresh shorter (they counted one too many) | [report.py latencies were one refresh too long](#reportpy-latencies-were-one-refresh-too-long-pr-33) |
| The README says where Build game puts the game | [Where Build game puts the game](#where-build-game-puts-the-game-pr-33) |
| Camera profile probe for maintainers | [Camera profile](#camera-profile-pr-33) |
| Build game keeps one copy of the disc: the built game source takes about 1.3 GB (alpha.2: about 6 GB) | [Build game kept a second copy of the disc](#build-game-kept-a-second-copy-of-the-disc-pr-35) |
| The downloaded libraries come without their history (about 120 MB instead of 719 MB) | [Downloaded libraries kept their whole history](#downloaded-libraries-kept-their-whole-history-pr-35) |
| Free space asked for before the first build: about 8 GB (was 10 GB) | [Free space for the first build](#free-space-for-the-first-build-pr-35) |
| Patch notes are alpha.3's | [This release's patch notes](#this-releases-patch-notes-pr-32) |
| This guide has a section for every feature and fix since the fork | [This test guide](#this-test-guide-pr-30-pr-35) |
| Known issue: Third and First person dip below 60 in busy rooms | [Third and first person dips](#third-and-first-person-dips-known-issue) |

**From alpha.2 (PR #31, PR #32), to check on the first update from it:**

- **Check for updates** in alpha.2 offers alpha.3 and **Install** restarts on it. The game is
  compiled again, and once that build succeeds the alpha.2 copy of the game source (about
  6 GB, with its own copy of the disc) is removed. The new one has no `imports` folder.
- Patch notes shows `v2.0.0-alpha.3` with **Older versions**.
- The data folder keeps the newest 40 session logs; on Windows, the newest three game copies.

## 2. 15-minute smoke test

Run this first; if any step fails, stop and look at that feature's section.

1. Open the launcher: the **Play** page shows the File #1 case; File #2 says "Not available yet".
   **Patch notes** shows this version's notes.
2. **Controls:** Camera mode **Third person**. Control layout switches to **Modern** by itself and
   cannot be changed.
3. **Graphics:** Screen overlay **CRT**, **More options > FPS counter** on. Press **Play File #1**.
4. The main menu has six rows, the last **QUIT GAME**. Start a single-player scenario.
5. Move, look around (crosshair in the middle, frame-time graph in the upper right), aim with LT,
   fire with RT.
6. Press Back for PAUSE: a **MODERN SETTINGS** row is there. Open it, switch the camera to
   **First person**, then open **Photo mode**, press A to save a photo and B to go back. Switch the
   camera to **Fixed**: the Control layout row changes to Original or Hybrid. Play on.
7. Return to the main menu and choose **QUIT GAME**: the game closes.
8. In the launcher, Controls shows the Fixed camera with Original or Hybrid (the in-game change
   was kept). **Game options > Photo mode > Open folder**: the photo has the colours you saw.
   Set the overlay back to **None**.

## 3. Install and launcher

### Build game on Linux (PR #1)

- **Steps:** on Linux, install the build packages in [../REQUIREMENTS.md](../REQUIREMENTS.md) and
  open the launcher. On **Play**, press **Choose ISO**, pick a file that is not the disc, then your
  ISO, and press **Build game**. Then press **Play File #1**.
- **Expect:**
  - The wrong file is refused with a reason. **Build game** is offered once the ISO is verified as
    File #1.
  - Progress, then "Ready to play". The game opens in its own window, drawn with Vulkan.
  - The keyboard and controllers use the bindings on **Controls**.
- **Automated:** the launcher build check ([Before you start](#0-before-you-start)) with
  `REO_CHECK_ISO_FILE1`. Linux validation runs the check without a disc on every pull request.

### Build game on Windows, from source (PR #18)

- **Steps:** extract the Windows zip, run `Outbreak.Launcher.exe`, choose the ISO and press
  **Build game**. Then press **Play File #1**.
- **Expect:**
  - The first build downloads its pinned tools (the LLVM/MinGW compiler, CMake, Ninja, MinGit and
    glslang), then compiles the game. No prebuilt game kit is needed or downloaded.
  - Progress, then "Ready to play". The game plays from a copy in `data\game-cache`.
  - Release downloads are named `RE-Outbreak-Enhanced-<OS>-<arch>-<version>.zip`.
- **Automated:** Windows validation runs the launcher build check on the extracted Windows package;
  [Game source compiles without a disc](#game-source-compiles-without-a-disc-pr-18) covers the
  build script.

### Where Build game puts the game (PR #33)

- **Steps:** after a build, press **Game files > Open folder** and compare it with the README's
  [Where Build game puts the game](../README.md#where-build-game-puts-the-game).
- **Expect:**
  - Linux: `game-source/<16 characters>/build-linux/`, with the program at
    `game/recomp/reo_recomp` and `launcher-build.log` beside `game`.
  - Windows: `src\<8 characters>\build-windows\`, with `game\recomp\reo_recomp.exe`,
    `launcher-build.log` and the downloaded `tools`; the game runs from a copy in `game-cache`.
  - The disc copy is in `imports/file1/`. Nothing is written outside the data folder.

### Rebuild game (PR #3)

- **Steps:** after a build, press **Game files > Rebuild game**. From a checkout, also pull a change
  to the runtime patches and build again with `python3 tools/linux/build.py --iso <your ISO>`.
- **Expect:**
  - Rebuild compiles again and ends "Ready to play"; the old build keeps working until the new one
    finishes.
  - In a checkout, when the runtime patch series changed after a pull, the build undoes the old
    series and applies the new one instead of stopping.
- **Automated:** `REO_CHECK_REBUILD=1` in the launcher build check.

### Free space for the first build (PR #35)

- **Steps:** before the first build, look at the readiness checklist on **Play** and press **?**
  for the setup guide. To see the warning, choose a storage folder (**Game files > Launcher
  storage > Change folder**) on a drive with less than 8 GB free.
- **Expect:** the guide says the build needs about 8 GB of free space (10 GB before alpha.3).
  With less free, the checklist says "Free up disk space first: about 8 GB is needed."
- **Automated:** none; check by hand.

### Setup guide (PR #25)

- **Steps:** start a launcher with no disc chosen (a fresh data folder). Close the guide. Press
  **?** beside Patch notes.
- **Expect:** the guide opens by itself the first time only. **?** opens it again. Its steps name
  the Play page's real buttons (**Choose ISO**, **Build game**, **Play File #1**).
- **Automated:** the launcher build check (the **?** button, one window, File #1 and File #2
  steps, button names, no auto-open in capture runs), cross-tests.

### RecompLauncher setup step (PR #25)

- **Steps** (Linux, from a checkout):

  ```bash
  RECOMPLAUNCHER_DATA="$PWD/tmp/rl-test" build-launcher/linux-x64/Outbreak.Launcher --prepare --game=/no/such.iso; echo "exit $?"
  ```

  then the same with your real ISO. Delete `tmp/rl-test` afterwards (about 5 GB).
- **Expect:**
  - With a missing or non-ISO file it prints `wrong-input game …` and exits 2.
  - With your ISO it prints `progress` lines and builds the game, then writes
    `tmp/rl-test/recomplauncher-ready.json`.
  - A second run with the same disc finishes at once.
- To install through RecompLauncher itself, follow [RECOMPLAUNCHER.md](RECOMPLAUNCHER.md).
- **Automated:** cross-tests (arguments, progress lines, `RECOMPLAUNCHER_DATA`); Linux validation
  and Prepare release check that `--prepare` without a disc answers `wrong-input`.

### AppImage (PR #25)

- **Steps** (Linux): `chmod +x` the downloaded `RE-Outbreak-Enhanced-Linux-x64-<version>.AppImage`,
  run it, and press **Check for updates**.
- **Expect:**
  - The launcher opens as it does from the Linux zip.
  - When a newer release exists, the button reads **View <version>** and opens the Releases page,
    with "Use a release package to install updates." The AppImage never replaces itself;
    RecompLauncher updates it.
- **Automated:** the release tests (`verify_appimage` compares every file with the Linux zip);
  Linux validation and Prepare release run the AppImage's own launcher build check.

### Play a moved disc with --game (PR #25)

- **Steps:** move your ISO to another folder, then run
  `Outbreak.Launcher --play file1 --game=/new/place/disc.iso`.
- **Expect:** the game starts, and **Game files** names the ISO at its new place (it is imported
  again only if needed).

### Patch notes button (PR #17)

- **Steps:** press **Patch notes** with the network off.
- **Expect:** a window opens with the notes shipped inside the launcher. The sidebar shows the
  launcher's 2.0.0 version.
- **Automated:** the launcher build check presses **Patch notes**.

### This release's patch notes (PR #32)

- **Steps:** press **Patch notes**, then **Older versions**. Compare the text with the release page
  and with `PATCH_NOTES.md` beside the launcher.
- **Expect:**
  - The heading is the launcher's version (for example `v2.0.0-alpha.3`, or `v2.0.0-dev` in a
    checkout), then the whole of `PATCH_NOTES.md`: this release's notes only, the same text as the
    release page.
  - **Older versions** opens the Releases page in the browser.
- **Automated:** cross-tests (`PatchNotesTests`: the version heading and no version headings in the
  shipped notes); the launcher build check (the window, its heading, Older versions, and the same
  text as the `PATCH_NOTES.md` beside the launcher, run on the extracted Windows, Linux and
  AppImage packages by Prepare release); the release tests (see
  [Each package ships this release's notes](#each-package-ships-this-releases-notes-pr-32)).

### Launcher updates from this project's releases (PR #21)

- **Steps:** with the previous release installed and built, press **Check for updates**, then
  **Install**. After the restart, press **Play File #1**.
- **Expect:**
  - The offer names this project's newest release for your system (from slurrps-mcgee/reo, not
    the upstream project).
  - A release that changes the game asks first: the game is built again the first time you press
    Play.
  - Install replaces the launcher in place on Windows and Linux and restarts it; the sidebar shows
    the new version.
  - The game is compiled again before it plays. Your settings, memory card and imported disc are
    kept; the old game source is removed once the new build succeeds (see
    [Session logs, game copies and old game sources piled up](#session-logs-game-copies-and-old-game-sources-piled-up-pr-31)).
  - A failed install rolls back and leaves the old launcher working.
- **Automated:** cross-tests (the Linux update checks: in-place install, rollback, the update lock).

### Name: RE: Outbreak Enhanced (PR #28)

- **Steps:** look at the launcher window and the release files. On Windows, press **Co-op >
  Allow through Windows Firewall** on a computer that had the old version's rules.
- **Expect:**
  - The window title is RE: Outbreak Enhanced; the sidebar reads "Outbreak" over "Enhanced".
  - The zips and the AppImage are named `RE-Outbreak-Enhanced-…` (the AppImage
    `…-Linux-x64-<version>.AppImage`).
  - The firewall rules are named "RE Outbreak Enhanced server (TCP/UDP)". The old "RE Outbreak
    Recomp" rules still count as allowed until then, and adding the new rules removes them.
- **Automated:** the release tests (package and AppImage names).

### License notices (PR #28)

- **Steps:** open the extracted release folder.
- **Expect:** the package has `LICENSE`, `NOTICE.md` and the `LICENSES` folder (the Windows zip also
  `THIRD-PARTY-NOTICES.txt`). `NOTICE.md` gives the edition's lineage and lists what the launcher
  bundles (Avalonia, SkiaSharp, the AppImage runtime and the rest), each with its licence in
  `LICENSES`.
- **Automated:** the release tests (`test_every_launcher_package_has_a_license_notice`).

### Own data folder (PR #28; Linux)

- **Steps:** press **Game files > Launcher storage > Open folder**. If you played online with an
  older version, open **Co-op** and join or host a game.
- **Expect:** the data folder is `~/.local/share/OutbreakEnhanced`. The online account saved in the
  system keyring under the old name is copied to the new one, so online play signs in as before.
- **Automated:** none for the keyring; check by hand.

### Old data folder copied once (PR #29; Linux)

- **Steps:**
  1. Back up `~/.local/share/OutbreakRecomp` and `~/.local/share/OutbreakEnhanced`.
  2. With `OutbreakRecomp` present and no `OutbreakEnhanced`, start the launcher.
- **Expect:**
  - A progress window copies the folder to `OutbreakEnhanced`, once, with settings, saves and
    imported discs. `OutbreakRecomp` stays as it was.
  - The game asks to be compiled again (a build cannot be copied).
  - Cancel leaves both folders as they were, and the next start offers the copy again.
  - With another launcher holding the old folder, it says so and copies nothing.
- **Automated:** cross-tests (`DataFolderCopyTests`).

### Feature texts (PR #33)

- **Steps:** read the hints on **Controls** (Camera and Control layout), **Graphics** (hover the
  FPS cap), **Game options** and **Developer**, the README's What's new table, and the Patch notes.
- **Expect:**
  - Feature descriptions do not say "File #1" (pause on focus loss, photo mode, HUD, partner
    chatter, the Fixed camera hint, the FPS cap tooltip, the Developer rows). Notes about the
    supported disc and File #2 not being available yet stay.
  - The note at the bottom of **Game options** says these settings are also on the in-game
    MODERN SETTINGS page (Back for PAUSE, then MODERN SETTINGS, or RB).
  - The Fixed camera hint says it plays the Original controls or the Hybrid layout; the note under
    Control layout says which layouts the chosen camera plays.
- **Automated:** `check_reference.py` and the launcher build check (the hint texts).

### File #2 shown as not available (PR #26)

- **Steps:** look at the File #2 case on **Play**; run `Outbreak.Launcher --play file2`.
- **Expect:** the case is dimmed with "Not available yet", also in a launcher built from a
  checkout. `--play file2` explains that the 2.0 changes are still being ported, as do the setup
  guide and the README.
- **Automated:** the launcher build check (the dimmed case and `--play file2`).

### Controller navigation (PR #29)

- **Steps:** with a controller connected and no game running, use the launcher without a mouse:
  1. move with the D-pad, then the left stick; hold a direction;
  2. press A on a button, a switch and a list; change a slider with left and right;
  3. press B in an open list and on another page; press LB and RB;
  4. start the game, then close it.
- **Expect:**
  - The focus moves to the nearest control in that direction, and repeats while held.
  - A presses the control. B closes a list or dialog, or goes back to **Play**. LB and RB change
    section.
  - While the game runs, the controller drives only the game.
- **Automated:** cross-tests (`GamepadNavigatorTests`), the launcher build check.

### Sharper case artwork (PR #21)

- **Steps:** open **Play** on a 1440p or 4K screen.
- **Expect:** the 3D cases have smooth edges and sharp covers.
- **Automated:** the launcher build check's capture (smooth case edges).

## 4. Every launcher page and setting

The features this edition added have their own tests in the other sections. This
section goes through every page once, the settings the launcher already had included, so nothing
on it goes untested. Most settings apply on the next launch: change several, start the game once
and check them together. At the end, close and reopen the launcher: every setting is kept.

### Play page

| Control | Steps | Expect |
| --- | --- | --- |
| Game cases | Click each case; drag one and let go; double-click it | The selected game is highlighted. A ready case turns slowly; File #2 is grey. A dragged case eases back after about four seconds, or at once on double-click |
| Next step and readiness | Look at Play before and after building | The next-step box names what to do (choose the disc, build, play). The checklist ticks the launcher runtime, the Vulkan driver, free disk space and the supported disc |
| Background movies | Stay on Play after the first build | The game's title-screen demo videos loop and crossfade behind the page, only on Play, and stop while the game runs. The first time, the launcher downloads its video converter (about 109 MiB); without a connection the still artwork stays |
| Play File #1, Stop | Press **Play File #1**, then **Stop** in the launcher | The game starts; Stop closes it and Play is offered again (see [Stop returned before the game had closed](#stop-returned-before-the-game-had-closed-pr-9)) |
| Closing during play | Close the launcher window while the game runs | The launcher minimizes instead, and the controller still drives the game |
| Shortcut start | Run `Outbreak.Launcher --play file1` (Windows: `Outbreak.Launcher.exe --play file1`) | The game starts with your settings, the launcher stays minimized and closes when the game exits |
| Bug capture | During play press **F12**, or click both sticks (L3 + R3) | A beep; `data/captures/<date and time>/` in the data folder holds a screenshot and the session logs. Holding the keys takes one capture (see [Bug capture in the background](#bug-capture-in-the-background-pr-16)) |

### Game files page

| Control | Steps | Expect |
| --- | --- | --- |
| Choose ISO | Choose a file that is not the disc, then your ISO | A red ✗ with the reason; then a green ✓ and **Import and build** is available |
| Import and build, Rebuild game | See [Build game on Linux](#build-game-on-linux-pr-1), [Build game on Windows](#build-game-on-windows-from-source-pr-18) and [Rebuild game](#rebuild-game-pr-3) | |
| Cancel setup | See [Cancelling a Linux build left it running](#cancelling-a-linux-build-left-it-running-pr-16) | |
| Use existing build | Choose a finished build of the same disc (from a checkout: `build-linux/game/recomp/reo_recomp`) | Accepted without compiling; Play works |
| Export during setup, Export now, Open exports folder | Turn on **Export during setup** and rebuild, or press **Export now** | `original-assets.pak`, a complete game PAK, appears in the exports folder (see [MODDING.md](MODDING.md)) |
| Use game PAK | Turn it on and choose the exported PAK | The game builds and plays from the PAK as from the ISO; turning it off goes back to the ISO |
| Clean up old imports... | Press it after an update or a disc change | It offers to remove imports no longer used; the current one stays and the game still plays |
| Launcher storage: Change folder, Open folder | Choose another folder, then **Open folder** | The launcher uses the new folder; settings, cards and the build come with it and the game still plays. Open folder shows it |
| Remove game | Press **Remove game** and confirm, once with nothing ticked, once with **Also delete this game's saves** and **Also remove shared build and hosting tools** | The imported disc, build and cache are removed (and the saves and tools when ticked); the ISO stays; Build game is offered again |

### Graphics page

| Setting | Steps | Expect |
| --- | --- | --- |
| Window resolution, Borderless fullscreen | Play windowed at 1280 × 720, then fullscreen; in game press **Ctrl+Enter** | The window has that size; fullscreen uses the desktop resolution; Ctrl+Enter switches between them without pressing Start in the game. **Alt+F4** closes the game; Esc does not |
| Aspect ratio | Play with 4:3 original, 16:9 widescreen and 16:9 stretched (21:9 and 32:9 on a wide monitor) | 4:3 keeps black bars at the sides. Widescreen shows more of the room at the sides with correct shapes; stretched pulls the 4:3 picture wider |
| Screen fit | Fit, Native size, Stretch to window, Fill, in a window larger than the picture | Fit keeps the shape with borders; Native size draws at its own size in the middle; Stretch to window fills the window and changes the shape; Fill fills it and crops the edges |
| Vertical sync | On, Off, Adaptive | On: no tearing. Off: tearing may show when the camera pans. Adaptive: tears only below the monitor's refresh rate, where the driver supports it. Game speed is the same with each |
| FPS cap | 30 FPS (original), 60 FPS, 120, 150, Unlimited | 30: the original game. 60: up to 60 updates a second at normal speed. 120, 150 and Unlimited: on Windows with Third or First person, smoothed frames between updates; on Linux they play as 60. Online games keep 30 updates a second (see [FPS cap tooltip](#fps-cap-tooltip-pr-14-pr-33)) |
| Internal resolution | Native, 2×, 4× | Sharper 3D at each step; 4× is the choice for 1440p and 4K (see [Bicubic and Lanczos image scaling](#bicubic-and-lanczos-image-scaling-pr-11)) |
| Texture filtering | Original, Bilinear | Bilinear smooths blocky 3D textures; menus and text keep their look |
| Anisotropic filtering | Off, 2×, 4×, 8×, 16× | Floors and walls seen at an angle stay sharp further away |
| Anti-aliasing | Off, FXAA, SMAA | FXAA and SMAA smooth jagged edges; Off shows them (see [SMAA on Linux](#smaa-on-linux-pr-1)) |
| Image scaling, Sharpening, PS2 dithering | See [Bicubic and Lanczos image scaling](#bicubic-and-lanczos-image-scaling-pr-11), [Sharpening](#sharpening-pr-11) and [PS2 dithering](#ps2-dithering-pr-11) | |
| Picture: Brightness, Gamma, Contrast, Saturation, Screen overlay, Overlay strength, Reset | See [Contrast and saturation](#contrast-and-saturation-pr-15) and [Screen overlays](#screen-overlays-pr-15) | |
| More options: FPS counter | See [FPS counter and frame-time graph](#fps-counter-and-frame-time-graph-pr-29) | |
| More options: Parallel geometry worker | Play a busy room with it on (the default), then off | The game looks and plays the same with both; compare the FPS counter in the same room |
| More options / Movies: Decode movies on the graphics card | Watch the intro movie (Start at the main menu off) with it on, then off | The movie plays either way. If it fails with it on, off plays it on the CPU (see [GPU_MOVIE_SUPPORT.md](GPU_MOVIE_SUPPORT.md)) |
| Live preview | Drag Kevin, scroll, pick a texture pack under the preview | Kevin turns and zooms, and the preview follows every picture setting and the chosen pack (see [Texture pack in the preview](#texture-pack-in-the-preview-pr-11)) |

### Audio page

| Setting | Steps | Expect |
| --- | --- | --- |
| Output device | Choose another output (headphones), play | The game's sound comes from that device |
| Subtitles | Turn on, watch a cutscene with speech | Subtitles show; off hides them |
| Master, Music, Sound effects, Voice, Interface | Set each to 0%, one at a time, and play | Only that part goes quiet (Master: everything) |
| Reset volumes | Press it | All five back to 100% |

### Controls page

| Setting | Steps | Expect |
| --- | --- | --- |
| Input device | Choose the keyboard, then each controller you have (Xbox, DualSense, DualShock 4) | Only the chosen device controls player 1; changes apply at once, also during play. On Linux the keyboard always works beside the chosen pad (see [Keyboard and controllers together on Linux](#keyboard-and-controllers-together-on-linux-pr-3)) |
| Rumble | On, take a hit; then off | The pad rumbles (DualSense too, with its light bar); off: no rumble (see [Rumble on Linux](#rumble-on-linux-pr-3)) |
| Camera mode | See [Camera mode selector](#camera-mode-selector-pr-1) | |
| Control layout | See [Modern layout](#modern-layout-pr-7), [Hybrid layout](#hybrid-layout-pr-27) and [The camera decides the control layout](#the-camera-decides-the-control-layout-pr-33) | |
| Sprint (L3) | See [Sprint (L3)](#sprint-l3-pr-7) | |
| Bindings | Select a binding and press a new button or key; right-click one; press **Reset bindings** | The binding changes at once; right-click clears it; Reset puts them all back. Assigning a key clears its old use |
| Stick dead zone | Set it high, then low | High: small stick moves do nothing. Low: the character reacts to the slightest push (and may drift on a worn stick) |
| Swap left and right sticks, Invert right stick Y | Turn each on and play | The sticks swap roles; up and down on the right stick are reversed |
| Camera settings | See [Camera settings](#camera-settings-pr-8) | |
| Button map, How to play | See [Controls guide: How to play](#controls-guide-how-to-play-pr-12) and [Button map tooltips](#button-map-tooltips-pr-27) | |

### Game options page

The page itself is tested in [Game options page](#game-options-page-pr-4). Each setting has its
own test: [Start at the main menu](#start-at-the-main-menu-pr-4),
[Pause when the window loses focus](#pause-when-the-window-loses-focus-pr-29),
[Photo mode](#photo-mode-pr-29) (**Open folder**), [Auto aim](#auto-aim-pr-8),
[HUD](#hud-pr-9), [Partner chatter](#partner-chatter-pr-9) and the note at the bottom
([Feature texts](#feature-texts-pr-33)).

### Memory cards page

| Control | Steps | Expect |
| --- | --- | --- |
| Your cards, Add card | Add a card, select it, start the game and save | The save lands on the selected card; the card in use is marked IN USE and its location shows |
| Back up card | Press it with the game closed | A ZIP of the card is made |
| Delete card | Delete a card you added and confirm | It is gone from the list; launcher-made card data goes to the Trash; an external folder is left on disk |
| During play | Open the page while the game runs | Card changes are disabled ("Close the game to switch cards") |

### Co-op page

Online play itself is in [section 12](#12-online-and-quality-of-life).

| Control | Steps | Expect |
| --- | --- | --- |
| Play alone | Choose it and press Play | Single player with AI partners; no connection |
| Player name | Type 3 letters, then a valid name, then one with a space | Only 4 to 10 letters, numbers or underscores inside the name are accepted; a taken name is reported before the game starts |
| Host a game | Choose it, pick the address friends use, press **Copy address** | The server starts without a terminal (the first time it prepares its tools); the address is copied; changing it restarts the server |
| Ports, Reset ports | Change the TCP and UDP ports, then reset them | Changed ports are used; a busy port names the program using it; Reset gives 10128 and 9091 |
| Request port forwarding (UPnP) | Turn it on while hosting | The router forwards the ports where it supports UPnP; carrier-grade NAT is explained |
| Allow through Windows Firewall (Windows) | Press it and accept the administrator prompt | Two inbound rules for the hosting ports are added (see [Name: RE: Outbreak Enhanced](#name-re-outbreak-enhanced-pr-28)) |
| Join a game | Choose it on a second computer on the same network; press **Search again**; type the host's address | The host's game is listed; a typed address works too |
| Take me to the waiting room automatically | Leave it on, host and join, press Play | Both games go from the title to Network and into the host's waiting room; pressing a button stops the automation |

### Cheats page

| Control | Steps | Expect |
| --- | --- | --- |
| Enable cheats, the list | Turn on, tick a cheat, play | The cheat works on the next launch; turning **Enable cheats** off keeps the ticks but plays without them |
| Import .pnach, Open cheats folder, Reload | Import a PCSX2 `.pnach` file for the disc | Its cheats appear in the list |

### Mods page

| Control | Steps | Expect |
| --- | --- | --- |
| Import mod, enable, Reload | Tick the bundled **Randomizer** and play alone twice | Weapons, ammunition, items and enemy spawns are shuffled, differently each launch; joining players get the host's; unticked plays the normal game (see [MODDING.md](MODDING.md#randomizer)) |
| Open mods folder | Press it | The folder opens; mods dropped there appear after **Reload** |
| Delete | Delete a mod you have a copy of | It goes to the Trash and the launcher stays open (see [Removing a texture pack](#removing-a-texture-pack-pr-13)) |

### Texture packs page

See [Texture packs page](#texture-packs-page-pr-11), [HD texture packs](#hd-texture-packs-pr-11) and
[Removing a texture pack](#removing-a-texture-pack-pr-13).

### Launcher page

| Setting | Steps | Expect |
| --- | --- | --- |
| Launcher font | Outbreak, Segoe UI, Tahoma | The whole launcher changes font at once (Outbreak needs an imported game) |
| Launcher language | English | The only language for now |
| Background movies | Turn off, go to Play | The still artwork shows instead of the movies |

### Developer page

| Setting | Steps | Expect |
| --- | --- | --- |
| Record slowdowns, Sensitive detection | Turn on, play a busy room, press **Mark problem** during a hitch | **Open performance reports** shows a report for the session; **Export report** saves it (see [LIVE_SLOWDOWN_CHECKER.md](LIVE_SLOWDOWN_CHECKER.md)) |
| Frame timing | See [Record a played session](#record-a-played-session-pr-14) | |
| Game clock and position, Audio and disc service stalls | Turn on, play a minute | Their logs appear in the session folder |
| Packet timing, Transport log, SN@P packet log | Turn on, play online | Their logs appear in the session folder (co-op only) |
| Open session folders, View logs | Press each | The session folders open; View logs opens the Log page |

### Log page

| Control | Steps | Expect |
| --- | --- | --- |
| Session, Stream, Follow | Start the game, open the page, pick the session and each stream, tick **Follow** | The log shows and scrolls with new lines while Follow is on |
| Open log file, Open log folder | Press each | The file and its folder open |

## 5. Controls

### Modern layout (PR #7)

- **Steps:** **Controls > Control layout: Modern**, **Camera mode: Third person**; start a scenario
  as Kevin and try each row of the table. Then choose **Fixed** and **Original**.
- **Expect:** each input does what the table says; menus and cutscenes still use the original
  buttons. Original gives the PS2 buttons back.

  | Input | Expect |
  | --- | --- |
  | Left stick / click L3 | The character moves and the camera follows / sprint ([Sprint (L3)](#sprint-l3-pr-7)) |
  | Right stick, R3 | The camera looks around; tap R3: camera behind the character; hold R3: third or first person ([Follow camera](#follow-camera-pr-8)) |
  | LT, then RT | Aim stance with a crosshair, then fire |
  | RT alone | [Quick shot](#quick-shot-pr-8) |
  | RB | Forward stance ([Every original action in Modern](#every-original-action-in-modern-pr-12)) |
  | LT + B | The character's special action ([Every character's special action](#every-characters-special-action-pr-12)) |
  | Left stick back + B | Quick turn |
  | A / B / X / Y | Interact / cancel (held while moving: run) / reload / status screen |
  | LB tap; LB + D-pad | Wait call; second set of calls |
  | D-pad | Go, Come on, Help, Thanks |
  | Start / Back | Map / PAUSE (hold: ad-lib, see [Back: tap for PAUSE, hold for an ad-lib](#back-tap-for-pause-hold-for-an-ad-lib-pr-8)) |
- **Automated:** `modern_layout_check` (fast checks); a runtime check with
  `REO_CHECK_CAMERA=third REO_CONTROL_LAYOUT=modern REO_PAD_SCRIPT_AS_CONTROLLER=1` and a
  `REO_PAD_SCRIPT`, which sends the scripted presses through the layout.

### Sprint (L3) (PR #7)

- **Steps:** Modern layout. **Controls > Sprint (L3): Click to toggle**; in a scenario click L3,
  walk, click it again. Then choose **Hold** and hold L3 while walking.
- **Expect:** toggle: each click starts and stops running. Hold: the character runs while L3 is
  held. Aiming ends a toggled sprint (PR #12).
- **Automated:** `modern_layout_check`.

### Modern layout on the keyboard (PR #8)

- **Steps:** **Controls > Input device: Keyboard**, Control layout **Modern**, Third person. Play
  with the keys, then also with a controller.
- **Expect:** each key does what its binding on **Controls** says (the Modern translation is for
  controllers). A controller used at the same time plays the Modern layout.
- **Automated:** `keyboard_input_check` (fast checks).

### Every original action in Modern (PR #12)

- **Steps:** Modern layout, Third person, Kevin. Press RB, then RT while holding it; tap LB; hold
  LB and press the D-pad; hold LB and press R3; pull the left stick back and press B; attack from
  the forward stance. Open **Controls > Button map > How to play** and try each action it lists.
- **Expect:**
  - RB is the forward stance (the PS2's R2); RT fires from it, and Kevin's Pot-Shot arms in it.
  - An LB tap is the Wait call (the PS2's R3); LB + D-pad gives the second set of calls; LB + R3
    sends R3 to the game instead of the camera.
  - Back + B is the quick turn; the forward stance gives the low attack.
  - Every original action can be done, and no two share a button.
- **Automated:** `modern_layout_check`; runtime checks with `REO_PAD_SCRIPT_AS_CONTROLLER=1`, a
  `REO_PAD_SCRIPT` and `REO_ACTOR_LOG=1`, compared with the same moves on the Original buttons.

### Every character's special action (PR #12)

- **Steps:** with each of the eight characters, Modern layout, press LT + B, then RB + B; hold B;
  mash B. Repeat Mark's guard and quick turn in First person.
- **Expect:** Kevin kicks, Mark guards, Jim plays dead, George tackles, David throws his wrench,
  Alyssa steps back, Yoko escapes and Cindy ducks, from both stances, held or mashed: the same as
  R1/R2 + Circle on the Original buttons.
- **Automated:** a runtime check with `REO_TEST_CHARACTER=0..7` (0 is Kevin, the first on the
  select screen), `REO_ACTOR_LOG=1`, `REO_PAD_SCRIPT_AS_CONTROLLER=1` and a `REO_PAD_SCRIPT`.

### Back: tap for PAUSE, hold for an ad-lib (PR #8)

- **Steps:** Modern layout, in a scenario. Tap Back; resume. Then hold Back.
- **Expect:** a tap opens PAUSE. Holding plays one of the character's ad-lib lines and does not open
  PAUSE.
- **Automated:** `modern_layout_check`.

### Hybrid layout (PR #27)

- **Steps:** **Control layout: Hybrid**, **Camera mode: Fixed**. In a scenario:
  1. press each D-pad direction, then the left stick;
  2. walk through a camera cut while holding the stick;
  3. try the right stick, R3, Y, then LT and RT;
  4. play with the keyboard's movement keys.
- **Expect:**
  - Each direction walks toward that screen direction at once, with no turning in place. The
    keyboard's movement keys do the same.
  - Through a cut the character keeps walking the same way until you let go or push more than
    about 35° another way.
  - The right stick makes the calls and R3 is the Wait call. Y opens the status screen; LT aims
    and RT fires.
- **Automated:** `modern_layout_check`; a runtime check with `REO_CONTROL_LAYOUT=hybrid`,
  `REO_PAD_SCRIPT_AS_CONTROLLER=1`, `REO_CHECK_PLAY_SECONDS=30`, a `REO_PAD_SCRIPT` of D-pad presses
  (`RIGHT`, `UP`, `LEFT`, `DOWN`) and screenshots to see where the character walks.

### Fixed camera never plays the Modern layout (PR #10)

- **Steps:** **Camera mode: Fixed**, look at Control layout. From a checkout, run a runtime check
  (it plays the Fixed camera) with Modern asked for:

  ```bash
  REO_CONTROL_LAYOUT=modern REO_CHECK_PLAY_SECONDS=30 build-launcher/linux-x64/Outbreak.Launcher --runtime-check
  ```

- **Expect:** the launcher offers only Original and Hybrid with the Fixed camera. A game started
  with Modern and the Fixed camera plays the Original buttons, and the check passes.
- **Automated:** `modern_layout_check` (Modern counts only with a modern camera).

### The camera decides the control layout (PR #33)

- **Steps:**
  1. **Controls > Camera mode: Third person**, then open **Control layout**.
  2. **Camera mode: Fixed**, choose **Hybrid** under Control layout; switch to **First person** and
     back to **Fixed**.
  3. In game, on PAUSE > MODERN SETTINGS, change **Camera** between Fixed, Third and First person
     and press left and right on **Control layout** with each; exit the game.
- **Expect:**
  - Third and First person: Control layout shows **Modern** and cannot change; the note under it
    says why. Fixed: only **Original** and **Hybrid** can be chosen (Modern is greyed out).
  - Switching to a modern camera selects Modern; back on Fixed, Hybrid comes back (the Fixed
    camera keeps its own choice).
  - In game the Control layout row follows the camera the same way; with a modern camera it stays
    Modern and "Third/First person use Modern" shows under the page while the row is selected.
    After the game exits the launcher shows the camera and layout you left it with.
  - A settings file from before this change with Modern and Fixed opens as Hybrid.
- **Automated:** `modern_layout_check`, the launcher cross-tests (`ControlLayoutTests`,
  `KeyboardInputTests`) and the launcher build check.

### Controls guide: How to play (PR #12)

- **Steps:** **Controls > Button map > How to play**; switch Original, Modern and Hybrid.
- **Expect:** the guide lists every button, every move and each character's special action for
  the chosen layout. The keyboard note changes with it.
- **Automated:** cross-tests (`ControlLayoutTests`: every button and character covered); the
  launcher build check (the guide for each layout).

### Button map tooltips (PR #27)

- **Steps:** on **Controls > Button map**, hover each binding with each layout chosen.
- **Expect:** each tooltip says what that PS2 button does in the chosen layout; for the keyboard
  only Hybrid's movement keys differ. The hints point to How to play below the bindings.
- **Automated:** the launcher build check (each layout's hint, guide, keyboard note and D-pad
  tooltip).

### Keyboard and controllers together on Linux (PR #3)

- **Steps:** on Linux, play with the keyboard and a controller at the same time.
- **Expect:** both inputs work together, and keys keep their bindings.
- **Automated:** `keyboard_input_check` (fast checks).

### Mouse look (PR #3)

- **Steps:** Third person. Click in the game window and move the mouse; aim with the right mouse
  button; press **C**; click again, then switch to another window.
- **Expect:** a click captures the mouse and it turns the camera; the right button aims. **C**
  frees the mouse, and so does leaving the window.
- **Automated:** none; check by hand.

### Rumble on Linux (PR #3)

- **Steps:** on Linux, **Controls > Rumble** on; take a hit with an Xbox pad, then a DualSense.
- **Expect:** each pad rumbles.
- **Automated:** none; check by hand.

## 6. Camera and aiming

### Camera mode selector (PR #1)

- **Steps:** **Controls > Camera > Camera mode**: Fixed, Third person, First person (experimental);
  play a room with each. Then start a launcher with a `settings.json` saved by a version before
  2.0 that had the modern camera on.
- **Expect:**
  - One box with the three choices. Fixed is the original angles; Third person is behind the
    character; First person is at the head.
  - The older settings file keeps its camera choice.
- **Automated:**

  ```bash
  REO_CHECK_CAMERA=third REO_CHECK_PLAY_SECONDS=30 build-launcher/linux-x64/Outbreak.Launcher --runtime-check
  ```

  Then the same with `REO_CHECK_CAMERA=first`. `report.json` reports the camera's motion
  (`largestOutwardStep`).

### Follow camera (PR #8)

- **Steps:** Third person. Walk in a circle; look around with the right stick and let go; tap R3;
  hold R3.
- **Expect:** moving swings the camera behind the character. After a look it keeps your view for
  about 1.2 s before following again. Tap R3: the camera goes behind the character. Hold R3: it
  switches between Third and First person.
- **Automated:** `REO_CHECK_CAMERA=third` runtime check.

### Camera settings (PR #8)

- **Steps:** on **Controls > Camera**, change Distance, Height, Shoulder offset, Field of view and
  Aiming field of view. Then try the rest of the camera settings one at a time:
  - **Camera shoulder** (left or right);
  - **Camera follows the character** off;
  - **Move while aiming**;
  - **Mouse look** off, **Invert vertical look**;
  - **Mouse sensitivity** and **Stick look speed** at 50% and 200%;
  - **Reset camera settings**.
- **Expect:**
  - Each slider changes the view on the next launch (or at once from MODERN SETTINGS).
  - Camera shoulder puts the character on the other side of the screen.
  - With Camera follows off, moving no longer swings the camera behind the character; R3 still
    does.
  - Move while aiming lets the character walk slowly with the weapon raised; off, aiming stands
    still.
  - Mouse look off: the mouse does not turn the camera. Invert: pushing up looks down.
  - The two speeds make the camera turn slower and faster.
  - Reset puts every camera setting back (Distance 170, Shoulder offset 45, Height 155, Field of
    view 50°, Aiming field of view 40°, both speeds 100%).
- **Automated:** `REO_CHECK_CAMERA=third REO_CHECK_CAMERA_DISTANCE=260` runtime check.

### First person at the head (PR #8)

- **Steps:** First person. Walk, turn and look down; stand close to a wall.
- **Expect:** the view is at the character's head. The head, arms and body do not block the view
  (a near plane clips them); the hands and gun show while aiming. Known: an AI partner standing
  right in front of you clips through the near plane.
- **Automated:** `REO_CHECK_CAMERA=first` runtime check with screenshots.

### Crosshair (PR #6)

- **Steps:** play in Third and First person with **Show crosshair** on, then with the Fixed camera,
  then with **Show crosshair** off.
- **Expect:** a crosshair at the exact centre of the screen in Third and First person, whether or
  not you aim. None with the Fixed camera, or with **Show crosshair** off.
- **Automated:** runtime check screenshots (the crosshair at 512, 384 of a 1024 × 768 frame in both
  views, none with the Fixed camera).

### First-person aim view (PR #6)

- **Steps:** First person; hold LT and look around with the right stick, then fire.
- **Expect:** the view aims the gun: the shot goes where you look, and the game's own aim turn does
  not pull it away. As the gun comes up, the eye glides up and back.
- **Automated:** `REO_CHECK_CAMERA=first` runtime check screenshots.

### First-person hands and gun in the lower right (PR #9)

- **Steps:** First person; aim with Kevin's .45 Auto, Mark's handgun and a character without a
  firearm.
- **Expect:** the hands and gun sit in the lower right and do not cover the crosshair; an empty
  hand also sits in the lower right.
- **Automated:** `REO_CHECK_CAMERA=first` runtime check screenshots.

### Auto aim (PR #8)

- **Steps:** **Game options > Aiming > Auto aim** on. Near a zombie, hold LT, press LB, and leave
  the sticks still. Then turn Auto aim off and aim again.
- **Expect:** LT glides the camera onto the enemy the game targets, LB switches to the next enemy,
  and with the sticks still the game's own aim holds the target. Off, LT aims where the camera
  looks.
- **Automated:** none for the lock onto a zombie; test it by hand.

### Quick shot (PR #8)

- **Steps:** Modern layout, near a zombie: press RT alone, without LT.
- **Expect:** one quick attack: the character raises the weapon, fires once and lowers it.
- **Automated:** `modern_layout_check`.

## 7. In-game settings

### In-game settings panel (PR #8)

- **Steps:** in gameplay press Back for PAUSE, then RB. Change a row, return to play, then exit the
  game.
- **Expect:** RB opens the settings over PAUSE. A change applies as soon as you return to play.
  After the game exits, the launcher shows the changed value.
- **Automated:** the screenshot check under
  [MODERN SETTINGS on the PAUSE screen](#modern-settings-on-the-pause-screen-pr-24).

### Rows that apply, and scrolling (PR #9)

- **Steps:** open the settings with each camera mode; scroll to the end of the list.
- **Expect:** the settings open with every camera. With the Fixed camera only the rows that apply
  show (see the table under [MODERN SETTINGS on the PAUSE screen](#modern-settings-on-the-pause-screen-pr-24)).
  A list longer than the page scrolls.
- **Automated:** `modern_layout_check` (the rules for each row).

### Live camera switch (PR #9)

- **Steps:** on the page, change Camera between Fixed, Third and First person.
- **Expect:** the camera changes as soon as you return to play.
- **Automated:** none; check by hand.

### MODERN SETTINGS on the PAUSE screen (PR #24)

- **Steps:**
  1. In gameplay press Back. Move between SCREEN ADJUST and DEFAULT SETTING and select **MODERN
     SETTINGS**, press A.
  2. On the page scroll down, change Distance with right, press B, then Back to resume.
  3. Press RB on PAUSE. Then return to the main menu and choose QUIT GAME.
- **Expect:**
  - The row is drawn in the game's font, green when selected. Up and down move off it with the
    cursor sound. The brightness value now sits beside BRIGHTNESS ADJUST to make room.
  - The page has MORE marks while scrolling. Distance goes 170 → 180. B returns to PAUSE with the
    row still selected.
  - RB opens the same page.
  - QUIT GAME still asks its question, without the new row.
  - After the game exits the launcher shows the changed values.
- **Every row:** change each one, return to play and check it took effect at once.

  | Section | Rows | With the Fixed camera |
  | --- | --- | --- |
  | CAMERA | Camera, Distance, Shoulder, Shoulder offset, Height, Field of view, Aiming field of view, Camera follows, Crosshair, Invert vertical look, Stick look speed, Mouse sensitivity | Only Camera |
  | AIMING | Auto aim, Move while aiming | Only Auto aim |
  | CONTROLS | Control layout, Sprint (L3) | Both (Original or Hybrid) |
  | HUD (EXPERIMENTAL) | Virus gauge always on, Health, Weapon and ammo | All |
  | PARTNERS | Partner chatter | Shown |
  | PHOTO | Photo mode | Hidden |
- **Automated:** `modern_layout_check` covers the rows, labels and the font's letter budget. To see
  the page in screenshots:

  ```bash
  REO_CHECK_PLAY_SECONDS=30 REO_GPU_SHOT_EVERY_SECONDS=1 REO_PAD_SCRIPT="49.0:SELECT:0.2,50.5:R1:0.2" build-launcher/linux-x64/Outbreak.Launcher --runtime-check
  ```

### Photo mode (PR #29)

- **Steps:**
  1. In Third or First person, open PAUSE > **MODERN SETTINGS** > **Photo mode** and press A.
  2. Move with the left stick, look with the right stick, go down and up with LB and RB. Push the
     camera into a wall and far from the character.
  3. Press A to save a photo, then B. In the launcher, **Game options > Photo mode > Open folder**.
  4. Repeat with a screen overlay and the HUD on. Then look for the row with the Fixed camera.
- **Expect:**
  - The PAUSE screen goes away while the game stays paused.
  - The camera stays within a few metres of the character and in front of walls.
  - The PNG matches the picture, overlay and picture options included, without the hint, FPS
    counter or HUD (its colours: [Photos came out blue](#photos-came-out-blue-pr-33)).
  - B returns to the page, and the game's own view is back.
  - The Fixed camera has no Photo mode row.
- **Automated:** `modern_layout_check`, and this runtime check. Look for `[PHOTO-MODE] started`,
  `saved photo-…png` and `left` in the log, and the PNG in `data/photos`:

  ```bash
  REO_CHECK_CAMERA=third REO_CHECK_PLAY_SECONDS=30 REO_GPU_SHOT_EVERY_SECONDS=1 REO_PAD_SCRIPT_AS_CONTROLLER=1 REO_PAD_SCRIPT="49.0:SELECT:0.2,50.5:R1:0.15,51.5:UP:0.15,52.5:CROSS:0.15,53.5:RRIGHT:0.6,54.8:LUP:0.5,56.0:CROSS:0.15,58.0:CIRCLE:0.15,59.0:CIRCLE:0.15" build-launcher/linux-x64/Outbreak.Launcher --runtime-check
  ```

## 8. HUD, partners and game options

### Game options page (PR #4)

- **Steps:** look at the sidebar in a fresh data folder, before and after a game is installed; open
  **Game options**.
- **Expect:** **Game options** sits below **Audio** and is greyed out until a game is installed.
  **Start at the main menu** is there (it was on the Launcher page) and is off on a new install;
  a saved setting keeps its value.
- **Automated:** the launcher build check visits the page.

### Start at the main menu (PR #4)

- **Steps:** turn **Game options > Start at the main menu** on, then press **Play File #1**.
- **Expect:** the game opens at the main menu with no logos, intro or title. Off plays them all.
- **Automated:** the launcher build check (`REO_SKIP_INTRO` follows the switch).

### HUD (PR #9)

- **Steps:** **Game options > HUD**: turn on Virus gauge always on, Health and Weapon and ammo, one
  at a time. Take damage, reload, open the status screen.
- **Expect:**
  - Lower right: the virus percentage, a health ring coloured by condition (green Fine, orange
    Caution, red Danger), and the weapon with loaded rounds in the ring and carried rounds beside
    it.
  - Hidden in menus, the status screen and cutscenes. The HUD follows the character you play.
- **Automated:** `REO_CHECK_HUD=1` with screenshots.

### HUD and First person marked experimental (PR #10)

- **Steps:** read **Game options > HUD**, the HUD section on MODERN SETTINGS and the Camera mode
  list.
- **Expect:** the HUD hint starts with "Experimental.", the in-game section is HUD (EXPERIMENTAL),
  and the camera list says "First person (experimental)".
- **Automated:** `check_reference.py` (the launcher texts).

### Partner chatter (PR #9)

- **Steps:** **Game options > Partners > Partner chatter**: Less, then Off; play a few minutes with
  AI partners.
- **Expect:**
  - Less: at most one ad-lib from each partner every 20 seconds. Off: none.
  - Your own lines, scripted dialogue and online players are unchanged.
- **Automated:** `REO_CHECK_CHATTER=less` / `off`.

### Pause when the window loses focus (PR #29)

- **Steps:** turn **Game options > Pause when the window loses focus** on. In single play, switch to
  another window; do it again during a door or cutscene. Then repeat in an online game.
- **Expect:**
  - PAUSE opens by itself. During a door or cutscene it opens when that ends.
  - Online games keep running.
- **Automated:** `REO_CHECK_PAUSE_ON_FOCUS_LOSS=1`; switch away from the game window while it runs
  and look for `[FOCUS-PAUSE]` lines in the log.

## 9. Graphics

### Texture packs page (PR #11)

- **Steps:** on **Texture packs**, import a pack `.zip`, then a pack folder. Tick **Use texture
  packs**, order the two, untick one. Press **Open texture packs folder**, drop a `.zip` there and
  press **Reload**.
- **Expect:** the packs are listed for the game's serial and copied into the data folder's
  `texture-packs`. Ticks and order apply on the next launch. A dropped zip appears after Reload and
  is used at once while no list was saved for the game. The page lists the kinds of textures not
  replaced yet.
- **Automated:** cross-tests (the catalogue and the environment the game gets).

### HD texture packs (PR #11)

- **Steps:** with a PCSX2-format pack for File #1 (such as the NoBigDeal pack) enabled and
  **Internal resolution 4×**, play J's Bar. Enable a second pack above it.
- **Expect:**
  - The pack's textures appear in game (the bar's wood, the window, the street). With two packs,
    the higher one wins.
  - `stderr.log` has a `[TEXTURE-PACK] stats replaced=… matched=…` line.
  - Not replaced yet: partly used textures, textures with mipmaps and GPU-drawn effects.
  - GPU memory for the pack levels off (2 GB budget, least recently used dropped first).
- See [TEXTURE_PACKS.md](TEXTURE_PACKS.md).
- **Automated:** cross-tests (texture names against the C library, PNG decoding); a runtime check
  with `REO_CHECK_RESOLUTION=4` and a pack enabled.

### Texture pack in the preview (PR #11)

- **Steps:** on **Graphics**, pick a pack under the preview.
- **Expect:** Kevin in the preview wears the pack's textures.
- **Automated:** cross-tests (the preview names Kevin's textures the same way as the game).

### Bicubic and Lanczos image scaling (PR #11)

- **Steps:** **Graphics > Rendering**: Internal resolution 4×, then Image scaling Bicubic and
  Lanczos, on a 1440p or 4K screen and in a small window (downscaling).
- **Expect:** a sharper picture than bilinear at 1440p and 4K, without shimmer when the window is
  smaller than the picture. The preview shows each change.
- **Automated:** `REO_CHECK_RESOLUTION=4` runtime check.

### Sharpening (PR #11)

- **Steps:** **Graphics > Rendering > Sharpening**: Low, Medium, then High.
- **Expect:** edges and textures crisper at each step; Off is unchanged. The preview shows each
  step.
- **Automated:** none; compare by eye.

### PS2 dithering (PR #11)

- **Steps:** turn **PS2 dithering** off and look at gradients (a dark wall, fog); then on.
- **Expect:** off: smooth gradients with no dither pattern. On: the original pattern.
- **Automated:** none; compare by eye.

### Contrast and saturation (PR #15)

- **Steps:** **Graphics > Picture**: move Contrast and Saturation and watch the preview; play; press
  Reset.
- **Expect:**
  - The preview and the game change with each setting.
  - `stderr.log` has `[HOST-GRAPHICS] contrast=… saturation=…` with your values.
  - Reset puts all six back (100%, 1.00, 100%, 100%, None, 50%).
- **Automated:** cross-tests (the settings reach the renderer, invalid values are clamped, the
  preview is unchanged at neutral values and changes with each setting).

### Screen overlays (PR #15)

- **Steps:**
  1. **Graphics > Picture**: choose each Screen overlay (Scanlines, CRT, Curved CRT, LCD grid) and
     move Overlay strength.
  2. Play with each overlay in Third person, with **More options > FPS counter** on.
- **Expect:**
  - The preview changes with each overlay; Overlay strength is greyed out while the overlay is
    None.
  - Curved CRT bends the picture with rounded black corners.
  - The FPS counter, crosshair and MODERN SETTINGS page stay sharp, not covered by the overlay.
  - `stderr.log` has `[HOST-GRAPHICS] … overlay=… strength=…` with your values.
- **Automated:** one runtime check per overlay:

  ```bash
  REO_CHECK_CAMERA=third REO_CHECK_OVERLAY=curved-crt REO_CHECK_OVERLAY_STRENGTH=70 REO_CHECK_CONTRAST=120 REO_CHECK_SATURATION=150 REO_GPU_SHOT_EVERY_SECONDS=1 build-launcher/linux-x64/Outbreak.Launcher --runtime-check
  ```

## 10. Main menu: QUIT GAME

### QUIT GAME (PR #15)

- **Steps:** reach the main menu; press down to the last row and press A.
- **Expect:**
  - Six rows, the last **QUIT GAME** in the menu's own lettering, dim until selected.
  - A closes the game window (exit code 0), as closing the window does.
  - The log has `[QUIT-GAME] quit chosen`.
- **Automated:**

  ```bash
  REO_CHECK_QUIT_GAME=1 REO_GPU_SHOT_EVERY_SECONDS=1 build-launcher/linux-x64/Outbreak.Launcher --runtime-check
  ```

  It passes when the game closes by itself within 30 s with exit code 0. `report.json` shows
  `"quitGame": true`.

## 11. Performance and diagnostics

### Steady 30 in busy scenes at 60 fps (PR #14)

- **Steps:** **Graphics > FPS cap: 60 FPS** and **More options > FPS counter** on. Play a busy room.
- **Expect:**
  - Busy moments hold a steady 30 for a few seconds instead of juddering between 60 and 30, then
    go back to 60.
  - `[GAME-RATE-STATS]` lines in `stderr.log` show `held-30` and `holds`.
- **Automated:** `game_rate_check` (fast checks); a runtime check with `REO_CHECK_FPS=60`.

### FPS cap tooltip (PR #14, PR #33)

- **Steps:** hover **Graphics > FPS cap**.
- **Expect:** it says that 60 holds a steady 30 in busy scenes (PR #14), and that 120, 150 and
  Unlimited add smoothed frames only on Windows with a modern camera and play as 60 on Linux
  (PR #33).
- **Automated:** none; check by hand.

### FPS counter and frame-time graph (PR #29)

- **Steps:** turn **Graphics > More options > FPS counter** on and play at **FPS cap: 60 FPS**.
- **Expect:** the frame rate in the upper right and, under it, the last 120 frames as bars: green
  for smooth 60 fps frames, yellow up to a 30 fps frame, red for longer hitches.
- **Automated:** `performance_check` (the frame times); a runtime check with
  `REO_CHECK_FPS=60 REO_CHECK_FPS_COUNTER=1` (`[PERFORMANCE-OVERLAY]` lines in the log with
  `graph=1`).

### The 30 FPS cap is the original game on Windows (PR #33)

- **Steps:** on Windows, Third person, FPS counter on: play at **FPS cap: 30 FPS**, then at 60.
- **Expect:** at 30 the camera moves at 30 pictures a second, as in the original game (no smoothed
  in-between frames), and the counter reads 30. At 60 and above it stays smooth.
- **Automated:** the launcher cross-tests (`REO_CAMERA_WARP=0` at the 30 cap).

### Record a played session (PR #14)

- **Steps:** **Developer > Frame timing** on; play 10 minutes or more and close the game. Then:

  ```bash
  python3 tools/play_timing/report.py ~/.local/share/OutbreakEnhanced/sessions/<session>
  ```

- **Expect:** the session folder has `frames.csv`, `updates.csv` and `input.csv`. The report gives
  frame rate, 1% and 0.1% lows, frame time, pacing (late frames, time held at 30), render latency,
  input latency with stages, and a per-minute table. Memory levels off over the session; a rising
  line means a leak.
- **Automated:** none; record a session by hand.

### Input a frame sooner on Linux (PR #14)

- **Steps:** on Linux, record a session at 60 fps with a controller, a few minutes of light
  gameplay, and run `report.py`. Tap LB and hold R3 in the Modern layout.
- **Expect:** average input latency in light gameplay is about 16 ms, with almost nothing between
  the poll and the pad feeder (reports from before PR #33 showed 32 ms; before PR #14, 48 ms). The
  LB tap still makes the Wait call and the R3 hold still switches the view.
- **Automated:** none; record a session by hand.

### Windows reads the controller as each update starts (PR #33)

- **Steps:** on Windows, record a session with a controller and compare its input latency with an
  alpha.2 build. Play through a loading screen too.
- **Expect:** the input latency is not worse; buttons and sticks respond with no missed presses,
  also while the game loads.
- **Automated:** Windows CI compiles it; check by hand.

### Camera profile (PR #33)

- **Steps** (from a checkout):

  ```bash
  REO_CAMERA_PROFILE=1 REO_CHECK_CAMERA=third REO_CHECK_PLAY_SECONDS=30 build-launcher/linux-x64/Outbreak.Launcher --runtime-check
  ```

- **Expect:** `[CAMERA-PROFILE]` lines in `stderr.log` every 600 frames, with the camera hook's time
  per frame (about 0.2 ms).

### Third and first person dips (known issue)

- **Status:** known and not fixed yet; it gets its own investigation (the review sheet's High
  frame-rate item). Measured for PR #33 with `REO_CHECK_FPS=60`: Third person ran 49 updates a
  second against 55 with the Fixed camera, with twice the 30 Hz holds; the camera hook itself
  takes 0.2 ms a frame (`REO_CAMERA_PROFILE=1`), so the time goes to drawing the wider view
  (VIF1/VU1), at 1× resolution too.
- **Steps:** record a 10-minute session in Third person with a texture pack and run `report.py`.
- **Note:** the minutes with the lowest 1% lows, to compare against later fixes.

## 12. Online and quality of life

The online tests need two computers: one chooses **Co-op > Host a game**, the other **Join a
game**, and both play a scenario together. The Co-op page's settings are in
[Co-op page](#co-op-page).

### Zombies stay in place online (PR #1, from igorgum/reo)

- **Steps:** host and join; watch the zombies on the joining player's screen.
- **Expect:** zombies do not teleport.
- **Automated:**

  ```bash
  c++ -std=c++20 -O2 -pthread tools/native_netcode_check/main.cpp network/native/native_netcode.cpp -o /tmp/netcode-check && /tmp/netcode-check
  ```

  The server tests need the pinned openSNAP source with this project's patches. **Linux validation**
  runs them on every pull request (Server compatibility); to run them yourself, follow
  [the server README](../network/server/README.md).

### Doors and item pickup without waits (PR #1, from igorgum/reo)

- **Steps:** walk through doors and pick up items together.
- **Expect:** doors lead straight into the next room, and item pickup has no wait.
- **Automated:** the netcode check above.

### Smooth movement of the other player (PR #1, from igorgum/reo)

- **Steps:** watch the other player walk, run and aim.
- **Expect:** their walking and aiming look smooth.
- **Automated:** the netcode check above.

### Skip votes in cutscenes (PR #1, from igorgum/reo)

- **Steps:** press Start in a cutscene on one computer.
- **Expect:** the cutscene shows "X/Y players voted to skip".

### Quick connection and sign-in (PR #1, from igorgum/reo)

- **Steps:** join from the title screen to the waiting room.
- **Expect:** the connection and sign-in screens pass without long waits.

### Start skips the logos and opening movie (PR #1, from igorgum/reo)

- **Steps:** with **Start at the main menu** off, start the game and press Start during the logos.
- **Expect:** Start skips the logos and the opening movie.

### Quick save and load (PR #1, from igorgum/reo)

- **Steps:** save and load at a typewriter.
- **Expect:** saving and loading take moments, not seconds.

### Character select shows type and stats (PR #1, from igorgum/reo)

- **Steps:** open character select in single play.
- **Expect:** it shows each character's type and stats.

## 13. Every bug fix

Each fix this edition made, newest first, each with its own test below. Fixes marked
*(maintainers)* are in the build, release or check tools.

| Fix | PR | Test |
| --- | --- | --- |
| Build game kept a second copy of the disc | #35 | [Build game kept a second copy of the disc](#build-game-kept-a-second-copy-of-the-disc-pr-35) |
| The downloaded libraries kept their whole history | #35 | [Downloaded libraries kept their whole history](#downloaded-libraries-kept-their-whole-history-pr-35) |
| Photos came out blue (red and blue swapped) | #33 | [Photos came out blue](#photos-came-out-blue-pr-33) |
| The FPS counter read 60 at the 30 FPS cap | #33 | [The FPS counter read 60 at the 30 FPS cap](#the-fps-counter-read-60-at-the-30-fps-cap-pr-33) |
| `report.py` latencies were one refresh too long | #33 | [report.py latencies were one refresh too long](#reportpy-latencies-were-one-refresh-too-long-pr-33) |
| Prepare release stopped for alpha.2 (no notes section) *(maintainers)* | #32 | [Prepare release stopped for alpha.2](#prepare-release-stopped-for-alpha2-pr-32) |
| Checks grew `build-linux/` *(maintainers)* | #32 | [Checks grew build-linux](#checks-grew-build-linux-pr-32) |
| Builds ran the computer out of memory | #31 | [Builds ran the computer out of memory](#builds-ran-the-computer-out-of-memory-pr-31) |
| Every build made a new graphics-check folder | #31 | [A new graphics-check folder for every build](#a-new-graphics-check-folder-for-every-build-pr-31) |
| Every runtime check made a new data folder and disc copy *(maintainers)* | #31 | [Every runtime check made a new data folder](#every-runtime-check-made-a-new-data-folder-pr-31) |
| Session logs, game copies and old game sources were never removed | #31 | [Session logs, game copies and old game sources piled up](#session-logs-game-copies-and-old-game-sources-piled-up-pr-31) |
| Prepare release: "The AppImage is not executable" *(maintainers)* | #29 | [The AppImage is not executable](#the-appimage-is-not-executable-pr-29) |
| Runtime checks took input from plugged-in controllers *(maintainers)* | #29 | [Runtime checks took input from plugged-in controllers](#runtime-checks-took-input-from-plugged-in-controllers-pr-29) |
| The FPS counter was empty on Linux | #29 | [The FPS counter was empty on Linux](#the-fps-counter-was-empty-on-linux-pr-29) |
| File #2 could be started before it had the 2.0 changes | #26 | [File #2 shown as not available](#file-2-shown-as-not-available-pr-26) |
| The hands and gun stuttered while aiming | #23 | [The hands and gun stuttered while aiming](#the-hands-and-gun-stuttered-while-aiming-pr-23) |
| The gun pointed beside the crosshair | #23 | [The gun pointed beside the crosshair](#the-gun-pointed-beside-the-crosshair-pr-23) |
| The first-person hands did not follow the view up and down | #23 | [First-person hands did not follow the view](#first-person-hands-did-not-follow-the-view-pr-23) |
| The camera could look into the character | #23 | [The camera could look into the character](#the-camera-could-look-into-the-character-pr-23) |
| Kevin's Pot-Shot charged while aiming with LT | #23 | [Kevin's Pot-Shot only on RB](#kevins-pot-shot-only-on-rb-pr-23) |
| The Linux package failed to build west of UTC | #20 | [The Linux package failed to build west of UTC](#the-linux-package-failed-to-build-west-of-utc-pr-20) |
| Publish failed with HTTP 404 *(maintainers)* | #20 | [Publish failed with HTTP 404](#publish-failed-with-http-404-pr-20) |
| Artifacts downloaded as a zip inside a zip *(maintainers)* | #20 | [Artifacts downloaded as a zip inside a zip](#artifacts-downloaded-as-a-zip-inside-a-zip-pr-20) |
| Release tests failed inside a publish run *(maintainers)* | #19 | [Release tests failed inside a publish run](#release-tests-failed-inside-a-publish-run-pr-19) |
| Paths with accents or other non-English letters broke texture packs and the in-game settings save on Windows | #16 | [Paths with non-English letters](#paths-with-non-english-letters-pr-16-windows) |
| Online enemy updates were taken from the wrong player | #16 | [Online enemies followed the wrong player](#online-enemies-followed-the-wrong-player-pr-16) |
| The server's rate limit dropped enemy updates | #16 | [The server dropped enemy updates](#the-server-dropped-enemy-updates-pr-16) |
| Cancelling a Linux build left it running | #16 | [Cancelling a Linux build left it running](#cancelling-a-linux-build-left-it-running-pr-16) |
| A pack on another drive could not go to the Trash (Linux) | #16 | [A pack on another drive could not go to the Trash](#a-pack-on-another-drive-could-not-go-to-the-trash-pr-16-linux) |
| A bad texture pack zip could crash the launcher | #16 | [A bad texture pack](#a-bad-texture-pack-pr-16) |
| A crashing graphics driver closed the launcher | #16 | [Graphics driver failure](#graphics-driver-failure-pr-16) |
| A bug capture took a screenshot of whatever window was in front | #16 | [Bug capture in the background](#bug-capture-in-the-background-pr-16) |
| Removing a texture pack, a mod or a memory card closed the launcher (Linux) | #13 | [Removing a texture pack](#removing-a-texture-pack-pr-13) |
| Sprinting and then aiming started the special action | #12 | [Sprint started the special action while aiming](#sprint-started-the-special-action-while-aiming-pr-12) |
| The game crashed on exit with a texture pack | #11 | [The game crashed on exit with a texture pack](#the-game-crashed-on-exit-with-a-texture-pack-pr-11) |
| Many paletted pack textures were not found | #11 | [Paletted pack textures were not found](#paletted-pack-textures-were-not-found-pr-11) |
| HUD values jumped between characters | #10 | [HUD values jumped between characters](#hud-values-jumped-between-characters-pr-10) |
| The first-person hands hopped while aiming | #10 | [First-person hands hopped while aiming](#first-person-hands-hopped-while-aiming-pr-10) |
| The game crashed when buttons were mashed (Linux) | #9 | [Button mashing](#button-mashing-pr-9) |
| Quick shot sometimes fired before the weapon was up | #9 | [Quick shot fired before the weapon was up](#quick-shot-fired-before-the-weapon-was-up-pr-9) |
| Stop returned before the game had closed | #9 | [Stop returned before the game had closed](#stop-returned-before-the-game-had-closed-pr-9) |
| The camera cut when aiming started or stopped | #5 | [The camera cut when aiming started or stopped](#the-camera-cut-when-aiming-started-or-stopped-pr-5) |
| The camera jumped back after a wall | #5 | [The camera jumped back after a wall](#the-camera-jumped-back-after-a-wall-pr-5) |
| The first-person view shook with the head | #5 | [The first-person view shook with the head](#the-first-person-view-shook-with-the-head-pr-5) |
| The controller did nothing on Linux | #3 | [The controller did nothing on Linux](#the-controller-did-nothing-on-linux-pr-3) |
| Third and First person did not work on Linux | #3 | [Third and First person did not work on Linux](#third-and-first-person-did-not-work-on-linux-pr-3) |
| Windows CI misread the launcher reference files *(maintainers)* | #2 | [Windows CI misread the launcher reference files](#windows-ci-misread-the-launcher-reference-files-pr-2) |
| The game never quit on Linux | #1 | [The game never quit on Linux](#the-game-never-quit-on-linux-pr-1) |
| SMAA drew wrongly on Linux | #1 | [SMAA on Linux](#smaa-on-linux-pr-1) |
| The network code did not build on Linux *(maintainers)* | #1 | [The network code did not build on Linux](#the-network-code-did-not-build-on-linux-pr-1) |

### Build game kept a second copy of the disc (PR #35)

- **Steps:** on a release package (or after updating from alpha.2), press **Build game**, then
  **Game files > Rebuild game**. Press **Game files > Open folder**. In a terminal, run
  `du -sh imports game-source/*` in that folder (Windows: look at the folders' properties).
- **Expect:**
  - `imports/file1/` holds the one copy of the disc (about 4 GB).
  - `game-source/<16 characters>/build-linux/` (Windows: `src\<8 characters>\build-windows\`)
    has no `imports` folder, before and after the rebuild, and `native-build.json` beside
    `launcher-build.log` names `imports/file1/…/data` as `"data"`.
  - The built game source is about 1.3 GB (alpha.2's was about 6 GB).
  - A checkout's own build (`tools/linux/build.py --iso …`) still keeps its copy in
    `build-linux/imports/`, which its worktrees share.
- **Automated:** `SourceGameBuildTests` (a package passes `--disc`, a checkout does not);
  `tools/local_build/test_build_dependencies.py` (`--disc` accepts the launcher's copy and refuses
  another program); the launcher build check run on an extracted release package.

### Downloaded libraries kept their whole history (PR #35)

- **Steps:** after a build from a release package, in the game source folder run
  `git -C build-linux/parallel-gs-source rev-list --count HEAD`, the same for each
  `build-linux/ps2recomp/_deps/*-src`, and `du -sh build-linux/ps2recomp/_deps/raylib-src/.git`.
- **Expect:** each prints `1`. raylib's history is about 40 MB (it was 416 MB); all the libraries'
  history together is about 120 MB instead of 719 MB.
- **Automated:** `tools/local_build/test_build_dependencies.py` (pinned fetches without history,
  the shallow submodules, CMake given the fetched raylib, fmt and rabbitizer, the pins matching
  PS2Recomp's tags).

### Photos came out blue (PR #33)

- **Steps:** in a warmly lit room (J's Bar), take a photo in [Photo mode](#photo-mode-pr-29) and open
  it from **Game options > Photo mode > Open folder**.
- **Expect:** the photo has the colours shown on screen: skin and warm lights are not blue. Runtime
  check screenshots (`gpu-shot-*.bmp`) also have true colours.
- **Automated:** the photo mode runtime check under [Photo mode](#photo-mode-pr-29) (the photo and
  screenshots in warm colours, red above blue).

### The FPS counter read 60 at the 30 FPS cap (PR #33)

- **Steps:** FPS counter on; play at **FPS cap: 30 FPS**, then at 60 in a busy room.
- **Expect:** at 30 FPS it reads about 30 with yellow bars at 33 ms. At 60 FPS it reads about 60,
  and 30 while a busy scene holds 30.
- **Automated:** `performance_check` (the picture count: held, alternating and warped frames); a
  runtime check with `REO_CHECK_FPS_COUNTER=1` at the default 30 cap
  (`[PERFORMANCE-OVERLAY] fps=30.0 frame_ms=33.3`).

### report.py latencies were one refresh too long (PR #33)

- **Steps:** [record a played session](#record-a-played-session-pr-14) at 60 fps and run
  `report.py`.
- **Expect:** the render latency p50 is about 16.5 ms (one refresh), and input latency in light
  gameplay about 16 ms. Reports from before PR #33 added a refresh to every latency (about 33 and
  32 ms).
- **Automated:** none; record a session by hand.

### Prepare release stopped for alpha.2 (PR #32)

*(maintainers)*

- **Steps:** Actions > **Prepare release** > Run workflow with the next tag and **publish** off,
  with `PATCH_NOTES.md` as it is.
- **Expect:** the run passes its first step. `PATCH_NOTES.md` empty or with a version heading is
  refused; notes the same as the newest published release are refused when publishing and only
  warned about otherwise.
- **Automated:** the release tests.

### Checks grew build-linux (PR #32)

*(maintainers)*

- **Steps:** from a checkout, run a runtime check and a launcher build check; run another from a
  git worktree; run `git status` in both.
- **Expect:** each prints `Check folder: <main checkout>/tmp/checks`. Nothing new appears under
  `build-linux/`, and an old `build-linux/checks` is removed. `git status` lists no `tmp/`. The
  launcher build check's folder holds only the report and screenshots.
- **Automated:** cross-tests (`MainCheckout`).

### Builds ran the computer out of memory (PR #31)

- **Steps:** run `python3 tools/linux/build.py --iso <your ISO>` (Windows:
  `python tools/windows/build.py --iso <your ISO>`), or press **Build game** on a computer with
  little free memory.
- **Expect:** the build prints `Compile jobs: N (T threads, X GiB free memory; --jobs overrides)`.
  N is the thread count minus 2, or less when free memory is short (about 1.5 GB a job, 2 GB left
  free), and the computer stays responsive.
- **Automated:** none; check by hand.

### A new graphics-check folder for every build (PR #31)

- **Steps:** run the same build twice.
- **Expect:** `build-linux/` has one `parallel-gs-controls` folder, not a new one per build; older
  random ones are removed.
- **Automated:** none; check by hand.

### Every runtime check made a new data folder (PR #31)

*(maintainers)*

- **Steps:** run two runtime checks one after another, and start a third while one is running.
- **Expect:** both play from the build's disc copy (no `imports` folder appears in the check
  folder) and start with a fresh memory card and settings. The third stops with "Another check is
  using …" and makes no folder.
- **Automated:** cross-tests (`DiscImportTests`: a build's disc copy is used as the imported disc).

### Session logs, game copies and old game sources piled up (PR #31)

- **Steps:** play more than 40 times (or copy older session folders into `data/sessions`); on
  Windows, rebuild four times; update to a new release and let it build.
- **Expect:** `data/sessions` keeps the newest 40 runs. On Windows, `data/game-cache` keeps the
  newest three game copies and never the one running. Once the new release's build succeeds,
  `game-source` holds only its folder.
- **Automated:** cross-tests (`FolderGrowthTests`).

### The AppImage is not executable (PR #29)

*(maintainers)*

- **Steps:** run a Prepare release dry run.
- **Expect:** the assemble job attaches the AppImage, and the run's downloads include it.
- **Automated:** `test_appimage_holds_the_linux_package_for_recomplauncher` in the release tests
  (it needs `squashfs-tools`, so it runs in Linux validation).

### Runtime checks took input from plugged-in controllers (PR #29)

*(maintainers)*

- **Steps:** with a controller connected, run a runtime check with a pad script; then the same with
  `REO_CHECK_CONTROLLERS=1`.
- **Expect:** the script alone plays, and the log has `[INPUT-LINUX] controllers=0 … device=-2`.
  With `REO_CHECK_CONTROLLERS=1` the controller reaches the game.

### The FPS counter was empty on Linux (PR #29)

- **Steps:** on Linux, turn the FPS counter on and play.
- **Expect:** the frame rate and the graph show in the upper right.
- **Automated:** a runtime check with `REO_CHECK_FPS_COUNTER=1`.

### The hands and gun stuttered while aiming (PR #23)

- **Steps:** as Kevin with the .45 Auto, hold LT and pan slowly up, down and back, in Third and
  then First person; then hold RB while the Pot-Shot charges.
- **Expect:** the hands and gun do not stutter or hop, and the arm does not flip between poses.
- **Automated:**
  - `REO_GPU_SHOT_BURST=39.0:120` saves 120 consecutive frames to compare motion.
  - The equip-the-.45 pad script is in
    [ADDING_CHANGES.md](development/ADDING_CHANGES.md#runtime-checks-the-real-game-scripted).

### The gun pointed beside the crosshair (PR #23)

- **Steps:** the same pan, watching the barrel; then with a character without a firearm.
- **Expect:** the barrel points at the crosshair at every pitch. Characters without a firearm keep
  the game's own pose.
- **Automated:** runtime checks with `REO_GPU_SHOT_BURST` and `REO_ACTOR_DUMP` (see
  [Burst shots and actor dumps](#burst-shots-and-actor-dumps-pr-23)).

### First-person hands did not follow the view (PR #23)

- **Steps:** First person, hold LT and look up and down.
- **Expect:** the hands and gun move with the view and stay in the lower right at every pitch.
- **Automated:** `REO_CHECK_CAMERA=first` runtime check with a right-stick pad script and
  screenshots.

### The camera could look into the character (PR #23)

- **Steps:** aim and look fully up and down; then in First person without aiming.
- **Expect:** aiming stops at about 40° up and down; First person looks 50° up and 45° down. A view
  that starts past a limit eases back.
- **Automated:** runtime checks with a right-stick pad script.

### Kevin's Pot-Shot only on RB (PR #23)

- **Steps:** as Kevin with Auto aim on, hold LT for a few seconds; then hold RB.
- **Expect:** LT never charges the Pot-Shot; RB does.
- **Automated:** `REO_ACTOR_LOG=1` in a runtime check: the `potshot=` value in the `[ACTOR]` lines
  counts down only while RB is held.

### The Linux package failed to build west of UTC (PR #20)

- **Steps:** on Linux with a time zone behind UTC (for example start the launcher with
  `TZ=America/New_York ./Outbreak.Launcher`), extract a release and press **Build game**. Once the
  source is unpacked, run `find game-source -newermt now | head` in the data folder.
- **Expect:** the build finishes (it stopped with "manifest 'build.ninja' still dirty"), and no
  unpacked file is dated in the future.
- **Automated:** the release tests (zip times a day before the commit).

### Publish failed with HTTP 404 (PR #20)

*(maintainers)*

- **Steps:** publish a release after a stopped publish run left a draft.
- **Expect:** the draft is reused. A published tag or several drafts for the tag are refused.
- **Automated:** the release tests.

### Artifacts downloaded as a zip inside a zip (PR #20)

*(maintainers)*

- **Steps:** download a package from a Prepare release run's artifacts.
- **Expect:** the download is the package zip itself; hand-off artifacts are named `internal-…`.

### Release tests failed inside a publish run (PR #19)

*(maintainers)*

- **Steps:** run the release tests with a publish run's variables set:

  ```bash
  PUBLISH=true python3 -m unittest discover -s tools/release -p 'test_*.py'
  ```

- **Expect:** the same results as without them.

### Paths with non-English letters (PR #16, Windows)

- **Steps:** extract the release into a folder with accents in its name (for example
  `C:\Jeux\Résidént`), import a texture pack from a folder named the same way, build and play.
  Change a row on MODERN SETTINGS and exit the game.
- **Expect:** the pack's textures show in game, and the launcher shows the changed setting.
- **Automated:** Windows CI compiles the Windows-only paths.

### Online enemies followed the wrong player (PR #16)

- **Steps:** three or four players in one game; split up into different rooms and watch the
  zombies.
- **Expect:** zombies stay in place for everyone; none jumps to another player's room.
- **Automated:** the netcode check under
  [Zombies stay in place online](#zombies-stay-in-place-online-pr-1-from-igorgumreo) and the
  server tests in Linux validation.

### The server dropped enemy updates (PR #16)

- **Steps:** four players in a busy room for a few minutes.
- **Expect:** zombies move smoothly for everyone, without freezing or skipping.
- **Automated:** the server tests in Linux validation (enemy updates have their own limit).

### Cancelling a Linux build left it running (PR #16)

- **Steps:** on Linux, press **Build game** and press **Cancel setup** at the bottom partway
  through. Run `pgrep -a ninja`. Then press **Build game** again.
- **Expect:** the build stops within about 5 seconds and no compiler is left running; the launcher
  stays responsive, and the next **Build game** finishes normally.

### A pack on another drive could not go to the Trash (PR #16, Linux)

- **Steps:** choose a storage folder on another drive (**Game files > Launcher storage > Change
  folder**), import a texture pack, then **Remove** it.
- **Expect:** the pack goes to that drive's Trash (`<drive>/.Trash-<your user id>/files`), and the
  file manager can restore it.
- **Automated:** cross-tests (the Trash fallback).

### A bad texture pack (PR #16)

- **Steps:** rename a text file to `broken.zip` and import it on **Texture packs**; import a pack
  with a huge image if you have one.
- **Expect:** the launcher refuses the file with a message, or skips the image, and stays open.

### Graphics driver failure (PR #16)

- **Steps:** on a computer without a working Vulkan driver (or a virtual machine without 3D),
  open the launcher.
- **Expect:** the readiness checklist says Vulkan is not usable and offers **Get driver** or
  **Try anyway (very slow)**; the launcher does not close.

### Bug capture in the background (PR #16)

- **Steps:** while the game runs, switch to another window and press the capture keys on the
  controller (L3 + R3).
- **Expect:** the capture folder has the session logs but no screenshot of the other window.

### Removing a texture pack (PR #13)

- **Steps:** on **Texture packs**, press **Remove** on a pack you have a copy of and confirm. Do the
  same with a mod on **Mods** and a card you added on **Memory cards**. On Linux, repeat once with
  `gio` not installed.
- **Expect:** the launcher stays open and each item goes to the system Trash (the Recycle Bin on
  Windows), from where it can be restored. Without `gio` the item is still in the desktop's Trash
  with its restore record.
- **Automated:** cross-tests (the Trash fallback: folder, file, restore record, name clash, missing
  item).

### Sprint started the special action while aiming (PR #12)

- **Steps:** Modern layout, **Sprint (L3): Click to toggle**. Start a sprint with L3, then pull LT
  and press RT.
- **Expect:** LT aims and ends the sprint, and RT fires; no special action starts unless you press
  B.
- **Automated:** `modern_layout_check`.

### The game crashed on exit with a texture pack (PR #11)

- **Steps:** play with a texture pack enabled, then choose QUIT GAME or close the game window.
- **Expect:** the game closes cleanly with exit code 0; `stderr.log` ends after
  `[BOOT] Execution ended.` with no crash.
- **Automated:** a runtime check with a pack enabled.

### Paletted pack textures were not found (PR #11)

- **Steps:** play J's Bar with the NoBigDeal pack and look at `stderr.log` after exit.
- **Expect:** the `[TEXTURE-PACK] stats` line shows most lookups matched (about nine in ten in J's
  Bar) and few `palette_or_format_differs`; the bar's wood and the street are replaced.
- **Automated:** a runtime check with the pack enabled.

### HUD values jumped between characters (PR #10)

- **Steps:** **HUD > Weapon and ammo** on; play as Kevin with AI partners carrying other weapons.
- **Expect:** the values stay on your character's weapon and do not jump between characters.
- **Automated:** `REO_CHECK_HUD=1` with screenshots.

### First-person hands hopped while aiming (PR #10)

- **Steps:** First person as Kevin; hold LT still, then move the aim a little.
- **Expect:** the hands do not hop between two poses when the aim settles or moves.

### Button mashing (PR #9)

- **Steps:** in Third person with the Modern layout and every HUD item on, mash every button and
  both sticks for two minutes, in gameplay, menus and the status screen. Repeat in First person.
- **Expect:** no crash and no freeze; the game keeps running. `stderr.log` has no
  `[GS-BACKEND-FAIL]` line.
- **Automated:** a runtime check with a long random `REO_PAD_SCRIPT` and
  `REO_CHECK_PLAY_SECONDS=90`.

### Quick shot fired before the weapon was up (PR #9)

- **Steps:** Modern layout, near a zombie: press RT alone many times, with the handgun and with the
  .45 Auto.
- **Expect:** each press raises the weapon and fires once it is up; no press is lost to a shot
  fired too early.
- **Automated:** none (the aim-ready test reads the game's memory); check by hand.

### Stop returned before the game had closed (PR #9)

- **Steps:** press **Play File #1**, then **Stop**, then **Play File #1** again at once.
- **Expect:** Play is offered again only once the game has gone, and the new game starts normally.

### The camera cut when aiming started or stopped (PR #5)

- **Steps:** Third person; start and stop aiming repeatedly, standing and walking.
- **Expect:** the camera glides between the walking and aiming views instead of jumping.
- **Automated:** the camera runtime checks fail when the camera's largest outward step in one
  frame passes 40 units (`largestOutwardStep` in `report.json`).

### The camera jumped back after a wall (PR #5)

- **Steps:** Third person; walk with your back to a wall, then away from it.
- **Expect:** the camera moves in front of the wall at once and glides back out.
- **Automated:** `REO_CHECK_CAMERA=third REO_CHECK_CAMERA_DISTANCE=260` runtime check.

### The first-person view shook with the head (PR #5)

- **Steps:** First person; run, stop and turn, at 30 and then 60 FPS.
- **Expect:** a steady view that does not shake with the head's animation, the same at both caps.
- **Automated:** `REO_CHECK_CAMERA=first` runtime check (`largestOutwardStep`).

### The controller did nothing on Linux (PR #3)

- **Steps:** on Linux, connect an Xbox Elite Series 2 (or another recent pad), a DualSense and a
  DualShock 4 in turn, and play.
- **Expect:** each pad is listed under **Controls > Input device** and drives the game.

### Third and First person did not work on Linux (PR #3)

- **Steps:** on a Linux build, play with **Camera mode: Third person**, then **First person**.
- **Expect:** the modern camera runs in both.
- **Automated:** `REO_CHECK_CAMERA=third` and `REO_CHECK_CAMERA=first` runtime checks.

### Windows CI misread the launcher reference files (PR #2)

*(maintainers)*

- **Steps:** open a pull request.
- **Expect:** Windows validation passes `check_reference.py` (the Graphics page text has `×` and
  `…`).

### The game never quit on Linux (PR #1)

- **Steps:** on Linux, play, then close the game window (or choose QUIT GAME).
- **Expect:** the game process ends at once and the launcher offers Play again.
- **Automated:** `REO_CHECK_QUIT_GAME=1` runtime check (exit code 0 within 30 s).

### SMAA on Linux (PR #1)

- **Steps:** on Linux, **Graphics > Anti-aliasing: SMAA**, play.
- **Expect:** smooth edges and a correct picture.

### The network code did not build on Linux (PR #1)

*(maintainers)*

- **Steps:** `python3 tools/linux/build.py --check`.
- **Expect:** it compiles; the network sources build without duplicate-name errors.

## 14. Releases and CI (maintainers)

**A release dry run**, before every release:

- **Release tests:** see the fast checks.
- **Prepare release dry run:** Actions > **Prepare release** > Run workflow with a tag and
  **publish** off. Download the zips and AppImage from the run.
- **Then on each system:**
  1. unzip the package and open the launcher;
  2. import the ISO, build and play;
  3. run the 15-minute smoke test.
- The checklist is in [HOW_TO_BIBLE.md](HOW_TO_BIBLE.md#10-making-a-release).

### Manual releases (PR #1)

- **Steps:** Actions > **Prepare release** > Run workflow with a new tag and **publish** ticked
  (from `main` only). Separately, push a tag.
- **Expect:** publishing creates the tag and never moves an existing one. A pushed tag publishes
  nothing.
- **Automated:** the release tests (`release.py` refuses any other event).

### Prepare release for every platform (PR #17)

- **Steps:** a Prepare release dry run.
- **Expect:** a Windows zip, a Linux zip and the AppImage, each with its `.sha256`; the assemble
  job checks every zip and checksum again.
- **Automated:** the release tests.

### Game source compiles without a disc (PR #18)

- **Steps:**

  ```bash
  python3 tools/linux/build.py --check
  ```

  On Windows: `python tools/windows/build.py --check`.
- **Expect:** the recompiler, the graphics library and the native gameplay libraries compile.

### Windows build from Linux (PR #18)

- **Steps:** with an llvm-mingw Linux toolchain:

  ```bash
  python3 tools/windows/build.py --check --cross <toolchain folder>
  ```

- **Expect:** the Windows build compiles on Linux.

### Linux validation and Windows validation (PR #20)

- **Steps:** open a pull request.
- **Expect:** Linux validation (Source checks, Server compatibility, Linux launcher) and Windows
  validation (Windows launcher) pass. Each launcher job builds its release package with
  `release.py package` and runs the launcher build check from the extracted zip.

### AppImage build (PR #25)

- **Steps:** a Prepare release dry run, twice on the same commit.
- **Expect:** both runs give the same AppImage (the same `.sha256`). It holds the Linux zip's files,
  its controller bridge runs on glibc 2.35, and its launcher answers `--prepare` without a disc
  with `wrong-input`.
- **Automated:** the release tests (`verify_appimage`; the build needs `squashfs-tools`).

### Each package ships this release's notes (PR #32)

- **Steps:** change `PATCH_NOTES.md` after a package is made and run the package's launcher build
  check; package with notes equal to the newest published release.
- **Expect:** the launcher build check fails when the launcher's notes differ from the
  `PATCH_NOTES.md` beside it, and packaging refuses repeated notes when publishing.
- **Automated:** the release tests (both platform packages take this release's notes).

### Worktrees share the disc copy (PR #31)

- **Steps:** in a git worktree, run `python3 tools/linux/build.py --iso <your ISO>`, then a runtime
  check.
- **Expect:** the build makes no disc import of its own; its `native-build.json` `data` points into
  the main checkout's `build-linux/imports/`, and the check plays from it.
- **Automated:** cross-tests (`DiscImportTests`).

### Camera and rebuild checks (PR #3)

- **Test:** `REO_CHECK_CAMERA=third` and `first` runtime checks; `REO_CHECK_REBUILD=1` in the
  launcher build check.
- **Expect:** each passes; the rebuild ends "Game rebuilt. Ready to play."

### Camera trace (PR #5)

- **Test:** a `REO_CHECK_CAMERA=third` runtime check (it turns on the trace,
  `REO_CAMERA_TPS_LOG=frames`).
- **Expect:** `report.json` gives `cameraFrames` (the updates traced) and `largestOutwardStep`.

### Screenshots and pad scripts (PR #6)

- **Test:** a runtime check with `REO_GPU_SHOT_EVERY_SECONDS=1` and
  `REO_PAD_SCRIPT="49.0:SELECT:0.2"`.
- **Expect:** screenshots each second on Linux too, and the PAUSE screen in the shots after 49 s.

### Layout check and scripted controller (PR #7)

- **Test:** `modern_layout_check` (fast checks); a runtime check with
  `REO_PAD_SCRIPT_AS_CONTROLLER=1`.
- **Expect:** the check passes; the scripted presses go through the chosen control layout.

### Longer play in checks (PR #9)

- **Test:** a runtime check with `REO_CHECK_PLAY_SECONDS=90`.
- **Expect:** it keeps playing for 90 s before it passes.

### Character tests (PR #12)

- **Test:** a runtime check with `REO_TEST_CHARACTER=3 REO_ACTOR_LOG=1` and a pad script using
  `LUP`, `LDOWN`, `LLEFT` or `LRIGHT`.
- **Expect:** the fourth character on the select screen is played, and `[ACTOR]` lines log its
  state on each change.

### Game rate check (PR #14)

- **Test:** `game_rate_check` (fast checks).
- **Expect:** all 15 cases pass (light scene, rare miss, judder starts a hold, hold ends, back-off
  and reset, vblank counter wrap).

### Burst shots and actor dumps (PR #23)

- **Test:** a runtime check with `REO_GPU_SHOT_BURST=39.0:120` and `REO_ACTOR_DUMP=39.5:46`.
- **Expect:** 120 consecutive screenshots from 39 s, and the player's whole character record
  written at each poll between 39.5 and 46 s.

### How To Bible and the docs index (PR #22)

- **Steps:** open [README.md](README.md) (the docs index) and [HOW_TO_BIBLE.md](HOW_TO_BIBLE.md);
  follow their links.
- **Expect:** every relative link resolves; no removed document is linked.

### This test guide (PR #30, PR #35)

- **Steps:** follow the links in this guide; compare its sections with
  [development/CHANGES.md](development/CHANGES.md).
- **Expect:** every feature and fix of PR #1 to PR #35 has its own section and a checklist row,
  and every link and heading anchor resolves.

## 15. Checklist

Copy this table into a test report and fill in the last column. Each row is one section above.

| Area | Feature or fix | Quick check | Pass? |
| --- | --- | --- | --- |
| This release | Section 1 items | Each tested | |
| Install | Build game on Linux (#1) | Wrong file refused; "Ready to play"; game window opens | |
| Install | Build game on Windows (#18) | Tools downloaded; no kit; plays from `game-cache` | |
| Install | Where Build game puts the game (#33) | Folders as the README says | |
| Install | Rebuild game (#3) | Compiles again; old build plays meanwhile | |
| Install | Free space (#35) | Guide and warning say about 8 GB | |
| Install | Setup guide (#25) | Opens on first start; **?** opens it | |
| Install | RecompLauncher `--prepare` (#25) | `wrong-input` and exit 2 without a disc; ready file with it | |
| Install | AppImage (#25) | Opens; updates offer View, not Install | |
| Install | `--play --game` (#25) | Moved disc used from its new place | |
| Launcher | Patch notes button (#17) | Notes open offline; version in sidebar | |
| Launcher | This release's patch notes (#32) | Version heading, this release only, Older versions | |
| Launcher | Updates (#21) | Installs in place and restarts; rebuild question; settings kept | |
| Launcher | Name (#28) | Title, file names, firewall rule names | |
| Launcher | License notices (#28) | LICENSE, NOTICE.md, LICENSES | |
| Launcher | Own data folder (#28, Linux) | `OutbreakEnhanced`; online account kept | |
| Launcher | Old data folder copied (#29, Linux) | Copied once; original kept; cancel and lock | |
| Launcher | Feature texts (#33) | No "File #1" on features; Game options note | |
| Launcher | File #2 not available (#26) | Case dimmed; `--play file2` explains | |
| Launcher | Controller navigation (#29) | D-pad, A, B, LB and RB reach everything | |
| Launcher | Case artwork (#21) | Sharp on 1440p/4K | |
| Pages | Play | Cases, next step, background movies, Stop, `--play`, F12 capture | |
| Pages | Game files | Choose ISO, existing build, export and PAK, storage, Remove game | |
| Pages | Graphics: display | Resolution, fullscreen, Ctrl+Enter, aspect ratio, screen fit, vsync, FPS cap | |
| Pages | Graphics: rendering | Texture filtering, anisotropic, anti-aliasing, geometry worker, GPU movies, preview | |
| Pages | Audio | Device, subtitles, each volume, Reset | |
| Pages | Controls | Input device, rumble, bindings, dead zone, swap sticks, invert Y | |
| Pages | Memory cards | Add, select, back up, delete; locked during play | |
| Pages | Co-op | Name rules, host, ports, UPnP, firewall, join, waiting room | |
| Pages | Cheats, Mods | Cheat applies; Randomizer shuffles; mod delete | |
| Pages | Launcher | Font, background movies | |
| Pages | Developer, Log | Each log written; reports; log viewer follows | |
| Controls | Modern layout (#7) | Every row of the table; Original gives PS2 buttons | |
| Controls | Sprint (L3) (#7) | Toggle and hold | |
| Controls | Modern on the keyboard (#8) | Keys keep bindings; pad plays Modern | |
| Controls | Every original action (#12) | Forward stance, Wait call, calls, LB + R3, quick turn | |
| Controls | Special actions (#12) | All eight characters from LT + B and RB + B | |
| Controls | Back tap and hold (#8) | Tap PAUSE; hold ad-lib | |
| Controls | Hybrid layout (#27) | D-pad walks by screen direction; keeps through cuts | |
| Controls | Fixed camera never Modern (#10) | Only Original and Hybrid with Fixed | |
| Controls | Camera decides the layout (#33) | Third/First: Modern only; Fixed: Original or Hybrid, kept | |
| Controls | How to play guide (#12) | Every button, move and special action per layout | |
| Controls | Button map tooltips (#27) | Follow the layout | |
| Controls | Keyboard and pad together (#3, Linux) | Both work at once | |
| Controls | Mouse look (#3) | Click captures; C frees; right button aims | |
| Controls | Rumble on Linux (#3) | Xbox pad and DualSense rumble | |
| Camera | Camera mode selector (#1) | Three modes; old settings kept | |
| Camera | Follow camera (#8) | Swings behind; 1.2 s hold; R3 tap and hold | |
| Camera | Camera settings (#8) | Every setting; Reset | |
| Camera | First person at the head (#8) | No body parts in view | |
| Camera | Crosshair (#6) | Centre in Third/First; none in Fixed | |
| Camera | First-person aim view (#6) | The view aims the gun | |
| Camera | First-person hands lower right (#9) | Hands and gun lower right | |
| Aiming | Auto aim (#8) | LT turns to enemy, LB switches | |
| Aiming | Quick shot (#8) | RT alone fires once | |
| In game | In-game settings panel (#8) | RB opens; changes kept by launcher | |
| In game | Rows that apply (#9) | Fixed shows its rows; list scrolls | |
| In game | Live camera switch (#9) | Changes on return to play | |
| In game | MODERN SETTINGS on PAUSE (#24) | Row, page, scroll, every row applies, B back, RB | |
| In game | Photo mode (#29) | Free camera; PNG saved; B goes back | |
| Game options | Game options page (#4) | Below Audio; greyed until installed | |
| Game options | Start at the main menu (#4) | Skips logos and title; off by default | |
| Game options | HUD (#9) | Gauge, ring, ammo; hidden in menus | |
| Game options | Experimental labels (#10) | HUD and First person marked | |
| Game options | Partner chatter (#9) | Less / Off | |
| Game options | Pause on focus loss (#29) | PAUSE opens in single play only | |
| Graphics | Texture packs page (#11) | Import, order, Reload | |
| Graphics | HD texture packs (#11) | Pack textures in game; stats line | |
| Graphics | Pack in the preview (#11) | Kevin wears the pack | |
| Graphics | Bicubic and Lanczos (#11) | Sharper at 4× | |
| Graphics | Sharpening (#11) | Each step crisper | |
| Graphics | PS2 dithering (#11) | Off: smooth gradients | |
| Graphics | Contrast and saturation (#15) | Preview and game change; Reset | |
| Graphics | Screen overlays (#15) | Each overlay; crosshair sharp | |
| Menu | QUIT GAME (#15) | Sixth row closes the game | |
| Performance | Steady 30 at 60 fps (#14) | Busy rooms a steady 30, back to 60 | |
| Performance | FPS cap tooltip (#14, #33) | Busy scenes; Linux plays 120+ as 60 | |
| Performance | FPS counter and graph (#29) | Number and coloured bars, upper right | |
| Performance | 30 cap on Windows (#33) | Third person at 30 pictures a second | |
| Performance | Session recording (#14) | `report.py` prints the report; memory levels off | |
| Performance | Input sooner on Linux (#14) | About 16 ms; taps and holds work | |
| Performance | Windows controller read (#33) | Presses respond, no misses | |
| Performance | Camera profile (#33) | `[CAMERA-PROFILE]` lines | |
| Performance | Third/first person dips (known) | Not worse than before; lowest minutes noted | |
| Online | Zombies stay in place (#1) | No teleporting | |
| Online | Doors and pickup (#1) | No waits | |
| Online | Other player smooth (#1) | Walking and aiming smooth | |
| Online | Skip votes (#1) | "X/Y players voted to skip" | |
| Online | Connection and sign-in (#1) | No long waits | |
| Quality of life | Start skips logos (#1) | Logos and movie skipped | |
| Quality of life | Quick save and load (#1) | Moments, not seconds | |
| Quality of life | Character select stats (#1) | Type and stats shown | |
| Fix | Second disc copy (#35) | No `imports` in the build; about 1.3 GB | |
| Fix | Library history (#35) | One commit each | |
| Fix | Photos blue (#33) | True colours | |
| Fix | FPS counter 60 at 30 cap (#33) | Reads 30 | |
| Fix | `report.py` latencies (#33) | Render p50 about 16.5 ms | |
| Fix | Prepare release notes (#32) | Dry run passes; headings refused | |
| Fix | Checks grew `build-linux/` (#32) | `tmp/checks`; nothing in `build-linux/` | |
| Fix | Builds out of memory (#31) | Compile jobs fit free memory | |
| Fix | Graphics-check folder per build (#31) | One `parallel-gs-controls` | |
| Fix | Data folder per check (#31) | Same folder; third check refused | |
| Fix | Logs, game copies, old sources (#31) | 40 sessions; 3 copies; old source removed | |
| Fix | AppImage not executable (#29) | Dry run attaches it | |
| Fix | Checks and controllers (#29) | Script alone plays | |
| Fix | Empty FPS counter on Linux (#29) | Counter shows | |
| Fix | Aim stutter (#23) | No hop | |
| Fix | Gun beside crosshair (#23) | Barrel on the crosshair | |
| Fix | First-person hands follow the view (#23) | Lower right at every pitch | |
| Fix | Pitch limits (#23) | Stops at ±40° | |
| Fix | Pot-Shot on RB only (#23) | LT never charges it | |
| Fix | Build west of UTC (#20) | Builds; no future file times | |
| Fix | Publish 404 (#20) | Draft reused | |
| Fix | Zip in a zip (#20) | Artifact is the zip | |
| Fix | Release tests in a publish run (#19) | Same results with `PUBLISH=true` | |
| Fix | Non-English paths (#16, Windows) | Packs load; settings saved | |
| Fix | Enemies and the wrong player (#16) | Zombies stay put with 3-4 players | |
| Fix | Enemy updates dropped (#16) | Smooth with four players | |
| Fix | Linux build cancel (#16) | Stops; next build finishes | |
| Fix | Trash on another drive (#16, Linux) | Drive's Trash | |
| Fix | Bad texture pack (#16) | Refused; launcher open | |
| Fix | Graphics driver failure (#16) | Launcher open; Try anyway | |
| Fix | Background capture (#16) | No other window captured | |
| Fix | Removing a pack, mod or card (#13) | Launcher open; item in Trash | |
| Fix | Sprint and aim (#12) | No special action | |
| Fix | Exit crash with a pack (#11) | Clean exit | |
| Fix | Paletted pack textures (#11) | Most lookups matched | |
| Fix | HUD values jumping (#10) | Stay on your character | |
| Fix | First-person hands hopping (#10) | No hop when the aim settles | |
| Fix | Button mashing (#9) | No crash or freeze in two minutes | |
| Fix | Quick shot early (#9) | Fires once the weapon is up | |
| Fix | Stop (#9) | Play again works at once | |
| Fix | Camera cut on aim (#5) | Glides | |
| Fix | Wall jump (#5) | Glides back out | |
| Fix | First-person shake (#5) | Steady view | |
| Fix | Controller on Linux (#3) | Every pad works | |
| Fix | Modern camera on Linux (#3) | Third and First run | |
| Fix | Windows CI reference files (#2) | Windows validation passes | |
| Fix | Game quits on Linux (#1) | Process ends | |
| Fix | SMAA on Linux (#1) | Correct picture | |
| Fix | Network code builds (#1) | `--check` compiles | |
| Release | Release dry run | Unzip, build, play on Windows and Linux | |
| Release | Manual releases (#1) | Tag created once; pushed tag publishes nothing | |
| Release | Every platform (#17) | Two zips and the AppImage with checksums | |
| Release | `--check` (#18) | Compiles without a disc | |
| Release | Windows build from Linux (#18) | `--cross` compiles | |
| Release | Validation workflows (#20) | Both pass on a pull request | |
| Release | AppImage build (#25) | Same image from the same commit | |
| Release | Package notes (#32) | Stale or repeated notes refused | |
| Release | Worktree disc sharing (#31) | No second import | |
| Check tools | Camera and rebuild checks (#3) | Pass | |
| Check tools | Camera trace (#5) | Line per update | |
| Check tools | Screenshots and pad scripts (#6) | Shots each second; script plays | |
| Check tools | Layout check, scripted controller (#7) | Pass; presses through the layout | |
| Check tools | Longer play (#9) | Plays the time asked | |
| Check tools | Character tests (#12) | Chosen character; `[ACTOR]` lines | |
| Check tools | Game rate check (#14) | 15 cases pass | |
| Check tools | Burst shots, actor dumps (#23) | 120 shots; dump in log | |
| Docs | How To Bible and docs index (#22) | Links resolve | |
| Docs | This test guide (#30, #35) | Every feature and fix has a section | |
