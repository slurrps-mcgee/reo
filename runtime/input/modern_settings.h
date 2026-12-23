#pragma once
// Modern settings, live in game: the launcher's controller, camera, HUD and partner
// choices (Controls > Control layout, Controls > Camera, Game options > Aiming, HUD, Partners),
// changeable on the game's PAUSE screen (Back / Select): its MODERN SETTINGS row
// (recomp/overrides/reo_pause_modern_settings.cpp, request_open()) or RB opens the panel, which
// takes the controller until B or RB closes it and returns to PAUSE. That file also draws the open
// panel as a PAUSE page in the game's font; without the row (File #2) a hint "RB  Modern settings"
// shows while PAUSE is open and the presenter draws the panel. Changes apply at once
// (the camera and the control layout read generation()) and are written to REO_LIVE_SETTINGS
// for the launcher to keep (launcher/LiveSettings.cs).
//
// REO_MODERN_SETTINGS (from the launcher) and the saved file use the same text:
//   camera=1,view=third,distance=170,shoulder=45,side=right,height=155,fov=50,aim_fov=40,
//   follow=1,move_aiming=1,crosshair=1,invert_y=0,stick=100,mouse=100,auto_aim=1,
//   layout=modern|hybrid|original,fixed_layout=original|hybrid,sprint=toggle,hud_virus=0,
//   hud_health=0,hud_weapon=0,chatter=normal
// The camera decides the control layout: Third and First person play Modern, the Fixed camera
// Original or Hybrid (fixed_layout, the last choice made for it). layout= is the one playing.
// The panel is drawn by the present shader (tools/parallel_gs_backend/present_menu.glsl) from
// overlay_words(): a header and a text grid, four characters a word. Its last row starts photo
// mode (photo_mode.h), which keeps the controller until B returns to the panel.
#include "photo_mode.h"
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
#include <vector>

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
    // The Fixed camera's layout: Hybrid (Modern's buttons, moving by screen direction) or Original.
    // The Third and First person cameras always play Modern (modern_active).
    bool fixed_hybrid = false;
    bool sprint_hold = false;  // Modern sprint: hold L3 (else click to toggle)
    // HUD (runtime/hud/hud.h): the virus gauge always on, health and the weapon with its ammo
    // in the lower right.
    bool hud_virus = false, hud_health = false, hud_weapon = false;
    int chatter = 0;           // AI partners' ad-lib lines: 0 normal, 1 less, 2 off
};
inline const char* chatter_name(int c) { return c == 2 ? "off" : c == 1 ? "less" : "normal"; }
inline const char* layout_name(const Values& v) { return v.camera ? "modern" : v.fixed_hybrid ? "hybrid" : "original"; }
// layout= (or REO_CONTROL_LAYOUT): Original and Hybrid are the Fixed camera's choices; Modern is
// the modern camera's own layout and leaves the Fixed camera's choice as it was.
inline void set_layout(Values& v, const std::string& name) {
    if (name == "hybrid") v.fixed_hybrid = true;
    else if (name == "original") v.fixed_hybrid = false;
}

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
        else if (key == "layout") set_layout(v, value);
        else if (key == "fixed_layout") v.fixed_hybrid = value == "hybrid";
        else if (key == "sprint") v.sprint_hold = value == "hold";
        else if (key == "hud_virus") v.hud_virus = on;
        else if (key == "hud_health") v.hud_health = on;
        else if (key == "hud_weapon") v.hud_weapon = on;
        else if (key == "chatter") v.chatter = value == "off" ? 2 : value == "less" ? 1 : 0;
    }
    return clamped(v);
}

inline std::string format(const Values& v) {
    char text[480];
    std::snprintf(text, sizeof text,
                  "camera=%d,view=%s,distance=%d,shoulder=%d,side=%s,height=%d,fov=%d,aim_fov=%d,follow=%d,"
                  "move_aiming=%d,crosshair=%d,invert_y=%d,stick=%d,mouse=%d,auto_aim=%d,layout=%s,fixed_layout=%s,sprint=%s,"
                  "hud_virus=%d,hud_health=%d,hud_weapon=%d,chatter=%s",
                  int(v.camera), v.first_person ? "first" : "third", v.distance, v.shoulder, v.left ? "left" : "right",
                  v.height, v.fov, v.aim_fov, int(v.follow), int(v.move_aiming), int(v.crosshair), int(v.invert_y),
                  v.stick, v.mouse, int(v.auto_aim), layout_name(v), v.fixed_hybrid ? "hybrid" : "original",
                  v.sprint_hold ? "hold" : "toggle",
                  int(v.hud_virus), int(v.hud_health), int(v.hud_weapon), chatter_name(v.chatter));
    return text;
}

