// Hybrid swap: ordinary room camera o2 0x5BED30 and record import o2 0x5BE3E0.
//
// Phase 1 of the hybrid plan: guest memory stays the source of truth. Every
// call projects the guest camera header, parameters, display state, actor
// position, model visibility, hide flags and fog selection into the native
// Stage 4 objects, runs gameplay_scenario::RoomCamera, then either compares
// (shadow) or writes the same outputs back and replays the renderer commands
// through the original 0x1AF780 (native).
//
// The guest layout below is the one exercised by
// tools/native_reconstruction/room_camera_tests.cpp (166 rooms / 1,001 records)
// and docs/SYMBOLS_SCRIPT_VM.md / SYMBOLS_CALLBACK_*.md (header byte roles).
#include "room_camera_adapter.hpp"
#include "game/native/gameplay_scenario/room_camera.hpp"
#include "game/native/gameplay_scenario/room_camera_records.hpp"
#include "game/native/gameplay_scenario/sequence_control.hpp"
#include "game/native/gameplay_scenario/scene_models.hpp"
#include "game/native/gameplay_scenario/fog.hpp"
#include "game/native/gameplay_world/world.hpp"
#include "ps2_runtime.h"
#include "ps2_runtime_macros.h"
#include "source_instruction_access.hpp"
#include "../reo_pad_tap.h"
#include "runtime/gs/performance.h"
#include "runtime/gs/native_render_frame.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <cmath>
#include <chrono>
#include <cstdlib>
#include <cstdio>
#include <cstring>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <stdexcept>
#include <type_traits>
#include <vector>
#include <string>
#include "runtime/input/modern_settings.h"

// Original entries per edition (addresses: tools/hybrid/diff_function_layout.py,
// docs/native-gameplay/HYBRID_INTEGRATION_PLAN.md "File #2 camera layout").
#if defined(REO_GAME_FILE2)
void o2_005DEE30_0x5dee30(std::uint8_t*, R5900Context*, PS2Runtime*);
void o2_005DF720_0x5df720(std::uint8_t*, R5900Context*, PS2Runtime*);
void sub_0013ADD0_0x13add0(std::uint8_t*, R5900Context*, PS2Runtime*);
void o2_00593780_0x593780(std::uint8_t*, R5900Context*, PS2Runtime*);
void o2_005A2020_0x5a2020(std::uint8_t*, R5900Context*, PS2Runtime*);
#define original_import o2_005DEE30_0x5dee30
#define original_camera o2_005DF720_0x5df720
#define original_renderer sub_0013ADD0_0x13add0
#define original_segment o2_00593780_0x593780
#define original_aim_update o2_005A2020_0x5a2020
#else
void o2_005BE3E0_0x5be3e0(std::uint8_t*, R5900Context*, PS2Runtime*);
void o2_005BED30_0x5bed30(std::uint8_t*, R5900Context*, PS2Runtime*);
void sub_001AF780_0x1af780(std::uint8_t*, R5900Context*, PS2Runtime*);
void o2_005795E0_0x5795e0(std::uint8_t*, R5900Context*, PS2Runtime*);
void o2_00586AA0_0x586aa0(std::uint8_t*, R5900Context*, PS2Runtime*);
#define original_import o2_005BE3E0_0x5be3e0
#define original_camera o2_005BED30_0x5bed30
#define original_renderer sub_001AF780_0x1af780
#define original_segment o2_005795E0_0x5795e0
#define original_aim_update o2_00586AA0_0x586aa0
void o0_00371BA0_0x371ba0(std::uint8_t*, R5900Context*, PS2Runtime*);
#define original_scene_draw o0_00371BA0_0x371ba0
#endif
// SDK patch 0132 (Win32ModalRender): mouse look capture on the game window.
void ps2HostSetMouseLook(bool enabled);
bool ps2HostTakeMouseDelta(int* dx, int* dy, int* wheel);
unsigned ps2HostMouseButtons();

