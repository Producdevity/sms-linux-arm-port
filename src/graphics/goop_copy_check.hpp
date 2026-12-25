// The comparison of one CPU-made goop copy with the GPU's, made when the map is next copied.
#pragma once

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace sms::graphics {

class GoopCopyCheck {
public:
    using Clock = std::chrono::steady_clock;
    // Each map is copied every frame in play. After a longer pause the memory may be another stage's.
    static constexpr std::chrono::milliseconds longest_wait{500};

    std::vector<std::uint8_t> prediction;

    void start(Clock::time_point now) {
        started_ = now;
        waiting_ = true;
    }
    bool waiting() const { return waiting_; }
    // Ends the check. The number of bytes that differ, or nothing if the memory cannot hold the copy.
    std::optional<std::size_t> finish(Clock::time_point now, bool landed, const std::uint8_t* memory, std::size_t bytes) {
        waiting_ = false;
        if (!landed || prediction.size() != bytes || now - started_ > longest_wait) return std::nullopt;
        std::size_t differ = 0;
        for (std::size_t i = 0; i < bytes; ++i) differ += memory[i] != prediction[i];
        return differ;
    }

private:
    Clock::time_point started_;
    bool waiting_ = false;
};

}