// ---- Live values -------------------------------------------------------------------------
inline std::mutex& value_mutex() { static std::mutex m; return m; }
inline Values& stored() {
    static Values v = [] {
        // The layout's own switches win: the launcher sets them from the same settings, and
        // checks override them (REO_CONTROL_LAYOUT=modern).
        const char* settings = std::getenv("REO_MODERN_SETTINGS");
        Values initial = parse(settings, Values{});
        // Without the launcher's text (checks): the camera as the launcher's switches set it.
        if (!settings) {
            const char* mod = std::getenv("REO_CAMERA_MOD");
            const char* view = std::getenv("REO_CAMERA_VIEW");
            initial.camera = mod && !std::strcmp(mod, "tps") && !(view && !std::strcmp(view, "fixed"));
            initial.first_person = view && !std::strcmp(view, "first");
        }
        if (const char* layout = std::getenv("REO_CONTROL_LAYOUT")) set_layout(initial, layout);
        if (const char* sprint = std::getenv("REO_SPRINT")) initial.sprint_hold = !std::strcmp(sprint, "hold");
        return initial;
    }();
    return v;
}
// The game was started with the modern camera's hooks (REO_CAMERA_MOD=tps): the Camera row can
// switch between the fixed camera and the modern one. Without them the row is not shown.
inline bool camera_installed() {
    static const bool installed = [] { const char* m = std::getenv("REO_CAMERA_MOD"); return m && !std::strcmp(m, "tps"); }();
    return installed;
}
// Bumped by every change from the panel; 0 = the launcher's values (already in the camera's
// REO_CAMERA_TPS and the layout's environment).
inline std::atomic<std::uint32_t> generation{0};
inline Values get() { std::lock_guard lock(value_mutex()); return stored(); }
// Modern's buttons: always with the Third or First person camera (Modern), and with the Fixed
// camera when Hybrid is its choice. Switching camera switches layout: back to Fixed brings back
// its own choice.
inline bool modern_active(const Values& v) { return v.camera || v.fixed_hybrid; }
// Hybrid with the Fixed camera (runtime/input/modern_layout.h Options::hybrid,
// recomp/overrides/reo_hybrid_movement.cpp): the D-pad moves like the left stick, the right stick
// makes the calls, and the direction held through a camera cut stays until the stick turns away.
inline bool hybrid_fixed(const Values& v) { return !v.camera && v.fixed_hybrid; }
inline void save(const Values& v) {
    const std::string text = format(v) + "\n";
    auto write = [&text](FILE* f) {
        const bool ok = std::fwrite(text.data(), 1, text.size(), f) == text.size();
        return std::fclose(f) == 0 && ok;
    };
#ifdef _WIN32
    // The narrow environment and fopen use the ANSI code page, which cannot hold every
    // profile path (a non-ASCII user name): read and open the path in UTF-16.
    const wchar_t* path = _wgetenv(L"REO_LIVE_SETTINGS");
    if (!path || !*path) return;
    const std::wstring temporary = std::wstring(path) + L".tmp";
    if (FILE* f = _wfopen(temporary.c_str(), L"wb"); f && write(f)) {
        _wremove(path);  // Windows rename does not replace
        _wrename(temporary.c_str(), path);
    }
#else
    const char* path = std::getenv("REO_LIVE_SETTINGS");
    if (!path || !*path) return;
    const std::string temporary = std::string(path) + ".tmp";
    if (FILE* f = std::fopen(temporary.c_str(), "wb"); f && write(f))
        std::rename(temporary.c_str(), path);
#endif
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
// After it, hud_words for the HUD (runtime/input/hud.h writes them; same shader).
constexpr unsigned columns = 44, max_rows = 24, header_words = 8;
constexpr unsigned hud_at = header_words + columns * max_rows / 4, hud_words = 32;
constexpr unsigned overlay_word_count = hud_at + hud_words;
inline std::mutex& overlay_mutex() { static std::mutex m; return m; }
inline std::array<std::uint32_t, overlay_word_count>& overlay_store() {
    static std::array<std::uint32_t, overlay_word_count> words{};
    return words;
}
inline std::atomic<std::uint32_t> overlay_version{0};
inline std::atomic<std::int64_t> overlay_ms{0};  // last time the panel or hint was wanted
inline std::atomic<std::int64_t> hud_ms{0};      // last time the HUD was written
inline std::int64_t steady_ms() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count();
}
// For the presenter: copies the overlay (header word 0 = 0 when it is not wanted now).
// The game drew the open panel itself as a PAUSE page (reo_pause_modern_settings.cpp), so the
// presenter leaves it out; 0 = never.
inline std::atomic<std::int64_t> native_ms{0};
inline void overlay_words(std::uint32_t* out) {
    std::lock_guard lock(overlay_mutex());
    std::memcpy(out, overlay_store().data(), sizeof(std::uint32_t) * overlay_word_count);
    const auto now = steady_ms();
    if (now - overlay_ms.load() > 200 || now - native_ms.load() < 200) out[0] = 0;
    if (now - hud_ms.load() > 200 || photo_mode::active()) out[hud_at] = 0;
}
// For the presenter: changes whenever what overlay_words() gives would draw differently; 0 when
// nothing is drawn.
inline std::uint32_t overlay_key(const std::uint32_t* words) {
    return words[0] || words[hud_at] ? overlay_version.load(std::memory_order_relaxed) | 1u : 0u;
}

