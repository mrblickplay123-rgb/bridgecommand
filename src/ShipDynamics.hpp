/*   Bridge Command 5.0 Ship Simulator
     Copyright (C) 2026 Bridge Command contributors

     This program is free software; you can redistribute it and/or modify
     it under the terms of the GNU General Public License version 2 as
     published by the Free Software Foundation

     This program is distributed in the hope that it will be useful,
     but WITHOUT ANY WARRANTY; without even the implied warranty of
     MERCHANTABILITY Or FITNESS For A PARTICULAR PURPOSE.  See the
     GNU General Public License For more details.

     You should have received a copy of the GNU General Public License along
     with this program; if not, write to the Free Software Foundation, Inc.,
     51 Franklin Street, Fifth Floor, Boston, MA 02110-1301 USA. */

#ifndef __SHIP_DYNAMICS_HPP_INCLUDED__
#define __SHIP_DYNAMICS_HPP_INCLUDED__

#include <cmath>

// Pure, scene-independent propulsion and rate-limiting helpers extracted from OwnShip.
namespace ShipDynamics
{
    inline float sign(float value)
    {
        if (value > 0.0f) {
            return 1.0f;
        }
        if (value < 0.0f) {
            return -1.0f;
        }
        return 0.0f;
    }

    // Moves `current` toward `target` by at most `maxDelta` (assuming maxDelta >= 0).
    inline float stepRateLimited(float current, float target, float maxDelta)
    {
        if (current < target) {
            if (current < (target - maxDelta)) {
                return current + maxDelta;
            }
            return target;
        }
        if (current > (target + maxDelta)) {
            return current - maxDelta;
        }
        return target;
    }

    // Prevents a non-zero engine setting from dropping below idle RPM while preserving sign.
    inline float clampToIdle(float engineSetting, float idleEngine)
    {
        if (std::fabs(engineSetting) < idleEngine) {
            return idleEngine * sign(engineSetting);
        }
        return engineSetting;
    }

    // Matches OwnShip azimuth engine update: rate limit followed by idle clamp.
    inline float stepAzimuthEngine(float current, float target, float maxDelta, float idleEngine)
    {
        const float next = stepRateLimited(current, target, maxDelta);
        return clampToIdle(next, idleEngine);
    }

    // Advances a control value by `rate * deltaTime` and clamps to [minVal, maxVal].
    inline float stepClamped(float current, float rate, float deltaTime, float minVal, float maxVal)
    {
        float next = current + rate * deltaTime;
        if (next > maxVal) {
            return maxVal;
        }
        if (next < minVal) {
            return minVal;
        }
        return next;
    }

    // Quadratic aerodynamic drag force matching OwnShip::update.
    inline float windDragForce(float relWindSpeedMps, float airDensity, float area)
    {
        return -1.0f * (relWindSpeedMps * relWindSpeedMps) * sign(relWindSpeedMps) * 0.5f * airDensity * area;
    }
}

#endif // __SHIP_DYNAMICS_HPP_INCLUDED__
