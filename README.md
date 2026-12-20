<div align="center">

# RE: Outbreak

**Camera modes, modern controls, a HUD, a native Linux build and smoother online co-op, for File #1 and File #2**

A modified version of [Ninjacornix/reo](https://github.com/Ninjacornix/reo), the PC port
of Resident Evil Outbreak (PS2). It includes the online improvements from
[igorgum/reo](https://github.com/igorgum/reo).

</div>

---

# What's new

## Choose your camera

> **Controls > Camera > Camera mode** has three choices:
>
> | Mode | What you get |
> | --- | --- |
> | **Fixed (original angles)** | The game's own fixed cameras (default) |
> | **Third person** | An over-the-shoulder camera with mouse or right-stick look |
> | **First person** | The camera at the character's eyes |
>
> In game, **L3** still switches between third and first person, and in File #1 the in-game
> settings (below) switch between all three during play. The distance, shoulder side and
> offset, fields of view, follow, mouse and stick sensitivity, invert and crosshair options
> apply when a modern view is chosen. Aiming in first person puts the hands and gun in the
> lower right and keeps the middle of the screen clear. Details:
> [docs/MODERN_CAMERA.md](docs/MODERN_CAMERA.md).

## Modern controls (File #1)

> **Controls > Control layout > Modern** gives controllers a modern shooter layout: LT aims,
> RT fires, RB aims at the nearest enemy, X reloads, Y opens the status screen, L3 sprints
> and the D-pad makes calls. RT on its own is a quick attack: the character raises the weapon
> at the nearest enemy, shoots or swings, and lowers it. Holding LT still charges Kevin's
> Pot-Shot as in the original game. **Auto aim** turns the modern camera onto the enemy the
> game targets when you aim. Menus, the status screen and cutscenes keep the original
> buttons. The Fixed camera plays best with the Original layout. Details:
> [docs/CONTROL_LAYOUT.md](docs/CONTROL_LAYOUT.md).

## In-game settings (File #1)

> Press **Back** (Select) for the game's PAUSE screen, then **RB**: a panel over the pause
> menu changes the camera (Fixed, Third or First person, and its settings), Auto aim, the
> control layout, sprint, the HUD and partner chatter while you play. Changes apply at once,
> and the launcher keeps them when the game exits.

## HUD (File #1)

> **Game options > HUD** adds a lower-right HUD, in the style of the Code: Veronica X enhanced
> port, with three separate toggles: the virus gauge always on, health as a ring coloured by
> condition, and the equipped weapon with its loaded and carried rounds.

## Quieter partners (File #1)

> **Game options > Partners > Partner chatter**: Normal, Less (at most one ad-lib from each
> computer-controlled partner every 20 seconds) or Off. Your own lines, scripted dialogue
> and online players are unchanged.

## Native Linux build (File #1)

> Build and play File #1 natively on Linux x86-64, with the same Vulkan renderer as on
> Windows (X11, or XWayland on Wayland desktops). Choose your ISO in the launcher, then
> press **Build game** on the Play tab, as in the Windows release. The launcher compiles
> the game from your disc with `tools/linux/build.py`; **Rebuild game** in Game files
> compiles it again after an update. All three camera modes work, with the right stick
> or mouse moving the camera. Keyboard and controllers (through SDL, with rumble) use the
> launcher's bindings. Requirements, verified results and known limits:
> [docs/LINUX.md](docs/LINUX.md).

## Manual releases

> Maintainers can publish a release from **Actions > Prepare Windows release > Run
> workflow** by ticking *publish*, instead of pushing a tag. The sealed game build kits
> can be reused from another repository's release through *inputs_repository*. See
> [docs/CI.md](docs/CI.md#windows-releases).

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

## Windows

Setting up the game works the same way as in the original project, so follow
[its instructions](https://github.com/Ninjacornix/reo). As there, you need your own copy
of the game.

## Linux

Install the build tools, build the launcher, choose your File #1 ISO and press
**Build game**. The full steps are in [docs/LINUX.md](docs/LINUX.md). You need your own
copy of the game (NTSC-U v2.00).

The full list of changes is in [CHANGELOG.md](CHANGELOG.md).

---

<sub>All credit for the port goes to the [original project](https://github.com/Ninjacornix/reo)
and its contributors, and for the online improvements to [igorgum/reo](https://github.com/igorgum/reo).
This version adds the camera mode choice, the Linux build and manual releases.</sub>