// ---- Panel ---------------------------------------------------------------------------------
enum : std::uint16_t {  // active-high, pad2ButtonBit order
    B_UP = 1u << 4, B_RIGHT = 1u << 5, B_DOWN = 1u << 6, B_LEFT = 1u << 7,
    B_R1 = 1u << 11, B_CIRCLE = 1u << 13, B_CROSS = 1u << 14
};
enum class Show : std::uint8_t { always, camera_installed, camera_on, photo };
struct Row {
    const char* section;  // starts a section (printed above the row), or nullptr
    const char* label;
    Show show;
};
inline constexpr std::array<Row, 21> rows{{
    {"CAMERA", "Camera", Show::camera_installed},
    {nullptr, "Distance", Show::camera_on},
    {nullptr, "Shoulder", Show::camera_on},
    {nullptr, "Shoulder offset", Show::camera_on},
    {nullptr, "Height", Show::camera_on},
    {nullptr, "Field of view", Show::camera_on},
    {nullptr, "Aiming field of view", Show::camera_on},
    {nullptr, "Camera follows", Show::camera_on},
    {nullptr, "Crosshair", Show::camera_on},
    {nullptr, "Invert vertical look", Show::camera_on},
    {nullptr, "Stick look speed", Show::camera_on},
    {nullptr, "Mouse sensitivity", Show::camera_on},
    {"AIMING", "Auto aim", Show::always},
    {nullptr, "Move while aiming", Show::camera_on},
    {"CONTROLS", "Control layout", Show::always},
    {nullptr, "Sprint (L3)", Show::always},
    {"HUD (EXPERIMENTAL)", "Virus gauge always on", Show::always},
    {nullptr, "Health", Show::always},
    {nullptr, "Weapon and ammo", Show::always},
    {"PARTNERS", "Partner chatter", Show::always},
    {"PHOTO", "Photo mode", Show::photo},
}};
// Photo mode needs the free camera (File #1 with the modern camera's hooks) and the Third or
// First person camera, whose view it starts from.
constexpr unsigned photo_row = 20;
inline bool row_visible(unsigned i, const Values& v) {
    switch (rows[i].show) {
        case Show::camera_installed: return camera_installed();
        case Show::camera_on: return camera_installed() && v.camera;
        case Show::photo: return photo_mode::available.load() && v.camera;
        default: return true;
    }
}
inline const char* camera_text(const Values& v) {
    return !v.camera ? "Fixed" : v.first_person ? "First person (experimental)" : "Third person";
}
inline std::string value_text(const Values& v, unsigned row) {
    char t[32];
    switch (row) {
        case 0: return camera_text(v);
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
        case 12: return v.auto_aim ? "On" : "Off";
        case 13: return v.move_aiming ? "On" : "Off";
        case 14: return v.camera ? "Modern" : v.fixed_hybrid ? "Hybrid" : "Original";
        case 15: return v.sprint_hold ? "Hold" : "Click to toggle";
        case 16: return v.hud_virus ? "On" : "Off";
        case 17: return v.hud_health ? "On" : "Off";
        case 18: return v.hud_weapon ? "On" : "Off";
        case 19: return v.chatter == 2 ? "Off" : v.chatter == 1 ? "Less" : "Normal";
        case 20: return "A to start";
    }
    return "";
}
// The PAUSE page (File #1, drawn by the game in its own font and window): the same rows with
// labels of at most 17 characters and values of at most 12, to fit the window's two columns and
// the font's 256 letters a frame.
inline const char* page_label(unsigned row) {
    switch (row) {
        case 6: return "Aim field of view";
        case 9: return "Invert look";
        case 10: return "Stick speed";
        case 11: return "Mouse speed";
        case 16: return "Virus gauge";
    }
    return rows[row].label;
}
inline std::string page_value(const Values& v, unsigned row) {
    switch (row) {
        case 0: return !v.camera ? "Fixed" : v.first_person ? "First person" : "Third person";
        case 15: return v.sprint_hold ? "Hold" : "Toggle";
    }
    return value_text(v, row);
}
struct PageLine {
    enum Kind : std::uint8_t { section, row, note } kind;
    std::string label, value;
    bool selected;
};
// Every line of the page for the panel's row (sections, rows, then notes).
inline std::vector<PageLine> page_lines(const Values& v, unsigned selected_row) {
    std::vector<PageLine> lines;
    for (unsigned i = 0; i < rows.size(); ++i) {
        if (!row_visible(i, v)) continue;
        if (rows[i].section) lines.push_back({PageLine::section, rows[i].section, {}, false});
        lines.push_back({PageLine::row, page_label(i), page_value(v, i), i == selected_row});
    }
    if (v.camera && selected_row == 14)  // the layout cannot change with a modern camera
        lines.push_back({PageLine::note, "Third/First person use Modern", {}, false});
    return lines;
}

