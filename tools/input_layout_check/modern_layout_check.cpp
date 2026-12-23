// Checks runtime/input/modern_layout.h: every Modern button, sprint (toggle and hold), the quick
// attack, the D-pad calls, the fixed-camera right-stick aim and the camera's buttons; and
// runtime/input/modern_settings.h: the in-game Modern settings panel and its settings text.
// c++ -std=c++17 -I. tools/input_layout_check/modern_layout_check.cpp -o /tmp/modern-layout-check
#include "runtime/input/modern_layout.h"
#include "runtime/input/modern_settings.h"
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
    {   // Hybrid with the fixed camera: Modern's buttons, the D-pad moves, the right stick calls.
        const auto hybrid = [](std::uint16_t pressed, Pad base = {}) {
            State s; Options o; o.enabled = true; o.hybrid = true;
            base.pressed = pressed;
            return translate(base, s, o, false);
        };
        auto r = hybrid(RIGHT);
        check(r.game.left_x == 0xff && r.game.left_y == 0x80 && (r.game.pressed & RIGHT) == 0,
              "hybrid: D-pad right is a full stick push right, not a tank turn");
        r = hybrid(UP | LEFT);
        check(r.game.left_x == 0x00 && r.game.left_y == 0x00 && r.game.right_x == 0x80 && r.game.right_y == 0x80,
              "hybrid: D-pad diagonals move diagonally and make no call");
        Pad moving; moving.left_x = 0x10;
        r = hybrid(DOWN, moving);
        check(r.game.left_x == 0x10 && r.game.left_y == 0x80, "hybrid: the stick wins over the D-pad");
        Pad call; call.right_y = 0x00;
        r = hybrid(0, call);
        check(r.game.right_y == 0x00 && r.game.left_y == 0x80, "hybrid: the right stick makes the calls (up: Go)");
        r = hybrid(L2, call);
        check(r.game.pressed == R1 && r.game.right_y == 0x80 && r.game.left_y == 0x00,
              "hybrid: while aiming the right stick turns the aim and makes no call");
        r = hybrid(L1, call);
        check((r.game.pressed & L2) && r.game.right_y == 0x00, "hybrid: LB + right stick: the second set of calls");
        r = hybrid(R3);
        check((r.game.pressed & R3) && r.camera == 0, "hybrid: R3 is the Wait call, no camera button");
        r = hybrid(L2 | R2);
        check(r.game.pressed == (R1 | CROSS), "hybrid: LT aims and RT fires as in Modern");
        {   // Sprint counts a D-pad walk as moving.
            State s; Options o; o.enabled = true; o.hybrid = true;
            Pad p; p.pressed = std::uint16_t(L3 | UP);
            translate(p, s, o, false);
            p.pressed = UP;
            check((translate(p, s, o, false).game.pressed & CIRCLE) != 0, "hybrid: L3 sprints while the D-pad walks");
        }
        {   // A tap of LB is still the Wait call; LB used with the right stick is not.
            State s; Options o; o.enabled = true; o.hybrid = true;
            Pad lb; lb.pressed = L1; lb.right_y = 0x00; Pad none;
            translate(lb, s, o, false);
            check((translate(none, s, o, false).game.pressed & R3) == 0, "hybrid: LB with a right-stick call is no Wait tap");
        }
    }
    check(once(CROSS).game.pressed == CROSS, "A interacts (Cross)");
    check(once(CIRCLE).game.pressed == CIRCLE, "B cancels (Circle)");
    check(once(SQUARE).game.pressed == L1, "X reloads (L1)");
    check(once(TRIANGLE).game.pressed == START, "Y opens the status screen (Start)");
    check(once(START).game.pressed == TRIANGLE, "Start opens the map (Triangle)");
    {   // Back: tap = options (Select, on release), hold = ad-lib (Square once).
        State s; Options o; o.enabled = true;
        Pad back; back.pressed = SELECT; Pad none;
        auto r = translate(back, s, o, true);
        check(r.game.pressed == 0, "Back waits for tap or hold");
        r = translate(none, s, o, true);
        check(r.game.pressed == SELECT, "Back tap opens the options screen (Select)");
        for (unsigned i = 0; i < camera_pulse_samples; ++i) r = translate(none, s, o, true);
        check(r.game.pressed == 0, "the Select press ends");
        for (unsigned i = 0; i < r3_hold_samples; ++i) r = translate(back, s, o, true);
        check(r.game.pressed == SQUARE, "Back held plays an ad-lib line (Square)");
        for (unsigned i = 0; i < 40; ++i) r = translate(back, s, o, true);
        check(r.game.pressed == 0, "one ad-lib line per hold");
        r = translate(none, s, o, true);
        check(r.game.pressed == 0, "letting go of a hold does not open the options screen");
    }
    {
        auto r = once(L2);
        check(r.game.pressed == R1 && r.camera == R1 && !r.game_aim, "LT aims with the camera");
        r = once(L2 | R2);
        check(r.game.pressed == (R1 | CROSS), "RT fires while LT aims");
        r = once(R1);
        check(r.game.pressed == R2 && r.camera == 0 && r.game_aim, "RB is the forward stance (R2)");
        r = once(R1 | R2);
        check(r.game.pressed == (R2 | CROSS) && r.game_aim, "RT attacks in the forward stance");
        r = once(L2 | CIRCLE);
        check(r.game.pressed == (R1 | CIRCLE), "LT + B: special action from the aim stance (R1 + Circle)");
        r = once(R1 | CIRCLE);
        check(r.game.pressed == (R2 | CIRCLE), "RB + B: special action from the forward stance (R2 + Circle)");
        r = once(L2 | R1);
        check(r.game.pressed == R1, "LT and RB together: the aim stance only");
        r = once(L1);
        check(r.game.pressed == L2, "LB changes the call set when not aiming");
        r = once(L1 | L2);
        check(r.game.pressed == (L1 | R1), "LB switches target while aiming");
        r = once(R3);
        check(r.game.pressed == 0 && r.camera == 0, "R3 alone is never sent to the game");
        Pad back_turn; back_turn.pressed = CIRCLE; back_turn.left_y = 0xff;
        State bs; Options bo; bo.enabled = true;
        r = translate(back_turn, bs, bo, true);
        check(r.game.pressed == CIRCLE && r.game.left_y == 0xff, "stick back + B: quick turn (Down + Circle)");
    }
    {   // LB: a tap alone is the Wait call (R3); held with the D-pad or R3, the second call set.
        State s; Options o; o.enabled = true;
        Pad lb; lb.pressed = L1; Pad none;
        auto r = translate(lb, s, o, true);
        check(r.game.pressed == L2, "LB press holds L2");
        r = translate(none, s, o, true);
        check(r.game.pressed == R3 && r.camera == 0, "LB tap alone: Wait call (R3)");
        for (unsigned i = 0; i < camera_pulse_samples; ++i) r = translate(none, s, o, true);
        check(r.game.pressed == 0, "the Wait press ends");
        Pad lb_up = lb; lb_up.pressed = L1 | UP;
        r = translate(lb_up, s, o, true);
        check(r.game.pressed == L2 && r.game.right_y == 0x00, "LB + D-pad: second call set (L2 + right stick)");
        r = translate(none, s, o, true);
        check(r.game.pressed == 0, "a call with LB is not also a Wait");
        Pad lb_r3 = lb; lb_r3.pressed = L1 | R3;
        r = translate(lb_r3, s, o, true);
        check(r.game.pressed == (L2 | R3) && r.camera == 0, "LB + R3: the game's L2 + R3, not the camera");
        translate(none, s, o, true);
        for (unsigned i = 0; i < r3_hold_samples; ++i) r = translate(lb, s, o, true);
        r = translate(none, s, o, true);
        check(r.game.pressed == 0, "a long LB hold is not a Wait");
        Pad aim_lb; aim_lb.pressed = L1 | L2;
        translate(aim_lb, s, o, true);
        r = translate(none, s, o, true);
        check(r.game.pressed == 0, "LB while aiming (switch target) is not a Wait");
    }
    {   // R3: a tap recentres the camera; holding it switches the view once.
        State s; Options o; o.enabled = true;
        Pad down; down.pressed = R3; Pad up;
        auto r = translate(down, s, o, true);
        check(r.camera == 0, "R3 press waits to see whether it is a tap");
        r = translate(up, s, o, true);
        check(r.camera == R3 && r.game.pressed == 0, "R3 tap recentres the camera");
        for (unsigned i = 1; i < camera_pulse_samples; ++i) r = translate(up, s, o, true);
        check(r.camera == R3, "the recentre press lasts long enough for the camera to see it");
        r = translate(up, s, o, true);
        check(r.camera == 0, "the recentre press ends");
        unsigned views = 0, recentres = 0;
        for (unsigned i = 0; i < r3_hold_samples + 40; ++i) {
            r = translate(down, s, o, true);
            if (r.camera & L3) ++views;
        }
        for (unsigned i = 0; i < 10; ++i) { r = translate(up, s, o, true); if (r.camera & R3) ++recentres; }
        check(views == camera_pulse_samples && recentres == 0, "holding R3 switches the view once and does not recentre");
        Pad aim_tap; aim_tap.pressed = L2 | R3;
        translate(aim_tap, s, o, true);
        Pad aim; aim.pressed = L2;
        r = translate(aim, s, o, true);
        check(r.camera == (R1 | R3), "camera sees aim and recentre together");
    }
    {   // Quick attack: R1 at once, Cross once the aim is up, released with RT.
        State s; Options o; o.enabled = true;
        Pad in; in.pressed = R2;
        auto r = translate(in, s, o, true);
        check(r.game.pressed == R1 && r.game_aim, "quick attack raises the weapon first");
        for (unsigned i = 0; i < 20; ++i) r = translate(in, s, o, true);
        check(r.game.pressed == R1, "quick attack waits while the weapon is raised");
        in.aim_ready = true;
        r = translate(in, s, o, true);
        check(r.game.pressed == (R1 | CROSS), "quick attack attacks once the aim is up");
        for (unsigned i = 0; i < quick_attack_fire; ++i) r = translate(in, s, o, true);
        check(r.game.pressed == R1 && r.game_aim, "quick attack lets go of Cross and keeps the stance");
        for (unsigned i = 0; i < quick_attack_after; ++i) r = translate(in, s, o, true);
        check(r.game.pressed == 0 && !r.game_aim, "one quick attack per press, even with RT held");
        for (unsigned i = 0; i < 200; ++i) r = translate(in, s, o, true);
        check(r.game.pressed == 0 && !r.game_aim, "holding RT does not attack again");
        in.pressed = 0; in.aim_ready = false;
        r = translate(in, s, o, true);
        check(r.game.pressed == 0 && !r.game_aim, "quick attack ends with RT");
        in.pressed = R2;
        r = translate(in, s, o, true);
        check(r.game.pressed == R1, "a new quick attack waits again");
        in.aim_ready = true;
        for (unsigned i = 1; i < quick_attack_min - 1; ++i) r = translate(in, s, o, true);
        check(r.game.pressed == R1, "a ready aim still holds R1 a few samples first");
        r = translate(in, s, o, true);
        check(r.game.pressed == (R1 | CROSS), "then attacks");
    }
    {   // Quick attack without a ready aim (no weapon, or a stance the check does not know):
        // Cross after quick_attack_wait samples.
        State s; Options o; o.enabled = true;
        Pad in; in.pressed = R2;
        Result r;
        for (unsigned i = 1; i < quick_attack_wait; ++i) r = translate(in, s, o, true);
        check(r.game.pressed == R1, "quick attack waits for the aim");
        r = translate(in, s, o, true);
        check(r.game.pressed == (R1 | CROSS), "quick attack gives up waiting and attacks");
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
        translate(click, s, o, true);
        Pad aim_moving = moving; aim_moving.pressed = L2;
        check(translate(aim_moving, s, o, true).game.pressed == R1, "aiming while sprinting: no Circle (no special action)");
        check(translate(moving, s, o, true).game.pressed == 0 && !s.sprinting, "aiming ends the sprint");
        translate(click, s, o, true);
        Pad quick_moving = moving; quick_moving.pressed = R2;
        check(!(translate(quick_moving, s, o, true).game.pressed & CIRCLE), "quick attack while sprinting: no Circle");
    }
    {   // Sprint hold.
        State s; Options o; o.enabled = true; o.sprint_hold = true;
        Pad moving; moving.left_x = 0xff;
        Pad hold = moving; hold.pressed = L3;
        check(translate(hold, s, o, true).game.pressed == CIRCLE, "hold L3 sprints");
        Pad hold_aim = hold; hold_aim.pressed = L3 | L2;
        check(translate(hold_aim, s, o, true).game.pressed == R1, "hold L3 while aiming: no Circle");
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
    {   // In-game Modern settings panel (PAUSE screen, RB).
        namespace ms = reo::modern_settings;
        bool block = false;
        const auto t = [&](bool pause, std::uint16_t buttons) { return ms::tick(pause, buttons, 0x80, 0x80, block); };
        check(t(false, CROSS) == CROSS, "panel: buttons pass outside the PAUSE screen");
        check(t(true, CROSS) == CROSS && !block, "panel: the PAUSE menu keeps its buttons until RB");
        t(true, 0);
        check(t(true, R1) == 0 && block && ms::panel().focused, "panel: RB opens it and takes the controller and sticks");
        t(true, 0);
        // Without the modern camera's hooks (no REO_CAMERA_MOD) the first row is Auto aim.
        check(ms::panel().row == 12, "panel: without the modern camera it starts at Auto aim");
        t(true, CROSS); t(true, 0);
        check(!ms::get().auto_aim, "panel: A toggles Auto aim");
        const auto generation = ms::generation.load();
        t(true, DOWN); t(true, 0); t(true, RIGHT); t(true, 0);
        check(ms::get().fixed_hybrid && ms::modern_active(ms::get()) && ms::generation.load() == generation + 1,
              "panel: Move while aiming is hidden without the camera; Right switches the Fixed camera to Hybrid");
        t(true, DOWN); t(true, 0); t(true, DOWN); t(true, 0); t(true, CROSS); t(true, 0);
        check(ms::get().hud_virus && !ms::get().hud_health, "panel: the HUD virus gauge toggles");
        t(true, DOWN); t(true, 0); t(true, CROSS); t(true, 0); t(true, DOWN); t(true, 0); t(true, CROSS); t(true, 0);
        check(ms::get().hud_health && ms::get().hud_weapon, "panel: health and weapon toggles");
        t(true, DOWN); t(true, 0); t(true, RIGHT); t(true, 0);
        check(ms::get().chatter == 1, "panel: partner chatter Normal -> Less");
        t(true, RIGHT); t(true, 0);
        check(ms::get().chatter == 2, "panel: Less -> Off");
        t(true, RIGHT); t(true, 0);
        check(ms::get().chatter == 0, "panel: Off -> Normal");
        for (int i = 0; i < 24; ++i) t(true, DOWN);  // one step, then a repeat after 18 samples
        t(true, 0);
        check(ms::panel().row == 14, "panel: a held direction repeats and wraps within the visible rows");
        check(t(true, CIRCLE) == 0 && !ms::panel().focused, "panel: B closes it");
        check(t(true, CIRCLE) == 0, "panel: the closing B does not reach the game's menu while held");
        t(true, 0);
        check(t(true, CROSS) == CROSS, "panel: after closing, the PAUSE menu gets its buttons again");
        {   // PAUSE > MODERN SETTINGS: the game confirms with A (still held) and asks for the panel.
            const bool aim = ms::get().auto_aim;
            const unsigned row = ms::panel().row;
            ms::request_open();
            check(t(true, CROSS) == 0 && ms::panel().focused && block, "panel: the PAUSE row opens it");
            t(true, 0);
            check(ms::get().auto_aim == aim && ms::panel().row == row, "panel: the confirming A does not change a row");
            t(true, CIRCLE); t(true, 0);
            ms::request_open();
            t(false, 0);
            check(t(true, 0) == 0 && !ms::panel().focused, "panel: a request made before PAUSE closed is dropped");
        }
        {   // The PAUSE page (File #1): what the game draws in its own font while the panel is open.
            std::uint32_t words[ms::overlay_word_count];
            ms::pause_row.store(false);
            t(true, 0);
            ms::overlay_words(words);
            check(words[0] != 0 && ms::page_row.load() == -1, "page: without the PAUSE row, PAUSE shows the RB hint");
            ms::pause_row.store(true);
            t(true, 0);
            ms::overlay_words(words);
            check(words[0] == 0, "page: with the PAUSE row, no hint");
            t(true, R1);
            check(ms::panel().focused && ms::page_row.load() == int(ms::panel().row), "page: the open panel's row is published");
            t(true, 0); t(true, CIRCLE); t(true, 0);
            check(ms::page_row.load() == -1, "page: closing the panel clears it");
            ms::native_ms.store(ms::steady_ms());
            t(true, R1);
            ms::overlay_words(words);
            check(words[0] == 0, "page: the presenter leaves the panel out while the game draws it");
            t(true, 0); t(true, CIRCLE); t(true, 0);
            ms::native_ms.store(0);
            ms::pause_row.store(false);
            // Every value of every row fits the columns, and the longest 13 lines fit the font's
            // 256 letters a frame with the title, MORE marks and hint (42). The game has the free
            // camera, so the Photo mode row counts too.
            reo::photo_mode::available.store(true);
            const auto letters = [](const std::string& x) { unsigned n = 0; for (char c : x) n += c != ' '; return n; };
            bool fits = true;
            unsigned worst = 0;
            for (int camera = 0; camera < 3; ++camera)
                for (int hybrid = 0; hybrid < 2; ++hybrid)
                for (unsigned selected : {0u, 14u}) {  // 14: the layout row, with its note under a modern camera
                    ms::Values w;
                    w.camera = camera != 0; w.first_person = camera == 2; w.fixed_hybrid = hybrid != 0;
                    w.distance = 1000; w.shoulder = 1000; w.height = 1000; w.fov = 1000; w.aim_fov = 1000;
                    w.stick = 1000; w.mouse = 1000; w.chatter = 1;
                    w = ms::clamped(w);
                    const auto lines = ms::page_lines(w, selected);
                    for (const auto& line : lines)
                        fits &= line.kind == ms::PageLine::row ? line.label.size() <= 17 && line.value.size() <= 12
                                                               : line.label.size() <= 30;
                    for (size_t i = 0; i < lines.size(); ++i) {
                        unsigned n = 0;
                        for (size_t k = i; k < lines.size() && k < i + 13; ++k) n += letters(lines[k].label) + letters(lines[k].value);
                        worst = std::max(worst, n);
                    }
                }
            check(fits, "page: labels fit 17 characters and values 12");
            check(worst + 42 < 256, "page: 13 lines stay inside the font's 256 letters a frame");
            reo::photo_mode::available.store(false);
        }
        {   // Photo mode (runtime/input/photo_mode.h): the panel's last row, with the free camera.
            namespace pm = reo::photo_mode;
            {   // A BGRA swapchain copy is written as RGBA: a warm skin tone stays warm, not blue.
                std::vector<std::uint8_t> pixels{40, 90, 200, 255, 10, 20, 30, 255};  // B, G, R, A
                pm::bgra_to_rgba(pixels);
                check(pixels == std::vector<std::uint8_t>{200, 90, 40, 255, 30, 20, 10, 255},
                      "photo: a BGRA copy becomes RGBA (red and blue swapped, alpha kept)");
                std::vector<std::uint8_t> partial{1, 2, 3};
                pm::bgra_to_rgba(partial);
                check(partial == std::vector<std::uint8_t>{1, 2, 3}, "photo: a short buffer is left alone");
            }
            ms::Values w = ms::get();
            w.camera = true;
            check(!ms::row_visible(ms::photo_row, w), "photo: no row without the free camera (File #2, no camera hooks)");
            pm::available.store(true);
            check(ms::row_visible(ms::photo_row, w), "photo: the row with the free camera and a modern camera");
            w.camera = false;
            check(!ms::row_visible(ms::photo_row, w), "photo: no row with the Fixed camera");
            w.camera = true;
            ms::set(w);
            t(true, 0); t(true, R1); t(true, 0);
            for (int i = 0; i < 30 && ms::panel().row != ms::photo_row; ++i) { t(true, UP); t(true, 0); }
            check(ms::panel().row == ms::photo_row, "photo: the row can be reached");
            const auto generation = ms::generation.load();
            t(true, RIGHT); t(true, 0); t(true, LEFT); t(true, 0);
            check(ms::generation.load() == generation, "photo: Left and Right change nothing on its row");
            check(t(true, CROSS) == 0 && pm::active() && !ms::panel().focused && block, "photo: A starts it, keeping the controller");
            std::uint32_t words[ms::overlay_word_count];
            ms::overlay_words(words);
            check(words[0] != 0 && words[4] == 1 && ms::page_row.load() == -1, "photo: its hint shows in the corner, not the page");
            check(t(true, CROSS) == 0 && !pm::capturing(), "photo: the starting A, still held, takes no photo");
            t(true, 0);
            check(ms::tick(true, R1, 0x10, 0xf0, block, 0xff, 0x00) == 0 && block, "photo: the game gets nothing");
            const auto in = pm::input();
            check(in.lx == 0x10 && in.ly == 0xf0 && in.rx == 0xff && in.ry == 0 && (in.buttons & R1),
                  "photo: both sticks and RB reach the camera");
            t(true, 0);
            check(t(true, CROSS) == 0 && pm::capturing(), "photo: A asks for a photo");
            ms::overlay_words(words);
            check(words[0] == 0, "photo: the hint leaves the screen first");
            const auto at = pm::capture_at.load();
            check(!pm::capture_due(at - 1) && pm::capture_due(at), "photo: saved from the first present once the hint has gone");
            pm::finish(true, "photo-20261222-205700.png", at + 10);
            check(!pm::capturing() && pm::result(at + 20) == "Saved photo-20261222-205700.png" &&
                  pm::result(at + 10 + pm::result_ms_shown + 1).empty(), "photo: the saved name shows for a few seconds");
            t(true, 0);
            ms::overlay_words(words);
            check(words[0] != 0, "photo: the hint comes back");
            pm::request_capture(1000);
            check(!pm::capture_due(1000 + pm::capture_delay_ms + pm::capture_timeout_ms + 1) && !pm::capturing() &&
                  pm::result(1000 + pm::capture_delay_ms + pm::capture_timeout_ms + 2) == "Could not save the photo",
                  "photo: a photo the presenter never takes is given up");
            check(t(true, CIRCLE) == 0 && !pm::active() && ms::panel().focused && ms::panel().row == ms::photo_row,
                  "photo: B goes back to the panel on its row");
            t(true, 0); t(true, CROSS); t(true, 0);
            check(pm::active(), "photo: A starts it again");
            t(false, 0);
            check(!pm::active(), "photo: leaving the PAUSE screen ends it");
            std::tm when{};
            when.tm_year = 126; when.tm_mon = 11; when.tm_mday = 22; when.tm_hour = 20; when.tm_min = 57;
            check(pm::file_name(when) == "photo-20261222-205700.png" && pm::file_name(when, 2) == "photo-20261222-205700-2.png",
                  "photo: file names by date and time");
            pm::available.store(false);
            w.camera = false;
            ms::set(w);
            t(true, 0); t(true, CIRCLE); t(true, 0); t(false, 0);
        }
        ms::Values v;
        v.camera = true; v.first_person = true; v.distance = 420; v.left = true; v.stick = 150; v.fixed_hybrid = true; v.sprint_hold = true;
        v.hud_virus = true; v.hud_weapon = true; v.chatter = 2;
        const auto round = ms::parse(ms::format(v).c_str());
        check(ms::format(round) == ms::format(v) && round.left && round.first_person && round.distance == 420 &&
              round.hud_virus && !round.hud_health && round.hud_weapon && round.chatter == 2,
              "settings text round-trips");
        ms::Values c;  // Camera row: Fixed -> Third -> First -> Fixed, and back
        c = ms::changed(c, 0, 1);
        check(c.camera && !c.first_person, "camera row: Fixed -> Third person");
        c = ms::changed(c, 0, 0);
        check(c.camera && c.first_person, "camera row: A steps on to First person");
        c = ms::changed(c, 0, 1);
        check(!c.camera, "camera row: First person -> Fixed");
        c = ms::changed(c, 0, -1);
        check(c.camera && c.first_person, "camera row: Left goes back to First person");
        ms::Values m;  // The camera decides the layout: Fixed -> Original or Hybrid, Third/First -> Modern
        check(!ms::modern_active(m) && ms::value_text(m, 14) == "Original" && !std::strcmp(ms::layout_name(m), "original"),
              "fixed camera: Original by default");
        m.fixed_hybrid = true;
        check(ms::modern_active(m) && ms::hybrid_fixed(m) && ms::value_text(m, 14) == "Hybrid",
              "Hybrid with the Fixed camera: Modern buttons, screen-direction moves");
        m = ms::changed(m, 0, 1);  // Fixed -> Third person
        check(m.camera && ms::modern_active(m) && !ms::hybrid_fixed(m) && ms::value_text(m, 14) == "Modern" &&
                  !std::strcmp(ms::layout_name(m), "modern"), "choosing Third person selects Modern");
        check(ms::changed(m, 14, 1).fixed_hybrid && ms::value_text(ms::changed(m, 14, -1), 14) == "Modern",
              "a modern camera's layout row stays Modern");
        check(ms::page_lines(m, 14).back().kind == ms::PageLine::note && ms::page_lines(m, 0).back().kind != ms::PageLine::note,
              "the layout row under a modern camera says why it stays Modern");
        m = ms::changed(ms::changed(m, 0, 1), 0, 1);  // First person -> Fixed
        check(!m.camera && ms::hybrid_fixed(m) && ms::value_text(m, 14) == "Hybrid",
              "back to the Fixed camera brings back its Hybrid");
        {   // The Fixed camera's layout row: Original <-> Hybrid, never Modern.
            ms::Values c;
            c = ms::changed(c, 14, 1); const bool toHybrid = ms::hybrid_fixed(c);
            c = ms::changed(c, 14, 1); const bool toOriginal = !ms::modern_active(c);
            c = ms::changed(c, 14, -1);
            check(toHybrid && toOriginal && ms::hybrid_fixed(c), "the Fixed camera's row switches Original and Hybrid");
        }
        check(ms::parse("layout=hybrid").fixed_hybrid && ms::format(ms::parse("layout=hybrid")).find("layout=hybrid,fixed_layout=hybrid") != std::string::npos,
              "layout=hybrid round-trips");
        check(ms::parse("camera=1,layout=modern,fixed_layout=hybrid").fixed_hybrid &&
                  !ms::parse("camera=1,layout=modern").fixed_hybrid && !ms::modern_active(ms::parse("camera=0,layout=modern")),
              "layout=modern is the modern camera's; the Fixed camera keeps fixed_layout");
        m.fixed_hybrid = false; m.camera = false;
        check(!ms::modern_active(m) && ms::value_text(m, 14) == "Original", "Original chosen: Original");
        m.camera = true; m.first_person = true;
        check(ms::value_text(m, 0) == "First person (experimental)", "first person is marked experimental");
        const auto wild = ms::parse("distance=9999,fov=1,stick=abc,layout=modern,sprint=hold,bogus=1");
        check(ms::clamped(wild).distance == 600 && ms::clamped(wild).fov == 30 && !wild.fixed_hybrid && wild.sprint_hold,
              "settings text is clamped and unknown keys are ignored");
    }
    std::printf("{\"passed\":%s,\"checks\":%d}\n", failures ? "false" : "true", checks);
    return failures ? 1 : 0;
}
