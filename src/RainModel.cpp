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

#include "RainModel.hpp"
#include "Constants.hpp"
#include <algorithm>
#include <cmath>

namespace
{
    irr::f32 clampValue(irr::f32 value, irr::f32 low, irr::f32 high)
    {
        if (value < low) {
            return low;
        }
        if (value > high) {
            return high;
        }
        return value;
    }

    irr::f32 lerpValue(irr::f32 a, irr::f32 b, irr::f32 t)
    {
        return a + (b - a) * t;
    }

    irr::f32 smoothingAlpha(irr::f32 dt, irr::f32 timeConstant)
    {
        if (timeConstant <= 0.0f) {
            return 1.0f;
        }
        return 1.0f - std::exp(-dt / timeConstant);
    }
}

RainModel::RainModel(const RainModelParams& params)
    : params(params)
    , state()
    , prevCameraPos(0.0f, 0.0f, 0.0f)
    , hasPrevCameraPos(false)
{
}

void RainModel::reset()
{
    state = RainModelState();
    prevCameraPos = irr::core::vector3df(0.0f, 0.0f, 0.0f);
    hasPrevCameraPos = false;
}

void RainModel::applyCameraOffset(irr::f32 dx, irr::f32 dy, irr::f32 dz)
{
    if (hasPrevCameraPos) {
        prevCameraPos.X += dx;
        prevCameraPos.Y += dy;
        prevCameraPos.Z += dz;
    }
}

irr::core::vector3df RainModel::computeWindFlowVelocity(irr::f32 windFromDeg, irr::f32 windSpeedKts, irr::f32 maxWindSpeedMps)
{
    irr::f32 speedMps = std::max(0.0f, windSpeedKts) * KTS_TO_MPS;
    if (maxWindSpeedMps > 0.0f && speedMps > maxWindSpeedMps) {
        speedMps = maxWindSpeedMps;
    }
    // Same convention as ManOverboard.cpp: windDirection is where wind comes FROM.
    const irr::f32 flowDirRad = (windFromDeg + 180.0f) * irr::core::DEGTORAD;
    const irr::f32 windX = speedMps * std::sin(flowDirRad);
    const irr::f32 windZ = speedMps * std::cos(flowDirRad);
    return irr::core::vector3df(windX, 0.0f, windZ);
}

irr::core::vector3df RainModel::clampRelativeVelocity(const irr::core::vector3df& rawRelVel, const RainModelParams& params)
{
    irr::core::vector3df rel = rawRelVel;

    // Limit extreme horizontal-to-vertical tilt ratio so storm + high ship speed stays legible
    const irr::f32 absY = std::fabs(rel.Y);
    if (absY > 1e-4f && params.maxTiltRatio > 0.0f) {
        const irr::f32 horizLen = std::sqrt(rel.X * rel.X + rel.Z * rel.Z);
        const irr::f32 maxHoriz = absY * params.maxTiltRatio;
        if (horizLen > maxHoriz) {
            const irr::f32 scale = maxHoriz / horizLen;
            rel.X *= scale;
            rel.Z *= scale;
        }
    }

    // Clamp total relative speed magnitude
    const irr::f32 totalLen = rel.getLength();
    if (params.maxRelativeSpeedMps > 0.0f && totalLen > params.maxRelativeSpeedMps) {
        rel *= (params.maxRelativeSpeedMps / totalLen);
    }

    return rel;
}

irr::f32 RainModel::normalizeIntensity(irr::f32 intensity, const RainModelParams& params)
{
    const irr::f32 sat = std::min(params.saturationIntensity, params.maxIntensity);
    const irr::f32 maxScale = std::max(1.0f, params.maxEffectScale);
    if (sat <= params.minIntensity) {
        return 0.0f;
    }
    if (intensity <= params.minIntensity) {
        return 0.0f;
    }
    if (intensity <= sat) {
        return clampValue((intensity - params.minIntensity) / (sat - params.minIntensity), 0.0f, 1.0f);
    }
    const irr::f32 stormSpan = params.maxIntensity - sat;
    if (stormSpan <= 0.0f) {
        return 1.0f;
    }
    const irr::f32 t = clampValue((intensity - sat) / stormSpan, 0.0f, 1.0f);
    return clampValue(1.0f + t * (maxScale - 1.0f), 1.0f, maxScale);
}

