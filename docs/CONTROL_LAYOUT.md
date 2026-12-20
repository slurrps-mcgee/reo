# Control layout

**Controls > Control layout** picks how a controller drives the game:

- **Original** (default): the PS2 buttons, as mapped on the Button map tab.
- **Modern**: a modern shooter layout, in the style of the Resident Evil 2 remake.

Modern applies to game controllers (Xbox, PlayStation and other pads), whichever input device
is selected: on Linux the keyboard and controllers work together, so Modern applies even with
Keyboard selected. Keyboard keys keep their own bindings. The game must be built from this
version (**Rebuild game** in Game files after updating).

Modern applies only with the **Third or First person camera**. With the Fixed camera the game
plays with the Original controls whatever this choice says; the choice is kept, so switching to a
modern camera (in the launcher or the in-game settings) brings Modern back. A semi-modern hybrid
for the fixed camera is planned.

Modern applies only while you control the character in File #1. The title screen, the menus,
the in-game status, map and pickup screens, dialogue and cutscenes keep the original buttons
(Start, the D-pad cursor). A button held while the game switches between the two is ignored until
you let go, so Y opening the status screen does not also press Triangle there. File #2 keeps the
Original layout for now. Buttons are named by position on an Xbox controller; on a PlayStation
controller A is Cross, B is Circle, X is Square, Y is Triangle, LB/RB are L1/R1 and LT/RT are
L2/R2.

## Modern layout

