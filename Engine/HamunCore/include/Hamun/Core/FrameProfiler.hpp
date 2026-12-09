// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <memory>

namespace Hamun::Core {

// CPU elapsed durations only; not a GPU timestamp query.
// One owner/thread per profiler. A window of N keeps the last N valid samples.
class FrameProfiler {
public:
    explicit FrameProfiler(unsigned int window = 120);
    ~FrameProfiler();
    FrameProfiler(const FrameProfiler&) = delete;
    FrameProfiler& operator=(const FrameProfiler&) = delete;
    void RecordSeconds(double seconds);
    [[nodiscard]] double AverageMilliseconds() const;
private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace Hamun::Core
