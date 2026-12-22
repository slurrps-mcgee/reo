#pragma once
// Modern controller layout (launcher Controls > Control layout > Modern; REO_CONTROL_LAYOUT=modern).
//
// Translates one controller sample, by button position (Xbox names; the launcher's default map
// puts A on Cross, B on Circle, X on Square, Y on Triangle, LB/RB on L1/R1, LT/RT on L2/R2), into
// the original game's buttons:
//
//   A        Cross     interact / confirm  Start    Triangle  map
//   B        Circle    cancel / put down; held while moving: run; with the stick back: quick
//                      turn; while aiming (LT or RB): the character's special action
//   X        L1        reload                       Back     Select    tap: options (pauses)
//   Y        Start     status (items)                        Square    hold: ad-lib line
//   LT       R1        aim stance (the camera aims: free aim, or Auto aim's nearest enemy)
//   RB       R2        forward stance: aim where the character faces (the stick tilts the aim)
//   RT       Cross     attack while aiming; alone, one quick attack or shot at the nearest enemy
//                      per press (R1 until the aim is up, then Cross, then the weapon goes down)
//   LB       L1 while aiming (switch target); otherwise L2 held (second call set with the
//            D-pad), and a tap on its own is the Wait call (R3)
//   L3       Circle    sprint: click to toggle (until the left stick centres) or hold; never
//                      while aiming, so it cannot start a special action
//   R3       -         camera: tap = camera behind you, hold = third / first person; with LB
//                      held, the game's R3 (the second set's Wait)
//   D-pad    right stick  calls: up Go, down Come on, left Help, right Thanks
//   Right stick: the modern camera; with the fixed camera, it turns the aim while aiming.
//
// Hybrid (REO_CONTROL_LAYOUT=hybrid) is Modern with the third and first person camera. With the
// fixed camera (Options::hybrid) it keeps Modern's buttons, except:
//   D-pad    left stick  moves like the stick, toward that direction on screen (no tank turns)
//   Right stick          calls, as in the original game (while aiming it still turns the aim)
//   R3       R3          the Wait call (there is no camera to recentre)
// and recomp/overrides/reo_hybrid_movement.cpp keeps the direction through camera cuts.
//
// Original (or no REO_CONTROL_LAYOUT) leaves every sample unchanged.
#include <cstdint>
#include <cstdlib>
#include <cstring>

