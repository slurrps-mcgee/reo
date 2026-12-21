#pragma once
// Play timing: on with REO_FRAME_PACING_FILE (launcher: Developer > Record frame timing). Rows
// stay in memory; when the game exits they are written next to frames.csv:
//   updates.csv  one row per game update (the per-update service): when the service started,
//                when the previous frame's DMA wait ended, when that frame flipped (end of the
//                vsync wait), when the service returned and the game logic started; vblanks the
//                update took, frame step, 30 Hz hold.
//   input.csv    one row per change of the pad the game reads (buttons, sticks past half tilt):
//                when the window thread first saw it and when the pad feeder handed it to the game.
// Times are steady_clock nanoseconds, as in frames.csv. tools/play_timing/report.py reads them.
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <mutex>
#include <string>
#include <vector>

namespace reo::play_timing {
inline uint64_t now() {
    return uint64_t(std::chrono::duration_cast<std::chrono::nanoseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count());
}

// Pressed buttons in bits 0-15 (the pad's bits are active low); sticks past half tilt in bits
// 16-23: left X low/high, left Y low/high, right X low/high, right Y low/high.
inline uint32_t inputMask(uint16_t buttons, uint8_t lx, uint8_t ly, uint8_t rx, uint8_t ry) {
    uint32_t mask = uint16_t(~buttons);
    const uint8_t axes[4] = {lx, ly, rx, ry};
    for (int i = 0; i < 4; ++i) {
        if (axes[i] < 64) mask |= 1u << (16 + 2 * i);
        if (axes[i] > 192) mask |= 1u << (17 + 2 * i);
    }
    return mask;
}

struct UpdateRow {
    uint64_t start = 0, dmaDone = 0, flipped = 0, end = 0;
    uint32_t vblanks = 0;
    uint8_t step = 0, held = 0;
};

class Recorder {
    struct InputRow { uint64_t seen, fed; uint32_t before, after; };
    static constexpr size_t maxUpdates = 1u << 18, maxInputs = 1u << 16;  // 70+ minutes at 60
    std::string dir_;
    std::mutex mutex_;
    std::vector<UpdateRow> updates_;
    std::vector<InputRow> inputs_;
    size_t firstUnfed_ = 0;
    uint32_t seenMask_ = 0;  // window thread only
    uint64_t droppedUpdates_ = 0, droppedInputs_ = 0;

    Recorder() {
        const char* frames = std::getenv("REO_FRAME_PACING_FILE");
        if (!frames || !*frames) return;
        const std::string path = frames;
        const auto slash = path.find_last_of("/\\");
        dir_ = slash == std::string::npos ? std::string(".") : path.substr(0, slash);
        updates_.reserve(1u << 15);
        inputs_.reserve(1u << 12);
    }
    void write() {
        if (FILE* f = std::fopen((dir_ + "/updates.csv").c_str(), "wb")) {
            std::fprintf(f, "# dropped=%llu\nstart_ns,dma_done_ns,flip_ns,logic_ns,vblanks,step,held\n",
                         static_cast<unsigned long long>(droppedUpdates_));
            for (const auto& r : updates_)
                std::fprintf(f, "%llu,%llu,%llu,%llu,%u,%u,%u\n", static_cast<unsigned long long>(r.start),
                             static_cast<unsigned long long>(r.dmaDone), static_cast<unsigned long long>(r.flipped),
                             static_cast<unsigned long long>(r.end), r.vblanks, unsigned(r.step), unsigned(r.held));
            std::fclose(f);
        }
        if (FILE* f = std::fopen((dir_ + "/input.csv").c_str(), "wb")) {
            std::fprintf(f, "# dropped=%llu\nseen_ns,fed_ns,before,after\n",
                         static_cast<unsigned long long>(droppedInputs_));
            for (const auto& r : inputs_)
                std::fprintf(f, "%llu,%llu,%06x,%06x\n", static_cast<unsigned long long>(r.seen),
                             static_cast<unsigned long long>(r.fed), r.before, r.after);
            std::fclose(f);
        }
    }

public:
    ~Recorder() {
        if (dir_.empty()) return;
        std::lock_guard lock(mutex_);
        write();
    }
    static Recorder& get() { static Recorder recorder; return recorder; }
    bool on() const { return !dir_.empty(); }

    // Game thread, once per update.
    void update(const UpdateRow& row) {
        if (dir_.empty()) return;
        std::lock_guard lock(mutex_);
        if (updates_.size() < maxUpdates) updates_.push_back(row);
        else ++droppedUpdates_;
    }
    // Window thread, after each controller and keyboard poll: the pad the game will read.
    void seen(uint32_t mask) {
        if (dir_.empty() || mask == seenMask_) return;
        const uint64_t t = now();
        std::lock_guard lock(mutex_);
        if (inputs_.size() < maxInputs) inputs_.push_back({t, 0, seenMask_, mask});
        else ++droppedInputs_;
        seenMask_ = mask;
    }
    // Pad feeder thread, when it copies the host pad for the game: every change seen so far
    // reaches the game now.
    void fed() {
        if (dir_.empty()) return;
        std::lock_guard lock(mutex_);
        if (firstUnfed_ == inputs_.size()) return;
        const uint64_t t = now();
        for (; firstUnfed_ < inputs_.size(); ++firstUnfed_) inputs_[firstUnfed_].fed = t;
    }
};
}
