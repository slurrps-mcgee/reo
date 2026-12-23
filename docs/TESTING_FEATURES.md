# How to test every feature

This guide tests every feature RE: Outbreak Enhanced adds (PR #1 to PR #31, see
[development/CHANGES.md](development/CHANGES.md)), by hand and, where one exists, with an
automated check. Use it before a release, after a large merge, or to confirm a bug is fixed.
Each feature lists where it is, the steps, what you should see, and the check that covers it.

The launcher offers File #1 only for now (File #2 is shown as not available, PR #26), so test
everything with File #1 unless a step says otherwise.

## Contents

- [0. Before you start](#0-before-you-start)
- [1. 15-minute smoke test](#1-15-minute-smoke-test)
- [2. Install and launcher](#2-install-and-launcher)
- [3. Controls](#3-controls)
- [4. Camera and aiming](#4-camera-and-aiming)
- [5. In-game settings](#5-in-game-settings)
- [6. HUD, partners and game options](#6-hud-partners-and-game-options)
- [7. Graphics](#7-graphics)
- [8. Main menu: QUIT GAME](#8-main-menu-quit-game)
- [9. Performance and diagnostics](#9-performance-and-diagnostics)
- [10. Online and quality of life](#10-online-and-quality-of-life)
- [11. Releases and CI (maintainers)](#11-releases-and-ci-maintainers)
- [12. Checklist](#12-checklist)

## 0. Before you start

**You need:**

- your own File #1 disc image (NTSC-U v2.00, `SLUS_207.65`), a controller (Xbox layout is
  used below) and a keyboard and mouse;
- Windows 10/11 x64 or Linux x86-64 with a Vulkan GPU;
- for online tests, a second computer or a friend.

**Get a build:**

- *Release zip:* unzip it, open the launcher, choose the ISO and press **Build game** (see
  [../REQUIREMENTS.md](../REQUIREMENTS.md)).
- *From a checkout (Linux):*

  ```bash
  cmake --build build-linux/game --target reo_recomp --parallel 6
  ```

  ```bash
  dotnet publish launcher/desktop -c Release -r linux-x64 --self-contained -o build-launcher/linux-x64
  ```

**Keep your settings safe.** Tests change settings. Copy `settings.json` from the data folder
first (`~/.local/share/OutbreakEnhanced` on Linux, `data` beside the launcher on Windows) and put
it back afterwards.

**Fast checks** (no disc needed, a few minutes; run them all on any branch):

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

**Runtime checks** start the real game through the launcher, follow a scripted route into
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

## 1. 15-minute smoke test

Run this first; if any step fails, stop and look at that feature's section.

1. Open the launcher: the **Play** page shows the File #1 case; File #2 says "Not available yet".
2. **Controls:** Control layout **Modern**, Camera mode **Third person**.
3. **Graphics:** Screen overlay **CRT**, **More options > FPS counter** on. Press **Play File #1**.
4. The main menu has six rows, the last **QUIT GAME**. Start a single-player scenario.
5. Move, look around (crosshair in the middle, frame-time graph in the upper right), aim with LT,
   fire with RT.
6. Press Back for PAUSE: a **MODERN SETTINGS** row is there. Open it, switch the camera to
   **First person**, then open **Photo mode**, press A to save a photo and B to go back. Play on.
7. Return to the main menu and choose **QUIT GAME**: the game closes.
8. In the launcher, Controls shows First person (the in-game change was kept). Set the overlay
   back to **None**.

## 2. Install and launcher

### Setup guide (PR #25)

- **Steps:** start a launcher with no disc chosen (a fresh data folder). Close the guide. Press
  **?** beside Patch notes.
- **Expect:** the guide opens by itself the first time only. **?** opens it again. Its steps name
  the Play page's real buttons (**Choose ISO**, **Build game**, **Play File #1**).
- **Automated:** launcher build check (below), cross-tests.

### Build the game from your disc (PR #18)

- **Steps:** on **Play**, press **Choose ISO**, then **Build game**. Afterwards, **Game files >
  Rebuild game**.
- **Expect:** progress, then "Ready to play". A wrong file is refused with a reason. Rebuild
  compiles again and ends ready.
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
  2. With an older release installed, press **Check for updates**, then **Install**.
- **Expect:**
  - Patch notes shows the launcher's version (for example `v2.0.0-alpha.2`, or `v2.0.0-dev` in a
    checkout) as its heading, then the whole of `PATCH_NOTES.md`. **Older versions** opens the
    Releases page in the browser.
  - The update offer names this project's newest release for your system. Install replaces the
    launcher in place on Windows and Linux and restarts it.
  - A failed install rolls back and leaves the old launcher working.
- **Automated:** cross-tests (Linux update checks; `PatchNotesTests`: the version heading and no
  version headings in the shipped notes), the headless launcher check (the window, its heading,
  Older versions, and the same text as the `PATCH_NOTES.md` beside the launcher; run on the
  extracted Windows, Linux and AppImage packages by Prepare release) and the release tests
  (whole-file notes, repeated notes refused, both platform packages take this release's notes).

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
  Windows).

### Sharper case artwork (PR #21)

- **Steps:** open **Play** on a 1440p or 4K screen.
- **Expect:** the 3D cases have smooth edges and sharp covers.

## 3. Controls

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
  mouse. Turn **Rumble** on and take a hit.
- **Expect:**
  - Both inputs work together. The mouse moves the camera and is captured by the window.
  - Newer pads (for example the Elite Series 2) are recognised, and they rumble.
- **Automated:** `keyboard_input_check` (fast checks).

## 4. Camera and aiming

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

- **Steps:** change Distance, Height, Shoulder offset, Field of view and Aiming field of view.
  Then walk with your back to a wall.
- **Expect:**
  - Each slider changes the view on the next launch (or at once from MODERN SETTINGS).
  - The camera moves in front of walls instead of through them.
- **Automated:** `REO_CHECK_CAMERA=third REO_CHECK_CAMERA_DISTANCE=260` (walls block it more).

### Crosshair (PR #6)

- **Steps:** play in Third and First person with **Show crosshair** on, then with the Fixed camera.
- **Expect:** a crosshair at the exact centre of the screen in Third and First person, whether or
  not you aim. None with the Fixed camera, or with **Show crosshair** off.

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

## 5. In-game settings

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

## 6. HUD, partners and game options

### HUD (PR #9, PR #10; experimental)

- **Steps:** **Game options > HUD**: turn on Virus gauge always on, Health and Weapon and ammo, one
  at a time. Take damage, reload, open the status screen.
- **Expect:**
  - Lower right: the virus percentage, a health ring coloured by condition (green Fine, orange
    Caution, red Danger), and the weapon with loaded rounds in the ring and carried rounds beside
    it.
  - Hidden in menus, the status screen and cutscenes. The HUD follows the character you play.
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

## 7. Graphics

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

## 8. Main menu: QUIT GAME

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

## 9. Performance and diagnostics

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

### Record a played session (PR #14)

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

### Third and first person below 30 FPS (known issue)

- **Status:** known and not fixed yet; it gets its own investigation (the review sheet's High
  frame-rate item). Measured for PR #33 with `REO_CHECK_FPS=60`: Third person ran 49 updates a
  second against 55 with the Fixed camera, with twice the 30 Hz holds; the camera hook itself
  takes 0.2 ms a frame (`REO_CAMERA_PROFILE=1`), so the time goes to drawing the wider view
  (VIF1/VU1), at 1× resolution too.
- **Steps:** record a 10-minute session in Third person with a texture pack and run `report.py`.
- **Note:** the minutes with the lowest 1% lows, to compare against later fixes.

## 10. Online and quality of life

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

## 11. Releases and CI (maintainers)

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

## 12. Checklist

Copy this table into a test report and fill in the last column.

| Area | Feature | Quick check | Pass? |
| --- | --- | --- | --- |
| Launcher | Setup guide | Opens on first start; **?** opens it | |
| Launcher | Build / Rebuild game | "Ready to play" after each | |
| Launcher | Build jobs and check folders | Jobs fit free memory; checks use `tmp/checks/` (ignored by git), nothing in `build-linux/` | |
| Launcher | RecompLauncher `--prepare` | `wrong-input` and exit 2 without a disc | |
| Launcher | Patch notes, updates | This version's notes, Older versions; update installs and restarts | |
| Launcher | File #2 not available | Case dimmed; `--play file2` explains | |
| Launcher | Data folder copy (Linux) | `OutbreakRecomp` copied once to `OutbreakEnhanced` and kept | |
| Launcher | Controller navigation | D-pad, A, B, LB and RB reach everything | |
| Launcher | Texture pack remove | Launcher stays open; pack in Trash | |
| Controls | Modern layout | Every row of the table works | |
| Controls | Hybrid layout | D-pad walks by screen direction; keeps through cuts | |
| Controls | Camera decides the layout | Third/First: Modern only; Fixed: Original or Hybrid, kept | |
| Controls | Button map | Guide and tooltips follow the layout | |
| Controls | Keyboard, mouse, rumble | Together; mouse captured; pad rumbles | |
| Camera | Modes and settings | Each mode; sliders change the view; walls | |
| Camera | Crosshair | Centre in Third/First; none in Fixed | |
| Aiming | Auto aim, Quick shot | LT turns to enemy, LB switches; RT alone fires | |
| Aiming | Steady aim, pitch limits | No hop; gun on crosshair; stops at ±40° | |
| Aiming | Pot-Shot on RB only | LT never charges it | |
| In game | MODERN SETTINGS on PAUSE | Row, page, scroll, change, B back, RB | |
| In game | Photo mode | Free camera; PNG saved in true colours (skin not blue); B goes back | |
| In game | Pause on focus loss | PAUSE opens in single play only | |
| In game | HUD | Gauge, ring, ammo; hidden in menus | |
| In game | Partner chatter | Less / Off | |
| In game | Start at the main menu | Skips logos and title | |
| Graphics | Texture packs | Preview and in game | |
| Graphics | 4×, scaling, sharpening, dithering | Each changes the picture | |
| Graphics | Picture options and overlays | Each overlay; crosshair sharp; Reset | |
| Menu | QUIT GAME | Sixth row closes the game | |
| Performance | 60 fps hold | Busy rooms a steady 30, back to 60; item menu at 60 (1×) | |
| Performance | FPS counter and graph | Number and coloured bars, upper right; 30 cap reads 30 | |
| Performance | Session recording | `report.py` prints the report; render latency p50 about 16.5 ms at 60 fps | |
| Performance | Windows controller read (PR #33) | Presses respond, no misses, latency not worse | |
| Online | Host / join | No teleporting; skip votes shown | |
| Quality of life | Skip intro, memory card, character select | Each as described | |
| Release | Dry run packages | Unzip, build, play on Windows and Linux | |
