#pragma once
#include "input.h"
#include <chrono>

namespace reo::linux_input {
// Capture raylib/GLFW keyboard and SDL2 controller state on the window thread (each
// presented frame), then consume a copied snapshot from the pad worker. No raylib
// or SDL calls run on the pad worker. Bindings come from the launcher:
// REO_LINUX_KEYS / REO_LINUX_CAMERA_KEYS (raylib key codes), REO_LINUX_DEADZONE,
// REO_LINUX_SWAP_STICKS, REO_LINUX_INVERT_RIGHT_Y, REO_LINUX_PAD_MAPPING,
// REO_LINUX_RUMBLE, REO_LINUX_INPUT_DEVICE (auto, keyboard or an SDL slot).
void capture();
void rumble(uint32_t motors);
DualShock2State read(int port, bool keyboard = true);
// Whether the game window had the focus at the window thread's last poll.
bool windowFocused();
// Pad feeder: returns right after the first poll at or after not_before (so the game gets a
// press as soon as the window thread sees it), or at limit if none comes. Before the first
// poll it returns at not_before + 3 ms, the feeder's old 16 ms period.
void waitForPoll(std::chrono::steady_clock::time_point not_before,
                 std::chrono::steady_clock::time_point limit);
}
