# RE: Outbreak Enhanced patch notes

What is new in each version. The complete technical history is in CHANGELOG.md on the
project's GitHub page. Each release's notes on GitHub are its section here.

## v2.0.0-alpha.1 (testing prerelease)

This is the first release of RE: Outbreak Enhanced, a separate edition of the Resident Evil
Outbreak PC port with its own releases, RecompLauncher listing and data folder. Version 2.0
brings a native Linux version, new Modern and Hybrid control layouts, third-person and
first-person cameras, an optional HUD, HD texture packs and 4K output. Every download now
compiles the game from your own disc on your computer, and RecompLauncher can install it for
you. This is a testing prerelease: report problems on the issue tracker.

### File #2

- File #2 is not available yet: the 2.0 changes are still being ported to it, so its case in the launcher says "Not available yet". Keep a 1.x installation if you play File #2.

### New platforms

- Windows and Linux packages are published together on the GitHub release page, each with a .sha256 checksum file. Downloads are named RE-Outbreak-Enhanced-<platform>-<version>.zip.
- Native Linux version of File #1 (x86-64, Vulkan): extract the zip, run Outbreak.Launcher, choose your ISO and press Build game. The launcher compiles the game on your computer; nothing is emulated and Wine is not used. Install the build packages first (see Before you update).
- Windows now builds the game from source too: Build game downloads the pinned build tools once and compiles File #1 on your computer. The Windows download no longer carries a prebuilt game kit.
- No package contains game files: each holds the launcher and the game source, and compiles the game from your own disc.
- Rebuild game (Play) compiles the game again from your disc, for example after an update or a build that went wrong.
- Install with RecompLauncher (Windows and Linux): pick your File #1 ISO in its Easy Setup and press Set Up. It builds the game the same way, then Play opens the launcher and starts File #1. RecompLauncher handles updates and keeps your saves, settings and the built game in its own data folder.
- Linux releases also include an AppImage (RE-Outbreak-Enhanced-Linux-x64-<version>.AppImage), the file RecompLauncher installs on Linux. It works when started directly too; Check for updates then opens the release page.
- The Linux launcher runs on Ubuntu 22.04, Debian 12 and newer.
- macOS is not part of this prerelease: GitHub's Mac build machines were not available. It returns in a later version.

### Controls

- New Control layout choice (Controls): Original, Modern or Hybrid. Modern, with the Third or First person camera: LT aims, RT fires (alone, a quick attack), A interacts, B cancels, X reloads, Y opens the status screen, Start the map, Back the PAUSE options menu (hold it for an ad-lib line), LB switches target or changes the call set, L3 sprints and the D-pad makes calls.
- Modern: RB is the forward stance (the original R2), LT + B (or RB + B) is each character's special action, an LB tap is the Wait call, and left stick back + B is the quick turn.
- Modern: sprint no longer sets off special actions such as Mark's guard or Jim's play dead, and aiming ends a toggled sprint.
- Modern: Kevin's Pot-Shot is only on RB (the forward stance), as the controls guide says; an LT aim no longer charges it.
- New Hybrid control layout for the Fixed camera: Modern's buttons without tank controls. The left stick and the D-pad move your character toward the direction you push on screen, and you keep walking the same way through a camera cut until you let go or push another way. The right stick makes the calls and R3 is the Wait call. The keyboard's movement keys move the same way. With the Third and First person camera Hybrid plays as Modern. Choose it in Controls > Control layout or on the in-game MODERN SETTINGS page.
- Quick shot: RT alone fires as soon as the weapon is raised.
- Controls guide: Controls > Button map explains what each button does, how to do every move and each character's special action, for the layout you chose.
- The Modern layout also works with the keyboard; keys keep their bindings. Title screens and menus keep the original buttons.
- Controls respond a frame sooner on Linux: a press reaches the screen about 16 ms sooner at 60 fps. Windows now reads the controller just as each game update starts too.
- Linux controllers go through SDL2, so more pads work (for example newer Xbox Elite Series 2 firmware), with rumble.

### Camera

- Camera choice (Controls > Camera): Fixed (the original angles), Third person or First person.
- Third person: an over-the-shoulder view with mouse and right-stick look, camera-relative movement, a crosshair, shoulder, height, distance and field-of-view settings, and a camera that follows the character. R3 puts the camera behind you; hold R3 to switch between third and first person.
- First person: the camera sits at the head and the hands and gun stay in the lower right. First person is experimental.
- Aiming glides in and out instead of cutting, and the camera stays inside rooms.
- The gun points at the crosshair while you aim (third and first person), between and beyond the game's three arm poses; in first person the hands raise and lower with the camera and stay in the lower right.
- Aiming no longer stutters: the gun no longer jumps when the crosshair crosses a near edge, a close wall no longer raises the arm into view, and the arm no longer flickers between two poses.
- The camera stops at 40° up and down while aiming (50° up and 45° down in first person), so it no longer looks into your character; it eases back when an aim starts past the limit.
- The crosshair stays at the exact centre of the screen and never shows with the Fixed camera.
- Auto aim (Game options, on by default): LT aims at the targeted enemy and the camera turns onto it; LB switches to the next enemy.
- The camera decides the control layout, in the launcher and on the in-game MODERN SETTINGS page: choosing Third or First person selects Modern, the only layout they offer, and choosing Fixed offers Original or Hybrid and brings back the one you used with it last. A saved Modern with the Fixed camera becomes Hybrid.

### Graphics

