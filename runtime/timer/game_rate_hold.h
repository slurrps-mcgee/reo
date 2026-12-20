#pragma once
// REO_GAME_RATE=60 frame pacing. Each game update either takes the 60 Hz step (one vblank) or
// the original 30 Hz step (two vblanks). Choosing per update from the previous update alone
// makes busy scenes judder between 16.7 ms and 33.3 ms frames. The pacer holds the original
// 30 Hz pacing for a while once too many of the recent updates miss their vblank, then
// tries 60 again, holding longer each time it fails soon after a hold.
// Header-only and game-independent: tools/game_rate_check tests it.
#include <algorithm>
#include <cstdint>

namespace reo::game_rate {

struct Decision {
    uint8_t step;      // log2 of the vblanks this update counts as game time (0: 60 Hz, 1: 30 Hz)
    uint32_t interval; // flip interval: 0 flips on the next vblank, 1 every second vblank
    bool held;         // true while the 30 Hz hold is on
};

class Pacer {
public:
    static constexpr uint32_t window = 60;      // recent updates looked at
    static constexpr uint32_t slowLimit = 6;    // misses in the window that start a hold (10%)
    static constexpr uint32_t firstHold = 120;  // vblanks (2 s)
    static constexpr uint32_t maxHold = 480;    // vblanks (8 s)
    static constexpr uint32_t calm = 1200;      // vblanks at 60 after a hold that reset the back-off (20 s)

    // elapsed: vblanks the previous update took. now: the vblank counter as this update starts.
    Decision next(uint32_t elapsed, uint32_t now) noexcept {
        if (held_) {
            if (static_cast<int32_t>(now - holdUntil_) < 0) return {1, 1, true};
            held_ = false;
            probeStart_ = now;
            probed_ = true;
            clear();
            skipNext_ = true; // the update that just ended was paced at 30 Hz on purpose
        }
        const bool slow = elapsed >= 2;
        if (skipNext_) {
            skipNext_ = false;
            return {0, 0, false};
        }
        push(slow);
        if (slowCount_ >= slowLimit) {
            hold_ = probed_ && now - probeStart_ < calm ? std::min(hold_ * 2, maxHold) : firstHold;
            held_ = true;
            holdUntil_ = now + hold_;
            ++holds_;
            return {1, 1, true};
        }
        return {static_cast<uint8_t>(slow ? 1 : 0), 0, false};
    }

    uint32_t holds() const noexcept { return holds_; }
    uint32_t holdLength() const noexcept { return hold_; }

private:
    void push(bool slow) noexcept {
        if (filled_ == window) slowCount_ -= recent_[next_] ? 1u : 0u;
        else ++filled_;
        recent_[next_] = slow;
        slowCount_ += slow ? 1u : 0u;
        next_ = (next_ + 1) % window;
    }
    void clear() noexcept {
        filled_ = next_ = slowCount_ = 0;
    }

    bool recent_[window] = {};
    uint32_t filled_ = 0, next_ = 0, slowCount_ = 0;
    bool held_ = false, skipNext_ = false, probed_ = false;
    uint32_t holdUntil_ = 0, probeStart_ = 0, hold_ = firstHold, holds_ = 0;
};

} // namespace reo::game_rate
