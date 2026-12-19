// Checks runtime/input/modern_layout.h: every Modern button, sprint (toggle and hold), the quick
// attack, the D-pad calls, the fixed-camera right-stick aim and the camera's buttons.
// c++ -std=c++17 -I. tools/input_layout_check/modern_layout_check.cpp -o /tmp/modern-layout-check
#include "runtime/input/modern_layout.h"
#include <cstdio>

using namespace reo::modern_layout;
static int checks = 0, failures = 0;
static void check(bool ok, const char* what) {
    ++checks;
    if (!ok) { ++failures; std::printf("FAIL: %s\n", what); }
}
static Result once(std::uint16_t pressed, bool camera_right = true, Pad base = {}) {
    State s; Options o; o.enabled = true;
    base.pressed = pressed;
    return translate(base, s, o, camera_right);
}

int main() {
    {   // Original leaves everything alone.
        State s; Options o;
        Pad in{std::uint16_t(L2 | UP), 0x10, 0x20, 0x30, 0x40};
        auto r = translate(in, s, o, true);
        check(r.game.pressed == (L2 | UP) && r.game.right_x == 0x10 && r.game.left_y == 0x40 && r.camera == (L2 | UP),
              "original layout is unchanged");
    }
    check(once(CROSS).game.pressed == CROSS, "A interacts (Cross)");
    check(once(CIRCLE).game.pressed == CIRCLE, "B cancels (Circle)");
    check(once(SQUARE).game.pressed == L1, "X reloads (L1)");
    check(once(TRIANGLE).game.pressed == START, "Y opens the status screen (Start)");
    check(once(START).game.pressed == TRIANGLE, "Start opens the map (Triangle)");
    check(once(SELECT).game.pressed == SQUARE, "Back plays an ad-lib line (Square)");
    {
        auto r = once(L2);
        check(r.game.pressed == R1 && r.camera == R1 && !r.game_aim, "LT aims with the camera");
        r = once(L2 | R2);
        check(r.game.pressed == (R1 | CROSS), "RT fires while LT aims");
        r = once(R1);
        check(r.game.pressed == R1 && r.camera == 0 && r.game_aim, "RB aims with the game's targeting");
        r = once(R1 | R2);
        check(r.game.pressed == (R1 | CROSS) && r.game_aim, "RT fires while RB aims");
        r = once(L1);
        check(r.game.pressed == L2, "LB changes the call set when not aiming");
        r = once(L1 | L2);
        check(r.game.pressed == (L1 | R1), "LB switches target while aiming");
        r = once(R3);
        check(r.game.pressed == 0 && r.camera == L3, "R3 switches the camera view only");
        r = once(L2 | R3);
        check(r.camera == (R1 | L3), "camera sees aim and view switch together");
    }
    {   // Quick attack: R1 at once, Cross after the delay, released with RT.
        State s; Options o; o.enabled = true;
        Pad in; in.pressed = R2;
        auto r = translate(in, s, o, true);
        check(r.game.pressed == R1 && r.game_aim, "quick attack raises the weapon first");
        for (unsigned i = 0; i < quick_attack_delay; ++i) r = translate(in, s, o, true);
        check(r.game.pressed == (R1 | CROSS), "quick attack then attacks");
        in.pressed = 0;
        r = translate(in, s, o, true);
        check(r.game.pressed == 0 && !r.game_aim, "quick attack ends with RT");
        in.pressed = R2;
        r = translate(in, s, o, true);
        check(r.game.pressed == R1, "a new quick attack waits again");
    }
    {   // Sprint toggle.
        State s; Options o; o.enabled = true;
        Pad still; Pad moving; moving.left_y = 0x00;
        Pad click = moving; click.pressed = L3;
        check(translate(moving, s, o, true).game.pressed == 0, "walking without sprint");
        check(translate(click, s, o, true).game.pressed == CIRCLE, "L3 click starts sprinting");
        check(translate(moving, s, o, true).game.pressed == CIRCLE, "sprint continues after the click");
        check(translate(still, s, o, true).game.pressed == 0, "centring the stick ends sprint");
        check(translate(moving, s, o, true).game.pressed == 0, "moving again walks");
        Pad click_still = still; click_still.pressed = L3;
        translate(click_still, s, o, true);
        check(translate(still, s, o, true).game.pressed == 0 && s.sprinting, "click while still waits for movement");
        check(translate(moving, s, o, true).game.pressed == CIRCLE, "then sprints when moving");
        translate(click, s, o, true);
        check(translate(moving, s, o, true).game.pressed == 0, "a second click stops sprinting");
    }
    {   // Sprint hold.
        State s; Options o; o.enabled = true; o.sprint_hold = true;
        Pad moving; moving.left_x = 0xff;
        Pad hold = moving; hold.pressed = L3;
        check(translate(hold, s, o, true).game.pressed == CIRCLE, "hold L3 sprints");
        check(translate(moving, s, o, true).game.pressed == 0, "releasing L3 walks");
    }
    {   // D-pad calls drive the game's right stick; the D-pad itself is not sent.
        auto r = once(UP);
        check(r.game.pressed == 0 && r.game.right_y == 0x00 && r.game.right_x == 0x80, "D-pad up is right stick up");
        r = once(RIGHT | DOWN);
        check(r.game.right_x == 0xff && r.game.right_y == 0xff, "D-pad right+down is right stick right+down");
        Pad camera_stick; camera_stick.right_x = 0x00;
        r = once(0, true, camera_stick);
        check(r.game.right_x == 0x80, "the camera's right stick is not a call");
    }
    {   // Fixed camera: the right stick turns the aim while aiming.
        Pad stick; stick.right_x = 0x00; stick.right_y = 0x80;
        auto r = once(L2, false, stick);
        check(r.game.left_x == 0x00, "fixed camera: right stick aims while aiming");
        r = once(0, false, stick);
        check(r.game.left_x == 0x80, "fixed camera: right stick does nothing without aiming");
        r = once(L2, true, stick);
        check(r.game.left_x == 0x80, "modern camera: the right stick stays with the camera");
        Pad both = stick; both.left_x = 0xff;
        r = once(L2, false, both);
        check(r.game.left_x == 0xff, "fixed camera: the left stick wins");
    }
    std::printf("{\"passed\":%s,\"checks\":%d}\n", failures ? "false" : "true", checks);
    return failures ? 1 : 0;
}
