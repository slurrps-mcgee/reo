# Modern camera (File #1 and File #2)

An over-the-shoulder third-person camera and a first-person view for Resident
Evil Outbreak File #1 and File #2, built on the native room camera (see
[native-gameplay/HYBRID_INTEGRATION_PLAN.md](native-gameplay/HYBRID_INTEGRATION_PLAN.md),
steps 1–1e). It replaces the fixed camera angles during ordinary play and works
with a controller and with keyboard and mouse.

## Turning it on

Launcher: **Controls > Camera**, choose the **Camera mode**:

| Camera mode | Effect |
|---|---|
| Fixed (original angles) | The game's own fixed camera angles (default) |
| Third person | Over-the-shoulder camera that follows the character; L3 (Z), or holding R3 with the Modern control layout, switches to first person |
| First person | View from the character's eyes; L3 (Z), or holding R3 with the Modern control layout, switches to third person |

Third and first person apply to the selected game when its installed build contains
the native camera (otherwise a line in the tab says so and the original camera is
used). Settings apply on the next launch. `settings.json` stores the choice as
`ModernCamera.Enabled` (false for Fixed) and `ModernCamera.View` (`third`/`first`),
so settings written by older launchers keep their choice.

| Setting | Effect |
|---|---|
| Mouse look | Mouse turns the camera. Fullscreen captures the cursor at once; in a window, click into the game first |
| Invert vertical look | Up/down reversed for stick and mouse |
| Mouse sensitivity | 10–400 % of 0.06° per mouse count |
| Stick look speed | 10–400 % of 4°/3° per frame (horizontal/vertical) at full tilt |
| Distance | Camera distance behind the character (60–600, default 170) |
| Camera shoulder | Right or left shoulder |
| Shoulder offset | Sideways offset from the shoulder (0–120, default 45) |
| Height | Camera height above the character's feet (100–220, default 155; first person is at the head) |
| Field of view | Vertical field of view in degrees (30–90, default 50; the rooms' own cameras use about 40) |
| Aiming field of view | Field of view while aiming (25–90, default 40); it glides in and out with the aim |
| Camera follows the character | Moving swings the camera behind the character (default on, see below) |
| Move while aiming | Walk slowly (45 units a second) with the weapon raised; off: stand still as in the original |
| Show crosshair | Crosshair at the screen centre whenever the modern camera is on, in third and first person (default on) |

## Follow camera and free look

Moving the character (left stick, or the D-pad keys) swings the camera behind the character, as in the
Resident Evil 2 and 4 remakes; the right stick or the mouse orbits and tilts the camera on its
own. After a look, the camera stays where you put it for `look_hold` (1.2) seconds of moving
before it starts following again. Walking toward the camera (more than 135 degrees from its
view) does not spin it round, and knockbacks or other moves without input do not turn it.
**R3** (X on the keyboard) is "camera behind you": the camera glides straight behind the
character in `recentre_time` (0.08) seconds. The follow uses the glide `follow_time` (0.45 s)
and is off while aiming and in first person. Ideas from
[REO-ModernCam](https://github.com/RaccoonRecomp/REO-ModernCam) (MIT), a recreation of Snippy's
Outbreak ModernCam.

## Controls

| Action | Controller | Keyboard and mouse |
|---|---|---|
| Look | Right stick | Mouse |
| Walk forward / sideways / back relative to the camera | Left stick | Movement keys (WASD by default) |
| Aim: the camera moves closer (first person: up and back, behind the gun), the character and gun turn to the crosshair | Hold R1 | Hold right mouse button (or the R1 key) |
| Move while aiming (no walk animation) | Left stick | Movement keys |
| Fire / action | Cross | Left mouse button (or the Cross key) |
| Switch third / first person | L3 | L3 key (Z by default) |
| Switch shoulder (or recentre, see settings) | R3 | R3 key (X by default) |
| Zoom | — | Mouse wheel |
| Free / capture the cursor | — | C / click in the window |

Arrow keys still turn the camera like the right stick. While the camera runs, the
game does not see the right stick, so right-stick ad-libs are off.

With the **Modern** control layout ([CONTROL_LAYOUT.md](CONTROL_LAYOUT.md)), a controller aims
with LT, fires with RT, switches third / first person with R3 and makes calls with the D-pad,
so calls work while the camera runs.

## Smooth camera motion (60 fps)

The game updates 30 times per second. Camera motion is also shown on the in-between
display frame: the repeated frame is reprojected with the frame's depth buffer into
the camera halfway to the next update, in first and third person
([native-gameplay/FRAME_DECOUPLING.md](native-gameplay/FRAME_DECOUPLING.md)).
Characters still move at 30 Hz. `REO_CAMERA_WARP=0` turns it off.

## Smooth transitions

Changes glide over a fraction of a second instead of cutting, at the same real-time speed
at 30 and 60 FPS:

| Change | Before | Now | Tuning key (seconds, 0 = instant) |
|---|---|---|---|
| Aim (R1) on or off | the eye cut about 80 units in one frame | glides, about 0.2 s | `aim_blend` (0.06) |
| Wall behind the camera | pushed in, then jumped back out | still moves in at once (never shows through a wall), glides back out | `wall_return` (0.12) |
| First-person walk and aim animations | eye followed the head bone (up to 11 units of shake per frame) | follows a smoothed head (3 units at most) | `head_smoothing` (0.08) |

Measured with the launcher's gameplay runtime check at 60 FPS: the largest one-frame jump
away from the character went from 72.9 to 5.8 units (27.9 with a 500-unit camera pushed
into walls).

## First-person aiming

The eye is at the character's head (`eye_ahead`, 8 units in front of the head joint, and
`eye_height` 150 above the feet). The character's own body stays drawn and the first-person near
plane is moved out to 25 units (`fp_near`), so the head, the arms and the gun around the eye are
clipped and nothing floats in view, aiming or looking down included (checked in runtime check
screenshots). The game's near-camera hide test (0x5C0870, radii at 0x70A6D0) does not apply to
the player's own character (checked: a 300-unit radius still drew it).

`hide_body=1` instead leaves the body out of the frame's scene draw (File #1): the actor's render
byte is cleared only while the game's scene draw (submain 0x371BA0) runs and restored right
after, so the game's logic never sees it. The weapon is a separate model and stays drawn, so it
floats in front of the camera; this is why the near plane is the default.

While aiming, the eye rises and moves back and to the left of the head (`fp_aim_up` 26,
`fp_aim_back` 18, `fp_aim_side` -12) and the near plane moves out to 40 units (`fp_aim_near`), so
the hands and gun sit in the lower right and the middle of the screen stays clear, in the style
of recent first-person Resident Evil games. The near plane returns to `fp_near` when the aim ends.

The view controls the aim: while aiming, the character and gun turn to the crosshair and the
shot lands on it (the game's auto-aim turn is replaced every frame). Small crosshair changes
(under `steady_aim`, 0.6°, with the sticks still) keep the last aim, so an idle camera does not
make the character re-aim.

Kevin's Pot-Shot (the power shot of the .45 Auto: hold the aim still until his stance steadies,
then fire) charges only while the aim's elevation rests on one of the game's aim poses (level,
up or down). The game counts down character `+0x10` from 15 once the aim is ready (substate
`+0x9` = 1) and arms the shot (`+0xBA5` = 9) about a second after it reaches 0; any other
elevation restarts the count. Free aim writes the exact camera elevation, so it does not charge;
RB (the forward stance, the game's own aim) does. An earlier version snapped a steady free aim onto the level pose,
but in first person the hands hopped each time the aim settled or moved, so it was removed.

## Auto aim

With `auto_aim=1` (Game options > Auto aim, default on), an aim that starts with LT, and each LB
target switch, glide the camera onto the enemy the game targets (character `+0x24`, set when
the aim stance `+0x8` is entered; enemy records from 0x42EB00, 0xD90 apart, position at
`+0x38`) in `lock_time` (0.06), aiming `lock_height` (110) units above its feet. While the right
stick, the mouse and the left stick stay still, the game's own aim keeps the character on the
target (as the original R1 does) and the camera follows it. A look or a move returns to free aim until the
next target. Each aim writes a `[NATIVE-ROOM-CAMERA-AIM]` line (frames, frames the game held the
aim, locks, target, the character substates seen) when `REO_CAMERA_TPS_LOG` is set. File #2's
enemy records are not mapped yet, so it has no auto aim.

## In-game settings

The PAUSE screen's **RB Modern settings** panel (see
[CONTROL_LAYOUT.md](CONTROL_LAYOUT.md#in-game-modern-settings)) changes the camera while
playing: `runtime/input/modern_settings.h` bumps a generation number, and the camera maps the
values onto its parameters at the next update (distance, shoulder side and offset, height,
fields of view, follow, move while aiming, crosshair, invert, stick and mouse speeds, auto aim
and the view).

The panel's **Camera** row switches between Fixed, Third person and First person during play
(File #1). The launcher always installs the camera for File #1 builds that contain it
(`REO_CAMERA_MOD=tps`, with `REO_CAMERA_VIEW=fixed` when Fixed is chosen); while Fixed is
selected the camera hook runs the game's own room camera and gives the right stick and mouse
back to the game. The panel recommends the Original control layout with the Fixed camera.

## Modern TPS facing

Forward input turns the character toward the camera heading at up to `turn_rate`
degrees per frame. Sideways and backward input use the game's camera-relative analog
movement. Releasing the stick keeps the last movement heading. Holding aim turns the
character toward the crosshair. `face=0` leaves movement facing to the game.

A frame the native camera refuses no longer shows the room's fixed angle: the original
camera still evaluates it, then the modern view is published again. Scripted camera
selections (doors, events) hand the camera back to the game only after they last
`yield_delay` frames (default 20).

## How it works

- The native room camera (`recomp/overrides/native_camera/`) replaces the room
  camera (File #1 o2 `0x5BED30`, File #2 o2 `0x5DF720`). The modern camera
  replaces its eye/aim after the native camera has selected the room camera
  record, then publishes the view through the game's own renderer command.
- Walking uses the game's own analog movement, which moves relative to the
  published camera; the launcher sends movement keys as the left stick.
- Aiming: after the game's aim update (File #1 `0x586AA0`, File #2 `0x5A2020`) the
  character's yaw and gun elevation (`+0xBC8` / `+0xBE0`) point at the crosshair
  point (the screen-centre ray hit-tested against the room), measured from the gun.
- The camera follows the animated player model as it lowers during a crouch or fall.
- Both views check room geometry from the player's current position and pull the
  camera in before it reaches a wall. Movement while aiming also checks room geometry.
- Room culling still follows the room camera record nearest the character.
- Door and event cameras keep the original angle; the camera returns when
  ordinary play resumes. Cutscenes are unaffected.
- Mouse: SDK patch `0132-mouse-look-capture.patch` adds raw mouse input and
  cursor capture; the crosshair is drawn by the present shader.
- Co-op: the camera writes the local player's yaw, aim elevation and strafing
  position; the game's own actor sync sends them to the other players (verified
  with two File #2 clients: identical values on both after settling).

Game switches (set by the launcher): `REO_NATIVE_ROOM_CAMERA=1`,
`REO_CAMERA_MOD=tps`, `REO_CAMERA_MOUSE=0|1`, `REO_CAMERA_VIEW=third|first|fixed`,
`REO_CAMERA_TPS=distance=…,side=…,mouse_sens=…,yaw_speed=…,pitch_speed=…,invert_y=…`
(also `crosshair`, `r3`, `pivot`, `pitch`, `aim_distance`, `aim_side`, `aim_pivot`, `gun_height`,
`smoothing`, `pitch_min`, `pitch_max`, `zoom_step`, `turn_sign`, `eye_height`,
`eye_ahead`, `aim_up`, `aim_down`, `strafe`, `strafe_speed`, `body_radius`, `face`, `turn_rate`,
`yield_delay`, `aim_blend`, `wall_return`, `head_smoothing`, `fp_aim_up`, `fp_aim_back`,
`fp_aim_side`, `fp_aim_near`, `hide_body`, `fp_near`, `auto_aim`, `lock_time`, `lock_height`, `steady_aim`).
`REO_CAMERA_TPS_LOG=frames` writes one `[NATIVE-ROOM-CAMERA-TPS-FRAME]` line per camera
update (actor, follow pivot, eye, wall reach, frame step); the launcher's gameplay runtime
check sets it and fails if the eye moves 40 units or more away from the character in one
update. Updates logged with `snap=1` start the camera again where the game left it (after a
scene or a view switch) and are not counted.

## Limits

- Moving while aiming slides the character in the aim pose (the engine has no
  separate upper/lower body animation).
- Geometry that no fixed camera ever showed can pop in or show room edges.
- NPCs and props can come between the camera and the character (collision is
  against room walls only).
- Other disc versions are not supported.
