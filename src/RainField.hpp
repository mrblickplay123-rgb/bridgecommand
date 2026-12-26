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

#ifndef __RAINFIELD_HPP_INCLUDED__
#define __RAINFIELD_HPP_INCLUDED__

#include "RainModel.hpp"
#include "irrlicht.h"

#include <functional>
#include <vector>

struct RainFieldParams
{
    irr::u32 dropCount = 22500; // 15k active at level 5, growing to all 22.5k at level 10
    irr::u32 seed = 0x51A7C0DEu;

    // Near camera layer (dense, short-lived) and far layer (sparser, deeper)
    irr::f32 nearFraction = 0.60f;
    irr::f32 nearRadius = 8.0f;
    irr::f32 farInnerRadius = 7.0f;
    irr::f32 farRadius = 30.0f;

    // Vertical extent of the camera-following field
    irr::f32 topAboveCamera = 3.5f;
    irr::f32 bottomBelowCamera = 5.0f;
    irr::f32 minColumnHeight = 8.0f;
    irr::f32 nearBottomBelowCamera = 6.0f; // near layer stays concentrated around eye level
    irr::f32 respawnTopBand = 1.8f;
    irr::f32 respawnFadeTime = 0.16f; // seconds; hides teleport pop-in when a drop recycles

    // Distance fades
    irr::f32 nearFadeStart = 1.3f;
    irr::f32 nearFadeEnd = 3.0f;
    irr::f32 farFadeStart = 22.0f;
    irr::f32 farFadeEnd = 30.0f;

    // Screen-space consistent streak dimensions (1.5x previous scale)
    irr::f32 nearWidthPixels = 4.2f;
    irr::f32 farWidthPixels = 2.7f;
    irr::f32 minWidthWorld = 0.0048f;
    irr::f32 maxWidthWorld = 0.1125f;
    irr::f32 maxStreakAngleDeg = 10.5f;
    irr::f32 activationFadeWidth = 0.09f;
    irr::f32 depthAlphaNear = 1.0f;
    irr::f32 depthAlphaFar = 0.90f;

    // Gusts and turbulence (1.5x previous amplitude)
    irr::f32 gustAmplitude = 0.825f; // m/s at zero wind
    irr::f32 gustWindFactor = 0.12f;
    irr::f32 gustTimeScale = 1.0f;
    irr::f32 turbulenceAmplitude = 0.27f;

    // Water splash rings (1.5x previous visual scale)
    irr::u32 maxSplashes = 288;
    irr::f32 splashSpawnChance = 0.27f;
    irr::f32 splashLifetimeMin = 0.32f;
    irr::f32 splashLifetimeMax = 0.60f;
    irr::f32 splashRadiusMin = 0.12f;
    irr::f32 splashRadiusMax = 0.39f;
    irr::f32 splashRange = 36.0f;
    irr::f32 splashAlpha = 0.57f;
};

struct RainFieldInput
{
    irr::f32 dt = 0.0f;
    irr::f32 time = 0.0f;
    irr::f32 density = 0.0f; // 0..1
    irr::f32 opacity = 0.0f; // 0..1
    irr::f32 intensityScale = -1.0f; // effect scale: 1.0 at level 5, up to maxEffectScale at level 10; <0 falls back to density
    irr::core::vector3df dropVelocity = irr::core::vector3df(0.0f, 0.0f, 0.0f);
    irr::core::vector3df cameraVelocity = irr::core::vector3df(0.0f, 0.0f, 0.0f);
    irr::core::vector3df cameraPos = irr::core::vector3df(0.0f, 0.0f, 0.0f);
    irr::core::vector3df cameraUp = irr::core::vector3df(0.0f, 1.0f, 0.0f);
    irr::f32 pixelsPerRadian = 1800.0f;
    irr::video::SColor ambientColor = irr::video::SColor(255, 255, 255, 255);
    irr::f32 ambientLevel = 1.0f; // normalised 0..1
    bool hasWater = false;
    irr::f32 waterLevelY = 0.0f;
    std::function<bool(irr::f32, irr::f32)> isWaterAt;
};

struct RainTint
{
    irr::u32 r = 255;
    irr::u32 g = 255;
    irr::u32 b = 255;
    irr::f32 scale = 1.0f;
};

