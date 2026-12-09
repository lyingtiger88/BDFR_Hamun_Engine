// SPDX-License-Identifier: GPL-3.0-or-later
#include <Hamun/Core/GameTiming.hpp>
#include <cmath>
#include <iostream>
#include <limits>

int main() {
    using Hamun::Core::GameTiming;
    auto near = [](double a, double b) { return std::abs(a - b) < 1e-8; };
    GameTiming timing;
    auto a = timing.Advance(1.0 / 120.0);
    if (a.steps != 0 || !near(a.interpolation, 0.5)) return 1;
    auto b = timing.Advance(1.0 / 120.0);
    if (b.steps != 1 || !near(b.stepSeconds, 1.0 / 60.0)) return 2;
    auto c = timing.Advance(1.0);
    if (c.steps != 5 || !near(c.droppedSeconds, 1.0 - 5.0 / 60.0)) return 3;
    if (timing.Advance(0.0).steps != 0) return 4;
    timing.Reset();
    unsigned int count = 0;
    for (int i = 0; i < 144; ++i)
        count += timing.Advance(1.0 / 144.0).steps;
    if (count != 60) { std::cerr << "ticks: " << count << '\n'; return 5; }
    timing.Reset();
    if (timing.Advance(-1.0).steps != 0 ||
        timing.Advance(std::numeric_limits<double>::quiet_NaN()).steps != 0 ||
        timing.Advance(std::numeric_limits<double>::infinity()).steps != 0)
        return 6;
    if (timing.Advance(1.0 / 60.0).steps != 1) return 7;
    GameTiming configured(30, 2, 0.1);
    auto d = configured.Advance(0.2);
    if (d.steps != 2 || !near(d.stepSeconds, 1.0 / 30.0) ||
        !near(d.droppedSeconds, 0.2 - 2.0 / 30.0)) return 8;
    (void)timing.Advance(0.008); // partial tick discarded by reset
    timing.Reset();
    if (!near(timing.Advance(0.0).interpolation, 0.0)) return 9;
    return 0;
}
