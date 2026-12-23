# Control layout

**Controls > Control layout** picks how a controller drives the game:

- **Original** (default): the PS2 buttons, as mapped on the Button map tab.
- **Modern**: a modern shooter layout, in the style of the Resident Evil 2 remake.
- **Hybrid**: Modern's buttons for the **Fixed camera**, without tank controls: the
  character moves toward the direction you push on screen, as in the PC version of the
  Resident Evil remake ([Hybrid layout](#hybrid-layout)).

Modern applies to game controllers (Xbox, PlayStation and other pads), whichever input device
is selected: on Linux the keyboard and controllers work together, so Modern applies even with
Keyboard selected. Keyboard keys keep their own bindings. The game must be built from this
version (**Rebuild game** in Game files after updating).

**The camera decides the layout.** The **Third and First person cameras** play **Modern**, the
only layout they offer: choosing one of them selects it, and the picker shows Modern without a
choice. The **Fixed camera** offers **Original** or **Hybrid** ([Hybrid layout](#hybrid-layout));
choosing it brings back the one used with it last (`Settings.FixedCameraLayout`, kept by
`ControlLayout.Sync`). A Modern choice saved by an earlier version with the Fixed camera becomes
Hybrid. The in-game MODERN SETTINGS page follows the same rule ([below](#in-game-modern-settings)).
The game gets `REO_CONTROL_LAYOUT` for the camera that actually runs: a build without the modern
camera plays the fixed one, with the Fixed camera's layout.

Modern applies only while you control the character. The title screen, the menus,
the in-game status, map and pickup screens, dialogue and cutscenes keep the original buttons
(Start, the D-pad cursor). A button held while the game switches between the two is ignored until
you let go, so Y opening the status screen does not also press Triangle there. File #2 keeps the
Original layout for now. Buttons are named by position on an Xbox controller; on a PlayStation
controller A is Cross, B is Circle, X is Square, Y is Triangle, LB/RB are L1/R1 and LT/RT are
L2/R2.

## Where to see the controls

**Controls > Button map** explains, under the bindings, what each button does, how to do every
move and each character's special action. It shows the layout chosen in **Control layout** and
switches as soon as you change it. Hovering a binding on the controller picture shows what that
button does in the chosen layout, and with Hybrid the keyboard note says the movement keys move by
screen direction. The in-game **MODERN SETTINGS** page (PAUSE) cycles Control
layout through Original, Modern and Hybrid.

## Original layout

The PS2 buttons. The bindings on the Button map tab choose which controller button or key presses
each one; by default A is Cross, B Circle, X Square, Y Triangle, LB/RB L1/R1, LT/RT L2/R2, Back
Select.

| PS2 button | Action |
|---|---|
| Left stick / D-pad | Move (tank controls: up walks forward, left and right turn); the cursor in menus |
| Cross | Action: examine, open doors, climb, pick up, carry an injured partner. In a stance: attack |
| Circle | Cancel, put a partner down. Held while moving: run. In a stance: special action |
| Square | Ad-lib (your character speaks: hints, call-outs) |
| Triangle | Map |
| Start | Status screen (items, files, personal item); the game keeps running |
| Select | Options (pauses) |
| R1 (hold) | Aim stance, facing the nearest enemy |
| R2 (hold) | Forward stance, aiming where you face (break boxes and doors) |
| L1 | Reload. In a stance: switch target |
| L2 (hold) | With the right stick or R3: the second set of calls |
| Right stick | Calls: up Go, down Come on, left Help, right Thanks |
| R3 | Wait call |

Moves: attack = R1 or R2, then Cross (up or down tilts the aim, Down + Cross attacks low);
special action = R1 or R2, then Circle; quick turn = Down + Circle; run = hold Circle while moving;
Kevin's Pot-Shot = hold the stance still with the .45 Auto until it steadies, then Cross.

## Modern layout

| Button | Action | Original button sent to the game |
|---|---|---|
| Left stick | Move; the camera follows. Pulled back with B: quick turn | Left stick |
| L3 | Sprint (see below). Never while aiming, so it cannot start a special action | Circle while moving |
| Right stick | Look around | none |
| R3 | Tap: camera behind you. Hold (about half a second): switch third / first person. With LB held: the second set's Wait | none / R3 |
| D-pad | Calls: up Go, down Come on, left Help, right Thanks | Right stick |
| LT (hold) | Aim stance. The aim follows the camera and crosshair; with **Auto aim** the camera first turns onto the enemy the game targets (see below) | R1 |
| RB (hold) | Forward stance: aim where the character faces; the left stick tilts the aim | R2 |
| RT | Attack while aiming. Without LT or RB: one quick attack per press. The character raises the weapon at the nearest enemy (the game's own targeting), shoots or swings as soon as the aim is ready, then lowers it; holding RT does nothing more | Cross while aiming; R1, then Cross |
| LB | While aiming: switch target (Auto aim turns the camera onto it). Tap on its own: Wait call. Held with the D-pad or R3: the second set of calls | L1 / R3 / L2 |
| A | Interact, confirm | Cross |
| B | Cancel, put down a carried partner. Held while moving: run. Pulled back on the left stick: quick turn. While aiming (LT or RB): the character's special action | Circle |
| X | Reload | L1 |
| Y | Status screen (items) | Start |
| Start | Map | Triangle |
| Back | Tap: PAUSE options (controller, sound, screen, and RB for Modern settings). Hold (about half a second): ad-lib line | Select, on release / Square |

Every original action has a Modern input, and no two share one:

| Original action | Original | Modern |
|---|---|---|
| Move | Left stick / D-pad | Left stick |
| Quick turn | Down + Circle | Left stick back + B |
| Run | Hold Circle while moving | L3, or hold B while moving |
| Action / confirm | Cross | A |
| Cancel / put down | Circle | B |
| Map | Triangle | Start |
| Status screen | Start | Y |
| Options | Select | Back (tap) |
| Ad-lib | Square | Back (hold) |
| Aim stance (nearest enemy) | R1 | LT (with Auto aim: the camera turns onto it) |
| Forward stance | R2 | RB |
| Attack | Cross in a stance | RT while aiming, or RT alone (quick attack) |
| Low attack | Down + Cross in a stance | LT and look down, then RT; or RB, left stick back, RT |
| Reload | L1 | X |
| Switch target | L1 in a stance | LB while aiming |
| Special action | Circle in a stance | B while aiming (LT + B, or RB + B) |
| Calls | Right stick | D-pad |
| Wait call | R3 | LB tap |
| Second set of calls | L2 + right stick / R3 | LB + D-pad / LB + R3 |

### Special actions

Each character's special action is **LT + B** (or RB + B), the original R1 (or R2) + Circle:

| Character | Special action | Modern |
|---|---|---|
| Kevin Ryman | Kick | LT + B |
| Mark Wilkins | Guard: blocks heavy hits | Hold LT, press B repeatedly |
| Jim Chapman | Play dead: enemies ignore him, the virus rises faster | Hold LT, hold B |
| George Hamilton | Tackle: best right after an enemy attacks | LT + B |
| David King | Wrench throw | LT + B |
| Alyssa Ashcroft | Back step: dodges an attack | LT + B |
| Yoko Suzuki | Escape: slips past enemies | Hold LT, hold B |
| Cindy Lennox | Duck: time it before an attack | LT + B |

Personal items (Kevin's .45 Auto, Mark's handgun, George's Medical Set, David's Tool Belt,
Alyssa's Picking Tool, Yoko's Knapsack, Cindy's Herb Case, Jim's coin) are used from the status
screen (Y), as in the original. Pushing objects (Mark) and crawling through vents (Jim) use A.

Kevin's Pot-Shot charges in the forward stance: hold **RB** with the .45 Auto without moving
until his stance steadies (about two seconds), then press RT. It is only on RB: free aim with LT
never charges it, also when auto aim hands the aim to the game on a locked target (the camera
holds the countdown there), because its stance change made the hands hop each time the aim went
back to free aim ([MODERN_CAMERA.md](MODERN_CAMERA.md#first-person-aiming)).

## Hybrid layout

Hybrid is for the **Fixed camera**: the game's original angles with Modern's buttons and modern
movement instead of tank controls. Choosing the Third or First person camera switches to the
Modern layout above, and choosing Fixed again brings Hybrid back.

| Button | Action | Original button sent to the game |
|---|---|---|
| Left stick / D-pad | Move toward the direction you push **on screen**: up walks away from the camera, down toward it, left and right go left and right. No tank turns. Pushed away from where the character faces with B: quick turn | Left stick (the D-pad as a full push) |
| L3 | Sprint, as in Modern | Circle while moving |
| Right stick | Calls: up Go, down Come on, left Help, right Thanks. While aiming (LT or RB): turns the aim, as with Modern and the Fixed camera | Right stick |
| R3 | Wait call. With LB held: the second set's Wait | R3 |
| LB | While aiming: switch target. Tap on its own: Wait call. Held with the right stick or R3: the second set of calls | L1 / R3 / L2 |
| LT, RB, RT, A, B, X, Y, Start, Back | As in Modern | As in Modern |

**Camera cuts.** When the fixed camera cuts to another angle, the direction you were holding
would point somewhere else in the new view. The game itself keeps the character walking straight
through a cut only while the stick stays within about 10° of where it was, which a thumb rarely
manages; Hybrid widens that to about 35°. Keep pushing roughly the same way and the character
keeps walking the same way; let go of the stick, or push clearly another way, and the new
camera's directions apply. A diagonal push (45°) is far enough to turn.

**Keyboard.** The keyboard's movement keys (the D-pad bindings, WASD by default) also move by
screen direction with Hybrid and the Fixed camera, on Windows and Linux.

How it works: the D-pad is sent to the game as a full left-stick push, which the game's own
analog movement (o2 `6621F0`) already turns into screen-relative movement; the game's D-pad path
is the tank control. `recomp/overrides/reo_hybrid_movement.cpp` widens the game's camera-cut hold
for the player's character. Partners and the other layouts are unchanged.

### Sprint

**Sprint (L3)** beside the layout picker:

- **Click to toggle** (default): click L3 and the character runs until the left stick returns
  to centre. Click again to walk. Clicking while standing still starts running at the next move.
  Aiming (LT, RB or a quick attack) ends the sprint.
- **Hold**: run only while L3 is held.

Sprint holds the game's Circle while moving, so it never runs while aiming: there Circle would
start the special action (Mark's guard, Jim's play dead).

### Auto aim

**Auto aim** (Game options, on by default, also in the in-game settings whatever the camera)
works with the Third and First person cameras. With the Fixed camera the game's own aim already
turns to the nearest enemy. When LT starts an aim, the game picks its own target (the
nearest enemy in front, in range) and the camera glides onto it in about a tenth of a second.
While the right stick (or mouse) and the left stick stay still, the game's own aim keeps the
character on that target, as the original R1 does, so shots, the aim readjust and Kevin's Pot-Shot behave as
in the original game. Looking with the right stick or mouse, or moving, hands the aim back to
the crosshair (free aim) until LB switches to the next target, which the camera turns onto
again. With no enemy in range the aim starts where the camera looks.

### In-game Modern settings

The game's PAUSE screen (Back, or Select on a PS2-style pad) has a **MODERN SETTINGS** row
between SCREEN ADJUST and DEFAULT SETTING. It is always there, with any control layout and any
camera. Choosing it with A, or pressing RB anywhere on PAUSE, opens a page in the
PAUSE window, in the game's own font and colours: up and down choose a row (MORE shows when the
list goes on), left and right change it, and B returns to the PAUSE list. File #2 has no row
yet: there a hint at the bottom right says **RB Modern settings**, and RB opens the same settings
as a panel over the pause menu. The settings:

- **Camera**: Fixed, Third person or First person, switched at once. With Third or
  First person the camera settings follow (distance, shoulder, height, fields of view, follow,
  crosshair, invert, look speeds). First person is experimental. Switching the camera switches
  the control layout with it: Modern for Third and First person, the Fixed camera's Original or
  Hybrid for Fixed.
- **Aiming**: Auto aim (always shown), Move while aiming (Third or First person).
- **Controls**: Control layout (with Fixed: Original or Hybrid; with Third or First person it
  stays Modern, and a note under the page says "Third/First person use Modern" while the row is
  selected), Sprint (L3).
- **HUD (experimental)**: Virus gauge always on, Health, Weapon and ammo (see below).
- **Partners**: Partner chatter, Normal, Less or Off (see below).
- **Photo**: Photo mode (with the Third or First person camera). A starts it: the PAUSE
  screen goes away while the game stays paused, the left stick moves the camera along the view,
  the right stick looks (Invert vertical look applies), LB and RB go down and up, within 6 m of
  the character and in front of walls. A saves the picture as shown, with the picture options and
  screen overlay but without the hint, FPS counter or HUD, as `photo-YYYYMMDD-HHMMSS.png` in the
  data folder's `photos` folder (Game options > Photo mode > Open folder); B returns to the page
  (`runtime/input/photo_mode.h`).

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

It hides in menus, the status screen, dialogue and cutscenes (`runtime/input/hud.h`, drawn by
`present_menu.glsl`).

### Partner chatter

**Game options > Partners > Partner chatter** (and the in-game panel) sets how often the
computer-controlled partners speak their ad-lib lines: **Normal** (the original game), **Less**
(at most one line from each partner every 20 seconds) or **Off**. Your own character's lines,
scripted dialogue and online players are never changed
(`recomp/overrides/reo_partner_chatter.h`).

### How it works

The game reads the original PS2 buttons. With Modern, the game's input bridge
(`recomp/overrides/reo_hw_bridge.cpp`) translates each controller sample through
`runtime/input/modern_layout.h` before the game sees it. The launcher turns it on with
`REO_CONTROL_LAYOUT=modern` and `REO_SPRINT=toggle|hold`. The bridge reads the controllers on
their own and translates only them; keys pressed on the keyboard are added unchanged. The
modern camera gets its own buttons: LT aims it, an R3 tap recentres it and an R3 hold switches
the view. While RB (forward stance) or a quick attack aims, the game turns the character itself.

`tools/input_layout_check/modern_layout_check.cpp` checks every button, the special action from
both stances, the quick turn, the Wait call and the second call set on LB, sprint (and that it
never runs while aiming), the quick attack (one per press), Back's tap and hold, the D-pad calls
and the fixed-camera aim. It runs in the Source checks CI job:

```bash
c++ -std=c++17 -I. tools/input_layout_check/modern_layout_check.cpp -o /tmp/modern-layout-check && /tmp/modern-layout-check
```

Runtime checks can press controller buttons through the layout with
`REO_CONTROL_LAYOUT=modern REO_PAD_SCRIPT_AS_CONTROLLER=1 REO_PAD_SCRIPT=...`, where the script
names the original buttons in their controller positions (for example `L2` is LT), and
`LUP`/`LDOWN`/`LLEFT`/`LRIGHT` push the left stick (`RUP`/`RDOWN`/`RLEFT`/`RRIGHT` the right stick half way, a steady camera pan). `REO_TEST_CHARACTER=0-7` picks the character
(Right that many times on the character screen) and `REO_ACTOR_LOG=1` logs the player's
character id and action bytes (record `+0x8..+0x17`; stance `+8`, substate `+9`) whenever they
change, which shows a special action starting.
