#pragma once
// Modern settings, live in game (File #1): the launcher's controller and camera choices
// (Controls > Control layout, Controls > Camera, Game options > Auto aim), changeable on the
// game's PAUSE screen (Back / Select). While PAUSE is open a hint shows "RB  Modern settings";
// RB opens the panel, which takes the controller until B or RB closes it. Changes apply at once
// (the camera and the control layout read generation()) and are written to REO_LIVE_SETTINGS
// for the launcher to keep (launcher/LiveSettings.cs).
//
// REO_MODERN_SETTINGS (from the launcher) and the saved file use the same text:
//   camera=1,view=third,distance=170,shoulder=45,side=right,height=155,fov=50,aim_fov=40,
//   follow=1,move_aiming=1,crosshair=1,invert_y=0,stick=100,mouse=100,auto_aim=1,
//   layout=modern,sprint=toggle
// The panel is drawn by the present shader (tools/parallel_gs_backend/present_menu.glsl) from
// overlay_words(): a header and a text grid, four characters a word.
#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <string>

namespace reo::modern_settings {

struct Values {
    bool camera = false;  // the modern camera is on (camera rows shown)
    bool first_person = false;
    int distance = 170, shoulder = 45;
    bool left = false;
    int height = 155, fov = 50, aim_fov = 40;
    bool follow = true, move_aiming = true, crosshair = true, invert_y = false;
    int stick = 100, mouse = 100;
    bool auto_aim = true;
    bool modern = false;       // Modern control layout
    bool sprint_hold = false;  // Modern sprint: hold L3 (else click to toggle)
};

inline Values clamped(Values v) {
    v.distance = std::clamp(v.distance, 60, 600);
    v.shoulder = std::clamp(v.shoulder, 0, 120);
    v.height = std::clamp(v.height, 100, 220);
    v.fov = std::clamp(v.fov, 30, 90);
    v.aim_fov = std::clamp(v.aim_fov, 25, 90);
    v.stick = std::clamp(v.stick, 10, 400);
    v.mouse = std::clamp(v.mouse, 10, 400);
    return v;
}

inline Values parse(const char* text, Values v = {}) {
    if (!text) return v;
    std::string s(text);
    size_t at = 0;
    while (at < s.size()) {
        size_t end = s.find(',', at);
        if (end == std::string::npos) end = s.size();
        std::string pair = s.substr(at, end - at);
        at = end + 1;
        while (!pair.empty() && (pair.back() == '\n' || pair.back() == '\r' || pair.back() == ' ')) pair.pop_back();
        const size_t eq = pair.find('=');
        if (eq == std::string::npos) continue;
        const std::string key = pair.substr(0, eq), value = pair.substr(eq + 1);
        const int n = std::atoi(value.c_str());
        const bool on = value == "1" || value == "on" || value == "true";
        if (key == "camera") v.camera = on;
        else if (key == "view") v.first_person = value == "first";
        else if (key == "distance") v.distance = n;
        else if (key == "shoulder") v.shoulder = n;
        else if (key == "side") v.left = value == "left";
        else if (key == "height") v.height = n;
        else if (key == "fov") v.fov = n;
        else if (key == "aim_fov") v.aim_fov = n;
        else if (key == "follow") v.follow = on;
        else if (key == "move_aiming") v.move_aiming = on;
        else if (key == "crosshair") v.crosshair = on;
        else if (key == "invert_y") v.invert_y = on;
        else if (key == "stick") v.stick = n;
        else if (key == "mouse") v.mouse = n;
        else if (key == "auto_aim") v.auto_aim = on;
        else if (key == "layout") v.modern = value == "modern";
        else if (key == "sprint") v.sprint_hold = value == "hold";
    }
    return clamped(v);
}

inline std::string format(const Values& v) {
    char text[384];
    std::snprintf(text, sizeof text,
                  "camera=%d,view=%s,distance=%d,shoulder=%d,side=%s,height=%d,fov=%d,aim_fov=%d,follow=%d,"
                  "move_aiming=%d,crosshair=%d,invert_y=%d,stick=%d,mouse=%d,auto_aim=%d,layout=%s,sprint=%s",
                  int(v.camera), v.first_person ? "first" : "third", v.distance, v.shoulder, v.left ? "left" : "right",
                  v.height, v.fov, v.aim_fov, int(v.follow), int(v.move_aiming), int(v.crosshair), int(v.invert_y),
                  v.stick, v.mouse, int(v.auto_aim), v.modern ? "modern" : "original", v.sprint_hold ? "hold" : "toggle");
    return text;
}

// ---- Live values -------------------------------------------------------------------------
inline std::mutex& value_mutex() { static std::mutex m; return m; }
inline Values& stored() {
    static Values v = [] {
        // The layout's own switches win: the launcher sets them from the same settings, and
        // checks override them (REO_CONTROL_LAYOUT=modern).
        Values initial = parse(std::getenv("REO_MODERN_SETTINGS"), Values{});
        if (const char* layout = std::getenv("REO_CONTROL_LAYOUT")) initial.modern = !std::strcmp(layout, "modern");
        if (const char* sprint = std::getenv("REO_SPRINT")) initial.sprint_hold = !std::strcmp(sprint, "hold");
        return initial;
    }();
    return v;
}
// Bumped by every change from the panel; 0 = the launcher's values (already in the camera's
// REO_CAMERA_TPS and the layout's environment).
inline std::atomic<std::uint32_t> generation{0};
inline Values get() { std::lock_guard lock(value_mutex()); return stored(); }
inline void save(const Values& v) {
    const char* path = std::getenv("REO_LIVE_SETTINGS");
    if (!path || !*path) return;
    const std::string temporary = std::string(path) + ".tmp";
    if (FILE* f = std::fopen(temporary.c_str(), "wb")) {
        const std::string text = format(v) + "\n";
        const bool ok = std::fwrite(text.data(), 1, text.size(), f) == text.size();
        std::fclose(f);
        if (ok) {
            std::remove(path);  // Windows rename does not replace
            std::rename(temporary.c_str(), path);
        }
    }
}
// The camera's L3 / R3-hold view switch: shown by the panel, not saved.
inline void note_view(bool first_person) {
    std::lock_guard lock(value_mutex());
    stored().first_person = first_person;
}
inline void set(const Values& changed) {
    Values v = clamped(changed);
    { std::lock_guard lock(value_mutex()); stored() = v; }
    generation.fetch_add(1);
    save(v);
}

// ---- Overlay text ------------------------------------------------------------------------
// Header words: 0 visible, 1 columns, 2 rows, 3 highlighted row (or 0xFFFFFFFF), 4 anchor
// (0 centred panel, 1 bottom-right hint), 5 title rows, 6/7 reserved; then the text grid.
constexpr unsigned columns = 44, max_rows = 24, header_words = 8;
constexpr unsigned overlay_word_count = header_words + columns * max_rows / 4;
inline std::mutex& overlay_mutex() { static std::mutex m; return m; }
inline std::array<std::uint32_t, overlay_word_count>& overlay_store() {
    static std::array<std::uint32_t, overlay_word_count> words{};
    return words;
}
inline std::atomic<std::uint32_t> overlay_version{0};
inline std::atomic<std::int64_t> overlay_ms{0};  // last time the panel or hint was wanted
inline std::int64_t steady_ms() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count();
}
// For the presenter: copies the overlay (header word 0 = 0 when it is not wanted now).
inline void overlay_words(std::uint32_t* out) {
    std::lock_guard lock(overlay_mutex());
    std::memcpy(out, overlay_store().data(), sizeof(std::uint32_t) * overlay_word_count);
    if (steady_ms() - overlay_ms.load() > 200) out[0] = 0;
}

