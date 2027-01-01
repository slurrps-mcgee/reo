# Changes in this fork

Each section is one pull request on
[slurrps-mcgee/reo](https://github.com/slurrps-mcgee/reo/pulls), in the order they were merged.
Every section says what changed, why, how it was built, and how it was checked, so a later change
can find where a feature lives and what it relies on. File #1 is the North American v2.00 disc
(NTSC-U); File #2 follows later unless a section says otherwise.

## PR #1: camera mode selector, igorgum's online improvements, manual releases, Linux build

**Why:** start the fork from upstream `develop` (which had the modern camera) plus igorgum's
online work, and make the game playable on Linux.

**How:**
- Merged upstream `develop` after fast-forwarding `igorgum/main`. For the two conflicting files
  (`network/native/native_netcode.cpp`, `network/server/native/protocol.py`) we took develop's
  reviewed version; `launcher/Settings.cs` kept both `GameRate60` and `SoftwareRendering`.
- **Camera mode** (Controls > Camera) is one box: Fixed, Third person, First person. It replaces a
  switch and a view box. The old `Enabled` and `View` settings are still read and written, so
  saved settings keep their choice; `Mode` is computed and not saved.
- **Manual releases**: *Prepare release* can publish from **Run workflow** with *publish*
  ticked. It creates the version tag and never moves an existing one. Game build kits can come
  from another repository's release (`inputs_repository`). See [../CI.md](../CI.md).
- **Linux build of File #1**: `tools/linux/build.py` follows the macOS developer build (same pins,
  patches, local code generation) with clang, raylib/GLFW pinned to X11 and the existing Vulkan
  Xlib presenter. Runtime patch `0138` passes the presenter the X11 window.
  `runtime/input/linux_input.cpp` reads the keyboard and pads with the launcher's bindings. The
  launcher offers **Build game** once a verified ISO is chosen.
- Fixes found while porting: the CD worker's mutex and condition variable are never destroyed
  (glibc blocked in `pthread_cond_destroy` at exit, so the game never quit), `network/native`
  sources leave unity batches (duplicate file-local names), and the Linux/macOS presenters
  match the current SMAA and push-constant layout.

**Checked:** cross-tests, keyboard check, reference check, headless check with a real ISO (Build
game end to end), runtime check reaching gameplay on Fedora 44 with an RX 7900 XT.

## PR #2: Windows CI reads launcher reference files as UTF-8

**Why:** the Windows launcher job failed at `check_reference.py` with "page copy changed:
PageGraphics" while Linux and macOS passed.

**How:** the Graphics page text contains `×` and `…`. `Path.read_text()` uses the locale encoding,
which is cp1252 on Windows, so the expected text decoded wrongly. Both reads now pass
`encoding='utf-8'`.

**Checked:** reproduced the failure by forcing cp1252, then passed with cp1252 and UTF-8.

## PR #3: Linux SDL controllers, camera in the game build, mouse look, Rebuild game

**Why:** on Linux the controller did nothing, third and first person did not work, and there was
no way to rebuild after an update.

**How:**
- GLFW had no mapping for newer Xbox Elite Series 2 firmware, so every input read zero. Pads now
  go through SDL2's controller database, the same one the launcher uses, with rumble. The
  keyboard and controllers always work together (`REO_LINUX_INPUT_DEVICE=auto`).
- The Linux build never compiled the camera. `build.py` builds `game/native`'s scenario, world
  and actor libraries, and `recomp/CMakeLists.txt` adds the room camera, analog control and input
  adapters when `REO_LINUX_NATIVE_DIR` is set (Linux only).
- Patch `0138` forwards mouse look (click to capture, **C** to free, focus loss releases).
- **Rebuild game** in Game files reruns the build. When the runtime patch series changes after a
  pull, `build.py` undoes the old series and applies the new one.
- New opt-in checks: `REO_CHECK_CAMERA=third|first` (runtime check) and `REO_CHECK_REBUILD=1`
  (headless check).

**Checked:** both camera runtime checks with an Elite 2 connected, Build plus Rebuild game.
Rumble and mouse look need a person and were not automated.

## PR #4: Game options page

**Why:** **Start at the main menu** sat on the Launcher page and was easy to miss.

**How:** new page `PageGameOptions` below Audio (`Shell.axaml`, `MainWindow.Navigation.cs`). It
is a game page, disabled until a game is installed. The `SkipIntro` switch moved there unchanged
and now defaults to off, so new installs see the logos, intro and title; saved settings keep
their value. The UI reference (`Shell.reference.json`) gained the page: 13 pages.

**Checked:** headless check visits the page and verifies `REO_SKIP_INTRO` follows the switch.

## PR #5: smooth aiming, walls and first person

**Why:** the modern camera felt janky.

**How:** measured first with a new per-update camera trace (`REO_CAMERA_TPS_LOG=frames`) in the
runtime check. Walking was already smooth; three cuts caused the jank, each replaced by a glide
in `room_camera_adapter.cpp`:

| Cause | Before | After | Tuning key |
| --- | --- | --- | --- |
| Aim on or off | eye cut about 80 units in one frame | walking and aiming rigs blend | `aim_blend` |
| Wall behind the camera | pushed in, then jumped back | moves in at once, glides back out | `wall_return` |
| First person | followed the animated head, up to 11 units of shake | follows a smoothed head | `head_smoothing` |

Glides run from the game's frame step, so 30 and 60 FPS look the same.

**Checked:** runtime checks measure the largest outward camera step per frame and fail at 40
units.

## PR #6: third-person crosshair, first-person aim view

**Why:** playtest: the crosshair should always show, and in first person the gun should follow
the view.

