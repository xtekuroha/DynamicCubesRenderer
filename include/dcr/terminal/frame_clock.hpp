#pragma once

#include <array>
#include <chrono>
#include <cstddef>
#include <optional>

namespace dcr {

struct FrameTick {
    double deltaSeconds{};
    double rawDeltaSeconds{};
};

class FrameClock {
public:
    using Clock = std::chrono::steady_clock;
    using TimePoint = Clock::time_point;

    static constexpr double kMaximumDeltaSeconds = 0.1;

    explicit FrameClock(TimePoint start = Clock::now()) noexcept;

    [[nodiscard]] FrameTick tick(TimePoint now) noexcept;
    void recordFrameDuration(double seconds) noexcept;

    [[nodiscard]] double averageFps() const noexcept;
    [[nodiscard]] double averageFrameMilliseconds() const noexcept;
    [[nodiscard]] std::size_t sampleCount() const noexcept {
        return sampleCount_;
    }

    [[nodiscard]] static double clampDelta(double seconds) noexcept;
    [[nodiscard]] static std::optional<TimePoint> deadlineFor(TimePoint frameStart, int targetFps) noexcept;

private:
    static constexpr std::size_t kSampleCapacity = 120U;

    TimePoint lastTick_{};
    std::array<double, kSampleCapacity> samples_{};
    std::size_t sampleCount_{};
    std::size_t nextSample_{};
};

void waitUntilFrame(FrameClock::TimePoint deadline);

} // namespace dcr
