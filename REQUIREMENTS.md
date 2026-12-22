# Run RE: Outbreak

1. Keep your GPU's Vulkan driver current. The Windows release download includes
   the launcher's .NET runtime.
2. Extract the Windows download and open **Outbreak.Launcher.exe**.
3. Follow the **Play** page: click **Choose ISO** and select your own
   **Outbreak File #1 NTSC-U v2.00 ISO (SLUS-20765)**, or select File #2 and use
   **File #2 NTSC-U v1.05 (SLUS-20984)**. A green ✓ confirms it.
4. Click **Build game**, wait for the one-time setup, then click **Play**.

The launcher checks the disc, prepares its build tools and builds the game.
Until either game is installed, only Play, Launcher, Game files and Log are
available; the game-specific sections enable automatically after setup finishes.
**No compiler installation, environment variables or terminal commands are
required.** The Play page also checks for a Vulkan graphics driver and about
10 GB of free disk space.
The game needs a Vulkan driver to run at playable speed. Without one (for
example on older Intel HD graphics), the Play page offers **Try anyway (very
slow)** on Windows: the processor draws the game and OpenGL 3.3 shows it, at
roughly a sixth of normal speed even on a fast PC.
Movies use CPU decoding by default. GPU decoding is available after its decoder
passes the launcher check. CPU decoding needs a reasonably modern processor for full speed.
PAL, Japanese and other executable revisions are currently unsupported.
No PS2 BIOS is needed. Keep the ISO available for game data reads.
Both games support Master, Music, Sound effects, Voice and Interface volume
controls. Rebuild or update an older File #2 native build to enable its separate
channels. Cinematic soundtracks are already mixed and follow Master volume.

## First-time setup

**Build game** compiles the game on your computer from the source in the download
(build-inputs.zip, unpacked automatically). Internet access is needed the first time:
the launcher downloads Python and the pinned build tools (the LLVM/MinGW compiler,
CMake, Ninja, Git and the shader compiler) from their official releases, checks each
against a pinned SHA-256 digest, and fetches the pinned source libraries. Everything
is kept in the data folder beside the launcher, or your selected storage folder.
Nothing is installed system-wide or added to PATH. Allow about 10 GB for the tools,
the build and game data. Windows limits program paths, so keep the launcher folder
short (for example D:\Outbreak); the Play page says when a folder is too deep.

**First compilation takes a while.** Completed builds and tools are cached, so later
launches do not download or compile them again. **Rebuild game** in Game files
compiles again from the same source, for example after an interrupted build.

The Windows download builds File #1. File #2 is not available in it yet.

## Co-op

Choose **Host a game** in **Co-op** to host. On first use the launcher prepares a
private server environment in the launcher data folder: it uses an installed Python 3.12 if
present (otherwise it downloads one) and installs the server packages. Later
starts reuse it. Joining a friend's game needs no setup. Internet hosting still
needs a VPN or forwarded ports; see the README's co-op section.

## Advanced and developer information

The game build is tools/windows/build.py, the Windows counterpart of
tools/linux/build.py; [building](docs/BUILDING.md) describes it. When a build
fails, the launcher names its log (launcher-build.log in the build folder).

Required third-party notices are in THIRD-PARTY-NOTICES.txt. GitHub's source ZIP/TAR
is for developers and redistributors; ordinary players only need the
RE-Outbreak-Enhanced-Windows-x64 download.
