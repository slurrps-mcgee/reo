# Run RE: Outbreak Enhanced

Releases ship for **Windows x64** and **Linux x64**. macOS is not available for now.
Download `RE-Outbreak-Enhanced-Windows-x64-<version>.zip` or
`RE-Outbreak-Enhanced-Linux-x64-<version>.zip` from the project's GitHub **Releases** page.
Each zip holds the launcher and the game source; the launcher compiles the game from your
own disc on your computer. No game files are included.

You need your own **Outbreak File #1 NTSC-U v2.00 ISO (SLUS-20765)**. The downloads build
File #1 only so far: File #2 (SLUS-20984) has no source build yet, so keep a 1.x
installation if you play File #2. PAL, Japanese and other executable revisions are
unsupported. No PS2 BIOS is needed. Keep the ISO available: the game reads data from it.

## Windows

1. Keep your GPU's Vulkan driver current. The download includes the launcher's .NET
   runtime; nothing else needs installing.
2. Extract the zip somewhere short (for example `D:\Outbreak`) and open
   **Outbreak.Launcher.exe**.
3. On the **Play** page, click **Choose ISO** and select your File #1 ISO. A green ✓
   confirms it.
4. Click **Build game**, wait for the one-time setup, then click **Play**.

**Build game** unpacks the game source (`build-inputs.zip`) and compiles the game.
Internet access is needed the first time: the launcher downloads Python and the pinned
build tools (the LLVM/MinGW compiler, CMake, Ninja, Git and the shader compiler) from their
official releases, checks each against a pinned SHA-256 digest, and fetches the pinned
source libraries. Everything is kept in the data folder beside the launcher, or your
selected storage folder. Nothing is installed system-wide or added to PATH. **No compiler
installation, environment variables or terminal commands are required.** Windows limits
program paths, so keep the launcher folder short; the Play page says when a folder is too
deep. The game is built in `data\src\<8 characters>\build-windows\` (the program is
`game\recomp\reo_recomp.exe` there, the full log `launcher-build.log`); every folder Build game
uses is listed in [Where Build game puts the game](README.md#where-build-game-puts-the-game).

Without a Vulkan driver (for example on older Intel HD graphics), the Play page offers
**Try anyway (very slow)**: the processor draws the game and OpenGL 3.3 shows it, at
roughly a sixth of normal speed even on a fast PC.

## Linux

1. Install the build packages and a working Vulkan driver (Mesa RADV/ANV, or the NVIDIA
   driver). Python 3.11 or newer is needed.
   - Fedora:
     `sudo dnf install git cmake ninja-build python3 clang glslang spirv-tools vulkan-headers vulkan-loader-devel libX11-devel libXrandr-devel libXinerama-devel libXcursor-devel libXi-devel mesa-libGL-devel sdl2-compat-devel`
   - Debian/Ubuntu:
     `sudo apt install git cmake ninja-build python3 clang glslang-tools spirv-tools libvulkan-dev libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libxi-dev libgl-dev libsdl2-dev`

   The launcher itself carries its own .NET runtime.
2. Extract the zip and run `./Outbreak.Launcher`.
3. On the **Play** page, click **Choose ISO** and select your File #1 ISO.
4. Click **Build game**, wait for the build, then click **Play**.

**Build game** unpacks `game-source.zip` once into
`~/.local/share/OutbreakEnhanced/game-source/` (or your selected storage folder) and runs
`tools/linux/build.py` with your system's compilers. The first build needs internet
access for the pinned source libraries and takes roughly 15–25 minutes on a 16-core
machine. The game is built in `game-source/<16 characters>/build-linux/` in that folder (the
program is `game/recomp/reo_recomp` there, the full log `launcher-build.log`); every folder
Build game uses is listed in [Where Build game puts the game](README.md#where-build-game-puts-the-game).
Details and known limits: [docs/LINUX.md](docs/LINUX.md).

## Install with RecompLauncher

[RecompLauncher](https://recomplauncher.com) can install this project on Windows and Linux: pick
your File #1 ISO in its Easy Setup, press Set Up, and it builds the game the same way, then Play
opens the launcher and starts File #1. On Linux it installs the
`RE-Outbreak-Enhanced-Linux-x64-<version>.AppImage` and still needs the build packages above;
RecompLauncher's Flatpak edition cannot use them, so use its AppImage or `.deb` edition. Details:
[docs/RECOMPLAUNCHER.md](docs/RECOMPLAUNCHER.md).

## Both platforms

The Play page checks for a Vulkan graphics driver and about 8 GB of free disk space (the disc
copy, the built game and, on Windows, the build tools).
Until a game is built, only Play, Launcher, Game files and Log are available; the
game-specific sections enable when setup finishes.

**The first compilation takes a while.** Completed builds and tools are cached, so later
launches do not download or compile them again. **Rebuild game** in Game files compiles
again from the same source, for example after an update or an interrupted build. When a
build fails, the launcher names its log (`launcher-build.log` in the build folder).

Movies use CPU decoding by default. GPU decoding is available after its decoder passes
the launcher check. CPU decoding needs a reasonably modern processor for full speed.
The game supports Master, Music, Sound effects, Voice and Interface volume controls.
Cinematic soundtracks are already mixed and follow Master volume.

The launcher's **Patch notes** button shows what changed in this version; **Older versions** in
that window opens the notes of earlier versions on the Releases page.

**Check for updates** (Launcher) looks at the project's GitHub releases. When a newer
version is out, **Install** downloads it, checks its SHA-256, installs it over the current
files (keeping a backup and your data) and restarts the launcher. Prereleases offer newer
prereleases too.

## Co-op

Choose **Host a game** in **Co-op** to host. On first use the launcher prepares a
private server environment in the launcher data folder: it uses an installed Python 3.12 if
present (otherwise it downloads one) and installs the server packages. Later
starts reuse it. Joining a friend's game needs no setup. Internet hosting still
needs a VPN or forwarded ports; see the README's co-op section.

## Advanced and developer information

The game builds are `tools/windows/build.py` and `tools/linux/build.py`;
[building](docs/BUILDING.md) and [local builds](docs/LOCAL_BUILDS.md) describe them.

Required third-party notices are in THIRD-PARTY-NOTICES.txt. GitHub's source ZIP/TAR
is for developers and redistributors; players only need the
`RE-Outbreak-Enhanced-<platform>-<version>.zip` download.