namespace reo::native::room_camera_adapter {
namespace {
namespace s = reo::native::gameplay_scenario;
namespace w = reo::native::gameplay_world;
namespace t = reo::native::transform_math;

#if defined(REO_GAME_FILE2)
// File #2 (SLUS-20984): same fields, header 4 bytes shorter, globals relocated,
// actor stride 0x1100. The camera also publishes the high half of each record's
// +0x194 word to header +0x2C every evaluated frame (o2 0x5DFA34..0x5DFA44).
constexpr std::uint32_t header_at = 0x3fd2b0, header_fixed = 0x30;
constexpr std::uint32_t viewport_at = 0x3006a0, params_at = 0x3006b8, params_end = 0x300710, view_at = 0x300660;
constexpr std::uint32_t perspective_at = 0x70003f00, scaled_at = 0x34dc50, first_composite_at = 0x34dc90,
                        second_composite_at = 0x34dcd0;
constexpr std::uint32_t horizontal_at = 0x34d100, vertical_at = 0x34d108, width_at = 0x34d120, height_at = 0x34d128,
                        first_transform_at = 0x70003f80, second_transform_at = 0x34dd10;
constexpr std::uint32_t mode_at = 0x30094f, visibility_at = 0x4be8c0 + 0x8a0, model_count_at = 0x4be8c0 + 0x872,
                        hide_at = 0x4d9f60 + 0x290, fog_selected_at = 0x30063d;
constexpr std::uint32_t actors_at = 0x4c5e10, actor_stride = 0x1100, actor_position = 0x38, primary_actors = 8;
// File #2's enemy records are not mapped yet: auto aim finds no target there.
constexpr std::uint32_t enemies_at = actors_at, enemy_stride = 1, actor_aim_target = 0x24;
// Frame step byte (log2 vblanks per update; recomp/reo_bootstrap.cpp reo_game_rate).
constexpr std::uint32_t game_step_at = 0x30094c;
constexpr std::uint32_t overlay_base = 0x58d000, overlay_magic = 0x336F574D, overlay_id_offset = 4, overlay_o2 = 3;
constexpr std::uint32_t camera_entry = 0x5df720, import_entry = 0x5dee30, renderer_command = 0x13add0;
constexpr std::uint32_t segment_entry = 0x593780, aim_update_entry = 0x5a2020, actor_aim_elevation = 0xbe0;
constexpr bool selection_word = true;  // header +0x2C <- record +0x194 >> 16
constexpr std::uint32_t scene_draw_entry = 0;  // not located in File #2: first person keeps the body
#else
// Room camera header (5BE3E0 clears 0x34 bytes + 32 records of 0x198).
constexpr std::uint32_t header_at = 0x3dddb0, header_fixed = 0x34;
// Camera parameters / display state.
constexpr std::uint32_t viewport_at = 0x324120, params_at = 0x324138, params_end = 0x324190, view_at = 0x3240e0;
constexpr std::uint32_t perspective_at = 0x70003f00, scaled_at = 0x294d00, first_composite_at = 0x294d40,
                        second_composite_at = 0x294d80;
// Projection context borrowed from the display owner.
constexpr std::uint32_t horizontal_at = 0x2941a8, vertical_at = 0x2941b0, width_at = 0x2941c8, height_at = 0x2941d0,
                        first_transform_at = 0x70003f80, second_transform_at = 0x294dc0;
constexpr std::uint32_t mode_at = 0x3243cf, visibility_at = 0x49eef0 + 0x8a0, model_count_at = 0x49f762,
                        hide_at = 0x4b9d10, fog_selected_at = 0x3240bd;
constexpr std::uint32_t actors_at = 0x4a5c30, actor_stride = 0x10e0, actor_position = 0x38, primary_actors = 8;
// The enemy records the game's target finder walks (0x0042EB00 + 0xD90 each, up to the character
// records) and the character's aim target (+0x24, set as the aim starts; REO-ModernCam).
constexpr std::uint32_t enemies_at = 0x42eb00, enemy_stride = 0xd90, actor_aim_target = 0x24;
// Frame step byte (log2 vblanks per update; recomp/reo_bootstrap.cpp reo_game_rate).
constexpr std::uint32_t game_step_at = 0x3243cc;
// o2 overlay slot (see recomp/config/output_ovl/o2/register_o2.cpp).
constexpr std::uint32_t overlay_base = 0x570000, overlay_magic = 0x336F574D, overlay_id_offset = 4, overlay_o2 = 3;
constexpr std::uint32_t camera_entry = 0x5bed30, import_entry = 0x5be3e0, renderer_command = 0x1af780;
// Aim elevation, signed halfword in yaw units (+0x2000 = 45 degrees up). o2 0x586AA0
// sets it each frame from the aim level (+0xF80 & 3) or the auto-aim target and
// clamps it to +/-0x2000; the weapon code (o2 0x5F5D20, 0x5F62D0, ...) reads it.
constexpr std::uint32_t segment_entry = 0x5795e0, aim_update_entry = 0x586aa0, actor_aim_elevation = 0xbc8;
constexpr bool selection_word = false;
// submain (overlay 1 at 0x370000) 0x371BA0: the scene draw (actors, effects, deferred work and
// UI; docs/SYMBOLS_OVERLAY_MATH.md). Its actor draws skip a record whose byte 1 (render) is 0;
// the game's near-camera hide test (0x5C0870) does not apply to the player's own character.
constexpr std::uint32_t submain_base = 0x370000, submain_id = 1, scene_draw_entry = 0x371ba0;
#endif
constexpr std::uint32_t stride = 0x198, record_count = 32;
constexpr std::uint32_t records_at = header_at + header_fixed, header_bytes = header_fixed + record_count * stride;
constexpr unsigned op_viewport = 24, op_view = 22;
constexpr std::uint32_t actor_yaw = 0x92;  // signed halfword (save_actor_position_and_yaw, o2 0x667370 / F2 0x68C770)
constexpr std::uint32_t actor_model = 0x34;
constexpr std::uint32_t world_joint_table = 0x820, head_joint = 21;
constexpr std::uint32_t head_joint_pointer = world_joint_table + head_joint * sizeof(std::uint32_t);
constexpr std::uint32_t joint_translation = 0x30;
constexpr float standing_head_height = 162.f;
// Free aim request from the camera: elevation units and the steady-clock ms it was set.
std::atomic<int> free_aim_units{0};
std::atomic<std::int64_t> free_aim_ms{0};
std::atomic<std::uint32_t> free_aim_actor{0};
std::atomic<int> free_aim_yaw{0};  // actor yaw units toward the crosshair point
// Free aim: the crosshair's world point, for turning the drawn upper body onto it (aim_bones).
// Written by the camera and read by the scene draw, both on the game thread.
t::Vector free_aim_point{};
float aim_bone_limit = 0.f;  // degrees; 0 leaves the drawn pose as the game made it
bool aim_bone_log = false;   // with the camera's frame log: the turn applied, once a second
float aim_bone_weight = 0.f;  // 0..1: eased in once the gun is up (aim ready), so the raise is the game's own

// Joints of the shared character skeleton (world matrices: three basis rows, then translation).
// The gun hand's -X axis (minus its first basis row) is the barrel: level along the facing in the level
// pose, 27 degrees up in the raised one (measured with Kevin's .45).
constexpr unsigned chest_joint = 12, upper_body_last = 35, gun_hand_joint = 28;

// The rotation (row-major 3x3, at most limit_degrees) that turns direction b onto direction d.
std::optional<std::array<float, 9>> aim_turn(t::Vector b, t::Vector d, float limit_degrees, float weight = 1.f) {
    const float bl = std::sqrt(b.x * b.x + b.y * b.y + b.z * b.z), dl = std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z);
    if (bl < 1e-3f || dl < 1e-3f) return std::nullopt;
    b = {b.x / bl, b.y / bl, b.z / bl}; d = {d.x / dl, d.y / dl, d.z / dl};
    t::Vector k{b.y * d.z - b.z * d.y, b.z * d.x - b.x * d.z, b.x * d.y - b.y * d.x};
    const float sine = std::sqrt(k.x * k.x + k.y * k.y + k.z * k.z), cosine = b.x * d.x + b.y * d.y + b.z * d.z;
    if (sine < 1e-5f) return std::nullopt;
    const float angle = std::min(std::atan2(sine, cosine), limit_degrees * 0.01745329252f) * std::clamp(weight, 0.f, 1.f);
    k = {k.x / sine, k.y / sine, k.z / sine};
    const float c = std::cos(angle), s = std::sin(angle), v = 1.f - c;
    return std::array<float, 9>{c + k.x * k.x * v,       k.x * k.y * v - k.z * s, k.x * k.z * v + k.y * s,
                                k.y * k.x * v + k.z * s, c + k.y * k.y * v,       k.y * k.z * v - k.x * s,
                                k.z * k.x * v - k.y * s, k.z * k.y * v + k.x * s, c + k.z * k.z * v};
}
t::Vector turned_by(const std::array<float, 9>& r, t::Vector v) {
    return {r[0] * v.x + r[1] * v.y + r[2] * v.z, r[3] * v.x + r[4] * v.y + r[5] * v.z, r[6] * v.x + r[7] * v.y + r[8] * v.z};
}
// First person: the actor record the scene draw skips, and the steady-clock ms the camera last
// asked (stale after 100 ms, so cutscenes and menus always draw everyone).
std::atomic<std::uint32_t> hide_actor{0};
std::atomic<std::int64_t> hide_actor_ms{0};

// Third-person camera mod on the native room camera (native mode only).
//
// REO_CAMERA_MOD=tps enables it. The camera orbits a pivot above the primary
// actor; the right stick turns it (the game then sees a centred right stick),
// R3 recentres behind the actor, R1 (aim) switches to the aim rig and turns the
// actor to the camera yaw. The game's own analog movement (6621F0) is relative
// to the published camera eye/aim, so the left stick walks relative to this
// camera. The view is pulled in front of room walls with the game's segment test
// (o2 0x5795E0). Scripted camera selections (doors, events) are left to the game.
//
// Tuning: REO_CAMERA_TPS="key=value,..." with keys distance, pivot, pitch, side,
// yaw_speed, pitch_speed, invert_y, turn_sign, aim_distance, aim_side, aim_pivot,
// smoothing, pitch_min, pitch_max, mouse_sens (degrees per mouse count),
// zoom_step. REO_CAMERA_MOUSE=0 disables mouse look (on by default with tps):
// the cursor is hidden and kept in the window while the game has focus, C frees
// it, a click captures it again; right button aims (R1), left button is cross,
// the wheel zooms. REO_CAMERA_TPS_LOG=1 prints samples.
//
// Measured (2026-11-16): +Y is up; actor yaw (signed halfword +0x92) is 0x10000
// per turn and forward = (sin, 0, cos) of it.
struct ThirdPerson {
    // enabled: the modern camera's hooks are installed (REO_CAMERA_MOD=tps). start_fixed: it
    // starts switched off (REO_CAMERA_VIEW=fixed), the game's own camera, until the in-game
    // Modern settings switch it on (modern_settings::Values::camera).
    bool enabled{}, log{}, frames_log{}, mouse{true}, first_person{}, start_fixed{};
    float mouse_sens{0.06f}, zoom_step{20.f};
    // First person: eye height above the actor's feet and how far ahead of the face.
    float eye_height{standing_head_height - 12.f}, eye_ahead{8.f};  // first person: at the eyes
    // First person while aiming: the eye rises, moves back and to the left of the raised gun, so
    // the hands and gun sit in the lower right and the centre of the view stays clear (measured
    // 2026-12-19 with Kevin's .45: the eyes' own height put the arm across the middle).
    float fp_aim_up{26.f}, fp_aim_back{18.f}, fp_aim_side{-12.f};
    // Aim height from camera pitch: above +down degrees aims low, below -up aims high.
    float aim_up{-12.f}, aim_down{16.f};
    // Moving while aiming (the original game stands still): units per second,
    // body radius kept from walls; strafe=0 turns it off.
    float strafe{1.f}, strafe_speed{45.f}, body_radius{28.f};
    // Follow camera: while the character moves (and the right stick or mouse has not looked
    // for look_hold seconds) the camera swings behind her with the follow_time glide. Walking
    // toward the camera does not spin it round. recentre_time: R3's "camera behind you".
    float follow{1.f}, follow_time{0.45f}, look_hold{1.2f}, recentre_time{0.08f};
    // Field of view in degrees (vertical), walking and aiming; 0 keeps each room's own lens.
    float fov{0.f}, aim_fov{0.f};
    // First person: the character's own body stays drawn and the near plane (fp_near) clips
    // the head, arms and gun around the eye, so nothing floats in view. hide_body 1 instead
    // leaves the body out of the scene draw (the weapon is a separate model and then floats).
    // fp_aim_near: the near plane while aiming, which clips the head and upper arm the raised eye
    // would otherwise see and keeps the hands and gun.
    float hide_body{0.f}, fp_near{25.f}, fp_aim_near{40.f};
    // Auto aim: when LT aims, and again when LB switches target, the camera glides onto the
    // enemy the game's own targeting picked (character +0x24); then the crosshair aims freely.
    float auto_aim{1.f}, lock_time{0.06f}, lock_height{110.f};
    // Free aim holds the character's aim still until the crosshair moves more than steady_aim
    // degrees: Kevin's Pot-Shot (aim and stand still) builds up only while the aim is still.
    float steady_aim{0.6f};
    // Free aim measures the crosshair point at least aim_min_reach units ahead and glides to a new
    // depth (its inverse) in aim_reach_time seconds: the gun sits below and beside the eye, so the raw hit
    // distance made the aim (and the arm's pose) jump whenever the crosshair crossed a near edge,
    // and a close wall raised the arm into the view. pose_margin: degrees past a pose's limit
    // before the arm changes pose, so it cannot flicker at the limit.
    float aim_min_reach{300.f}, aim_reach_time{0.15f}, pose_margin{3.f};
    // Free aim turns the drawn upper body (at most aim_bones degrees; 0 = off) so the gun points at
    // the crosshair between and beyond the game's three arm poses (File #1).
    float aim_bones{35.f};
    // First person with aim_bones: the eye's place from the turned gun hand, along the view
    // (back), screen up and screen left (measured from the level aim pose with Kevin's .45).
    float fp_gun_back{42.f}, fp_gun_up{17.f}, fp_gun_side{17.f};
    float gun_view_time{0.12f}, gun_eye_time{0.06f};  // easing onto the gun once it is up; pose changes
    float distance{170.f}, pivot{155.f}, pitch{5.f}, side{45.f};
    float yaw_speed{4.f}, pitch_speed{3.f}, invert_y{0.f}, turn_sign{1.f};
    float aim_distance{90.f}, aim_side{50.f}, aim_pivot{160.f};
    // Height of the gun above the actor's feet, for aiming at the crosshair point.
    float gun_height{140.f};
    float crosshair{1.f};  // 0 hides the crosshair
    float r3{1.f};         // R3: 1 switches shoulder, 0 recentres behind the character
    float face{1.f};       // 1: align forward movement with the camera; 0: leave movement facing to the game
    float turn_rate{25.f}; // maximum forward-movement turn in degrees per frame
    float yield_delay{20.f}; // frames a scripted camera selection must last before the game's camera shows
    float smoothing{0.5f}, pitch_min{-50.f}, pitch_max{60.f};
    // Pitch ceiling and floor (degrees up / down) in first person and while aiming, inside
    // pitch_min/pitch_max: the view stops before it looks into the character's own body, and the
    // aim stops where the game's raised and lowered arm poses end, so the gun stays in view.
    // A view switch or a new aim past a limit eases back in limit_time seconds.
    float fp_pitch_up{50.f}, fp_pitch_down{45.f}, aim_pitch_up{40.f}, aim_pitch_down{40.f}, limit_time{0.1f};
    // Glides, as time constants in seconds (0: instant). They follow real time, so 30 and 60
    // FPS look the same. aim_blend: between the walking and aiming rigs (was an 80-unit cut).
    // wall_return: back out after a wall pushed the camera in (it still moves in at once, so
    // it never shows the far side of a wall). head_smoothing: the animated head the first-
    // person eye and the crouch follow, so walk and aim animations do not shake the view.
    float aim_blend{0.06f}, wall_return{0.12f}, head_smoothing{0.08f};
    // Highest and lowest eye above the character's feet. The room collision has walls
    // but no ceiling or floor, so looking down would lift the camera through the roof
    // and looking up (zoomed out) would sink it under the floor.
    float ceiling{240.f}, floor{25.f};
    static ThirdPerson from_environment() {
        ThirdPerson t;
        if (const char* mod = std::getenv("REO_CAMERA_MOD")) t.enabled = !std::strcmp(mod, "tps");
        // REO_CAMERA_TPS_LOG=1: a sample every 15 frames; =frames: one line per camera update
        // (actor, follow pivot, eye, wall reach and the game's frame step) for measuring judder.
        if (const char* log = std::getenv("REO_CAMERA_TPS_LOG")) {
            t.frames_log = !std::strcmp(log, "frames");
            t.log = t.frames_log || !std::strcmp(log, "1");
        }
        if (const char* mouse = std::getenv("REO_CAMERA_MOUSE")) t.mouse = std::strcmp(mouse, "0") != 0;
        if (const char* view = std::getenv("REO_CAMERA_VIEW")) {
            t.first_person = !std::strcmp(view, "first");
            t.start_fixed = !std::strcmp(view, "fixed");
        }
        if (const char* tune = std::getenv("REO_CAMERA_TPS")) {
            const struct { const char* key; float* value; } keys[] = {
                {"distance", &t.distance}, {"pivot", &t.pivot}, {"pitch", &t.pitch}, {"side", &t.side},
                {"yaw_speed", &t.yaw_speed}, {"pitch_speed", &t.pitch_speed}, {"invert_y", &t.invert_y},
                {"turn_sign", &t.turn_sign}, {"aim_distance", &t.aim_distance}, {"aim_side", &t.aim_side},
                {"aim_pivot", &t.aim_pivot}, {"smoothing", &t.smoothing}, {"pitch_min", &t.pitch_min},
                {"pitch_max", &t.pitch_max}, {"ceiling", &t.ceiling}, {"floor", &t.floor}, {"mouse_sens", &t.mouse_sens}, {"zoom_step", &t.zoom_step},
                {"eye_height", &t.eye_height}, {"eye_ahead", &t.eye_ahead}, {"aim_up", &t.aim_up},
                {"aim_down", &t.aim_down}, {"strafe", &t.strafe}, {"strafe_speed", &t.strafe_speed},
                {"gun_height", &t.gun_height}, {"crosshair", &t.crosshair}, {"r3", &t.r3}, {"face", &t.face}, {"turn_rate", &t.turn_rate}, {"yield_delay", &t.yield_delay},
                {"body_radius", &t.body_radius}, {"aim_blend", &t.aim_blend}, {"wall_return", &t.wall_return},
                {"head_smoothing", &t.head_smoothing}, {"fp_aim_up", &t.fp_aim_up}, {"fp_aim_back", &t.fp_aim_back}, {"fp_aim_side", &t.fp_aim_side},
                {"follow", &t.follow}, {"follow_time", &t.follow_time}, {"look_hold", &t.look_hold},
                {"recentre_time", &t.recentre_time}, {"fov", &t.fov}, {"aim_fov", &t.aim_fov}, {"hide_body", &t.hide_body}, {"fp_near", &t.fp_near}, {"fp_aim_near", &t.fp_aim_near},
                {"auto_aim", &t.auto_aim}, {"lock_time", &t.lock_time}, {"lock_height", &t.lock_height}, {"steady_aim", &t.steady_aim},
                {"aim_min_reach", &t.aim_min_reach}, {"aim_bones", &t.aim_bones}, {"fp_gun_back", &t.fp_gun_back}, {"fp_gun_up", &t.fp_gun_up}, {"fp_gun_side", &t.fp_gun_side}, {"gun_view_time", &t.gun_view_time}, {"gun_eye_time", &t.gun_eye_time}, {"fp_pitch_up", &t.fp_pitch_up}, {"fp_pitch_down", &t.fp_pitch_down}, {"aim_pitch_up", &t.aim_pitch_up},
                {"aim_pitch_down", &t.aim_pitch_down}, {"limit_time", &t.limit_time}, {"aim_reach_time", &t.aim_reach_time}, {"pose_margin", &t.pose_margin}};
            const char* at = tune;
            while (*at) {
                const char* end = std::strchr(at, ',');
                const std::size_t length = end ? std::size_t(end - at) : std::strlen(at);
                for (const auto& k : keys) {
                    const auto n = std::strlen(k.key);
                    if (length > n && !std::strncmp(at, k.key, n) && at[n] == '=') *k.value = float(std::atof(at + n + 1));
                }
                at += length; if (*at == ',') ++at;
            }
        }
        return t;
    }
};
struct ThirdPersonState {
    bool active{}, smoothed{};
    float yaw{}, pitch{};  // radians
    t::Vector eye{}, aim{}, pivot{};  // pivot: smoothed follow position (translation only)
    std::uint64_t imports_seen{};
    std::uint16_t previous_pressed{};
    float zoom{};  // added to the rig distance by the mouse wheel
    float shoulder{1.f}, shoulder_blend{1.f};  // target side (+1/-1) and its smoothed value
    // Glides (ThirdPerson::aim_blend, wall_return, head_smoothing); reset with the rig.
    bool glides_reset{true};
    float aim_blend{}, arm{};  // 0 walking .. 1 aiming; camera arm length allowed by walls
    t::Vector head_offset{};   // smoothed head minus actor position
    std::uint64_t shoulder_switches{}, face_frames{}, forward_frames{}, free_move_frames{}, ceiling_frames{}, held_frames{}, brief_selections{};
    std::uint32_t selection_frames{};
    bool first_person{}, view_initialised{};
    bool live{}, live_known{}, was_live{};  // the modern camera is switched on now (live_known: decided once)
    std::uint64_t view_switches{}, first_person_frames{}, strafe_frames{}, strafe_blocked{};
    std::uint64_t free_aim_frames{};
    // Follow camera and recentre.
    std::int64_t look_ms{};       // steady-clock ms of the last right-stick or mouse look
    bool recentring{}, have_last{};
    t::Vector last_position{};
    std::uint64_t follow_frames{};
    // Auto aim and steady free aim.
    bool was_aiming{}, lock_pending{}, locking{};
    std::uint32_t lock_target{};
    unsigned lock_wait{};
    t::Vector aim_origin{};       // the crosshair line's origin last frame (shoulder or eye)
    bool have_aim_origin{};
    int held_face{}, held_elevation{};
    bool have_held{};
    float aim_reach{};            // smoothed crosshair depth for free aim
    bool have_aim_reach{};
    int pose_stick{0x80};         // the arm's pose this aim (0x00 up, 0x80 level, 0xff down)
    bool have_pose{};
    float gun_view{};             // first person: 0..1, how far the eye is held to the gun hand
    t::Vector gun_eye{};          // that held eye, glided
    bool have_gun_eye{};
    std::uint8_t potshot_start{};  // Kevin's Pot-Shot countdown when the game's aim took over
    bool have_potshot_start{};
    // After a lock the game's own aim keeps the target (its shot, readjust and Pot-Shot as with
    // RB) until the player looks or moves; looked = free aim until the next target.
    bool looked_after_lock{}, target_live{};
    bool snapped{};  // this frame started the camera again (logged: snap=1)
    std::uint64_t locks{}, game_aim_frames{};
    // One aim (LT held): for the [NATIVE-ROOM-CAMERA-AIM] line when it ends.
    std::uint32_t aim_session_frames{}, aim_session_substates{}, aim_session_locks{}, aim_session_target{}, aim_session_game{};
    std::uint32_t aim_session_logs{};
    std::uint32_t settings_generation{};  // last applied reo::modern_settings::generation
    std::uint64_t frames{}, yielded{}, collisions{}, recentres{}, aim_frames{}, mouse_frames{};
};
constexpr float yaw_turn = 6.28318530718f / 65536.f;  // actor yaw units (measured)
constexpr float degrees = 0.01745329252f;

struct Event {
    unsigned op{};
    s::CameraViewport viewport{};
    s::CameraProjectionMatrices projection{};
    t::Matrix view{};
    s::CameraParameters parameters{};  // native: parameters at publication time
};
struct Mismatch { const char* field; unsigned index; std::uint32_t native, original; };
struct Counts {
    std::uint64_t calls{}, compared{}, mismatched{}, refused{}, native_completed{}, fallback{}, imports{},
        import_refused{}, no_records{}, unexpected_write_calls{};
    std::uint64_t refused_projection{}, refused_unavailable{}, refused_numeric{}, fixed_frames{};
    bool first_refusal_logged{};
};
struct WriteRange { std::uint32_t at{}; std::uint32_t mask{}; std::uint64_t hits{}; };  // 32-byte block, byte mask

class Guest {
public:
    Guest(std::uint8_t* ram) : ram_(ram) {}
    void read(std::uint32_t at, void* data, std::size_t bytes) const { access(at, data, bytes, false); }
    void write(std::uint32_t at, const void* data, std::size_t bytes) const {
        access(at, const_cast<void*>(data), bytes, true);
    }
    template <class T> T get(std::uint32_t at) const { T value{}; read(at, &value, sizeof value); return value; }
    template <class T> void put(std::uint32_t at, const T& value) const { write(at, &value, sizeof value); }
private:
    void access(std::uint32_t at, void* data, std::size_t bytes, bool writing) const {
        if (at >= PS2_SCRATCHPAD_BASE && at - PS2_SCRATCHPAD_BASE <= PS2_SCRATCHPAD_SIZE - bytes) {
            auto* pad = ps2GetScratchpadHostPtr();
            if (!pad) throw std::runtime_error("Room camera adapter: scratchpad unavailable");
            auto* p = pad + (at - PS2_SCRATCHPAD_BASE);
            if (writing) std::memcpy(p, data, bytes); else std::memcpy(data, p, bytes);
            return;
        }
        const auto physical = at & 0x1fffffffu;
        if (physical >= 0x02000000u || bytes > 0x02000000u - physical)
            throw std::runtime_error("Room camera adapter: guest range refused");
        if (writing) reo_source_instrumentation::copyBytesForBank(ram_, ram_ + physical, data, bytes);
        else reo_source_instrumentation::copyBytesForBank(ram_, data, ram_ + physical, bytes);
    }
    std::uint8_t* ram_;
};

class Binding;
Binding* binding = nullptr;           // one runtime per process
thread_local std::vector<Event>* recording = nullptr;  // original 0x1AF780 observations (shadow)

// REO_CAMERA_PROFILE=1: where the modern camera hook's host time goes, every 600 native frames
// ([CAMERA-PROFILE] averages in ms; segment = the game's room-geometry test o2 0x5795E0).
struct CameraProfile {
    const bool on = [] { const char* v = std::getenv("REO_CAMERA_PROFILE"); return v && v[0] == '1'; }();
    double hook = 0, evaluate = 0, third_person = 0, segment = 0, replay = 0, outputs = 0;
    std::uint64_t frames = 0, segments = 0;
    void report() {
        if (!on || ++frames % 600) return;
        const double n = 600.0;
        std::fprintf(stderr, "[CAMERA-PROFILE] frames=%llu hook=%.3f evaluate=%.3f third_person=%.3f segment=%.3f "
                     "(%.1f tests/frame) replay=%.3f outputs=%.3f\n", (unsigned long long)frames, hook / n, evaluate / n,
                     third_person / n, segment / n, double(segments) / n, replay / n, outputs / n);
        hook = evaluate = third_person = segment = replay = outputs = 0; segments = 0;
    }
};
CameraProfile camera_profile;
struct ProfileSpan {
    double* slot;
    std::chrono::steady_clock::time_point start;
    explicit ProfileSpan(double& s) : slot(camera_profile.on ? &s : nullptr) { if (slot) start = std::chrono::steady_clock::now(); }
    ~ProfileSpan() { if (slot) *slot += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count(); }
};

class Binding final {
public:
    class Sink final : public s::CameraDisplaySink {
    public:
        explicit Sink(Binding& owner) : owner_(owner) {}
        void viewport(const s::CameraViewport& value, const s::CameraProjectionMatrices& matrices) override {
            Event e; e.op = op_viewport; e.viewport = value; e.projection = matrices; e.parameters = owner_.parameters;
            owner_.events.push_back(e);
        }
        void view(const t::Matrix& matrix) override {
            Event e; e.op = op_view; e.view = matrix; e.parameters = owner_.parameters;
            owner_.events.push_back(e);
        }
    private:
        Binding& owner_;
    };

