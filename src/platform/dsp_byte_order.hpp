#pragma once

#include <cstdint>
#include <cstring>
#include <utility>

namespace sms::platform {

// The audio DSP reads main memory as big-endian 16-bit words. This build keeps the structures it
// shares with the DSP in host byte order, so each DMA converts them field by field: 16-bit fields
// are host words, and a 32-bit field is two words with the high one first.
enum class DspData { samples, voice, effects, table };

// Word index of the first half of a 32-bit field: in a voice block from its start
// (JASystem::DSPInterface::DSPBuffer: 0x068-0x077 and 0x10C-0x11F), in the effect-line table
// (FXBuffer, 0x20 bytes per line: the ring buffer at 0x04), or anywhere in a table of u32.
inline bool dsp_wide_field(DspData data, std::uint32_t word) {
    switch (data) {
    case DspData::samples: return false;
    case DspData::voice: return (word >= 0x34 && word < 0x3C) || (word >= 0x86 && word < 0x90);
    case DspData::effects: return (word & 0xF) == 2 || (word & 0xF) == 3;
    case DspData::table: return true;
    }
    return false;
}

static_assert(__BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__, "host-order DSP structures assume a little-endian host");

inline void swap_wide_fields(DspData data, std::uint16_t* words, std::uint32_t count) {
    if (data == DspData::samples) return;
    for (std::uint32_t i = 0; i + 1 < count; i += 2)
        if (dsp_wide_field(data, i)) std::swap(words[i], words[i + 1]);
}

inline void dsp_words_from_host(DspData data, const void* host, std::uint16_t* words, std::uint32_t count) {
    std::memcpy(words, host, count * 2);
    swap_wide_fields(data, words, count);
}

inline void dsp_words_to_host(DspData data, const std::uint16_t* words, void* host, std::uint32_t count) {
    std::memcpy(host, words, count * 2);
    swap_wide_fields(data, static_cast<std::uint16_t*>(host), count);
}

}
