// Checks runtime/timer/game_rate_hold.h: the 60 fps game-rate pacer.
// c++ -std=c++17 -Wall -Wextra -Werror -I. tools/game_rate_check/game_rate_check.cpp -o /tmp/game-rate-check
#include "runtime/timer/game_rate_hold.h"
#include <cstdio>
#include <vector>

using reo::game_rate::Decision;
using reo::game_rate::Pacer;
static int checks = 0, failures = 0;
static void check(bool ok, const char* what) {
    ++checks;
    if (!ok) { ++failures; std::printf("FAIL: %s\n", what); }
}

// Drives the pacer like the game does: each update takes `cost(update)` vblanks of work, or two
// vblanks while the 30 Hz hold is on (the original flip interval). Returns the decisions.
template <class Cost>
static std::vector<Decision> run(Pacer& pacer, int updates, Cost cost, uint32_t& vblank) {
    std::vector<Decision> out;
    uint32_t elapsed = 1;
    for (int i = 0; i < updates; ++i) {
        const Decision d = pacer.next(elapsed, vblank);
        out.push_back(d);
        uint32_t took = cost(i);
        if (d.interval == 1 && took < 2) took = 2;
        vblank += took;
        elapsed = took;
    }
    return out;
}

static int count_held(const std::vector<Decision>& v) {
    int n = 0;
    for (const auto& d : v) n += d.held ? 1 : 0;
    return n;
}

int main() {
    {   // A light scene stays at 60: step 0, flip interval 0, never held.
        Pacer p; uint32_t vb = 1000;
        const auto v = run(p, 600, [](int) { return 1u; }, vb);
        bool all60 = true;
        for (const auto& d : v) all60 = all60 && d.step == 0 && d.interval == 0 && !d.held;
        check(all60 && p.holds() == 0, "light scene: every update at 60, no hold");
    }
    {   // A rare miss keeps the old per-update behaviour: that one update takes the 30 Hz step.
        Pacer p; uint32_t vb = 0;
        const auto v = run(p, 300, [](int i) { return i % 50 == 10 ? 2u : 1u; }, vb);
        check(p.holds() == 0, "one miss in 50 updates does not start a hold");
        check(v[11].step == 1 && v[11].interval == 0 && v[12].step == 0,
              "the update after a miss counts two vblanks of game time, the next one is back to 60");
    }
    {   // A busy scene that alternates fast and slow updates is held at a steady 30.
        Pacer p; uint32_t vb = 0;
        const auto v = run(p, 200, [](int i) { return i % 2 ? 2u : 1u; }, vb);
        check(p.holds() >= 1, "alternating 60/30 starts a hold");
        int first = -1;
        for (int i = 0; i < int(v.size()); ++i) if (v[i].held) { first = i; break; }
        check(first > 0 && first <= 12, "the hold starts within the first dozen updates of the judder");
        bool steady = true;
        for (int i = first; i < first + 30 && i < int(v.size()); ++i)
            steady = steady && v[i].held && v[i].step == 1 && v[i].interval == 1;
        check(steady, "while held, every update uses the original 30 Hz step and flip interval");
    }
    {   // The hold ends and 60 comes back once the scene is light again.
        Pacer p; uint32_t vb = 0;
        run(p, 40, [](int i) { return i % 2 ? 2u : 1u; }, vb);
        check(p.holds() == 1 && p.holdLength() == Pacer::firstHold, "first hold lasts two seconds");
        const auto v = run(p, 400, [](int) { return 1u; }, vb);
        check(v.back().step == 0 && v.back().interval == 0 && !v.back().held,
              "after the hold, a light scene runs at 60 again");
        check(count_held(v) <= int(Pacer::firstHold / 2) + 1, "the hold does not outlast its two seconds");
        check(p.holds() == 1, "a light scene after the hold starts no new hold");
    }
    {   // A scene that stays busy holds longer each time, up to the cap.
        Pacer p; uint32_t vb = 0;
        run(p, 4000, [](int i) { return i % 2 ? 2u : 1u; }, vb);
        check(p.holds() >= 3, "a busy scene retries 60 several times");
        check(p.holdLength() == Pacer::maxHold, "repeated failures back off to the longest hold");
        uint32_t before = p.holds();
        run(p, 3000, [](int) { return 1u; }, vb);
        check(p.holds() == before, "a light scene after the back-off starts no hold");
        run(p, 40, [](int i) { return i % 2 ? 2u : 1u; }, vb);
        check(p.holdLength() == Pacer::firstHold, "after a calm stretch the next hold is short again");
    }
    {   // Vblank counter wrap-around does not end or extend a hold.
        Pacer p; uint32_t vb = 0xFFFFFF00u;
        const auto v = run(p, 200, [](int i) { return i % 2 ? 2u : 1u; }, vb);
        check(p.holds() >= 1 && count_held(v) > 40, "a hold across the vblank counter wrap still runs");
    }
    std::printf("{\"passed\":%s,\"checks\":%d}\n", failures ? "false" : "true", checks);
    return failures ? 1 : 0;
}