    Binding(PS2Runtime& runtime, Mode mode) : mode(mode), runtime(&runtime), ram(runtime.memory().getRDRAM()) {
        w::Profile profile; profile.layouts.push_back({});
        world = std::make_unique<w::World>(profile, std::make_shared<w::Session>());
        for (unsigned i = 0; i < primary_actors; ++i) {
            auto actor = std::make_unique<w::Actor>(); actor->active = true; actor->slot = std::uint8_t(i);
            if (!world->spawn_primary(i, std::move(actor)).id) throw std::runtime_error("Room camera adapter: actor setup");
        }
        if (mode == Mode::shadow_writes) { before.resize(0x02000000u); renderer_before.resize(0x02000000u); }
    }

    Mode mode;
    PS2Runtime* runtime;
    std::uint8_t* ram;
    std::recursive_mutex operation;
    std::atomic<bool> stopped{};bool emitted{};
    void request_stop() noexcept { stopped.store(true); }
    void join_dump() noexcept { request_stop(); std::lock_guard lock(operation); if (!emitted) { emitted = true; dump(); } }
    Counts counts;
    std::array<Mismatch, 24> mismatches{};
    std::uint64_t mismatch_rows{};
    std::vector<WriteRange> unexpected;
    std::vector<std::uint8_t> before, renderer_before;
    std::vector<std::uint32_t> renderer_blocks;
    static constexpr std::uint32_t watch_at = 0x2b0800, watch_bytes = 0x100;
    std::array<std::uint8_t, watch_bytes> watch_after{};bool watch_valid{};
    std::uint64_t watch_changed_between_calls{}, watch_checks{};  // 32-byte blocks written inside 0x1AF780 this call

    std::shared_ptr<const s::RoomCameraRecords> records;
    bool records_installed{};
    std::unique_ptr<w::World> world;
    s::SequenceControl sequences;
    s::CameraParameters parameters;
    s::CameraDisplayState display;
    s::SceneModels models{s::SceneModelState{}, s::RoomModelRemap{}};
    s::CameraProjectionContext projection{};
    ThirdPerson third_person = ThirdPerson::from_environment();
    ThirdPersonState tps;
    std::uint64_t tps_samples{};
    std::int8_t display_mode{};
    std::size_t model_count{};
    std::vector<Event> events;
    Sink sink{*this};

    void mismatch(const char* field, unsigned index, std::uint32_t native, std::uint32_t original) {
        if (mismatch_rows < mismatches.size()) mismatches[mismatch_rows] = {field, index, native, original};
        ++mismatch_rows;
    }

    // Guest -> native. False when the guest state is outside what native owns.
    bool project(const Guest& g) {
        if (!records) return false;
        if (!records_installed) {
            sequences.install_camera_records(records, 0); records_installed = true; have_native_state = false;
        }
        std::array<std::uint8_t, 0x34> h{};
        g.read(header_at, h.data(), h.size());
        auto state = sequences.snapshot();
        const auto u16 = [&](unsigned o) { std::uint16_t v; std::memcpy(&v, h.data() + o, 2); return v; };
        const auto u32 = [&](unsigned o) { std::uint32_t v; std::memcpy(&v, h.data() + o, 4); return v; };
        const auto f32 = [&](unsigned o) { float v; std::memcpy(&v, h.data() + o, 4); return v; };
        state.initialized = h[0]; state.count = std::bit_cast<std::int8_t>(h[1]); state.restart_byte = h[2];
        state.condition_id = h[3]; state.selection_changed = h[4]; state.selected_id = h[5]; state.selection = u16(6);
        state.camera_progress = {f32(8), f32(12)}; state.camera_target = {f32(16), f32(20)};
        const auto previous = u32(0x18);
        if (!previous) state.previous_camera.reset();
        else {
            if (previous < records_at || (previous - records_at) % stride || (previous - records_at) / stride >= record_count)
                return false;
            state.previous_camera = std::uint8_t((previous - records_at) / stride);
        }
        state.view_masks.first = u32(0x1c); state.view_masks.second = u32(0x20);
        state.actor = h[0x24]; state.phase = h[0x25]; state.progress = h[0x26];
        if (state.count > std::int8_t(record_count)) return false;
        for (unsigned i = 0; i < record_count; ++i) {
            state.active[i] = g.get<std::uint8_t>(records_at + stride * i);
            state.camera_anchors[i] = g.get<t::Vector>(records_at + stride * i + 0x1c);
        }
        if (persistent_state && have_native_state) {
            // Native-owned: written only by the room camera itself (5BED30 and its
            // helpers 5BF1F0/5BF300/5BF7B0); keep the native values.
            const auto& owned_state = sequences.snapshot();
            state.condition_id = owned_state.condition_id;
            state.selection_changed = owned_state.selection_changed;
            state.camera_progress = owned_state.camera_progress;
            state.camera_target = owned_state.camera_target;
            state.previous_camera = owned_state.previous_camera;
            state.progress = owned_state.progress;
            state.camera_anchors = owned_state.camera_anchors;
            ++persistent_calls;
        }
        if (!sequences.restore(state)) return false;

        parameters.pose.eye = g.get<t::Vector>(params_at);
        parameters.pose.aim = g.get<t::Vector>(params_at + 0x0c);
        parameters.offset = g.get<t::Vector>(params_at + 0x18);
        parameters.pose.up = g.get<t::Vector>(params_at + 0x24);
        parameters.secondary_up = g.get<t::Vector>(params_at + 0x30);
        parameters.distance = g.get<float>(params_at + 0x3c);
        parameters.far_plane = g.get<float>(params_at + 0x40);
        parameters.near_plane = g.get<float>(params_at + 0x44);
        parameters.lens = g.get<float>(params_at + 0x48);
        parameters.pitch = g.get<std::uint32_t>(params_at + 0x4c);
        parameters.yaw = g.get<std::uint32_t>(params_at + 0x50);
        parameters.pose.roll = g.get<std::uint32_t>(params_at + 0x54);

        display.viewport = g.get<s::CameraViewport>(viewport_at);
        display.projection = {g.get<t::Matrix>(perspective_at), g.get<t::Matrix>(scaled_at),
                              g.get<t::Matrix>(first_composite_at), g.get<t::Matrix>(second_composite_at)};
        display.view = g.get<t::Matrix>(view_at);
        projection.horizontal_extent = g.get<float>(horizontal_at);
        projection.vertical_extent = g.get<float>(vertical_at);
        projection.width = g.get<float>(width_at);
        projection.height = g.get<float>(height_at);
        projection.first_transform = g.get<t::Matrix>(first_transform_at);
        projection.second_transform = g.get<t::Matrix>(second_transform_at);
        display_mode = g.get<std::int8_t>(mode_at);

        for (unsigned i = 0; i < 128; ++i) models.mark_slot_byte(std::uint8_t(i), g.get<std::uint8_t>(visibility_at + i));
        model_count = g.get<std::uint16_t>(model_count_at);

        if (state.actor < primary_actors) {
            const auto p = g.get<t::Vector>(actors_at + actor_stride * state.actor + actor_position);
            world->primary(state.actor)->position = {p.x, p.y, p.z};
        }
        auto& session = world->session();
        session.resource_hide_selected = g.get<std::uint8_t>(hide_at);
        session.resource_hide_others = g.get<std::uint8_t>(hide_at + 1);
        session.resource_hide_remaining = {g.get<std::uint8_t>(hide_at + 2), g.get<std::uint8_t>(hide_at + 3)};
        return true;
    }

    // Phase 2 (REO_NATIVE_ROOM_CAMERA_STATE=native): the camera's own header state
    // persists natively between calls; only fields other recompiled code writes
    // are read back from guest memory. Guest memory is then a mirror of the
    // native-owned fields (written by write_outputs, compared in shadow mode).
    bool persistent_state = [] {
        const char* v = std::getenv("REO_NATIVE_ROOM_CAMERA_STATE");
        return v && !std::strcmp(v, "native");
    }();
    bool have_native_state{};
    std::uint64_t persistent_calls{};

    s::RoomCameraStatus run_native(std::int8_t fog_selected, s::Fog& fog) {
        (void)fog_selected;
        events.clear();
        s::CameraDisplayBinding bound{display_mode, projection, display, sink};
        s::RoomCamera camera(sequences, parameters);
        return camera.update(*world, models, model_count, fog, bound);
    }

    // Header/output bytes native writes, in guest form.
    void write_outputs(const Guest& g, const s::Fog& fog) {
        const auto& state = sequences.snapshot();
        g.put<std::uint8_t>(header_at + 3, state.condition_id);
        g.put<std::uint8_t>(header_at + 4, state.selection_changed);
        g.put<std::uint8_t>(header_at + 0x26, state.progress);
        g.put(header_at + 8, state.camera_progress);
        g.put(header_at + 16, state.camera_target);
        g.put<std::uint32_t>(header_at + 0x18, state.previous_camera ? records_at + stride * *state.previous_camera : 0u);
        if (state.view_masks.first) g.put<std::uint32_t>(header_at + 0x1c, *state.view_masks.first);
        if (state.view_masks.second) g.put<std::uint32_t>(header_at + 0x20, *state.view_masks.second);
        for (unsigned i = 0; i < record_count; ++i) g.put(records_at + stride * i + 0x1c, state.camera_anchors[i]);
        const auto& visibility = models.state().visibility;
        g.write(visibility_at, visibility.data(), visibility.size());
        const auto& session = world->session();
        g.put<std::uint8_t>(hide_at, session.resource_hide_selected);
        g.put<std::uint8_t>(hide_at + 1, session.resource_hide_others);
        g.put<std::uint8_t>(hide_at + 2, session.resource_hide_remaining[0]);
        g.put<std::uint8_t>(hide_at + 3, session.resource_hide_remaining[1]);
        g.put<std::int8_t>(fog_selected_at, fog.state().selected);
        if (const auto word = selection_word_value(g)) g.put<std::uint16_t>(header_at + 0x2c, *word);
        write_parameters(g, parameters);
    }
    // File #2 only: high half of the chosen record's +0x194 word (header +0x2C).
    std::optional<std::uint16_t> selection_word_value(const Guest& g) const {
        if constexpr (!selection_word) return std::nullopt;
        const auto chosen = sequences.snapshot().condition_id;
        if (chosen >= record_count) return std::nullopt;
        return std::uint16_t(g.get<std::uint32_t>(records_at + stride * chosen + 0x194) >> 16);
    }
    static void write_parameters(const Guest& g, const s::CameraParameters& p) {
        g.put(params_at, p.pose.eye); g.put(params_at + 0x0c, p.pose.aim); g.put(params_at + 0x18, p.offset);
        g.put(params_at + 0x24, p.pose.up); g.put(params_at + 0x30, p.secondary_up);
        g.put(params_at + 0x3c, p.distance); g.put(params_at + 0x40, p.far_plane); g.put(params_at + 0x44, p.near_plane);
        g.put(params_at + 0x48, p.lens); g.put(params_at + 0x4c, p.pitch); g.put(params_at + 0x50, p.yaw);
        g.put(params_at + 0x54, p.pose.roll);
    }

    template <class T> void same(const char* field, unsigned index, const T& native, const T& original, bool& ok) {
        static_assert(std::is_trivially_copyable_v<T>);
        if (std::memcmp(&native, &original, sizeof(T)) == 0) return;
        ok = false;
        // First differing 32-bit word, for the report.
        std::array<std::uint32_t, (sizeof(T) + 3) / 4> a{}, b{};
        std::memcpy(a.data(), &native, sizeof(T)); std::memcpy(b.data(), &original, sizeof(T));
        unsigned word = 0; while (word < a.size() && a[word] == b[word]) ++word;
        mismatch(field, index * 100 + word, a[word], b[word]);
    }

    bool compare(const Guest& g, const s::Fog& fog, const std::vector<Event>& original_events) {
        bool ok = true;
        const auto& state = sequences.snapshot();
        same("condition_id", 0, state.condition_id, g.get<std::uint8_t>(header_at + 3), ok);
        same("selection_changed", 0, state.selection_changed, g.get<std::uint8_t>(header_at + 4), ok);
        same("progress", 0, state.progress, g.get<std::uint8_t>(header_at + 0x26), ok);
        same("camera_progress", 0, state.camera_progress, g.get<std::array<float, 2>>(header_at + 8), ok);
        same("camera_target", 0, state.camera_target, g.get<std::array<float, 2>>(header_at + 16), ok);
        same("previous_camera", 0, state.previous_camera ? records_at + stride * *state.previous_camera : 0u,
             g.get<std::uint32_t>(header_at + 0x18), ok);
        // Projected from guest every call, so both always hold a value here.
        same("view_mask_first", 0, state.view_masks.first.value_or(0xdeadbeefu), g.get<std::uint32_t>(header_at + 0x1c), ok);
        same("view_mask_second", 0, state.view_masks.second.value_or(0xdeadbeefu), g.get<std::uint32_t>(header_at + 0x20), ok);
        for (unsigned i = 0; i < record_count; ++i)
            same("anchor", i, state.camera_anchors[i], g.get<t::Vector>(records_at + stride * i + 0x1c), ok);
        for (unsigned i = 0; i < 128; ++i)
            same("visibility", i, models.state().visibility[i], g.get<std::uint8_t>(visibility_at + i), ok);
        const auto& session = world->session();
        same("hide_selected", 0, session.resource_hide_selected, g.get<std::uint8_t>(hide_at), ok);
        same("hide_others", 0, session.resource_hide_others, g.get<std::uint8_t>(hide_at + 1), ok);
        same("hide_remaining", 0, session.resource_hide_remaining[0], g.get<std::uint8_t>(hide_at + 2), ok);
        same("hide_remaining", 1, session.resource_hide_remaining[1], g.get<std::uint8_t>(hide_at + 3), ok);
        same("fog_selected", 0, fog.state().selected, g.get<std::int8_t>(fog_selected_at), ok);
        if (const auto word = selection_word_value(g))
            same("selection_word", 0, *word, g.get<std::uint16_t>(header_at + 0x2c), ok);
        same("eye", 0, parameters.pose.eye, g.get<t::Vector>(params_at), ok);
        same("aim", 0, parameters.pose.aim, g.get<t::Vector>(params_at + 0x0c), ok);
        same("offset", 0, parameters.offset, g.get<t::Vector>(params_at + 0x18), ok);
        same("up", 0, parameters.pose.up, g.get<t::Vector>(params_at + 0x24), ok);
        same("secondary_up", 0, parameters.secondary_up, g.get<t::Vector>(params_at + 0x30), ok);
        same("distance", 0, parameters.distance, g.get<float>(params_at + 0x3c), ok);
        same("far_plane", 0, parameters.far_plane, g.get<float>(params_at + 0x40), ok);
        same("near_plane", 0, parameters.near_plane, g.get<float>(params_at + 0x44), ok);
        same("lens", 0, parameters.lens, g.get<float>(params_at + 0x48), ok);
        same("pitch", 0, parameters.pitch, g.get<std::uint32_t>(params_at + 0x4c), ok);
        same("yaw", 0, parameters.yaw, g.get<std::uint32_t>(params_at + 0x50), ok);
        same("roll", 0, parameters.pose.roll, g.get<std::uint32_t>(params_at + 0x54), ok);
        if (events.size() != original_events.size()) {
            ok = false; mismatch("event_count", 0, std::uint32_t(events.size()), std::uint32_t(original_events.size()));
        } else {
            for (unsigned i = 0; i < events.size(); ++i) {
                const auto& a = events[i]; const auto& b = original_events[i];
                same("event_op", i, a.op, b.op, ok);
                if (a.op != b.op) continue;
                if (a.op == op_viewport) {
                    same("event_viewport", i, a.viewport, b.viewport, ok);
                    same("event_perspective", i, a.projection.perspective, b.projection.perspective, ok);
                    same("event_scaled", i, a.projection.scaled, b.projection.scaled, ok);
                    same("event_first_composite", i, a.projection.first_composite, b.projection.first_composite, ok);
                    same("event_second_composite", i, a.projection.second_composite, b.projection.second_composite, ok);
                } else {
                    same("event_view", i, a.view, b.view, ok);
                }
            }
        }
        return ok;
    }

