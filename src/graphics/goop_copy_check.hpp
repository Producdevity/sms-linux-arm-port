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
    // After a pause the memory may belong to another stage's map.
    static constexpr std::chrono::milliseconds longest_wait{500};

    std::vector<std::uint8_t> prediction;

    void start(Clock::time_point now) {
        started_ = now;
        waiting_ = true;
    }
    bool waiting() const { return waiting_; }
    std::optional<std::size_t> finish(Clock::time_point now, bool landed, const std::uint8_t* memory,
                                      std::size_t bytes) {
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