// step: -1 / +1 (left / right), 0 = A (toggles, or steps forward).
inline Values changed(Values v, unsigned row, int step) {
    const int d = step == 0 ? 1 : step;
    switch (row) {
        case 0: {  // Fixed -> Third person -> First person
            const int mode = (!v.camera ? 0 : v.first_person ? 2 : 1) + d;
            const int next = (mode % 3 + 3) % 3;
            v.camera = next != 0;
            if (next != 0) v.first_person = next == 2;
            break;
        }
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
        case 12: v.auto_aim = !v.auto_aim; break;
        case 13: v.move_aiming = !v.move_aiming; break;
        case 14:  // the Fixed camera's Original <-> Hybrid; a modern camera plays Modern
            if (!v.camera) v.fixed_hybrid = !v.fixed_hybrid;
            break;
        case 15: v.sprint_hold = !v.sprint_hold; break;
        case 16: v.hud_virus = !v.hud_virus; break;
        case 17: v.hud_health = !v.hud_health; break;
        case 18: v.hud_weapon = !v.hud_weapon; break;
        case 19: v.chatter = ((v.chatter + d) % 3 + 3) % 3; break;
    }
    return clamped(v);
}

// The open panel's row for the PAUSE page (the game thread draws it); -1 while closed.
inline std::atomic<int> page_row{-1};
// The PAUSE screen has the MODERN SETTINGS row, so no RB hint is needed.
inline std::atomic<bool> pause_row{false};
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
    std::fill(w.begin(), w.begin() + hud_at, 0u);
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

// Takes the panel off the screen at once (the presenter otherwise drops it 200 ms after the last
// publish).
inline void hide() {
    std::lock_guard lock(overlay_mutex());
    overlay_store()[0] = 0;
    overlay_version.fetch_add(1);
}

// Photo mode's hint in the lower right corner; off the screen while a photo is being taken, so
// the photo does not show it.
inline void draw_photo() {
    page_row.store(-1);
    if (photo_mode::capturing()) { hide(); return; }
    std::array<std::string, max_rows> lines;
    unsigned count = 0;
    lines[count++] = " PHOTO MODE";
    lines[count++] = " Left stick move   Right stick look";
    lines[count++] = " LB/RB down/up  A take photo  B back";
    if (const auto r = photo_mode::result(); !r.empty()) lines[count++] = " " + r;
    unsigned width = 0;
    for (unsigned i = 0; i < count; ++i) width = std::max(width, unsigned(lines[i].size()) + 1);
    publish(lines, count, 0xffffffffu, 1, 1, std::min(width, columns));
}

// The PAUSE screen's MODERN SETTINGS row was chosen (game thread): tick() opens the panel at its
// next sample while PAUSE is still open.
inline std::atomic<bool>& open_requested() { static std::atomic<bool> value{false}; return value; }
inline void request_open() { open_requested().store(true); }