    // Renderer command through the original, as 375650/375920 call it.
    void provider(R5900Context* ctx, unsigned op) {
        [[maybe_unused]] auto* rdram = ram;  // SDK context-write bank macros
        const auto saved = *ctx;
        const auto sp = GPR_U32(ctx, 29);
        if (sp < 0x100 || (sp & 15)) throw std::runtime_error("Room camera adapter: provider stack refused");
        SET_GPR_U32(ctx, 29, sp - 0x40); SET_GPR_U32(ctx, 31, camera_entry);
        SET_GPR_U32(ctx, 4, op); ctx->pc = renderer_command; ctx->in_delay_slot = false;
        try {
            original_renderer(ram, ctx, runtime);
            if (ctx->pc != camera_entry || ctx->in_delay_slot)
                throw std::runtime_error("Room camera adapter: renderer command did not return");
        } catch (...) { *ctx = saved; throw; }
        *ctx = saved;
    }

    // Game segment test against room geometry (o2 0x5795E0): a0 start, a1 end,
    // a2 out point, a3 out normal, t0/t1 filters, t2 out type; v0 = any hit.
    // Filters -1/0 as the actor surface probe at o2 0x623884 passes them.
    bool segment(R5900Context* ctx, const Guest& g, t::Vector start, t::Vector end, t::Vector& hit) {
        [[maybe_unused]] auto* rdram = ram;  // SDK context-write bank macros
        ProfileSpan timed(camera_profile.segment); camera_profile.segments += camera_profile.on;
        const auto saved = *ctx;
        const auto sp = GPR_U32(ctx, 29);
        if (sp < 0x400 || (sp & 15)) return false;
        const std::uint32_t frame = (sp - 0x200) & ~15u;
        const std::uint32_t a = frame + 0x40, b = frame + 0x50, out = frame + 0x60, normal = frame + 0x70, type = frame + 0x80;
        g.put(a, start); g.put(b, end);
        SET_GPR_U32(ctx, 29, frame); SET_GPR_U32(ctx, 31, camera_entry);
        SET_GPR_U32(ctx, 4, a); SET_GPR_U32(ctx, 5, b); SET_GPR_U32(ctx, 6, out); SET_GPR_U32(ctx, 7, normal);
        SET_GPR_U32(ctx, 8, 0xffffffffu); SET_GPR_U32(ctx, 9, 0); SET_GPR_U32(ctx, 10, type);
        ctx->pc = segment_entry; ctx->in_delay_slot = false;
        bool any = false;
        try {
            original_segment(ram, ctx, runtime);
            if (ctx->pc != camera_entry || ctx->in_delay_slot) throw std::runtime_error("segment test did not return");
            any = GPR_U32(ctx, 2) != 0;
            if (any) hit = g.get<t::Vector>(out);
        } catch (...) { *ctx = saved; throw; }
        *ctx = saved;
        return any;
    }

    // World position of one joint of the character's skeleton, if the model table is ready.
    static std::optional<t::Vector> joint_position(const Guest& g, std::uint32_t actor, unsigned index) {
        const auto model = g.get<std::uint32_t>(actor + actor_model) & 0x1fffffffu;
        if (model < 0x100000u || model >= 0x1f00000u) return std::nullopt;
        const auto joint = g.get<std::uint32_t>(model + world_joint_table + index * 4) & 0x1fffffffu;
        if (joint < 0x100000u || joint >= 0x1f00000u) return std::nullopt;
        return g.get<t::Vector>(joint + joint_translation);
    }

    // Whether the character's equipped item is a firearm (runtime/input/hud.h has the tables):
    // only a gun's barrel is the hand's axis; knives, pipes and empty hands keep the game's pose.
    static bool holds_firearm(const Guest& g, std::uint32_t actor) {
#if defined(REO_GAME_FILE2)
        (void)g; (void)actor;
        return false;  // File #2's item tables are not mapped yet
#else
        const unsigned id = g.get<std::uint8_t>(actor + 0xc7c);
        if (!id) return false;
        const std::uint32_t row = 0x3c5630u + id * 60u;
        if (g.get<std::uint8_t>(row) != 1 || g.get<std::uint16_t>(row + 2) != id) return false;
        const unsigned index = g.get<std::uint8_t>(row + 0x2b);
        if (index >= 129) return false;
        const std::uint32_t info = 0x74bb50u + index * 24u;
        return g.get<std::uint16_t>(info + 18) == g.get<std::uint16_t>(row + 6) &&
               (g.get<std::uint32_t>(info) & 0x100005u) == 0x100001u;
#endif
    }

    // One basis row (0-2) of a joint's world matrix.
    static std::optional<t::Vector> joint_axis(const Guest& g, std::uint32_t actor, unsigned index, unsigned row) {
        const auto model = g.get<std::uint32_t>(actor + actor_model) & 0x1fffffffu;
        if (model < 0x100000u || model >= 0x1f00000u) return std::nullopt;
        const auto joint = g.get<std::uint32_t>(model + world_joint_table + index * 4) & 0x1fffffffu;
        if (joint < 0x100000u || joint >= 0x1f00000u) return std::nullopt;
        return g.get<t::Vector>(joint + row * 16);
    }

    t::Vector pose_head(const Guest& g, std::uint32_t actor, t::Vector position) const {
        // Both games use this model slot and world joint in their model-height update.
        const auto model = g.get<std::uint32_t>(actor + actor_model) & 0x1fffffffu;
        if (model >= 0x100000u && model <= 0x02000000u - head_joint_pointer - sizeof(std::uint32_t)) {
            const auto joint = g.get<std::uint32_t>(model + head_joint_pointer) & 0x1fffffffu;
            if (joint >= 0x100000u && joint <= 0x02000000u - joint_translation - sizeof(t::Vector)) {
                const auto head = g.get<t::Vector>(joint + joint_translation);
                const float y = head.y - position.y;
                if (y >= -25.f && y <= 260.f &&
                    std::hypot(head.x - position.x, head.z - position.z) <= 230.f)
                    return head;
            }
        }
        // The model table can be empty during room changes or before the first pose.
        return {position.x, position.y + standing_head_height, position.z};
    }

    // Test both directions because the room query can reject back-facing surfaces.
    // Project the contact onto the tested segment so each ray can shorten the same arm.
    float camera_ray(R5900Context* ctx, const Guest& g, t::Vector start, t::Vector end) {
        const t::Vector arm{end.x - start.x, end.y - start.y, end.z - start.z};
        const float length_sq = arm.x * arm.x + arm.y * arm.y + arm.z * arm.z;
        if (length_sq < 1.f) return 1.f;
        const auto fraction = [&](t::Vector hit) {
            const float length_along = ((hit.x - start.x) * arm.x + (hit.y - start.y) * arm.y +
                                        (hit.z - start.z) * arm.z) / length_sq;
            return std::isfinite(length_along) && length_along >= -0.01f && length_along <= 1.f
                ? std::max(0.f, length_along) : 1.f;
        };
        t::Vector hit{};
        const float front = segment(ctx, g, start, end, hit) ? fraction(hit) : 1.f;
        const float back = segment(ctx, g, end, start, hit) ? fraction(hit) : 1.f;
        return std::min(front, back);
    }

    // Whether the modern camera draws this frame: its hooks are installed and the player has it
    // switched on (launcher: Controls > Camera; in game: PAUSE > RB > Camera). Switched off, the
    // game's own camera runs untouched and everything the modern camera asked for is let go.
    bool camera_live() {
        auto& tp = third_person;
        if (!tp.enabled) return false;
        if (!tps.live_known) { tps.live_known = true; tps.live = !tp.start_fixed; tps.settings_generation = 0; }
        // The in-game Modern settings panel (runtime/input/modern_settings.h): the same values the
        // launcher turns into REO_CAMERA_TPS (launcher/ModernCamera.cs), applied live.
        if (const auto generation = reo::modern_settings::generation.load(std::memory_order_relaxed);
            generation != tps.settings_generation) {
            tps.settings_generation = generation;
            const auto v = reo::modern_settings::get();
            tp.distance = float(v.distance);
            tp.side = float(v.left ? -v.shoulder : v.shoulder);
            tp.aim_side = v.left ? -50.f : 50.f;
            tp.pivot = float(v.height); tp.aim_pivot = float(v.height + 5);
            tp.fov = float(v.fov); tp.aim_fov = float(v.aim_fov);
            tp.follow = v.follow ? 1.f : 0.f; tp.strafe = v.move_aiming ? 1.f : 0.f;
            tp.crosshair = v.crosshair ? 1.f : 0.f; tp.invert_y = v.invert_y ? 1.f : 0.f;
            tp.yaw_speed = 4.f * float(v.stick) / 100.f; tp.pitch_speed = 3.f * float(v.stick) / 100.f;
            tp.mouse_sens = 0.06f * float(v.mouse) / 100.f;
            tp.auto_aim = v.auto_aim ? 1.f : 0.f;
            if (v.first_person != tps.first_person) { tps.first_person = v.first_person; tps.smoothed = false; ++tps.view_switches; }
            if (generation != 0) tps.live = v.camera;
        }
        if (tps.live != tps.was_live) {
            tps.was_live = tps.live;
            reo_pad_tap::consume_right_stick.store(tps.live);
            if (tp.mouse) ps2HostSetMouseLook(tps.live);
            if (!tps.live) {
                tps.active = false; tps.smoothed = false; tps.view_initialised = true;
                hide_actor.store(0); free_aim_ms.store(0);
                reo::performance::request_crosshair(false); reo_pad_tap::set_aim_left(-1);
                reo::performance::warp::clear();
            }
            std::fprintf(stderr, "[NATIVE-ROOM-CAMERA-LIVE] %s\n", tps.live ? (tps.first_person ? "first" : "third") : "fixed");
        }
        return tps.live;
    }