// ---- Panel ---------------------------------------------------------------------------------
enum : std::uint16_t {  // active-high, pad2ButtonBit order
    B_UP = 1u << 4, B_RIGHT = 1u << 5, B_DOWN = 1u << 6, B_LEFT = 1u << 7,
    B_R1 = 1u << 11, B_CIRCLE = 1u << 13, B_CROSS = 1u << 14
};
struct Row {
    const char* section;  // starts a section (printed above the row), or nullptr
    const char* label;
    bool camera;          // shown only with the modern camera
};
inline constexpr std::array<Row, 16> rows{{
    {"CAMERA", "View", true},
    {nullptr, "Distance", true},
    {nullptr, "Shoulder", true},
    {nullptr, "Shoulder offset", true},
    {nullptr, "Height", true},
    {nullptr, "Field of view", true},
    {nullptr, "Aiming field of view", true},
    {nullptr, "Camera follows", true},
    {nullptr, "Crosshair", true},
    {nullptr, "Invert vertical look", true},
    {nullptr, "Stick look speed", true},
    {nullptr, "Mouse sensitivity", true},
    {"CONTROLS", "Control layout", false},
    {nullptr, "Sprint (L3)", false},
    {nullptr, "Auto aim", false},
    {nullptr, "Move while aiming", false},
}};
inline std::string value_text(const Values& v, unsigned row) {
    char t[32];
    switch (row) {
        case 0: return v.first_person ? "First person" : "Third person";
        case 1: std::snprintf(t, sizeof t, "%d", v.distance); return t;
        case 2: return v.left ? "Left" : "Right";
        case 3: std::snprintf(t, sizeof t, "%d", v.shoulder); return t;
        case 4: std::snprintf(t, sizeof t, "%d", v.height); return t;
        case 5: std::snprintf(t, sizeof t, "%d deg", v.fov); return t;
        case 6: std::snprintf(t, sizeof t, "%d deg", v.aim_fov); return t;
        case 7: return v.follow ? "On" : "Off";
        case 8: return v.crosshair ? "On" : "Off";
        case 9: return v.invert_y ? "On" : "Off";
        case 10: std::snprintf(t, sizeof t, "%d%%", v.stick); return t;
        case 11: std::snprintf(t, sizeof t, "%d%%", v.mouse); return t;
        case 12: return v.modern ? "Modern" : "Original";
        case 13: return v.sprint_hold ? "Hold" : "Click to toggle";
        case 14: return v.auto_aim ? "On" : "Off";
        case 15: return v.move_aiming ? "On" : "Off";
    }
    return "";
}
// step: -1 / +1 (left / right), 0 = A (toggles, or steps forward).
inline Values changed(Values v, unsigned row, int step) {
    const int d = step == 0 ? 1 : step;
    switch (row) {
        case 0: v.first_person = !v.first_person; break;
        case 1: v.distance += 10 * d; break;
        case 2: v.left = !v.left; break;
        case 3: v.shoulder += 5 * d; break;
        case 4: v.height += 5 * d; break;
        case 5: v.fov += 2 * d; break;
        case 6: v.aim_fov += 2 * d; break;
        case 7: v.follow = !v.follow; break;
        case 8: v.crosshair = !v.crosshair; break;
        case 9: v.invert_y = !v.invert_y; break;
        case 10: v.stick += 10 * d; break;
        case 11: v.mouse += 10 * d; break;
        case 12: v.modern = !v.modern; break;
        case 13: v.sprint_hold = !v.sprint_hold; break;
        case 14: v.auto_aim = !v.auto_aim; break;
        case 15: v.move_aiming = !v.move_aiming; break;
    }
    return clamped(v);
}

