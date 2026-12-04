// The console's audio DSP: Starlet's model of Sunshine's JASystem microcode (starlet::dsp) behind
// the SDK's DSP calls, with starlet::os interrupts, starlet::ar's ARAM and the game's memory.
// The audio interface that plays the mixed frames is starlet::ai.
//
// Development: SMS_DSP_RECORD=FILE records what the CPU hands the model, for Starlet's
// tools/dsp_replay (docs/DSP-replay.md); SMS_AUDIO_DSP_STATS=1 logs the model's CPU time every 10 s.
#include "platform/dsp_byte_order.hpp"

#include "starlet/ai/ai.hpp"
#include "starlet/ar/ar.hpp"
#include "starlet/dsp/microcode.hpp"
#include "starlet/dsp/recording.hpp"
#include "starlet/os/game_memory.hpp"
#include "starlet/os/guest_cpu.hpp"

#include <JSystem/JAudio/JASystem/JASDSPInterface.hpp>
#include <dolphin/dsp.h>

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <memory>
#include <mutex>
#include <vector>

extern "C" void __DSPHandler(int interrupt, void* context);   // JSystem/osdsp_task.c
extern "C" void port_log(const char* format, ...);

namespace {

using JASystem::DSPInterface::DSPBuffer;
using JASystem::DSPInterface::FXBuffer;
using sms::platform::DspData;
static_assert(sizeof(DSPBuffer) == 0x180 && sizeof(FXBuffer) == 0x20, "DSP block sizes");
static_assert(offsetof(DSPBuffer, currentPosition) == 0x68 && offsetof(DSPBuffer, remainingLength) == 0x74 &&
                  offsetof(DSPBuffer, unk10C) == 0x10C && offsetof(DSPBuffer, sampleCount) == 0x11C,
              "32-bit voice fields (dsp_byte_order.hpp)");
static_assert(offsetof(FXBuffer, unk4) == 0x04 && sizeof(FXBuffer::unk4) == 4, "effect ring buffer field");

DspData port_data(starlet::dsp::DmaData data) {
    switch (data) {
    case starlet::dsp::DmaData::voice: return DspData::voice;
    case starlet::dsp::DmaData::effects: return DspData::effects;
    case starlet::dsp::DmaData::table: return DspData::table;
    case starlet::dsp::DmaData::samples:
    case starlet::dsp::DmaData::output: break;
    }
    return DspData::samples;
}

// Physical addresses of game memory (memory.cpp: MEM1 and the executable image) lie below 64 MiB.
constexpr std::uint32_t kMainSize = 0x04000000;
constexpr std::uint32_t kPhysicalMask = 0x3FFFFFFF;
constexpr std::uint32_t kResetLoad = 0x01000000;
// The control register after DSPAssertInt: DSP, ARAM and AI interrupts unmasked, as the boot ROM
// leaves them, and PIINT.
constexpr std::uint16_t kControlBooted = 0x0950;
constexpr std::uint16_t kControlCpuInterrupt = 0x2;

// dsptask.c's jdsp holds the microcode with a relocated pointer at 0x1938, a 64-bit pointer on this
// host; the console image holds lbl_80004600's address there.
constexpr std::uint32_t kMicrocodeSize = 0x1CE0;
constexpr std::uint32_t kMicrocodePointer = 0x1938;
constexpr std::uint32_t kMicrocodePointerValue = 0x80004600;

class Recording {
public:
    // Opened before the game runs, so the record holds every ARAM transfer.
    Recording() {
        const char* path = std::getenv("SMS_DSP_RECORD");
        if (!path) return;
        if (!recorder_.open(path)) {
            port_log("[audio] SMS_DSP_RECORD: cannot write %s\n", path);
            return;
        }
        shadow_.assign(kMainSize, 0);
        starlet::ar::observe_writes([](std::uint32_t address, const std::uint8_t* data, std::uint32_t size) {
            instance().recorder_.aram_write(address, data, size);
        });
        std::atexit([] { instance().recorder_.close(); });
    }
    static Recording& instance();

    bool active() const { return recorder_.active(); }
    starlet::dsp::Recorder& recorder() { return recorder_; }

