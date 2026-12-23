# How to test every feature

This guide tests every feature RE: Outbreak Enhanced adds (PR #1 to PR #28, see
[development/CHANGES.md](development/CHANGES.md)), by hand and, where one exists, with an
automated check. Use it before a release, after a large merge, or to confirm a bug is fixed.
Each feature lists where it is, the steps, what you should see, and the check that covers it.

Features marked **File #1** exist only in File #1. The launcher offers File #1 only for now
(File #2 is shown as not available, PR #26), so test everything with File #1 unless a step says
otherwise.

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
  cmake --build build-linux/game --target reo_recomp --parallel 16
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
gameplay and write `report.json` (`"passed": true` is a pass); logs are in
`data/sessions/*/stderr.log` under the check's folder:

```bash
SDL_GAMECONTROLLER_IGNORE_DEVICES=0x045e/0x0b00 build-launcher/linux-x64/Outbreak.Launcher --runtime-check build-linux/check-name
```

- Use a new folder name for each run.
- `SDL_GAMECONTROLLER_IGNORE_DEVICES` hides a plugged-in controller, which can otherwise stop the
  route at the title screen (`input retry limit` in the log). `0x045e/0x0b00` is an Xbox Elite
  2; find yours in `/proc/bus/input/devices`.
- Add `REO_GPU_SHOT_EVERY_SECONDS=1` for a screenshot each second
  (`data/play/file1/gpu-shot-NN.bmp`).
- Every variable is listed in
  [development/ADDING_CHANGES.md](development/ADDING_CHANGES.md#runtime-checks-the-real-game-scripted).
  Gameplay starts about 24.5 s after the game starts; pad script times count from the game's start.

## 1. 15-minute smoke test

Run this first; if any step fails, stop and look at that feature's section.

1. Open the launcher: the **Play** page shows the File #1 case; File #2 says "Not available yet".
2. **Controls:** Control layout **Modern**, Camera mode **Third person**.
3. **Graphics:** Screen overlay **CRT**, **FPS counter** on. Press **Play File #1**.
4. The main menu has six rows, the last **QUIT GAME**. Start a single-player scenario.
5. Move, look around, aim with LT (crosshair in the middle), fire with RT.
6. Press Back for PAUSE: a **MODERN SETTINGS** row is there. Open it, switch the camera to
   **First person**, close it and play on.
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

### RecompLauncher setup step (PR #25)

- **Steps** (Linux):

  ```bash
  RECOMPLAUNCHER_DATA=/tmp/rl-test build-launcher/linux-x64/Outbreak.Launcher --prepare --game=/no/such.iso; echo "exit $?"
  ```

  then the same with your real ISO.
- **Expect:**
  - With a missing or non-ISO file it prints `wrong-input game …` and exits 2.
  - With your ISO it prints `progress` lines and builds the game, then writes
    `/tmp/rl-test/recomplauncher-ready.json`.
  - A second run with the same disc finishes at once.
- To install through RecompLauncher itself, follow [RECOMPLAUNCHER.md](RECOMPLAUNCHER.md).

### Patch notes and updates (PR #17, PR #21)

- **Steps:**
  1. Press **Patch notes**.
  2. With an older release installed, press **Check for updates**, then **Install**.
- **Expect:**
  - Patch notes shows the newest version's section from `PATCH_NOTES.md` first.
  - The update offer names this project's newest release for your system. Install replaces the
    launcher in place on Windows and Linux and restarts it.
  - A failed install rolls back and leaves the old launcher working.
- **Automated:** cross-tests (Linux update checks), `--update-worker-check`.

### File #2 shown as not available (PR #26)

- **Steps:** look at the File #2 case on **Play**; run `Outbreak.Launcher --play file2`.
- **Expect:** the case is dimmed with "Not available yet". `--play file2` explains that the 2.0
  changes are still being ported.

### Own data folder (Enhanced edition, Linux)

- **Steps:**
  1. Back up `~/.local/share/OutbreakRecomp`.
  2. With that folder present and no `OutbreakEnhanced`, start the launcher.
- **Expect:**
  - The folder is renamed to `OutbreakEnhanced` once, keeping settings, saves, imported discs and
    tools.
  - The game asks to be compiled again (a build cannot move).
  - A second start changes nothing.
- **Automated:** cross-tests (`DataFolderMoveTests`).

### Removing a texture pack (PR #13)

- **Steps:** **Texture packs**, select a pack, **Remove** (and on another pack **Delete**).
- **Expect:** the launcher stays open. On Linux and macOS the pack goes to the system Trash.

### Sharper case artwork (PR #21)

- **Steps:** open **Play** on a 1440p or 4K screen.
- **Expect:** the 3D cases have smooth edges and sharp covers.

## 3. Controls

### Modern layout (PR #7, PR #12; File #1)

**Setup:** **Controls > Control layout: Modern**, **Camera mode: Third person**; start a scenario as
Kevin.

| Input | Expect |
| --- | --- |
| Left stick / click L3 | The character moves and the camera follows / sprint (toggle or hold, per **Sprint (L3)**) |
| Right stick, R3 | The camera looks around; tap R3: camera behind the character |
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

### Hybrid layout (PR #27; File #1)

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
- **Automated:** `modern_layout_check`; a runtime check with `REO_CONTROL_LAYOUT=hybrid` and a
  `REO_PAD_SCRIPT` of D-pad presses (`RIGHT`, `UP`, `LEFT`, `DOWN`) with `REO_ACTOR_LOG=1`. The
  log shows the walk direction (yaw) not turning.

### Original layout with the Fixed camera (PR #10)

- **Steps:** **Control layout: Modern**, **Camera mode: Fixed**, then play.
- **Expect:** the game plays with the original tank controls. The launcher hint says the Fixed
  camera uses Original (or Hybrid). Your Modern choice is kept for the other cameras.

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
  SDL_GAMECONTROLLER_IGNORE_DEVICES=0x045e/0x0b00 REO_CHECK_CAMERA=third REO_CHECK_PLAY_SECONDS=30 build-launcher/linux-x64/Outbreak.Launcher --runtime-check build-linux/check-third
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

- **Expect:** in Third and First person, a crosshair in the screen's centre while aiming. None
  with the Fixed camera.

### Auto aim and Quick shot (PR #8, PR #9)

- **Steps:** **Game options > Aiming > Auto aim** on. Near a zombie, hold LT, press LB; then
  release and press RT alone.
- **Expect:**
  - LT glides the camera onto the enemy the game targets, and LB switches to the next enemy.
  - RT alone raises the weapon and fires as soon as it is ready.
- **Automated:** `REO_TEST_ENEMIES` puts zombies in the test room.

### Steady aim, gun on the crosshair, pitch limits (PR #23; File #1)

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

## 5. In-game settings

### MODERN SETTINGS on the PAUSE screen (PR #24; File #1)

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
  - With the Fixed camera only the rows that apply show, ending with "Fixed camera uses
    Original".
  - After the game exits the launcher shows the changed values.
- **Automated:** a runtime check with `REO_PAD_SCRIPT="31.0:SELECT:0.2,33.0:R1:0.2"` and
  `REO_GPU_SHOT_EVERY_SECONDS=1`; `modern_layout_check` covers the rows, labels and the font's
  letter budget.

### Live camera switch (PR #9)

- **Steps:** on the page, change Camera between Fixed, Third and First person.
- **Expect:** the camera changes as soon as you return to play.

## 6. HUD, partners and game options

### HUD (PR #9, PR #10; File #1, experimental)

- **Steps:** **Game options > HUD**: turn on Virus gauge always on, Health and Weapon and ammo, one
  at a time. Take damage, reload, open the status screen.
- **Expect:**
  - Lower right: the virus percentage, a health ring coloured by condition (green Fine, orange
    Caution, red Danger), and the weapon with loaded rounds in the ring and carried rounds beside
    it.
  - Hidden in menus, the status screen and cutscenes. The HUD follows the character you play.
- **Automated:** `REO_CHECK_HUD=1` with screenshots.

### Partner chatter (PR #9; File #1)

- **Steps:** **Game options > Partners > Partner chatter**: Less, then Off; play a few minutes with
  AI partners.
- **Expect:**
  - Less: at most one ad-lib from each partner every 20 seconds. Off: none.
  - Your own lines, scripted dialogue and online players are unchanged.
- **Automated:** `REO_CHECK_CHATTER=less` / `off`.

### Start at the main menu (PR #4)

- **Steps:** turn **Game options > Start at the main menu** on, then press **Play File #1**.
- **Expect:** the game opens at the main menu with no logos, intro or title. Off plays them all.

## 7. Graphics

### HD texture packs (PR #11; File #1)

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
  - Sharpening up;
  - PS2 dithering off.
- **Expect:** a sharper picture at 1440p/4K and no dither pattern on gradients. The preview shows
  each change.
- **Automated:** `REO_CHECK_RESOLUTION=4`.

### Picture options and screen overlays (PR #15)

- **Steps:**
  1. **Graphics > Picture**: move Contrast and Saturation and watch the preview.
  2. Choose each Screen overlay (Scanlines, CRT, Curved CRT, LCD grid) and move Overlay strength.
  3. Press Reset.
  4. Play with each overlay in Third person, with **FPS counter** on.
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
  SDL_GAMECONTROLLER_IGNORE_DEVICES=0x045e/0x0b00 REO_CHECK_CAMERA=third REO_CHECK_OVERLAY=curved-crt REO_CHECK_OVERLAY_STRENGTH=70 REO_CHECK_CONTRAST=120 REO_CHECK_SATURATION=150 REO_GPU_SHOT_EVERY_SECONDS=1 build-launcher/linux-x64/Outbreak.Launcher --runtime-check build-linux/check-overlay-curved
  ```

  Cross-tests check the settings, their limits and the preview.

## 8. Main menu: QUIT GAME

### QUIT GAME (PR #15; File #1)

- **Steps:** reach the main menu; press down to the last row and press A.
- **Expect:**
  - Six rows, the last **QUIT GAME** in the menu's own lettering, dim until selected.
  - A closes the game window (exit code 0), as closing the window does.
  - The log has `[QUIT-GAME] quit chosen`.
- **Automated:**

  ```bash
  SDL_GAMECONTROLLER_IGNORE_DEVICES=0x045e/0x0b00 REO_CHECK_QUIT_GAME=1 REO_GPU_SHOT_EVERY_SECONDS=1 build-launcher/linux-x64/Outbreak.Launcher --runtime-check build-linux/check-quit-game
  ```

  It passes when the game closes by itself within 30 s with exit code 0. `report.json` shows
  `"quitGame": true`.

## 9. Performance and diagnostics

### Steady 30 in busy scenes at 60 fps (PR #14; File #1)

- **Steps:** **Graphics > FPS cap 60**, **FPS counter** on. Play a busy room, open and close the
  item menu.
- **Expect:**
  - Busy moments hold a steady 30 for a few seconds instead of juddering between 60 and 30.
  - The item menu runs a steady 30 and returns to 60 when closed.
  - `[GAME-RATE-STATS]` lines in `stderr.log` show `held-30` and `holds`.
- **Automated:** `game_rate_check` (fast checks); a runtime check with `REO_CHECK_FPS=60`.

### Record a played session (PR #14)

- **Steps:** **Developer > Frame timing** on; play 10 minutes or more and close the game. Then:

  ```bash
  python3 tools/play_timing/report.py ~/.local/share/OutbreakEnhanced/sessions/<session>
  ```

- **Expect:** the report gives frame rate, 1% and 0.1% lows, frame time, pacing (late frames, time
  held at 30), render latency, input latency with stages, and a per-minute table.
- Memory should level off over the session; a rising line means a leak.

### Input a frame sooner (PR #14; Linux)

- **Expect:** in a recorded session, average input latency in light gameplay is about 32 ms (it was
  48 ms before PR #14).

### Third and first person below 30 FPS (known issue)

- **Status:** known and not fixed yet; it gets its own investigation.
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

  ```bash
  python3 -B -m unittest discover -s network/server/tests -v
  ```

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
| Launcher | RecompLauncher `--prepare` | `wrong-input` and exit 2 without a disc | |
| Launcher | Patch notes, updates | Newest notes; update installs and restarts | |
| Launcher | File #2 not available | Case dimmed; `--play file2` explains | |
| Launcher | Data folder move (Linux) | `OutbreakRecomp` becomes `OutbreakEnhanced` once | |
| Launcher | Texture pack remove | Launcher stays open; pack in Trash | |
| Controls | Modern layout | Every row of the table works | |
| Controls | Hybrid layout | D-pad walks by screen direction; keeps through cuts | |
| Controls | Fixed camera uses Original | Tank controls with Modern chosen | |
| Controls | Button map | Guide and tooltips follow the layout | |
| Controls | Keyboard, mouse, rumble | Together; mouse captured; pad rumbles | |
| Camera | Modes and settings | Each mode; sliders change the view; walls | |
| Camera | Crosshair | Centre in Third/First; none in Fixed | |
| Aiming | Auto aim, Quick shot | LT turns to enemy, LB switches; RT alone fires | |
| Aiming | Steady aim, pitch limits | No hop; gun on crosshair; stops at ±40° | |
| Aiming | Pot-Shot on RB only | LT never charges it | |
| In game | MODERN SETTINGS on PAUSE | Row, page, scroll, change, B back, RB | |
| In game | HUD | Gauge, ring, ammo; hidden in menus | |
| In game | Partner chatter | Less / Off | |
| In game | Start at the main menu | Skips logos and title | |
| Graphics | Texture packs | Preview and in game | |
| Graphics | 4×, scaling, sharpening, dithering | Each changes the picture | |
| Graphics | Picture options and overlays | Each overlay; crosshair sharp; Reset | |
| Menu | QUIT GAME | Sixth row closes the game | |
| Performance | 60 fps hold | Item menu steady 30, back to 60 | |
| Performance | Session recording | `report.py` prints the report | |
| Online | Host / join | No teleporting; skip votes shown | |
| Quality of life | Skip intro, memory card, character select | Each as described | |
| Release | Dry run packages | Unzip, build, play on Windows and Linux | |
