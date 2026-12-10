// SPDX-License-Identifier: GPL-3.0-or-later
#include <Hamun/Core/FrameProfiler.hpp>
#include "KX_TimeLogger.h"
#include <algorithm>
#include <cmath>

namespace Hamun::Core {
struct FrameProfiler::Impl {
    // KX_TimeLogger includes the current, unfinished bucket in its capacity.
    explicit Impl(unsigned int window)
        : logger(std::clamp(window, 1u, 4096u) + 1u) {
        logger.NextMeasurement(0.0);
    }
    KX_TimeLogger logger;
};

FrameProfiler::FrameProfiler(unsigned int window)
    : impl_(std::make_unique<Impl>(window)) {}
FrameProfiler::~FrameProfiler() = default;

void FrameProfiler::RecordSeconds(double seconds) {
    // Independent synthetic interval per sample; no wall-clock dependency.
    if (!std::isfinite(seconds) || seconds < 0.0 || seconds > 86400.0)
        return;
    impl_->logger.StartLog(0.0);
    impl_->logger.NextMeasurement(seconds);
}

double FrameProfiler::AverageMilliseconds() const {
    return impl_->logger.GetAverage() * 1000.0;
}
} // namespace Hamun::Core