namespace reo::modern_layout {
// Button bits, active-high, in pad2ButtonBit order (reo_hw_bridge.cpp).
enum : std::uint16_t {
    SELECT = 1u << 0, L3 = 1u << 1, R3 = 1u << 2, START = 1u << 3, UP = 1u << 4, RIGHT = 1u << 5,
    DOWN = 1u << 6, LEFT = 1u << 7, L2 = 1u << 8, R2 = 1u << 9, L1 = 1u << 10, R1 = 1u << 11,
    TRIANGLE = 1u << 12, CIRCLE = 1u << 13, CROSS = 1u << 14, SQUARE = 1u << 15
};
struct Options {
    bool enabled = false;
    bool sprint_hold = false;  // REO_SPRINT=hold; toggle otherwise
    bool hybrid = false;       // Hybrid with the fixed camera (modern_settings::hybrid_fixed)
    // Without the live settings (checks): Hybrid counts as the fixed camera's.
    static Options from_environment() {
        Options o;
        const char* layout = std::getenv("REO_CONTROL_LAYOUT");
        o.hybrid = layout && !std::strcmp(layout, "hybrid");
        o.enabled = o.hybrid || (layout && !std::strcmp(layout, "modern"));
        const char* sprint = std::getenv("REO_SPRINT");
        o.sprint_hold = sprint && !std::strcmp(sprint, "hold");
        return o;
    }
};
struct Pad {
    std::uint16_t pressed = 0;  // active-high
    std::uint8_t right_x = 0x80, right_y = 0x80, left_x = 0x80, left_y = 0x80;
    bool aim_ready = false;  // the game's aim is up: the character can fire or swing now
};
struct State {
    bool sprinting = false, previous_l3 = false, sprint_moved = false;
    unsigned quick_attack_samples = 0;  // samples RT has been held without an aim button
    unsigned quick_attack_fired = 0;    // the sample the quick attack's Cross started (0: not yet)
    unsigned back_samples = 0;          // samples Back has been held
    bool back_used = false;             // this hold already played the ad-lib line
    unsigned select_pulse = 0, adlib_pulse = 0;  // samples left of a Select / Square press
    unsigned r3_samples = 0;            // samples R3 has been held
    bool r3_used = false;               // this hold already switched the view
    unsigned recentre_pulse = 0, view_pulse = 0;  // samples left of a camera button press
    unsigned lb_samples = 0;            // samples LB has been held without aiming
    bool lb_used = false;               // this hold made a call (D-pad or R3) or aimed
    unsigned wait_pulse = 0;            // samples left of the game's R3 (Wait call)
};
struct Result {
    Pad game;                   // what the game reads
    std::uint16_t camera = 0;   // the modern camera's buttons, in its original meaning
                                // (R1 aims with the camera, R3 recentres, L3 switches the view)
    bool game_aim = false;      // the game aims on its own (RB, quick attack): the camera leaves
                                // the character's facing alone
};
// A quick attack holds R1 (the game aims at the nearest enemy) until the aim is up (Pad::aim_ready),
// at least quick_attack_min samples (16 ms apart) and at most quick_attack_wait: the game ignores
// Cross while the weapon is still being raised. Then Cross for quick_attack_fire samples, and R1
// stays quick_attack_after samples more so the shot or swing plays out; holding RT longer does
// nothing more (one quick attack per press).
constexpr unsigned quick_attack_min = 4, quick_attack_wait = 90;
constexpr unsigned quick_attack_fire = 6, quick_attack_after = 24;
// Samples R3 is held before it switches the view (about 0.45 s), and how long a camera button
// press lasts, so a camera running at 30 frames a second sees it.
constexpr unsigned r3_hold_samples = 28, camera_pulse_samples = 4;
constexpr int stick_dead_zone = 32;

inline bool deflected(std::uint8_t x, std::uint8_t y) {
    return std::abs(int(x) - 0x80) > stick_dead_zone || std::abs(int(y) - 0x80) > stick_dead_zone;
}

// camera_owns_right: the modern camera (third or first person) uses the right stick.
inline Result translate(const Pad& in, State& s, const Options& o, bool camera_owns_right) {
    Result r;
    if (!o.enabled) {
        r.game = in;
        r.camera = in.pressed;
        return r;
    }
    const auto held = [&](std::uint16_t bit) { return (in.pressed & bit) != 0; };
    const bool lt = held(L2), rt = held(R2), lb = held(L1), rb = held(R1);
    const bool aiming = lt || rb;
    Pad& g = r.game;
    g.left_x = in.left_x; g.left_y = in.left_y;
    std::uint16_t out = 0;
    if (held(CROSS)) out |= CROSS;
    if (held(CIRCLE)) out |= CIRCLE;
    if (held(SQUARE)) out |= L1;
    if (held(TRIANGLE)) out |= START;
    if (held(START)) out |= TRIANGLE;
    if (lt) out |= R1;              // aim stance
    else if (rb) out |= R2;         // forward stance
    if (lb) out |= aiming ? L1 : L2;
    // LB without aiming: held, the second call set (L2 with the D-pad or R3); a tap on its own
    // (released before r3_hold_samples, nothing else used) is the Wait call (R3).
    const bool dpad = held(UP) || held(DOWN) || held(LEFT) || held(RIGHT);
    // Hybrid, fixed camera: the D-pad is a full stick push in its direction (unless the stick
    // moves already), so the game's camera-relative movement takes it instead of its tank turns.
    if (o.hybrid && dpad && !deflected(in.left_x, in.left_y)) {
        g.left_x = held(LEFT) ? 0x00 : held(RIGHT) ? 0xff : 0x80;
        g.left_y = held(UP) ? 0x00 : held(DOWN) ? 0xff : 0x80;
    }
    if (lb) {
        ++s.lb_samples;
        if (aiming || (dpad && !o.hybrid) || held(R3) || (o.hybrid && deflected(in.right_x, in.right_y))) s.lb_used = true;
    } else {
        if (s.lb_samples && !s.lb_used && s.lb_samples < r3_hold_samples) s.wait_pulse = camera_pulse_samples;
        s.lb_samples = 0; s.lb_used = false;
    }
    if (lb && !aiming && held(R3)) out |= R3;
    if (o.hybrid && held(R3)) out |= R3;  // no camera: R3 is the game's Wait call
    if (s.wait_pulse) { --s.wait_pulse; out |= R3; }
    bool quick_attack = false;
    if (rt && aiming) {
        out |= CROSS;
        s.quick_attack_samples = 0; s.quick_attack_fired = 0;
    } else if (rt) {
        constexpr unsigned done = ~0u;
        if (s.quick_attack_samples != done) {
            const unsigned n = ++s.quick_attack_samples;
            if (!s.quick_attack_fired && n >= quick_attack_min && (in.aim_ready || n >= quick_attack_wait))
                s.quick_attack_fired = n;
            const unsigned fired = s.quick_attack_fired;
            if (fired && n >= fired + quick_attack_fire + quick_attack_after) {
                s.quick_attack_samples = done;
            } else {
                quick_attack = true;
                out |= R1;
                if (fired && n < fired + quick_attack_fire) out |= CROSS;
            }
        }
    } else {
        s.quick_attack_samples = 0; s.quick_attack_fired = 0;
    }
    // Sprint: Circle while the left stick moves the character. Never in a stance or a quick
    // attack: there Circle is the special action (Mark's guard, Jim's play dead, ...).
    const bool l3 = held(L3), moving = deflected(g.left_x, g.left_y);
    const bool stance = (out & (R1 | R2)) != 0;
    if (o.sprint_hold) s.sprinting = l3;
    else {
        // A click starts (or stops) sprinting; it ends when the stick centres after moving.
        if (l3 && !s.previous_l3) { s.sprinting = !s.sprinting; s.sprint_moved = false; }
        if (s.sprinting && moving) s.sprint_moved = true;
        if (s.sprinting && s.sprint_moved && !moving) s.sprinting = false;
    }
    s.previous_l3 = l3;
    if (stance && !o.sprint_hold) s.sprinting = false;
    if (s.sprinting && moving && !stance) out |= CIRCLE;
    // Calls: the D-pad drives the game's right stick; in Hybrid with the fixed camera the right
    // stick itself does, except while aiming.
    if (o.hybrid) {
        g.right_x = aiming ? 0x80 : in.right_x;
        g.right_y = aiming ? 0x80 : in.right_y;
    } else {
        g.right_x = held(LEFT) ? 0x00 : held(RIGHT) ? 0xff : 0x80;
        g.right_y = held(UP) ? 0x00 : held(DOWN) ? 0xff : 0x80;
    }
    // Fixed camera: while aiming, the right stick turns the aim (the left stick does in the
    // original game) unless the left stick already does.
    if (!camera_owns_right && aiming && !moving && deflected(in.right_x, in.right_y)) {
        g.left_x = in.right_x; g.left_y = in.right_y;
    }
    // Back: a tap opens the options screen (Select) when let go; held, it plays an ad-lib line
    // (Square) once.
    if (held(SELECT)) {
        if (++s.back_samples >= r3_hold_samples && !s.back_used) { s.back_used = true; s.adlib_pulse = camera_pulse_samples; }
    } else {
        if (s.back_samples && !s.back_used) s.select_pulse = camera_pulse_samples;
        s.back_samples = 0; s.back_used = false;
    }
    if (s.select_pulse) { --s.select_pulse; out |= SELECT; }
    if (s.adlib_pulse) { --s.adlib_pulse; out |= SQUARE; }
    g.pressed = out;
    // R3: a tap recentres the camera behind the character; held, it switches the view once.
    // With LB held it is the game's R3 (above) and the camera ignores it.
    if (held(R3) && !(lb && !aiming) && !o.hybrid) {
        if (++s.r3_samples >= r3_hold_samples && !s.r3_used) { s.r3_used = true; s.view_pulse = camera_pulse_samples; }
    } else {
        if (s.r3_samples && !s.r3_used) s.recentre_pulse = camera_pulse_samples;
        s.r3_samples = 0; s.r3_used = false;
    }
    std::uint16_t camera = lt ? R1 : 0;
    if (s.recentre_pulse) { --s.recentre_pulse; camera |= R3; }
    if (s.view_pulse) { --s.view_pulse; camera |= L3; }
    r.camera = camera;
    r.game_aim = (rb && !lt) || quick_attack;
    return r;
}
}  // namespace reo::modern_layout
