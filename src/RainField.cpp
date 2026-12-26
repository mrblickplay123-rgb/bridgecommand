/*   Bridge Command 5.0 Ship Simulator
     Copyright (C) 2026 Bridge Command contributors

     This program is free software; you can redistribute it and/or modify
     it under the terms of the GNU General Public License version 2 as
     published by the Free Software Foundation.

     This program is distributed in the hope that it will be useful,
     but WITHOUT ANY WARRANTY; without even the implied warranty of
     MERCHANTABILITY Or FITNESS For A PARTICULAR PURPOSE.  See the
     GNU General Public License for more details.

     You should have received a copy of the GNU General Public License along
     with this program; if not, write to the Free Software Foundation, Inc.,
     51 Franklin Street, Fifth Floor, Boston, MA 02110-1301 USA. */

#include "RainField.hpp"

#include <algorithm>
#include <cmath>

namespace
{
    const irr::f32 kPi = 3.14159265358979323846f;
}

RainField::RainField()
    : RainField(RainFieldParams())
{
}

RainField::RainField(const RainFieldParams& params)
    : params(params)
    , rngState(params.seed)
    , splashCursor(0)
    , activeDropCount(0)
    , activeSplashCount(0)
    , eligibleDropCount(0)
    , lastBottomY(0.0f)
    , lastTopY(0.0f)
    , initialized(false)
{
    reset();
}

void RainField::reset()
{
    rngState = (params.seed != 0u) ? params.seed : 0x51A7C0DEu;
    splashCursor = 0;
    activeDropCount = 0;
    activeSplashCount = 0;
    eligibleDropCount = 0;
    initialized = false;
    ensureBuffers();
}

void RainField::ensureBuffers()
{
    drops.assign(params.dropCount, Drop());
    splashes.assign(params.maxSplashes, Splash());
    rainVertices.assign(params.dropCount * 4, irr::video::S3DVertex());
    rainIndices.assign(params.dropCount * 6, 0);
    splashVertices.assign(params.maxSplashes * 4, irr::video::S3DVertex());
    splashIndices.assign(params.maxSplashes * 6, 0);

    for (irr::u32 i = 0; i < params.dropCount; ++i) {
        const irr::u32 vBase = i * 4;
        const irr::u32 iBase = i * 6;
        rainIndices[iBase + 0] = vBase + 0;
        rainIndices[iBase + 1] = vBase + 1;
        rainIndices[iBase + 2] = vBase + 2;
        rainIndices[iBase + 3] = vBase + 0;
        rainIndices[iBase + 4] = vBase + 2;
        rainIndices[iBase + 5] = vBase + 3;

        rainVertices[vBase + 0].TCoords.set(0.0f, 0.0f);
        rainVertices[vBase + 1].TCoords.set(1.0f, 0.0f);
        rainVertices[vBase + 2].TCoords.set(1.0f, 1.0f);
        rainVertices[vBase + 3].TCoords.set(0.0f, 1.0f);
    }

    for (irr::u32 i = 0; i < params.maxSplashes; ++i) {
        const irr::u16 vBase = static_cast<irr::u16>(i * 4);
        const irr::u32 iBase = i * 6;
        splashIndices[iBase + 0] = vBase + 0;
        splashIndices[iBase + 1] = vBase + 1;
        splashIndices[iBase + 2] = vBase + 2;
        splashIndices[iBase + 3] = vBase + 0;
        splashIndices[iBase + 4] = vBase + 2;
        splashIndices[iBase + 5] = vBase + 3;

        splashVertices[vBase + 0].TCoords.set(0.0f, 0.0f);
        splashVertices[vBase + 1].TCoords.set(1.0f, 0.0f);
        splashVertices[vBase + 2].TCoords.set(1.0f, 1.0f);
        splashVertices[vBase + 3].TCoords.set(0.0f, 1.0f);
    }
}

irr::f32 RainField::clampF(irr::f32 value, irr::f32 low, irr::f32 high)
{
    if (value < low) {
        return low;
    }
    if (value > high) {
        return high;
    }
    return value;
}