**How:** the crosshair shows whenever the modern camera is on. In first-person aiming, the view
controls the aim (the game's auto-aim turn is replaced every frame) and the eye glides up and back
(`fp_aim_up`, `fp_aim_back`). On Linux, `REO_GPU_SHOT_EVERY_SECONDS` was implemented in the Xlib
presenter, so runtime checks can take screenshots. The runtime check also gained `REO_PAD_SCRIPT`
for scripted button presses.

**Checked:** runtime check screenshots in both views.

## PR #7: Modern / Original control layout

**Why:** play with a modern shooter layout (Resident Evil 2 remake style).

**How:** **Controls > Control layout** (Original by default) and **Sprint (L3)** (click to toggle,
or hold). The game still reads PS2 buttons: the input bridge `recomp/overrides/reo_hw_bridge.cpp`
passes each controller sample through `runtime/input/modern_layout.h`, a pure translation with no
game access, so it can be tested on its own. The launcher sets `REO_CONTROL_LAYOUT` and
`REO_SPRINT`. Full button table: [../CONTROL_LAYOUT.md](../CONTROL_LAYOUT.md).

**Checked:** new `tools/input_layout_check` (36 cases, added to the Source checks CI job);
runtime check with `REO_PAD_SCRIPT_AS_CONTROLLER=1`, which sends scripted presses through the
layout.

## PR #8: follow camera, FOV, first person at the head, in-game settings, auto aim

**Why:** playtest feedback on camera and controls.

**How:**
- **Follow camera** (ideas from [REO-ModernCam](https://github.com/RaccoonRecomp/REO-ModernCam),
  MIT): moving swings the camera behind the character; after a look it holds for 1.2 s. R3 tap
  recentres, hold switches the view. New settings: field of view, aiming field of view, height,
  camera follows, move while aiming.
- **First person at the head**: the player's body was briefly left out of the scene draw (render
  byte cleared only during submain `0x371BA0`), later replaced by a near plane that clips the
  head, arms and gun.
- **Modern layout with the keyboard selected**: the bridge translates controllers alone and adds
  keyboard keys unchanged.
- **In-game Modern settings**: on PAUSE, RB opens a panel (`runtime/input/modern_settings.h`).
  The panel text goes to the presenters in a storage buffer at binding 3 and is drawn by
  `present_menu.glsl`. Changes are saved to the file named by `REO_LIVE_SETTINGS`;
  `launcher/LiveSettings.cs` reads it back when the game exits.
- **Auto aim**: LT glides the camera onto the enemy the game targets (character `+0x24`; enemy
  records from `0x42EB00`). While the sticks are still the game's own aim holds the target.
- **Back** tap pauses, hold plays an ad-lib; **RT** alone is one quick attack.

**Checked:** layout check, keyboard check, cross-tests, reference check, runtime checks in all
three cameras, Rebuild game.

## PR #9: HUD, partner chatter, in-game camera switch, readback crash

**Why:** the second playtest list (12 items).

**How:**
- **Quick shot**: RT alone holds R1 until the game reports the aim ready (character `+0x8` == 2
  and `+0x9` == 1, read by `pad2AimReady`), then presses Cross. Before, a fixed delay sometimes
  fired before the weapon was up.
- **Kevin's Pot-Shot with LT**: RAM dumps taken during RB and LT aims showed the game counts down
  character `+0x10` from 15 and arms the shot (`+0xBA5` = 9) only while the aim elevation rests on
  a pose. The camera's free aim never did. When the aim has been steady for 10 updates near
  level, the camera now hands the game the level pose.
- **First-person aim view**: compared twelve eye and near-plane settings in runtime check
  screenshots against the reference images. Chosen: up 26, back 18, left 12, near plane 40
  (`fp_aim_side`, `fp_aim_near`). Hands and gun sit in the lower right.
- **In-game settings**: always available; rows are shown by rule (always, camera installed,
  camera on) and scroll when they do not fit. The **Camera** row switches live: for File #1 the
  launcher always installs the camera (`REO_CAMERA_VIEW=fixed` when Fixed is chosen), and while
  Fixed is selected the camera hook runs the game's own room camera.
- **Partner chatter**: hooks `o2 0x6B7930`, which builds one ad-lib line for a character record.
  The caller clears the trigger whatever happens, so a dropped line is not retried. Partners are
  the character records `0x4A5C30 + n * 0x10E0` other than the player (`0x4BADED`). Only single
  play is changed (session mode byte `0x3243F2` == 0). An earlier guess (record byte 2 as an AI
  flag, `0x3243FB` as an online flag) was disproved by logging every call before filtering.
- **HUD** (`runtime/input/hud.h`): read on the controller thread from guest RAM. Health from
  record `+0x544/+0x546`; virus percent from `+0xBAC` divided by the limit table `0x71ADB0`
  (as the status screen's `0x667F90` does); equipped item `+0xC7C`; loaded rounds from the item
  row (`0x3C5630 + id * 60`, `+0x24`); carried rounds from the weapon's ammo pairings
  (`0x74C970`, codes 1 and 12); names from the game's own table (`o2 0x6DF550`, bytes XOR 0xFF).
  The values go in a block after the menu text and are drawn by `hudOverlay` in
  `present_menu.glsl`.
- **Crash when mashing buttons**: a 1,900-press random script reproduced it. The log showed
  `[GS-BACKEND-FAIL] Pinned GPU readback shader missing`: Linux builds compiled none of the six
  GPU helper shaders, which only the Windows release kits shipped. `recomp/CMakeLists.txt` now
  compiles them into `reo-gpu-present`.
- **Performance**: presents are evenly paced; the dips are game updates waiting on VU1 work
  (about 10 to 13 ms a frame), which this fork did not add. The HUD shader skips pixels outside
  its corner.
- The runtime check can keep playing with the fixed camera (`REO_CHECK_PLAY_SECONDS`), and
  `PlatformRuntime.Stop` waits for a killed game to exit.

**Checked:** layout check (75), keyboard check (67), cross-tests (2003), reference check,
publication audit, runtime checks (fixed with the in-game switch, third, first, button mash in
both layouts), Rebuild game.

## PR #10: HUD flicker, experimental labels, Fixed camera uses Original controls

**Why:** the third playtest (screencast): the HUD's virus and weapon values jumped, a freeze was
reported, the hands hopped in first person, and the Fixed camera should use the Original
controls until a hybrid exists.

**How:**
- **HUD flicker**: logging the HUD's inputs every 16 ms showed `0x4BADED` cycling 0, 1, 2 many
  times a second. The game sets it to each character it updates, so the controller thread read
  whichever one was current (Kevin's .45 one sample, Mark's handgun the next). In single play the
  player is now the active record with `+0xFF0` == 0 (nonzero means computer-controlled, see
  `SYMBOLS_ACTOR_RECIPROCAL_CONTROL_627770.md`); online, a vote over the last 16 samples of
  `0x4BADED`. `hud::update` stores it in `hud::current_player`, which the quick shot's aim check
  (`pad2AimReady`) also uses. Partner chatter tests `+0xFF0` directly.
- **Freeze**: no lock-order problem (each mutex in `modern_settings.h` is taken alone). 90-second
  random button mashes in Modern with the HUD on and off (third person) and in first person with
  the HUD ran to the end with the game updating throughout. The user's own sessions show windows
  where each update takes two vblanks (30 Hz) with higher DMA wait: VU1 load from the modern
  camera's wider view, not a stop. Comparing 1x and 4x internal resolution showed no difference.
- **Pot-Shot level snap removed** (`room_camera_adapter.cpp`): the snap alternated between the
  level pose and the exact elevation each time the aim settled or moved, making the first-person
  hands hop.
- **Fixed camera**: `modern_settings::modern_active()` is Modern and a modern camera;
  `pad2LayoutOptions` uses it. The launcher's text and the panel say so.
- **Release kits**: `export_kit.py` prefers the helper shaders `recomp/CMakeLists.txt` builds.

**Checked:** layout check (79), keyboard check (67), cross-tests, reference check, publication
audit, repository check, local build tool tests (134), Rebuild game, runtime checks (HUD on the
.45, 90 s mashes with and without the HUD, first person, Fixed camera with Modern chosen).

## PR #11: HD texture packs, 4K scaling and sharpening, Texture packs page

**Why:** the picture should hold up on 1440p and 4K screens, and HD texture packs made for
PCSX2 (such as the NoBigDeal pack for File #1) should load from the launcher.

**How:**
- **Format**: PCSX2's replacement names, `<SERIAL>/replacements/**/<tex>-<clut>-<bits>.png`,
  so existing packs work unchanged. Names are XXH3-64 (`third_party/xxhash`, v0.8.3) of the
  texture's GS blocks and of the palette. The TCC bit (14) of older dumps is dropped as PCSX2
  does. Kevin's two textures were hashed offline from the game's TIM2 data and found in the
  pack, which confirmed the format before any renderer change.
- **Renderer** (`resident_gs/texture_replacement.cpp`): indexes zip (stored, Deflate, Zip64)
  or folder packs at start-up. It keeps a CPU copy of uploaded GS memory and emulates the CLUT,
  so whole single-level long-term textures can be named when sampled. A worker decodes the PNG
  (`third_party/stb/stb_image.h`) and `GSRenderer::create_replacement_texture` makes a
  sampled-only image. The draw uses the original rect for coordinates and clamping, so a larger
  image drops in. GPU memory is capped (`REO_TEXTURE_PACK_VRAM_MB`, 2048 by default, least
  recently used first). `PageTracker::forget_cached_texture` swaps a ready replacement in.
- **Presenter** (`present_upscale.glsl`, `present_native.frag`): Catmull-Rom and Lanczos-3
  scaling whose kernel widens when downscaling (up to 2×), then contrast adaptive sharpening
  (levels 0-7). The flags are in the `linear` word: bits 2-4 for the scaler, 29-31 for
  sharpening, set by `reo_gpu_present::qualityFlags()` in all three presenters.
  `REO_DITHERING=off` drops the GS dither.
- **Launcher**: Graphics adds Bicubic and Lanczos to Image scaling, plus Sharpening and
  PS2 dithering. The new **Texture packs** page (below Cheats) imports zips or folders into
  `<storage>/texture-packs`, lists packs per game serial, and enables and orders them
  (`TexturePacks.cs`). A missing per-game list means every pack is used, so a dropped-in zip
  works at once. The Graphics preview names Kevin's textures the same way
  (`TexturePackPreview.cs`, with a C# XXH3 port) and swaps in the pack's two PNGs.
  `Shell.reference.json` gained the page: 14 pages.

**Checked:**
- cross-tests 2048, including the texture pack tests: XXH3 against the C library for 15
  lengths, names, PNG decoding, the catalogue and environment;
- keyboard check 67, layout check 79, reference check, publication audit, headless check 336;
- the six changed renderer and presenter files compile with the game's flags, and the shaders
  pass `spirv-val`;
- an offline harness fed Kevin's real uploads and found both replacements in the
  NoBigDeal pack;
- the launcher preview renders Kevin with the pack.

**In the game** (Linux build, File #1 runtime check at 4×, 20 s of play in J's Bar):
- 48 distinct textures were replaced, and 91% of named lookups found a pack image
  (32,600 of 35,700);
- screenshots against the original show the pack's wood, the window and the street;
- the game exits cleanly with and without the pack.

**Two bugs found by the in-game check:**
- **Exit crash** (SIGSEGV after "Execution ended"): the module is static, so its GPU images
  were freed after the Vulkan device. `release_gpu_images()` now runs in
  `GSRenderer::~GSRenderer`.
- **Palette hash:** about 27,000 lookups found the texture hash but not the palette, and
  only when built with clang `-O3`. xxHash's default for GCC and clang reads input through a
  plain `uint64_t` cast. With a `uint32_t` palette array this breaks strict aliasing, so the
  optimiser hashed the array before `palette()` filled it. It was reproduced outside the
  game by linking the game's own object into a small driver. `XXH_FORCE_MEMORY_ACCESS 0`
  (memcpy loads) fixes it at every optimisation level, with clang and GCC.

**Partly used textures, left for later:**
- Every `region` skip in the J's Bar check came from one small 4-bit texture (32 × 32,
  clamped to 20 × 20) that the game re-uploads constantly. Everything else was looked up.
- Looking these up by the whole texture and sampling the replacement in whole-texture
  units froze the game about 17 seconds in. The change was reverted, and the Texture packs
  page now lists them as not replaced yet.

**Not tested yet:**
- the Windows and macOS presenters.

## PR #12: controls guide, every original action in Modern, every character's special action

**Why:** the user asked for the Controls page to explain each button and switch between Original
and Modern, and for Modern to cover every original action, including every character's special
action, without overlaps.

**How:**
- **Audit** against the original manual's controls: Modern had no forward stance (R2) and no
  Wait call (R3), and L3 sprint held Circle even while aiming, so pulling LT while sprinting
  started the special action.
- `runtime/input/modern_layout.h`: RB sends R2 (the forward stance; RB used to send R1, which LT
  with Auto aim covers). LT + B and RB + B pass R1/R2 + Circle. LB without aiming holds L2; a tap
  on its own (shorter than the R3 hold, no D-pad or R3 meanwhile) sends an R3 press, the Wait call,
  and LB + R3 sends the game R3 instead of the camera. Sprint never adds Circle while R1 or R2 is
  held, and aiming ends a toggled sprint.
- **Character tests**: `REO_TEST_CHARACTER=N` presses Right N times on the character screen;
  `REO_ACTOR_LOG=1` logs the player's record `+0x8..+0x17` and character id (`+0xB98`) on each
  change; pad scripts take `LUP/LDOWN/LLEFT/LRIGHT`. One script per layout ran every character
  through: special action from each stance, held B, mashed B, the Wait call, the quick turn and
  the forward-stance low attack. Each Modern run is compared with the same moves on the Original
  buttons.
- **Guide**: `ControlLayout.Buttons / Moves / Specials` (one list per layout) fill the Button
  map tab's guide in `MainWindow.ControlLayout.cs`; `ControlLayoutTests` checks every button and
  character is covered.
- **Results**: every character (ids 0-7) started its special action (substates `0x14`-`0x1b`)
  from LT + B and RB + B, held and mashed, with the same states as R1/R2 + Circle on the Original
  buttons. Quick turn and the forward-stance low attack match. An LB tap gave the same call and
  gesture states as R3. Kevin's Pot-Shot armed (`+0xBA5` = 9) in the RB forward stance and fired
  with RT. Mark's guard and quick turn also work in first person.

**Checked:** layout check (95), keyboard check (67), cross-tests, reference check, headless check
(guide pictures for both layouts), publication audit, repository check, runtime checks above.

## PR #13: removing a texture pack closes the launcher

**Why:** the user reported that removing a texture pack crashed the launcher.

**How:**
- **Cause**, reproduced in a small console program on Linux: `TexturePacks.Remove` called
  Microsoft.VisualBasic's `DeleteFile(..., SendToRecycleBin)`, which throws
  `PlatformNotSupportedException` ("UI not available for copy or move") outside Windows. The
  page only caught `IOException`, and the handler is `async void`, so the exception ended the
  launcher. Mods' Delete had the same call.
- `PlatformServices.Recycle(path)`: the Recycle Bin on Windows, the Trash elsewhere (macOS
  `reo_trash_path`, Linux `gio trash`). Every failure comes back as an `IOException`, so the
  pages' existing catch shows it in the status line. Texture packs, Mods and Memory cards all
  use it.
- `PlatformServices.TrashFreedesktop`: when `gio` is not installed, the item is moved to
  `$XDG_DATA_HOME/Trash/files` with a `.trashinfo` record (original path, date), so the
  desktop's Trash can restore it. A second item with the same name gets a `.2` suffix.

**Checked:**
- `TexturePacks.Remove` on a dummy zip in the real texture packs folder: before, the exception
  above; after, the zip is in the Trash with its restore record.
- Cross-tests (2063, five new for the Trash fallback: folder, file, restore record, name clash,
  missing item), keyboard check (67), layout check, reference check, headless check, publication
  audit.

**Not tested:** Windows and macOS (the Windows path is unchanged; macOS now goes through the
same Trash call memory cards already used).

## PR #14: 60 fps frame dips and item menu lag

**Why:** the user saw serious frame dips, asked whether memory was leaking, and found the
item menu laggy when selecting and moving the cursor.

**How:**
- **Measured first** (details and tables in
  `docs/native-gameplay/FRAME_DECOUPLING.md`, "Busy scenes hold a steady 30"): 120 s room
  soaks at 1× and 4×, with and without the texture pack, at 30 and 60 fps, and an item menu
  pad script. RSS and GPU memory level off, so there is no leak. At 30 fps frames are on
  time. At 60 fps busy frames wait 10–12 ms for the VIF1/VU1 path, miss the vblank and take
  the 30 Hz step, so the picture alternates 16.7 and 33.3 ms frames. The item menu adds
  hundreds of VIF1 kicks a second and is the worst case.
- `runtime/timer/game_rate_hold.h`: `reo::game_rate::Pacer` decides each update's step and
  flip interval. Six or more missed vblanks in the last 60 updates start a 2 s hold at the
  original 30 Hz pacing (step 1, flip interval 1). A scene that fails again soon after
  holds twice as long, up to 8 s; 20 s of calm resets it. Header-only, no game state.
- `recomp/reo_bootstrap.cpp` `reo_game_rate::service` uses it for File #1 (File #2 keeps
  the per-update choice) and logs `held-30` and `holds` in `[GAME-RATE-STATS]`.
- FPS cap tooltip says what 60 does in a busy scene.

**Checked:**
- `tools/game_rate_check` (new, 15 checks: light scene, rare miss, judder starts a hold,
  hold ends, back-off and reset, vblank counter wrap), added to the fast checks.
- Runtime checks, J's Bar, 4×, 60 fps: with the pack, late frames 3.8% → 1.8% and 60/30
  switches 3.4/s → 0.8/s; item menu open, 39% late → steady 30 with none late; menu closed
  again, back to 60. The game clock ran 60 units per second in every run.
- Modern layout check (95), keyboard check (67), cross-tests (2063), reference check,
  publication audit.

- **Played sessions recorded** (`runtime/diagnostics/play_timing.h`, on with Developer >
  Record frame timing): `updates.csv` (each update's logic start, DMA wait end, flip, vblanks,
  step, hold) and `input.csv` (each change of the pad the game reads: when the window thread's
  poll saw it, when the pad feeder passed it on), written at exit next to `frames.csv`, whose
  limit goes from 32,768 frames to 262,144 (70+ minutes). At 30 fps the same per-update hooks
  are installed for timing only. `tools/play_timing/report.py` computes frame rate, 1% lows,
  frame time, pacing, render latency (logic start to present) and input latency with stages.
- **Input a frame sooner (Linux):** the user's 11-minute session showed a press waiting 7.8 ms
  on average for the pad feeder's free-running 16 ms sleep and then 9 ms for the next update.
  The feeder now runs right after each controller poll (`linux_input::waitForPoll`), 13-20 ms
  apart so the Modern layout's tap and hold counts keep their length.

**Played sessions** (the user, 4×, 60 fps):
- Fixed camera, Original, 2.5 min: 57.9 fps, 1% low 22.9, 2.3% of updates held at 30.
- Third person, Modern, pack, 11 min: 52.0 fps, 1% low 23.0, 14% held at 30 (89% in one
  minute, likely the item menu), input 55 ms average (p95 85). In minutes 8-10 the graphics
  worker fell more than 3 vblanks behind and the presenter retired 2,336 stale frames, about 20
  new pictures a second on screen: a separate problem, not fixed here. GPU memory rose to
  2.3 GB as the pack cached textures (2 GiB pack budget, least recently used dropped); no leak.

**Input latency, light gameplay at 60 fps** (poll to present):

| | Poll → feeder | Feeder → logic | Logic → present | Total |
|---|---|---|---|---|
| Before (session, first 2 min) | 7.8 ms | 9.0 ms | 31.5 ms | 48.4 ms (p95 50.2) |
| After (runtime check, keys sent to the window) | 0.0 ms | 0.4 ms | 31.7 ms | 32.1 ms (p95 33.6) |

**Not tested:** File #2, co-op, Windows and macOS input (their feeders keep the 16 ms sleep;
Windows reads XInput on the feeder thread itself), a new played session with the feeder change.


## PR #15: picture options, screen overlays and QUIT GAME

**Why:** sections 3 and 4 of the user's list: new picture options with overlays such as CRT
(and None), and a quit option on the main menu so the game can be closed from it.

**How (picture):**
- `tools/parallel_gs_backend/present_picture.glsl` (new), used by both final passes
  (`present_native.frag`, `present_smaa_blend.frag`): contrast and saturation before the
  existing brightness and gamma, then the overlay. Scanlines use one gap per PS2 line (224,
  at least 2.5 screen pixels apart) with a beam that widens on bright lines; CRT adds a
  one-pixel aperture grille and a light vignette; Curved CRT bends the sampling position (so
  the picture itself curves), darkens the edges more and rounds the glass corners; LCD grid
  draws a thin border around each cell of a 320 × 224 grid. The FPS counter, crosshair and
  settings panel are drawn after it.
- The push constants grow by one `uvec4 picture` from 112 to 128 bytes (Vulkan's guaranteed
  minimum). Zero in every field means unchanged. `presentation_mode.h` `pictureBlock()` reads
  `REO_CONTRAST`, `REO_SATURATION`, `REO_SCREEN_OVERLAY`, `REO_OVERLAY_STRENGTH`; the Linux,
  Windows and macOS presenters push it and log `[HOST-GRAPHICS] contrast=… overlay=…`.
- Launcher: `Settings` `Contrast`, `Saturation`, `ScreenOverlay`, `OverlayStrength` (clamped,
  unknown overlay = None), `GraphicsOptions` environment, the Picture section, Reset, and
  the live preview (`GameScenePreviewRenderer.PresentPicture`, the same maths on the CPU).

**How (QUIT GAME, File #1):** `recomp/overrides/reo_main_menu_quit.cpp` (new).
- The main menu (overlay id 2) already has six rows when a PS2 hard drive is present; the
  sixth, HDD INSTALL, is hidden on PC. A probe showed the rows are sprites from a 512 × 512
  8-bit TIM2 title atlas (slots 4-9 at workspace `+0xC4`, texture rectangles from `0x58F1F0`),
  not text. The HDD INSTALL label is at (128,432)-(256,452).
- Before `0x18DE40` creates the texture from that TIM2, the area is repainted as QUIT GAME:
  coverage masks from Nimbus Sans Bold 19 px (`reo_quit_label.h`, written by
  `tools/main_menu_quit/make_quit_label.py`; it matches HDD INSTALL's size to a pixel) are
  coloured with the replaced label's own row colours and outline and mapped to the atlas
  palette. The atlas is recognised by its header and a hash of that area, so another
  edition or a mod keeps five rows.
- `0x57F240` (menu setup) then sets the row count `+0x20C` to 6. `0x57FC20` (dispatch after
  the menu's own fade) sends row 5 to `PS2Runtime::requestStop()` instead of the HDD
  installer, the same orderly stop as closing the window. `REO_QUIT_GAME=0` turns it off.
- Test route `quit-game` (`reo_hw_bridge.cpp`): Down to the last row, then confirm.

**Checked:**
- Runtime checks with each overlay (third person, strength 70, contrast 120, saturation 150):
  passed, logged values match, screenshots show each overlay and a crisp crosshair.
- `REO_CHECK_QUIT_GAME=1` (new): six rows, QUIT GAME selected and confirmed, the game ended
  with exit code 0. Screenshots show the row in the menu's lettering, dim and lit.
- Default runtime check (fixed camera) still reaches gameplay through the six-row menu.
- Cross-tests 2072 (new: picture settings reach the renderer, invalid values clamp, the
  preview is unchanged at neutral values and changes with each setting), Modern layout
  check (95), keyboard check (67), game rate check (15), reference check, publication audit.

**Not tested:** Windows and macOS builds (presenter changes reviewed only), File #2 (no QUIT
GAME yet; the picture options use the shared presenters, so File #2 has them, unchecked).

## PR #16: code review fixes: paths, enemy sync, rate limit, launcher crashes

**Why:** a review of this fork's code against upstream found eight problems, from non-ASCII
paths on Windows to a crashing Vulkan driver taking the launcher down with it.

**How:**
- Windows reads `REO_TEXTURE_PACKS` / `REO_TEXTURE_PACK_SERIAL` with `_wgetenv` and converts
  them to UTF-8; the in-game settings save (`modern_settings.h`) uses `_wgetenv`, `_wfopen`
  and `_wrename`.
- Peer enemy state (`native_netcode.cpp`, `enemy_sync.cpp`, `protocol.py`): a stream claim
  counts only from the session that sends that slot's motion, while that player is in the
  claimed room; motion keys outside 0..1FFF are dropped. The server gives `ENEMY_STATE` its
  own bucket (60/s, burst 80); other kinds keep 30/s, burst 40.
- Linux build cancel drops late output lines and waits up to 5 s after `Kill`.
- Freedesktop Trash: items on another filesystem go to `<mount>/.Trash-<uid>`.
- Texture packs: `STBI_MAX_DIMENSIONS 8192`; zip entries must lie inside the archive and
  claim a size their data can expand to.
- The Vulkan probe runs in a child launcher process (`--probe-vulkan`); a crash or a 15 s
  hang counts as no usable Vulkan, so Try anyway stays reachable.
- The bug-capture screenshot is skipped when the game is not the visible foreground window.

**Checked:** cross-tests 2075, `native_netcode_check`, `snap_iop_check --local-only`,
`modern_layout_check`; CI covered the Windows-only branches and the server tests.

## PR #17: Prepare release 2.0.0-rc1, patch notes

**Why:** publish version 2.0 for more than Windows, by hand, with notes players can read.

**How:**
- `Prepare release` (renamed from Prepare Windows release) is `workflow_dispatch` only;
  `release.py` refuses any other event, so pushing a tag publishes nothing. An `assemble`
  job re-verifies every platform zip and checksum (`release.py attach`).
- Version 2.0.0 (`DefaultVersion`, assembly version); `PATCH_NOTES.md` is embedded in the
  launcher, opened from a **Patch notes** button, and used as the release notes when the
  `notes` input is empty.
- Linux and macOS packages were added; the macOS job was later commented out because
  GitHub's macOS runners never started it.

**Checked:** release tests, cross-tests 2082, the headless check clicking Patch notes, a
Linux zip built locally and checked extracted. The Windows job then stopped at the old
game-kit check, which led to PR #18.

## PR #18: releases build the game from source on every platform; no game kits

**Why:** the Windows release needed prebuilt game kits that could only be refreshed on a
Windows machine. Linux already compiled the game from the player's disc.

**How:**
- `tools/windows/build.py`, the Windows counterpart of `tools/linux/build.py`: it downloads
  the pinned LLVM/MinGW compiler, CMake, Ninja, MinGit and glslang (pinned SHA-256s),
  patches the pinned dependencies and compiles File #1. `cmake/ReoWindowsMinGW.cmake`
  configures it; `--cross` cross-compiles from Linux; `--check` builds without a disc.
- The launcher builds Windows packages through `SourceGameBuild`, as on Linux; the kit build
  (`LocalGameBuild`, `PortableCompilerSetup` and the rest) is deleted. The Windows zip keeps
  the 1.x updater's layout (`distribution.json` format 2, `local-build`, `build-inputs.zip`).
  File #2 shows as unavailable in source packages.
- Assets are named `RE-Outbreak-Enhanced-<OS>-<arch>-<tag>.zip`. Prepare release calls
  **Windows build script** and **Linux build script** (`workflow_call`) on the release commit.
- `tools/linux/build.py --check` compiles the recompiler, the graphics library and the native
  gameplay libraries without a disc.

**Checked:** a Prepare release dry run (all jobs), the build-script workflows, cross-tests
2097, the Windows package's headless check under Wine. Not done: building and playing from
either zip on a real machine.

## PR #19: release tests ignore the job's environment; package-windows

**Why:** the first publish run failed in the Windows job: two release tests read the run's
own `PUBLISH=true`.

**How:** every release test clears the variables `release.py` reads (`clean_environment`)
and `patch.dict` restores them. The Windows job is renamed `package-windows`.

**Checked:** release tests with and without a publish run's variables; a dry run.

## PR #20: Linux validation; publish, package times and one-zip artifacts

**Why:** the Universal launcher check mostly repeated other checks and tested against the
kit-era RC1 package; publish failed with HTTP 404; the Linux package failed to build for a
player west of UTC; and artifacts downloaded as a zip inside a zip.

**How:**
- **Linux validation** (Source checks and Server compatibility, moved from Windows
  validation with the same names, plus Linux launcher) and **Windows validation** (Windows
  launcher). Both launcher jobs build their release package with `release.py package` and
  run the headless check from the extracted zip. `shared-launcher.yml` and the RC1 parity
  tools are removed; macOS stays commented out.
- Publish: `GET releases/tags/<tag>` never returns drafts, so `releases_for_tag` searches
  the release list. A draft left by a stopped run is reused (`gh release upload --clobber`);
  a published tag or several drafts are refused.
- ZIP times carry no time zone. Packages stored the commit time in UTC, so in UTC-5 the
  unpacked source was five hours in the future and ninja stopped with "manifest
  'build.ninja' still dirty". `_zip_time` now stores a time a day before the commit (in
  `game-source.zip` too, with normal file modes), and `SourceGameBuild.StampUnpacked` sets
  unpacked files to the unpack time.
- Each package job uploads its zip with `upload-artifact` v7 `archive: false`, so it
  downloads as that one zip; hand-off artifacts are named `internal-…`.
- Documentation brought up to date for Windows and Linux only.

**Checked:** release tests 27, cross-tests 2098, a Linux package built and checked locally,
a Prepare release dry run and Windows validation on GitHub, the downloaded artifact. Not
done: a real publish run (only from `main`).

## PR #21: launcher updates from this project's releases; sharper case artwork

**Why:** **Check for updates** still read the upstream repository, Linux could only open the
release page, and the 3D cases looked soft on screens above 1080p.

**How:**
- `Updates.RepositoryPath` is `slurrps-mcgee/reo`; `release.py` writes it as the `source` of
  each package's `release.json` (`updateFormat` 2), and `ParseRelease` picks the running
  platform's zip.
- Linux installs in place (`Updates.InstallInPlace`, holding `.reo-update.lock`) through the
  same `UpdateWorker.InstallFiles` swap Windows uses after its `--apply-update` helper: one
  replace per file, a backup and full rollback, identity and manifest written last. A release
  whose notes carry `<!-- reo:requires-rebuild -->` warns that the game will be compiled again.
- `CaseRaster` renders the cases at the window's physical resolution (up to 1440 lines),
  `GameCaseView` uses high-quality interpolation, covers keep up to 1024 rows and placeholders
  draw at twice the size.

**Checked:** cross-tests 2109 (11 new Linux update checks), release tests 27, the desktop
build and its headless check (14 pages, 346 checks, smooth case edges in the capture).

## PR #23: stage B: aim stutter, the gun on the crosshair, pitch limits (File #1)

**Why:** playtests: the hands and gun stuttered and hopped while aiming in both views (Kevin
also when his Pot-Shot charged), the gun pointed past the crosshair between the game's three
arm poses, the hands did not follow the camera up and down, the camera could look into the
body, and LT with auto aim could charge Kevin's Pot-Shot, which belongs to RB.

**How** (`recomp/overrides/native_camera/room_camera_adapter.cpp`, details in
[MODERN_CAMERA.md](../MODERN_CAMERA.md#first-person-aiming)):
- Free aim's crosshair point is at least `aim_min_reach` (300) out and its depth glides as an
  inverse (`aim_reach_time`); the arm changes pose only `pose_margin` (3°) past a limit.
- `aim_bones`: just before the scene draw, the chest and every joint above it turn about the
  chest (at most 35°, eased in once the gun is up) until the gun hand's barrel axis points at the
  crosshair; the joints are put back right after the draw. Firearms only.
- First person holds the aiming eye to that turned gun hand in the view's frame
  (`fp_gun_back/up/side`), so the hands follow the camera.
- Pitch ceiling and floor: ±40° aiming, 50° up / 45° down in first person, eased back when
  starting past one (`limit_time`).
- When auto aim hands an LT aim to the game's own aim, Kevin's Pot-Shot countdown is held.
- Check tools: `REO_GPU_SHOT_BURST`, `REO_ACTOR_DUMP`, right-stick pad script names
  (`reo_bootstrap.cpp`, `reo_hw_bridge.cpp`; forwarded by `GameSession.cs`).

**Checked** (runtime checks, Modern layout, 60 FPS, LT held through a pan up, down and back;
"left" is what remains between the barrel and the crosshair after the turn, once the gun is up):

| Character | Third person | First person |
| --- | --- | --- |
| Kevin (.45 Auto) | left 0.00–0.02°, pitch exactly ±40°, largest unexplained aim step 3.75° (crosshair leaving a ceiling edge, spread over 5 frames) | left 0.00–0.03°, largest step 1.42°, hands and gun lower right at every pitch |
| Mark (handgun) | left 0.00–0.03°, pitch ±40°, largest step 1.31° | left 0.00–0.03°, largest step 2.09° |
| Jim, George, David, Alyssa, Cindy (no firearm at the start) | game's own pose (no turn), runs passed | game's own pose, empty hand lower right, pitch ±40° |
| Yoko (no firearm) | LT with nothing equipped does not enter the aim stance; run passed | same |

- Before and after with Kevin in first person, same pan: aim steps over 1° 31 → 12, pose flips
  3 → 1. Third person, crosshair leaving a near edge: 9.8° in one frame → 2.0°.
- Kevin's Pot-Shot still arms on RB (countdown 30 → 0, `+0xBA5` = 9); an LT free aim never
  starts the countdown. Not seen: an auto-aim lock on a zombie, so the held countdown in the
  game's aim was not exercised.
- Crosshair at 512, 384 of a 1024×768 frame in both views; none with the Fixed camera.
- Layout check 95, keyboard input check 67, cross-tests 2109, `check_reference.py`,
  `publication_audit.py`, `check_repository.py`, local build unit tests. The local headless build
  check stopped at its PS2Recomp revision check (the local checkout is not at the pinned revision);
  CI's build checks cover it.
- Seen, not changed: an AI partner standing right in front of the player in first person clips
  through the near plane (with `hide_body` the player disappears but the partner stays).
- Not done: File #2 (skeleton and item tables not mapped), Windows runtime checks.

## PR #22: documentation overhaul and the How To Bible

**Why:** the developer documents had drifted: removed 1.x kit packaging, the retired RC1
comparison launcher, an old clone address and finished issue notes sat beside current docs,
and nothing explained the whole system in one place.

**How:**
- [../HOW_TO_BIBLE.md](../HOW_TO_BIBLE.md): the build from source, the launcher, how features
  get into the game (function table, bootstrap, input bridge, renderer, present shader, source
  recipes), releases and CI, in-launcher updates, packs and mods, adding features, the release
  checklist (including `DefaultVersion`) and troubleshooting.
- [../README.md](../README.md): one index of every document, by what the reader wants to do.
- Removed `PRERELEASE.md` (kit packaging; replaced by the release checklist),
  `RC1_INTEGRATION.md`, `BUILD_PERFORMANCE.md`, `COMPILATION_PERFORMANCE.md` (1.x kit build
  measurements), `SLOWDOWN_CHECKER_IMPLEMENTATION.md` (an unbuilt spec superseded by
  `LIVE_SLOWDOWN_CHECKER.md`) and `ISSUE_28_DUALSENSE.md` (a closed issue). They remain in
  git history. Links to them now point at current pages.
- `BUILDING.md`, `launcher/README.md`, `SHARED-LAUNCHER.md`, `CI.md`, `CONTRIBUTING.md`,
  `tools/README.md` and the root README brought up to date. Research notes (`SYMBOLS_*`,
  `native-*`, `recvx-crosscheck`) stay where they are, because code comments cite them.

**Checked:** every relative link in the changed documents resolves. No code changed.

## PR #24: MODERN SETTINGS on the PAUSE screen, drawn in the game's style (File #1)

**Why:** the Modern settings were reachable only through an RB hint over the PAUSE screen, and
the panel was drawn by the presenter in a monospace font that did not look like the game.

**How** (`recomp/overrides/reo_pause_modern_settings.cpp`, `runtime/input/modern_settings.h`):
- The PAUSE window has no free line (its bottom is at the screen's edge), so five halfwords of
  o2 data move: the brightness value goes onto BRIGHTNESS ADJUST's line (beside it, at the
  volumes' column) and SCREEN ADJUST with X and Y move up a line. The edits are applied only
  while every value is the original and the first label is CONTROLLER SETTINGS.
- The draw hook on `6EBA50` writes **MODERN SETTINGS** at y 340 with the game's font (`1B56A0`,
  green selected, grey otherwise). The tick hook on `6ECDE0` makes the row one more cursor stop
  between SCREEN ADJUST (cursor 7) and DEFAULT SETTING (8): while it is selected the game's tick
  runs without input, up and down leave it with the game's cursor sound (`1B8820`), and A calls
  `modern_settings::request_open()`. The quit question passes through untouched.
- While the panel is open (A on the row, or RB) the draw hook draws a page instead of the PAUSE
  list: the PAUSE window without its button icons (as the quit question draws it), the title,
  13 lines of sections and rows 24 apart that scroll with MORE marks, and the hint, all with
  `1B56A0`. `page_lines()` gives short labels (17 characters at most) and values (12) for the
  window's two columns. The font draws at most 256 letters a frame (`1B56A0`'s glyph budget at
  context `+0x60`; spaces are free), which cut the first version's last line, so the page shows
  13 lines: at most 184 letters, plus 42 for the title, marks and hint.
- The presenter leaves its panel out while the game draws the page (`native_ms`), and the
  "RB Modern settings" hint shows only where the game has no row (`pause_row`), so File #2 keeps
  the hint and the presenter's panel.
- `REO_PAUSE_MODERN_SETTINGS=0` turns the row and page off for a game started without the
  launcher (the launcher does not pass it on).

**Checked** (runtime checks, Kevin, Modern layout, 60 FPS):
- The row draws between SCREEN ADJUST and DEFAULT SETTING; up from EXIT reaches it, down from
  SCREEN ADJUST's Y reaches it, and up and down leave it to SCREEN ADJUST and DEFAULT SETTING.
- A opens the page with the PAUSE plate; down scrolls (MORE at the top and bottom), right
  changes Distance (170 → 180), B returns to the PAUSE list with MODERN SETTINGS still
  selected, and Select resumes play. RB opens the same page.
- Third and Fixed camera: Fixed shows only the rows that apply, with "Fixed camera uses
  Original" at the end.
- QUIT GAME still asks its question, without the new row.
- Layout check 105 (new: the PAUSE row request, the page row, the hint with and without the
  row, label and value lengths, and the letter budget), keyboard input check, cross-tests,
  `check_reference.py`, `publication_audit.py`, `check_repository.py`, local build unit tests.
- Not done: File #2 (its PAUSE data is not mapped), the keyboard route in a runtime check (it
  uses the same panel code as the pad), Windows runtime checks.

## PR #25: RecompLauncher installs and the setup guide

**Why:** players should be able to install the project from
[RecompLauncher](https://recomplauncher.com) and have it set up without guessing, and players of
our own launcher should see how to set up File #1 or File #2 the first time they open it.

**How:**
- [../RECOMPLAUNCHER.md](../RECOMPLAUNCHER.md) explains it all. `recomplauncher.json` (repo
  `slurrps-mcgee/reo`, name RE: Outbreak Enhanced):
  - one `game` input, a `.iso` checked for `SLUS_207.65` / `SLUS-20765`;
  - `prepare` runs `--prepare --game={input:game}`, done when `{data}/recomplauncher-ready.json` exists;
  - `start` runs `--play file1 --game={input:game}`;
  - saves, folders and actions are under `{data}`;
  - glibc 2.35. It passes RecompLauncher's JSON schema.
- `launcher/RecompLauncherSetup.cs` is the windowless build step (wired in `desktop/Program.cs`
  before Avalonia starts). It reuses `Settings.PrepareGame` and `SourceGameBuild.Build`.
  - It maps `ImportProgress` to `progress` lines (import 0–10%, build 10–99%).
  - It answers a wrong disc (`InvalidDataException`) with `wrong-input game <reason>` and exit 2.
  - It finishes at once when this release's game is built from the same disc.
  - It writes the ready file last and removes it first, and clears import staging folders that a
    cancelled run left behind.
- `PlatformPaths.DataHome` and `Storage.Resolve` use `RECOMPLAUNCHER_DATA` when it is set.
  `--play` takes `--game=<iso>`, so a disc that was moved and chosen again is used from its new
  place. `Updates.Updatable` is false under an AppImage runtime (`APPIMAGE` set).
- `release.py`:
  - the Linux zip carries `recomplauncher.json`, and both zips' manifests must start their launcher;
  - `release.py appimage` builds the AppImage from the verified Linux zip (`mksquashfs`, zstd,
    root-owned files, commit times, so the same commit gives the same image) on the type-2 runtime
    pinned by SHA-256;
  - `verify_appimage` unpacks it at the runtime's end and compares every file with the zip;
  - `attach` requires the AppImage for `linux-x64`.
- CI (release and Linux validation):
  - the controller bridge is built in `ubuntu:22.04`, failing above glibc 2.35;
  - the jobs build the AppImage, unpack it, run its `AppRun` headless check, and check that
    `--prepare` without a disc answers `wrong-input`;
  - `squashfs-tools` is installed for the release tests and `attach`.
- Patch notes and release notes:
  - `PATCH_NOTES.md`'s newest section is now `v2.0.0-alpha.1`, with the aim fixes (PR #23),
    RecompLauncher, the AppImage and the setup guide added;
  - Prepare release lost its `notes` input. `release.py` takes the notes only from the tag's
    `PATCH_NOTES.md` section (`release_notes`), and `prepare` refuses a tag without one before
    anything is built;
  - the shipped-notes test checks that the newest section is for `DefaultVersion`.
- Setup guide: a **?** button (`SetupGuideButton`) beside Patch notes opens
  `MainWindow.SetupGuide.cs`, with its text in `SetupGuide.cs`. It names the Play page's own
  buttons, checked against `NextStepActionLabel` and `PlayButtonLabel`. It opens once by itself
  (`Settings.SetupGuideSeen`) while no disc is chosen, and not under `--play`, RecompLauncher or
  a capture run.

**Checked:**
- cross-tests 2132 (23 new: arguments, progress lines in a German locale, the progress map,
  `RECOMPLAUNCHER_DATA` over a saved storage folder, the manifest against the launcher);
- headless check 359 (13 new: the ? button, one window, File #1 and File #2 steps and serials,
  button names, no auto-open in capture runs);
- `check_reference.py`; release tests 30 (the AppImage build test needs squashfs-tools and runs in CI;
  a tag without a notes section is refused before anything is built);
- the schema check of `recomplauncher.json`;
- `--prepare` run by hand with no disc, a missing file and a non-ISO file: each prints
  `wrong-input game …` and exits 2.

Not tested: a full `--prepare` build from a real disc, and installing through RecompLauncher
itself (the fork is not listed there yet).

## PR #26: File #2 shown as not available yet

**Why:** the 2.0 changes (Modern controls, cameras, HUD, PAUSE settings) are in File #1 only,
so File #2 should not be offered until they are ported. Release downloads already showed it as
not available; launchers built from a checkout still offered it.

**How:** `GameDefinition.FileTwoReady` (`launcher/GameCatalog.cs`, false for now) gates
`MainWindow.Playable`, so every launcher shows the File #2 case as "Not available yet"; the
setup guide, `--play file2` and the patch notes say the changes are still being ported. README
and `docs/RECOMPLAUNCHER.md` say the same. Set it true once File #2 has the changes.

**Checked:** cross-tests 2132, `check_reference.py`, the headless UI check from a checkout build
(359 checks; the File #2 case is dimmed and `--play file2` explains why).

## PR #27: Hybrid control layout (File #1)

**Why:** the Fixed camera played only with the Original tank controls. Hybrid gives it Modern's
buttons and modern movement, as in the PC version of the Resident Evil remake: push a direction
and the character goes that way on screen.

**How:**
- `runtime/input/modern_settings.h`: `layout=hybrid` (`Values::hybrid`, `layout_name`),
  `hybrid_fixed()` (Hybrid with the Fixed camera), and the panel's Control layout row cycles
  Original, Modern, Hybrid. `modern_active()` is also true for Hybrid with the Fixed camera.
- `runtime/input/modern_layout.h` (`Options::hybrid`, set by the bridge only with the Fixed
  camera): the D-pad is a full left-stick push while the stick is centred, the right stick passes
  through as the calls (centred while aiming, where the fixed-camera aim uses it), R3 passes
  through as Wait, and the camera's R3 handling is off. Sprint counts a D-pad walk as moving.
- `recomp/overrides/reo_hw_bridge.cpp`: `pad2LayoutOptions` sets `hybrid`; `pad2ApplyLayout`
  turns the keyboard's movement keys (D-pad bits from the key bindings) into the same push.
- `recomp/overrides/reo_hybrid_movement.cpp`: wraps o2 `6621F0`. For the player's character, with
  the camera-cut hold set (+0xFAA) and the stick within 35° of the remembered angle (+0xFA8), it
  passes the remembered angle in +0xF9A, calls the original and restores the stick angle; past
  35° it clears the hold. Off when `REO_NATIVE_ANALOG` takes the function.
- Launcher: `ControlLayout.Hybrid`, `HybridSummary`, the Hybrid Button map guide, the third picker
  item, the Fixed camera hint; `REO_CONTROL_LAYOUT=hybrid`. On the Button map, each binding's
  tooltip says what that PS2 button does in the chosen layout (`ControlLayout.ButtonAction`; for
  the keyboard only Hybrid's movement keys differ), the keyboard note follows the layout, and the
  hints point to How to play below the bindings.

**Checked:**
- layout check 119 (14 new: D-pad push, stick priority, calls, aim, R3, LB, sprint, settings
  text, panel cycle); cross-tests 2143; headless check 374 (the picker lists three layouts; each
  saves and shows its hint, guide, keyboard note and D-pad tooltip); `check_reference.py`.
- Runtime, Fixed camera, Kevin: the D-pad in Original turned in place (yaw −113 → 131 → 71 with
  no movement) then walked forward; in Hybrid each D-pad direction walked toward that screen
  direction at once (right, up, left, down: 47 units per half second each, no turning in place).
- Camera cut: stick right, then up-right (44° off) after the cut. Original turned the walk to the
  new direction (yaw −115 → −41); Hybrid kept it (yaw −115 throughout); the log shows the hold.
  A 89° change ended the hold at once.
- Hybrid buttons with the Fixed camera: Y opened the status screen, LT aimed and RT fired.

## PR #28: RE: Outbreak Enhanced naming, own data folder and license notices

- Product name: `Shell.axaml` (window title; the sidebar title is "Outbreak" over "Enhanced"), `App.axaml.cs`
  captions, `MainWindow.Import.cs`, `RecompLauncherSetup.cs`, `Updates.Package.cs`,
  `AutomaticAccount.cs` (DPAPI description only; decryption ignores it), the desktop csproj
  `Product`/`AssemblyTitle`, release titles in `release.py`, README/REQUIREMENTS/PATCH_NOTES titles,
  the release template, the How To Bible and the unshipped macOS tools (names and bundle ids).
- `HostNetworking.cs`: firewall rules are "RE Outbreak Enhanced server (TCP/UDP)"; the old
  "RE Outbreak Recomp" rules still satisfy `FirewallRulesPresent`, and adding rules deletes them.
- AppImage name `RE-Outbreak-Enhanced-Linux-x64-<tag>.AppImage` (was `x86_64`), the word
  RecompLauncher's own examples use; `recomplauncher.json`, workflows, docs and tests follow.
- Unchanged on purpose: `Outbreak.Launcher` file names, game window titles and code comments
  that name the game.
- Data folder: `PlatformPaths.DataFolderName` is `OutbreakEnhanced` (Linux, macOS);
  `Storage.Resolve` first calls `MoveLegacyHome`, which renames `OutbreakRecomp` beside it once
  (only when the new folder is missing and no launcher holds `.storage.lock`), then deletes the
  moved `game-source`; `Initialize`'s `Rebase` rewrites the saved paths. `PlatformCredentials`
  stores the keyring secret under `OutbreakEnhanced`, copying one saved under `OutbreakRecomp`.
  `DataFolderMoveTests` (cross-tests) cover the move; checked by hand with the built launcher's
  `--prepare` against a fixture folder (save kept, settings paths rewritten, build removed).
  The unshipped macOS tools use the new folder too.
- `LICENSES/`: Avalonia, MicroCom, Tmds.DBus, AppImage runtime (MIT), Inter (OFL-1.1),
  SkiaSharp/HarfBuzzSharp MIT and native third-party notices, ANGLE (BSD-3-Clause), LGPL-2.1 for
  the runtime's libfuse. `NOTICE.md` gains the edition's lineage and these rows;
  `test_every_launcher_package_has_a_license_notice` checks `packages.lock.json` against it.

## PR #29: v2.0.0 review, Low items: photo mode, controller navigation, focus pause, frame-time graph

The Low items of the v2.0.0 review sheet, in one PR.

- Data folder copied, not moved: `Storage.Resolve` no longer calls `MoveLegacyHome`.
  `Storage.LegacyCopySource` names the folder to copy (the legacy `launcher-location.json`
  choice when it is a valid, existing, non-nested folder, else `OutbreakRecomp`), only when
  `OutbreakEnhanced` does not exist yet. `App.axaml.cs` runs `Storage.CopyLegacyHome` behind a
  `StorageProgressWindow` before `Storage.Initialize`: it holds the old folder's `.storage.lock`
  (another launcher open: an IOException that says so, nothing created), copies through
  `CopyData` without `game-source`, `temp`, the server Pythons, `toolchains`, the locator and any
  link, and leaves the original. Cancel leaves both folders as they were and the copy runs at the
  next start. `DataFolderCopyTests` (renamed from `DataFolderMoveTests`): no legacy folder, the
  original kept, left-out folders, rewritten settings paths, once only, a locked folder refused,
  a chosen storage folder, links skipped.
- Runtime checks ignore controllers: `PlatformRuntime.ScriptedInputDevice` makes
  `GameSession` set `REO_LINUX_INPUT_DEVICE=keyboard` for `--runtime-check` routes on Linux
  (`REO_CHECK_CONTROLLERS=1` keeps controllers), and `linux_input.cpp` opens no SDL controllers
  in keyboard mode (`device=-2`). The Elite 2 workaround in ADDING_CHANGES.md is gone.
- Pause when the window loses focus: `Settings.PauseOnFocusLoss` (Game options > Single play;
  `Settings.PausesOnFocusLoss` is false online) sets `REO_PAUSE_ON_FOCUS_LOSS=1`.
  `reo_hw_bridge.cpp` `pad2PauseOnFocusLoss` (File #1) arms while the window has focus; once it
  loses it, it presses SELECT for 0.2 s when the game is in play (`pad2InPlay`), up to three
  tries a second apart, and stops when PAUSE is open (`[FOCUS-PAUSE]` lines). Focus comes from
  `GetForegroundWindow` on Windows and `linux_input::windowFocused()` on Linux.
- Frame-time graph: `reo::performance::FrameTimes` (120 frames in tenths of a millisecond, 60
  words) goes after the HUD words in the menu storage buffer (`present_menu.glsl`
  `frameTimesAt = 304`); bit 31 of the fps and frame-ms push words turns the counter and graph
  on. `present_native.frag` and `present_smaa_blend.frag` draw `frameTimeGraph` after the
  counter. The Linux presenter now measures (`Meter`, `FrameTimes`) like the Windows one, which
  fixes the empty counter on Linux. `performance_check.cpp` covers `FrameTimes`.
- Controller navigation: `GamepadNavigator` (core) turns `Controller.NavigationState()` (every
  connected XInput and DualSense pad, unmapped) into commands with edge detection, the left
  stick past half way along its stronger axis, and repeats at 400 / 110 ms;
  `GamepadNavigator.Nearest` picks the control in a direction (gap along the direction plus
  three times the sideways gap). `MainWindow.GamepadNavigation.cs` polls it from `Tick` for the
  active window (not while running, launching or capturing a binding): directions move focus
  among focusable, visible, enabled tab stops that are not template parts, sliders and open
  lists take left/right and up/down, A presses through the control's automation provider
  (toggle, invoke, selection, expand), B closes a list or dialog or opens Play, LB/RB move
  between the enabled sidebar sections. Avalonia's own XY focus did not move in the window
  (`TryMoveFocus` returned false), hence the search. Cross-tests and headless checks.
- Photo mode: `runtime/input/photo_mode.h` holds the state (on, session, the controller packed
  in one atomic word, the capture time and result). `modern_settings.h` adds the Photo mode row
  (shown when `photo_mode::available` and a modern camera is chosen); A on it starts photo mode,
  which keeps the controller (sticks blocked from the game) until B returns to the panel, and A
  asks for a photo; `tick` now takes the right stick too. While on:
  `reo_pause_modern_settings.cpp` skips the shared UI render callback o2 `6EC510` over PAUSE
  (its `6EC440` background is the dim red lines), `room_camera_adapter.cpp` `photo_frame` runs
  before each scene draw (`0x371BA0`, now always hooked in File #1 native mode) and
  publishes and replays the free view (`Binding::photo_step`: starts at `tps.pivot` / the last
  pose, stays within 600 units and in front of walls through `segment`), and restores the
  saved parameters on leaving. The presenters leave out the counter and `overlay_words` the
  HUD. `reo_bootstrap.cpp` wraps `diagnosticOutputRequested` / `diagnosticOutput`: the hint is
  hidden, then from 100 ms the next presented picture is saved as RGB PNG through raylib's
  `stbi_write_png_to_func` into `REO_PHOTO_DIR` (`LiveSettings.PhotoFolder`, `<data>/photos`;
  the Windows path is read in UTF-16), and given up after 2 s. Game options > Photo mode opens
  the folder.
- Stale labels: `Updates.DisplayName` ("2.0.0 RC1", unused) removed; the PR #28 heading above
  names that PR.
- Prepare release: `assemble` failed in `release.py attach` with "The AppImage is not
  executable" (run 51219235561), because `actions/download-artifact` does not keep file modes.
  `verify_appimage` takes `executable=False` from `attach`; `package_appimage` still requires
  the bit on the image it builds. `test_appimage_holds_the_linux_package_for_recomplauncher`
  now removes the bit before `attach` and checks that `verify_appimage` alone still refuses it
  (it needs `squashfs-tools`, so it runs in Linux validation; skipped locally without them).

`Shell.reference.json` (the launcher reference contract) has the new Game options copy and lists
`PauseOnFocusLoss`, `PhotosLabel` and `OpenPhotosButton`.

Checks: cross-tests (2184 passed), the headless launcher checks (383), `check_reference.py`, `modern_layout_check`
(139, 20 new for photo mode), `performance_check` (19), and Linux runtime checks:
`REO_CHECK_FPS_COUNTER=1` (`fps=60.0 frame_ms=16.7 graph=1`, the graph seen in a screenshot;
`controllers=0 device=-2`), and a photo mode route (`REO_CHECK_CAMERA=third`, a pad script
SELECT, R1, UP, CROSS, right stick, left stick, CROSS, CIRCLE, CIRCLE): the screenshots show the
room without PAUSE or its background, the view turning and moving, the saved PNG without the
hint, and PAUSE with the game's view after B. `REO_CHECK_PAUSE_ON_FOCUS_LOSS=1` with the window
losing focus during the intro: `[FOCUS-PAUSE] window has focus t=0.822; armed`, then at the start
of play `window lost focus t=44.695; pressing Select (attempt 1)` and `PAUSE open t=44.911`, and
the PAUSE screen in the next screenshot. The Windows presenter change (counter off in photo
mode), the Windows focus test and the UTF-16 photo path compile only on Windows (CI).

## PR #30: feature test guide

**Why:** the features of PRs #1 to #29 were each checked in their own PR, but nothing said how to
test them all again, for example before a release.

**How:** [../TESTING_FEATURES.md](../TESTING_FEATURES.md), linked from the docs index: setup and
fast checks, a 15-minute smoke test, steps and expected results per feature with the automated
check that covers it, and a checklist. A new feature adds its section and checklist row there.

**Checked:** every relative link and heading anchor resolves; the fast checks and
the netcode check run as written; names compared with the launcher's `Shell.axaml` and the check variables with
`IntegrationChecks.cs` and `GameSession.cs`. No code changed. Not done: following every manual
step in the game.

## PR #31: builds and checks stay within memory and disk

**Why:** on 2026-12-22 a 32 GB Linux machine ran out of memory while building and testing, and
`build-linux/` had grown to 492 GB. Every runtime check made a new data folder with its own 4 GB
copy of the disc (190 such folders), every build a new `parallel-gs-controls-<random>` folder, and
both build scripts started threads minus 2 compile jobs whatever the free memory. Players had the
same kind of growth: a session log folder per play, a Windows game copy per rebuild and a 10 GB
game source copy per release, none ever removed.

**How:**

- `tools/linux/build.py`: `available_memory` (`MemAvailable`, or `GlobalMemoryStatusEx` on
  Windows) and `choose_jobs`: threads minus 2, at most (free memory − 2 GiB) / 1.5 GiB, printed as
  `Compile jobs: N (…)`; `--jobs` still overrides. `fresh_folder` gives the graphics check one
  fixed, emptied folder and removes the old random ones. `tools/windows/build.py` uses both.
- `IntegrationChecks`: `--runtime-check` and `--service-check` share `build-<os>/checks/`
  (`Folder`; DIR where the checkout cannot be written, such as an AppImage), take `checks.lock`
  (one check at a time) and `Reset` its data folder except the disc import, game cache, session
  logs and server/tool setups, so each run starts with a fresh card and settings. DIR is optional
  and receives only `report.json`. The check plays from the game build's disc copy: it sets the
  import folder to `native-build.json`'s `data`, and `DiscImport.BuildImport` accepts an
  `import_iso.py` import of the same ISO (identity, every file present, the ELF's hash).
- `disc_imports` in `tools/linux/build.py` (used by the Windows script too): a git worktree
  building into its default folder keeps the disc import in the main checkout's
  `build-<os>/imports/`, so a checkout and its worktrees share one copy. `import_iso` accepts an
  import another build finished first. `HeadlessChecks`: the `REO_CHECK_ISO_FILE1` run uses
  `checks/headless-data` (reset except the import); other headless runs keep `DIR/data`.
- `GameSession.PruneSessions` keeps the newest 40 session folders (only `yyyyMMdd-HHmmss-fff`
  names). `GameImageCache` keeps the newest three game copies and never one whose game runs.
  `SourceGameBuild.RemoveOlderSources` removes older releases' unpacked sources once the new
  release's build succeeds. `DiscImportTests` removes its temporary folder.
- New `launcher/cross-tests/FolderGrowthTests.cs`. Docs: LINUX, BUILDING, LOCAL_BUILDS,
  SHARED-LAUNCHER, TESTING_FEATURES (new section and checklist row; no new folder per check),
  ADDING_CHANGES (`--parallel 6`), HOW_TO_BIBLE, LIVE_SLOWDOWN_CHECKER, the launcher README,
  CHANGELOG and PATCH_NOTES.
- Documentation pass over every feature: CONTRIBUTING.md gains "Builds and checks within memory
  and disk" and "What to update with a change"; the launcher README's page list adds the Audio,
  Game options, Texture packs, Launcher and Developer pages, the current Graphics options and
  controller navigation (and its broken "×" characters are fixed); ADDING_CHANGES section 5 adds
  the launcher README page list and the test guide; the docs index and tools README follow.

**Checked:** cross-tests (2189 passed, 5 new) and the headless launcher check (383). A full game
build in a fresh worktree printed `Compile jobs: 12 (16 threads, 20.7 GiB free memory; --jobs
overrides)` and left one `parallel-gs-controls` folder. Runtime checks: the fixed camera route
passed; a second check started meanwhile stopped with "Another check is using …" and made no
folder; then `REO_CHECK_CAMERA=third` with a report folder passed (300 camera frames). That folder
held only `report.json`, the disc import was reused (same `import.json` time), the memory card
was fresh, and `build-linux/checks` stayed at 4.0 GB. After the disc sharing: the worktree's
build (1 minute, incremental) recorded the main checkout's import in `native-build.json`, its
own two 4 GB copies were removed, and a runtime check passed playing from the main checkout's
copy (`importedData` in `launch.json`) with `build-linux/checks` at 2 MB; cross-tests 2191 (2 new
in `DiscImportTests`: a build's copy is used without another, a changed ISO's is not). Not run here: the Windows build script and
the Windows game-cache path (CI compiles them) and the `REO_CHECK_ISO_FILE1` headless build.

## PR #32: patch notes rewritten for each release

**Why:** Prepare release for `v2.0.0-alpha.2` stopped at its first step: "PATCH_NOTES.md has no
section for v2.0.0-alpha.2". The notes had to be a `## <tag>` section matching the version typed
into the workflow, and after alpha.1 shipped nothing started an alpha.2 section (PR #31 had added
its fixes under the released alpha.1 heading). Rather than keep every version in one file with a
heading that must match the tag, the file now holds only the next release's notes.

**How:**

- `tools/release/release.py`: `release_notes` is the whole of `PATCH_NOTES.md`; it refuses an
  empty file and any version heading (the release title and the launcher add the version).
  `check_notes_are_new` (in `prepare`, before anything is built) reads the newest published
  release other than this tag (`published_with`, its body up to `BUILT_FROM`) and stops a publish
  run whose notes are the same; a validate-only run warns. `.github/workflows/release.yml` gives
  that step the workflow token.
- Launcher: `PatchNotes.ForVersion` heads the notes with the launcher's version
  (`Updates.BuildLabel`), `##` and `###` are both section headings, and the Patch notes window
  has **Older versions**, which opens the Releases page.
- Both platforms take this release's notes: `package_platform` (the Windows and Linux packages;
  the AppImage is made from the Linux one) runs the same notes check as `prepare`, and the
  headless check, which Prepare release runs on each extracted package, fails when the
  launcher's embedded notes differ from the `PATCH_NOTES.md` beside it.
- Checks keep their data in `tmp/checks/`: `build-linux/` in the main checkout had grown from
  5.7 to 11 GB with a branch cut before PR #31 (a `check-medium1` report folder with its own
  4.2 GB data folder). `IntegrationChecks.Folder` is now `tmp/checks` in the checkout, ignored by
  git (`/tmp/` in `.gitignore`; the check also writes `tmp/.gitignore` with `*`, so a branch
  older than this one does not list it either), falling back to DIR where the checkout cannot be
  written (the AppImage). A git worktree uses its main checkout's folder
  (`PlatformPaths.MainCheckout` reads `.git` and `commondir`, like `disc_imports` in build.py).
  It keeps the slow-to-make setups but only the last check's session logs (no `sessions` in
  `Kept`), and its lock makes one check at a time per checkout and its worktrees. `RemoveOldFolder` deletes a
  `build-<os>/checks` left by PR #31. The headless check's launcher data moves there as well
  (`headless-<process id>`, removed by a later run; `headless-data` for the disc build), so its
  DIR receives only the report and screenshots. The check prints `Check folder: …`.
- Workflow: ADDING_CHANGES section 1, CONTRIBUTING and the How To Bible (section 9) give every
  change six steps: branch, change, `CHANGELOG.md`, `PATCH_NOTES.md` only for a new release,
  `README.md` for new features, PR.
- `PATCH_NOTES.md` is alpha.2's notes: the two fixes from PR #31, Older versions, and the
  rebuild note. Earlier versions' notes stay on their GitHub releases and in git history.
- Docs: CI, the How To Bible (release section, Example B, the what-to-update table, the release
  checklist), `.github/RELEASE_TEMPLATE.md`, README, REQUIREMENTS, the launcher README, the test
  guide, ADDING_CHANGES, CONTRIBUTING and CHANGELOG.

**Checked:** release tests (33, with whole-file notes, version headings refused, repeated notes
found in the newest published release and refused when publishing, and both platform packages
refusing stale notes and shipping this release's); `release.py prepare` with
the workflow's settings for `v2.0.0-alpha.2`; launcher cross-tests (2193, 2 new in
`PatchNotesTests`); the headless launcher check (the window's version heading, Older versions,
and the embedded notes equal to the checkout's `PATCH_NOTES.md`). Check folder: a runtime check
run from a worktree passed printing the main checkout's `tmp/checks`, removed the worktree's old
`build-linux/checks`, and wrote nothing under `build-linux/`; `git status` listed no `tmp/` in
either checkout; two headless checks passed (385) with only the report and screenshots in their
folder, the second removing the first's `headless-<id>` data. Cross-tests: 2196 passed (3 new for
`MainCheckout`).

## PR #33: v2.0.0 review, Medium 1: latency, frame pacing and the camera-tied control layout; v2.0.0-alpha.3 notes and the full test guide

Medium 1 of the v2.0.0 review sheet (latency and frame pacing), with what the user found
testing PR #29: the 30 FPS cap always read 60, the modern cameras dip, the control layout
should follow the camera, and feature explanations should drop their "File #1" label.

- **FPS counter counts pictures**: the counter counted presents, and the presenter presents at
  every guest vblank whatever the game does, so the 30 FPS cap (each frame shown for two
  refreshes) read 60. `reo::performance::PictureCounter` (`runtime/gs/performance.h`) counts a
  present when its display buffer (`warp::scanout_fbp`) differs from the last one, or on
  Windows when the camera warp redrew the repeat (`warpApplied_`). Both presenters feed it to
  `Meter` and `FrameTimes`. The FPS cap was saved correctly all along (the user's settings had
  30). `performance_check` covers held, alternating and warped frames (24 checks).
- **30 FPS cap is the original game on Windows**: `GraphicsOptions` sets `REO_CAMERA_WARP=0` at
  the 30 cap; with the warp a modern camera showed 60 pictures a second at 30 updates. Caps of
  60 and above keep it. Linux has no warp, and 120/150/Unlimited present nothing extra there
  (`presentRepeat` is Windows-only); the FPS cap tooltip now says so.
- **Modern camera dips, measured** (`REO_CHECK_FPS=60`, 1×, 40 s, J's Bar): Fixed 55.1 updates a
  second, 168 held at 30, DMA-done wait p50 10.9 ms, 2.65 ms of game CPU an update; Third
  person 49.3, 360 held, 11.3 ms, 3.53 ms, so the dips happen without 4× or a pack. The new
  `REO_CAMERA_PROFILE=1` probe (`room_camera_adapter.cpp`, `[CAMERA-PROFILE]` every 600 frames;
  runtime checks pass it through) puts the camera hook at 0.18–0.25 ms a frame, most of it the
  room-geometry segment tests (about 6 a frame). The time goes to drawing the wider view
  (VIF1/VU1 about 7.5 ms a transfer against 6.5 with the fixed camera), so the fix belongs to
  the sheet's High frame-rate item; nothing here changes it.
- **The camera decides the control layout**: `ControlLayout.Offered`, `ForCamera`, `FixedChoice`
  and `Sync`, and `Settings.FixedCameraLayout`. The Controls page enables only the layouts the
  chosen camera offers (Modern alone and locked with Third or First person; Original and Hybrid
  with Fixed), shows why under the picker (`ControlLayoutCameraNote`), and the camera page calls
  `ShowControlLayoutForCamera` on every change. A saved Modern with Fixed becomes Hybrid.
  `ControlLayout.Environment` takes the camera that actually runs (a build without the modern
  camera plays the Fixed camera's layout). `LiveSettings` sends `fixed_layout=` and keeps it.
  In game, `modern_settings::Values::fixed_hybrid` replaces `modern` and `hybrid`:
  `modern_active` is `camera || fixed_hybrid`, the Control layout row switches Original and
  Hybrid with Fixed and stays Modern otherwise ("Third/First person use Modern" while it is
  selected), and the Camera row switches the layout with it. `ControlLayoutTests`,
  `KeyboardInputTests`, the headless check and `modern_layout_check` (142) cover it.
- **Flip to present (sheet item 1)**: the runtime takes the scanout right after the game's
  VBLANK_START handlers flip the display buffer (`dispatchVblankStartAndCapture`), 0.05 ms p50
  before the game thread returns from its frame wait, and presents 0.2 ms later. The "about
  15 ms" came from `tools/play_timing/report.py` taking the first scanout after the flip time,
  the next vblank's; its render and input latency were one refresh too long (PR #14's 48.4 and
  32.1 ms are about 31.7 and 15.4). It now takes the scanout of the vblank that ended the wait
  (within 2 ms before the flip). The FIFO swapchain with 3 images stays: a shorter queue would
  block the GS worker thread, and the display side cannot be timed without present timing.
- **Windows pad feeder (sheet item 2)**: `pad2WaitForVblank` waits for the game's vblank counter
  (`0x294170`, File #2 `0x34d0c8`, as `reo_game_rate::vblanks_at`) from 13 ms after the last pass,
  polling every millisecond up to 20 ms, instead of a free-running 16 ms sleep; without guest RAM
  it sleeps 16 ms as before. Compiled by Windows CI; not run on Windows.
- **Item menu at 60 fps (sheet item 3), measured at 1× only**: with the menu open and the cursor
  moving (60 fps check, 1×, no pack): 58–60 updates a second, no holds, 2–3.5 ms of vsync slack.
  The menu doubles the VIF1 transfers (8,640 against 4,507 in 40 s) while processing time stays
  about the same (30.3 against 29.3 s), so its uploads are small and batching them would save
  little. No code change. PR #14 measured the menu at 4× with a pack (39% late frames, then a
  steady 30); that case is not rechecked yet: the 4× run stopped before the game window opened
  because the desktop had locked, so the sheet item stays open until it is.
- **No "File #1" labels on feature explanations**: Shell.axaml hints (Game options, photo mode,
  pause on focus loss, HUD, partner chatter, two Developer rows, the FPS cap tooltip), the Fixed
  camera hint, README (Games column, headings and their anchors), PATCH_NOTES, CHANGELOG's 2.0
  entries, CONTROL_LAYOUT.md, MODERN_CAMERA.md and TESTING_FEATURES.md. The supported disc,
  File #2 not being available, build scripts, code comments and the reverse-engineering notes
  keep it. The Game options note says the settings are on the in-game MODERN SETTINGS page.
  `Shell.reference.json` follows.

- **Photos in their true colours**: the user's photos came out blue. Both presenters copy their
  swapchain image for photos and `REO_GPU_SHOT_EVERY_SECONDS` shots: Windows' DXGI target is
  always `VK_FORMAT_B8G8R8A8_UNORM`, and Linux takes the surface's first BGRA or RGBA format
  (BGRA on AMD with Mesa), while `reoSavePhoto` and `reoWriteBmp` read RGBA. The presenters now
  hand back RGBA: `reo::photo_mode::bgra_to_rgba` (`runtime/input/photo_mode.h`) swaps red and
  blue when the copied image is BGRA. Screenshots from earlier runtime checks have the two swapped.

- **Merged with main** (PR #31 and PR #32): the conflicts were CHANGELOG (both sets of entries
  kept), README (this branch's What's new table without the Games column, with PR #32's Patch
  notes row), ADDING_CHANGES (the screenshot row in `tmp/checks/`, with the colour note),
  PATCH_NOTES and this file. References to this PR, written as PR #31 before the memory work took
  that number, now say PR #33.
- **v2.0.0-alpha.3 notes**: `PATCH_NOTES.md` is rewritten as alpha.3's notes (controls, graphics,
  fixes, launcher, known issues, the rebuild), as PR #32's workflow asks of a release's PR.
- **The test guide covers everything** (`docs/TESTING_FEATURES.md`, about 1,060 lines): section 1
  *This release* (alpha.3's changes linked to their tests, and the first update from alpha.2);
  section 4 *Every launcher page and setting*, page by page from `Shell.axaml` and the launcher
  README (display, rendering, audio, controls, memory cards, co-op, cheats, mods, launcher,
  developer and log settings, the bug capture and `--play`); section 13 *Every bug fix*, from
  each PR here, with steps for button mashing (PR #9), non-English paths, a bad texture pack zip,
  a graphics driver failure and a background bug capture (PR #16). Also the update from the
  previous release, name and license notices (PR #28), feature texts, Cancel setup, every camera
  setting, every MODERN SETTINGS row, the first-person aim view, HUD values staying on the
  player, and the checklist (58 rows). Sections are renumbered; nothing linked to their anchors.
  The release checklist (How To Bible, its docs checklist, ADDING_CHANGES step 4, CONTRIBUTING)
  rewrites section 1 with each release's notes; the docs index describes the guide; the launcher
  README drops a "File #1" qualifier.
- **Where Build game puts the game** (asked for after the PR opened): a README table under *Where
  your data lives*, from `SourceGameBuild.SourceRoot` (`src/<first 8 of the archive id>` on
  Windows, `game-source/<16>` on Linux), `build.py`'s default `build-<os>/` and its
  `game/recomp/reo_recomp(.exe)`, `launcher-build.log`, `disc_imports` (a package's build keeps its
  own `imports/`), the Windows downloads (`PortablePython` in `data/tools/`, `build.py --tools`
  defaulting to `build-windows/tools/`), `DiscImport`'s `imports/file1/` and `GameImageCache`'s
  `game-cache/` (Windows only). Checked against an alpha.2 release build on Linux
  (`~/.local/share/OutbreakEnhanced/game-source/ae591d97358f2f7a/build-linux/`, whose
  `native-build.json` names that program). REQUIREMENTS, LINUX, LOCAL_BUILDS, the How To Bible,
  the launcher README and the test guide link to it.

**Checked:** cross-tests, `--headless-check` (388), `check_reference.py`, `modern_layout_check`
(144), `performance_check` (24), the game built on Linux, 60 fps runtime checks at 1× (fixed,
third person, item menu), the 30 FPS cap with the counter on (`fps=30.0 frame_ms=33.3`), and the
photo mode check (the photo and the screenshots in warm colours, red above blue). Not checked:
the item menu at 4× with a pack, Windows (the feeder, the warp at the 30 cap, the picture count
with the warp, photo colours), File #2, and display-side latency.

## PR #35: one disc copy and no download history

The user found the new data folder at 12.8 GB where the old one had been about 5 GB. A scan of
every file by content found the disc stored twice (4.07 GB) and the downloaded libraries keeping
their whole git history (719 MB).

- **One disc copy**: a release package's **Build game** first imports the disc for the launcher
  (`DiscImport.Ensure` into `imports/file1/<id>/data`), then ran `build.py --iso`, which imported
  it again into `game-source/<id>/build-linux/imports/`, although the build reads only the game
  program and the `BIN` overlays. `tools/linux/build.py` and `tools/windows/build.py` take
  `--disc DIR`, an already imported disc folder: `imported_disc` checks the program's SHA-256
  against `GAMES["file1"]` and that a `BIN` folder is there, and the build uses it as it is
  (`native-build.json` `data` names it). `SourceGameBuild.Arguments` passes it only in a release
  package, from `ImportedData` (the program's folder of the `ImportedDisc` that `PrepareGame`
  returned; none for a game PAK); a checkout keeps its own copy, which its worktrees and runtime
  checks share (`disc_imports`, PR #31). Both callers pass it: `MainWindow.Import` and
  `RecompLauncherSetup`.
- **No download history**: `prepare()` (`tools/macos/build.py`, shared by the Linux and Windows
  builds) cloned each dependency whole. `fetch_pinned` makes a new checkout with `git init`, a
  `--depth 1` fetch of the pinned commit and a detached checkout, falling back to a full fetch if
  the server refuses one commit. Granite and its submodules are fetched with `--depth 1`.
  PS2Recomp's FetchContent cloned raylib, fmt and rabbitizer with their history (raylib's 416 MB);
  `FETCHED` pins the commits of the tags it names (5.5, 12.1.0, 1.14.3), `prepare_dependencies`
  fetches them beside toml11 and `fetched_options` hands them to CMake as
  `FETCHCONTENT_SOURCE_DIR_*` (also in the Windows and cross-compile configures). libdwarf was
  already shallow. Existing checkouts keep their clones; new ones (every release's fresh source)
  are shallow.
- **Free space**: the Play page check (`SetupSpace`), its warning, the setup guide and
  REQUIREMENTS ask for about 8 GB instead of 10 GB.
- Docs: README (where Build game puts the game), REQUIREMENTS, the How To Bible, LINUX,
  LOCAL_BUILDS, the test guide (section 1, the new test, the bug-fix row and the checklist),
  PATCH_NOTES (alpha.3) and CHANGELOG.
- **A test for every feature and fix** (asked for while this PR was open): the test guide was
  compared with every section of this file, PR #1 to PR #35, against
  [Ninjacornix/reo](https://github.com/Ninjacornix/reo) (the fork shares upstream's `develop` up
  to `73125fdd`, 17 December; upstream's later commits are not in this fork). Every
  feature and fix now has a section of its own named with its PR: grouped sections are split
  (camera modes, the Modern layout's PR #7, #8 and #12 parts, Auto aim and Quick shot, texture
  packs and the scaling, sharpening and dithering options, picture options and overlays, the FPS
  counter, session recording and input timing, online play and quality of life). Section 13 has a
  test for each of its 50 fixes, newest first, and its table indexes them; fixes only maintainers
  see are marked. Section 14 holds the release, CI and check tools (manual releases, `--check`,
  `--cross`, validation workflows, the AppImage build, package notes, worktree disc sharing and
  the runtime check variables). The checklist has one row per section (160). The launcher build
  check and the RecompLauncher test now write under the gitignored `tmp/`, not `build-linux/`
  (the RecompLauncher one made a 5 GB data folder there). CONTRIBUTING, ADDING_CHANGES, the How
  To Bible's what-to-update table and the docs index say each new feature and fix gets its own
  section.

**Checked:** `tools/local_build` tests (the 9 new ones in `test_build_dependencies.py`), the
launcher cross-tests (2210 passed), and a Linux release package of this branch made locally
(`release.py package`), extracted and run through the headless launcher check with the disc
(`REO_CHECK_ISO_FILE1`, `REO_CHECK_REBUILD=1`): **Build game** and **Rebuild game** passed (395
checks). Its data folder came to 5.3 GB: the disc copy in `imports/file1/` (4.0 GB) and the built
game source (1.3 GB, where alpha.2's was 5.9 GB), with no `imports` folder in the build,
`native-build.json` `data` naming the launcher's copy, and one commit in every fetched library
(seven `--depth 1` fetches, no full-fetch fallback; their `.git` folders went from 719 MB to about
120 MB, raylib's from 416 MB to 40 MB). Not checked: Windows (the shallow fetches with MinGit,
`--disc` in its build) and RecompLauncher's setup step. The test guide: every in-page anchor (147
links) and relative link resolves, no heading is repeated, every section outside the page tour has a
checklist row, and every fix section is in section 13's table.