    void third_person_override(const Guest& g, R5900Context* ctx) {
        auto& tp = third_person;
        if (!tp.enabled && !tp.log) return;
        if (tp.enabled && !camera_live()) return;
        const auto& state = sequences.snapshot();
        const auto actor = state.actor;
        if (actor >= primary_actors) return;
        const auto base = actors_at + actor_stride * actor;
        const auto position = g.get<t::Vector>(base + actor_position);
        const auto actor_angle = float(g.get<std::int16_t>(base + actor_yaw)) * yaw_turn;
        const bool log_sample = tp.log && (tps_samples++ % 15) == 0;
        if (log_sample && !tp.enabled)
            std::fprintf(stderr, "[NATIVE-ROOM-CAMERA-TPS] actor=%u pos=%.1f,%.1f,%.1f actor_yaw=%.1f cam_yaw=%.1f cam_pitch=%.1f active=%d eye=%.1f,%.1f,%.1f aim=%.1f,%.1f,%.1f\n",
                         unsigned(actor), position.x, position.y, position.z, actor_angle / degrees, tps.yaw / degrees,
                         tps.pitch / degrees, int(tps.active), parameters.pose.eye.x, parameters.pose.eye.y,
                         parameters.pose.eye.z, parameters.pose.aim.x, parameters.pose.aim.y, parameters.pose.aim.z);
        if (!tp.enabled) return;

        int mouse_dx = 0, mouse_dy = 0, wheel = 0;
        const bool mouse_captured = tp.mouse && ps2HostTakeMouseDelta(&mouse_dx, &mouse_dy, &wheel);
        // Scripted selections (doors, events, notifications) keep the game's camera, but
        // only once they last: a selection flag held for a few frames while walking past
        // a trigger zone would otherwise flash the room's fixed angle (flicker).
        if (state.selection != 0) ++tps.selection_frames;
        else {
            if (tps.selection_frames > 0 && float(tps.selection_frames) < tp.yield_delay) ++tps.brief_selections;
            tps.selection_frames = 0;
        }
        if (state.selection != 0 && float(tps.selection_frames) >= tp.yield_delay) {
            tps.active = false; tps.smoothed = false; ++tps.yielded;
            hide_actor.store(0);
            reo::performance::request_crosshair(false); reo_pad_tap::set_aim_left(-1);
            reo::performance::warp::clear();
            return;
        }
        if (!tps.view_initialised) { tps.first_person = tp.first_person; tps.view_initialised = true; }
        const auto pad = reo_pad_tap::latest();
        const auto pressed_now = std::uint16_t(pad.pressed & ~tps.previous_pressed);
        tps.previous_pressed = pad.pressed;
        if (!tps.active || tps.imports_seen != counts.imports) {
            tps.active = true; tps.smoothed = false; tps.imports_seen = counts.imports;
            tps.yaw = actor_angle; tps.pitch = tp.pitch * degrees;
            tps.glides_reset = true;
        }
        if (pressed_now & reo_pad_tap::R3) {
            if (tp.r3 != 0.f) { tps.shoulder = -tps.shoulder; ++tps.shoulder_switches; }
            else { tps.recentring = true; ++tps.recentres; }  // camera behind you (glides, recentre_time)
        }
        // The camera glides to the other shoulder over a few frames.
        tps.shoulder_blend += (tps.shoulder - tps.shoulder_blend) * 0.35f;
        if (std::fabs(tps.shoulder - tps.shoulder_blend) < 0.01f) tps.shoulder_blend = tps.shoulder;
        // L3 switches between third and first person.
        if (pressed_now & reo_pad_tap::L3) {
            tps.first_person = !tps.first_person; tps.smoothed = false; ++tps.view_switches;
            reo::modern_settings::note_view(tps.first_person);  // the panel shows the current view
        }
        const auto axis = [](std::uint8_t v) {
            const float x = (float(v) - 128.f) / 127.f;
            const float dead = 0.18f;
            if (std::fabs(x) < dead) return 0.f;
            return std::copysign((std::fabs(x) - dead) / (1.f - dead), x);
        };
        // Screen right is -(cos yaw, 0, -sin yaw) (the presentation warp's basis, checked
        // against rendered frames), so looking right lowers the yaw.
        const float pitch_before = tps.pitch;
        tps.yaw -= tp.turn_sign * axis(pad.right_x) * tp.yaw_speed * degrees;
        tps.pitch += (tp.invert_y != 0.f ? -1.f : 1.f) * axis(pad.right_y) * tp.pitch_speed * degrees;
        if (mouse_captured) {
            tps.yaw -= tp.turn_sign * float(mouse_dx) * tp.mouse_sens * degrees;
            tps.pitch += (tp.invert_y != 0.f ? -1.f : 1.f) * float(mouse_dy) * tp.mouse_sens * degrees;
            tps.zoom = std::clamp(tps.zoom - float(wheel) / 120.f * tp.zoom_step, -150.f, 250.f);
            if (mouse_dx || mouse_dy) ++tps.mouse_frames;
        }
        // A look with the right stick (or camera keys) or the mouse holds the follow camera
        // off for look_hold seconds and cancels a recentre.
        const bool looking = axis(pad.right_x) != 0.f || axis(pad.right_y) != 0.f ||
                             (mouse_captured && (mouse_dx || mouse_dy));
        if (looking) { tps.look_ms = reo_pad_tap::steady_ms(); tps.recentring = false; }
        tps.pitch = std::clamp(tps.pitch, tp.pitch_min * degrees, tp.pitch_max * degrees);
        if (tps.yaw > 3.14159265f) tps.yaw -= 6.28318531f;
        if (tps.yaw < -3.14159265f) tps.yaw += 6.28318531f;

        const bool aiming = (pad.pressed & reo_pad_tap::R1) != 0;
        // Real time of this update: the game's frame step is 1 or 2 vblanks.
        const float frame_seconds = (g.get<std::uint8_t>(game_step_at) ? 2.f : 1.f) / 60.f;
        const auto glide = [frame_seconds](float seconds) {
            return seconds > 0.f ? 1.f - std::exp(-frame_seconds / seconds) : 1.f;
        };
        if (tps.glides_reset) tps.aim_blend = aiming ? 1.f : 0.f;
        tps.aim_blend += ((aiming ? 1.f : 0.f) - tps.aim_blend) * glide(tp.aim_blend);
        if (std::fabs((aiming ? 1.f : 0.f) - tps.aim_blend) < 0.002f) tps.aim_blend = aiming ? 1.f : 0.f;
        {
            // Ceiling and floor: a look stops at the limit; a pitch already past it (the view or
            // the aim just changed) eases back and the stick cannot push it further out.
            float low = tp.pitch_min, high = tp.pitch_max;
            if (tps.first_person) { low = std::max(low, -tp.fp_pitch_up); high = std::min(high, tp.fp_pitch_down); }
            if (aiming) { low = std::max(low, -tp.aim_pitch_up); high = std::min(high, tp.aim_pitch_down); }
            low *= degrees; high *= degrees;
            if (low > high) low = high;
            if (pitch_before >= low - 0.0001f && pitch_before <= high + 0.0001f) {
                tps.pitch = std::clamp(tps.pitch, low, high);
            } else {
                const float back = pitch_before + (std::clamp(pitch_before, low, high) - pitch_before) * glide(tp.limit_time);
                tps.pitch = pitch_before < low ? std::clamp(tps.pitch, back, high) : std::clamp(tps.pitch, low, back);
            }
        }
        const auto mix = [&](float walking, float aimed) { return walking + (aimed - walking) * tps.aim_blend; };
        constexpr float full_turn = 6.28318530718f;
        if (tps.recentring) {
            const float k = glide(tp.recentre_time);
            const float yaw_gap = std::remainder(actor_angle - tps.yaw, full_turn);
            const float pitch_gap = tp.pitch * degrees - tps.pitch;
            tps.yaw += yaw_gap * k; tps.pitch += pitch_gap * k;
            if (std::fabs(yaw_gap) < 0.5f * degrees && std::fabs(pitch_gap) < 0.5f * degrees) {
                tps.yaw = actor_angle; tps.pitch = tp.pitch * degrees; tps.recentring = false;
            }
        }
        // Auto aim: the game picks a target as the aim starts (and again on LB); the camera
        // glides onto it once, then the right stick aims freely.
        if (aiming && !tps.was_aiming) {
            tps.lock_pending = true; tps.lock_wait = 0; tps.lock_target = 0; tps.have_held = false;
            tps.have_aim_reach = false; tps.have_pose = false; tps.have_potshot_start = false;
        }
        if (!aiming) { tps.lock_pending = false; tps.locking = false; tps.lock_target = 0; }
        tps.target_live = false;
        if (aiming && looking) tps.looked_after_lock = true;
        if (aiming && tp.auto_aim != 0.f && tps.have_aim_origin) {
            const auto stance = g.get<std::uint8_t>(base + 8);
            const auto target = g.get<std::uint32_t>(base + actor_aim_target);
            const bool valid = target >= enemies_at && target < actors_at && (target - enemies_at) % enemy_stride == 0 &&
                               g.get<std::uint8_t>(target) != 0;
            if (stance == 2 || stance == 3) {
                if (valid && (tps.lock_pending || target != tps.lock_target)) {
                    tps.lock_target = target; tps.lock_pending = false; tps.locking = true; tps.looked_after_lock = false;
                    ++tps.locks; ++tps.aim_session_locks;
                } else if (tps.lock_pending && ++tps.lock_wait > 8) {
                    tps.lock_pending = false;  // nothing in range: free aim from where the camera looks
                }
            }
            tps.target_live = valid && target == tps.lock_target;
            // Glide onto the target, then keep the crosshair on it while the game aims.
            if (tps.target_live && (tps.locking || !tps.looked_after_lock)) {
                const auto at = g.get<t::Vector>(target + actor_position);
                const float dx = at.x - tps.aim_origin.x, dz = at.z - tps.aim_origin.z;
                const float dy = at.y + tp.lock_height - tps.aim_origin.y;
                const float want_yaw = std::atan2(dx, dz);
                const float want_pitch = std::clamp(-std::atan2(dy, std::max(std::hypot(dx, dz), 1.f)),
                                                    tp.pitch_min * degrees, tp.pitch_max * degrees);
                const float k = glide(tp.lock_time);
                const float yaw_gap = std::remainder(want_yaw - tps.yaw, full_turn);
                const float pitch_gap = want_pitch - tps.pitch;
                tps.yaw += yaw_gap * k; tps.pitch += pitch_gap * k;
                if (tps.locking && std::fabs(yaw_gap) < 0.3f * degrees && std::fabs(pitch_gap) < 0.3f * degrees) tps.locking = false;
            } else {
                tps.locking = false;
            }
        }
        if (aiming) {
            ++tps.aim_session_frames;
            tps.aim_session_substates |= 1u << (g.get<std::uint8_t>(base + 9) & 31u);
            if (tps.lock_target) tps.aim_session_target = tps.lock_target;
        } else if (tps.was_aiming) {
            if (tp.log && tps.aim_session_logs < 60) {
                ++tps.aim_session_logs;
                std::fprintf(stderr, "[NATIVE-ROOM-CAMERA-AIM] frames=%u game_aim=%u locks=%u target=%06x substates=%08x\n",
                             tps.aim_session_frames, tps.aim_session_game, tps.aim_session_locks, tps.aim_session_target, tps.aim_session_substates);
            }
            tps.aim_session_frames = tps.aim_session_substates = tps.aim_session_locks = tps.aim_session_target = tps.aim_session_game = 0;
        }
        tps.was_aiming = aiming;
        // Follow: moving the character (left stick or D-pad) swings the camera behind her.
        // Knockbacks and other moves without input do not; nor does walking toward the camera
        // (more than 135 degrees from its view), which would spin it round.
        bool moved = false;
        if (tps.have_last) {
            const float step = std::hypot(position.x - tps.last_position.x, position.z - tps.last_position.z);
            moved = step >= 0.3f && step < 800.f;
        }
        tps.last_position = position; tps.have_last = true;
        const bool steering = axis(pad.left_x) != 0.f || axis(pad.left_y) != 0.f ||
                              (pad.pressed & 0x00f0u) != 0;  // D-pad bits (pad2ButtonBit order)
        if (tp.follow != 0.f && moved && steering && !aiming && !tps.first_person && !tps.recentring &&
            float(reo_pad_tap::steady_ms() - tps.look_ms) > tp.look_hold * 1000.f) {
            const float gap = std::remainder(actor_angle - tps.yaw, full_turn);
            if (std::fabs(gap) < 135.f * degrees) { tps.yaw += gap * glide(tp.follow_time); ++tps.follow_frames; }
        }
        // The crosshair shows whenever the modern camera is active (third and first person).
        reo::performance::request_crosshair(tp.crosshair != 0.f);
        const float cp = std::cos(tps.pitch), sp = std::sin(tps.pitch);
        const t::Vector forward{std::sin(tps.yaw) * cp, -sp, std::cos(tps.yaw) * cp};
        const t::Vector flat{std::sin(tps.yaw), 0.f, std::cos(tps.yaw)};
        const t::Vector right{-std::cos(tps.yaw), 0.f, std::sin(tps.yaw)};  // screen right
        const auto add = [](t::Vector a, t::Vector b, float k) { return t::Vector{a.x + b.x * k, a.y + b.y * k, a.z + b.z * k}; };

        // Follow the animated pose, including when a crouch or fall leaves the
        // actor origin at floor level. Blend toward the upper body as it lowers.
        const auto pose = pose_head(g, base, position);
        const t::Vector offset{pose.x - position.x, pose.y - position.y, pose.z - position.z};
        if (tps.glides_reset) tps.head_offset = offset;
        else tps.head_offset = add(tps.head_offset, {offset.x - tps.head_offset.x, offset.y - tps.head_offset.y,
                                                     offset.z - tps.head_offset.z}, glide(tp.head_smoothing));
        const t::Vector head = add(position, tps.head_offset, 1.f);
        const float pose_drop = std::clamp(position.y + standing_head_height - head.y, 0.f, 145.f);
        const float horizontal_follow = std::clamp(pose_drop / 100.f, 0.f, 0.65f);
        const t::Vector pose_center{position.x + (head.x - position.x) * horizontal_follow,
                                    position.y, position.z + (head.z - position.z) * horizontal_follow};
        const float bottom = position.y + tp.floor;
        const float top = std::max(bottom, position.y + tp.ceiling);
        // Free aim holds the gun on the crosshair (aim_bones) only once the gun is up (stance 2,
        // substate 1: aim ready): the raise starts with the hand low, and turning the body or
        // following the hand with the eye during it would swoop at each new aim.
        {
            const bool ready = g.get<std::uint8_t>(base + 8) == 2 && g.get<std::uint8_t>(base + 9) == 1 && holds_firearm(g, base);
            tps.gun_view += ((ready && aiming ? 1.f : 0.f) - tps.gun_view) * glide(tp.gun_view_time);
            if (tps.glides_reset) tps.gun_view = ready && aiming ? 1.f : 0.f;
            aim_bone_weight = tps.gun_view;
        }
        const float lift = tps.first_person ? tp.eye_height + mix(0.f, tp.fp_aim_up) : mix(tp.pivot, tp.aim_pivot);
        const float target_y = std::clamp(position.y + lift - pose_drop, bottom, top);
        const t::Vector anchor{position.x, target_y, position.z};
        t::Vector eye{};
        if (tps.first_person) {
            const float ahead = tp.eye_ahead - mix(0.f, tp.fp_aim_back);
            const float side = mix(0.f, tp.fp_aim_side);
            eye = {head.x + flat.x * ahead + right.x * side, target_y, head.z + flat.z * ahead + right.z * side};
#if !defined(REO_GAME_FILE2)
            if (tp.aim_bones > 0.f && tps.aim_blend > 0.f) {
                // The drawn upper body turns about the chest until the gun points at the crosshair
                // (turn_upper_body). Hold the aiming eye at a fixed place behind, above and left of
                // that turned gun hand in the view's own frame, as modern games hold their weapon
                // view: the hands keep their place on screen as the camera looks up or down.
                const auto hand = joint_position(g, base, gun_hand_joint), chest = joint_position(g, base, chest_joint);
                const auto barrel = joint_axis(g, base, gun_hand_joint, 0);
                if (hand && chest && barrel && tps.gun_view > 0.001f && std::fabs(chest->y - position.y - 138.f) < 60.f) {
                    const t::Vector up_view{std::sin(tps.yaw) * sp, cp, std::cos(tps.yaw) * sp};  // screen up
                    const t::Vector to_eye = add(add(add(t::Vector{}, forward, -tp.fp_gun_back), up_view, tp.fp_gun_up), right, -tp.fp_gun_side);
                    const float reach = tps.have_aim_reach ? tps.aim_reach : tp.aim_min_reach;
                    t::Vector drawn_hand = *hand;
                    if (const auto turn = aim_turn({-barrel->x, -barrel->y, -barrel->z}, add(to_eye, forward, reach), tp.aim_bones, tps.gun_view))
                        drawn_hand = add(*chest, turned_by(*turn, {hand->x - chest->x, hand->y - chest->y, hand->z - chest->z}), 1.f);
                    const t::Vector held = add(drawn_hand, to_eye, 1.f);
                    // Glide it a little: a change of the game's arm pose moves the hand in a few frames.
                    if (!tps.have_gun_eye) { tps.gun_eye = held; tps.have_gun_eye = true; }
                    else tps.gun_eye = add(tps.gun_eye, {held.x - tps.gun_eye.x, held.y - tps.gun_eye.y, held.z - tps.gun_eye.z},
                                           glide(tp.gun_eye_time));
                    eye = add(eye, {tps.gun_eye.x - eye.x, tps.gun_eye.y - eye.y, tps.gun_eye.z - eye.z},
                              std::min(tps.aim_blend, tps.gun_view));
                } else {
                    tps.have_gun_eye = false;
                }
            }
#endif
            tps.aim_origin = eye; tps.have_aim_origin = true;
            tps.smoothed = false; tps.snapped = false;
            ++tps.first_person_frames;
        } else {
            const float distance = std::max(60.f, mix(tp.distance + tps.zoom, tp.aim_distance));
            const float side = mix(tp.side, tp.aim_side) * tps.shoulder_blend;
            const t::Vector target{pose_center.x, target_y, pose_center.z};
            tps.snapped = !tps.smoothed;  // starts again (after a scene, a view switch): no glide
            if (!tps.smoothed) { tps.pivot = target; tps.smoothed = true; }
            else {
                const float k = std::clamp(tp.smoothing, 0.f, 1.f);
                tps.pivot = {tps.pivot.x + (target.x - tps.pivot.x) * k, tps.pivot.y + (target.y - tps.pivot.y) * k,
                             tps.pivot.z + (target.z - tps.pivot.z) * k};
            }
            const t::Vector shoulder = add(tps.pivot, right, side);
            eye = add(shoulder, forward, -distance);
            tps.aim_origin = shoulder; tps.have_aim_origin = true;
            // Between the floor and the ceiling: slide in toward the pivot along the same
            // line of sight.
            const float limit = std::clamp(eye.y, bottom, top);
            if (limit != eye.y && std::fabs(eye.y - tps.pivot.y) > 1.f) {
                const float k = std::clamp((limit - tps.pivot.y) / (eye.y - tps.pivot.y), 0.f, 1.f);
                eye.x = tps.pivot.x + (eye.x - tps.pivot.x) * k;
                eye.z = tps.pivot.z + (eye.z - tps.pivot.z) * k;
                ++tps.ceiling_frames;
            }
            eye.y = limit;
        }
        // Sweep from the current actor position, since the smoothed pivot can
        // lag on the far side of a corner. Include the width of the near plane.
        const t::Vector arm{eye.x - anchor.x, eye.y - anchor.y, eye.z - anchor.z};
        constexpr float camera_clearance = 12.f;
        const float length = std::hypot(arm.x, arm.y, arm.z);
        const float padding = camera_clearance / std::max(length, 1.f);
        const auto probe = add(eye, arm, padding);
        float reach = 0.f;
        try {
            reach = std::min({camera_ray(ctx, g, anchor, probe),
                              camera_ray(ctx, g, anchor, add(probe, right, camera_clearance)),
                              camera_ray(ctx, g, anchor, add(probe, right, -camera_clearance))});
        } catch (...) {}  // Keep the eye on the actor's side if the room query is unavailable.
        const bool camera_blocked = reach < 1.f;
        if (camera_blocked) ++tps.collisions;
        // A wall moves the camera in at once; it glides back out once the wall is gone.
        const float allowed = camera_blocked ? std::max(0.f, reach * (1.f + padding) - padding) * length : length;
        if (tps.glides_reset || tps.first_person || allowed <= tps.arm) tps.arm = allowed;
        else tps.arm += (allowed - tps.arm) * glide(tp.wall_return);
        if (tps.arm < length - 0.01f) eye = add(anchor, arm, tps.arm / std::max(length, 1.f));
        tps.glides_reset = false;

        const float sx = axis(pad.left_x), sy = -axis(pad.left_y);  // sy > 0: forward
        // Move relative to the camera with a knee-height wall test (body radius).
        const auto camera_move = [&](float side, float ahead) {
            if (tp.strafe == 0.f || (side == 0.f && ahead == 0.f)) return;
            const float step = tp.strafe_speed / 30.f;
            t::Vector move{flat.x * ahead + right.x * side, 0.f, flat.z * ahead + right.z * side};
            const float length = std::sqrt(move.x * move.x + move.z * move.z);
            if (length > 1.f) { move.x /= length; move.z /= length; }
            const t::Vector knee{position.x, position.y + 50.f, position.z};
            const t::Vector probe = add(knee, move, step + tp.body_radius);
            t::Vector wall{};
            bool blocked = true;
            try { blocked = segment(ctx, g, knee, probe, wall); } catch (...) {}
            if (!blocked) {
                g.put(base + actor_position, add(position, move, step));
                ++tps.strafe_frames;
            } else ++tps.strafe_blocked;
        };
        const bool game_holds_target = aiming && tp.auto_aim != 0.f && tps.target_live && !tps.locking &&
                                       !tps.looked_after_lock && sx == 0.f && sy == 0.f;
        if (game_holds_target) {
            // Auto aim on target, stick and character still: the game's own aim (as the original R1).
            reo_pad_tap::set_aim_left(-1); free_aim_ms.store(0);
            tps.have_held = false; tps.have_aim_reach = false; tps.have_pose = false;
            ++tps.game_aim_frames; ++tps.aim_frames; ++tps.aim_session_game;
#if !defined(REO_GAME_FILE2)
            // Kevin's Pot-Shot belongs to the forward stance (RB): with LT the game's aim on a
            // locked target would charge it, and its stance change made the hands hop each time
            // the stick or camera handed the aim back. Hold the countdown (+0x10) where it started.
            if (g.get<std::uint8_t>(base + 0xb98) == 0) {  // character id 0: Kevin
                if (!tps.have_potshot_start) { tps.potshot_start = g.get<std::uint8_t>(base + 0x10); tps.have_potshot_start = true; }
                else g.put<std::uint8_t>(base + 0x10, tps.potshot_start);
            }
#endif
            if (tp.frames_log)
                std::fprintf(stderr, "[NATIVE-ROOM-CAMERA-AIM-FRAME] f=%llu mode=game cam_yaw=%.2f cam_pitch=%.2f actor_yaw=%.2f "
                             "target=%06x countdown=%u fp=%d\n", static_cast<unsigned long long>(tps.frames), tps.yaw / degrees,
                             tps.pitch / degrees, actor_angle / degrees, tps.lock_target,
                             unsigned(g.get<std::uint8_t>(base + 0x10)), int(tps.first_person));
        } else if (aiming) {
            // Measure the crosshair point from the gun so shots land under the
            // crosshair even when the camera is offset from the shoulder.
            t::Vector point = add(eye, forward, 3000.f);
            float hit_reach = 3000.f;
            try {
                t::Vector hit{};
                if (segment(ctx, g, eye, point, hit))
                    hit_reach = std::sqrt((hit.x - eye.x) * (hit.x - eye.x) + (hit.y - eye.y) * (hit.y - eye.y) +
                                          (hit.z - eye.z) * (hit.z - eye.z));
            } catch (...) {}
            hit_reach = std::max(hit_reach, tp.aim_min_reach);
            // Glide the inverse depth: the gun's angle off the camera line goes with 1 / depth,
            // so a crosshair moving from a near edge into open space turns the gun evenly.
            if (!tps.have_aim_reach) { tps.aim_reach = hit_reach; tps.have_aim_reach = true; }
            else tps.aim_reach = 1.f / (1.f / tps.aim_reach + (1.f / hit_reach - 1.f / tps.aim_reach) * glide(tp.aim_reach_time));
            point = add(eye, forward, tps.aim_reach);
            const t::Vector gun{pose_center.x, position.y + tp.gun_height - pose_drop, pose_center.z};
            const float aim_dx = point.x - gun.x, aim_dy = point.y - gun.y, aim_dz = point.z - gun.z;
            const float horizontal = std::hypot(aim_dx, aim_dz);
            const float face = horizontal > 1.f ? std::atan2(aim_dx, aim_dz) : tps.yaw;
            const float elevation = std::atan2(aim_dy, std::max(horizontal, 1.f));
            auto face_units = std::int16_t(std::lround(face / yaw_turn));
            int elevation_units = std::clamp(int(std::lround(elevation / yaw_turn)), -0x2000, 0x2000);
            // Steady aim: small crosshair changes (a still stick, the idle pose) keep the last aim.
            const int steady = int(tp.steady_aim * degrees / yaw_turn);
            const bool stepping = sx != 0.f || sy != 0.f;
            if (tps.have_held && !stepping && !tps.locking &&
                std::abs(int(std::int16_t(face_units - std::int16_t(tps.held_face)))) <= steady &&
                std::abs(elevation_units - tps.held_elevation) <= steady) {
                face_units = std::int16_t(tps.held_face); elevation_units = tps.held_elevation;
            } else {
                tps.held_face = face_units; tps.held_elevation = elevation_units; tps.have_held = true;
            }
            const float elevation_degrees = elevation / degrees;
            // The game's aim charges a power shot (Kevin's Pot-Shot) only while the elevation rests
            // on one of its three poses; the exact camera elevation here never does, so free aim
            // has no Pot-Shot (RB, the game's own aim, has). Snapping a steady aim onto the level
            // pose made the hands hop in first person each time the aim settled or moved.
            g.put<std::int16_t>(base + actor_yaw, face_units);
            free_aim_units.store(elevation_units); free_aim_yaw.store(face_units); free_aim_actor.store(base);
            free_aim_point = point;
            free_aim_ms.store(reo_pad_tap::steady_ms());
            // The game's three aim poses (the shot itself uses the exact elevation): the nearest at
            // the start of an aim, then a change only pose_margin degrees past the limit.
            const float up_limit = -tp.aim_up, down_limit = -tp.aim_down, margin = tps.have_pose ? tp.pose_margin : 0.f;
            int pose_stick = tps.have_pose ? tps.pose_stick : 0x80;
            if (pose_stick == 0x00) { if (elevation_degrees < up_limit - margin) pose_stick = elevation_degrees < down_limit ? 0xff : 0x80; }
            else if (pose_stick == 0xff) { if (elevation_degrees > down_limit + margin) pose_stick = elevation_degrees > up_limit ? 0x00 : 0x80; }
            else if (elevation_degrees > up_limit + margin) pose_stick = 0x00;
            else if (elevation_degrees < down_limit - margin) pose_stick = 0xff;
            tps.pose_stick = pose_stick; tps.have_pose = true;
            reo_pad_tap::set_aim_left(pose_stick);
            if (tp.frames_log && (tps.frames % 120) == 0) {
                const auto model = g.get<std::uint32_t>(base + actor_model) & 0x1fffffffu;
                std::string line;
                for (unsigned j = 0; j < 64 && model >= 0x100000u && model < 0x1f00000u; ++j) {
                    const auto joint = g.get<std::uint32_t>(model + world_joint_table + j * 4) & 0x1fffffffu;
                    if (joint < 0x100000u || joint >= 0x1f00000u) break;
                    const auto at = g.get<t::Vector>(joint + joint_translation);
                    const float dx = at.x - position.x, dz = at.z - position.z;
                    const float fa = float(g.get<std::int16_t>(base + actor_yaw)) * yaw_turn;
                    char part[64];  // actor frame: ahead, right, up
                    std::snprintf(part, sizeof part, " %u:%.0f,%.0f,%.0f", j, dx * std::sin(fa) + dz * std::cos(fa),
                                  dx * -std::cos(fa) + dz * std::sin(fa), at.y - position.y);
                    line += part;
                }
                std::fprintf(stderr, "[NATIVE-ROOM-CAMERA-JOINTS] f=%llu pose=%d%s\n", static_cast<unsigned long long>(tps.frames),
                             tps.pose_stick, line.c_str());
            }
            if (tp.frames_log)
                std::fprintf(stderr, "[NATIVE-ROOM-CAMERA-AIM-FRAME] f=%llu mode=free cam_yaw=%.2f cam_pitch=%.2f face=%.2f elev=%.2f "
                             "reach=%.0f hit=%.0f pose=%d actor_yaw=%.2f eye=%.1f,%.1f,%.1f fp=%d\n",
                             static_cast<unsigned long long>(tps.frames), tps.yaw / degrees, tps.pitch / degrees,
                             face_units * yaw_turn / degrees, elevation_units * yaw_turn / degrees,
                             tps.aim_reach, hit_reach, pose_stick, actor_angle / degrees, eye.x, eye.y, eye.z, int(tps.first_person));
            ++tps.aim_frames;
            camera_move(sx, sy);
        } else if (reo_pad_tap::game_aim.load(std::memory_order_relaxed)) {
            // Modern layout RB / quick attack: the game's own targeting turns the character.
            reo_pad_tap::set_aim_left(-1); free_aim_ms.store(0);
        } else if (tp.face != 0.f) {
            free_aim_ms.store(0);
            const float magnitude = std::min(1.f, std::sqrt(sx * sx + sy * sy));
            const bool ahead = sy > 0.f && std::fabs(sx) <= sy * 0.6f;
            if (ahead) {
                // Use the camera heading for movement. The shoulder-offset crosshair
                // can hit a close wall at a very different yaw from that heading.
                const float turn = std::remainder(tps.yaw - actor_angle, 6.28318530718f);
                const float limit = std::max(1.f, tp.turn_rate) * degrees;
                const float facing = actor_angle + std::clamp(turn, -limit, limit);
                g.put<std::int16_t>(base + actor_yaw, std::int16_t(std::lround(facing / yaw_turn)));
                reo_pad_tap::set_aim_left(std::uint8_t(std::lround(128.f - 127.f * magnitude)));
                ++tps.forward_frames;
                ++tps.face_frames;
            } else {
                // Keep the last movement heading when the stick returns to center.
                reo_pad_tap::set_aim_left(-1);
                if (magnitude > 0.f) ++tps.free_move_frames;
            }
        } else { reo_pad_tap::set_aim_left(-1); free_aim_ms.store(0); }

        if (log_sample)
            std::fprintf(stderr, "[NATIVE-ROOM-CAMERA-TPS] actor=%u pos=%.1f,%.1f,%.1f actor_yaw=%.1f cam_yaw=%.1f cam_pitch=%.1f active=1 eye=%.1f,%.1f,%.1f stick=%.2f,%.2f head=%.1f,%.1f,%.1f target_y=%.1f reach=%.3f first=%d\n",
                         unsigned(actor), position.x, position.y, position.z, actor_angle / degrees, tps.yaw / degrees,
                         tps.pitch / degrees, eye.x, eye.y, eye.z, sx, sy, head.x, head.y, head.z,
                         target_y, reach, int(tps.first_person));

        if (tp.frames_log)
            std::fprintf(stderr, "[NATIVE-ROOM-CAMERA-TPS-FRAME] f=%llu step=%u pos=%.2f,%.2f,%.2f pivot=%.2f,%.2f,%.2f eye=%.2f,%.2f,%.2f yaw=%.3f reach=%.3f blocked=%d aim=%d first=%d lens=%.1f follow=%llu snap=%d\n",
                         (unsigned long long)tps.frames, unsigned(g.get<std::uint8_t>(game_step_at)), position.x, position.y, position.z,
                         tps.pivot.x, tps.pivot.y, tps.pivot.z, eye.x, eye.y, eye.z, tps.yaw / degrees, reach,
                         int(camera_blocked), int(aiming), int(tps.first_person), parameters.lens,
                         (unsigned long long)tps.follow_frames, int(tps.snapped));
        // Field of view: walking and aiming, glided with the aim rig (otherwise each room cut's
        // own lens, which changes at every cut).
        if (tp.fov > 0.f) parameters.lens = mix(tp.fov, tp.aim_fov > 0.f ? tp.aim_fov : tp.fov);
        // First person: the near plane clips the character's own head and arms (fp_near), or
        // with hide_body the scene draw skips the body (scene_draw_hook).
        if (tps.first_person && tp.hide_body != 0.f) { hide_actor.store(base); hide_actor_ms.store(reo_pad_tap::steady_ms()); }
        else {
            hide_actor.store(0);
            const float near = mix(tp.fp_near, tp.fp_aim_near);
            if (tps.first_person && near > parameters.near_plane) parameters.near_plane = std::min(near, 60.f);
        }
        parameters.pose.eye = eye;
        parameters.pose.aim = add(eye, forward, 400.f);
        parameters.pose.roll = 0;
        tps.eye = parameters.pose.eye; tps.aim = parameters.pose.aim;
        // Presentation warp (performance.h): every update publishes the camera; the
        // presenter reprojects the repeated scanout (depth mode for any view, rotation
        // mode only for first person, which turns in place).
        if (camera_blocked) {
            // Reprojection can otherwise extrapolate an unclipped eye through the wall.
            reo::performance::warp::clear();
        } else {
            const float view[3] = {forward.x, forward.y, forward.z};
            const float at[3] = {eye.x, eye.y, eye.z};
            reo::performance::warp::publish(at, view, parameters.lens, tps.first_person);
        }
        ++tps.frames;
        // Free camera: no zone hand-off latch for the analog direction (6621F0).
        auto relatched = sequences.snapshot(); relatched.selection_changed = 0; sequences.restore(relatched);
        // Republish viewport/view from the overridden pose; replaces the native events.
        events.clear();
        s::publish_camera_display(parameters, display_mode, projection, display, sink);
    }

