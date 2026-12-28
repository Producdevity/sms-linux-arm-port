#include "application/pad_options.hpp"

#include <cstdio>

using namespace starlet::host;
namespace options = sunshine::options;

static int failures = 0;
static void check(bool ok, const char* what) {
    if (!ok) std::printf("failed: %s\n", what), ++failures;
}

static GameCubePad read(std::uint32_t buttons, bool l2, bool r2, std::int16_t right_x = 0, std::int16_t right_y = 0) {
    GameCubeMapping m;
    m.r = bit(Input::right_shoulder);
    m.z = bit(Input::left_trigger) | bit(Input::right_trigger);
    m.trigger_right = {false, true};
    m.c_stick = {StickResponse::Shape::radial, 8000, true, 32767.f, false, 59};
    Gamepad raw;
    raw.connected = true;
    raw.buttons = buttons;
    raw.left_trigger = l2 ? 32767 : 0;
    raw.right_trigger = r2 ? 32767 : 0;
    raw.right_x = right_x;
    raw.right_y = right_y;
    GameCubePad pad = to_gamecube(raw, m);
    options::apply(raw, m, pad);
    return pad;
}

int main() {
    using namespace pad_button;
    check(read(0, false, false).trigger_right == 0, "no spray at rest");
    check(read(0, false, true).buttons == 0 && read(0, false, true).trigger_right == 150,
          "R2 sprays without the click");
    check(read(0, true, false).buttons == z && read(0, true, false).trigger_right == 0, "L2 opens the map");
    check(read(0, true, true).buttons == z && read(0, true, true).trigger_right == 150, "L2 and R2 do both");
    const auto both = read(bit(Input::right_shoulder), false, true);
    check(both.buttons == r && both.trigger_right == 255, "R1 still aims while R2 is held");
    options::right_trigger = options::map;
    check(read(0, false, true).buttons == z && read(0, false, true).trigger_right == 0, "R2 opens the map");

    const auto plain = read(0, false, false, 32767, -32768);
    check(plain.substick_x > 0 && plain.substick_y > 0, "right and up are positive");
    options::camera_invert_x = true;
    check(read(0, false, false, 32767, -32768).substick_x == -plain.substick_x, "X is inverted");
    check(read(0, false, false, 32767, -32768).substick_y == plain.substick_y, "Y is not");
    options::camera_invert_y = true;
    check(read(0, false, false, 32767, -32768).substick_y == -plain.substick_y, "Y is inverted");
    if (!failures) std::puts("pad options: ok");
    return failures != 0;
}
