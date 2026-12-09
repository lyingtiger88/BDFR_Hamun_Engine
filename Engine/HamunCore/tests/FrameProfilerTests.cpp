// SPDX-License-Identifier: GPL-3.0-or-later
#include <Hamun/Core/FrameProfiler.hpp>
#include <cmath>
#include <iostream>
#include <limits>

int main() {
    using Hamun::Core::FrameProfiler;
    FrameProfiler p(3);
    auto check = [](const FrameProfiler& profiler, double expected) {
        const double actual = profiler.AverageMilliseconds();
        if (std::abs(actual - expected) < 1e-8) return true;
        std::cerr << "expected " << expected << ", got " << actual << '\n';
        return false;
    };
    if (!check(p, 0.0)) return 1;
    p.RecordSeconds(0.010);
    if (!check(p, 10.0)) return 2;
    p.RecordSeconds(0.020);
    p.RecordSeconds(0.030);
    if (!check(p, 20.0)) return 3;
    p.RecordSeconds(0.040);
    if (!check(p, 30.0)) return 4;
    p.RecordSeconds(-1.0);
    p.RecordSeconds(std::numeric_limits<double>::quiet_NaN());
    p.RecordSeconds(std::numeric_limits<double>::infinity());
    p.RecordSeconds(86401.0);
    if (!check(p, 30.0)) return 5;
    FrameProfiler one(0);
    one.RecordSeconds(0.001);
    one.RecordSeconds(0.002);
    if (!check(one, 2.0)) return 6;
    one.RecordSeconds(0.0);
    if (!check(one, 0.0)) return 7;
    if (!check(p, 30.0)) return 8;
    return 0;
}
