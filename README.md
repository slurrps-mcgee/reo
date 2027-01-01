<div align="center">

# RE: Outbreak Enhanced

**Camera modes, Modern and Hybrid controls, a HUD, HD texture packs, a native Linux build and smoother online co-op for Resident Evil Outbreak, File #1 first and File #2 to follow**

RE: Outbreak Enhanced is its own edition of the Resident Evil Outbreak (PS2) PC port: a
modified version of [Ninjacornix/reo](https://github.com/Ninjacornix/reo) that includes the
online improvements from [igorgum/reo](https://github.com/igorgum/reo). It has its own
releases, RecompLauncher listing and data folder.

<a href="https://recomplauncher.com"><picture><source media="(prefers-color-scheme: dark)" srcset="https://recomplauncher.com/assets/press/launcher/badge-light.svg"><img alt="Get it on RecompLauncher" src="https://recomplauncher.com/assets/press/launcher/badge-dark.svg" height="48"></picture></a>

Install it from a release zip (see [REQUIREMENTS.md](REQUIREMENTS.md)) or with
[RecompLauncher](docs/RECOMPLAUNCHER.md) on Windows and Linux.

**File #2 is not available yet:** the 2.0 changes are still being ported to it, so the
launcher offers File #1 only for now. Keep a 1.x installation to play File #2.

</div>

---

# What's new

| Feature | Where |
| --- | --- |
| [Camera modes](#choose-your-camera): Fixed, Third person, First person | Controls > Camera |
| [Follow camera, smooth aiming, crosshair, FOV](#choose-your-camera) | Controls > Camera |
| [Modern and Hybrid control layouts](#modern-and-hybrid-controls), sprint toggle or hold | Controls > Control layout |
| [The control layout follows the camera](#modern-and-hybrid-controls): Third and First person play Modern, Fixed offers Original or Hybrid | Controls > Control layout, PAUSE > MODERN SETTINGS |
| [Button guide](#modern-and-hybrid-controls): every button and each character's special action, for Original, Modern or Hybrid | Controls > Button map |
| [Quick shot, auto aim, forward stance, special actions (LT + B), Wait call](#modern-and-hybrid-controls) | Game options > Aiming |
| [In-game settings panel](#in-game-settings) (camera switch, aiming, controls, HUD, partners) | PAUSE > MODERN SETTINGS (or RB) |
| [Photo mode](#photo-mode): a free camera while paused, photos saved as PNG | PAUSE > MODERN SETTINGS > Photo mode |
| [Pause when the window loses focus](#game-options-page) | Game options > Single play |
| [HUD](#hud-experimental) (experimental): virus gauge, health ring, weapon and ammo | Game options > HUD |
| [Partner chatter](#quieter-partners): Normal, Less, Off | Game options > Partners |
| [Game options page](#game-options-page), Start at the main menu | Game options |
| [HD texture packs](#hd-texture-packs-and-4k-output) (PCSX2 format), 4K output: Lanczos and Bicubic scaling, sharpening, PS2 dithering off | Texture packs, Graphics |
| [Picture options and screen overlays](#picture-options-and-screen-overlays): contrast, saturation, Scanlines, CRT, Curved CRT, LCD grid | Graphics > Picture |
| [FPS counter with a frame-time graph](#fps-counter-and-frame-time-graph), now on Linux too, counting new pictures (the 30 FPS cap reads 30) | Graphics > More options |
| [QUIT GAME](#quit-game) on the main menu | Main menu |
| [Native Linux build](#native-linux-build) with SDL controllers, mouse look and Rebuild game | Play, Game files |
| [Windows and Linux downloads that build the game from your disc](#getting-started) | Releases page |
| [Install with RecompLauncher](docs/RECOMPLAUNCHER.md): it builds the game from your disc and keeps it updated | RecompLauncher |
| Setup guide (**?**): how to choose your ISO, build and play; opens on first start | Launcher sidebar |
| [Controller navigation in the launcher](#controller-navigation-in-the-launcher): D-pad, A, B, LB and RB | Everywhere in the launcher |
| Patch notes window: what changed in this version, with **Older versions** for earlier ones | Launcher sidebar |
| [Updates from inside the launcher](#manual-releases) on Windows and Linux | Check for updates |
| Sharper game case artwork on screens above 1080p | Play |
| [Manual releases](#manual-releases) | GitHub Actions |
| [Online and quality-of-life improvements](#online-and-quality-of-life-improvements-from-igorgumreo) | |

How each of these was built, PR by PR, is in
[docs/development/CHANGES.md](docs/development/CHANGES.md). How the whole project works,
and how to add to it, is in [the How To Bible](docs/HOW_TO_BIBLE.md).

## Choose your camera

> **Controls > Camera > Camera mode** has three choices:
>
> | Mode | What you get |
> | --- | --- |
> | **Fixed (original angles)** | The game's own fixed cameras (default) |
> | **Third person** | An over-the-shoulder camera with mouse or right-stick look |
> | **First person** (experimental) | The camera at the character's eyes |
>
> - **Follow camera**: moving swings the third-person camera behind the character, while the
>   right stick or mouse looks around freely. **R3** (X) puts it straight behind you.
> - **Smooth**: aiming glides in and out over the shoulder, the camera glides back after a
>   wall pushes it in, and first person no longer shakes with the walk.
> - **Crosshair** at the screen centre with the modern camera (can be turned off); the gun points
>   at it between the game's aim poses, and the aim no longer stutters near walls.
> - **Ceiling and floor**: the camera stops at 40° up and down while aiming, and before it looks
>   into the body in first person.
> - **Settings**: distance, height, shoulder side and offset, field of view and aiming field
>   of view, camera follows, move while aiming, mouse and stick speed, invert.
> - **First-person aiming** puts the hands and gun in the lower right, keeps the middle of the
>   screen clear, and the hands raise and lower with the camera.
> - **Switching**: holding **R3** (or **Z** on the keyboard) switches third and first person;
>   the in-game settings (below) switch between all three during play.
> - **Controls**: the Third and First person cameras play with the Modern layout, the Fixed camera
>   with Original or Hybrid; choosing a camera selects its layout ([below](#modern-and-hybrid-controls)).
>
> Details: [docs/MODERN_CAMERA.md](docs/MODERN_CAMERA.md).

## Modern and Hybrid controls

> **Controls > Control layout > Modern** gives controllers a modern shooter layout, in the
> style of the Resident Evil 2 remake. Every original action has its own Modern input:
>
> | Modern | Action |
> |---|---|
> | Left stick / L3 | Move (the camera follows) / sprint |
> | Right stick / R3 | Look / tap: camera behind you, hold: third or first person |
> | LT / RB | Aim stance (Auto aim turns onto the nearest enemy) / forward stance |
> | RT | Attack while aiming; alone, a quick attack at the nearest enemy |
> | LT + B | The character's special action: Kevin's kick, Mark's guard, Jim's play dead, George's tackle, David's wrench throw, Alyssa's back step, Yoko's escape, Cindy's duck |
> | Left stick back + B | Quick turn |
> | A / B / X / Y | Interact / cancel (held while moving: run) / reload / status screen |
> | LB | Switch target while aiming; tap: Wait call; hold with the D-pad: second set of calls |
> | D-pad | Calls: Go, Come on, Help, Thanks |
> | Start / Back | Map / options (hold: ad-lib) |
>
> **Controls > Button map** explains every button for the chosen layout, Original, Modern or
> Hybrid, and switches when you change it.
>
> **The camera decides the layout.** Choosing the Third or First person camera selects Modern,
> the only layout they offer, while you control the character; menus and cutscenes use the
> original buttons. The **Fixed camera** offers **Original** or **Hybrid**, and choosing it brings
> back whichever you used with it last. This works the same in the launcher and on the in-game
> MODERN SETTINGS page.
>
> **Hybrid** brings Modern's buttons to the Fixed camera, without tank controls: the left stick
> and the D-pad move the character toward the direction you push on screen (as in the PC version
> of the Resident Evil remake), it keeps walking the same way through a camera cut until you let
> go or push another way, the right stick makes the calls and R3 is the Wait call.
> Details: [docs/CONTROL_LAYOUT.md](docs/CONTROL_LAYOUT.md).

## In-game settings

> Press **Back** (Select) for the game's PAUSE screen and choose **MODERN SETTINGS** (or press
> **RB**): a page in the game's own window and font changes the camera (Fixed, Third or First person, and its settings), Auto aim, the
> control layout, sprint, the HUD and partner chatter while you play. Changes apply at once,
> and the launcher keeps them when the game exits. Switching the camera there switches the
> control layout with it: Modern for Third and First person, Original or Hybrid for Fixed.

## Photo mode

> On the same page, **Photo mode** (with the Third or First person camera) hides the PAUSE
> screen and lets you move the camera while the game stays paused: the **left stick** moves,
> the **right stick** looks, **LB** and **RB** go down and up, within a few metres of your
> character. **A** saves the picture exactly as you see it, with your picture options and
> screen overlay, but without the hint, FPS counter or HUD, as a PNG; **B** goes back. The
> photos are in your data folder's `photos` folder: **Game options > Photo mode > Open folder**.

## HUD (experimental)

> **Game options > HUD** adds a lower-right HUD, in the style of the Code: Veronica X enhanced
> port, with three separate toggles: the virus gauge always on, health as a ring coloured by
> condition, and the equipped weapon with its loaded and carried rounds.

## Quieter partners

> **Game options > Partners > Partner chatter**: Normal, Less (at most one ad-lib from each
> computer-controlled partner every 20 seconds) or Off. Your own lines, scripted dialogue
> and online players are unchanged.

## Game options page

> A **Game options** page below Audio gathers the gameplay settings: **Start at the main
> menu** (off by default, so the logos, intro movie and title screen play), **Pause when the
> window loses focus** (off by default: switching to another window during single
> play opens the PAUSE screen; online games keep running), the photos folder, Auto aim, the
> HUD and partner chatter. The note at the bottom says where these settings are in game: the
> MODERN SETTINGS page on the PAUSE screen.

## HD texture packs and 4K output

> A new **Texture packs** page (below Cheats) loads PCSX2-format HD texture packs, such as
> the NoBigDeal pack for File #1.
>
> * **No unzipping:** import a `.zip` or a folder, or drop zips into the texture packs
>   folder. The game reads images straight from the zip as it needs them.
> * **Per game:** choose which packs each game uses and their priority.
> * **Preview:** **Graphics** shows Kevin with the selected pack.
> * **Same names as PCSX2:** packs made for PCSX2 work unchanged. In a 20-second check in
>   J's Bar, 91% of the textures the game looked up were found in the NoBigDeal pack.
> * **Not replaced yet:** partly used textures (drawn from a clamped region), textures
>   with mipmaps and GPU-drawn effects keep their original look.
>
> **Graphics** adds:
>
> * 4× internal resolution (2560 × 1792) for 1440p and 4K screens
> * Bicubic and Lanczos scaling
> * sharpening
> * an option to turn off the PS2 dither pattern
>
> Details: [docs/TEXTURE_PACKS.md](docs/TEXTURE_PACKS.md).

## Picture options and screen overlays

> **Graphics > Picture** has Brightness, Gamma, **Contrast** and **Saturation**, and a
> **Screen overlay** with its **Overlay strength**:
>
> | Overlay | Look |
> | --- | --- |
> | None | The game as rendered (default) |
> | Scanlines | One dark line between each of the PS2's 224 lines; bright lines spread into them |
> | CRT | Scanlines and red, green and blue phosphor stripes, slightly darker corners |
> | Curved CRT | A CRT bent like a tube, with rounded corners |
> | LCD grid | A handheld screen's pixel grid |
>
> The overlay covers the game picture only: the FPS counter, crosshair and in-game settings
> stay sharp. The preview shows every choice. **Reset** puts all six back.

## FPS counter and frame-time graph

> **Graphics > More options > FPS counter** shows the frame rate in the upper right and, under
> it, the last 120 frames as bars: green for smooth 60 fps frames, yellow up to a 30 fps frame,
> red for longer hitches, with guides at 16.7 and 33.3 ms. It now works on Linux too. It counts
> the new pictures shown, not the screen's refreshes: with the 30 FPS cap, or while a busy scene
> holds 30, it reads 30 (a frame the camera warp redraws counts as new).

## Controller navigation in the launcher

> The launcher works with a controller, for example on a Steam Deck or a TV: the **D-pad** or
> left stick moves between controls, **A** presses (buttons, switches, lists), **B** closes a
> list or dialog or goes back to Play, and **LB** / **RB** change section. Sliders change with
> left and right. The controller goes back to the game while it runs.

## QUIT GAME

> The main menu has a sixth row, **QUIT GAME**, under OPTIONS. It closes the game the same
> way as closing its window. It uses the place of the PS2's HDD INSTALL row and is drawn in
> the menu's own lettering, so it fades, slides in and lights up like the other rows.

## Native Linux build

> Build and play File #1 natively on Linux x86-64, with the same Vulkan renderer as on
> Windows (X11, or XWayland on Wayland desktops). Download the Linux zip from the Releases
> page, install the build packages, run `Outbreak.Launcher`, choose your ISO, then
> press **Build game** on the Play tab, as in the Windows release. The launcher compiles
> the game from your disc with `tools/linux/build.py`; **Rebuild game** in Game files
> compiles it again after an update. All three camera modes work, with the right stick
> or mouse moving the camera (mouse look captures the mouse as on Windows). Controllers
> go through SDL's controller database, so newer pads such as the Xbox Elite Series 2
> work, with rumble; the keyboard and controllers always work together. The build also
> compiles the GPU helper shaders the game needs for movies and graphics readbacks.
> Requirements, verified results and known limits:
> [docs/LINUX.md](docs/LINUX.md).

## Manual releases

> Releases are manual: maintainers publish one from **Actions > Prepare release > Run
> workflow** by ticking *publish*; pushing a tag publishes nothing. Each release carries a
> Windows and a Linux zip, plus a Linux AppImage for RecompLauncher (macOS will follow
> later), and the launcher's **Patch notes** button shows what
> changed in that version ([PATCH_NOTES.md](PATCH_NOTES.md), rewritten for each release;
> earlier versions' notes are on their releases). Every package compiles the game from
> source on the player's computer; no game build is published. **Check for updates** in the
> launcher reads this repository's releases, and **Install** updates the launcher in place on
> Windows and Linux, then restarts it. See [docs/CI.md](docs/CI.md#releases) and
> [the How To Bible](docs/HOW_TO_BIBLE.md#7-in-launcher-updates).

## Online and quality-of-life improvements (from igorgum/reo)

### Enemies no longer teleport/desync

> Zombies don't teleport all over the place on the client's screen anymore (refactored the netcode to compensate).

### Instantaneous room transitions

> Walk through a door and you are in the next room, with no fade to black and no loading
> screen.

<img src="docs/readme/room-transition.gif" alt="Walking through a door straight into the next room" width="50%">

### Faster online menus

> No more long waits on the connection and sign-in screens.

### No more delay when picking up items

> Characters don't hang while trying to pick up items because it is waiting for the server to respond.
> It's as fast as in single player.

### Better synchronized player animations

> Other players move smoothly on your screen, and their animations, like walking and
> aiming, match what they are really doing.

### Skip votes are shown

> When someone presses Start during a cutscene, everyone sees **"X/Y players voted to skip"**.

<img src="docs/readme/skip-vote.png" alt="A cutscene showing &quot;1/2 players voted to skip&quot;" width="50%">

### Skip the intro

> Press Start to skip the logos and the opening movie.

### Faster memory card

> Saving and loading no longer take several seconds.

### Streamlined Character Selection

> No need to check the wiki for stats or character type.

<img src="docs/readme/character-select.png" alt="Character select showing a character's type and stats" width="50%">

---

# Getting started

Download `RE-Outbreak-Enhanced-Windows-x64-<version>.zip` or
`RE-Outbreak-Enhanced-Linux-x64-<version>.zip` from the
[Releases page](https://github.com/slurrps-mcgee/reo/releases). Each zip holds the launcher
and the game source: choose your own File #1 ISO (NTSC-U v2.00) and press **Build game**,
and the launcher compiles the game on your computer. No game files are included. The
launcher's **?** setup guide walks you through it and opens by itself on first start. Or
install it with [RecompLauncher](docs/RECOMPLAUNCHER.md), which does the same from its Easy
Setup. The downloads build File #1 only so far; keep a 1.x installation for File #2. macOS is
not available for now.

## Windows

Extract the zip somewhere short (for example `D:\Outbreak`) and open
`Outbreak.Launcher.exe`. The first build downloads its pinned build tools; nothing needs
installing. Full steps: [REQUIREMENTS.md](REQUIREMENTS.md).

## Linux

Install the build packages listed in [REQUIREMENTS.md](REQUIREMENTS.md), extract the zip and
run `./Outbreak.Launcher`. The full guide, including building from a checkout, is
[docs/LINUX.md](docs/LINUX.md).

## Where your data lives

Settings, memory cards, imported discs and the compiled game are kept in one data folder,
separate from the upstream port's:

| System | Data folder |
| --- | --- |
| Windows | `data` beside `Outbreak.Launcher.exe` |
| Linux | `~/.local/share/OutbreakEnhanced` (or `$XDG_DATA_HOME/OutbreakEnhanced`) |
| RecompLauncher | the game's own data folder, which RecompLauncher manages |

Earlier versions used `~/.local/share/OutbreakRecomp` on Linux, the folder the upstream port
also uses. The first start of this version copies it to `OutbreakEnhanced`, once, with your
settings, saves and imported discs, and shows the progress. The game is then compiled again,
because a compiled build cannot be copied. `OutbreakRecomp` is left as it is, so a 1.x or
upstream installation on the same computer keeps working with its own settings and saves.

The folder does not grow without limit: the launcher keeps the newest 40 session logs, on
Windows the three newest copies of the game, and after an update only the new version's game
source.

### Where Build game puts the game

**Build game** compiles the game inside the data folder (or the storage folder chosen in
**Game files**); nothing is installed anywhere else on the computer. **Game files > Open
folder** opens the data folder. Inside it:

| What | Windows (`data` beside the launcher) | Linux (`~/.local/share/OutbreakEnhanced`) |
| --- | --- | --- |
| Game source, unpacked once per release | `src\<8 characters>\` | `game-source/<16 characters>/` |
| The build | `src\<8 characters>\build-windows\` | `game-source/<16 characters>/build-linux/` |
| The game program | `…\build-windows\game\recomp\reo_recomp.exe` | `…/build-linux/game/recomp/reo_recomp` |
| The build's full log (a failed build names it) | `…\build-windows\launcher-build.log` | `…/build-linux/launcher-build.log` |
| Tools downloaded by the first build | Python in `tools\`; the compiler, CMake, Ninja, Git and the shader compiler in `…\build-windows\tools\` | none: the system's compilers |
| The copy of the disc (about 4 GB): the game plays from it and the build reads it | `imports\file1\` | `imports/file1/` |
| What the game runs from | a copy of the program in `game-cache\` (the newest three are kept) | the program in the build |

The characters name the release: they start the SHA-256 of its game source (`build-inputs.zip`
on Windows, `game-source.zip` on Linux), so an update unpacks and builds beside the old one,
which is removed once the new build succeeds. `native-build.json` beside the build's log tells
the launcher where the game is. The disc is copied once: since alpha.3 the build reads the
launcher's copy instead of making one of its own, and it downloads only the version of each
library it needs, so a built game source takes about 1.3 GB. With RecompLauncher the same
folders are in the data folder it manages. A Linux checkout builds in place, in its own `build-linux/`
([docs/LINUX.md](docs/LINUX.md)).

The full list of changes is in [CHANGELOG.md](CHANGELOG.md).

## License and legal

RE: Outbreak Enhanced is free software under the GNU GPL version 3 ([LICENSE](LICENSE)); the
third-party code and libraries it includes keep their own licenses, listed in
[NOTICE.md](NOTICE.md). It is an unofficial fan project, not affiliated with or endorsed by
Capcom or Sony. Resident Evil, Outbreak and the game's content belong to Capcom. You need your
own copy of the game: no game files are included. On first start the launcher downloads the
retail cover and disc-label scans from third-party sites
([sources](launcher/Assets/Covers/ARTWORK-NOTICE.md)); they are not part of this project.

---

# Documentation

| Read | For |
| --- | --- |
| [REQUIREMENTS.md](REQUIREMENTS.md) | Players: what you need and how to install |
| [docs/HOW_TO_BIBLE.md](docs/HOW_TO_BIBLE.md) | Developers, start here: how everything fits together, with examples |
| [docs/README.md](docs/README.md) | Every document, grouped by what you want to do |
| [CONTRIBUTING.md](CONTRIBUTING.md) | Rules for contributions |

---

<sub>All credit for the port goes to the [original project](https://github.com/Ninjacornix/reo)
and its contributors, and for the online improvements to [igorgum/reo](https://github.com/igorgum/reo).
RE: Outbreak Enhanced adds the camera modes and their settings, the Modern and Hybrid control
layouts, the in-game settings panel, the HUD, partner chatter, the Game options page, HD texture
packs, the Linux build, RecompLauncher installs and in-launcher updates.</sub>
