# Adding a feature or fix

This is the working method used for every pull request in [CHANGES.md](CHANGES.md). The general
rules (licensing, formatting, what never to commit) are in
[../../CONTRIBUTING.md](../../CONTRIBUTING.md); this page is the practical side. For how a feature reaches the running game (the function table,
the bootstrap, the input bridge and the present shader) and four worked examples, read
[the How To Bible](../HOW_TO_BIBLE.md#5-how-new-features-get-into-the-game) first.

## 1. Workflow

Every change goes through the same six steps:

1. **Create a new branch** from an up-to-date `main`: `feature/<short-name>` for features,
   `fix/<short-name>` for fixes.
2. **Make the changes**, with the docs that describe them (section 5) and the checks that
   cover them (section 4).
3. **Log the changes in `CHANGELOG.md`**: a line under *Unreleased*.
4. **Log the changes in `PATCH_NOTES.md` only when a new release is being done.** The file is
   that release's notes and nothing else, with `##` sections and no version headings: the
   release's PR rewrites it with what players will notice since the last release (the
   `CHANGELOG.md` lines since then). The same PR rewrites section 1 of
   [the test guide](../TESTING_FEATURES.md) ("This release") with those changes and the tests
   for them. Other PRs leave both alone.
5. **Log new features in `README.md`**: a row in the "What's new" table and the feature's
   section.
6. **Create the PR** with three parts: what changes, the checks that ran (with numbers), and
   what was *not* tested. Keep measured results apart from expectations.

How the work is split and checked:

1. **One small section per pull request.** Split a large request into sections, each with its
   own branch and PR. Open the next one only after the previous one is merged, so each review
   stays small and nothing drifts.
2. **File #1 first.** Build and verify a feature in File #1; port it to File #2 in a later PR.
   Code that reads game memory is guarded with `#if defined(REO_GAME_FILE2)` (or installed only
   in the File #1 block of `recomp/reo_bootstrap.cpp`) until it is ported, and the launcher
   text says "File #1" for it.
3. **Measure before changing.** Reproduce the problem in a runtime check (section 4) and read
   the log or screenshots before writing a fix. Several fixes in this fork turned out different
   from the first guess (the "crash" when mashing buttons was a missing shader; the partner
   "AI flag" was not one).

## 2. Where the code goes

Most features cross the same layers. Follow an existing feature (Auto aim, the HUD, Partner
chatter) through them:

| Layer | Files | What goes there |
| --- | --- | --- |
| Launcher setting | `launcher/Settings.cs` | A property with its default. Validate free-form values (see `ResolvedChatter`) |
| Launcher page | `launcher/desktop/Views/Shell.axaml`, `launcher/desktop/MainWindow*.cs` | The control (named, so checks can find it), a short hint, loading it in an `Initialize…` method and storing it in `SaveSettings` |
| Game environment | `launcher/GameSession.cs`, helpers such as `launcher/ModernCamera.cs` | The `REO_*` variables the game reads at start |
| Live settings | `launcher/LiveSettings.cs`, `runtime/input/modern_settings.h` | The same value as a `key=value` in the in-game panel's text, its panel row, and reading it back when the game exits |
| Game logic | `runtime/input/*.h` | Header-only, game-independent logic (`modern_layout.h`): easy to test without the game |
| Game hooks | `recomp/overrides/*.h`, `*.cpp` | Code that reads guest RAM or replaces a game function, installed from `recomp/reo_bootstrap.cpp` |
| Drawing over the picture | `tools/parallel_gs_backend/present_menu.glsl`, the Linux and Windows presenters | Data in the storage buffer at binding 3 (`modern_settings::overlay_words`), drawn by the final pass |
| Build | `recomp/CMakeLists.txt` | New sources, shaders, files copied next to the game |

### Hooking a game function

Overlay code (the `o2` module and others) is replaced per function:

```cpp
runtime.registerOverlayFunction(0x570000, 0x336f574d, 4, 3, 0x6b7930, speak);
```

The arguments are the overlay base, its magic word, the offset of its id, the id (`o2` is 3), the
entry address and the replacement. The replacement either calls the original
(`o2_006B7930_0x6b7930(ram, ctx, runtime)`) or returns to the caller itself (set the return
value register and `ctx->pc = GPR_U32(ctx, 31)`). Before skipping a function, check that its
callers tolerate it (`reo_partner_chatter.h` explains why a dropped line is not retried).

### Reading guest RAM

`ram` is the PS2's 32 MiB of memory. Mask addresses with `& 0x1fffffff`, check bounds, and copy
multi-byte values with `memcpy` (see `reo::hud::Ram`). The controller thread
(`pad2FeederLoop` in `reo_hw_bridge.cpp`, every 16 ms) is a good place for reads that feed the
HUD or the input layout; gate them on `pad2InPlay` so menus and cutscenes are left alone.

## 3. Finding game data

1. **Search the symbol notes first.** `docs/SYMBOLS_*.md`, `docs/FUNCTION_INDEX.md` and
   `docs/native-gameplay/` name thousands of functions and fields, for example the SPK speech
   system, inventory and character records.
2. **Read the generated code.** Every function in `recomp/config/output*/` carries its MIPS
   disassembly as comments, so a small function (an item name decoder, a predicate) can be read
   directly.
3. **Dump RAM at known moments.** Add a temporary block in the controller loop that writes the
   32 MiB to a file at chosen times, run a runtime check with a pad script that sets up the
   situation (equip a weapon, aim, take damage), and compare dumps in Python. The Pot-Shot
   charge counter and the HUD's virus formula were found this way.
4. **Log every call before filtering.** When hooking, first log each call with the values you
   plan to test, and only then add the condition.
5. **Check against the game's own screens.** Values shown on the status screen (virus percent,
   remaining rounds) confirm a formula.