    // ---- Photo mode (runtime/input/photo_mode.h) ------------------------------------------
    // The game is paused behind its PAUSE screen and still draws the room every frame with the
    // last view it was given, so before each draw this publishes the free camera's view. It
    // starts at the modern camera's view, stays within photo_range of the character's head and
    // in front of walls (the camera's own segment test), and the game's view comes back on
    // leaving. Left stick moves along the view, right stick looks (as the camera does, Invert
    // vertical look included), L1 / R1 (LB / RB in menus) go down / up.
    struct Photo {
        bool live = false;
        std::uint32_t session = 0;
        s::CameraParameters saved{};  // the game's view, put back on leaving
        t::Vector origin{}, eye{};
        float yaw = 0, pitch = 0;
        std::int64_t last_ms = 0;
    } photo;
    static constexpr float photo_range = 600.f, photo_speed = 300.f, photo_turn = 100.f, photo_wall = 12.f;

    void photo_step(const Guest& g, R5900Context* ctx, bool on) {
        namespace pm = reo::photo_mode;
        if (!on) {
            parameters = photo.saved;
            photo.live = false;
            events.clear();
            s::publish_camera_display(parameters, display_mode, projection, display, sink);
            replay(g, ctx);
            std::fprintf(stderr, "[PHOTO-MODE] left: the game's view again\n");
            return;
        }
        const auto now = pm::now_ms();
        if (!photo.live) {
            if (!tps.active) {  // no modern camera view to start from (the row needs it)
                pm::stop();
                return;
            }
            photo.saved = parameters;
        }
        if (!photo.live || photo.session != pm::session.load()) {
            photo.live = true;
            photo.session = pm::session.load();
            photo.origin = tps.pivot;
            photo.eye = photo.saved.pose.eye;
            photo.yaw = tps.yaw;
            photo.pitch = tps.pitch;
            photo.last_ms = now;
            reo::performance::warp::clear();
            std::fprintf(stderr, "[PHOTO-MODE] started eye=%.1f,%.1f,%.1f yaw=%.1f\n", photo.eye.x, photo.eye.y,
                         photo.eye.z, photo.yaw / degrees);
        }
        const float dt = std::clamp(float(now - photo.last_ms) / 1000.f, 0.f, 0.1f);
        photo.last_ms = now;
        const auto in = pm::input();
        const auto axis = [](std::uint8_t v) {
            const float x = (float(v) - 128.f) / 127.f, dead = 0.18f;
            if (std::fabs(x) < dead) return 0.f;
            return std::copysign(std::min(1.f, (std::fabs(x) - dead) / (1.f - dead)), x);
        };
        const float invert = third_person.invert_y != 0.f ? -1.f : 1.f;
        photo.yaw -= third_person.turn_sign * axis(in.rx) * photo_turn * degrees * dt;
        if (photo.yaw > 3.14159265f) photo.yaw -= 6.28318531f;
        if (photo.yaw < -3.14159265f) photo.yaw += 6.28318531f;
        photo.pitch = std::clamp(photo.pitch + invert * axis(in.ry) * photo_turn * degrees * dt, -80.f * degrees,
                                 80.f * degrees);
        const float cp = std::cos(photo.pitch), sp = std::sin(photo.pitch);
        const t::Vector forward{std::sin(photo.yaw) * cp, -sp, std::cos(photo.yaw) * cp};
        const t::Vector right{-std::cos(photo.yaw), 0.f, std::sin(photo.yaw)};  // screen right
        const float ahead = -axis(in.ly), side = axis(in.lx);
        const float rise = ((in.buttons & (1u << 11)) ? 1.f : 0.f) - ((in.buttons & (1u << 10)) ? 1.f : 0.f);
        if (ahead != 0.f || side != 0.f || rise != 0.f) {
            const float step = photo_speed * dt;
            t::Vector next{photo.eye.x + (forward.x * ahead + right.x * side) * step,
                           photo.eye.y + (forward.y * ahead + rise) * step,
                           photo.eye.z + (forward.z * ahead + right.z * side) * step};
            t::Vector offset{next.x - photo.origin.x, next.y - photo.origin.y, next.z - photo.origin.z};
            const float distance = std::sqrt(offset.x * offset.x + offset.y * offset.y + offset.z * offset.z);
            if (distance > photo_range) {
                const float k = photo_range / distance;
                offset = {offset.x * k, offset.y * k, offset.z * k};
                next = {photo.origin.x + offset.x, photo.origin.y + offset.y, photo.origin.z + offset.z};
            }
            t::Vector hit;
            bool blocked = false;
            try { blocked = segment(ctx, g, photo.origin, next, hit); } catch (...) {}
            if (blocked) {  // stop photo_wall short of the wall, on the line from the head
                const t::Vector reach{hit.x - photo.origin.x, hit.y - photo.origin.y, hit.z - photo.origin.z};
                const float length = std::sqrt(reach.x * reach.x + reach.y * reach.y + reach.z * reach.z);
                const float k = length > photo_wall ? (length - photo_wall) / length : 0.f;
                next = {photo.origin.x + reach.x * k, photo.origin.y + reach.y * k, photo.origin.z + reach.z * k};
            }
            photo.eye = next;
        }
        parameters = photo.saved;
        parameters.pose.eye = photo.eye;
        parameters.pose.aim = {photo.eye.x + forward.x * 400.f, photo.eye.y + forward.y * 400.f,
                               photo.eye.z + forward.z * 400.f};
        parameters.pose.roll = 0;
        events.clear();
        s::publish_camera_display(parameters, display_mode, projection, display, sink);
        replay(g, ctx);
    }