const RainModelState& RainModel::update(const RainModelInput& input)
{
    if (input.dt <= 0.0f) {
        return state;
    }

    const irr::f32 target = clampValue(input.targetIntensity, params.minIntensity, params.maxIntensity);
    const irr::f32 intensityAlpha = smoothingAlpha(input.dt, params.intensityTimeConstant);
    state.intensity = clampValue(
        state.intensity + (target - state.intensity) * intensityAlpha,
        params.minIntensity,
        params.maxIntensity
    );
    if (target <= params.minIntensity && state.intensity < params.activeThreshold) {
        state.intensity = params.minIntensity;
    }

    // Update smoothed camera velocity, resetting on large position jumps
    if (!hasPrevCameraPos) {
        prevCameraPos = input.cameraPos;
        hasPrevCameraPos = true;
        state.cameraVelocity = irr::core::vector3df(0.0f, 0.0f, 0.0f);
    } else {
        const irr::core::vector3df deltaPos = input.cameraPos - prevCameraPos;
        const irr::f32 dist = deltaPos.getLength();
        if (dist > params.cameraJumpThresholdM) {
            state.cameraVelocity = irr::core::vector3df(0.0f, 0.0f, 0.0f);
        } else {
            const irr::core::vector3df instantVel = deltaPos * (1.0f / input.dt);
            const irr::f32 camAlpha = smoothingAlpha(input.dt, params.cameraVelTimeConstant);
            state.cameraVelocity += (instantVel - state.cameraVelocity) * camAlpha;
        }
        prevCameraPos = input.cameraPos;
    }

    const irr::f32 effectScale = normalizeIntensity(state.intensity, params);
    state.effectScale = effectScale;

    state.active = state.intensity > params.activeThreshold;
    state.windFlowVelocity = computeWindFlowVelocity(input.windFromDeg, input.windSpeedKts, params.maxWindSpeedMps);

    if (!state.active) {
        state.effectScale = 0.0f;
        state.density = 0.0f;
        state.fallSpeed = 0.0f;
        state.opacity = 0.0f;
        state.dropVelocity = state.windFlowVelocity;
        state.relativeVelocity = clampRelativeVelocity(state.dropVelocity - state.cameraVelocity, params);
        state.streakLength = 0.0f;
        return state;
    }

    // effectScale is 0..1 up to saturationIntensity (level 5 = former full storm),
    // then continues to maxEffectScale (level 10) for stronger density/opacity/speed.
    const irr::f32 maxScale = std::max(1.0f, params.maxEffectScale);
    const irr::f32 baseScale = std::min(effectScale, 1.0f);
    const irr::f32 stormT = (effectScale > 1.0f && maxScale > 1.0f)
        ? clampValue((effectScale - 1.0f) / (maxScale - 1.0f), 0.0f, 1.0f)
        : 0.0f;

    const irr::f32 densityNorm = params.densityAtSaturation * std::pow(baseScale, std::max(0.1f, params.densityExponent));
    const irr::f32 opacityNorm = std::pow(baseScale, std::max(0.1f, params.opacityExponent));
    state.density = clampValue(lerpValue(params.densityMin, params.densityMax, clampValue(densityNorm, 0.0f, 1.0f)), 0.0f, 1.0f);
    state.opacity = clampValue(lerpValue(params.opacityMin, params.opacityMax, opacityNorm), 0.0f, 1.0f);
    state.fallSpeed = std::max(0.0f, lerpValue(params.fallSpeedMin, params.fallSpeedMax, baseScale));
    if (stormT > 0.0f) {
        state.density = lerpValue(state.density, params.densityMax, stormT);
        state.opacity = lerpValue(state.opacity, params.opacityStormMax, stormT);
        state.fallSpeed = lerpValue(state.fallSpeed, params.fallSpeedStormMax, stormT);
    }

    state.dropVelocity = state.windFlowVelocity + irr::core::vector3df(0.0f, -state.fallSpeed, 0.0f);
    state.relativeVelocity = clampRelativeVelocity(state.dropVelocity - state.cameraVelocity, params);

    const irr::f32 relSpeed = state.relativeVelocity.getLength();
    state.streakLength = clampValue(relSpeed * params.exposureTime, params.minStreakLength, params.maxStreakLength);

    return state;
}