    // The console's boot ROM handshake and task upload, as the SDK's __DSP_boot_task performs it.
    void boot(const DSPTaskInfo& task) {
        const std::uint32_t iram = physical(task.iram_mmem_addr);
        const std::uint32_t dram = physical(task.dram_mmem_addr);
        const auto* code = static_cast<const std::uint8_t*>(
            starlet::os::hardware_to_native(iram, kMicrocodeSize - 4 + sizeof(void*)));
        if (!code) {
            port_log("[audio] SMS_DSP_RECORD: no microcode at %08x\n", iram);
            return;
        }
        std::uint8_t image[kMicrocodeSize];
        std::memcpy(image, code, kMicrocodePointer);
        for (int i = 0; i < 4; ++i) image[kMicrocodePointer + i] = std::uint8_t(kMicrocodePointerValue >> (24 - 8 * i));
        std::memcpy(image + kMicrocodePointer + 4, code + kMicrocodePointer + sizeof(void*),
                    kMicrocodeSize - kMicrocodePointer - 4);
        const std::uint32_t hash = starlet::dsp::microcode_hash(image, kMicrocodeSize);
        if (hash != starlet::dsp::kJasystemHash) port_log("[audio] recorded microcode hash %08x\n", hash);

        recorder_.main_access(kResetLoad, shadow_.data() + kResetLoad, 0x1000);
        for (std::uint16_t value : {0x0004, 0x08AC, 0x0805, 0x0844, 0x0864, 0x0854, 0x0954, 0x0954})
            recorder_.control(value);
        recorder_.control(kControlBooted);
        recorder_.mail_out(0x8071FEED, false);
        for (std::uint32_t mail : {0x80F3A001u, iram, 0x80F3A002u, kMicrocodeSize, 0x80F3C002u,
                                   std::uint32_t(task.iram_addr), 0x80F3B002u, dram, 0x80F3D001u,
                                   std::uint32_t(task.dsp_init_vector)})
            recorder_.mail_in(mail);
        if (iram + std::uint64_t(kMicrocodeSize) <= kMainSize) {
            std::memcpy(shadow_.data() + iram, image, kMicrocodeSize);
            recorder_.main_access(iram, shadow_.data() + iram, kMicrocodeSize);
        }
        recorder_.microcode(hash, iram, kMicrocodeSize, std::uint16_t(task.dsp_init_vector));
    }
    void assert_interrupt() { recorder_.control(kControlBooted | kControlCpuInterrupt); }

    // The model's DMA at `address`: main memory as big-endian words, before a write changes it.
    void read(std::uint32_t address, const std::uint16_t* words, std::uint32_t count) {
        if (!in_range(address, count)) return;
        store(address, words, count);
        recorder_.main_access(address, shadow_.data() + address, count * 2);
    }
    void write(std::uint32_t address, const void* host, const std::uint16_t* words, std::uint32_t count,
               DspData data) {
        if (!in_range(address, count)) return;
        std::vector<std::uint16_t> before(count);
        sms::platform::dsp_words_from_host(data, host, before.data(), count);
        store(address, before.data(), count);
        recorder_.main_access(address, shadow_.data() + address, count * 2);
        store(address, words, count);
    }

private:
    // DspBoot hands the task its buffers as cached addresses (OSPhysicalToCached).
    static std::uint32_t physical(const void* cached) {
        return std::uint32_t(reinterpret_cast<std::uintptr_t>(cached)) & kPhysicalMask;
    }
    bool in_range(std::uint32_t address, std::uint32_t count) {
        if (address + std::uint64_t(count) * 2 <= kMainSize) return true;
        if (!warned_) port_log("[audio] SMS_DSP_RECORD: DMA at %08x beyond the recorded memory\n", address);
        warned_ = true;
        return false;
    }
    void store(std::uint32_t address, const std::uint16_t* words, std::uint32_t count) {
        for (std::uint32_t i = 0; i < count; ++i) {
            shadow_[address + 2 * i] = std::uint8_t(words[i] >> 8);
            shadow_[address + 2 * i + 1] = std::uint8_t(words[i]);
        }
    }

