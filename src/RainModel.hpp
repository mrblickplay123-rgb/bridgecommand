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

#ifndef __RAINMODEL_HPP_INCLUDED__
#define __RAINMODEL_HPP_INCLUDED__

#include "irrlicht.h"

struct RainModelParams
{
    irr::f32 minIntensity = 0.0f;
    irr::f32 maxIntensity = 10.0f;
    irr::f32 saturationIntensity = 5.0f; // former full-strength reference (effect scale 1.0)
    irr::f32 maxEffectScale = 1.5f; // level 10 continues increasing visual/weather strength up to 1.5x
    irr::f32 intensityTimeConstant = 0.75f; // seconds (0.5 - 1.0 s)
    irr::f32 activeThreshold = 1e-4f;

    // Terminal fall speed range (m/s)
    irr::f32 fallSpeedMin = 0.0f;
    irr::f32 fallSpeedMax = 13.5f; // 1.5x former 9 m/s at saturationIntensity
    irr::f32 fallSpeedStormMax = 17.25f; // 1.5x former 11.5 m/s at maxIntensity

    // Normalized density range (0..1)
    irr::f32 densityMin = 0.0f;
    irr::f32 densityMax = 1.0f;
    irr::f32 densityAtSaturation = 0.6667f; // 15k of the 22.5k pool at level 5; all 22.5k at level 10
    irr::f32 densityExponent = 0.85f; // <1 lifts sparse/drizzle levels into view

    // Streak opacity range (0..1)
    irr::f32 opacityMin = 0.0f;
    irr::f32 opacityMax = 1.0f; // 1.5x former 0.78, clamped at full alpha, reached at saturationIntensity
    irr::f32 opacityStormMax = 1.0f; // absolute max at maxIntensity (already full alpha)
    irr::f32 opacityExponent = 0.40f; // lifts low/mid opacity toward the 1.5x visual boost

    // Streak length = |relativeVelocity| * exposureTime, clamped
    irr::f32 exposureTime = 0.045f; // 1.5x former 0.030 s
    irr::f32 minStreakLength = 0.075f; // meters, 1.5x former 0.05
    irr::f32 maxStreakLength = 1.8f; // meters, 1.5x former 1.2

    // Extreme storm + ship speed clamping for visually plausible tilt/speed
    irr::f32 maxWindSpeedMps = 52.5f; // m/s (~102 kts), 1.5x former 35
    irr::f32 maxRelativeSpeedMps = 60.0f; // m/s, 1.5x former 40
    irr::f32 maxTiltRatio = 3.0f; // max |horizontal| / |vertical| ratio when falling

    // Camera velocity smoothing and jump reset (e.g. 1000 m normalization, teleport)
    irr::f32 cameraVelTimeConstant = 0.25f; // seconds
    irr::f32 cameraJumpThresholdM = 50.0f; // meters
};

struct RainModelInput
{
    irr::f32 dt = 0.0f;
    irr::f32 targetIntensity = 0.0f; // 0..10
    irr::f32 windFromDeg = 0.0f; // degrees, direction wind blows FROM
    irr::f32 windSpeedKts = 0.0f; // knots
    irr::core::vector3df cameraPos = irr::core::vector3df(0.0f, 0.0f, 0.0f);
};

struct RainModelState
{
    irr::f32 intensity = 0.0f; // smoothed 0..10
    irr::f32 effectScale = 0.0f; // 0..maxEffectScale: 1.0 at level 5, up to 1.5 at level 10
    irr::f32 density = 0.0f; // 0..1
    irr::f32 fallSpeed = 0.0f; // m/s (positive downward magnitude)
    irr::core::vector3df windFlowVelocity = irr::core::vector3df(0.0f, 0.0f, 0.0f); // m/s
    irr::core::vector3df dropVelocity = irr::core::vector3df(0.0f, 0.0f, 0.0f); // m/s
    irr::core::vector3df cameraVelocity = irr::core::vector3df(0.0f, 0.0f, 0.0f); // m/s
    irr::core::vector3df relativeVelocity = irr::core::vector3df(0.0f, 0.0f, 0.0f); // m/s
    irr::f32 streakLength = 0.0f; // meters
    irr::f32 opacity = 0.0f; // 0..1
    bool active = false;
};

class RainModel
{
public:
    explicit RainModel(const RainModelParams& params = RainModelParams());

    const RainModelState& update(const RainModelInput& input);
    void reset();
    void applyCameraOffset(irr::f32 dx, irr::f32 dy, irr::f32 dz);

    const RainModelState& getState() const { return state; }
    const RainModelParams& getParams() const { return params; }

    static irr::core::vector3df computeWindFlowVelocity(irr::f32 windFromDeg, irr::f32 windSpeedKts, irr::f32 maxWindSpeedMps = 52.5f);
    static irr::core::vector3df clampRelativeVelocity(const irr::core::vector3df& rawRelVel, const RainModelParams& params);
    static irr::f32 normalizeIntensity(irr::f32 intensity, const RainModelParams& params);

private:
    RainModelParams params;
    RainModelState state;
    irr::core::vector3df prevCameraPos;
    bool hasPrevCameraPos;
};

#endif