struct Panel {
    bool focused = false;
    unsigned row = 0;         // index into rows
    std::uint16_t previous = 0, latched = 0;
    unsigned repeat = 0;      // samples a direction has been held
};
inline Panel& panel() { static Panel p; return p; }

inline void publish(const std::array<std::string, max_rows>& lines, unsigned count, unsigned highlight,
                    unsigned anchor, unsigned titles, unsigned width) {
    std::lock_guard lock(overlay_mutex());
    auto& w = overlay_store();
    w.fill(0);
    w[0] = 1; w[1] = width; w[2] = count; w[3] = highlight; w[4] = anchor; w[5] = titles;
    for (unsigned r = 0; r < count; ++r)
        for (unsigned c = 0; c < width; ++c) {
            const unsigned char ch = c < lines[r].size() ? (unsigned char)lines[r][c] : ' ';
            const unsigned index = r * width + c;
            w[header_words + index / 4] |= std::uint32_t(ch < 32 || ch > 126 ? ' ' : ch) << ((index % 4) * 8);
        }
    overlay_version.fetch_add(1);
    overlay_ms.store(steady_ms());
}

inline void draw(const Panel& p, const Values& v) {
    std::array<std::string, max_rows> lines;
    unsigned count = 0, highlight = 0xffffffffu;
    if (!p.focused) {
        lines[count++] = " RB  Modern settings ";
        publish(lines, count, highlight, 1, 0, unsigned(lines[0].size()));
        return;
    }
    lines[count++] = "MODERN SETTINGS";
    for (unsigned i = 0; i < rows.size() && count < max_rows - 1; ++i) {
        if (rows[i].camera && !v.camera) continue;
        if (rows[i].section) lines[count++] = std::string(" ") + rows[i].section;
        std::string line = std::string("   ") + rows[i].label;
        const std::string value = value_text(v, i);
        const bool selected = i == p.row;
        const size_t value_at = columns - 2 - value.size();
        if (line.size() < value_at) line.append(value_at - line.size(), ' ');
        line += selected ? "<" + value + ">" : " " + value + " ";
        if (selected) highlight = count;
        lines[count++] = line;
    }
    lines[count++] = " Up/Down choose  Left/Right change  B back";
    publish(lines, count, highlight, 0, 1, columns);
}

