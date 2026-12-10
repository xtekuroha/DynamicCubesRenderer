#include "dcr/terminal/frame_clock.hpp"

#include <algorithm>
#include <cmath>
#include <numeric>

namespace dcr {

FrameClock::FrameClock(TimePoint start) noexcept : lastTick_(start) {}

double FrameClock::clampDelta(double seconds) noexcept {
    if (!std::isfinite(seconds) || seconds <= 0.0) {
        return 0.0;
    }
    return std::min(seconds, kMaximumDeltaSeconds);
}

FrameTick FrameClock::tick(TimePoint now) noexcept {
    const double rawDelta = std::chrono::duration<double>(now - lastTick_).count();
    lastTick_ = now;
    return {clampDelta(rawDelta), std::max(0.0, rawDelta)};
}

void FrameClock::recordFrameDuration(double seconds) noexcept {
    if (!std::isfinite(seconds) || seconds <= 0.0) {
        return;
    }
    samples_[nextSample_] = seconds;
    nextSample_ = (nextSample_ + 1U) % kSampleCapacity;
    sampleCount_ = std::min(sampleCount_ + 1U, kSampleCapacity);
}

double FrameClock::averageFps() const noexcept {
    const double average = averageFrameMilliseconds();
    return average > 0.0 ? 1000.0 / average : 0.0;
}

double FrameClock::averageFrameMilliseconds() const noexcept {
    if (sampleCount_ == 0U) {
        return 0.0;
    }
    const double total =
        std::accumulate(samples_.begin(), samples_.begin() + static_cast<std::ptrdiff_t>(sampleCount_), 0.0);
    return total * 1000.0 / static_cast<double>(sampleCount_);
}

std::optional<FrameClock::TimePoint> FrameClock::deadlineFor(TimePoint frameStart, int targetFps) noexcept {
    if (targetFps <= 0) {
        return std::nullopt;
    }
    const auto period = std::chrono::duration_cast<Clock::duration>(
        std::chrono::duration<double>(1.0 / static_cast<double>(targetFps)));
    return frameStart + period;
}

} // namespace dcr
