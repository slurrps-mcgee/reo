# Launcher

The launcher is the app players open. It checks and imports their disc, compiles the game
from source, holds every setting, starts the game with those settings, and installs updates.

- Players: start with [REQUIREMENTS.md](../REQUIREMENTS.md).
- Developers: start with the [How To Bible](../docs/HOW_TO_BIBLE.md#4-the-launcher), which
  explains the two layers (core logic in `launcher/`, the window in `launcher/desktop/`) and
  maps every page to its code.

This page describes what each page does and how the launcher behaves, in detail.

## Building and running from source

The launcher is .NET 10 with an Avalonia window; the release build is self-contained, so
players need no .NET install.

```powershell
# Windows: .NET 10 SDK and Visual Studio C++ tools
powershell -NoProfile -ExecutionPolicy Bypass -File launcher/build.ps1
```

Open `StartLauncher.cmd` (Windows) or `StartLauncher.sh` (Linux) in a source checkout.
**Developer options** in Game files selects an existing local game build; it is hidden in
release packages. Packages compile the game from source with `tools/windows/build.py` or
`tools/linux/build.py` ([local builds](../docs/LOCAL_BUILDS.md)). Linux setup is in
[LINUX.md](../docs/LINUX.md) and Windows setup in [BUILDING.md](../docs/BUILDING.md).

Checks:

```bash
dotnet run --project launcher/cross-tests -c Release        # core logic, about 2,100 checks
Outbreak.Launcher --headless-check <folder>                 # every page, with screenshots
```

## Supported discs

Your own NTSC-U disc: File #1 v2.00 (SLUS-20765). File #2 v1.05 (SLUS-20984) support is
experimental; see [the File #2 port](../docs/FILE2_PORT.md). The launcher verifies the disc,
imports its files without mounting, compiles the game locally and caches the result. Other
executable revisions are rejected. A Vulkan-capable GPU driver is required.

## Windows build tools

On first build the launcher downloads and prepares the pinned LLVM/MinGW x64
compiler automatically. Keep **build-inputs.zip** (the game source)
beside the launcher. No terminal commands or environment variables are required.
The compiler is shared between games; later launches reuse verified completed
builds. Nothing is installed system-wide or added to PATH.

Compiler downloads resume after an interruption or cancellation. Import retries transient
connection failures up to three times and keeps partial data in the selected storage folder's
`toolchains` directory for the next attempt. If the server cannot resume, the download restarts.
There is no total download deadline: the default timeout is two minutes without network
progress. The complete archive must pass the pinned size and SHA-256 checks before extraction.

For slow connections or offline setup, these optional environment variables are available.
Restart the launcher after setting a Windows user environment variable:

| Variable | Value |
| --- | --- |
| `REO_COMPILER_DOWNLOAD_IDLE_SECONDS` | Seconds to wait for response headers or the next received chunk; default `120`, range `1`–`3600`. |
| `REO_COMPILER_DOWNLOAD_RETRIES` | Automatic retries after the initial attempt; default `3`, range `0`–`10`. Cancellation stops immediately. |
| `REO_COMPILER_ARCHIVE` | Full path to a manually downloaded `llvm-mingw-20251216-ucrt-x86_64.zip`. The launcher copies and verifies it instead of downloading. |

Download that exact archive from the [official LLVM/MinGW release](https://github.com/mstorsjo/llvm-mingw/releases/download/20251216/llvm-mingw-20251216-ucrt-x86_64.zip).
Its SHA-256 is `2d96a4b758f7f8deaec5065833fe025aa53cfc5f704d0524002510984da0ccf4`.
The original manual archive is kept. A modified or different-version archive is rejected.
Alternatively, `REO_LLVM_MINGW` can point to an extracted compatible toolchain folder
(the folder containing `bin`); the launcher checks it before downloading or importing an archive.

## Background videos and storage

After disc import, the launcher also prepares that game's two title-screen
demonstration videos as silent H.264 MP4s at CRF 20 using the medium encoder
preset; earlier cached encodes are regenerated once. Videos use full opacity on
Play with a readability gradient. Videos and fallback artwork appear only on
Play; all other pages use the solid background color and close video playback.
Returning to Play resumes its saved position.
They loop and crossfade behind the launcher, switching between File #1 and
File #2 with the game selection. There are no playback or seeking controls.
Switching back resumes that game's previous clip and timestamp. Minimizing or
playing the game also preserves the background position for the current launcher
session. Conversion is a one-time setup per game; later launches reuse the cache.
The existing image remains the fallback
when movies are absent, conversion or playback fails, or Windows animations are
disabled. Playback stops while the game runs or the launcher is minimized.

The optional converter is a pinned [Gyan FFmpeg essentials build](https://www.gyan.dev/ffmpeg/builds/),
downloaded once (about 109 MiB) into **data/media-tools/**, with archive and
executable SHA-256 verification. No separate FFmpeg installation is required.
MP4s stay in each private import's **background-videos-v1/** directory, are reused
on later launches, follow storage moves, and are removed with the imported game.
An unavailable converter or network connection does not block importing,
building or playing. No game videos are included in the launcher download.

Portable data stays in **data/** beside the launcher unless a different storage
folder is selected. Imported files, generated code, completed games, saves and
build caches remain private. Keep the ISO available for direct sector reads.
The **network-server/** folder contains server source; on first hosting the
launcher prepares Python and its packages in the selected data folder. Joining
an existing host does not need those hosting tools. Dependency-source archives
are separate developer downloads.

## Pages

- **Play:** select File #1 or File #2. The next-step box guides disc selection, setup and Play. The readiness checklist shows the launcher runtime (bundled in the release), Vulkan driver, free disk space and supported disc. Required first-build tools are prepared automatically.
- **Game files:** choosing an ISO runs a quick read-only check; a green ✓ enables Import, a red ✗ explains the problem. **Use existing build** imports a completed compatible build. **Remove game** deletes the imported disc data, the built game and its compile cache (optionally also saves and the shared build/hosting tools) after a confirmation; the ISO stays. Import/build progress stays visible at the bottom of every page.
- **Graphics:** window resolution, borderless fullscreen, aspect ratio, screen fit, vertical sync and FPS cap; internal resolution (Native, 2× or 4× for 1440p and 4K), texture filtering, anisotropic filtering (Off/2×/4×/8×/16×), FXAA or SMAA, image scaling (Bilinear, Nearest, Bicubic, Lanczos), sharpening and PS2 dithering. **Picture** has brightness, gamma, contrast, saturation and a screen overlay (Scanlines, CRT, Curved CRT, LCD grid) with its strength; **Reset** puts all six back. **More options** has the FPS counter (frame rate and a graph of the last 120 frames), the parallel geometry worker and GPU movie decoding. The live preview shows Kevin with these settings and the selected texture pack. Changes apply next launch.
- **Movies:** the launcher probes MPEG-2 support to choose the initial checkbox state. Verified GPUs start checked; GPUs previously using CPU stay unchecked. **Graphics > Movies > Decode movies on the graphics card** is always available, including on NVIDIA/Intel or when the check fails. Explicit CPU or GPU choices are saved and honored at launch. Uncheck it to return to CPU playback if GPU movies fail. See the [GPU family list, known issues, and probe details](../docs/GPU_MOVIE_SUPPORT.md).
- **Audio:** output device, subtitles, and master, music, sound effects, voice and interface volumes, with **Reset volumes**.
- **Game options:** **Start at the main menu** (skips the logos, intro movie and title screen); **Pause when the window loses focus** (single play: switching windows opens the PAUSE screen; online games keep running); the photos folder for photo mode; auto aim; the experimental HUD; partner chatter; and a note on the in-game MODERN SETTINGS. See [CONTROL_LAYOUT.md](../docs/CONTROL_LAYOUT.md).
- **Controls:** choose keyboard, DualSense, DualShock 4 or Xbox/XInput; remap buttons and keys; adjust dead zones and stick options. DualSense discovery works independently of recent input and uses Windows HID identity over USB/Bluetooth. Basic, padded basic and enhanced Bluetooth reports are supported. USB and Bluetooth discovery/input are physically tested through the native game adapter; Bluetooth power-cycle/reconnect retains simulated coverage. DualSense light bar and rumble are supported; adaptive triggers are unsupported. DualShock 4 (both revisions) is input-only over USB and Bluetooth. Bluetooth input is physically tested with a CUH-ZCT1; USB has simulated coverage.
- **Save games:** open the selected game's memory-card folder or create a ZIP backup while the game is closed. Save/load itself remains in the game.
- **Log:** read session debug/output logs, with optional follow mode.
- **Co-op:** Play alone, Host a game or Join a game; player name; hosting address, ports and firewall; games found on the local network; optional automatic waiting room. See [Co-op](#co-op).
- **Cheats:** built-in gameplay toggles and optional compatible PCSX2 data cheats.
- **Mods:** import and enable packages separately for each game. The bundled File #1 and File #2 Randomizer examples use a fresh seed per solo/host launch; joiners use the host settings.
- **Texture packs:** import PCSX2-format HD texture packs as a `.zip` or a folder (no unzipping), choose which packs each game uses and their order (the higher pack wins), and open or reload the texture packs folder. See [TEXTURE_PACKS.md](../docs/TEXTURE_PACKS.md).
- **Launcher:** the launcher's font and language, and the Play page's background movies ([LAUNCHER_BACKGROUND_VIDEOS.md](../docs/LAUNCHER_BACKGROUND_VIDEOS.md)).
- **Developer:** Record slowdowns ([LIVE_SLOWDOWN_CHECKER.md](../docs/LIVE_SLOWDOWN_CHECKER.md)), co-op packet, transport and SN@P logs, frame timing (`frames.csv`, `updates.csv`, `input.csv`), File #1 game clock and audio/disc stall logs, all written to the session folder; **Open session folders** and **View logs**.

**Controller navigation:** the launcher works with a controller (Steam Deck, TV). The D-pad or left stick moves between controls, **A** presses, **B** closes a list or dialog or goes back to Play, **LB** / **RB** change section, and sliders change with left and right. The controller goes back to the game while it runs (`MainWindow.GamepadNavigation.cs`, `GamepadNavigator.cs`).

**Setup guide (?):** the round **?** button beside **Patch notes** at the bottom of the sidebar opens *How to set up the game*: for File #1 and File #2, pick the case, **Choose ISO**, **Build game**, then **Play** (File #2 says it is not available yet where it cannot be built). It opens by itself on the first start, while no disc has been chosen, but not under `--play`, RecompLauncher or a capture run (`Settings.SetupGuideSeen`, `MainWindow.SetupGuide.cs`, text in `SetupGuide.cs`).

**Patch notes** (sidebar): this version's notes, the embedded `PATCH_NOTES.md`, under the launcher's own version; **Older versions** opens the Releases page for earlier versions' notes (`MainWindow.PatchNotes.cs`, `PatchNotes.cs`).

**Check for updates** uses this repository's [GitHub Releases](https://github.com/slurrps-mcgee/reo/releases). Release packages on Windows and Linux download, verify and install newer releases, then restart; source checkouts open the release page. The flow is in [the How To Bible](../docs/HOW_TO_BIBLE.md#7-in-launcher-updates).

## Co-op

Use the ordinary **Play** button for both single-player and network play. In
**Co-op**, choose **Play alone**, **Host a game** or **Join a game**, and enter a
player name (4-10 letters, numbers or single inner underscores). There is no
Create account step: when you press Play, the launcher creates or reuses the
account on the chosen server and reports problems (name taken, host unreachable)
before the game starts. Login is automatic when the game enters Network.

The launcher generates a server-specific password, saves it with Windows DPAPI
for the current Windows user before registration, and uses the server's existing
signup/login endpoint. It does not claim existing names or override server
admission. An already-owned username requires choosing another name. Passwords
are not settings, process arguments, environment variables or game-log entries.
The original password editor receives a bounded, generation-checked native
credential handoff, removed after acknowledgement. Pending private session files
are removed when the game closes.
Keep launcher account data if you want to reuse the same account in future.

### Hosting

**Host a game** starts the four server services without a terminal. The first
time, a private Python 3.12 environment is prepared in Local AppData: an installed
Python 3.12 is used when present, otherwise uv downloads one; the pinned server
packages are then installed. Later starts reuse the cached environment.

Choose the address friends use (home network, VPN or internet; **Find my internet
address** adds the public one) and click **Copy address**. Changing the address
restarts the server. Stopping hosting or closing the launcher stops only its own
server processes. Persistent server data is separate from the portable application
under Local AppData. **Allow friends through Windows Firewall** adds two inbound
rules for exactly the hosting ports after Windows' administrator prompt.

**Ports** lets the host change the player sign-up port (TCP, default 10128) and
the game server port (UDP, default 9091). Login (UDP 9090) and the game app server
(TCP 10127) are built into the game and fixed. If a port is busy, the error names
the program and process using it. **Playing over the internet** explains VPN use,
optional UPnP router forwarding and the full port list. If the router itself
reports a private internet address, the provider uses carrier-grade NAT and
forwarding cannot work: use a VPN address instead.

### Joining

**Join a game** lists games announced by hosting launchers on the local network
(UDP 10129 broadcast; no central service) or accepts a typed IPv4 address. The
host's launcher also tells joining launchers its sign-up port; if it cannot be
asked, the launcher tries 10128 and then 80 for servers hosted by older launchers.

### Automatic waiting room

**Take me to the waiting room automatically** is on by default. After Play, the
native `network-auto` route presses Start at the title, selects Network and hands
over to automatic login. The launcher then reads the original lobby state from the
game's memory (read-only) and answers known menu gates with ordinary pad presses:
the host selects the free-mode server, creates a four-player room titled with the
host's player name; guests wait until the host's room exists and join it. Any
button press by the player ends the automation; unknown states only wait. The host
still chooses START SCENARIO. A two-client local test reached the shared waiting
room this way; the complete title-to-room path from the Play button has not been
validated yet.

## Display and startup

Developer checkouts need a current native build for these settings. Packaged installs generate it locally from the supported disc.

Window resolutions range from 1024 x 768 to 3840 x 2160. Borderless fullscreen uses the monitor's desktop resolution. The original 4:3 picture is preserved with black borders when needed; these output sizes do not increase internal rendering resolution or texture detail.

Image scaling chooses nearest or bilinear sampling of the final image. The separate 3D texture-filter option enables bilinear sampling for triangles while preserving the game's sprite and framebuffer-feedback sampling. Anti-aliasing offers Off, FXAA and SMAA 1x High. SMAA uses the upstream edge-detection, blend-weight and neighbourhood passes with matching lookup textures, after scaling; it has no temporal history. Brightness and gamma are applied once after AA. All options run on the GPU and apply on the next launch.

Anisotropic filtering improves perspective 3D textures viewed at oblique angles. Choose Off, 2×, 4×, 8× or 16×; 8× is a useful starting point. It includes bilinear texture filtering for eligible draws, independently of the Original/Bilinear option. Sprites, fixed-UV triangles, GS region/cropped textures, render-target arrays and framebuffer-feedback sampling retain their original paths. Filtering uses Vulkan hardware samplers with explicit GPU texture gradients; levels are capped to the device limit, with bilinear fallback on unsupported hardware. Higher settings cost more GPU time. Existing settings default to Off.

Brightness (50-150%) and gamma (0.50-2.00) use the same adjustment curve in the immediate GPU preview and the game's GPU presentation pass. Reset restores 100% / 1.00. Settings apply to the game on its next launch; neutral values preserve the original image. The animated Direct3D preview uses Kevin, his handgun and motion data extracted from an installed supported game. Either edition can provide the resources; missing resources show a placeholder. Preview FPS measures the launcher preview, not native game performance.

## Files and input

Settings, private executable copies, memory cards and session logs live in the selected storage folder, which defaults to `data` beside the launcher. **Build game** compiles the game there too: `src/<8 characters>/build-windows/` on Windows, `game-source/<16 characters>/build-linux/` on Linux, with the program at `game/recomp/reo_recomp(.exe)` and the log `launcher-build.log` inside it (every folder: [Where Build game puts the game](../README.md#where-build-game-puts-the-game)). The newest 40 session logs and three executable copies are kept; older ones are removed when a game starts. The Memory cards page provides shared profile selection for both editions, creation, folder selection, backup and deletion. Card locations remain visible. Cards hold PS2 save files, not save states or raw PCSX2 `.ps2` images. Save and load from the original game menus. Card changes are disabled during play, and the launcher locks the selected card against concurrent launcher sessions. Fresh packaged installations do not automatically copy older AppData profiles.

**Bug captures:** press **F12**, or click both sticks (**L3 + R3**, which is **Z + X** with the default keyboard layout), while the game runs. The launcher beeps and saves a screenshot of the game window plus a copy of the current session logs to `data/captures/<date-time>/` in the storage folder. Attach that folder to a bug report. Holding the keys does not repeat the capture, so you can take one while moving.

Press **Ctrl+Enter** in the game to toggle borderless fullscreen. **Alt+F4** closes the game; Esc does not close it. The fullscreen shortcut does not send the game's Start button.

Keep the launcher open while playing. It minimizes if closed during a game, preserving the input connection. Only the selected input source controls player 1. Keyboard input is accepted while the launcher or its game is in the foreground. Device changes and bindings apply live; graphics settings apply next launch.

### Starting from Steam or another shortcut

The game executables need the launcher: it imports the disc, applies settings and feeds controller input. To start a game from Steam (Add a Non-Steam Game) or a desktop shortcut, point the shortcut at `Outbreak.Launcher.exe` and add a launch option:

- `--play file1` starts File #1; `--play file2` starts File #2.
- `--play` alone starts the game selected in the launcher.

RecompLauncher also passes the disc, `--play file1 --game=<iso>`: a disc that was moved and chosen again is used from its new place. It sets the game up beforehand with `--prepare --game=<iso>`, which imports the disc and builds the game with no window ([docs/RECOMPLAUNCHER.md](../docs/RECOMPLAUNCHER.md)).

The launcher uses its saved settings, starts the game minimized and closes when the game exits normally. If the game cannot start or exits with an error, the launcher window opens and shows why. Set the game up in the launcher once before using a shortcut.

The launcher copies and verifies the selected executable and dependencies in an immutable cache, installs its input adapter beside that copy, and leaves the source build untouched. The game opens without a console; stdout/stderr go to session logs. Original project icons identify the launcher and game window.

The selected ISO is imported once without mounting. The original ISO stays available for direct sector reads; the supported ELF identity is checked before import. Required presentation shaders are copied from the selected native build. GPU-resident VU ownership is disabled in this launcher configuration because it conflicts with the async worker.

## Artwork

The Play page shows 190 × 135 × 14 mm 3D cases using cover images. Ready games turn
slowly; unavailable games are grayscale. Motion stops when the page is hidden,
the window is minimized, or Windows animations are disabled. Without artwork,
the case displays the game's title. Drag a case to rotate it horizontally and
vertically. After a four-second inspection pause, the case eases back to its idle
pose along the shortest rotation. Double-click to reset immediately. Clicking
the case still selects that game. The Play page gives both cases a larger shared
archive stage; the camera adapts to the available viewport so all drag angles fit.

Artwork is selected from the ISO's boot serial and region, defaulting to NTSC-U.
Personal covers live in the selected data folder's `artwork/` directory and win over
downloaded ones. See [cover naming and fallback rules](Assets/Covers/README.md),
[artwork sources](Assets/Covers/ARTWORK-NOTICE.md) and [asset provenance](Assets/PROVENANCE.md).

The cases are drawn at the screen's own resolution (up to 1440 lines) and covers keep up to
1024 rows, so they stay sharp above 1080p.

On first normal launch, the launcher downloads cover scans automatically with
progress at the bottom, then applies them to the 3D cases. Verified images are
cached in the selected data folder's `artwork/downloaded/` directory. Later
launches reuse them. Images are not bundled; offline or failed downloads retain
placeholders and never block playing. Personal cover images remain supported.
See [artwork selection and sources](Assets/Covers/README.md).

The Play page crossfades its background artwork when changing games. Transparent
case stages have left-aligned #1 / #2 lettering; the selected case lights up
under a spotlight while the other stays dim. Dragging uses the normal cursor.
A quick fling keeps the case spinning with friction; grabbing it stops the spin.
Once stopped, cases pause for four seconds, then ease back to idle. Reduced-motion, hidden-page and
minimized-window behavior is respected.
