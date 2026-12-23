# How to test every feature

This guide tests everything RE: Outbreak Enhanced has: every feature and bug fix this edition
adds (PR #1 to PR #33, see [development/CHANGES.md](development/CHANGES.md)), and every launcher
page and setting, including those the launcher had before this edition. Each test says where the
feature is, the steps, what you should see and, where one exists, the automated check that
covers it. Use it on a downloaded release before calling it good, after a large merge, or to
confirm a bug is fixed. [Section 1](#1-this-release-v200-alpha3) lists what is new in this
release, so you can test that first.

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
- for online tests, a second computer or a friend.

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
  updates** (see [Patch notes and updates](#patch-notes-and-updates-pr-17-pr-21-pr-32)) instead of
  extracting the new zip.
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

## 1. This release: v2.0.0-alpha.3

This section is rewritten for each release, like `PATCH_NOTES.md`. On the downloaded release, test
these first, then run the smoke test (section 2) and go through the checklist (section 15).

**New and changed in alpha.3 (PR #33):**

| Change | Test |
| --- | --- |
| The camera decides the control layout, in the launcher and in game | [The camera decides the control layout](#the-camera-decides-the-control-layout-pr-10-pr-33) |
| Photos are saved in their true colours (they came out blue) | [Photo mode](#photo-mode-pr-29-pr-33) |
| The FPS counter counts new pictures, so the 30 FPS cap reads 30 | [FPS counter and frame-time graph](#fps-counter-and-frame-time-graph-pr-29-pr-33) |
| Windows: the 30 FPS cap shows each frame as drawn, without smoothed in-between frames | [FPS counter and frame-time graph](#fps-counter-and-frame-time-graph-pr-29-pr-33) |
| Windows: the controller is read as each game update starts | [Input a frame sooner](#input-a-frame-sooner-pr-14-pr-33) |
| Feature texts drop "File #1"; Game options points at MODERN SETTINGS | [Feature texts](#feature-texts-pr-33) |
| `report.py` latencies are one refresh shorter (they counted one too many) | [Record a played session](#record-a-played-session-pr-14-pr-33) |
| Patch notes are alpha.3's | [Patch notes and updates](#patch-notes-and-updates-pr-17-pr-21-pr-32) |
| Known issue: Third and First person dip below 60 in busy rooms | [Third and first person dips](#third-and-first-person-dips-known-issue) |

**From alpha.2 (PR #31, PR #32), to check on the first update from it:**

- **Check for updates** in alpha.2 offers alpha.3 and **Install** restarts on it. The game is
  compiled again, and once that build succeeds the alpha.2 copy of the game source (about
  10 GB) is removed.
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

### Setup guide (PR #25)

- **Steps:** start a launcher with no disc chosen (a fresh data folder). Close the guide. Press
  **?** beside Patch notes.
- **Expect:** the guide opens by itself the first time only. **?** opens it again. Its steps name
  the Play page's real buttons (**Choose ISO**, **Build game**, **Play File #1**).
- **Automated:** launcher build check (below), cross-tests.

### Build the game from your disc (PR #18)

- **Steps:** on **Play**, press **Choose ISO**, then **Build game**. Afterwards, **Game files >
  Rebuild game**. Start one more build and press **Cancel setup** at the bottom partway through.
- **Expect:** progress, then "Ready to play". A wrong file is refused with a reason. Rebuild
  compiles again and ends ready; the old build keeps working until the new one finishes. Cancel
  stops the build, the launcher stays responsive (PR #16 on Linux), and the next **Build game**
  finishes normally.
- **Where it is built:** press **Game files > Open folder**. The build is where the README's
  [Where Build game puts the game](../README.md#where-build-game-puts-the-game) says:
  - Linux: `game-source/<16 characters>/build-linux/`, with the program at
    `game/recomp/reo_recomp` and `launcher-build.log` beside `game`;
  - Windows: `src\<8 characters>\build-windows\`, with `game\recomp\reo_recomp.exe`,
    `launcher-build.log` and the downloaded `tools`; the game runs from a copy in `game-cache`.
  - Nothing is written outside the data folder.
- **Automated:** the launcher build check visits every page and runs both builds:

  ```bash
  REO_CHECK_ISO_FILE1=/path/to/file1.iso REO_CHECK_REBUILD=1 build-launcher/linux-x64/Outbreak.Launcher --headless-check build-linux/check-headless
  ```

### Builds and checks stay within memory and disk (PR #31)

- **Steps:** run `python3 tools/linux/build.py --iso <your ISO>` (Windows:
  `python tools/windows/build.py --iso <your ISO>`). Run the same build again. Then run two
  runtime checks one after another, and start a third while one is running.
- **Expect:** the build prints `Compile jobs: N (T threads, X GiB free memory; --jobs overrides)`;
  N is the thread count minus 2, or less when free memory is short (about 1.5 GB a job, 2 GB
  left free). `build-linux/` has one `parallel-gs-controls` folder, not a new one per build.
  Both checks print `Check folder: <checkout>/tmp/checks`, write `report.json` there and play
  from the build's disc copy (no `imports` folder appears in it); `git status` does not list
  `tmp/`; `build-linux/` does not grow and has no `checks` folder (an old one is removed); a
  check run from a worktree prints the main checkout's `tmp/checks`; the third check stops with "Another
  check is using …". In a git worktree, the build prints no disc import of its own and its
  `native-build.json` `data` points into the main checkout's `build-linux/imports/`.
  The check folder keeps only the last check's session logs; your own data folder's
  `data/sessions` keeps the newest 40 runs.
  On Windows, `data/game-cache` keeps the newest three game copies after rebuilds.
- **Automated:** the launcher cross-tests (`FolderGrowthTests`: session logs, game copies and
  release sources; `DiscImportTests`: a build's disc copy is used as the imported disc).

### RecompLauncher setup step (PR #25)

- **Steps** (Linux):

  ```bash
  RECOMPLAUNCHER_DATA="$PWD/build-linux/rl-test" build-launcher/linux-x64/Outbreak.Launcher --prepare --game=/no/such.iso; echo "exit $?"
  ```

  then the same with your real ISO.
- **Expect:**
  - With a missing or non-ISO file it prints `wrong-input game …` and exits 2.
  - With your ISO it prints `progress` lines and builds the game, then writes
    `build-linux/rl-test/recomplauncher-ready.json`.
  - A second run with the same disc finishes at once.
- To install through RecompLauncher itself, follow [RECOMPLAUNCHER.md](RECOMPLAUNCHER.md).

### Patch notes and updates (PR #17, PR #21, PR #32)

- **Steps:**
  1. Press **Patch notes**, then **Older versions**.
  2. With the previous release installed and built, press **Check for updates**, then
     **Install**. After the restart, press **Play File #1**.
  3. Look in the data folder's `game-source` folder before and after the game has been built
     again.
- **Expect:**
  - Patch notes shows the launcher's version (for example `v2.0.0-alpha.3`, or `v2.0.0-dev` in a
    checkout) as its heading, then the whole of `PATCH_NOTES.md`, the same text as the release
    page. **Older versions** opens the Releases page in the browser.
  - The update offer names this project's newest release for your system. Install replaces the
    launcher in place on Windows and Linux and restarts it; the sidebar shows the new version.
  - The game is compiled again before it plays (the update changes the game). Your settings,
    memory card and imported disc are kept.
  - Once that build succeeds, `game-source` holds only the new version's folder; the previous
    one (about 10 GB) is gone.
  - A failed install rolls back and leaves the old launcher working.
- **Automated:** cross-tests (Linux update checks; `PatchNotesTests`: the version heading and no
  version headings in the shipped notes), the headless launcher check (the window, its heading,
  Older versions, and the same text as the `PATCH_NOTES.md` beside the launcher; run on the
  extracted Windows, Linux and AppImage packages by Prepare release) and the release tests
  (whole-file notes, repeated notes refused, both platform packages take this release's notes).

### Name and license notices (PR #28)

- **Steps:** look at the launcher window and the extracted release folder.
- **Expect:**
  - The window title is RE: Outbreak Enhanced; the sidebar reads "Outbreak" over "Enhanced".
  - The package has `LICENSE`, `NOTICE.md` and the `LICENSES` folder (the Windows zip also
    `THIRD-PARTY-NOTICES.txt`); `NOTICE.md` lists what the launcher bundles.
  - On Windows, **Allow through Windows Firewall** (Co-op) adds rules named
    "RE Outbreak Enhanced server".
- **Automated:** the release tests (`test_every_launcher_package_has_a_license_notice`).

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
- **Automated:** `check_reference.py` and the headless launcher check (the hint texts).

### File #2 shown as not available (PR #26)

- **Steps:** look at the File #2 case on **Play**; run `Outbreak.Launcher --play file2`.
- **Expect:** the case is dimmed with "Not available yet". `--play file2` explains that the 2.0
  changes are still being ported.

### Own data folder (PR #28, PR #29; Linux)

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
- **Automated:** cross-tests (`GamepadNavigatorTests`), launcher build check.

### Removing a texture pack (PR #13)

- **Steps:** on **Texture packs**, press **Remove** on a pack you have a copy of and confirm.
- **Expect:** the launcher stays open and the pack goes to the system Trash (the Recycle Bin on
  Windows). On Linux, a pack on another drive goes to that drive's Trash (PR #16).

### Sharper case artwork (PR #21)

- **Steps:** open **Play** on a 1440p or 4K screen.
- **Expect:** the 3D cases have smooth edges and sharp covers.

## 4. Every launcher page and setting

The features this edition added have their own tests in the sections after this one. This
section goes through every page once, the settings the launcher already had included, so nothing
on it goes untested. Most settings apply on the next launch: change several, start the game once
and check them together. At the end, close and reopen the launcher: every setting is kept.

### Play page

| Control | Steps | Expect |
| --- | --- | --- |
| Game cases | Click each case; drag one and let go; double-click it | The selected game is highlighted. A ready case turns slowly; File #2 is grey. A dragged case eases back after about four seconds, or at once on double-click |
| Next step and readiness | Look at Play before and after building | The next-step box names what to do (choose the disc, build, play). The checklist ticks the launcher runtime, the Vulkan driver, free disk space and the supported disc |
| Background movies | Stay on Play after the first build | The game's title-screen demo videos loop and crossfade behind the page, only on Play, and stop while the game runs. The first time, the launcher downloads its video converter (about 109 MiB); without a connection the still artwork stays |
| Play File #1, Stop | Press **Play File #1**, then **Stop** in the launcher | The game starts; Stop closes it and Play is offered again |
| Closing during play | Close the launcher window while the game runs | The launcher minimizes instead, and the controller still drives the game |
| Shortcut start | Run `Outbreak.Launcher --play file1` (Windows: `Outbreak.Launcher.exe --play file1`) | The game starts with your settings, the launcher stays minimized and closes when the game exits |
| Bug capture | During play press **F12**, or click both sticks (L3 + R3) | A beep; `data/captures/<date and time>/` in the data folder holds a screenshot and the session logs. Holding the keys takes one capture |

### Game files page

| Control | Steps | Expect |
| --- | --- | --- |
| Choose ISO | Choose a file that is not the disc, then your ISO | A red ✗ with the reason; then a green ✓ and **Import and build** is available |
| Import and build, Rebuild game | See [Build the game from your disc](#build-the-game-from-your-disc-pr-18) | |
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
| FPS cap | 30 FPS (original), 60 FPS, 120, 150, Unlimited | 30: the original game. 60: up to 60 updates a second at normal speed. 120, 150 and Unlimited: on Windows with Third or First person, smoothed frames between updates; on Linux they play as 60. Online games keep 30 updates a second |
| Internal resolution | Native, 2×, 4× | Sharper 3D at each step; 4× is the choice for 1440p and 4K (see [4K output](#4k-output-scaling-sharpening-dithering-pr-11)) |
| Texture filtering | Original, Bilinear | Bilinear smooths blocky 3D textures; menus and text keep their look |
| Anisotropic filtering | Off, 2×, 4×, 8×, 16× | Floors and walls seen at an angle stay sharp further away |
| Anti-aliasing | Off, FXAA, SMAA | FXAA and SMAA smooth jagged edges; Off shows them |
| Image scaling, Sharpening, PS2 dithering | See [4K output](#4k-output-scaling-sharpening-dithering-pr-11) | |
| Picture: Brightness, Gamma, Contrast, Saturation, Screen overlay, Overlay strength, Reset | See [Picture options and screen overlays](#picture-options-and-screen-overlays-pr-15) | |
| More options: FPS counter | See [FPS counter and frame-time graph](#fps-counter-and-frame-time-graph-pr-29-pr-33) | |
| More options: Parallel geometry worker | Play a busy room with it on (the default), then off | The game looks and plays the same with both; compare the FPS counter in the same room |
| More options / Movies: Decode movies on the graphics card | Watch the intro movie (Start at the main menu off) with it on, then off | The movie plays either way. If it fails with it on, off plays it on the CPU (see [GPU_MOVIE_SUPPORT.md](GPU_MOVIE_SUPPORT.md)) |
| Live preview | Drag Kevin, scroll, pick a texture pack under the preview | Kevin turns and zooms, and the preview follows every picture setting and the chosen pack |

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
| Input device | Choose the keyboard, then each controller you have (Xbox, DualSense, DualShock 4) | Only the chosen device controls player 1; changes apply at once, also during play |
| Rumble | On, take a hit; then off | The pad rumbles (DualSense too, with its light bar); off: no rumble |
| Control layout, Sprint (L3) | See [Controls](#5-controls) | Sprint: **Click to toggle** starts and stops running with each click; **Hold** runs while L3 is held |
| Bindings | Select a binding and press a new button or key; right-click one; press **Reset bindings** | The binding changes at once; right-click clears it; Reset puts them all back. Assigning a key clears its old use |
| Stick dead zone | Set it high, then low | High: small stick moves do nothing. Low: the character reacts to the slightest push (and may drift on a worn stick) |
| Swap left and right sticks, Invert right stick Y | Turn each on and play | The sticks swap roles; up and down on the right stick are reversed |
| Camera settings | See [Camera settings and walls](#camera-settings-and-walls-pr-5-pr-8) | |
| Button map, How to play | See [Button map guide and tooltips](#button-map-guide-and-tooltips-pr-12-pr-27) | |

### Game options page

Each setting has its own test: [Start at the main menu](#start-at-the-main-menu-pr-4),
[Pause when the window loses focus](#pause-when-the-window-loses-focus-pr-29),
[Photo mode](#photo-mode-pr-29-pr-33) (**Open folder**),
[Auto aim](#auto-aim-and-quick-shot-pr-8-pr-9), [HUD](#hud-pr-9-pr-10-experimental),
[Partner chatter](#partner-chatter-pr-9) and the note at the bottom
([Feature texts](#feature-texts-pr-33)).

### Memory cards page

| Control | Steps | Expect |
| --- | --- | --- |
| Your cards, Add card | Add a card, select it, start the game and save | The save lands on the selected card; the card in use is marked IN USE and its location shows |
| Back up card | Press it with the game closed | A ZIP of the card is made |
| Delete card | Delete a card you added and confirm | It is gone from the list; launcher-made card data goes to the Trash; an external folder is left on disk |
| During play | Open the page while the game runs | Card changes are disabled ("Close the game to switch cards") |

### Co-op page

Online play itself is in [Online play](#online-play-pr-1-from-igorgumreo-pr-16).

| Control | Steps | Expect |
| --- | --- | --- |
| Play alone | Choose it and press Play | Single player with AI partners; no connection |
| Player name | Type 3 letters, then a valid name, then one with a space | Only 4 to 10 letters, numbers or underscores inside the name are accepted; a taken name is reported before the game starts |
| Host a game | Choose it, pick the address friends use, press **Copy address** | The server starts without a terminal (the first time it prepares its tools); the address is copied; changing it restarts the server |
| Ports, Reset ports | Change the TCP and UDP ports, then reset them | Changed ports are used; a busy port names the program using it; Reset gives 10128 and 9091 |
| Request port forwarding (UPnP) | Turn it on while hosting | The router forwards the ports where it supports UPnP; carrier-grade NAT is explained |
| Allow through Windows Firewall (Windows) | Press it and accept the administrator prompt | Two inbound rules for the hosting ports are added |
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

### Texture packs page

See [HD texture packs](#hd-texture-packs-pr-11) and
[Removing a texture pack](#removing-a-texture-pack-pr-13). Also press **Open texture packs folder**
and **Reload**: a `.zip` dropped into the folder appears in the list.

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
| Frame timing | See [Record a played session](#record-a-played-session-pr-14-pr-33) | |
| Game clock and position, Audio and disc service stalls | Turn on, play a minute | Their logs appear in the session folder |
| Packet timing, Transport log, SN@P packet log | Turn on, play online | Their logs appear in the session folder (co-op only) |
| Open session folders, View logs | Press each | The session folders open; View logs opens the Log page |

### Log page

| Control | Steps | Expect |
| --- | --- | --- |
| Session, Stream, Follow | Start the game, open the page, pick the session and each stream, tick **Follow** | The log shows and scrolls with new lines while Follow is on |
| Open log file, Open log folder | Press each | The file and its folder open |

## 5. Controls

### Modern layout (PR #7, PR #12)

**Setup:** **Controls > Control layout: Modern**, **Camera mode: Third person**; start a scenario as
Kevin.

| Input | Expect |
| --- | --- |
| Left stick / click L3 | The character moves and the camera follows / sprint (toggle or hold, per **Sprint (L3)**) |
| Right stick, R3 | The camera looks around; tap R3: camera behind the character; hold R3: third or first person |
| LT, then RT | Aim stance with a crosshair, then fire |
| RT alone | Quick shot at the nearest enemy (see Quick shot below) |
| RB | Forward stance |
| LT + B | The character's special action (Kevin kick, Mark guard, Jim play dead, George tackle, David wrench throw, Alyssa back step, Yoko escape, Cindy duck) |
| Left stick back + B | Quick turn |
| A / B / X / Y | Interact / cancel (held while moving: run) / reload / status screen |
| LB tap; LB + D-pad | Wait call; second set of calls |
| D-pad | Go, Come on, Help, Thanks |
| Start / Back | Map / PAUSE (hold: ad-lib) |

- Menus and cutscenes still use the original buttons.
- Every action the original controls have can be done in Modern (PR #12): **Controls > Button
  map > How to play** lists them; try each.
- **Automated:**
  - `modern_layout_check` (fast checks);
  - a runtime check with `REO_CHECK_CAMERA=third REO_CONTROL_LAYOUT=modern`;
  - for a character's special action, add `REO_TEST_CHARACTER=0..7` (0 is Kevin, the first on
    the select screen), `REO_PAD_SCRIPT_AS_CONTROLLER=1` and a `REO_PAD_SCRIPT`.

### Hybrid layout (PR #27)

- **Steps:** **Control layout: Hybrid**, **Camera mode: Fixed**. In a scenario:
  1. press each D-pad direction, then the left stick;
  2. walk through a camera cut while holding the stick;
  3. try the right stick, R3, Y, then LT and RT.
- **Expect:**
  - Each direction walks toward that screen direction at once, with no turning in place.
  - Through a cut the character keeps walking the same way until you let go or push more than
    about 35° another way.
  - The right stick makes the calls and R3 is the Wait call. Y opens the status screen; LT aims
    and RT fires.
- **Automated:** `modern_layout_check`; a runtime check with `REO_CONTROL_LAYOUT=hybrid`,
  `REO_PAD_SCRIPT_AS_CONTROLLER=1`, `REO_CHECK_PLAY_SECONDS=30`, a `REO_PAD_SCRIPT` of D-pad presses
  (`RIGHT`, `UP`, `LEFT`, `DOWN`) and screenshots to see where the character walks.

### The camera decides the control layout (PR #10, PR #33)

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
- **Automated:** `modern_layout_check` and the launcher cross-tests (`ControlLayoutTests`).

### Button map guide and tooltips (PR #12, PR #27)

- **Steps:** **Controls > Button map**: switch Original / Modern / Hybrid; hover a binding.
- **Expect:**
  - The guide, the special actions and the keyboard note change with the layout.
  - Each tooltip says what that button does in the chosen layout.

### Keyboard, mouse look and controllers on Linux (PR #3)

- **Steps:** play with the keyboard and the controller at the same time; in Third person move the
  mouse and aim with the right mouse button. Play a minute with the keyboard alone in the Modern
  layout. Turn **Rumble** on and take a hit.
- **Expect:**
  - Both inputs work together. The mouse moves the camera and is captured by the window; the
    right mouse button aims.
  - The Modern layout works on the keyboard, and keys keep their bindings.
  - Newer pads (for example the Elite Series 2) are recognised, and they rumble.
- **Automated:** `keyboard_input_check` (fast checks).

## 6. Camera and aiming

### Camera modes (PR #1, PR #5, PR #8)

- **Steps:** **Controls > Camera > Camera mode**: Fixed, Third person, First person; play a room
  with each.
- **Expect:**
  - Fixed is the original angles.
  - Third person follows behind the character and swings behind while moving; smooth while aiming.
  - First person is at the head with the body hidden.
- **Automated:**

  ```bash
  REO_CHECK_CAMERA=third REO_CHECK_PLAY_SECONDS=30 build-launcher/linux-x64/Outbreak.Launcher --runtime-check
  ```

  Then the same with `REO_CHECK_CAMERA=first`. `report.json` reports the camera's motion
  (`largestOutwardStep`).

### Camera settings and walls (PR #5, PR #8)

- **Steps:** on **Controls > Camera**, change Distance, Height, Shoulder offset, Field of view and
  Aiming field of view. Then walk with your back to a wall. Then try the rest of the camera
  settings one at a time:
  - **Camera shoulder** (left or right);
  - **Camera follows the character** off;
  - **Move while aiming**;
  - **Mouse look** off, **Invert vertical look**;
  - **Mouse sensitivity** and **Stick look speed** at 50% and 200%;
  - **Reset camera settings**.
- **Expect:**
  - Each slider changes the view on the next launch (or at once from MODERN SETTINGS).
  - The camera moves in front of walls instead of through them.
  - Camera shoulder puts the character on the other side of the screen.
  - With Camera follows off, moving no longer swings the camera behind the character; R3 still
    does.
  - Move while aiming lets the character walk slowly with the weapon raised; off, aiming stands
    still.
  - Mouse look off: the mouse does not turn the camera. Invert: pushing up looks down.
  - The two speeds make the camera turn slower and faster.
  - Reset puts every camera setting back (Distance 170, Shoulder offset 45, Height 155, Field of
    view 50°, Aiming field of view 40°, both speeds 100%).
- **Automated:** `REO_CHECK_CAMERA=third REO_CHECK_CAMERA_DISTANCE=260` (walls block it more).

### Crosshair (PR #6)

- **Steps:** play in Third and First person with **Show crosshair** on, then with the Fixed camera.
- **Expect:** a crosshair at the exact centre of the screen in Third and First person, whether or
  not you aim. None with the Fixed camera, or with **Show crosshair** off. Aiming in First person
  shows the hands and gun in the lower right.

### Auto aim and Quick shot (PR #8, PR #9)

- **Steps:** **Game options > Aiming > Auto aim** on. Near a zombie, hold LT, press LB; then
  release and press RT alone.
- **Expect:**
  - LT glides the camera onto the enemy the game targets, and LB switches to the next enemy.
  - RT alone raises the weapon and fires as soon as it is ready.
- **Automated:** none for the lock onto a zombie; test it by hand.

### Steady aim, gun on the crosshair, pitch limits (PR #23)

- **Steps:** as Kevin with the .45 Auto, hold LT and pan slowly up, down and back, in Third and
  then First person.
- **Expect:**
  - The hands and gun do not stutter or hop, and the barrel points at the crosshair.
  - Aiming stops at about 40° up and down; First person looks 50° up and 45° down.
  - Characters without a firearm keep the game's own pose.
- **Automated:**
  - `REO_GPU_SHOT_BURST=39.0:120` saves 120 consecutive frames to compare motion.
  - The equip-the-.45 pad script is in
    [ADDING_CHANGES.md](development/ADDING_CHANGES.md#runtime-checks-the-real-game-scripted).

### Kevin's Pot-Shot only on RB (PR #23)

- **Steps:** as Kevin with Auto aim on, hold LT for a few seconds; then hold RB.
- **Expect:** LT never charges the Pot-Shot; RB does.
- **Automated:** `REO_ACTOR_LOG=1` in a runtime check: the `potshot=` value in the `[ACTOR]` lines
  counts down only while RB is held.

## 7. In-game settings

### MODERN SETTINGS on the PAUSE screen (PR #24)

- **Steps:**
  1. In gameplay press Back. Move between SCREEN ADJUST and DEFAULT SETTING and select **MODERN
     SETTINGS**, press A.
  2. On the page scroll down, change Distance with right, press B, then Back to resume.
  3. Press RB on PAUSE.
- **Expect:**
  - The row is drawn in the game's font, green when selected. Up and down move off it with the
    cursor sound.
  - The page has MORE marks while scrolling. Distance goes 170 → 180. B returns to PAUSE with the
    row still selected.
  - RB opens the same page.
  - With the Fixed camera only the rows that apply show; the Control layout row switches
    Original and Hybrid.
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

### Live camera switch (PR #9)

- **Steps:** on the page, change Camera between Fixed, Third and First person.
- **Expect:** the camera changes as soon as you return to play.

### Photo mode (PR #29, PR #33)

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
    counter or HUD, in the same colours: skin and warm lights are not blue (before PR #33 red and
    blue were swapped).
  - B returns to the page, and the game's own view is back.
  - The Fixed camera has no Photo mode row.
- **Automated:** `modern_layout_check`, and this runtime check. Look for `[PHOTO-MODE] started`,
  `saved photo-…png` and `left` in the log, and the PNG in `data/photos`:

  ```bash
  REO_CHECK_CAMERA=third REO_CHECK_PLAY_SECONDS=30 REO_GPU_SHOT_EVERY_SECONDS=1 REO_PAD_SCRIPT_AS_CONTROLLER=1 REO_PAD_SCRIPT="49.0:SELECT:0.2,50.5:R1:0.15,51.5:UP:0.15,52.5:CROSS:0.15,53.5:RRIGHT:0.6,54.8:LUP:0.5,56.0:CROSS:0.15,58.0:CIRCLE:0.15,59.0:CIRCLE:0.15" build-launcher/linux-x64/Outbreak.Launcher --runtime-check
  ```

## 8. HUD, partners and game options

### HUD (PR #9, PR #10; experimental)

- **Steps:** **Game options > HUD**: turn on Virus gauge always on, Health and Weapon and ammo, one
  at a time. Take damage, reload, open the status screen.
- **Expect:**
  - Lower right: the virus percentage, a health ring coloured by condition (green Fine, orange
    Caution, red Danger), and the weapon with loaded rounds in the ring and carried rounds beside
    it.
  - Hidden in menus, the status screen and cutscenes. The HUD follows the character you play.
  - With AI partners carrying other weapons, the values stay on your character's and do not
    jump between characters (PR #10).
- **Automated:** `REO_CHECK_HUD=1` with screenshots.

### Partner chatter (PR #9)

- **Steps:** **Game options > Partners > Partner chatter**: Less, then Off; play a few minutes with
  AI partners.
- **Expect:**
  - Less: at most one ad-lib from each partner every 20 seconds. Off: none.
  - Your own lines, scripted dialogue and online players are unchanged.
- **Automated:** `REO_CHECK_CHATTER=less` / `off`.

### Start at the main menu (PR #4)

- **Steps:** turn **Game options > Start at the main menu** on, then press **Play File #1**.
- **Expect:** the game opens at the main menu with no logos, intro or title. Off plays them all.

### Pause when the window loses focus (PR #29)

- **Steps:** turn **Game options > Pause when the window loses focus** on. In single play, switch to
  another window; do it again during a door or cutscene. Then repeat in an online game.
- **Expect:**
  - PAUSE opens by itself. During a door or cutscene it opens when that ends.
  - Online games keep running.
- **Automated:** `REO_CHECK_PAUSE_ON_FOCUS_LOSS=1`; switch away from the game window while it runs
  and look for `[FOCUS-PAUSE]` lines in the log.

## 9. Graphics

### HD texture packs (PR #11)

- **Steps:**
  1. **Texture packs**: import a PCSX2-format pack (`.zip` or folder) and tick **Use texture
     packs**.
  2. Order two packs. Look at **Graphics > Preview**.
  3. Play J's Bar.
- **Expect:**
  - The preview shows Kevin with the pack.
  - In game the replaced textures appear. With two packs, the higher one wins.
  - Not replaced yet: partly used textures, textures with mipmaps and GPU-drawn effects.
- See [TEXTURE_PACKS.md](TEXTURE_PACKS.md).

### 4K output, scaling, sharpening, dithering (PR #11)

- **Steps:** **Graphics > Rendering**:
  - Internal resolution 4×;
  - Image scaling Bicubic, then Lanczos;
  - Sharpening Low, Medium, then High;
  - PS2 dithering off.
- **Expect:** a sharper picture at 1440p/4K and no dither pattern on gradients. The preview shows
  each change.
- **Automated:** `REO_CHECK_RESOLUTION=4`.

### Picture options and screen overlays (PR #15)

- **Steps:**
  1. **Graphics > Picture**: move Contrast and Saturation and watch the preview.
  2. Choose each Screen overlay (Scanlines, CRT, Curved CRT, LCD grid) and move Overlay strength.
  3. Press Reset.
  4. Play with each overlay in Third person, with **More options > FPS counter** on.
- **Expect:**
  - The preview changes with every setting.
  - Overlay strength is greyed out while the overlay is None.
  - Curved CRT bends the picture with rounded black corners.
  - The FPS counter, crosshair and MODERN SETTINGS page stay sharp, not covered by the overlay.
  - Reset puts all six back (100%, 1.00, 100%, 100%, None, 50%).
  - `stderr.log` has `[HOST-GRAPHICS] contrast=… saturation=… overlay=… strength=…` with your
    values.
- **Automated:** one runtime check per overlay:

  ```bash
  REO_CHECK_CAMERA=third REO_CHECK_OVERLAY=curved-crt REO_CHECK_OVERLAY_STRENGTH=70 REO_CHECK_CONTRAST=120 REO_CHECK_SATURATION=150 REO_GPU_SHOT_EVERY_SECONDS=1 build-launcher/linux-x64/Outbreak.Launcher --runtime-check
  ```

  Cross-tests check the settings, their limits and the preview.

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

### Steady 30 in busy scenes at 60 fps (PR #14, PR #33)

- **Steps:** **Graphics > FPS cap: 60 FPS** and **More options > FPS counter** on. Play a busy room,
  open and close the item menu.
- **Expect:**
  - Busy moments hold a steady 30 for a few seconds instead of juddering between 60 and 30.
  - The item menu stays at 60 while you move its cursor (measured for PR #33 at 1×: 58 to 60
    updates a second, no holds). At 4× with a texture pack it may hold a steady 30 instead; note
    which, with the room.
  - `[GAME-RATE-STATS]` lines in `stderr.log` show `held-30` and `holds`.
- **Automated:** `game_rate_check` (fast checks); a runtime check with `REO_CHECK_FPS=60`.

### FPS counter and frame-time graph (PR #29, PR #33)

- **Steps:** turn **Graphics > More options > FPS counter** on and play with **FPS cap: 30 FPS**,
  then with **60 FPS**.
- **Expect:**
  - The frame rate in the upper right and, under it, the last 120 frames as bars: green for
    smooth 60 fps frames, yellow up to a 30 fps frame, red for longer hitches.
  - The counter counts new pictures: at 30 FPS it reads about 30 with yellow bars at 33 ms (it
    read 60 before PR #33); at 60 FPS about 60, and 30 while a busy scene holds 30.
  - Windows, Third person at 30 FPS: the camera moves at 30 pictures a second, as the original
    game (no smoothed in-between frames); at 60 FPS and above it stays smooth.
- **Automated:** `performance_check` (the picture count: held, alternating and warped frames); the
  launcher cross-tests (`REO_CAMERA_WARP=0` at the 30 cap); a runtime check with
  `REO_CHECK_FPS_COUNTER=1` (`[PERFORMANCE-OVERLAY]` lines in the log).

### Record a played session (PR #14, PR #33)

- **Steps:** **Developer > Frame timing** on; play 10 minutes or more and close the game. Then:

  ```bash
  python3 tools/play_timing/report.py ~/.local/share/OutbreakEnhanced/sessions/<session>
  ```

- **Expect:** the report gives frame rate, 1% and 0.1% lows, frame time, pacing (late frames, time
  held at 30), render latency, input latency with stages, and a per-minute table. At 60 fps the
  render latency p50 is about 16.5 ms (one refresh); reports from before PR #33 added a refresh to
  every latency (about 33 ms).
- Memory should level off over the session; a rising line means a leak.

### Input a frame sooner (PR #14, PR #33)

- **Expect:** in a recorded session at 60 fps, average input latency in light gameplay is about
  16 ms with the PR #33 report. Older reports counted one refresh too many: 32 ms after PR #14,
  48 ms before it.
- **Windows (PR #33):** the controller is read as each game update starts (it waited a
  free-running 16 ms before). Record a session with a controller and compare the input latency
  with a PR #30 build; buttons and sticks must still respond with no missed presses, also while
  the game loads.

### Third and first person dips (known issue)

- **Status:** known and not fixed yet; it gets its own investigation (the review sheet's High
  frame-rate item). Measured for PR #33 with `REO_CHECK_FPS=60`: Third person ran 49 updates a
  second against 55 with the Fixed camera, with twice the 30 Hz holds; the camera hook itself
  takes 0.2 ms a frame (`REO_CAMERA_PROFILE=1`), so the time goes to drawing the wider view
  (VIF1/VU1), at 1× resolution too.
- **Steps:** record a 10-minute session in Third person with a texture pack and run `report.py`.
- **Note:** the minutes with the lowest 1% lows, to compare against later fixes.

## 12. Online and quality of life

### Online play (PR #1 from igorgum/reo, PR #16)

- **Steps:** on two computers, one chooses **Co-op > Host a game** and the other **Join a game**.
  Play a scenario together:
  - walk through doors;
  - pick up items;
  - watch zombies and the other player;
  - press Start in a cutscene.
- **Expect:**
  - Zombies do not teleport on the joining player's screen.
  - Doors lead straight into the next room. Item pickup has no wait.
  - The other player's walking and aiming look smooth.
  - The cutscene shows "X/Y players voted to skip".
  - The connection and sign-in screens pass without long waits.
  - With three or four players, zombies stay in place for everyone (PR #16).
- The Co-op page's settings (hosting, ports, firewall, joining, the automatic waiting room) are
  in [Co-op page](#co-op-page).
- **Automated:**

  ```bash
  c++ -std=c++20 -O2 -pthread tools/native_netcode_check/main.cpp network/native/native_netcode.cpp -o /tmp/netcode-check && /tmp/netcode-check
  ```

  The server tests need the pinned openSNAP source with this project's patches. **Linux validation**
  runs them on every pull request (Server compatibility); to run them yourself, follow
  [the server README](../network/server/README.md).

### Single-player quality of life (from igorgum/reo)

- **Steps:** start the game and press Start during the logos; save and load at a typewriter; open
  character select.
- **Expect:**
  - Start skips the logos and opening movie.
  - Saving and loading take moments, not seconds.
  - Character select shows each character's type and stats.

## 13. Every bug fix

Each fix this edition made, newest first, and where to confirm it. A fix with its own steps here
has no other section.

| Fix | PR | Confirm with |
| --- | --- | --- |
| Photos came out blue (red and blue swapped) | #33 | [Photo mode](#photo-mode-pr-29-pr-33) |
| The FPS counter read 60 at the 30 FPS cap | #33 | [FPS counter and frame-time graph](#fps-counter-and-frame-time-graph-pr-29-pr-33) |
| `report.py` latencies were one refresh too long | #33 | [Record a played session](#record-a-played-session-pr-14-pr-33) |
| Prepare release stopped for alpha.2 (no notes section) | #32 | [Patch notes and updates](#patch-notes-and-updates-pr-17-pr-21-pr-32), release tests |
| Builds ran the computer out of memory; the data folder and checks grew without limit | #31 | [Builds and checks stay within memory and disk](#builds-and-checks-stay-within-memory-and-disk-pr-31) |
| Prepare release could not make the Linux package and AppImage ("The AppImage is not executable") | #29 | [Releases and CI](#14-releases-and-ci-maintainers): the dry run has the AppImage |
| Runtime checks took input from plugged-in controllers | #29 | A runtime check with a controller connected plays its script only |
| Aim stutter, the gun beside the crosshair, the camera looking into the character | #23 | [Steady aim, gun on the crosshair, pitch limits](#steady-aim-gun-on-the-crosshair-pitch-limits-pr-23) |
| Kevin's Pot-Shot charged while aiming with LT | #23 | [Kevin's Pot-Shot only on RB](#kevins-pot-shot-only-on-rb-pr-23) |
| Paths with accents or other non-English letters broke texture packs and the in-game settings save on Windows | #16 | Steps below |
| A bad texture pack zip could crash the launcher | #16 | Steps below |
| A crashing graphics driver closed the launcher | #16 | Steps below |
| Online enemy updates from the wrong player, and dropped by the server's rate limit | #16 | [Online play](#online-play-pr-1-from-igorgumreo-pr-16) |
| Cancelling a Linux build left it running | #16 | [Build the game from your disc](#build-the-game-from-your-disc-pr-18) |
| A pack on another drive could not go to the Trash (Linux) | #16 | [Removing a texture pack](#removing-a-texture-pack-pr-13) |
| A bug capture took a screenshot of whatever window was in front | #16 | Steps below |
| Removing a texture pack closed the launcher | #13 | [Removing a texture pack](#removing-a-texture-pack-pr-13) |
| HUD values jumped between characters | #10 | [HUD](#hud-pr-9-pr-10-experimental) |
| First-person hands hopped while aiming | #10 | [Steady aim, gun on the crosshair, pitch limits](#steady-aim-gun-on-the-crosshair-pitch-limits-pr-23) |
| The game crashed when buttons were mashed (Linux) | #9 | Steps below |
| Quick shot sometimes fired before the weapon was up | #9 | [Auto aim and Quick shot](#auto-aim-and-quick-shot-pr-8-pr-9) |
| File #2 could be started before its 2.0 changes were ported | #26 | [File #2 shown as not available](#file-2-shown-as-not-available-pr-26) |
| Windows CI misread the launcher reference files | #2 | Windows validation passes on a pull request |

### Button mashing (PR #9)

- **Steps:** in Third person with the Modern layout and every HUD item on, mash every button and
  both sticks for two minutes, in gameplay, menus and the status screen. Repeat in First person.
- **Expect:** no crash and no freeze; the game keeps running. `stderr.log` has no
  `[GS-BACKEND-FAIL]` line.
- **Automated:** a runtime check with a long random `REO_PAD_SCRIPT` and
  `REO_CHECK_PLAY_SECONDS=90`.

### Paths with non-English letters (PR #16, Windows)

- **Steps:** extract the release into a folder with accents in its name (for example
  `C:\Jeux\Résidént`), import a texture pack from a folder named the same way, build and play.
  Change a row on MODERN SETTINGS and exit the game.
- **Expect:** the pack's textures show in game, and the launcher shows the changed setting.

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

## 14. Releases and CI (maintainers)

- **Game source compiles without a disc:**

  ```bash
  python3 tools/linux/build.py --check
  ```

  (on Windows, or cross from Linux: `tools/windows/build.py --check`)
- **Release tests:** see the fast checks.
- **Prepare release dry run:** Actions > **Prepare release** > Run workflow with a tag and
  **publish** off. Download the zips and AppImage from the run.
- **Then on each system:**
  1. unzip the package and open the launcher;
  2. import the ISO, build and play;
  3. run the 15-minute smoke test.
- The checklist is in [HOW_TO_BIBLE.md](HOW_TO_BIBLE.md#10-making-a-release).
- **Linux validation and Windows validation** on GitHub must pass on the pull request.

## 15. Checklist

Copy this table into a test report and fill in the last column.

| Area | Feature | Quick check | Pass? |
| --- | --- | --- | --- |
| This release | Section 1 items | Each tested | |
| Launcher | Setup guide | Opens on first start; **?** opens it | |
| Launcher | Build / Rebuild / Cancel setup | "Ready to play" after each; cancel leaves it responsive; the build is in the data folder where the README says | |
| Launcher | Build jobs and check folders | Jobs fit free memory; checks use `tmp/checks/` (ignored by git), nothing in `build-linux/` | |
| Launcher | RecompLauncher `--prepare` | `wrong-input` and exit 2 without a disc | |
| Launcher | Patch notes | This version's notes, Older versions | |
| Launcher | Update from the previous release | Installs and restarts; game rebuilt; old game source removed | |
| Launcher | Name and license notices | Title RE: Outbreak Enhanced; LICENSE, NOTICE.md, LICENSES | |
| Launcher | Feature texts | No "File #1" on features; Game options note points at MODERN SETTINGS | |
| Launcher | File #2 not available | Case dimmed; `--play file2` explains | |
| Launcher | Data folder copy (Linux) | `OutbreakRecomp` copied once to `OutbreakEnhanced` and kept | |
| Launcher | Controller navigation | D-pad, A, B, LB and RB reach everything | |
| Launcher | Texture pack remove | Launcher stays open; pack in Trash | |
| Launcher | Case artwork | Sharp on 1440p/4K | |
| Pages | Play | Cases, next step, background movies, Stop, `--play`, F12 capture | |
| Pages | Game files | Choose ISO, existing build, export and PAK, storage, Remove game | |
| Pages | Graphics: display | Resolution, fullscreen, Ctrl+Enter, aspect ratio, screen fit, vsync, FPS cap | |
| Pages | Graphics: rendering | Texture filtering, anisotropic, anti-aliasing, geometry worker, GPU movies, preview | |
| Pages | Audio | Device, subtitles, each volume, Reset | |
| Pages | Controls | Input device, rumble, bindings, dead zone, swap sticks, invert Y | |
| Pages | Memory cards | Add, select, back up, delete; locked during play | |
| Pages | Co-op | Name rules, host, ports, UPnP, firewall, join, waiting room | |
| Pages | Cheats, Mods | Cheat applies; Randomizer shuffles | |
| Pages | Launcher | Font, background movies | |
| Pages | Developer, Log | Each log written; reports; log viewer follows | |
| Controls | Modern layout | Every row of the table works; every original action | |
| Controls | Hybrid layout | D-pad walks by screen direction; keeps through cuts | |
| Controls | Camera decides the layout | Third/First: Modern only; Fixed: Original or Hybrid, kept | |
| Controls | Button map | Guide and tooltips follow the layout | |
| Controls | Keyboard, mouse, rumble | Together; mouse captured; Modern on keys; pad rumbles | |
| Camera | Modes and settings | Each mode; every camera setting; walls; Reset | |
| Camera | Crosshair, first-person aim view | Centre in Third/First; none in Fixed; hands lower right | |
| Aiming | Auto aim, Quick shot | LT turns to enemy, LB switches; RT alone fires | |
| Aiming | Steady aim, pitch limits | No hop; gun on crosshair; stops at ±40° | |
| Aiming | Pot-Shot on RB only | LT never charges it | |
| In game | MODERN SETTINGS on PAUSE | Row, page, scroll, every row applies, B back, RB | |
| In game | Live camera switch | Changes on return to play | |
| In game | Photo mode | Free camera; PNG saved in true colours (skin not blue); B goes back | |
| In game | Pause on focus loss | PAUSE opens in single play only | |
| In game | HUD | Gauge, ring, ammo; hidden in menus; no jumping values | |
| In game | Partner chatter | Less / Off | |
| In game | Start at the main menu | Skips logos and title | |
| Graphics | Texture packs | Preview and in game | |
| Graphics | 4×, scaling, sharpening, dithering | Each changes the picture | |
| Graphics | Picture options and overlays | Each overlay; crosshair sharp; Reset | |
| Menu | QUIT GAME | Sixth row closes the game | |
| Performance | 60 fps hold | Busy rooms a steady 30, back to 60; item menu at 60 (1×; note 4× with a pack) | |
| Performance | FPS counter and graph | Number and coloured bars, upper right; 30 cap reads 30 | |
| Performance | 30 cap on Windows | Third person at 30 pictures a second, no smoothing | |
| Performance | Session recording | `report.py` prints the report; render latency p50 about 16.5 ms at 60 fps | |
| Performance | Windows controller read | Presses respond, no misses, latency not worse | |
| Performance | Third/first person dips (known) | Not worse than before; lowest minutes noted | |
| Online | Host / join | No teleporting; skip votes; quick menus | |
| Quality of life | Skip intro, memory card, character select | Each as described | |
| Bug fixes | Button mashing | No crash or freeze in two minutes | |
| Bug fixes | Non-English paths (Windows) | Packs load; settings saved | |
| Bug fixes | Bad texture pack, driver failure, background capture | Launcher stays open; no other window captured | |
| Release | Dry run packages | Unzip, build, play on Windows and Linux | |
