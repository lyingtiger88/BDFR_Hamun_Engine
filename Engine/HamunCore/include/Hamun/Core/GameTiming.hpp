// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstdint>

namespace Hamun::Core {

struct TickBatch {
    unsigned int steps = 0;
    double stepSeconds = 0.0;
    double acceptedSeconds = 0.0;
    double droppedSeconds = 0.0;
    double interpolation = 0.0;
};

// Fixed-step simulation scheduler. One owner/thread. Rendering and input
// may run at a different rate. Excess backlog is dropped, not stretched.
class GameTiming {
public:
    explicit GameTiming(unsigned int tickRate = 60,
                        unsigned int maxSteps = 5,
                        double maxDeltaSeconds = 0.25);
    [[nodiscard]] TickBatch Advance(double elapsedSeconds) noexcept;
    void Reset() noexcept;
private:
    double step_;
    double maxDelta_;
    double remainder_ = 0.0;
    unsigned int maxSteps_;
};

} // namespace Hamun::Core
