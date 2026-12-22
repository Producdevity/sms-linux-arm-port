// The control options of the settings menu's Game tab, applied to the pad the game reads.
#pragma once

#include "starlet/host/pad.hpp"

#include <algorithm>
#include <atomic>

namespace sunshine::options {

inline std::atomic<bool> camera_invert_x{false}, camera_invert_y{false};

enum RightTrigger { spray_while_moving, map };
inline std::atomic<int> right_trigger{spray_while_moving};

inline std::int8_t negated(std::int8_t v) { return std::int8_t(-std::max<int>(v, -127)); }

inline void apply(const starlet::host::Gamepad& raw, const starlet::host::GameCubeMapping& mapping, starlet::host::GameCubePad& pad) {
    using starlet::host::Input;
    if (camera_invert_x) pad.substick_x = negated(pad.substick_x);
    if (camera_invert_y) pad.substick_y = negated(pad.substick_y);
    if (right_trigger != spray_while_moving || !pressed(raw, Input::right_trigger, mapping.trigger_threshold)) return;
    if (!pressed(raw, Input::left_trigger, mapping.trigger_threshold)) pad.buttons &= std::uint16_t(~starlet::host::pad_button::z);
    // R pressed short of its click, where Mario stops to aim: 150 is the console's highest reading.
    pad.trigger_right = std::max<std::uint8_t>(pad.trigger_right, 150);
}

}
