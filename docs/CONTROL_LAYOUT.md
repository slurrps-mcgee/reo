# Control layout

**Controls > Control layout** picks how a controller drives the game:

- **Original** (default): the PS2 buttons, as mapped on the Button map tab.
- **Modern**: a modern shooter layout, in the style of the Resident Evil 2 remake.

Modern applies to game controllers (Xbox, PlayStation and other pads), whichever input device
is selected: on Linux the keyboard and controllers work together, so Modern applies even with
Keyboard selected. Keyboard keys keep their own bindings. The game must be built from this
version (**Rebuild game** in Game files after updating).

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
| LT (hold) | Aim. With the Third or First person camera the aim follows the camera and crosshair; with **Auto aim** the camera first turns onto the enemy the game targets (see below) | R1 |
| RT | Fire or swing while aiming. Without LT or RB: one quick attack per press, a swing or a shot at the nearest enemy (raises the weapon, attacks, lowers it; holding RT does nothing more) | Cross while aiming; R1, then Cross |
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

### Auto aim

**Auto aim** (Game options, on by default, also in the in-game Modern settings) works with the
Third and First person cameras. When LT starts an aim, the game picks its own target (the
nearest enemy in front, in range) and the camera glides onto it in about a tenth of a second.
While the right stick (or mouse) and the left stick stay still, the game's own aim keeps the
character on that target, as RB does, so shots, the aim readjust and Kevin's Pot-Shot behave as
in the original game. Looking with the right stick or mouse, or moving, hands the aim back to
the crosshair (free aim) until LB switches to the next target, which the camera turns onto
again. With no enemy in range the aim starts where the camera looks.

### In-game Modern settings

On the game's PAUSE screen (Back, or Select on a PS2-style pad) a hint at the bottom right says
**RB Modern settings**. RB opens a panel over the pause menu with the camera settings (view,
distance, shoulder, height, fields of view, follow, crosshair, invert, look speeds; shown with
the Third or First person camera) and the controls (Control layout, Sprint (L3), Auto aim, Move
while aiming). Up/Down choose, Left/Right change, A toggles, B or RB closes. Changes apply at
once (`runtime/input/modern_settings.h`); the game saves them to a file the launcher passes in
`REO_LIVE_SETTINGS`, and the launcher keeps them in its settings when the game exits
(`launcher/LiveSettings.cs`). The panel is drawn by the presentation shader
(`tools/parallel_gs_backend/present_menu.glsl`, Noto Sans Mono glyphs).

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