| Button | Action | Original button sent to the game |
|---|---|---|
| LT (hold) | Aim. With the Third or First person camera the aim follows the camera and crosshair; with **Auto aim** the camera first turns onto the enemy the game targets (see below). Keep holding still for Kevin's Pot-Shot (see below) | R1 |
| RT | Fire or swing while aiming. Without LT or RB: one quick attack per press. The character raises the weapon at the nearest enemy (the game's own targeting), shoots or swings as soon as the aim is ready, then lowers it; holding RT does nothing more | Cross while aiming; R1, then Cross |
| RB (hold) | Aim at the nearest enemy (the game's own targeting) | R1 |
| LB | While aiming: switch target (Auto aim turns the camera onto it). Otherwise: change the call set | L1 / L2 |
| A | Interact, confirm | Cross |
| B | Cancel, stop a special action, put down a carried partner | Circle |
| X | Reload | L1 |
| Y | Status screen (items) | Start |
| Start | Map | Triangle |
| Back | Tap: PAUSE options (controller, sound, screen, and RB for Modern settings). Hold (about half a second): ad-lib line | Select, on release / Square |
| L3 | Sprint (see below) | Circle while moving |
| R3 | Tap: camera behind you. Hold (about half a second): switch third / first person | none |
| D-pad | Calls (the original game's right-stick commands) | Right stick |
| Left stick | Move | Left stick |
| Right stick | Look (Third or First person). With the Fixed camera: turns the aim while aiming | Left stick while aiming |

### Sprint

**Sprint (L3)** beside the layout picker:

- **Click to toggle** (default): click L3 and the character runs until the left stick returns
  to centre. Click again to walk. Clicking while standing still starts running at the next move.
- **Hold**: run only while L3 is held.

### Kevin's Pot-Shot and special actions

Kevin's power shot with his .45 Auto charges with **RB**, the game's own aim: hold RB without
moving until his stance steadies (about two seconds), then press RT. Free aim with LT does not
charge it (the game charges it only while the aim rests on one of its three poses; snapping the
camera's aim onto the level pose made the hands hop in first person, so that was removed). A
dedicated ability input for the Modern layout is planned.

The characters' special actions (Kevin's kick, Mark's guard, George's tackle, Alyssa's back step,
Yoko's dodge, Cindy's duck, Jim's play dead) are ready + Circle in the original game, which is
LT + B in the Modern layout.

### Auto aim

**Auto aim** (Game options, on by default, also in the in-game settings whatever the camera)
works with the Third and First person cameras. With the Fixed camera the game's own aim already
turns to the nearest enemy. When LT starts an aim, the game picks its own target (the
nearest enemy in front, in range) and the camera glides onto it in about a tenth of a second.
While the right stick (or mouse) and the left stick stay still, the game's own aim keeps the
character on that target, as RB does, so shots, the aim readjust and Kevin's Pot-Shot behave as
in the original game. Looking with the right stick or mouse, or moving, hands the aim back to
the crosshair (free aim) until LB switches to the next target, which the camera turns onto
again. With no enemy in range the aim starts where the camera looks.

### In-game Modern settings

On the game's PAUSE screen (Back, or Select on a PS2-style pad) a hint at the bottom right says
**RB Modern settings**. It is always there, with either control layout and any camera. RB opens a
panel over the pause menu:

- **Camera**: Fixed, Third person or First person, switched at once (File #1). With Third or
  First person the camera settings follow (distance, shoulder, height, fields of view, follow,
  crosshair, invert, look speeds). First person is experimental. With Fixed the game uses the
  Original controls, and the Control layout row says "Modern (third/first)" when Modern is
  chosen.
- **Aiming**: Auto aim (always shown), Move while aiming (Third or First person).
- **Controls**: Control layout, Sprint (L3).
- **HUD (experimental)**: Virus gauge always on, Health, Weapon and ammo (see below).
- **Partners**: Partner chatter, Normal, Less or Off (see below).

Up/Down choose, Left/Right change, A toggles, B or RB closes; when the rows do not fit, the panel
scrolls and its title says so. Changes apply at
once (`runtime/input/modern_settings.h`); the game saves them to a file the launcher passes in
`REO_LIVE_SETTINGS`, and the launcher keeps them in its settings when the game exits
(`launcher/LiveSettings.cs`). The panel is drawn by the presentation shader
(`tools/parallel_gs_backend/present_menu.glsl`, Noto Sans Mono glyphs).

### HUD

Experimental. **Game options > HUD** (and the in-game panel) adds a HUD in the lower right during play, in the
style of the Resident Evil Code: Veronica X enhanced port. Each part is a separate toggle, all off
by default:

- **Virus gauge always on**: the virus level in percent, as the status screen shows it.
- **Health**: a ring around the weapon display, filled by the share of health left and coloured
  by condition (green Fine, orange Caution, red Danger).
- **Weapon and ammo**: the equipped item's name above the ring; for a firearm the loaded rounds
  inside the ring and the matching rounds you carry to its left.

It hides in menus, the status screen, dialogue and cutscenes. File #1 only for now
(`runtime/input/hud.h`, drawn by `present_menu.glsl`).

### Partner chatter

**Game options > Partners > Partner chatter** (and the in-game panel) sets how often the
computer-controlled partners speak their ad-lib lines: **Normal** (the original game), **Less**
(at most one line from each partner every 20 seconds) or **Off**. Your own character's lines,
scripted dialogue and online players are never changed. File #1 only for now
(`recomp/overrides/reo_partner_chatter.h`).

### How it works

The game reads the original PS2 buttons. With Modern, the game's input bridge
(`recomp/overrides/reo_hw_bridge.cpp`) translates each controller sample through
`runtime/input/modern_layout.h` before the game sees it. The launcher turns it on with
`REO_CONTROL_LAYOUT=modern` and `REO_SPRINT=toggle|hold`. The bridge reads the controllers on
their own and translates only them; keys pressed on the keyboard are added unchanged. The
modern camera gets its own buttons: LT aims it, an R3 tap recentres it and an R3 hold switches
the view. While RB or a quick attack aims, the game's own targeting turns the character.

`tools/input_layout_check/modern_layout_check.cpp` checks every button, sprint, the quick
attack (one per press), Back's tap and hold, the D-pad calls and the fixed-camera aim. It runs in the Source checks CI job:

```bash
c++ -std=c++17 -I. tools/input_layout_check/modern_layout_check.cpp -o /tmp/modern-layout-check && /tmp/modern-layout-check
```

Runtime checks can press controller buttons through the layout with
`REO_CONTROL_LAYOUT=modern REO_PAD_SCRIPT_AS_CONTROLLER=1 REO_PAD_SCRIPT=...`, where the script
names the original buttons in their controller positions (for example `L2` is LT).