- HD texture packs (new Texture packs page): load PCSX2-format packs from a .zip or a folder, and choose and order them per game.
- 4K output: Bicubic and Lanczos scaling, a Sharpening choice and PS2 dithering Off. The 4x internal resolution is the 1440p / 4K choice.
- Picture options: Contrast and Saturation next to Brightness and Gamma, and screen overlays (Scanlines, CRT, Curved CRT, LCD grid) with a strength slider.
- On, Off and Adaptive vertical sync.
- 60 fps: busy scenes no longer stutter. When the game cannot keep 60, it holds a steady 30 for a few seconds instead of alternating every few frames.
- The FPS counter (Graphics > More options) now has a frame-time graph under it: the last 120 frames as bars, green when smooth, yellow and red for slow frames.
- The FPS counter counts the new pictures shown instead of the screen's refreshes, so the 30 FPS cap reads 30 (it read 60), and a busy scene holding 30 shows as 30.
- The 30 FPS cap is the original game again on Windows: each frame is shown as drawn, without the modern camera's smoothed in-between frames. 60 and above keep them.

### Game options and HUD

- New Game options page. Start at the main menu moved there and is now off by default, so the startup logos, intro movie and title screen play.
- HUD (experimental): the virus gauge, health as a ring coloured by condition, and the equipped weapon with its rounds, each a separate toggle.
- Partner chatter: Normal, Less or Off in single play.
- In-game settings on the PAUSE screen (MODERN SETTINGS, or RB), in the game's own menu style: camera, controls, HUD and partner chatter, applied at once and kept when the game exits.
- QUIT GAME on the main menu, in place of the PS2's HDD INSTALL row.
- Photo mode: PAUSE > MODERN SETTINGS > Photo mode, with the Third or First person camera. The game stays paused and the PAUSE screen goes away: the left stick moves the camera, the right stick looks, LB and RB go down and up. A saves the picture as you see it, with your picture options and screen overlay, as a PNG in the photos folder (Game options > Photo mode > Open folder); B goes back.
- Photos are saved in the colours shown on screen; they came out blue (red and blue were swapped).
- Pause when the window loses focus (Game options, off by default): switching to another window during single play opens the PAUSE screen. Online games keep running.

### Online

- Network Game reaches the server or area list in about 10 seconds instead of about 40.
- Full character select in online rooms, enemies that match the room owner's, instant door transitions and faster network menus.
- Fix joining File #2 co-op when the host has no randomizer enabled.
- Older hosted-server databases are migrated automatically, keeping accounts.

### Cheats and unlocks

- Unlock File #3 characters in File #2 solo play, including HUNK, with its own cheat toggle.
- File #1 Unlock everything now grants only valid characters and costumes.

### Launcher

- The launcher, its window and its downloads are named RE: Outbreak Enhanced, and it keeps its data in its own folder, apart from the upstream port's (Linux: see Before you update).
- Patch notes: this window.
- Controller navigation: move around the launcher with the D-pad or left stick, press with A, go back with B and change section with LB and RB, for example on a Steam Deck or a TV.
- Setup guide: the ? button beside Patch notes shows how to set up File #1 or File #2 (pick the case, Choose ISO, Build game, Play). It opens by itself the first time you start the launcher.
- Sharper game cases and covers above 1080p: the cases are drawn at your screen's resolution (up to 1440 lines) and covers keep twice the detail, instead of a 720-line picture enlarged into blocks.
- Check for updates looks at this project's GitHub releases and installs the new version from the launcher, on Windows and Linux. The launcher restarts on the new version; your settings, saves and games are kept, and the game is compiled again when a release needs it.
- Removing a texture pack or a mod no longer closes the launcher on Linux and macOS; items go to the system Trash.
- Stopping the game waits until it has exited.
- Clearer error details for OpenGL, GPU movie decoding and graphics backend failures.

### Fixes

- Paused music no longer plays under movies and cutscenes.
- Linux: the FPS counter now shows.
- The HUD no longer flickers between characters.
- The game no longer hangs on exit on Linux.
- Linux: the crosshair, the screen shown while intros are skipped and the online connecting screen appear in the game window.
- Windows: texture packs and the in-game settings work in folders whose names have non-English characters.
- A graphics driver that crashes or hangs during the launcher's Vulkan check no longer closes the launcher; Try anyway stays available.
- Online: enemy updates are accepted only from the player who controls those enemies in that room, and the server gives them their own rate limit, so enemies stay in step.
- Removing items to the Trash on Linux works for files on other drives.
- Large texture pack images are rejected safely instead of using too much memory.

### Before you update

- Linux: your data folder is now ~/.local/share/OutbreakEnhanced, apart from the upstream port's. The first start copies ~/.local/share/OutbreakRecomp there with your settings, saves and imported discs (a progress window shows the copy), and the game is compiled once more. The original folder is left as it is, so a 1.x or upstream installation on the same computer keeps its settings and saves.
- Existing Windows installations compile the game once from source after updating; the first build downloads its tools and takes a while.
- Linux needs these packages to compile the game, and a working Vulkan driver (Mesa or NVIDIA). Fedora: sudo dnf install git cmake ninja-build python3 clang glslang spirv-tools vulkan-headers vulkan-loader-devel libX11-devel libXrandr-devel libXinerama-devel libXcursor-devel libXi-devel mesa-libGL-devel sdl2-compat-devel. Debian/Ubuntu: sudo apt install git cmake ninja-build python3 clang glslang-tools spirv-tools libvulkan-dev libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libxi-dev libgl-dev libsdl2-dev. The launcher itself needs nothing else.
- Linux builds File #1 only so far. Full scenario runs still need testing.

## v1.0.20

- File #1 no longer freezes for up to half a second while reading from the disc image.
- DualShock 4 support over USB and Bluetooth.
- Fix joining a host through its public address.
- Windows, macOS and Linux share one launcher. The Windows package bundles its .NET runtime.
- Compiler downloads resume after interruptions and retry temporary connection failures.
- Mods can show timed examine messages in both games.