inline void draw(const Panel& p, const Values& v) {
    std::array<std::string, max_rows> lines;
    unsigned count = 0, highlight = 0xffffffffu;
    if (!p.focused) {
        page_row.store(-1);
        if (pause_row.load()) {
            hide();
            return;
        }
        lines[count++] = " RB  Modern settings ";
        publish(lines, count, highlight, 1, 0, unsigned(lines[0].size()));
        return;
    }
    page_row.store(int(p.row));
    // Every visible row (with its section line); then a window of them that keeps the selected
    // row in view when they do not all fit.
    std::vector<std::string> body;
    unsigned selected_line = 0;
    for (unsigned i = 0; i < rows.size(); ++i) {
        if (!row_visible(i, v)) continue;
        if (rows[i].section) body.push_back(std::string(" ") + rows[i].section);
        std::string line = std::string("   ") + rows[i].label;
        const std::string value = value_text(v, i);
        const bool selected = i == p.row;
        const size_t value_at = columns - 2 - value.size();
        if (line.size() < value_at) line.append(value_at - line.size(), ' ');
        line += selected ? "<" + value + ">" : " " + value + " ";
        if (selected) selected_line = unsigned(body.size());
        body.push_back(line);
    }
    std::vector<std::string> footer;
    if (v.camera && p.row == 14) footer.push_back(" Third/First person use Modern controls");
    footer.push_back(" Up/Down choose  Left/Right change  B back");
    const unsigned room = max_rows - 1 - unsigned(footer.size());
    unsigned first = 0;
    if (body.size() > room) {
        const unsigned half = room / 2;
        first = selected_line > half ? selected_line - half : 0;
        first = std::min(first, unsigned(body.size()) - room);
    }
    lines[count++] = body.size() > room ? "MODERN SETTINGS  (more: Up/Down)" : "MODERN SETTINGS";
    for (unsigned k = first; k < body.size() && count < 1 + room; ++k) {
        if (k == selected_line) highlight = count;
        lines[count++] = body[k];
    }
    for (const auto& f : footer) lines[count++] = f;
    publish(lines, count, highlight, 0, 1, columns);
}

// pause_open: the game's PAUSE screen is up. pressed: the pad the game would get (active-high,
// keyboard included); lx/ly its left stick, rx/ry its right stick. Returns the buttons left for
// the game; block_sticks is set while the panel or photo mode takes the controller.
inline std::uint16_t tick(bool pause_open, std::uint16_t pressed, std::uint8_t lx, std::uint8_t ly, bool& block_sticks,
                          std::uint8_t rx = 0x80, std::uint8_t ry = 0x80) {
    Panel& p = panel();
    block_sticks = false;
    if (!pause_open) {
        if (photo_mode::active()) { photo_mode::stop(); hide(); }
        open_requested().store(false);
        page_row.store(-1);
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
    const auto visible = [&](unsigned i) { return row_visible(i, v); };
    if (!visible(p.row)) {
        unsigned first = 0;
        while (first + 1 < rows.size() && !visible(first)) ++first;
        p.row = first;
    }
    if (photo_mode::active()) {
        // The sticks and LB / RB move the camera (room_camera_adapter.cpp reads them), A takes a
        // photo, B goes back to the panel on the Photo mode row.
        block_sticks = true;
        photo_mode::set_input({pressed, lx, ly, rx, ry});
        if (edge & B_CIRCLE) {
            photo_mode::stop();
            p.focused = true; p.repeat = 0;
            draw(p, v);
            return 0;
        }
        if (edge & B_CROSS) photo_mode::request_capture();
        draw_photo();
        return 0;
    }
    if (!p.focused) {
        // RB, or the PAUSE screen's MODERN SETTINGS row. The confirming press is already in
        // previous, so it does not also change the first row.
        if ((edge & B_R1) || open_requested().exchange(false)) { p.focused = true; p.repeat = 0; }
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
        if (p.row != photo_row) set(changed(v, p.row, (dirs & B_LEFT) ? -1 : 1));
    } else if (edge & B_CROSS) {
        if (p.row == photo_row) {
            p.focused = false;
            photo_mode::start();
            draw_photo();
            return 0;
        }
        set(changed(v, p.row, 0));
    }
    draw(p, get());
    return 0;
}

}  // namespace reo::modern_settings