    void replay(const Guest& g, R5900Context* ctx) {
        for (const auto& e : events) {
            write_parameters(g, e.parameters);
            if (e.op == op_viewport) {
                g.put(viewport_at, e.viewport);
                g.put(perspective_at, e.projection.perspective); g.put(scaled_at, e.projection.scaled);
                g.put(first_composite_at, e.projection.first_composite);
                g.put(second_composite_at, e.projection.second_composite);
            } else {
                g.put(view_at, e.view);
            }
            provider(ctx, e.op);
        }
    }

    // Guest ranges the original may legitimately write during 5BED30.
    static bool expected_write(std::uint32_t at, std::uint32_t sp) {
        const auto in = [&](std::uint32_t lo, std::uint32_t hi) { return at >= lo && at < hi; };
        return in(header_at, header_at + header_bytes) || in(view_at, params_end) ||
               in(scaled_at, second_transform_at) || in(visibility_at, visibility_at + 128) ||
               in(hide_at, hide_at + 4) || in(fog_selected_at, fog_selected_at + 1) ||
               in((sp & 0x1fffffffu) - 0x4000, (sp & 0x1fffffffu) + 0x100);
    }
    void record_unexpected_writes(std::uint32_t sp) {
        bool any = false;
        std::sort(renderer_blocks.begin(), renderer_blocks.end());
        for (std::uint32_t at = 0; at < 0x02000000u; at += 32) {
            if (!std::memcmp(before.data() + at, ram + at, 32)) continue;
            if (std::binary_search(renderer_blocks.begin(), renderer_blocks.end(), at)) continue;
            std::uint32_t mask = 0;
            for (unsigned i = 0; i < 32; ++i)
                if (before[at + i] != ram[at + i] && !expected_write(at + i, sp)) mask |= 1u << i;
            if (!mask) continue;
            any = true;
            auto it = std::find_if(unexpected.begin(), unexpected.end(), [&](const WriteRange& r) { return r.at == at; });
            if (it != unexpected.end()) { ++it->hits; it->mask |= mask; }
            else if (unexpected.size() < 64) unexpected.push_back({at, mask, 1});
        }
        renderer_blocks.clear();
        if (any) ++counts.unexpected_write_calls;
    }
    // Called around each original 0x1AF780 while the original camera runs.
    void renderer_snapshot() { std::memcpy(renderer_before.data(), ram, renderer_before.size()); }
    void renderer_attribute() {
        for (std::uint32_t at = 0; at < 0x02000000u; at += 32)
            if (std::memcmp(renderer_before.data() + at, ram + at, 32)) renderer_blocks.push_back(at);
    }

    void dump() {
        counters();
        dump_details();
    }
    void counters() {
        std::fprintf(stderr,
            "[NATIVE-ROOM-CAMERA] mode=%s calls=%llu compared=%llu mismatched=%llu refused=%llu native_completed=%llu "
            "fallback=%llu imports=%llu import_refused=%llu no_records=%llu unexpected_write_calls=%llu "
            "refused_projection=%llu refused_unavailable=%llu refused_numeric=%llu persistent=%llu\n",
            mode == Mode::native ? "native" : mode == Mode::shadow ? "shadow" : "shadow-writes",
            (unsigned long long)counts.calls, (unsigned long long)counts.compared, (unsigned long long)counts.mismatched,
            (unsigned long long)counts.refused, (unsigned long long)counts.native_completed,
            (unsigned long long)counts.fallback, (unsigned long long)counts.imports,
            (unsigned long long)counts.import_refused, (unsigned long long)counts.no_records,
            (unsigned long long)counts.unexpected_write_calls, (unsigned long long)counts.refused_projection,
            (unsigned long long)counts.refused_unavailable, (unsigned long long)counts.refused_numeric,
            (unsigned long long)persistent_calls);
        std::fflush(stderr);
    }
    void dump_details() {
        if (third_person.enabled)
            std::fprintf(stderr, "[NATIVE-ROOM-CAMERA-TPS-SUMMARY] frames=%llu yielded=%llu collisions=%llu recentres=%llu aim_frames=%llu mouse_frames=%llu first_person_frames=%llu view_switches=%llu shoulder_switches=%llu face_frames=%llu forward_frames=%llu held_frames=%llu brief_selections=%llu free_move_frames=%llu ceiling_frames=%llu\n",
                         (unsigned long long)tps.frames, (unsigned long long)tps.yielded, (unsigned long long)tps.collisions,
                         (unsigned long long)tps.recentres, (unsigned long long)tps.aim_frames,
                         (unsigned long long)tps.mouse_frames, (unsigned long long)tps.first_person_frames,
                         (unsigned long long)tps.view_switches, (unsigned long long)tps.shoulder_switches,
                         (unsigned long long)tps.face_frames, (unsigned long long)tps.forward_frames,
                         (unsigned long long)tps.held_frames, (unsigned long long)tps.brief_selections, (unsigned long long)tps.free_move_frames, (unsigned long long)tps.ceiling_frames);
            std::fprintf(stderr, "[NATIVE-ROOM-CAMERA-STRAFE] frames=%llu blocked=%llu\n",
                         (unsigned long long)tps.strafe_frames, (unsigned long long)tps.strafe_blocked);
            std::fprintf(stderr, "[NATIVE-ROOM-CAMERA-FREE-AIM] frames=%llu locks=%llu game_aim_frames=%llu\n",
                         (unsigned long long)tps.free_aim_frames, (unsigned long long)tps.locks,
                         (unsigned long long)tps.game_aim_frames);
        if (mode == Mode::shadow_writes)
            std::fprintf(stderr, "[NATIVE-ROOM-CAMERA-WATCH] block=0x%06x checks=%llu changed_between_calls=%llu\n",
                         watch_at, (unsigned long long)watch_checks, (unsigned long long)watch_changed_between_calls);
        const auto shown = std::min<std::uint64_t>(mismatch_rows, mismatches.size());
        for (std::uint64_t i = 0; i < shown; ++i)
            std::fprintf(stderr, "[NATIVE-ROOM-CAMERA-MISMATCH] field=%s index=%u native=0x%08x original=0x%08x\n",
                         mismatches[i].field, mismatches[i].index, mismatches[i].native, mismatches[i].original);
        for (const auto& r : unexpected)
            std::fprintf(stderr, "[NATIVE-ROOM-CAMERA-UNEXPECTED-WRITE] block=0x%06x byte_mask=0x%08x calls=%llu\n", r.at,
                         r.mask, (unsigned long long)r.hits);
    }
};

std::mutex registry_mutex;
std::shared_ptr<Binding> owned;

// Original 0x1AF780 observed while the original camera runs (shadow only).
void renderer_recorder(std::uint8_t* ram, R5900Context* ctx, PS2Runtime* rt) {
    if (recording) {
        Guest g(ram);
        Event e; e.op = GPR_U32(ctx, 4);
        if (e.op == op_viewport) {
            e.viewport = g.get<s::CameraViewport>(viewport_at);
            e.projection = {g.get<t::Matrix>(perspective_at), g.get<t::Matrix>(scaled_at),
                            g.get<t::Matrix>(first_composite_at), g.get<t::Matrix>(second_composite_at)};
        } else if (e.op == op_view) {
            e.view = g.get<t::Matrix>(view_at);
        }
        recording->push_back(e);
        if (binding && binding->mode == Mode::shadow_writes) {
            binding->renderer_snapshot();
            original_renderer(ram, ctx, rt);
            binding->renderer_attribute();
            return;
        }
    }
    original_renderer(ram, ctx, rt);
}

void run_original_camera(std::uint8_t* ram, R5900Context* ctx, PS2Runtime* rt) {
    const auto back = GPR_U32(ctx, 31);
    original_camera(ram, ctx, rt);
    if (ctx->pc != back || ctx->in_delay_slot) throw std::runtime_error("Room camera adapter: original did not return");
}

// Free aim: after the original aim update, the player's elevation follows the
// camera while it aims (only for the actor the camera aims with, only while the
// request is fresh, so menus/cutscenes/other actors keep the original value).
void aim_update_hook(std::uint8_t* ram, R5900Context* ctx, PS2Runtime* rt) {
    const auto actor = GPR_U32(ctx, 4);
    const auto back = GPR_U32(ctx, 31);
    original_aim_update(ram, ctx, rt);
    if (ctx->pc != back) return;  // non-synchronous return: leave it to the dispatcher
    const auto at = free_aim_ms.load();
    if (!at || reo_pad_tap::steady_ms() - at > 100 || actor != free_aim_actor.load()) return;
    try {
        reo_source_instrumentation::EntryScope scope(rt, ctx);
        Guest guest(ram);
        guest.put<std::int16_t>(actor + actor_aim_elevation, std::int16_t(free_aim_units.load()));
        guest.put<std::int16_t>(actor + actor_yaw, std::int16_t(free_aim_yaw.load()));
        if (binding) ++binding->tps.free_aim_frames;
    } catch (...) {}
}

#if !defined(REO_GAME_FILE2)
// Free aim (aim_bones): turn the chest joint and every joint above it (arms, head, gun) about the
// chest, at most limit_degrees and by aim_bone_weight, until the gun hand's barrel axis points at
// the crosshair point. Each joint's matrix is saved in `turned` first, for putting back.
void turn_upper_body(Guest& g, std::uint32_t actor, t::Vector point, float limit_degrees,
                     std::vector<std::pair<std::uint32_t, std::array<float, 16>>>& turned) {
    const auto model = g.get<std::uint32_t>(actor + actor_model) & 0x1fffffffu;
    if (model < 0x100000u || model >= 0x1f00000u) return;
    std::uint32_t joint[upper_body_last + 1];
    for (unsigned j = 0; j <= upper_body_last; ++j) {
        joint[j] = g.get<std::uint32_t>(model + world_joint_table + j * 4) & 0x1fffffffu;
        if (joint[j] < 0x100000u || joint[j] >= 0x1f00000u) return;  // another skeleton: leave it
    }
    const auto at = [&](unsigned j) { return g.get<t::Vector>(joint[j] + joint_translation); };
    const auto hand = at(gun_hand_joint), pivot = at(chest_joint);
    const t::Vector b{-g.get<float>(joint[gun_hand_joint]), -g.get<float>(joint[gun_hand_joint] + 4), -g.get<float>(joint[gun_hand_joint] + 8)};
    const t::Vector d{point.x - hand.x, point.y - hand.y, point.z - hand.z};
    const float bl = std::sqrt(b.x * b.x + b.y * b.y + b.z * b.z), dl = std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z);
    if (bl < 0.5f || bl > 2.f || dl < 30.f) return;  // not a joint basis, or the point is at the gun
    const auto turn = aim_turn(b, d, limit_degrees, aim_bone_weight);
    if (!turn) return;
    if (aim_bone_log) {
        static unsigned calls = 0;
        if (calls++ % 60 == 0) {
            const float bl1 = std::sqrt(b.x * b.x + b.y * b.y + b.z * b.z), dl1 = std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z);
            const float need = std::acos(std::clamp((b.x * d.x + b.y * d.y + b.z * d.z) / (bl1 * dl1), -1.f, 1.f)) / degrees;
            const auto after = turned_by(*turn, b);
            const float left = std::acos(std::clamp((after.x * d.x + after.y * d.y + after.z * d.z) / (bl1 * dl1), -1.f, 1.f)) / degrees;
            std::fprintf(stderr, "[AIM-BONES] barrel_elev=%.1f target_elev=%.1f turn=%.1f left=%.2f\n",
                         std::asin(std::clamp(b.y / bl1, -1.f, 1.f)) / degrees, std::asin(std::clamp(d.y / dl1, -1.f, 1.f)) / degrees, need, left);
        }
    }
    const auto& r = *turn;
    const auto rotate = [&r](float x, float y, float z, float out[3]) {
        const auto v = turned_by(r, {x, y, z}); out[0] = v.x; out[1] = v.y; out[2] = v.z;
    };
    for (unsigned j = chest_joint; j <= upper_body_last; ++j) {
        std::array<float, 16> m{};
        for (unsigned i = 0; i < 16; ++i) m[i] = g.get<float>(joint[j] + i * 4);
        turned.emplace_back(joint[j], m);
        float out[3];
        for (unsigned row = 0; row < 3; ++row) {
            rotate(m[row * 4], m[row * 4 + 1], m[row * 4 + 2], out);
            for (unsigned i = 0; i < 3; ++i) g.put<float>(joint[j] + (row * 4 + i) * 4, out[i]);
        }
        rotate(m[12] - pivot.x, m[13] - pivot.y, m[14] - pivot.z, out);
        g.put<float>(joint[j] + 0x30, pivot.x + out[0]);
        g.put<float>(joint[j] + 0x34, pivot.y + out[1]);
        g.put<float>(joint[j] + 0x38, pivot.z + out[2]);
    }
}

