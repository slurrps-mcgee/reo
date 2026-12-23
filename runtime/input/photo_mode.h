#pragma once
// Photo mode (File #1): PAUSE > MODERN SETTINGS > Photo mode (runtime/input/modern_settings.h
// starts and stops it and takes the controller meanwhile). The game stays paused; its PAUSE
// screen is not drawn (recomp/overrides/reo_pause_modern_settings.cpp), and the modern camera's
// scene draw hook (recomp/overrides/native_camera/room_camera_adapter.cpp) moves a free camera
// from the sticks given here: the game still draws the room every frame behind PAUSE, with the
// last view it was given. The presenters leave out the FPS counter; the HUD and the crosshair
// are not drawn while paused. A takes a photo: the hint leaves the screen, and once it is gone
// the next presented picture (picture options included) is saved by recomp/reo_bootstrap.cpp in
// REO_PHOTO_DIR (the launcher's <data>/photos) as photo-YYYYMMDD-HHMMSS.png.
#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <ctime>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

namespace reo::photo_mode {

inline std::int64_t now_ms() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count();
}

// The free camera is installed (File #1 with the modern camera's hooks): the panel offers the row.
inline std::atomic<bool> available{false};
inline std::atomic<bool> on{false};
// Bumped at every start: the camera starts again from the game's current view.
inline std::atomic<std::uint32_t> session{0};
inline bool active() { return on.load(std::memory_order_relaxed); }

// The presenters copy their swapchain image, which is often BGRA (the Windows DXGI target always;
// Linux when the surface lists BGRA first). Photos and REO_GPU_SHOT_EVERY_SECONDS shots are
// written as RGBA, so a BGRA copy has its red and blue swapped first (without this, skin and the
// game's warm light came out blue).
inline void bgra_to_rgba(std::vector<std::uint8_t>& pixels) {
    for (std::size_t i = 0; i + 3 < pixels.size(); i += 4) std::swap(pixels[i], pixels[i + 2]);
}

// The controller while photo mode has it (pad2ButtonBit order, active-high; sticks 0..255 with
// 128 at rest and up at 0).
struct Input {
    std::uint16_t buttons = 0;
    std::uint8_t lx = 0x80, ly = 0x80, rx = 0x80, ry = 0x80;
};
inline std::atomic<std::uint64_t> input_word{0x80808080u};
inline void set_input(const Input& in) {
    input_word.store(std::uint64_t(in.lx) | std::uint64_t(in.ly) << 8 | std::uint64_t(in.rx) << 16 |
                     std::uint64_t(in.ry) << 24 | std::uint64_t(in.buttons) << 32);
}
inline Input input() {
    const auto w = input_word.load(std::memory_order_relaxed);
    Input in;
    in.lx = std::uint8_t(w); in.ly = std::uint8_t(w >> 8); in.rx = std::uint8_t(w >> 16); in.ry = std::uint8_t(w >> 24);
    in.buttons = std::uint16_t(w >> 32);
    return in;
}

// ---- Taking a photo ------------------------------------------------------------------------
// The hint is taken off the screen first; the picture is saved from the first present at least
// capture_delay_ms later (a frame or two at 30 fps), and given up capture_timeout_ms after that.
constexpr std::int64_t capture_delay_ms = 100, capture_timeout_ms = 2000, result_ms_shown = 4000;
inline std::atomic<std::int64_t> capture_at{0};  // 0: no photo asked for
inline std::atomic<std::int64_t> result_at{0};
inline std::mutex& result_mutex() { static std::mutex m; return m; }
inline std::string& result_store() { static std::string s; return s; }

inline bool capturing() { return capture_at.load(std::memory_order_relaxed) != 0; }
inline void request_capture(std::int64_t now = now_ms()) {
    std::int64_t none = 0;
    capture_at.compare_exchange_strong(none, now + capture_delay_ms);
}
// The result line the hint shows for a few seconds.
inline void finish(bool saved, const std::string& name, std::int64_t now = now_ms()) {
    {
        std::lock_guard lock(result_mutex());
        result_store() = saved ? "Saved " + name : "Could not save the photo";
    }
    result_at.store(now);
    capture_at.store(0);
}
inline std::string result(std::int64_t now = now_ms()) {
    const auto at = result_at.load();
    if (!at || now - at > result_ms_shown) return {};
    std::lock_guard lock(result_mutex());
    return result_store();
}
// For the presenter thread: the picture it has just presented may be saved now.
inline bool capture_due(std::int64_t now = now_ms()) {
    const auto at = capture_at.load(std::memory_order_relaxed);
    if (!at || now < at) return false;
    if (now - at > capture_timeout_ms) { finish(false, {}, now); return false; }
    return true;
}

inline void start() {
    set_input({});
    capture_at.store(0);
    result_at.store(0);
    session.fetch_add(1);
    on.store(true);
}
inline void stop() {
    on.store(false);
    capture_at.store(0);
}

// photo-20261222-205700.png; a second photo in the same second gets -2, -3 ...
inline std::string file_name(const std::tm& t, unsigned copy = 1) {
    char name[64];
    std::snprintf(name, sizeof name, "photo-%04d%02d%02d-%02d%02d%02d", t.tm_year + 1900, t.tm_mon + 1, t.tm_mday,
                  t.tm_hour, t.tm_min, t.tm_sec);
    std::string s = name;
    if (copy > 1) s += "-" + std::to_string(copy);
    return s + ".png";
}

}  // namespace reo::photo_mode