6. **Mark temporary code** with `// TEMP` and search for it before committing:
   `git grep -n TEMP -- recomp runtime launcher`. Pass-through variables added to
   `GameSession.cs` for research must be removed too.

## 4. Testing

### Fast checks (run all before every push)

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

- New in-game panel rows or layout behaviour need cases in `modern_layout_check.cpp`.
- New launcher settings need cases in `launcher/KeyboardInputTests.cs` (defaults, environment,
  the live-settings text and reading it back).
- `check_reference.py` compares every page's text and the named controls with
  `launcher/desktop/Views/Shell.reference.json`. When you change launcher text, update the
  page's `pageCopy` entry; add new named controls to `requiredControls`.

### Building

```bash
cmake --build build-linux/game --target reo_recomp --parallel 6
```

Keep `--parallel` within free memory: a compile job can use 1 to 1.5 GB. `tools/linux/build.py`
picks the number itself (threads minus 2, fewer when memory is short) and prints it.

```bash
dotnet publish launcher/desktop -c Release -r linux-x64 --self-contained -o build-launcher/linux-x64
```

Publishing rewrites `launcher/desktop/packages.lock.json`; do not commit that change.

The PS2 runtime (`third_party/PS2Recomp` and the `runtime/` files it compiles, such as
`runtime/input/linux_input.cpp`) is a separate build that the game build only links. After
changing those files, rebuild it first:

```bash
cmake --build build-linux/ps2recomp --target ps2_runtime --parallel 6
```

### Runtime checks (the real game, scripted)

```bash
build-launcher/linux-x64/Outbreak.Launcher --runtime-check
```

