#include "runtime/gs/performance.h"
#include <iostream>
#include <stdexcept>
using namespace reo::performance;
static unsigned checks = 0;
static void require(bool value) {
    ++checks;
    if (!value) throw std::runtime_error("Performance meter check failed");
}
int main() try {
    UpdateTracker tracker;
    require(tracker.observe(0));
    require(!tracker.observe(0)); // Other actors in the same guest frame.
    require(tracker.observe(1));
    require(!tracker.observe(1));
    require(tracker.observe(0xffffffffu));
    require(tracker.observe(0)); // Wrap/reset counts once, not billions of updates.
    require(!tracker.observe(0));
    Meter display;
    display.sample(0, 0, 0);
    auto reading = display.sample(1000000000ull, 60, 30);
    require(reading.fps == 600 && reading.frameMs == 167 && reading.ups == 300);
    reading = display.sample(2000000000ull, 120, 30);
    require(reading.fps == 600 && reading.frameMs == 167 && reading.ups == 0);
    reading = display.sample(3000000000ull, 150, 60);
    require(reading.fps == 300 && reading.frameMs == 333 && reading.ups == 300);
    reading = display.sample(6000000000ull, 151, 61);
    require(reading.fps == 3 && reading.frameMs == 30000 && reading.ups == 3);
    Meter warming;
    require(warming.sample(100, 0, 0).fps == 0);
    require(warming.sample(200000100, 12, 6).fps == 0);
    reading = warming.sample(1000000100, 60, 30);
    require(reading.fps == 600 && reading.ups == 300);
    // Frame-time graph: nothing measured yet, then oldest first, two samples a word.
    FrameTimes times;
    uint32_t packed[FrameTimes::words];
    times.pack(packed);
    require(packed[0] == 0 && packed[FrameTimes::words - 1] == 0);
    times.record(1000000000ull);                 // the first present only starts the clock
    times.record(1016700000ull);                 // 16.7 ms
    times.record(1050000000ull);                 // 33.3 ms
    times.pack(packed);
    require(packed[FrameTimes::words - 1] == (167u | (333u << 16)));
    require(packed[FrameTimes::words - 2] == 0);
    for (uint64_t i = 1; i <= FrameTimes::count; ++i) times.record(1050000000ull + i * 10000000ull);
    times.pack(packed);
    require(packed[0] == (100u | (100u << 16)) && packed[FrameTimes::words - 1] == (100u | (100u << 16)));
    times.record(1050000000ull + FrameTimes::count * 10000000ull + 20000000000ull);  // a 20 s stall
    times.pack(packed);
    require((packed[FrameTimes::words - 1] >> 16) == 65535u);
    // Pictures, not presents: each display buffer held for two refreshes (30 FPS cap, 30 Hz hold)
    // counts once; alternating buffers (60) count every time; a warp-redrawn repeat counts.
    PictureCounter pictures;
    require(pictures.observe(0x40, false) && !pictures.observe(0x40, false));
    require(pictures.observe(0x80, false) && !pictures.observe(0x80, false) && pictures.pictures() == 2);
    for (int i = 0; i < 60; ++i) pictures.observe(i & 1 ? 0x40 : 0x80, false);
    require(pictures.pictures() == 61);  // the first matches the buffer already shown
    require(pictures.observe(0x40, true) && pictures.pictures() == 62);
    Meter thirty;
    PictureCounter held;
    uint64_t presented = 0;
    for (int i = 0; i <= 61; ++i) {  // one second of 60 Hz presents, each game frame shown twice
        held.observe((i / 2) & 1 ? 0x40 : 0x80, false);
        ++presented;
        thirty.sample(uint64_t(i) * 16666667ull + 1, held.pictures(), 0);
    }
    const auto halved = thirty.sample(62ull * 16666667ull + 1, held.pictures(), 0);
    require(halved.fps >= 290 && halved.fps <= 315 && halved.frameMs >= 320 && halved.frameMs <= 345 && presented == 62);
    std::cout << "PASS " << checks << " performance checks\n";
    return 0;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n'; return 1;
}
