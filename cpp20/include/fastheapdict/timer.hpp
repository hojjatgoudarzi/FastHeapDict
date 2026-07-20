#pragma once

#include <chrono>

namespace fastheapdict {

class Timer {
public:
    Timer() noexcept : start_(Clock::now()) {}

    void reset() noexcept {
        start_ = Clock::now();
    }

    [[nodiscard]] double seconds() const noexcept {
        return std::chrono::duration<double>(Clock::now() - start_).count();
    }

private:
    using Clock = std::chrono::steady_clock;
    Clock::time_point start_;
};

} // namespace fastheapdict
