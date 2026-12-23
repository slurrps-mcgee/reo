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
    std::cout << "PASS " << checks << " performance checks\n";
    return 0;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n'; return 1;
}