// First person: the player's own body is left out of this frame's scene draw. Byte 1 (render)
// is cleared only while the draw runs and put back right after, so game logic never sees it.
// Free aim (aim_bones): the game's arm has three poses, so the drawn upper body is turned onto
// the crosshair for this draw only (turn_upper_body). The joints are put back right after, so
// game logic, the shot and the camera keep the game's own pose.
// Photo mode: the free camera's view before each scene draw (Binding::photo_step).
void photo_frame(std::uint8_t* ram, R5900Context* ctx, PS2Runtime* rt) {
    auto* b = binding;
    if (!b) return;
    const bool on = reo::photo_mode::active();
    if (!on && !b->photo.live) return;
    std::unique_lock<std::recursive_mutex> lock(b->operation);
    const auto saved = *ctx;
    try {
        reo_source_instrumentation::EntryScope scope(rt, ctx);
        Guest guest(ram);
        b->photo_step(guest, ctx, on);
    } catch (...) {
        reo::photo_mode::stop();
        b->photo.live = false;
    }
    *ctx = saved;
}

void scene_draw_hook(std::uint8_t* ram, R5900Context* ctx, PS2Runtime* rt) {
    photo_frame(ram, ctx, rt);
    std::vector<std::pair<std::uint32_t, std::array<float, 16>>> turned;
    if (aim_bone_limit > 0.f && free_aim_ms.load() && reo_pad_tap::steady_ms() - free_aim_ms.load() < 100) {
        try {
            reo_source_instrumentation::EntryScope scope(rt, ctx);
            Guest guest(ram);
            turn_upper_body(guest, free_aim_actor.load(), free_aim_point, aim_bone_limit, turned);
        } catch (...) {}
    }
    struct Restore {  // also when the draw throws (a non-synchronous return)
        std::uint8_t* ram; R5900Context* ctx; PS2Runtime* rt;
        std::vector<std::pair<std::uint32_t, std::array<float, 16>>>& list;
        ~Restore() {
            if (list.empty()) return;
            try {
                reo_source_instrumentation::EntryScope scope(rt, ctx);
                Guest guest(ram);
                for (auto& [at, m] : list) for (unsigned i = 0; i < 16; ++i) guest.put<float>(at + i * 4, m[i]);
            } catch (...) {}
        }
    } restore{ram, ctx, rt, turned};
    const auto actor = hide_actor.load();
    const bool fresh = actor && reo_pad_tap::steady_ms() - hide_actor_ms.load() < 100;
    bool cleared = false;
    if (fresh) {
        try {
            reo_source_instrumentation::EntryScope scope(rt, ctx);
            Guest guest(ram);
            if (guest.get<std::uint8_t>(actor + 1) == 1) { guest.put<std::uint8_t>(actor + 1, 0); cleared = true; }
        } catch (...) {}
    }
    original_scene_draw(ram, ctx, rt);
    if (cleared) {
        try {
            reo_source_instrumentation::EntryScope scope(rt, ctx);
            Guest guest(ram);
            if (guest.get<std::uint8_t>(actor + 1) == 0) guest.put<std::uint8_t>(actor + 1, 1);
        } catch (...) {}
    }
}
#endif

void import_hook(std::uint8_t* ram, R5900Context* ctx, PS2Runtime* rt) {
    auto* b = binding;
    std::vector<std::byte> raw;
    const auto at = GPR_U32(ctx, 4), size = GPR_U32(ctx, 5);
    if (b) {
        try {
            reo_source_instrumentation::EntryScope scope(rt, ctx);
            if (size && size <= 0x100000u) { raw.resize(size); Guest(ram).read(at, raw.data(), size); }
        } catch (...) { raw.clear(); }
    }
    const auto back = GPR_U32(ctx, 31);
    original_import(ram, ctx, rt);
    if (ctx->pc != back) throw std::runtime_error("Room camera adapter: record import did not return");
    if (!b) return;
    std::lock_guard<std::recursive_mutex> lock(b->operation);
    ++b->counts.imports;
    b->records = raw.empty() ? nullptr : s::RoomCameraRecords::import(raw);
    b->records_installed = false;
    if (!b->records) ++b->counts.import_refused;
}

void camera_hook(std::uint8_t* ram, R5900Context* ctx, PS2Runtime* rt) {
    // REO_NATIVE_RENDER: publish this frame's camera, room and bone state after the camera
    // is evaluated, on every exit path.
    struct NativeRenderPublish { const std::uint8_t* ram; ~NativeRenderPublish() { reo::native_render::publish(ram); } } native_render_publish{ram};
    auto* b = binding;
    if (!b) { run_original_camera(ram, ctx, rt); return; }
    std::unique_lock<std::recursive_mutex> lock(b->operation);
    // Play again after photo mode: this frame's camera replaces the free camera's view.
    if (b->photo.live && !reo::photo_mode::active()) b->photo.live = false;
    ++b->counts.calls;
    if (b->counts.calls % 1000 == 0) b->counters();  // survives a killed process
    if (!b->records) { ++b->counts.no_records; lock.unlock(); run_original_camera(ram, ctx, rt); return; }
    if (b->mode == Mode::native && b->third_person.enabled && !b->camera_live()) {
        // Fixed camera chosen in game: the original camera, exactly as without the mod.
        b->have_native_state = false;
        ++b->counts.fixed_frames;
        lock.unlock();
        run_original_camera(ram, ctx, rt);
        return;
    }
    const auto saved = *ctx;
    const auto entry_sp = GPR_U32(ctx, 29);
    ProfileSpan timed_hook(camera_profile.hook);
    reo_source_instrumentation::EntryScope scope(rt, ctx);
    Guest g(ram);
    bool projected = false;
    s::RoomCameraStatus status = s::RoomCameraStatus::unavailable;
    std::optional<s::Fog> fog;
    try {
        ProfileSpan timed(camera_profile.evaluate);
        projected = b->project(g);
        if (projected) {
            s::FogState fog_state; fog_state.selected = g.get<std::int8_t>(fog_selected_at);
            fog.emplace(fog_state);
            status = b->run_native(fog_state.selected, *fog);
        }
    } catch (...) { projected = false; }
    const bool native_ok = projected && status == s::RoomCameraStatus::completed;
    // Persistent state is valid only after a completed native evaluation; a refusal
    // (original runs instead) re-reads everything from guest memory next time.
    b->have_native_state = native_ok;
    if (!native_ok) {
        if (!projected) ++b->counts.refused_projection;
        else if (status == s::RoomCameraStatus::unavailable) ++b->counts.refused_unavailable;
        else ++b->counts.refused_numeric;
        if (!b->counts.first_refusal_logged) {
            b->counts.first_refusal_logged = true;
            std::array<std::uint8_t, 0x28> h{};
            try { g.read(header_at, h.data(), h.size()); } catch (...) {}
            std::fprintf(stderr, "[NATIVE-ROOM-CAMERA-REFUSAL] call=%llu projected=%d status=%d initialized=%u count=%d "
                "condition=%u selected=%u selection=%u actor=%u records=%u\n",
                (unsigned long long)b->counts.calls, int(projected), int(status), h[0], int(std::int8_t(h[1])), h[3], h[5],
                unsigned(h[6] | (h[7] << 8)), h[0x24], b->records ? unsigned(b->records->count()) : 0u);
        }
    }

    if (b->mode == Mode::native) {
        if (!native_ok) {
            ++b->counts.refused; ++b->counts.fallback;
            run_original_camera(ram, ctx, rt);
            // The modern camera keeps the picture: after the original evaluated this
            // frame (its state stays consistent), the third-person view is published
            // again, so a refused frame never shows the room's fixed angle (flicker).
            if (b->third_person.enabled && b->tps.active) {
                const auto after = *ctx;
                try {
                    b->events.clear();
                    b->third_person_override(g, ctx);
                    if (!b->events.empty()) { b->replay(g, ctx); ++b->tps.held_frames; }
                } catch (...) {}
                *ctx = after;
            }
            return;
        }
        { ProfileSpan timed(camera_profile.third_person); b->third_person_override(g, ctx); }
        { ProfileSpan timed(camera_profile.replay); b->replay(g, ctx); }
        { ProfileSpan timed(camera_profile.outputs); b->write_outputs(g, *fog); }
        ++b->counts.native_completed;
        camera_profile.report();
        *ctx = saved; ctx->pc = GPR_U32(ctx, 31); ctx->in_delay_slot = false;
        return;
    }

    // Shadow: original authoritative.
    if (b->mode == Mode::shadow_writes) {
        if (b->watch_valid) { ++b->watch_checks;
            if (std::memcmp(b->watch_after.data(), ram + Binding::watch_at, Binding::watch_bytes)) ++b->watch_changed_between_calls; }
        std::memcpy(b->before.data(), ram, b->before.size());
    }
    std::vector<Event> original_events;
    recording = &original_events;
    try { run_original_camera(ram, ctx, rt); } catch (...) { recording = nullptr; throw; }
    recording = nullptr;
    if (b->mode == Mode::shadow_writes) {
        b->record_unexpected_writes(entry_sp);
        std::memcpy(b->watch_after.data(), ram + Binding::watch_at, Binding::watch_bytes); b->watch_valid = true;
    }
    if (!native_ok) { ++b->counts.refused; return; }
    ++b->counts.compared;
    if (!b->compare(g, *fog, original_events)) ++b->counts.mismatched;
}

}  // namespace

// SDKs with the native runtime patches report shutdown to external workers and
// guard pre-run setup; older SDKs (e.g. File #2 release kits) have neither. Use
// them when present; counters are also printed every 1,000 calls regardless.
template <class R, class = void> struct HasWorkers : std::false_type {};
template <class R> struct HasWorkers<R, std::void_t<typename R::ExternalWorker>> : std::true_type {};
template <class R, bool = HasWorkers<R>::value> struct ExitReport {
    static bool attach(R&, const std::shared_ptr<Binding>&) { return true; }
};
template <class R> struct ExitReport<R, true> {
    struct Worker final : R::ExternalWorker {
        std::shared_ptr<Binding> binding;
        void requestStop() noexcept override { binding->request_stop(); }
        bool join() noexcept override { binding->join_dump(); return true; }
    };
    static bool attach(R& rt, const std::shared_ptr<Binding>& b) {
        auto worker = std::make_shared<Worker>(); worker->binding = b;
        return rt.registerExternalWorker(worker);
    }
};
template <class R, class = void> struct HasLease : std::false_type {};
template <class R> struct HasLease<R, std::void_t<decltype(std::declval<R&>().acquirePreRunSetup())>> : std::true_type {};
template <class R> bool with_pre_run(R& rt, const std::function<bool()>& work) {
    if constexpr (HasLease<R>::value) { auto lease = rt.acquirePreRunSetup(); if (!lease) return false; return work(); }
    else return work();
}

bool install_before_run(PS2Runtime& rt, Mode mode) noexcept {
    try {
      return with_pre_run(rt, [&]() -> bool {
        std::lock_guard lock(registry_mutex);
        if (owned) return false;
        owned = std::make_shared<Binding>(rt, mode);
        if (!ExitReport<PS2Runtime>::attach(rt, owned)) { owned.reset(); return false; }
        binding = owned.get();
        rt.registerOverlayFunction(overlay_base, overlay_magic, overlay_id_offset, overlay_o2, import_entry, import_hook);
        rt.registerOverlayFunction(overlay_base, overlay_magic, overlay_id_offset, overlay_o2, camera_entry, camera_hook);
        if (mode != Mode::native) rt.registerFunction(renderer_command, renderer_recorder);
        if (mode == Mode::native && owned->third_person.enabled) {
            // The right stick and mouse look follow camera_live(): the in-game settings can
            // switch the modern camera on and off.
            reo_pad_tap::consume_right_stick.store(!owned->third_person.start_fixed);
            owned->tps.was_live = !owned->third_person.start_fixed;
            rt.registerOverlayFunction(overlay_base, overlay_magic, overlay_id_offset, overlay_o2, aim_update_entry,
                                       aim_update_hook);
#if !defined(REO_GAME_FILE2)
            aim_bone_limit = owned->third_person.aim_bones;
            aim_bone_log = owned->third_person.frames_log;
            // Also photo mode's free camera (runtime/input/photo_mode.h), so always.
            rt.registerOverlayFunction(submain_base, overlay_magic, overlay_id_offset, submain_id, scene_draw_entry,
                                       scene_draw_hook);
            reo::photo_mode::available.store(true);
#endif
            if (owned->third_person.mouse) {
                ps2HostSetMouseLook(!owned->third_person.start_fixed);
                reo_pad_tap::mouse_buttons_source.store(&ps2HostMouseButtons);
            }
        }
        return true;
      });
    } catch (...) {
        binding = nullptr; owned.reset();
        return false;
    }
}
}  // namespace reo::native::room_camera_adapter