irr::f32 RainField::lerpF(irr::f32 a, irr::f32 b, irr::f32 t)
{
    return a + (b - a) * t;
}

irr::f32 RainField::smoothstep(irr::f32 edge0, irr::f32 edge1, irr::f32 x)
{
    const irr::f32 denom = edge1 - edge0;
    if (denom <= 1e-6f) {
        return (x >= edge1) ? 1.0f : 0.0f;
    }
    const irr::f32 t = clampF((x - edge0) / denom, 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

irr::f32 RainField::nextRand01()
{
    irr::u32 x = rngState;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    rngState = x;
    return static_cast<irr::f32>(x & 0x00FFFFFFu) / static_cast<irr::f32>(0x01000000u);
}

RainTint RainField::computeTint(const irr::video::SColor& ambientColor, irr::f32 ambientLevel)
{
    const irr::f32 level = clampF(ambientLevel, 0.0f, 1.0f);
    const irr::f32 scale = 0.25f + 0.75f * level;

    RainTint tint;
    tint.scale = scale;
    tint.r = static_cast<irr::u32>(clampF(static_cast<irr::f32>(ambientColor.getRed()) * scale, 0.0f, 255.0f) + 0.5f);
    tint.g = static_cast<irr::u32>(clampF(static_cast<irr::f32>(ambientColor.getGreen()) * scale, 0.0f, 255.0f) + 0.5f);
    tint.b = static_cast<irr::u32>(clampF(static_cast<irr::f32>(ambientColor.getBlue()) * scale, 0.0f, 255.0f) + 0.5f);
    return tint;
}

irr::f32 RainField::maxStreakLengthForDistance(irr::f32 distance, irr::f32 maxAngleRad)
{
    if (distance <= 0.0f) {
        return 0.0f;
    }
    const irr::f32 angle = clampF(maxAngleRad, 0.001f, 1.4f);
    return 2.0f * distance * std::tan(0.5f * angle);
}

irr::f32 RainField::widthForDistance(
    irr::f32 distance,
    irr::f32 widthPixels,
    irr::f32 pixelsPerRadian,
    irr::f32 minWidthWorld,
    irr::f32 maxWidthWorld)
{
    if (distance <= 0.0f || pixelsPerRadian <= 1e-3f) {
        return minWidthWorld;
    }
    const irr::f32 widthWorld = distance * widthPixels / pixelsPerRadian;
    return clampF(widthWorld, minWidthWorld, maxWidthWorld);
}

irr::core::vector3df RainField::gustOffset(
    const irr::core::vector3df& position,
    irr::f32 time,
    irr::f32 windSpeedMps,
    const RainFieldParams& params)
{
    const irr::f32 t = time * params.gustTimeScale;
    const irr::f32 gx = 0.65f * std::sin(position.Z * 0.31f + t * 1.13f + std::sin(position.X * 0.17f - t * 0.41f))
                      + 0.35f * std::sin(position.X * 0.73f + position.Z * 0.41f - t * 1.71f + 1.3f);
    const irr::f32 gz = 0.65f * std::cos(position.X * 0.29f - t * 0.97f + std::sin(position.Z * 0.19f + t * 0.53f))
                      + 0.35f * std::cos(position.X * 0.67f - position.Z * 0.53f + t * 1.53f + 0.4f);
    const irr::f32 gy = std::sin((position.X + position.Z) * 0.37f + t * 1.90f);

    const irr::f32 amplitude = std::max(0.0f, params.gustAmplitude + std::max(0.0f, windSpeedMps) * params.gustWindFactor);
    return irr::core::vector3df(
        gx * amplitude,
        gy * params.turbulenceAmplitude,
        gz * amplitude
    );
}

void RainField::sampleHorizontal(bool nearLayer, const irr::core::vector3df& center, irr::f32& outX, irr::f32& outZ)
{
    const irr::f32 u = nextRand01();
    const irr::f32 angle = nextRand01() * 2.0f * kPi;
    irr::f32 radius;
    if (nearLayer) {
        radius = params.nearRadius * std::sqrt(u);
    } else {
        const irr::f32 r0 = std::max(0.0f, params.farInnerRadius);
        const irr::f32 r1 = std::max(r0, params.farRadius);
        radius = std::sqrt(lerpF(r0 * r0, r1 * r1, u));
    }
    outX = center.X + radius * std::cos(angle);
    outZ = center.Z + radius * std::sin(angle);
}

void RainField::initDrops(const irr::core::vector3df& center, irr::f32 bottom, irr::f32 top)
{
    const irr::u32 nearCount = static_cast<irr::u32>(
        static_cast<irr::f32>(params.dropCount) * clampF(params.nearFraction, 0.0f, 1.0f) + 0.5f
    );
    const irr::u32 farCount = params.dropCount - nearCount;

    for (irr::u32 i = 0; i < params.dropCount; ++i) {
        Drop& d = drops[i];
        d.nearLayer = (i < nearCount);
        const irr::u32 layerIndex = d.nearLayer ? i : (i - nearCount);
        const irr::u32 layerCount = d.nearLayer ? nearCount : farCount;
        const irr::f32 threshold = (layerCount > 0u)
            ? (static_cast<irr::f32>(layerIndex) + nextRand01()) / static_cast<irr::f32>(layerCount)
            : 0.0f;
        d.threshold = clampF(threshold, 0.0f, 0.99999f);

        d.speedScale = 0.85f + nextRand01() * 0.30f;
        d.sizeScale = 0.80f + nextRand01() * 0.45f;
        d.alphaScale = 0.65f + nextRand01() * 0.35f;
        d.driftScale = 0.70f + nextRand01() * 0.60f;
        d.age = params.respawnFadeTime;

        sampleHorizontal(d.nearLayer, center, d.pos.X, d.pos.Z);
        const irr::f32 layerBottom = d.nearLayer
            ? std::max(bottom, center.Y - params.nearBottomBelowCamera)
            : bottom;
        const irr::f32 layerHeight = std::max(0.0f, top - layerBottom);
        d.pos.Y = layerBottom + nextRand01() * layerHeight;
    }
    initialized = true;
}

void RainField::respawnDrop(Drop& drop, const irr::core::vector3df& center, irr::f32 bottom, irr::f32 top, bool topEntry)
{
    drop.age = 0.0f;
    sampleHorizontal(drop.nearLayer, center, drop.pos.X, drop.pos.Z);
    const irr::f32 layerBottom = drop.nearLayer
        ? std::max(bottom, center.Y - params.nearBottomBelowCamera)
        : bottom;
    const irr::f32 height = std::max(0.0f, top - layerBottom);
    if (topEntry) {
        const irr::f32 band = std::min(params.respawnTopBand, height);
        drop.pos.Y = top - nextRand01() * band;
    } else {
        drop.pos.Y = layerBottom + nextRand01() * height;
    }
}

void RainField::spawnSplash(irr::f32 x, irr::f32 z, irr::f32 waterLevelY, irr::f32 intensityScale)
{
    if (splashes.empty()) {
        return;
    }
    const irr::f32 scale = clampF(intensityScale, 0.0f, 2.0f);
    const irr::f32 stormBoost = std::max(1.0f, scale);
    Splash& splash = splashes[splashCursor];
    splashCursor = (splashCursor + 1u) % static_cast<irr::u32>(splashes.size());

    splash.alive = true;
    splash.age = 0.0f;
    splash.life = lerpF(params.splashLifetimeMin, params.splashLifetimeMax, nextRand01());
    splash.maxRadius = lerpF(params.splashRadiusMin, params.splashRadiusMax, nextRand01())
        * (0.90f + 0.10f * stormBoost);
    splash.alphaScale = (0.65f + 0.35f * nextRand01()) * (0.85f + 0.15f * scale);
    splash.pos.set(x, waterLevelY + 0.025f, z);
}

void RainField::applyOffset(irr::f32 dx, irr::f32 dy, irr::f32 dz)
{
    const irr::core::vector3df delta(dx, dy, dz);
    for (irr::u32 i = 0; i < drops.size(); ++i) {
        drops[i].pos += delta;
    }
    for (irr::u32 i = 0; i < splashes.size(); ++i) {
        splashes[i].pos += delta;
    }
}

void RainField::update(const RainFieldInput& input, const RainModelParams& modelParams)
{
    const irr::f32 density = clampF(input.density, 0.0f, 1.0f);
    const irr::f32 opacity = clampF(input.opacity, 0.0f, 1.0f);
    const irr::f32 intensityScale = (input.intensityScale >= 0.0f)
        ? clampF(input.intensityScale, 0.0f, 2.0f)
        : density;
    // Beyond the level-5 reference (scale 1.0), storm intensity keeps growing width too.
    const irr::f32 stormBoost = std::max(1.0f, intensityScale);
    const irr::f32 widthStormScale = 1.0f + 0.30f * (stormBoost - 1.0f);

    const bool useWater = input.hasWater && input.waterLevelY < input.cameraPos.Y - 0.05f;
    irr::f32 bottom = input.cameraPos.Y - params.bottomBelowCamera;
    if (useWater) {
        bottom = input.waterLevelY;
    }
    irr::f32 top = input.cameraPos.Y + params.topAboveCamera;
    if (top < bottom + params.minColumnHeight) {
        top = bottom + params.minColumnHeight;
    }
    lastBottomY = bottom;
    lastTopY = top;

    if (!initialized) {
        initDrops(input.cameraPos, bottom, top);
    }

    if (input.dt > 0.0f) {
        for (irr::u32 i = 0; i < splashes.size(); ++i) {
            Splash& splash = splashes[i];
            if (!splash.alive) {
                continue;
            }
            splash.age += input.dt;
            if (splash.age >= splash.life) {
                splash.alive = false;
            }
        }
    }

    const RainTint tint = computeTint(input.ambientColor, input.ambientLevel);
    const irr::f32 maxAngleRad = clampF(params.maxStreakAngleDeg, 0.1f, 80.0f) * irr::core::DEGTORAD;
    const irr::f32 windSpeedMps = std::sqrt(input.dropVelocity.X * input.dropVelocity.X + input.dropVelocity.Z * input.dropVelocity.Z);
    const irr::f32 pixelsPerRadian = (input.pixelsPerRadian > 1.0f) ? input.pixelsPerRadian : 1800.0f;

    irr::u32 written = 0;
    irr::u32 eligible = 0;
    irr::u32 writtenSplash = 0;

    for (irr::u32 i = 0; i < drops.size(); ++i) {
        Drop& d = drops[i];
        const irr::core::vector3df oldPos = d.pos;
        const irr::core::vector3df gust = gustOffset(oldPos, input.time, windSpeedMps, params) * d.driftScale;
        const irr::core::vector3df worldVel = input.dropVelocity * d.speedScale + gust;

        if (input.dt > 0.0f) {
            d.pos += worldVel * input.dt;
            if (d.age < params.respawnFadeTime) {
                d.age = std::min(d.age + input.dt, params.respawnFadeTime);
            }

            const bool crossedWater = useWater && oldPos.Y >= input.waterLevelY && d.pos.Y < input.waterLevelY;
            if (crossedWater) {
                irr::f32 splashX = d.pos.X;
                irr::f32 splashZ = d.pos.Z;
                const irr::f32 denom = oldPos.Y - d.pos.Y;
                if (denom > 1e-5f) {
                    const irr::f32 t = clampF((oldPos.Y - input.waterLevelY) / denom, 0.0f, 1.0f);
                    splashX = oldPos.X + (d.pos.X - oldPos.X) * t;
                    splashZ = oldPos.Z + (d.pos.Z - oldPos.Z) * t;
                }
                if (input.density > d.threshold && !splashes.empty()) {
                    const irr::f32 chance = params.splashSpawnChance * intensityScale;
                    if (nextRand01() < chance) {
                        const irr::f32 sdx = splashX - input.cameraPos.X;
                        const irr::f32 sdy = input.waterLevelY - input.cameraPos.Y;
                        const irr::f32 sdz = splashZ - input.cameraPos.Z;
                        const irr::f32 splashRangeSq = params.splashRange * params.splashRange;
                        if (sdx * sdx + sdy * sdy + sdz * sdz <= splashRangeSq) {
                            if (!input.isWaterAt || input.isWaterAt(splashX, splashZ)) {
                                spawnSplash(splashX, splashZ, input.waterLevelY, intensityScale);
                            }
                        }
                    }
                }
            }

            const irr::f32 dx = d.pos.X - input.cameraPos.X;
            const irr::f32 dz = d.pos.Z - input.cameraPos.Z;
            const irr::f32 maxRadius = d.nearLayer ? params.nearRadius : params.farRadius;
            const irr::f32 layerBottom = d.nearLayer
                ? std::max(bottom, input.cameraPos.Y - params.nearBottomBelowCamera)
                : bottom;
            const bool below = d.pos.Y < layerBottom;
            const bool outside = (dx * dx + dz * dz > maxRadius * maxRadius) || d.pos.Y > top;
            if (crossedWater || below) {
                respawnDrop(d, input.cameraPos, bottom, top, true);
            } else if (outside) {
                respawnDrop(d, input.cameraPos, bottom, top, false);
            }
        }

        if (density <= d.threshold) {
            continue;
        }
        ++eligible;
        if (opacity <= 0.0f) {
            continue;
        }

        const irr::f32 activationFade = clampF((density - d.threshold) / params.activationFadeWidth, 0.0f, 1.0f);

        const irr::core::vector3df toDrop = d.pos - input.cameraPos;
        const irr::f32 distSq = toDrop.getLengthSQ();
        if (distSq < params.nearFadeStart * params.nearFadeStart || distSq > params.farFadeEnd * params.farFadeEnd) {
            continue;
        }
        const irr::f32 dist = std::sqrt(distSq);

        const irr::f32 nearFade = smoothstep(params.nearFadeStart, params.nearFadeEnd, dist);
        const irr::f32 farFade = 1.0f - smoothstep(params.farFadeStart, params.farFadeEnd, dist);
        const irr::f32 volumeFade = nearFade * farFade;
        if (volumeFade <= 0.005f) {
            continue;
        }

        const irr::core::vector3df viewDir = toDrop * (1.0f / dist);
        const irr::core::vector3df relVel = RainModel::clampRelativeVelocity(worldVel - input.cameraVelocity, modelParams);
        const irr::f32 relLen = relVel.getLength();
        if (relLen < 1e-4f) {
            continue;
        }

        const irr::core::vector3df proj = relVel - viewDir * relVel.dotProduct(viewDir);
        const irr::f32 projLen = proj.getLength();
        const irr::f32 sinTheta = clampF(projLen / relLen, 0.0f, 1.0f);

        irr::core::vector3df axisAlong;
        if (projLen > 1e-4f) {
            axisAlong = proj * (1.0f / projLen);
        } else {
            axisAlong = input.cameraUp - viewDir * input.cameraUp.dotProduct(viewDir);
            if (axisAlong.getLengthSQ() < 1e-6f) {
                const irr::core::vector3df fallback(0.0f, 0.0f, 1.0f);
                axisAlong = fallback - viewDir * fallback.dotProduct(viewDir);
            }
            const irr::f32 len = axisAlong.getLength();
            if (len < 1e-4f) {
                continue;
            }
            axisAlong *= (1.0f / len);
        }

        irr::core::vector3df axisRight = axisAlong.crossProduct(viewDir);
        const irr::f32 rightLen = axisRight.getLength();
        if (rightLen < 1e-4f) {
            continue;
        }
        axisRight *= (1.0f / rightLen);

        irr::f32 fullLen = clampF(
            projLen * modelParams.exposureTime,
            modelParams.minStreakLength,
            modelParams.maxStreakLength
        ) * d.sizeScale;
        const irr::f32 angularCap = maxStreakLengthForDistance(dist, maxAngleRad);
        if (fullLen > angularCap) {
            fullLen = angularCap;
        }
        const irr::f32 halfLen = 0.5f * fullLen;

        const irr::f32 depthNorm = clampF((dist - params.nearFadeEnd) / std::max(0.01f, params.farRadius - params.nearFadeEnd), 0.0f, 1.0f);
        const irr::f32 widthPx = lerpF(params.nearWidthPixels, params.farWidthPixels, depthNorm) * widthStormScale;
        const irr::f32 widthWorld = widthForDistance(
            dist,
            widthPx,
            pixelsPerRadian,
            params.minWidthWorld,
            params.maxWidthWorld
        );
        const irr::f32 halfWidth = 0.5f * widthWorld * d.sizeScale;

        const irr::f32 depthAlpha = lerpF(params.depthAlphaNear, params.depthAlphaFar, depthNorm);
        const irr::f32 foreshortenAlpha = clampF(1.5f * (0.50f + 0.50f * sinTheta), 0.0f, 1.0f);
        const irr::f32 spawnFade = (params.respawnFadeTime > 0.0f)
            ? smoothstep(0.0f, params.respawnFadeTime, d.age)
            : 1.0f;
        const irr::f32 finalAlpha = clampF(
            opacity * activationFade * volumeFade * depthAlpha * foreshortenAlpha * d.alphaScale * spawnFade,
            0.0f,
            1.0f
        );
        const irr::u32 aByte = static_cast<irr::u32>(finalAlpha * 255.0f + 0.5f);
        if (aByte == 0u) {
            continue;
        }

        const irr::video::SColor vertColor(aByte, tint.r, tint.g, tint.b);
        const irr::core::vector3df alongVec = axisAlong * halfLen;
        const irr::core::vector3df rightVec = axisRight * halfWidth;

        const irr::u32 vBase = written * 4;
        rainVertices[vBase + 0].Pos = d.pos - alongVec - rightVec;
        rainVertices[vBase + 1].Pos = d.pos - alongVec + rightVec;
        rainVertices[vBase + 2].Pos = d.pos + alongVec + rightVec;
        rainVertices[vBase + 3].Pos = d.pos + alongVec - rightVec;

        for (irr::u32 v = 0; v < 4; ++v) {
            rainVertices[vBase + v].Color = vertColor;
        }
        ++written;
    }

    if (opacity > 0.0f) {
        for (irr::u32 i = 0; i < splashes.size(); ++i) {
            const Splash& splash = splashes[i];
            if (!splash.alive || splash.life <= 0.0f) {
                continue;
            }
            const irr::f32 t = clampF(splash.age / splash.life, 0.0f, 1.0f);
            const irr::f32 envelope = smoothstep(0.0f, 0.05f, t) * (1.0f - t) * (1.0f - t);
            const irr::f32 finalAlpha = clampF(opacity * params.splashAlpha * splash.alphaScale * envelope, 0.0f, 1.0f);
            const irr::u32 aByte = static_cast<irr::u32>(finalAlpha * 255.0f + 0.5f);
            if (aByte == 0u) {
                continue;
            }

            const irr::core::vector3df toSplash = splash.pos - input.cameraPos;
            const irr::f32 maxDist = params.splashRange * 1.25f;
            if (toSplash.getLengthSQ() > maxDist * maxDist) {
                continue;
            }

            const irr::f32 easeOut = 1.0f - (1.0f - t) * (1.0f - t);
            const irr::f32 radius = lerpF(0.025f, splash.maxRadius, easeOut);
            const irr::video::SColor vertColor(aByte, tint.r, tint.g, tint.b);

            const irr::u32 vBase = writtenSplash * 4;
            splashVertices[vBase + 0].Pos.set(splash.pos.X - radius, splash.pos.Y, splash.pos.Z - radius);
            splashVertices[vBase + 1].Pos.set(splash.pos.X + radius, splash.pos.Y, splash.pos.Z - radius);
            splashVertices[vBase + 2].Pos.set(splash.pos.X + radius, splash.pos.Y, splash.pos.Z + radius);
            splashVertices[vBase + 3].Pos.set(splash.pos.X - radius, splash.pos.Y, splash.pos.Z + radius);
            for (irr::u32 v = 0; v < 4; ++v) {
                splashVertices[vBase + v].Color = vertColor;
            }
            ++writtenSplash;
        }
    }

    activeDropCount = written;
    activeSplashCount = writtenSplash;
    eligibleDropCount = eligible;
}
