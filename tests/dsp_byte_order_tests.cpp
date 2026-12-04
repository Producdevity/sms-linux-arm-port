// Host tests of the DSP DMA conversion between host-order structures and the microcode's words.
#include "platform/dsp_byte_order.hpp"

#include <cstdio>
#include <cstring>

using namespace sms::platform;

namespace {

int failures = 0;

void expect(bool ok, const char* what, long long got, long long want) {
    if (!ok) {
        std::printf("FAIL %s: got %lld, want %lld\n", what, got, want);
        ++failures;
    }
}
#define EXPECT_EQ(got, want) expect((got) == (want), #got, (long long)(got), (long long)(want))

template <typename T> void put(unsigned char* block, std::size_t offset, T value) {
    std::memcpy(block + offset, &value, sizeof value);
}

template <typename T> T get(const unsigned char* block, std::size_t offset) {
    T value;
    std::memcpy(&value, block + offset, sizeof value);
    return value;
}

void voice_block() {
    unsigned char block[0x180] = {};
    put<std::uint16_t>(block, 0x00, 0x1234);
    put<std::uint32_t>(block, 0x68, 0x80123456u);
    put<std::uint32_t>(block, 0x74, 0x0000ABCDu);
    put<std::uint32_t>(block, 0x10C, 0x00C0FFEEu);
    put<std::uint32_t>(block, 0x11C, 0x00010002u);
    put<std::uint16_t>(block, 0x120, 0x7777);
    std::uint16_t words[0xC0];
    dsp_words_from_host(DspData::voice, block, words, 0xC0);
    EXPECT_EQ(words[0x00], 0x1234);
    EXPECT_EQ(words[0x34], 0x8012);
    EXPECT_EQ(words[0x35], 0x3456);
    EXPECT_EQ(words[0x3A], 0x0000);
    EXPECT_EQ(words[0x3B], 0xABCD);
    EXPECT_EQ(words[0x86], 0x00C0);
    EXPECT_EQ(words[0x87], 0xFFEE);
    EXPECT_EQ(words[0x8E], 0x0001);
    EXPECT_EQ(words[0x8F], 0x0002);
    EXPECT_EQ(words[0x90], 0x7777);

    words[0x34] = 0x8000;
    words[0x35] = 0x0010;
    unsigned char back[0x180];
    dsp_words_to_host(DspData::voice, words, back, 0xC0);
    EXPECT_EQ(get<std::uint32_t>(back, 0x68), 0x80000010u);
    EXPECT_EQ(get<std::uint32_t>(back, 0x74), 0x0000ABCDu);
    EXPECT_EQ(get<std::uint16_t>(back, 0x120), 0x7777);
}

void effect_lines() {
    unsigned char table[0x40] = {};
    put<std::uint16_t>(table, 0x00, 0x0001);
    put<std::uint32_t>(table, 0x04, 0x80400000u);
    put<std::uint16_t>(table, 0x08, 0x0042);
    put<std::uint32_t>(table, 0x24, 0x80500000u);
    std::uint16_t words[0x20];
    dsp_words_from_host(DspData::effects, table, words, 0x20);
    EXPECT_EQ(words[0x00], 0x0001);
    EXPECT_EQ(words[0x02], 0x8040);
    EXPECT_EQ(words[0x03], 0x0000);
    EXPECT_EQ(words[0x04], 0x0042);
    EXPECT_EQ(words[0x12], 0x8050);
}

void tables_and_samples() {
    const std::uint32_t table[2] = {0x00010002u, 0xFFFE0003u};
    std::uint16_t words[4];
    dsp_words_from_host(DspData::table, table, words, 4);
    EXPECT_EQ(words[0], 0x0001);
    EXPECT_EQ(words[1], 0x0002);
    EXPECT_EQ(words[2], 0xFFFE);
    EXPECT_EQ(words[3], 0x0003);

    const std::int16_t samples[3] = {-2, 3, 32767};
    dsp_words_from_host(DspData::samples, samples, words, 3);
    EXPECT_EQ(words[0], 0xFFFE);
    EXPECT_EQ(words[1], 0x0003);
    EXPECT_EQ(words[2], 0x7FFF);
}

}

// swap_wide_fields against the field map, word by word, for every length of a DMA from a block start.
void wide_fields_match_map() {
    for (DspData data : {DspData::samples, DspData::voice, DspData::effects, DspData::table}) {
        for (std::uint32_t count = 0; count <= 0x120; ++count) {
            std::uint16_t got[0x120], want[0x120];
            for (std::uint32_t i = 0; i < count; ++i) got[i] = want[i] = std::uint16_t(i);
            swap_wide_fields(data, got, count);
            for (std::uint32_t i = 0; i + 1 < count; i += 2)
                if (dsp_wide_field(data, i)) std::swap(want[i], want[i + 1]);
            EXPECT_EQ(std::memcmp(got, want, count * 2), 0);
        }
    }
}

int main() {
    wide_fields_match_map();
    voice_block();
    effect_lines();
    tables_and_samples();
    if (failures) return 1;
    std::printf("dsp byte order: ok\n");
    return 0;
}
