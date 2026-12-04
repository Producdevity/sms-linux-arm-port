// The console's audio DSP: Starlet's model of Sunshine's JASystem microcode (starlet::dsp) behind
// the SDK's DSP calls, with starlet::os interrupts, starlet::ar's ARAM and the game's memory.
// The audio interface that plays the mixed frames is starlet::ai.
#include "platform/dsp_byte_order.hpp"

#include "starlet/ai/ai.hpp"
#include "starlet/ar/ar.hpp"
#include "starlet/dsp/microcode.hpp"
#include "starlet/os/game_memory.hpp"
#include "starlet/os/guest_cpu.hpp"

#include <JSystem/JAudio/JASystem/JASDSPInterface.hpp>
#include <dolphin/dsp.h>

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <deque>
#include <memory>
#include <mutex>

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

class Dsp final : public starlet::dsp::Host {
public:
    // SMS_AUDIO_DSP_STATS=1 logs the model's CPU time every 10 s.
    void boot() {
        starlet::dsp::Options options;
        // On the H700 the split's render thread cost more in waits and wakes than the mixing it
        // moved off this thread.
        options.render_inline = true;
        if (const char* stats = std::getenv("SMS_AUDIO_DSP_STATS")) options.verbosity = std::atoi(stats);
        // JAudio's audio thread queues one message per AI interrupt in a 16-entry queue; queued
        // interrupts after a long stall would fill it and drop the DSP's frame message.
        starlet::ai::latch_interrupts(true);
        model_ = starlet::dsp::create_microcode(starlet::dsp::kJasystemHash, *this, options);
        model_->start();
    }
    void mail_to_dsp(std::uint32_t mail) {
        if (model_) model_->mail(mail);
    }
    void cpu_interrupt() {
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
        if (raise) raise_interrupt();
        return last_read_;
    }

    void send_mail(std::uint32_t mail, bool interrupt) override {
        bool raise = false;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            raise = interrupt && from_dsp_.empty();
            from_dsp_.push_back({mail, interrupt});
        }
        if (raise) raise_interrupt();
    }
    void raise_interrupt() override {
        starlet::os::raise_interrupt([] { __DSPHandler(0, nullptr); });
    }
    void post_interrupt() override { raise_interrupt(); }
    // Every DMA goes through read_main and write_main.
    std::uint8_t* main_memory(std::uint32_t, std::uint32_t) override { return nullptr; }
    bool read_main(std::uint32_t address, std::uint16_t* words, std::uint32_t count,
                   starlet::dsp::DmaData data) override {
        const void* host = starlet::os::hardware_to_native(address, count * 2);
        if (!host) return false;
        sms::platform::dsp_words_from_host(port_data(data), host, words, count);
        return true;
    }
    bool write_main(std::uint32_t address, const std::uint16_t* words, std::uint32_t count,
                    starlet::dsp::DmaData data) override {
        void* host = starlet::os::hardware_to_native(address, count * 2);
        if (!host) return false;
        sms::platform::dsp_words_to_host(port_data(data), words, host, count);
        return true;
    }
    const std::uint8_t* aram() override { return starlet::ar::memory(); }
    void log(const char* line) override { port_log("[audio] %s\n", line); }

private:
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
    dsp.boot();
}
void __DSP_insert_task(DSPTaskInfo*) {}
void __DSP_exec_task(DSPTaskInfo*, DSPTaskInfo*) {}
void __DSP_remove_task(DSPTaskInfo*) {}

}