class RainField
{
public:
    RainField();
    explicit RainField(const RainFieldParams& params);

    void reset();
    void update(const RainFieldInput& input, const RainModelParams& modelParams);
    void applyOffset(irr::f32 dx, irr::f32 dy, irr::f32 dz);

    const RainFieldParams& getParams() const { return params; }

    irr::u32 getActiveDropCount() const { return activeDropCount; }
    irr::u32 getActiveSplashCount() const { return activeSplashCount; }
    irr::u32 getEligibleDropCount() const { return eligibleDropCount; }
    irr::u32 getDropCount() const { return static_cast<irr::u32>(drops.size()); }
    irr::f32 getLastBottomY() const { return lastBottomY; }
    irr::f32 getLastTopY() const { return lastTopY; }

    const irr::core::vector3df& getDropPosition(irr::u32 index) const { return drops[index].pos; }
    irr::f32 getDropThreshold(irr::u32 index) const { return drops[index].threshold; }
    bool isDropNearLayer(irr::u32 index) const { return drops[index].nearLayer; }

    const std::vector<irr::video::S3DVertex>& getRainVertices() const { return rainVertices; }
    const std::vector<irr::u32>& getRainIndices() const { return rainIndices; }
    const std::vector<irr::video::S3DVertex>& getSplashVertices() const { return splashVertices; }
    const std::vector<irr::u16>& getSplashIndices() const { return splashIndices; }

    static RainTint computeTint(const irr::video::SColor& ambientColor, irr::f32 ambientLevel);
    static irr::f32 maxStreakLengthForDistance(irr::f32 distance, irr::f32 maxAngleRad);
    static irr::f32 widthForDistance(
        irr::f32 distance,
        irr::f32 widthPixels,
        irr::f32 pixelsPerRadian,
        irr::f32 minWidthWorld,
        irr::f32 maxWidthWorld
    );
    static irr::core::vector3df gustOffset(
        const irr::core::vector3df& position,
        irr::f32 time,
        irr::f32 windSpeedMps,
        const RainFieldParams& params
    );

private:
    struct Drop
    {
        irr::core::vector3df pos;
        irr::f32 threshold = 0.0f;
        irr::f32 speedScale = 1.0f;
        irr::f32 sizeScale = 1.0f;
        irr::f32 alphaScale = 1.0f;
        irr::f32 driftScale = 1.0f;
        irr::f32 age = 10.0f; // time since spawn, for fade-in after recycling
        bool nearLayer = true;
    };

    struct Splash
    {
        irr::core::vector3df pos;
        irr::f32 age = 0.0f;
        irr::f32 life = 0.5f;
        irr::f32 maxRadius = 0.2f;
        irr::f32 alphaScale = 1.0f;
        bool alive = false;
    };

    void ensureBuffers();
    void initDrops(const irr::core::vector3df& center, irr::f32 bottom, irr::f32 top);
    void respawnDrop(Drop& drop, const irr::core::vector3df& center, irr::f32 bottom, irr::f32 top, bool topEntry);
    void sampleHorizontal(bool nearLayer, const irr::core::vector3df& center, irr::f32& outX, irr::f32& outZ);
    void spawnSplash(irr::f32 x, irr::f32 z, irr::f32 waterLevelY, irr::f32 intensityScale);
    irr::f32 nextRand01();

    static irr::f32 clampF(irr::f32 value, irr::f32 low, irr::f32 high);
    static irr::f32 smoothstep(irr::f32 edge0, irr::f32 edge1, irr::f32 x);
    static irr::f32 lerpF(irr::f32 a, irr::f32 b, irr::f32 t);

    RainFieldParams params;
    std::vector<Drop> drops;
    std::vector<Splash> splashes;
    std::vector<irr::video::S3DVertex> rainVertices;
    std::vector<irr::u32> rainIndices;
    std::vector<irr::video::S3DVertex> splashVertices;
    std::vector<irr::u16> splashIndices;

    irr::u32 rngState;
    irr::u32 splashCursor;
    irr::u32 activeDropCount;
    irr::u32 activeSplashCount;
    irr::u32 eligibleDropCount;
    irr::f32 lastBottomY;
    irr::f32 lastTopY;
    bool initialized;
};

#endif
