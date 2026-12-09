/*
 * ***** BEGIN GPL LICENSE BLOCK *****
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 2
 * of the License, or (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software Foundation,
 * Inc., 51 Franklin Street, Fifth Floor, Boston, MA 02110-1301, USA.
 *
 * The Original Code is Copyright (C) 2001-2002 by NaN Holding BV.
 * All rights reserved.
 *
 * The Original Code is: all of this file.
 *
 * Contributor(s): none yet.
 *
 * ***** END GPL LICENSE BLOCK *****
 * The engine ties all game modules together.
 */

// SPDX-License-Identifier: GPL-3.0-or-later
// Modified for Hamun: adapted fixed-framerate tick rate / bounded frame count
// from UPBGE KX_KetsjiEngine::GetFrameTimes at 4dc87e2d169e922cd4b0749b86f6f04c35b0dd58.
// Replaces stretched time steps with a bounded accumulator and drops backlog.
#include <Hamun/Core/GameTiming.hpp>
#include <algorithm>
#include <cmath>

namespace Hamun::Core {

GameTiming::GameTiming(unsigned int tickRate, unsigned int maxSteps,
                       double maxDeltaSeconds)
    : step_(1.0 / std::clamp(tickRate, 1u, 1000u)),
      maxDelta_(std::isfinite(maxDeltaSeconds) && maxDeltaSeconds > 0.0
                ? std::min(maxDeltaSeconds, 10.0) : 0.25),
      maxSteps_(std::clamp(maxSteps, 1u, 1000u)) {}

TickBatch GameTiming::Advance(double elapsedSeconds) noexcept {
    TickBatch result;
    result.stepSeconds = step_;
    if (!std::isfinite(elapsedSeconds) || elapsedSeconds < 0.0) {
        result.interpolation = remainder_ / step_;
        return result;
    }
    const double dt = std::min(elapsedSeconds, maxDelta_);
    result.acceptedSeconds = dt;
    result.droppedSeconds = elapsedSeconds - dt;
    remainder_ += dt;

    // As many fixed frames as possible for the accumulated elapsed time.
    // Epsilon handles binary rounding at exact tick boundaries.
    const auto frames = static_cast<unsigned int>(
        std::floor(remainder_ / step_ + 1e-10));
    result.steps = std::min(frames, maxSteps_);
    result.droppedSeconds += (frames - result.steps) * step_;
    remainder_ = std::max(0.0, remainder_ - frames * step_);
    result.interpolation = std::clamp(remainder_ / step_, 0.0, 1.0);
    return result;
}

void GameTiming::Reset() noexcept {
    remainder_ = 0.0;
}

} // namespace Hamun::Core
