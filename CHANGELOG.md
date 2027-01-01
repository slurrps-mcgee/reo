# RE: Outbreak Enhanced changelog

## Unreleased

- **A test for every feature and fix**: [docs/TESTING_FEATURES.md](docs/TESTING_FEATURES.md) gives every feature and every bug fix from PR #1 to PR #35 (with igorgum's online work from PR #1) a section of its own, named with its PR. Sections that grouped several PRs are split (camera modes, controls, aiming, texture packs, graphics, performance, online play), and section 13 has a test for each of its 50 fixes, indexed by its table; maintainers' release, CI and check tools have theirs in section 14. The checklist has one row per section (160 rows). The launcher build check and the RecompLauncher test write under the gitignored `tmp/` instead of `build-linux/`. CONTRIBUTING, ADDING_CHANGES, the How To Bible and the docs index say each new feature and fix gets its own section.
- **One disc copy and no download history**: a release package's **Build game** imported the disc twice, once for the launcher (`imports/file1/`) and again for the build (`game-source/<id>/build-linux/imports/`, 4 GB more), although the build reads only the game program and the `BIN` overlays. `tools/linux/build.py` and `tools/windows/build.py` take `--disc`, an already imported disc folder (`imported_disc` checks the program's SHA-256 and the `BIN` folder), and the launcher passes its own copy in a release package (`SourceGameBuild.Arguments`); a checkout keeps its own copy, shared by its worktrees. Dependencies are fetched at their pinned commits only (`fetch_pinned`, submodules with `--depth 1`), and raylib, fmt and rabbitizer, which PS2Recomp's CMake cloned with their whole history (raylib's about 400 MB), are fetched at the commits of the tags it names (`FETCHED`). A built game source takes about 1.3 GB instead of about 6 GB, and the Play page and setup guide ask for about 8 GB free instead of 10 GB.
- **Where Build game puts the game**: the README's data section gains a table of every folder **Build game** uses inside the data folder on Windows and Linux: the unpacked game source (`src/<8>` or `game-source/<16>`, named by the SHA-256 of `build-inputs.zip` or `game-source.zip`), the build (`build-windows/` or `build-linux/`), the game program (`game/recomp/reo_recomp(.exe)`), the full log (`launcher-build.log`), the build's disc copy, the Windows tool downloads (Python in `data/tools/`, the compiler and the rest in `build-windows/tools/`), the launcher's own disc copy (`imports/file1/`) and the Windows game copies (`game-cache/`). REQUIREMENTS, LINUX, LOCAL_BUILDS, the How To Bible, the launcher README and the test guide (Build the game) give the program and log paths and link to it.
- **Patch notes for v2.0.0-alpha.3**: `PATCH_NOTES.md` is rewritten as alpha.3's notes: the control layout following the camera, the Windows controller read, the FPS counter and the 30 FPS cap, photo colours, the feature texts, the modern camera dips as a known issue, and the rebuild after updating.
- **The test guide covers everything**: [docs/TESTING_FEATURES.md](docs/TESTING_FEATURES.md) gains section 1, *This release* (alpha.3's changes with links to their tests, and what to check on the first update from alpha.2), section 4, *Every launcher page and setting* (Play, Game files, Graphics, Audio, Controls, Game options, Memory cards, Co-op, Cheats, Mods, Texture packs, Launcher, Developer and Log, the settings the launcher had before this edition included), and section 13, *Every bug fix* (each fix with the test that confirms it, and steps for those that had none: button mashing, paths with non-English letters, a bad texture pack, a graphics driver failure, a bug capture in the background). It also tests the update from the previous release (the game rebuilt, the old game source removed), the name and license notices, the feature texts, cancelling a build, every camera setting and every MODERN SETTINGS row; the smoke test follows the camera-tied layout, and the checklist has a row for each. A release's PR rewrites section 1 with its patch notes (How To Bible release checklist and docs checklist, ADDING_CHANGES, CONTRIBUTING).
- **Photos came out blue**: the presenters copy their swapchain image, which is BGRA on Windows (the DXGI target) and on Linux when the surface lists BGRA first (AMD with Mesa does), but photos and `REO_GPU_SHOT_EVERY_SECONDS` shots were written as RGBA, so red and blue were swapped. Both presenters now return RGBA (`reo::photo_mode::bgra_to_rgba` when the copied image is `VK_FORMAT_B8G8R8A8_UNORM`); `modern_layout_check` covers the swap.
- **Input a frame sooner on Windows**: the pad feeder, which reads XInput on its own thread, slept a free-running 16 ms between passes, so a press waited about 8 ms on average to be read and then again for the next update. It now waits for the game's own vblank counter (polled every millisecond from 13 ms after the last pass, at most 20 ms), so the pad is read as the update that uses it starts, as Linux does after its window thread's poll (`pad2WaitForVblank` in `reo_hw_bridge.cpp`). Before the game runs it keeps the 16 ms sleep. Not run on Windows yet (compiled by Windows CI).
- **Latency report counted one refresh too many**: `tools/play_timing/report.py` matched each flip with the first presenter scanout after it, but the runtime takes the scanout right after the game's VBLANK_START handlers flip the display buffer, 0.05 ms before the game thread returns from its frame wait. Every render and input latency it printed was one refresh (16.7 ms at 60 fps) too long; it now takes the scanout of the vblank that ended the wait. A 60 fps check: render latency p50 33.2 ms became 16.5 ms. The review's "flip to present takes about 15 ms" was this: the presenter shows a flipped frame about 0.2 ms after the guest vblank. The FIFO swapchain (3 images) is unchanged: a shorter queue would block the GS worker thread, which already limits the modern cameras.
- **Item menu at 60 fps, measured at 1×**: with the menu open and its cursor moving (J's Bar, 1×, no pack, 60 fps check), the game kept 58–60 updates a second with no 30 Hz holds and 2–3.5 ms to spare each vblank. The menu doubles the VIF1 transfers but their processing time barely changes, so batching them would save little; nothing changed in code. Not rechecked yet at 4× with a texture pack, where PR #14 measured the menu holding a steady 30.
- **The camera decides the control layout**: Controls > Control layout offers only what the chosen camera plays. Third and First person play **Modern** (the picker shows it and cannot change); the **Fixed** camera offers **Original** or **Hybrid**, and choosing it brings back the last of the two used with it (new `Settings.FixedCameraLayout`; a saved Modern with Fixed becomes Hybrid). `ControlLayout.Sync` keeps `ControlLayout` in step with the camera, and `ControlLayout.Environment` sets `REO_CONTROL_LAYOUT` from the camera that actually runs (a build without the modern camera plays the Fixed camera's layout). In game the MODERN SETTINGS page follows the same rule (`runtime/input/modern_settings.h`: `fixed_hybrid` replaces the `modern`/`hybrid` flags; the Camera row switches the layout with it; the Control layout row switches Original and Hybrid with Fixed and stays Modern otherwise, with a "Third/First person use Modern" note). The settings text gains `fixed_layout=original|hybrid`. Camera page hints, the layout summaries, README, CONTROL_LAYOUT.md and MODERN_CAMERA.md say so.
- **The FPS counter counts new pictures** (both presenters): it counted every present, so the 30 FPS cap, which shows each frame for two refreshes, read 60. `reo::performance::PictureCounter` counts a present when its display buffer differs from the last one, or (Windows) when the camera warp redrew a repeat; the count, frame time and graph use pictures. The overlay legend says so. `performance_check` covers held, alternating and warped frames.
- **The 30 FPS cap is the original game on Windows**: it sets `REO_CAMERA_WARP=0`, so repeats are shown as drawn instead of warped to a newer camera (which gave 60 distinct pictures at 30 updates). Caps of 60 and above keep the warp. Linux has no warp, so nothing changes there.
- **Modern camera timing probe**: `REO_CAMERA_PROFILE=1` prints `[CAMERA-PROFILE]` every 600 frames with the camera hook's host time (evaluation, third-person override, the room-geometry segment tests, replay, outputs); runtime checks pass it through. Measured: 0.18–0.25 ms a frame, so the hook is not what slows the modern cameras (see the review sheet's High frame-rate item).
- **No "File #1" labels on feature explanations**: launcher hints (Game options, photo mode, pause on focus loss, HUD, partner chatter, the Fixed camera hint, the FPS cap tooltip, two Developer rows), README (the What's new table's Games column, section headings and their links), the launcher README's page list, patch notes and this changelog describe features without it, since File #2 gets the same features. Notes about the supported disc, File #2 not being available yet and the builds stay. The Game options note now says its settings are on the in-game MODERN SETTINGS page.
- **Checks keep their data in `tmp/checks/`**: `--runtime-check`, `--service-check` and the headless check's launcher data use `tmp/checks/` in the checkout, ignored by git (`/tmp/` in `.gitignore`, and a `tmp/.gitignore` the check writes for older branches), instead of `build-<os>/checks/` (`IntegrationChecks.Folder`, printed as `Check folder: …`). A git worktree uses its main checkout's folder. It keeps only the last check's logs and screenshots, one check runs at a time per checkout, an old `build-<os>/checks` folder is removed, and a headless check's folder receives only its report and screenshots.
- **Workflow**: [ADDING_CHANGES.md](docs/development/ADDING_CHANGES.md), [CONTRIBUTING.md](CONTRIBUTING.md) and the How To Bible give every change the same six steps: create a branch, make the changes, log them in `CHANGELOG.md`, log them in `PATCH_NOTES.md` only when a new release is being done, log new features in `README.md`, create the PR.
- **Patch notes are rewritten for each release**: `PATCH_NOTES.md` holds only the next release's notes, with no version headings, and Prepare release publishes the whole file (`release.py` `release_notes`). The run's first step stops when the file is empty or has a version heading, and a publish run also when the notes match the newest published release's (`check_notes_are_new`, with the workflow token; validate-only warns). The launcher's Patch notes window heads the notes with its own version (`PatchNotes.ForVersion`) and adds **Older versions**, which opens the Releases page. The Windows and Linux packages (and the AppImage) ship the file and their launchers embed it: `release.py package` checks the notes on both platforms, and the headless check of each extracted package fails if the launcher's notes differ from the shipped `PATCH_NOTES.md`. Prepare release had stopped for v2.0.0-alpha.2 ("PATCH_NOTES.md has no section") because nothing started that version's section after v2.0.0-alpha.1 shipped; the file is now alpha.2's notes.
- **Builds and checks no longer run away with memory or disk** (Windows and Linux): `tools/linux/build.py` and `tools/windows/build.py` run one compile job per thread but two, and fewer when free memory is short (about 1.5 GB a job, 2 GB left free), and print the number (`--jobs` still overrides); before, they always started threads minus 2, which could run a busy 32 GB machine out of memory. The graphics check output is one `parallel-gs-controls` folder, emptied each build, instead of a new random folder per build (old ones are removed). `--runtime-check`, `--service-check` and the `REO_CHECK_ISO_FILE1` headless build share one folder, `build-<os>/checks/`, instead of a new data folder with a 4 GB copy of the disc for every report folder, and runtime checks play from the game build's own disc copy (the launcher accepts a build's import, `DiscImport.BuildImport`); a git worktree's build uses its main checkout's disc copy (`build-<os>/imports/`), so a checkout and all its worktrees keep one copy; each run starts with a fresh memory card and settings, and only one check runs at a time. The launcher keeps the newest 40 session logs, the newest three Windows game copies (`game-cache`), and, once a new release's build works, only that release's unpacked game source (each copy was about 10 GB once built). The disc import test removes its temporary folder.
- **Contributor docs**: [CONTRIBUTING.md](CONTRIBUTING.md) says how to build and run checks within memory and disk and what to update with each change; the [launcher README](launcher/README.md) describes every page (Audio, Game options, Texture packs, Launcher and Developer were missing) and controller navigation.
- **Feature test guide**: [docs/TESTING_FEATURES.md](docs/TESTING_FEATURES.md) says how to test every feature by hand (steps and what to expect) and which automated check covers it, with a 15-minute smoke test and a checklist to copy.
- **Photo mode**: PAUSE > MODERN SETTINGS > **Photo mode**, with the Third or First person camera. The game stays paused; the PAUSE screen and its dimmed, lined background go away (the shared UI render callback o2 `6EC510` is skipped over PAUSE), and a free camera starts at the current view: the left stick moves along the view, the right stick looks (Invert vertical look applies), LB and RB go down and up, within 6 m of the character and in front of walls (the camera's own segment test). The game still draws the room every frame behind PAUSE with the last view, so the modern camera's scene draw hook publishes the free view before each draw, and puts the game's view back on leaving. A saves the picture as presented, with the picture options and screen overlay but without the hint, FPS counter, HUD or crosshair, as `photo-YYYYMMDD-HHMMSS.png` in `<data>/photos` (`REO_PHOTO_DIR`; the presenters' final-image capture, on Windows and Linux); B goes back to the panel. Game options > Photo mode > Open folder opens the folder. `runtime/input/photo_mode.h`; 20 new `modern_layout_check` cases; a scripted runtime check turned and moved the view, saved the PNG without the hint and brought PAUSE back.
- **Controller navigation in the launcher**: any connected controller moves around the launcher (Steam Deck, TV). The D-pad or left stick moves the focus to the nearest control in that direction (again after 400 ms held, then every 110 ms), A presses the focused control (buttons, switches, lists, sections), B closes an open list or a dialog, or goes back to Play, and LB / RB go to the previous or next section; on a slider left and right change the value, and in an open list up and down pick an entry. Off while a game runs, while launching and while Controls waits for a button. `GamepadNavigator` (cross-tests) and headless checks.
- **Pause when the window loses focus** (Game options > Single play, off by default): switching to another window during single play opens the game's PAUSE screen (`REO_PAUSE_ON_FOCUS_LOSS=1`: Select is pressed once in play, up to three tries a second apart); if a door, a cutscene or another screen is up, PAUSE opens when it ends. Online games keep running. `REO_CHECK_PAUSE_ON_FOCUS_LOSS=1` turns it on for runtime checks.
- **Frame-time graph, and the FPS counter on Linux**: Graphics > More options > FPS counter also draws the last 120 frame times as bars under the count (green up to 17.5 ms, yellow up to 34 ms, red above; guides at 16.7 and 33.3 ms), from `reo::performance::FrameTimes` in the menu storage buffer after the HUD words. The counter now works on Linux too, where it showed nothing because the Linux presenter took no readings (checked in a runtime check: `fps=60.0 frame_ms=16.7 graph=1`). `REO_CHECK_FPS_COUNTER=1` turns it on for runtime checks.
- **Runtime checks ignore controllers** (Linux): `--runtime-check` routes play with the keyboard alone (`REO_LINUX_INPUT_DEVICE=keyboard`, and the game no longer opens SDL controllers in keyboard mode), so a connected pad cannot steer a check. `REO_CHECK_CONTROLLERS=1` keeps them.
- Stale labels: the unused `Updates.DisplayName` ("2.0.0 RC1") is removed, and [CHANGES.md](docs/development/CHANGES.md)'s PR #28 heading names what that PR did.
- **Prepare release assembles again**: the `assemble` job refused the Linux AppImage ("The AppImage is not executable"), so no release could be published. The AppImage reaches it through `download-artifact`, which drops file modes, and release assets carry none; `release.py attach` now checks the runtime, files and manifest without the executable bit, which `release.py appimage` still sets and checks where it builds the image.
- **Patch notes and README brought up to date**: the patch notes open with RE: Outbreak Enhanced as its own edition and describe the Original, Modern and Hybrid layouts (the Fixed camera plays with Original or Hybrid); the README's title text, What's new table (Hybrid, RecompLauncher, the setup guide), Getting started and credits follow, and the top-level documents carry the RE: Outbreak Enhanced name in their titles.
- **Own data folder**: Linux (and macOS) data lives in `OutbreakEnhanced` instead of the upstream port's `OutbreakRecomp`. The first start copies an existing `OutbreakRecomp` folder there once, with settings, saves and imported discs, behind a progress window, and leaves the original for the upstream port and 1.x installations (if that launcher had moved its data to a chosen storage folder, that folder is copied). The compiled game, temporary files, server and toolchain setups and links are left out, and the game is compiled again. Another launcher holding the folder open stops the copy with a message; cancelling copies nothing and tries again next start. The Linux keyring entry for the online account is renamed too; a password saved by an earlier version is carried over. Windows (`data` beside the launcher) and RecompLauncher installs are unchanged.
- **RE: Outbreak Enhanced is its own edition**: the launcher window, sidebar, dialogs, update messages, Windows file details, release titles and documentation use the name RE: Outbreak Enhanced. The Linux AppImage is now `RE-Outbreak-Enhanced-Linux-x64-<tag>.AppImage`, matching the zips. Windows firewall rules for hosting are renamed; rules from earlier versions still count, so hosting does not ask for administrator approval again.
- **License notices for everything the launcher bundles**: Avalonia, the Inter typeface, SkiaSharp/HarfBuzzSharp with their native libraries, ANGLE, Tmds.DBus, MicroCom and the AppImage runtime now have their licenses in `LICENSES/` (and in the Windows `THIRD-PARTY-NOTICES.txt`). NOTICE.md states this edition's history as a modified version of Ninjacornix/reo, and a release test fails if a launcher package has no notice.
- **Hybrid control layout**: Controls > Control layout and the in-game MODERN SETTINGS page now offer Original, Modern and **Hybrid**. With the Fixed camera, Hybrid uses Modern's buttons and drops tank controls: the D-pad becomes a full left-stick push, so it moves by screen direction through the game's own analog movement, the right stick makes the calls (and turns the aim while aiming), R3 is the Wait call, and the keyboard's movement keys move by screen direction too. Through a camera cut the walk is held while the stick stays within 35° of where it was (the game's own hold is 10°; `reo_hybrid_movement.cpp` on o2 `6621F0`). With the Third and First person camera Hybrid is Modern. `REO_CONTROL_LAYOUT=hybrid`, `layout=hybrid` in the live settings.
- **File #2 is not available yet** in any launcher, including ones built from a checkout (`GameDefinition.FileTwoReady`, false until the 2.0 changes are ported): its case says "Not available yet", the setup guide and `--play file2` say why, and the patch notes and README say so.
- **Version 2.0.0-alpha.1**: the next testing prerelease is `v2.0.0-alpha.1` (the `v2.0.0-rc1` patch notes section is now `v2.0.0-alpha.1`, with the aim fixes, RecompLauncher, the AppImage and the setup guide added).
- **Release notes come only from PATCH_NOTES.md**: Prepare release has no notes box any more; the GitHub release uses the tag's `PATCH_NOTES.md` section (the launcher's Patch notes window shows the same file), and a tag without a section stops the run before anything is built.
- **Install with RecompLauncher** (Windows and Linux): releases carry everything [RecompLauncher](docs/RECOMPLAUNCHER.md) needs. Its Easy Setup asks for the File #1 disc (checked by serial), runs the new windowless `Outbreak.Launcher --prepare --game=<iso>` (import and build with `progress` lines, `wrong-input` for another disc, `Already built` after an update), and Play starts `--play file1`. Linux releases add `RE-Outbreak-Enhanced-Linux-x64-<tag>.AppImage` (the Linux zip's files on a pinned type-2 runtime), and the Linux zip now carries `recomplauncher.json` too. Under RecompLauncher the launcher stores everything in its data folder (`RECOMPLAUNCHER_DATA`): `recomplauncher.json` now lists saves, logs, mods and texture packs under `{data}` instead of `{install}/data`. The listing name is **RE: Outbreak Enhanced** with repository `slurrps-mcgee/reo`.
- **Setup guide**: a **?** button beside Patch notes opens *How to set up the game* (File #1 and File #2: pick the case, Choose ISO, Build game, Play). It opens by itself on the first start while no disc has been chosen.
- The Linux controller bridge is built on Ubuntu 22.04, so Linux releases run on glibc 2.35 and newer; an AppImage started directly sends Check for updates to the Releases page instead of updating in place.
- **MODERN SETTINGS on the PAUSE screen**: a row between SCREEN ADJUST and DEFAULT SETTING, in the menu's own font, opens the Modern settings as a page in the PAUSE window with the game's font and colours (selected row green, the rest grey, MORE when the list scrolls). RB still opens it; the "RB Modern settings" hint is gone where the row is. To make room, the brightness value now sits beside BRIGHTNESS ADJUST. `REO_PAUSE_MODERN_SETTINGS=0` turns the row off (game started without the launcher). File #2 keeps the RB hint and panel for now.
- **Developer documentation**: new [How To Bible](docs/HOW_TO_BIBLE.md) (how the build, launcher, feature hooks, releases and updates work, with examples) and a [docs index](docs/README.md); stale 1.x kit, RC1 and issue notes removed, the rest brought up to date.
- **The gun points at the crosshair** (third and first person): while free aiming with a firearm, the drawn upper body turns about the chest each frame until the barrel points at the crosshair point (measured within 0.03° with Kevin's .45 and Mark's handgun), between and beyond the game's three arm poses. Game logic and the shot keep the game's own pose. In first person the view is held to the gun hand, so the **hands raise and lower with the camera** and stay in the lower right.
- **Aim stutter fixed**: the crosshair point is at least 300 units out and its depth glides, so the gun no longer jumps when the crosshair crosses a near edge (third person: 9.8° in one frame before, 2.0° now) and a close wall no longer raises the arm into the view; the arm changes pose only 3° past a pose's limit, so it cannot flicker between two poses. Kevin with the .45 in first person: aim jumps over 1° went from 31 to 12 in the same pan.
- **Pitch ceiling and floor**: the camera stops at 40° up and down while aiming and at 50° up / 45° down in first person, so it no longer looks into the character's body; it eases back when an aim or a view switch starts past a limit.
- **Kevin's Pot-Shot is only on RB** (the forward stance), as the controls guide says: an LT aim that auto aim hands to the game no longer charges it, which made his hands hop.
- The crosshair stays at the exact screen centre and never shows with the Fixed camera (checked).
- Runtime checks: `REO_GPU_SHOT_BURST=T:N` captures N consecutive frames from T seconds, `REO_ACTOR_DUMP=FROM:TO` writes the player's whole character record each poll, and pad scripts can push the right stick half way (`RUP`, `RDOWN`, `RLEFT`, `RRIGHT`).

## v2.0.0-rc1 prerelease

- **Version 2.0.0** (this prerelease is `v2.0.0-rc1`). Player-facing notes are in [PATCH_NOTES.md](PATCH_NOTES.md).
- **Patch notes** button in the launcher sidebar, above Check for updates: opens the embedded `PATCH_NOTES.md` in a scrolling window. The release workflow publishes the matching section as the GitHub release notes when no notes are given.
- **Windows and Linux release packages that build from source**: each release publishes `RE-Outbreak-Enhanced-Windows-x64-<tag>.zip` and `RE-Outbreak-Enhanced-Linux-x64-<tag>.zip`, each with a `.sha256` file. Each holds the single-file launcher and the game source (`build-inputs.zip` on Windows, keeping the layout 1.x updaters need; `game-source.zip` on Linux); **Build game** compiles the game from the player's disc. No package contains a game build. macOS is not shipped for now (its release job is commented out).
- **Higher-resolution case artwork**: `CaseRaster` draws the 3D cases at the window's physical lines (`RenderScaling`, capped at 1440) instead of a fixed 720 lines, and enlarges any remainder smoothly; `ArtworkLoader.Ps2Texture` keeps 1024 cover rows (was 512, still 15-bit with ordered dithering); the case and disc placeholders are drawn at twice the size.
- **In-launcher updates from this project**: Check for updates reads `slurrps-mcgee/reo` releases (it read the upstream repository before) and installs the platform's package: Windows through the update helper as before, Linux in place (`Updates.InstallInPlace`: atomic per-file replace with backup and rollback, then a restart that waits for the old launcher). Linux packages now carry `package-manifest.json`, `updateFormat` 2 and the update `source` in `release.json`; packages name `https://github.com/slurrps-mcgee/reo` as their update source.
- **Releases are manual**: **Actions > Prepare release** (renamed from Prepare Windows release) publishes only from Run workflow with *publish* ticked; pushing a tag publishes nothing. It checks every package, including a headless launcher run from the extracted Linux and macOS zips, before anything is published.
- Release fixes: publishing finds its draft release (GitHub never serves drafts by tag) and reuses one left by a stopped run; package files are dated a day before the commit and the launcher stamps the unpacked game source with the unpack time, so builds west of UTC no longer stop with "manifest 'build.ninja' still dirty"; each package uploads as one zip artifact.
- **Windows builds from source**: new `tools/windows/build.py` downloads the pinned LLVM/MinGW compiler, CMake, Ninja, MinGit and glslang (each checked against a pinned SHA-256), then compiles File #1 on the player's computer, like `tools/linux/build.py`. Game kits and the kit pipeline are removed everywhere. Source packages build File #1 only; File #2 shows as unavailable.
- CI: **Linux build script** and **Windows build script** run `build.py --check` (everything that needs no disc) on pushes, and Prepare release runs both on the release commit. **Linux validation** (Source checks, Server compatibility, Linux launcher) joins **Windows validation** (Windows launcher); each launcher job builds its release package and checks it extracted. The Universal launcher workflow and its RC1 parity check are removed. macOS jobs are commented out.
- Review fixes: Windows reads `REO_TEXTURE_PACKS` and the in-game settings file through wide-character APIs, so non-ASCII paths work; peer enemy-state claims count only from the session that sends that slot's motion while in the claimed room, and the server gives `ENEMY_STATE` its own rate limit (60/s, burst 80); the Vulkan probe runs in a child process (`--probe-vulkan`), so a crashing or hanging driver counts as no Vulkan; Linux Trash uses `<mount>/.Trash-<uid>` for other filesystems; texture pack images are limited to 8192 px and zip entries are bounds- and ratio-checked; the bug-capture screenshot is skipped when the game is not the visible foreground window.
- **Picture options and screen overlays** (Graphics > Picture): **Contrast** and **Saturation** sliders next to Brightness and Gamma, and a **Screen overlay**: None (default), Scanlines, CRT (scanlines and phosphor stripes), Curved CRT (also bends the picture like a tube, with rounded corners) or LCD grid, with an **Overlay strength** slider. The overlay covers the game picture only; the FPS counter, crosshair and in-game settings stay sharp. The live preview shows every setting, and Reset returns them all to neutral.
- **QUIT GAME on the main menu**: a sixth row under OPTIONS, drawn in the menu's own style, closes the game cleanly. It takes the place of the PS2's HDD INSTALL row, which the PC version never shows.

- **Controls respond a frame sooner** (Linux). The game now gets each button press right after the controller is read, instead of up to 16 ms later, so a press reaches the screen in about 32 ms instead of 48 ms at 60 fps (measured from the game's controller poll).
- Developer > Record frame timing also records each game update and controller change. `tools/play_timing/report.py` turns a played session into frame rate, frame time, 1% lows, pacing, render latency and input latency.
- **60 fps: busy scenes no longer stutter**. When the game cannot keep 60 (the item menu, crowded rooms), it now holds a steady 30 for a few seconds instead of alternating 60 and 30 every few frames, then tries 60 again, waiting longer each time a scene stays busy. Game speed is unchanged. Measured: with the item menu open, late frames went from 39% to none; in J's Bar with a texture pack, from 3.8% to 1.8%. No memory leak was found: memory levels off within the first minute.
- **Removing a texture pack no longer closes the launcher** on Linux and macOS. Remove (Texture packs) and Delete (Mods) used a Windows-only Recycle Bin call; both now move the item to the system Trash, like memory cards. On Linux desktops without `gio`, the launcher writes to the Trash folder itself, so the item can still be restored.
- **Controls guide**: Controls > Button map now explains, under the bindings, what each button does, how to do every move (attack, special action, quick turn, run, low attack, Kevin's Pot-Shot, carrying a partner, calls) and each character's special action. It follows the Control layout and switches between Original and Modern as soon as you change it.
- Modern layout: every original action now has its own input. **RB is the forward stance** (the original R2: aim where you face, the left stick tilts the aim); LT stays the aim stance. **LT + B** (or RB + B) is each character's special action. An **LB tap** is the Wait call (the original R3), and LB held with the D-pad or R3 gives the second set of calls. Left stick back + B is the quick turn.
- Modern layout: sprint (L3) no longer holds Circle while aiming or during a quick attack, so it cannot set off a special action such as Mark's guard or Jim's play dead. Aiming ends a toggled sprint.
- Runtime checks: `REO_TEST_CHARACTER=0-7` picks the character, `REO_ACTOR_LOG=1` logs the player's action bytes, and pad scripts can push the left stick (`LUP`, `LDOWN`, `LLEFT`, `LRIGHT`).

- **HD texture packs** (new **Texture packs** page below Cheats): load PCSX2-format texture packs from a `.zip` (no need to unzip) or a folder, choose and order them per game, and see Kevin with the selected pack in the Graphics preview. Import .zip, Import folder and Open texture packs folder buttons. Partly used textures (drawn from a clamped region), mipmapped textures and GPU-drawn effects are not replaced yet; the page says so. See [docs/TEXTURE_PACKS.md](docs/TEXTURE_PACKS.md).
- **4K output** (Graphics): Image scaling adds Bicubic and Lanczos, a new Sharpening choice (Off, Low, Medium, High) and PS2 dithering Off for smooth gradients at 2× and 4×. The 4× internal resolution (2560 × 1792) is labelled as the 1440p / 4K choice.
- HUD: the virus gauge, weapon and ammo no longer flicker between characters. The HUD now follows the character you play (the one that is not computer-controlled) instead of the game's "current character" byte, which changes several times a frame as the game updates each character. The HUD and First person are marked **experimental** in the launcher, the in-game settings and the docs.
- The **Fixed camera plays with the Original controls**, whatever the Control layout says. The choice is kept, so switching to the Third or First person camera brings Modern back. The in-game Control layout row shows "Modern (third/first)" while the Fixed camera is on.
- First person: a steady aim no longer snaps onto the game's level pose, which made the hands hop. LT no longer charges Kevin's Pot-Shot; RB, the game's own aim, still does.
- Runtime check: `REO_CHECK_RESOLUTION=2|4` renders at that internal resolution.

- **HUD** (Game options > HUD): the virus gauge always on, health as a ring coloured by condition, and the equipped weapon with its loaded and carried rounds, each a separate toggle (off by default).
- **Partner chatter** (Game options > Partners): Normal, Less (one ad-lib per AI partner every 20 seconds) or Off, in single play.
- In-game settings: always available on the PAUSE screen (RB), whatever the layout or camera. New rows: **Camera** (Fixed, Third or First person, switched during play), Auto aim on its own, the HUD toggles and Partner chatter. With the Fixed camera it recommends the Original layout.
- Quick shot: RT alone fires as soon as the weapon is raised.
- First-person aiming: the hands and gun sit in the lower right and the centre of the screen stays clear.
- Linux: the game build compiles the GPU helper shaders (movies, context clears, readbacks). Before, the first graphics readback stopped the game, most often when many buttons were pressed with the fixed camera.
- Launcher: stopping the game waits until a killed game has exited.
- In-game **Modern settings**: on the PAUSE screen, RB opens a panel with the camera settings (view, distance, shoulder, height, fields of view, follow, crosshair, invert, look speeds) and the controls (Control layout, Sprint, Auto aim, Move while aiming). Changes apply at once and the launcher keeps them when the game exits.
- **Auto aim** (Game options, on by default): LT aims at the enemy the game targets and the camera turns onto it; LB switches to the next enemy. While the sticks are still, the game's own aim holds the target, so shots, the aim readjust and Kevin's Pot-Shot work as in the original game. Look or move to aim freely.
- Modern layout: Back opens the PAUSE options menu (hold it for an ad-lib line). RT without LT makes one quick attack per press, a swing or a shot at the nearest enemy.
- First person: the body stays drawn and the near plane clips the head, arms and gun around the eye, so the gun no longer floats in view. The eye is a little lower.
- Follow camera: moving swings the third-person camera behind the character, while the right stick or mouse looks around freely; R3 (X) puts the camera behind you. New camera settings: Field of view and Aiming field of view (the camera no longer changes zoom at each room cut), Height, Camera follows the character, and Move while aiming (slower, 45 units a second).
- First person: the camera is at the head, and the character's own body, arms and gun no longer cover the view.
- Modern control layout now applies when Keyboard is the selected input device (on Linux the controller is played alongside it); keyboard keys keep their bindings. R3: tap for camera behind you, hold to switch third / first person. Modern applies only in play: the title, menus and in-game screens keep the original buttons, so the controller works from the start.
- New **Control layout** choice in Controls: Original or Modern. Modern (controllers): LT aims, RT fires (alone, a quick attack), A interacts, B cancels, X reloads, Y opens the status screen, Start the map, Back plays an ad-lib, RB aims at the nearest enemy, LB switches target or changes the call set, L3 sprints (click to toggle, or hold), R3 switches third / first person and the D-pad makes calls. With the Fixed camera the right stick turns the aim. See [docs/CONTROL_LAYOUT.md](docs/CONTROL_LAYOUT.md).
- Third person shows the crosshair all the time, not only while aiming. First-person aiming moves the view up and back behind the gun, and the gun and shot follow the crosshair.
- Smoother third- and first-person camera: aiming glides in and out instead of cutting, the camera glides back out after a wall pushes it in, and first person no longer shakes with the walk and aim animations.
- New **Game options** page below Audio. **Start at the main menu** moved there from the Launcher page; it is now off by default, so the startup logos, intro movie and title screen play (saved settings keep their choice). With it off, Network Game also no longer jumps straight to the server list.
- Camera mode choice (Controls > Camera): Fixed (original angles), Third person or First person in one selector, replacing the modern camera on/off switch and starting-view box. Existing settings keep their choice.
- Online improvements from igorgum/reo: full character select in online rooms, enemies drawn and animated like the room owner's, instantaneous door transitions, faster network menus, item pickup, memory card and intro skip.
- Releases can be published from **Actions > Prepare Windows release > Run workflow** with *publish* ticked; the game kits can be reused from another repository's release (`inputs_repository`).
- Native Linux build of File #1 (x86-64, Vulkan through X11/XWayland): choose your ISO and press **Build game** on the Play tab, or run `tools/linux/build.py --iso ...`. Keyboard and gamepads use the launcher's bindings. See [docs/LINUX.md](docs/LINUX.md).
- Fix the game hanging on exit on Linux (the CD worker's condition variable was destroyed while still in use).
- Fix the network sync sources colliding in merged (unity) compile batches, and the Linux/macOS presenters calling the SMAA pass with the old argument list.
- Linux: the modern camera (Third and First person) now works. The build links the native room camera, analog control and input owners with a Release build of `game/native`; the right stick or the camera keys move the camera, and mouse look captures the mouse as on Windows.
- Linux: game controllers go through SDL2 (the same controller database as the launcher), so pads GLFW does not know, such as newer Xbox Elite Series 2 firmware, work, and rumble follows the launcher's switch. The keyboard and connected controllers always work together.
- Linux: **Rebuild game** in Game files compiles the game again from the selected disc. After a pull changes the runtime patches, the build re-applies them instead of stopping.
- Linux: the crosshair, the black screen while intros are skipped and the online connecting screen now show in the game window.

## v1.0.21-rc1 prerelease - 2026-11-18

- Add a modern camera for both games (Controls > Modern camera): an over-the-shoulder third-person view and a first-person view (L3 or Z switches), mouse look and right-stick look, camera-relative movement, aiming from where the camera looks with a crosshair, a camera shoulder setting (right or left) and smooth 60 fps camera motion. The camera stays inside rooms (walls, floor and ceiling). The original fixed cameras remain the default.
- Start at the main menu (Launcher settings, on by default): the boot logo and notice screens are skipped in the game itself, after the memory card loads; nothing runs hidden or sped up.
- Network Game goes straight to the server list (File #1) or the area list (File #2) in about 10 seconds instead of about 40. The original connection, sign-in and network file steps still run behind a loading screen that shows what is happening; only their on-screen waiting is shortened.
- Remove HDD INSTALL from both games' main menus; there is no PS2 hard drive on PC.
- Remove the launcher's co-op lobby automation; the in-game Network Game opens the lobby directly.
- Replace the player's analog movement control with a native implementation (File #1).
- Game build kits change, so existing installations rebuild after updating.

## v1.0.21-rc0 prerelease - 2026-11-12

- Add On, Off and Adaptive vertical sync in Graphics for both games (#85). Default to On and preserve the original game clock. Game build kits must be regenerated so existing installations rebuild with the new display controls.
- Unlock the 25 hidden File #3 NPCs (including HUNK and HUNK:B) in File #2 solo play via a standalone **Unlock File #3 characters** cheat toggle and solo **Unlock everything** (#91, #71).
- Fix File #1 **Unlock everything** character and costume bitmasks to include File #3 characters, exclude the 14 blank slots and grant only valid costume variants (#73).
- Stop paused music from continuing to play under FMVs and cutscenes, such as the File #1 **Decisions, Decisions** opening (#72).
- Fix joining File #2 co-op sessions from the launcher when the host has no randomizer enabled (#94).
- Migrate legacy hosted-server SQLite databases (`sort_key` and account recovery fields) automatically before startup, preserving accounts and rebuilding fastest-clear rankings (#84).
- Use a separate regular `compiler` cache directory when the managed `toolchains` folder is a symbolic link or junction (#93).
- Keep the GPU movie decoding checkbox enabled across all probe results and honor explicit CPU/GPU selections while preserving safe CPU defaults (#85).
- Surface actionable OpenGL 3.3, GPU movie decoder and graphics backend failure details in the launcher after game exit (#90).

## v1.0.20 - 2026-11-04

- Fix File #1 freezes of up to half a second while the game reads from the disc image. Disc reads now complete in the background, as the PS2's CD hardware does, instead of stopping every game thread until the host read finishes. `REO_CD_ASYNC=0` restores the previous synchronous reads. Add an optional developer timing log for audio, disc and movie service stalls.
- Fix joining a host through its advertised public address (#64).
- Add DualShock 4 controller input over USB and Bluetooth.
- Show an error and exit when the graphics driver does not provide OpenGL 3.3, instead of crashing while opening the game window. Vulkan remains optional; without it the game uses software rendering.
- Show shared setup progress over the current launcher page without shrinking its content or duplicating progress in notifications or Game files. Keep detail and compact elapsed/ETA information on one line below the bar, and use a normal completion message when the game exits successfully. Import completion and error notifications remain available.
- Resume interrupted compiler downloads, retry temporary connection failures, and time out only when network progress stops. Keep partial downloads across Import attempts and allow optional idle-timeout/retry settings or a verified manually downloaded compiler archive (#60).
- Move Windows, macOS and Linux to the shared Avalonia/.NET 10 launcher. Bundle the Windows runtime by default and compare complete RC tags when checking and installing updates. Older RC0/RC1 installations require a manual upgrade.
- Integrate macOS game activation and native fullscreen, hide the developer panel during normal play, and use GPU 2x rendering when Apple hardware cannot support 4x.
- Prefer replay-validated File #2 whole VU programs and expand the local reconstruction catalogue. Preserve short queued speech tails; update the native transition regression to cover both short tails and longer interrupted streams.
- Add mod-controlled timed examine messages for both games.

## v1.0.20-rc2-hotfix prerelease - 2026-11-03

- Fix Windows RC2 showing "Build the game", dimmed game artwork and disabled game settings after a successful import/build. The launcher checked the developer `build-ninja` path instead of the completed build in the selected storage folder's `local-games` cache. Resolve both editions through the same build-kit cache path used by setup and launch, including after restarting. Existing RC2 imports and compiled games can be reused; no rebuild is required for this hotfix.

## v1.0.20-rc1 prerelease - 2026-10-31

- Redesign the launcher settings pages, disc selectors, memory-card profiles, mod configuration and logs. Add a GPU-rendered animated graphics preview and separate launcher appearance settings.
- Add native asset PAK exports and replacements, executable-string edits and PAK game sources for both editions.
- Add File #2 progression unlocks and separate Master, Music, Sound effects, Voice and UI audio channels. Support Windows output-device selection and optional spoken subtitles while preserving interaction prompts.
- Add maximum result points and infinite escape time cheats for both games. Include the File #2 Randomizer in the launcher.
- Integrate scenario runtime, DualSense Bluetooth and build-path fixes. Stop launcher background movies while the game runs and disable game settings before installation.
- Add required source and Windows launcher CI checks and protect develop/main. Fix portable C audio-provider compilation through the pinned clang++ driver.

## v1.0.19 prerelease - 2026-10-24

- Keep compiled VU geometry active when later rooms append independent microcode to the bank. Check every byte covering the optimized blocks and native routines, reject routines outside that coverage, and interpret appended code normally. A captured-bank regression replay improved from 7.48 to 30.00 game updates/sec; full-room and scenario coverage remains limited.

## v1.0.18 prerelease - 2026-10-24

- Add 4× internal scene rendering at 2048×1792, alongside Native and 2×. Preserve distinct samples through scanout and report unsupported GPU sampling modes.
- Offer named Native, HD, FHD, QHD / 2K and 4K window resolutions independently of internal rendering. Preserve existing saved window sizes; fullscreen uses the desktop resolution.
- Prepare the selected resolution's shader pipelines before gameplay, show preparation progress and reuse the persistent pipeline cache. Limit preparation to two workers and finish compiler work before entering the game.
- Request precise Windows timers and opt out of process power throttling during gameplay, restoring the previous policy on shutdown.
- Verify the launcher with 450 assertions and actual Native / 2× / 4× scanout detail. Latest fullscreen 2× testing measured a 33.34 ms median game update and 35.44 ms at the 99th percentile; occasional spikes up to 52.55 ms remain. Full-scenario stability and new multiplayer validation are not claimed.

## v1.0.17 prerelease - 2026-10-24

- Add a saved performance counter toggle in Graphics. Draw display FPS, average frame time and original gameplay updates per second in the top-right corner using the existing final GPU pass.
- Simplify Mods and Cheats text and keep the four main readiness checks on Play.
- Add saved Native / 2× internal resolution independently of the window size. Preserve a 1024×896 scanout for File #1, guard uninitialized startup display registers and retain GPU command checkpoints at 2× as an RX 570 compatibility workaround. Log GPU memory budgets in 2× sessions.
- Roll a fresh 32-bit randomizer seed for every solo/host game launch, show it in the running-game status and record it in session logs. Joining players keep the host's immutable seed; editable item/enemy pools stay unchanged.
- Add saved Master, Music, Sound effects, Voice and UI volume sliders with live game updates and a reset button. Keep cinematic sound that mixes speech and music under Master volume.
- Add game-driven controller rumble through File #1's native libpad2 actuator commands, preserving motor strength and timing.
- Route vibration to the selected DualSense or XInput controller. Combine PS5 rumble with health light colours and stop motors on stale output, disconnect, device changes and shutdown.
- Add a saved **Rumble** on/off switch in Controls that applies immediately during gameplay.
- Hide the cursor over the focused fullscreen game, including Ctrl+Enter changes; restore it in windowed mode, when switching apps and on exit.
- Load missing weapon motions from the imported disc when randomizing pickups, fixing the grenade launcher's broken ready pose and shots that consumed ammunition without completing. Preserve room animations and native motion-table limits.

## v1.0.16 prerelease - 2026-10-23

- Add an offline **Unlock everything** cheat for all five File #1 scenarios, difficulties, costumes, NPC characters and purchased collection extras. Preserve reward points, options, inventory and completion records; require an updated native build.
- Fix infinite ammunition for ordinary and randomized guns, including the rocket launcher, while excluding ammunition boxes, healing, keys and melee items. Verify health/infection restoration and repeated firing in offline gameplay.
- Build the complete enemy replacement plan from the host's synchronized seed before actors load. Apply room-family limits in spawn-ID order so client loading order and room visits cannot reroll enemies; require version 3 session support on every peer.
- Load randomized floor models from the imported scenario banks. Keep model geometry paired with its hierarchy and omit unused materials to prevent invisible pickups and corrupted character or room textures.
- Use native free-flight behavior for replacement crows and wasps, activate G embryos, preserve foreign-room Neptune height, and register the original G/Thanatos grab-reaction continuations.
- Draw weapons, ammunition and common items from separate seeded global pools across all five File #1 scenarios. Keep keys, Daylight, the lighter, owned items and starting equipment fixed.
- Expand the editable enemy pool to 56 profiles across 19 native families, with per-room animation-family reservations. Full-scenario and boss compatibility remain experimental.
- Show local player health on DualSense light bars: green above half HP, yellow at 25–50%, red below 25%, and blue outside gameplay.
- Route controller input through the launcher adapter for both LLVM/MinGW and MSVC game builds.
- Keep game cards dark while selection is disabled and show the active game as running.
- Keep scripted enemy spawns in their original family after entrances finish, preserving later scenario state commands. Shuffle their zombie models and health before construction; ordinary sources retain seeded species choices.
- Fix scripted enemies receiving different maximum health when network reconstruction clears their entrance behavior on only one client. Preserve their original scripted identity throughout the scenario. Two-client first-room retesting found matching maximum health and eventual damage agreement; delayed combat updates, later rooms and mixed-species combat remain experimental.

## v1.0.15 prerelease - 2026-10-22

- Add one **Randomizer** mod for ordinary items, guns, ammunition and supported enemy spawns.
- Consolidate legacy sample selections and preserve their seeds and pools; remove Practice Mode.
- Add editable mod imports and host-published randomizer settings adopted automatically by joining players.
- Preserve original enemy entrances before species handoff and retain choices across rooms.
- Add an optional native enemy asset bank and matching CPU, disc and DMA memory support.
- Restore plain generated game code for ordinary gameplay; make per-instruction source auditing an explicit developer option.
- Skip unused instruction and memory-write witnesses during ordinary CPU gameplay; preserve enabled source audits and stopped-owner checks.
- Verify that scenario keys and personal equipment retain their complete original pickup records across randomizer seeds.
- Ship updated build inputs; existing installations rebuild the game after updating.
- Randomizer remains experimental: full scenario completion, save/resume and mixed-enemy co-op gameplay are unverified.

## v1.0.10 prerelease

- Select games by clicking their cards or with the keyboard; remove Select buttons.
- Import a compatible completed launcher build with its receipt and companion files to skip compilation.
- Validate build-kit/game/architecture identity, file integrity and PE format before cache admission; preserve previous builds on failure/cancellation.
- Document measured compilation samples and future optimization candidates; keep existing game optimization flags and cache identities.


## v1.0.9 prerelease

- Detect compatible LLVM/MinGW installations on PATH and in common folders before downloading.
- Keep import/download/build progress visible across launcher pages, with MiB/counts and cancellation.
- Show progress for hosting-tool downloads and live activity during Python/package preparation.
- Select up to four compile workers from CPU and available memory; preserve existing game/object caches.


## v1.0.8 prerelease — 2026-10-20

- Make compiler setup automatic during ISO import: download the pinned official
  LLVM/MinGW archive, verify SHA-256, and prepare only Windows x64 components in
  Local AppData. No manual extraction, PATH change or environment variable is needed.
- Add download/preparation progress, cancellation, cached verification and reuse;
  pass the resolved compiler directly to build steps without changing user settings.
- Simplify player instructions to opening the launcher and choosing a supported
  ISO. First compilation still takes time; completed game-build cache is preserved.

## v1.0.7 prerelease — 2026-10-20

- Identify the ISO's actual BOOT2 target and known Outbreak game/region serials
  before extraction; distinguish unsupported regions, File #2, unknown games,
  missing boot files and unsupported/modified executable revisions.
- Keep executable SHA-256 as the authoritative revision check. ISO filenames and
  SYSTEM.CNF VER metadata cannot bypass compatibility checks.
- Show the required NTSC-U v2.00 edition and validation result beside the ISO controls.
- Add isolated synthetic-disc checks and a read-only --check-iso diagnostic.

## v1.0.6 prerelease — 2026-10-20

- Automatically prepare Python and the listed server packages on first hosting;
  cache the private environment in Local AppData and reuse it on later starts.
- Add setup progress, cancellation and retry; verify the downloaded setup tool
  against pinned SHA-256 hashes and keep installations outside the application folder.
- Keep server source-only packaging and consolidated notices. Remove the duplicate
  project-source TAR asset; use GitHub's source archives for the release tag.

## v1.0.5 prerelease — 2026-10-20

- Ship server source and requirements.txt without Python, installed pip packages,
  wheels or dependency source archives in the application download.
- Detect an external server Python environment in Local AppData or via
  REO_SERVER_PYTHON; check version/imports before starting hosting services.
- Consolidate the top-level licence folder into THIRD-PARTY-NOTICES.txt and offer
  project/dependency source archives separately from the normal download.
- Retain compressed build inputs needed for local ISO recompilation and the
  single-file startup fix. Document hosting setup and the build-input ZIP.

## v1.0.4 prerelease — 2026-10-20

- Fix startup of the published single-file launcher: load the window icon as an
  embedded WPF resource rather than registering it as external WPF content too.
- Keep the separate icon for the game window without WPF content-file metadata.
- Show the underlying startup error and log location instead of a generic XAML error.
- Add an extracted-package startup check that renders the Graphics page from a
  different working directory, without starting a game or server.
- Withdraw v1.0.3; retain the bundled server and external compiler/.NET requirements.

## v1.0.3 prerelease — 2026-10-20

- Include the local co-op server and its required Python runtime in the main download.
- Write ZIP entries as relative paths with standard `/` separators and place the
  launcher at the archive root, without an enclosing package-name folder.
- Keep .NET and the compiler external; no separate server download is needed.
- Withdraw v1.0.2 and require the bundled server files during update validation.

## v1.0.2 prerelease — 2026-10-20

- Move local-build verification and cached-output hashing off the launcher UI
  thread so setup does not block rendering or cancellation.
- Document end-user dependencies for a smaller package without automatic
  dependency downloads.
- Publish a framework-dependent single-file launcher, compressed first-run
  inputs, and separate optional hosting/dependency-source assets.
- Add elapsed time and approximate stage ETAs; use sequential ISO reads and
  buffered writes without a forced disk flush after every extracted file.
- Withdraw the oversized v1.0.1 download while replacement packaging is prepared.

## v1.0.1 prerelease — 2026-10-20

- Prepare v1.0.1 metadata and GitHub prerelease update discovery, preserving
  the stable update channel for stable installations.
- Align portable packaging/setup instructions, add a release notes template,
  and preserve existing dependency files during setup.
- Portable first-run build tooling generates game code from the user's ISO.
  All 2,381 units compiled and linked; the package is a build-only preview
  without a repeated packaged setup/gameplay run.
- Launcher-managed local server hosting, account creation and automatic native
  login, with user-scoped credential storage.
- GPU movie decoding enabled for normal launches and co-op playtests.
- Faster isolated login/lobby/scenario drivers; two clients reached the first
  room in the latest local retest. Further network behavior remains experimental.
- Original application icons and immutable per-runtime launcher caches.
- Native Linux launcher and Vulkan portability foundations, not a playable
  Linux release.

## v1.0.0 prerelease — 2026-10-19

Withdrawn: the former downloadable game executable contained game-derived code.
The following describes the historical package, not a currently available download.

- Downloadable Windows x64 package; official cover art and current launcher screenshots.
- Main README includes first-run ISO and co-op joining/hosting instructions.
- One-time ISO import without mounting and self-contained Windows packaging.
- Fullscreen switching, aspect/fit modes, texture and anisotropic filtering,
  FXAA/SMAA, brightness/gamma preview and direct logo skipping to PRESS START.
- Folder-backed PS2 memory-card selection, built-in cheats and compatible PCSX2
  data-cheat imports.
- GitHub release checks and verified package updates with rollback.
- Launcher Co-op server and username settings, native SN/ACCESS transport and
  original account authentication through a separate openSNAP server.
- Four-client local room, scenario and movement verification; original SDK
  clocks now advance using monotonic host time in native online mode.
- A separately licensed openSNAP patch for File #1 current-room roster queries.
- Bounded login/lobby automation and read-only actor snapshots for playtesting.

Room creation remains in-game. Launcher hosting/room management, item sharing,
door transitions, reconnects and LAN/WAN behavior are not validated release
features. File #2 and mods remain placeholders. The full native source build
still needs local game-code generation and matching graphics dependencies.

## v0.1 — 2026-10-19

Developer preview of the launcher and public-source layout.

- Standalone Windows launcher with game selection, settings, input remapping, save backups and logs.
- Original GPLv3 background artwork; no bundled game covers or custom app icons.
- Console-free game launch, smoother submenu transitions and separate game configurations.
- GPLv3 licensing with upstream/dependency notices, contribution guidance and formatting rules.
- Generated game code, private notes and captures excluded from the current source tree.

Gameplay and GPU integration remain experimental. File #2, online co-op, mods, cheats, intro skipping and automatic update installation are not validated release features. Ongoing local gameplay/runtime work is separate from this cleanup commit. Historical commits still require review before publishing a formerly private repository.