The check starts the game through the launcher's real game session, follows a scripted route to
gameplay and writes `report.json` to the check folder, `tmp/checks/` in the checkout (ignored by
git), printed as `Check folder: …`; logs are in its `data/sessions/*/stderr.log`. Nothing goes
into `build-linux/`. Every check, from the checkout or any of its worktrees (which use the main
checkout's folder), reuses that folder and plays from the game build's disc copy (a new folder per run used
to copy the 4 GB disc each time), starts with a fresh memory card and settings, keeps only the
last check's logs and screenshots, and runs alone. A worktree's build uses its main
checkout's disc copy (`build-linux/imports/`), so a worktree adds no copy either. Variables:

| Variable | Effect |
| --- | --- |
| `REO_CHECK_CAMERA=third\|first` | Play with the modern camera and check its motion |
| `REO_CAMERA_PROFILE=1` | Print `[CAMERA-PROFILE]` every 600 frames: the modern camera hook's host time in ms (evaluation, third-person override, room-geometry segment tests, replay, outputs) |
| `REO_CHECK_PLAY_SECONDS=10..120` | How long to keep playing (also with the fixed camera) |
| `REO_CHECK_FPS=60` | Frame rate |
| `REO_GPU_SHOT_EVERY_SECONDS=1` | Screenshots to `tmp/checks/data/play/file1/gpu-shot-NN.bmp` (NN is about the second); shots taken before PR #33 have red and blue swapped |
| `REO_GPU_SHOT_BURST=39.0:120` | Instead: 120 consecutive frames (at most 120) from 39 s after the game starts, to `gpu-burst-NNN.bmp`, for frame-to-frame motion |
| `REO_TEST_CHARACTER=0-7`, `REO_ACTOR_LOG=1` | Play that character; log the player's action bytes when they change |
| `REO_ACTOR_DUMP=39.5:46` | Write the player's whole character record (0x10E0 bytes, after a double time) each poll in that window to `data/play/file1/actor-dump.bin` |
| `REO_CONTROL_LAYOUT=modern\|hybrid` | Control layout. The camera decides it: Modern plays with `REO_CHECK_CAMERA`; with the fixed camera `hybrid` plays Hybrid and `modern` plays Original |
| `REO_PAD_SCRIPT="31.0:START:0.3,32.2:DOWN:0.2"` | Press buttons: `seconds:BUTTON:hold seconds`, comma separated; `LUP`/`LDOWN`/`LLEFT`/`LRIGHT` push the left stick fully, `RUP`/`RDOWN`/`RLEFT`/`RRIGHT` the right stick half way |
| `REO_PAD_SCRIPT_AS_CONTROLLER=1` | Send the script through the control layout as a controller |
| `REO_CHECK_CONTROLLERS=1` | Let controllers plugged into the machine reach the game (ignored by default) |
| `REO_CHECK_FPS_COUNTER=1` | Show the FPS counter and its frame-time graph (`[PERFORMANCE-OVERLAY]` lines in the log); with `REO_PERFORMANCE_DIAG=1` its readings every 120 presents (`fps=` counts new pictures: about 30 at the 30 FPS cap) |
| `REO_CHECK_PAUSE_ON_FOCUS_LOSS=1` | Game options > Pause when the window loses focus (`[FOCUS-PAUSE]` lines in the log) |
| `REO_CHECK_HUD=1`, `REO_CHECK_CHATTER=normal\|less\|off` | Turn on the HUD or set partner chatter |
| `REO_CHECK_OVERLAY=scanlines\|crt\|curved-crt\|lcd`, `REO_CHECK_OVERLAY_STRENGTH=10..100` | Screen overlay (Graphics > Picture) |
| `REO_CHECK_CONTRAST=50..150`, `REO_CHECK_SATURATION=0..200` | Contrast and saturation in percent |
| `REO_CHECK_QUIT_GAME=1` | Instead of gameplay: choose QUIT GAME on the main menu; passes when the game closes by itself with exit code 0 |

Useful scripts (File #1, gameplay starts at about 24.5 s; with `REO_GPU_SHOT_EVERY_SECONDS`
it starts about 20 s later, at about 44.6 s: check the first `[TEST-ROOM-SOAK] t=` line):

- Equip Kevin's .45 Auto (Original layout):
  `31.0:START:0.3,32.2:DOWN:0.2,33.0:DOWN:0.2,34.0:CROSS:0.15,35.0:CROSS:0.15,36.2:START:0.2`.
  With the Modern layout as a controller, use `TRIANGLE` for the first `START`.
- Open the in-game panel: `31.0:SELECT:0.2,33.0:R1:0.2`.
- Photo mode (with `REO_CHECK_CAMERA=third`, `REO_PAD_SCRIPT_AS_CONTROLLER=1` and
  `REO_GPU_SHOT_EVERY_SECONDS=1`, so gameplay starts at about 44.6 s): `49.0:SELECT:0.2,50.5:R1:0.15,51.5:UP:0.15,52.5:CROSS:0.15,`
  `53.5:RRIGHT:0.6,54.8:LUP:0.5,56.0:CROSS:0.15,58.0:CIRCLE:0.15,59.0:CIRCLE:0.15` opens PAUSE,
  the panel, goes up to Photo mode, turns, moves, takes a photo and goes back. Look for
  `[PHOTO-MODE] started`, `saved photo-...png` and `left` in the log, the PNG in
  `data/photos`, and the screenshots.
- Stress input: generate a long random script (several buttons at once every 40 to 100 ms)
  and check the game is still running at the end.

The test route presses buttons by itself when no input is given; stray aims and shots in the log
can come from it.
Controllers plugged into the machine are ignored during a check (the launcher passes
`REO_LINUX_INPUT_DEVICE=keyboard`; Windows checks select the keyboard), because a held button or a
drifting stick stops the route at the title screen (`input retry limit` in the log, state
`020202`). Set `REO_CHECK_CONTROLLERS=1` to play a check with a controller.

### Recording a played session

Developer > Record frame timing writes `frames.csv` (presenter), `updates.csv` (each game update:
logic start, DMA wait, flip) and `input.csv` (each controller change: when the window thread saw
it and when the pad feeder passed it on) to the session folder when the game closes. Then:

```bash
python3 tools/play_timing/report.py ~/.local/share/OutbreakEnhanced/sessions/<session>
```

It prints and saves (`play-timing.txt`, `play-timing.json`) frame rate, 1% and 0.1% lows, frame
time, pacing (late frames, 60/30 switches, time held at 30), render latency, input latency with
its stages, stalls and a per-minute table. Note roughly when you opened menus or reached busy
rooms, to match the minutes. To drive keys in a runtime check, send them to the game's window
only: `xdotool keydown --window <id> d` (`xdotool search --pid <pid>` gives the id).

Frame pacing at 60 fps: `[GAME-RATE-STATS]` lines in `stderr.log` give, per 300 updates, the
average update and DMA wait, how many updates took one or two vblanks, and `held-30`/`holds` for
the 30 Hz hold (`docs/native-gameplay/FRAME_DECOUPLING.md`).

### Launcher build check

```bash
REO_CHECK_ISO_FILE1=/path/to/file1.iso REO_CHECK_REBUILD=1 build-launcher/linux-x64/Outbreak.Launcher --headless-check build-linux/my-headless
```

It visits every launcher page, presses **Build game** and **Rebuild game**, and waits for "Ready
to play". Run it when the build, CMake or shaders change.

## 5. What to update with each change

- **Player-facing doc** for the feature ([../CONTROL_LAYOUT.md](../CONTROL_LAYOUT.md),
  [../MODERN_CAMERA.md](../MODERN_CAMERA.md), [../LINUX.md](../LINUX.md)).
- **README** for a new feature: the "What's new" table and the feature's section (step 5).
- **CHANGELOG.md**: a line under *Unreleased* (step 3).
- **PATCH_NOTES.md** only in a release's PR (step 4): rewritten as that release's notes.
- **[CHANGES.md](CHANGES.md)**: a section for the PR (why, how, checked).
- **[The How To Bible](../HOW_TO_BIBLE.md)** when the change alters how the system works
  (a new route into the game, a build or release step), and the [docs index](../README.md) for
  a new document. Delete a document once it no longer describes the code.
- **Launcher hints** next to the controls, and `Shell.reference.json`; the page list in
  [launcher/README.md](../../launcher/README.md) for a new page or section.
- **[The test guide](../TESTING_FEATURES.md)**: a section of its own for each feature and each fix,
  named with the PR (a fix goes in section 13, with a row in its table; a change to an existing
  feature gets its own section too), with steps, expected results and the automated checks that
  cover it, and its row in the checklist.

Write about the player's character as "the character", never "he" or "she": it can be any of
the cast.

## 6. Never commit

- The `third_party/PS2Recomp` submodule pointer when it only carries local changes.
- Generated game code, discs, BIOS files, RAM dumps, saves or screenshots of copyrighted
  material beyond what the docs already hold.
- `launcher/desktop/packages.lock.json` changes from a local publish.
- Temporary research code (section 3).