    starlet::dsp::Recorder recorder_{kMainSize};
    std::vector<std::uint8_t> shadow_;
    bool warned_ = false;
};

Recording& Recording::instance() {
    static Recording* recording = new Recording();
    return *recording;
}
[[maybe_unused]] Recording& recording_at_startup = Recording::instance();

class Dsp final : public starlet::dsp::Host {
public:
    // SMS_AUDIO_DSP_STATS=1 logs the model's CPU time every 10 s.
    void boot(const DSPTaskInfo& task) {
        starlet::dsp::Options options;
        // On the H700 the split's render thread cost more in waits and wakes than the mixing it
        // moved off this thread.
        options.render_inline = true;
        if (const char* stats = std::getenv("SMS_AUDIO_DSP_STATS")) options.verbosity = std::atoi(stats);
        // JAudio's audio thread queues one message per AI interrupt in a 16-entry queue; queued
        // interrupts after a long stall would fill it and drop the DSP's frame message.
        starlet::ai::latch_interrupts(true);
        if (Recording::instance().active()) Recording::instance().boot(task);
        model_ = starlet::dsp::create_microcode(starlet::dsp::kJasystemHash, *this, options);
        model_->start();
    }
    void mail_to_dsp(std::uint32_t mail) {
        if (Recording::instance().active()) Recording::instance().recorder().mail_in(mail);
        if (model_) model_->mail(mail);
    }
    void cpu_interrupt() {
        if (Recording::instance().active()) Recording::instance().assert_interrupt();
        if (model_) model_->cpu_interrupt();
    }
    bool mail_waiting() {
        std::lock_guard<std::mutex> lock(mutex_);
        return !from_dsp_.empty();
    }
    // A mail with the interrupt raises it when it reaches the mailbox, after the CPU has read the
    // ones before it.
    std::uint32_t read_mail() {
        bool raise = false;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            if (from_dsp_.empty()) return last_read_;
            last_read_ = from_dsp_.front().mail;
            from_dsp_.pop_front();
            raise = !from_dsp_.empty() && from_dsp_.front().interrupt;
        }
        if (raise) raise_cpu_interrupt();
        return last_read_;
    }

    void send_mail(std::uint32_t mail, bool interrupt) override {
        if (Recording::instance().active()) Recording::instance().recorder().mail_out(mail, interrupt);
        bool raise = false;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            raise = interrupt && from_dsp_.empty();
            from_dsp_.push_back({mail, interrupt});
        }
        if (raise) raise_cpu_interrupt();
    }
    void raise_interrupt() override {
        if (Recording::instance().active()) Recording::instance().recorder().interrupt();
        raise_cpu_interrupt();
    }
    void post_interrupt() override { raise_interrupt(); }
    // Every DMA goes through read_main and write_main.
    std::uint8_t* main_memory(std::uint32_t, std::uint32_t) override { return nullptr; }
    bool read_main(std::uint32_t address, std::uint16_t* words, std::uint32_t count,
                   starlet::dsp::DmaData data) override {
        const void* host = starlet::os::hardware_to_native(address, count * 2);
        if (!host) return false;
        sms::platform::dsp_words_from_host(port_data(data), host, words, count);
        if (Recording::instance().active()) Recording::instance().read(address & kPhysicalMask, words, count);
        return true;
    }
    bool write_main(std::uint32_t address, const std::uint16_t* words, std::uint32_t count,
                    starlet::dsp::DmaData data) override {
        void* host = starlet::os::hardware_to_native(address, count * 2);
        if (!host) return false;
        if (Recording::instance().active())
            Recording::instance().write(address & kPhysicalMask, host, words, count, port_data(data));
        sms::platform::dsp_words_to_host(port_data(data), words, host, count);
        return true;
    }
    const std::uint8_t* aram() override { return starlet::ar::memory(); }
    void log(const char* line) override { port_log("[audio] %s\n", line); }

private:
    static void raise_cpu_interrupt() {
        starlet::os::raise_interrupt([] { __DSPHandler(0, nullptr); });
    }

    struct Mail {
        std::uint32_t mail;
        bool interrupt;
    };
    std::unique_ptr<starlet::dsp::Microcode> model_;
    std::mutex mutex_;
    std::deque<Mail> from_dsp_;
    std::uint32_t last_read_ = 0;
};

// Never destroyed: guest threads may still use it while the process exits.
Dsp& dsp = *new Dsp();

}

// The SDK's DSP calls (dsp.c, dsp_task.c). Sunshine runs only the audio task, so there is no task
// switching.
DSPTaskInfo* __DSP_curr_task;
DSPTaskInfo* __DSP_first_task;
DSPTaskInfo* __DSP_last_task;

extern "C" {

void DSPInit(void) {}
u32 DSPCheckMailToDSP(void) { return 0; }
u32 DSPCheckMailFromDSP(void) { return dsp.mail_waiting() ? 1 : 0; }
u32 DSPReadMailFromDSP(void) { return dsp.read_mail(); }
void DSPSendMailToDSP(u32 mail) { dsp.mail_to_dsp(mail); }
void DSPAssertInt(void) { dsp.cpu_interrupt(); }
void __DSP_boot_task(DSPTaskInfo* task) {
    __DSP_curr_task = task;
    dsp.boot(*task);
}
void __DSP_insert_task(DSPTaskInfo*) {}
void __DSP_exec_task(DSPTaskInfo*, DSPTaskInfo*) {}
void __DSP_remove_task(DSPTaskInfo*) {}

}