// pause_open: the game's PAUSE screen is up. pressed: the pad the game would get (active-high,
// keyboard included); lx/ly its left stick. Returns the buttons left for the game; block_sticks
// is set while the panel takes the controller.
inline std::uint16_t tick(bool pause_open, std::uint16_t pressed, std::uint8_t lx, std::uint8_t ly, bool& block_sticks) {
    Panel& p = panel();
    block_sticks = false;
    if (!pause_open) {
        p.focused = false; p.previous = 0; p.latched &= pressed;
        return std::uint16_t(pressed & ~p.latched);
    }
    // The left stick moves the cursor like the D-pad.
    std::uint16_t nav = pressed;
    if (ly < 0x40) nav |= B_UP;
    if (ly > 0xc0) nav |= B_DOWN;
    if (lx < 0x40) nav |= B_LEFT;
    if (lx > 0xc0) nav |= B_RIGHT;
    const std::uint16_t edge = std::uint16_t(nav & ~p.previous);
    p.previous = nav;
    const Values v = get();
    const auto visible = [&](unsigned i) { return !rows[i].camera || v.camera; };
    if (!visible(p.row)) p.row = 12;
    if (!p.focused) {
        if (edge & B_R1) { p.focused = true; p.repeat = 0; }
        draw(p, v);
        if (!p.focused) {
            p.latched &= pressed;
            return std::uint16_t(pressed & ~p.latched);
        }
        block_sticks = true;
        return 0;
    }
    block_sticks = true;
    if (edge & (B_CIRCLE | B_R1)) {
        p.focused = false;
        p.latched = pressed;  // let go before the game's menu sees them
        draw(p, v);
        return 0;
    }
    // Directions repeat while held: after 18 samples (about 0.3 s), then every 5.
    const std::uint16_t dirs = std::uint16_t(nav & (B_UP | B_DOWN | B_LEFT | B_RIGHT));
    bool fire = false;
    if (dirs) {
        ++p.repeat;
        fire = (edge & dirs) || (p.repeat > 18 && (p.repeat - 18) % 5 == 0);
    } else {
        p.repeat = 0;
    }
    if (fire && (dirs & (B_UP | B_DOWN))) {
        const int step = (dirs & B_UP) ? -1 : 1;
        unsigned next = p.row;
        for (unsigned tries = 0; tries < rows.size(); ++tries) {
            next = unsigned((int(next) + step + int(rows.size())) % int(rows.size()));
            if (visible(next)) break;
        }
        p.row = next;
    } else if (fire && (dirs & (B_LEFT | B_RIGHT))) {
        set(changed(v, p.row, (dirs & B_LEFT) ? -1 : 1));
    } else if (edge & B_CROSS) {
        set(changed(v, p.row, 0));
    }
    draw(p, get());
    return 0;
}

}  // namespace reo::modern_settings
