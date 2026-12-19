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
| LT (hold) | Aim. With the Third or First person camera the aim follows the camera and crosshair | R1 |
| RT | Fire or swing while aiming. Without LT or RB: quick attack (raises the weapon, then attacks) | Cross while aiming; R1, then Cross |
| RB (hold) | Aim at the nearest enemy (the game's own targeting) | R1 |
| LB | While aiming: switch target. Otherwise: change the call set | L1 / L2 |
| A | Interact, confirm | Cross |
| B | Cancel, stop a special action, put down a carried partner | Circle |
| X | Reload | L1 |
| Y | Status screen (items) | Start |
| Start | Map | Triangle |
| Back | Ad-lib line | Square |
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

### How it works

The game reads the original PS2 buttons. With Modern, the game's input bridge
(`recomp/overrides/reo_hw_bridge.cpp`) translates each controller sample through
`runtime/input/modern_layout.h` before the game sees it. The launcher turns it on with
`REO_CONTROL_LAYOUT=modern` and `REO_SPRINT=toggle|hold`. The bridge reads the controllers on
their own and translates only them; keys pressed on the keyboard are added unchanged. The
modern camera gets its own buttons: LT aims it, an R3 tap recentres it and an R3 hold switches
the view. While RB or a quick attack aims, the game's own targeting turns the character.

`tools/input_layout_check/modern_layout_check.cpp` checks every button, sprint, the quick
attack, the D-pad calls and the fixed-camera aim. It runs in the Source checks CI job:

```bash
c++ -std=c++17 -I. tools/input_layout_check/modern_layout_check.cpp -o /tmp/modern-layout-check && /tmp/modern-layout-check
```

Runtime checks can press controller buttons through the layout with
`REO_CONTROL_LAYOUT=modern REO_PAD_SCRIPT_AS_CONTROLLER=1 REO_PAD_SCRIPT=...`, where the script
names the original buttons in their controller positions (for example `L2` is LT).
