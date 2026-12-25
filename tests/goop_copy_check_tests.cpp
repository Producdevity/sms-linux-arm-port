// Host tests of the check of CPU-made goop copies.
#include "graphics/goop_copy_check.hpp"

#include <cstdio>

using sms::graphics::GoopCopyCheck;
using namespace std::chrono_literals;

namespace {

int failures = 0;
void expect(bool ok, const char* what) {
    if (ok) return;
    std::printf("FAIL %s\n", what);
    ++failures;
}

const GoopCopyCheck::Clock::time_point start{};
const std::vector<std::uint8_t> map{0, 7, 210, 0};

GoopCopyCheck started() {
    GoopCopyCheck check;
    check.prediction = map;
    check.start(start);
    return check;
}

void test_compares_the_next_copy() {
    GoopCopyCheck check = started();
    expect(check.waiting(), "a started check waits");
    expect(check.finish(start + 140ms, true, map.data(), map.size()) == std::size_t{0}, "equal bytes");
    expect(!check.waiting(), "a finished check does not wait");
    const std::vector<std::uint8_t> other{0, 7, 0, 1};
    expect(started().finish(start + 140ms, true, other.data(), other.size()) == std::size_t{2}, "bytes that differ");
}

void test_leaves_out_what_it_cannot_compare() {
    expect(!started().finish(start + 33ms, false, map.data(), map.size()), "a readback that has not landed");
    expect(!started().finish(start + 33ms, true, map.data(), map.size() - 1), "a map of another size");
}

// The next stage's map can lie at the same address with the same size.
void test_leaves_out_the_next_stage() {
    GoopCopyCheck check = started();
    const std::vector<std::uint8_t> next_stage{210, 210, 0, 0};
    expect(!check.finish(start + 1s, true, next_stage.data(), next_stage.size()), "a map after a stage change");
    expect(!check.waiting(), "a check from the last stage does not wait");
}

}  // namespace

int main() {
    test_compares_the_next_copy();
    test_leaves_out_what_it_cannot_compare();
    test_leaves_out_the_next_stage();
    if (failures) return 1;
    std::printf("goop copy check tests passed\n");
    return 0;
}
