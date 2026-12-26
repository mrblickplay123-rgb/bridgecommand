/*   Bridge Command 5.0 Ship Simulator
     Copyright (C) 2014 James Packer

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

#include "Rain.hpp"
#include <algorithm>
#include <cmath>

namespace
{
    const irr::u32 kMaxDrops = 8000;

    // Box half-extents around camera (meters): 44 x 28 x 44 m volume
    const irr::f32 kVolumeHalfX = 22.0f;
    const irr::f32 kVolumeHalfY = 14.0f;
    const irr::f32 kVolumeHalfZ = 22.0f;

    const irr::f32 kNearFadeStart = 1.4f;
    const irr::f32 kNearFadeEnd = 3.5f;
    const irr::f32 kFarFadeStart = 16.0f;
    const irr::f32 kFarFadeEnd = 24.0f;

    // Anti-flicker width and depth alpha tuning
    const irr::f32 kBaseWidthNear = 0.022f;
    const irr::f32 kBaseWidthFar = 0.062f;
    const irr::f32 kActivationFadeWidth = 0.08f;

    const irr::f32 kPi = 3.14159265358979323846f;

    irr::f32 clampF(irr::f32 v, irr::f32 lo, irr::f32 hi)
    {
        if (v < lo) return lo;
        if (v > hi) return hi;
        return v;
    }

    irr::f32 smoothstep(irr::f32 edge0, irr::f32 edge1, irr::f32 x)
    {
        const irr::f32 denom = edge1 - edge0;
        if (denom <= 1e-6f) {
            return (x >= edge1) ? 1.0f : 0.0f;
        }
        const irr::f32 t = clampF((x - edge0) / denom, 0.0f, 1.0f);
        return t * t * (3.0f - 2.0f * t);
    }

    irr::f32 wrapCoord(irr::f32 value, irr::f32 center, irr::f32 halfExtent)
    {
        const irr::f32 span = halfExtent * 2.0f;
        irr::f32 rel = value - (center - halfExtent);
        rel = std::fmod(rel, span);
        if (rel < 0.0f) {
            rel += span;
        }
        return (center - halfExtent) + rel;
    }

    // Deterministic xorshift32 PRNG (platform-independent)
    irr::u32 nextRand(irr::u32& state)
    {
        irr::u32 x = state;
        x ^= x << 13;
        x ^= x >> 17;
        x ^= x << 5;
        state = x;
        return x;
    }

    irr::f32 nextRand01(irr::u32& state)
    {
        return static_cast<irr::f32>(nextRand(state) & 0x00FFFFFFu) / static_cast<irr::f32>(0x01000000u);
    }
}

class Rain::RainSceneNode : public irr::scene::ISceneNode
{
public:
    RainSceneNode(Rain* owner, irr::scene::ISceneManager* smgr)
        : irr::scene::ISceneNode(smgr->getRootSceneNode(), smgr, -1)
        , owner(owner)
        , box(irr::core::vector3df(-1000.0f, -1000.0f, -1000.0f),
              irr::core::vector3df(1000.0f, 1000.0f, 1000.0f))
    {
        setAutomaticCulling(irr::scene::EAC_OFF);
    }

    void OnRegisterSceneNode() override
    {
        if (IsVisible && owner && owner->activeDropCount > 0) {
            irr::scene::ICameraSceneNode* activeCam = SceneManager->getActiveCamera();
            if (owner->allowedCamera == 0 || activeCam == owner->allowedCamera) {
                SceneManager->registerNodeForRendering(this, irr::scene::ESNRP_TRANSPARENT);
            }
        }
        ISceneNode::OnRegisterSceneNode();
    }

    void render() override
    {
        if (!owner || owner->activeDropCount == 0) {
            return;
        }
        irr::scene::ICameraSceneNode* activeCam = SceneManager->getActiveCamera();
        if (owner->allowedCamera != 0 && activeCam != owner->allowedCamera) {
            return;
        }

        irr::video::IVideoDriver* driver = SceneManager->getVideoDriver();
        if (!driver) {
            return;
        }

        driver->setMaterial(owner->material);
        driver->setTransform(irr::video::ETS_WORLD, irr::core::IdentityMatrix);
        driver->drawVertexPrimitiveList(
            owner->vertices.data(),
            owner->activeDropCount * 4,
            owner->indices.data(),
            owner->activeDropCount * 2,
            irr::video::EVT_STANDARD,
            irr::scene::EPT_TRIANGLES,
            irr::video::EIT_16BIT
        );
    }

    const irr::core::aabbox3d<irr::f32>& getBoundingBox() const override
    {
        return box;
    }

    irr::u32 getMaterialCount() const override
    {
        return 1;
    }

    irr::video::SMaterial& getMaterial(irr::u32) override
    {
        return owner->material;
    }

private:
    Rain* owner;
    irr::core::aabbox3d<irr::f32> box;
};

Rain::Rain()
    : model()
    , rainIntensity(0.0f)
    , activeDropCount(0)
    , initializedParticles(false)
    , parent(0)
    , allowedCamera(0)
    , sceneNode(0)
    , streakTexture(0)
{
}

Rain::~Rain()
{
    if (sceneNode) {
        sceneNode->remove();
        sceneNode->drop();
        sceneNode = 0;
    }
}

void Rain::load(irr::scene::ISceneManager* smgr, irr::scene::ISceneNode* parent, irr::IrrlichtDevice* /*dev*/)
{
    this->parent = parent;
    this->allowedCamera = parent;
    this->rainIntensity = 0.0f;
    this->activeDropCount = 0;
    this->initializedParticles = false;

    model.reset();

    if (sceneNode) {
        sceneNode->remove();
        sceneNode->drop();
        sceneNode = 0;
    }

    irr::video::IVideoDriver* driver = smgr->getVideoDriver();
    createStreakTexture(driver);

    // Pre-allocate particle pool, vertex buffer, and static quad index buffer (zero per-frame allocations)
    drops.resize(kMaxDrops);
    vertices.resize(kMaxDrops * 4);
    indices.resize(kMaxDrops * 6);

    for (irr::u32 i = 0; i < kMaxDrops; ++i) {
        const irr::u16 vBase = static_cast<irr::u16>(i * 4);
        const irr::u32 iBase = i * 6;
        indices[iBase + 0] = vBase + 0;
        indices[iBase + 1] = vBase + 1;
        indices[iBase + 2] = vBase + 2;
        indices[iBase + 3] = vBase + 0;
        indices[iBase + 4] = vBase + 2;
        indices[iBase + 5] = vBase + 3;

        // Initialize constant UVs for each quad
        vertices[vBase + 0].TCoords.set(0.0f, 0.0f);
        vertices[vBase + 1].TCoords.set(1.0f, 0.0f);
        vertices[vBase + 2].TCoords.set(1.0f, 1.0f);
        vertices[vBase + 3].TCoords.set(0.0f, 1.0f);
    }

    const irr::core::vector3df initialPos = parent ? parent->getPosition() : irr::core::vector3df(0.0f, 0.0f, 0.0f);
    initParticles(initialPos);

    material = irr::video::SMaterial();
    material.MaterialType = irr::video::EMT_ONETEXTURE_BLEND;
    material.MaterialTypeParam = irr::video::pack_textureBlendFunc(
        irr::video::EBF_SRC_ALPHA,
        irr::video::EBF_ONE_MINUS_SRC_ALPHA,
        irr::video::EMFN_MODULATE_1X,
        irr::video::EAS_TEXTURE | irr::video::EAS_VERTEX_COLOR
    );
    material.Lighting = false;
    material.ZBuffer = irr::video::ECFN_LESSEQUAL;
    material.ZWriteEnable = irr::video::EZW_OFF;
    material.BackfaceCulling = false;
    material.FogEnable = true;
    material.TextureLayer[0].Texture = streakTexture;
    material.TextureLayer[0].TextureWrapU = irr::video::ETC_CLAMP_TO_EDGE;
    material.TextureLayer[0].TextureWrapV = irr::video::ETC_CLAMP_TO_EDGE;
    material.TextureLayer[0].BilinearFilter = true;

    sceneNode = new RainSceneNode(this, smgr);
    sceneNode->setVisible(true);
}

void Rain::createStreakTexture(irr::video::IVideoDriver* driver)
{
    if (!driver) {
        return;
    }

    // Reuse if already created on scene reload
    streakTexture = driver->findTexture("rain_streak_procedural");
    if (streakTexture) {
        return;
    }

    const irr::u32 texW = 16;
    const irr::u32 texH = 64;
    irr::video::IImage* img = driver->createImage(irr::video::ECF_A8R8G8B8, irr::core::dimension2d<irr::u32>(texW, texH));
    if (!img) {
        return;
    }

    for (irr::u32 y = 0; y < texH; ++y) {
        const irr::f32 v = (static_cast<irr::f32>(y) + 0.5f) / static_cast<irr::f32>(texH);
        // Tapered streak: soft top entry, stronger head near bottom, smooth tail fade
        const irr::f32 vFadeIn = smoothstep(0.0f, 0.25f, v);
        const irr::f32 vFadeOut = 1.0f - smoothstep(0.75f, 1.0f, v);
        const irr::f32 vAlpha = vFadeIn * vFadeOut * (0.45f + 0.55f * v);

        for (irr::u32 x = 0; x < texW; ++x) {
            const irr::f32 u = (static_cast<irr::f32>(x) + 0.5f) / static_cast<irr::f32>(texW);
            const irr::f32 dx = (u - 0.5f) * 2.0f; // [-1, 1]
            const irr::f32 hAlpha = (std::fabs(dx) < 1.0f) ? (0.5f * (1.0f + std::cos(dx * kPi))) : 0.0f;
            const irr::f32 a = clampF(hAlpha * vAlpha, 0.0f, 1.0f);
            const irr::u32 alphaByte = static_cast<irr::u32>(a * 255.0f + 0.5f);
            img->setPixel(x, y, irr::video::SColor(alphaByte, 255, 255, 255));
        }
    }

    streakTexture = driver->addTexture("rain_streak_procedural", img);
    img->drop();
}

void Rain::initParticles(const irr::core::vector3df& center)
{
    irr::u32 rng = 0x51A7C0DEu;
    for (irr::u32 i = 0; i < kMaxDrops; ++i) {
        Drop& d = drops[i];
        d.pos.X = center.X + (nextRand01(rng) * 2.0f - 1.0f) * kVolumeHalfX;
        d.pos.Y = center.Y + (nextRand01(rng) * 2.0f - 1.0f) * kVolumeHalfY;
        d.pos.Z = center.Z + (nextRand01(rng) * 2.0f - 1.0f) * kVolumeHalfZ;

        // Stratified threshold with small jitter for smooth density ramp without stepping
        const irr::f32 base = static_cast<irr::f32>(i) / static_cast<irr::f32>(kMaxDrops);
        const irr::f32 jitter = (nextRand01(rng) - 0.5f) * (1.0f / static_cast<irr::f32>(kMaxDrops));
        d.threshold = clampF(base + jitter, 0.0f, 0.9999f);

        d.speedScale = 0.85f + nextRand01(rng) * 0.30f;
        d.sizeScale = 0.80f + nextRand01(rng) * 0.45f;
        d.alphaScale = 0.65f + nextRand01(rng) * 0.35f;
    }
    initializedParticles = true;
}

void Rain::wrapDropToVolume(Drop& drop, const irr::core::vector3df& center) const
{
    drop.pos.X = wrapCoord(drop.pos.X, center.X, kVolumeHalfX);
    drop.pos.Y = wrapCoord(drop.pos.Y, center.Y, kVolumeHalfY);
    drop.pos.Z = wrapCoord(drop.pos.Z, center.Z, kVolumeHalfZ);
}

void Rain::setIntensity(irr::f32 intensity)
{
    rainIntensity = clampF(intensity, 0.0f, 10.0f);
}

void Rain::setVisible(bool visible)
{
    if (sceneNode) {
        sceneNode->setVisible(visible);
    }
}

void Rain::applyOffset(irr::f32 dx, irr::f32 dy, irr::f32 dz)
{
    model.applyCameraOffset(dx, dy, dz);
    for (irr::u32 i = 0; i < kMaxDrops; ++i) {
        drops[i].pos.X += dx;
        drops[i].pos.Y += dy;
        drops[i].pos.Z += dz;
    }
}

void Rain::update(const RainUpdateContext& ctx)
{
    rainIntensity = clampF(ctx.targetIntensity, 0.0f, 10.0f);
    if (ctx.cameraNode) {
        allowedCamera = ctx.cameraNode;
    }

    if (!initializedParticles) {
        initParticles(ctx.cameraPos);
    }

    RainModelInput input;
    input.dt = ctx.dt;
    input.targetIntensity = rainIntensity;
    input.windFromDeg = ctx.windFromDeg;
    input.windSpeedKts = ctx.windSpeedKts;
    input.cameraPos = ctx.cameraPos;

    const RainModelState& state = model.update(input);

    if (!state.active || state.density <= 0.0f || state.opacity <= 0.0f) {
        activeDropCount = 0;
        return;
    }

    const RainModelParams& params = model.getParams();

    // Determine fallback camera up vector if a drop moves nearly along the view ray
    irr::core::vector3df camUp(0.0f, 1.0f, 0.0f);
    if (allowedCamera && allowedCamera->getType() == irr::scene::ESNT_CAMERA) {
        irr::scene::ICameraSceneNode* cam = static_cast<irr::scene::ICameraSceneNode*>(allowedCamera);
        if (cam) {
            camUp = cam->getUpVector();
            if (camUp.getLengthSQ() > 1e-6f) {
                camUp.normalize();
            } else {
                camUp.set(0.0f, 1.0f, 0.0f);
            }
        }
    }

    // Ambient scene lighting color (keeps night rain dark and never self-luminous)
    const irr::f32 ambScale = clampF(0.12f + 0.88f * ctx.ambientLevel, 0.12f, 1.0f);
    const irr::u32 rByte = static_cast<irr::u32>(clampF(ctx.ambientColor.getRed() * ambScale, 0.0f, 255.0f));
    const irr::u32 gByte = static_cast<irr::u32>(clampF(ctx.ambientColor.getGreen() * ambScale, 0.0f, 255.0f));
    const irr::u32 bByte = static_cast<irr::u32>(clampF(ctx.ambientColor.getBlue() * ambScale, 0.0f, 255.0f));

    const bool advance = (ctx.dt > 0.0f);
    const irr::core::vector3df baseDropVel = state.dropVelocity;
    const irr::core::vector3df camVel = state.cameraVelocity;

    irr::u32 written = 0;

    for (irr::u32 i = 0; i < kMaxDrops; ++i) {
        Drop& d = drops[i];

        // Advance in world space when not paused, and wrap into volume around camera
        if (advance) {
            d.pos += baseDropVel * (d.speedScale * ctx.dt);
        }
        wrapDropToVolume(d, ctx.cameraPos);

        // Smooth individual activation based on density
        if (state.density <= d.threshold) {
            continue;
        }
        const irr::f32 activationFade = clampF((state.density - d.threshold) / kActivationFadeWidth, 0.0f, 1.0f);

        const irr::core::vector3df toDrop = d.pos - ctx.cameraPos;
        const irr::f32 distSq = toDrop.getLengthSQ();
        if (distSq < (kNearFadeStart * kNearFadeStart) || distSq > (kFarFadeEnd * kFarFadeEnd)) {
            continue;
        }
        const irr::f32 dist = std::sqrt(distSq);

        const irr::f32 nearFade = smoothstep(kNearFadeStart, kNearFadeEnd, dist);
        const irr::f32 farFade = 1.0f - smoothstep(kFarFadeStart, kFarFadeEnd, dist);
        const irr::f32 volumeFade = nearFade * farFade;
        if (volumeFade <= 0.005f) {
            continue;
        }

        const irr::core::vector3df viewDir = toDrop * (1.0f / dist);

        // Per-drop relative velocity with storm/speed clamping
        const irr::core::vector3df rawRel = baseDropVel * d.speedScale - camVel;
        const irr::core::vector3df relVel = RainModel::clampRelativeVelocity(rawRel, params);
        const irr::f32 relLen = relVel.getLength();
        if (relLen < 1e-4f) {
            continue;
        }

        // Project relative velocity onto the plane perpendicular to view ray
        const irr::core::vector3df proj = relVel - viewDir * relVel.dotProduct(viewDir);
        const irr::f32 projLen = proj.getLength();

        // Foreshortening factor: fade & shorten drops moving nearly along view axis
        const irr::f32 sinTheta = clampF(projLen / relLen, 0.0f, 1.0f);
        const irr::f32 foreshortenFade = smoothstep(0.08f, 0.35f, sinTheta);
        if (foreshortenFade <= 0.005f) {
            continue;
        }

        irr::core::vector3df axisAlong = (projLen > 1e-4f) ? (proj * (1.0f / projLen)) : camUp;
        irr::core::vector3df axisRight = axisAlong.crossProduct(viewDir);
        const irr::f32 rightLen = axisRight.getLength();
        if (rightLen < 1e-4f) {
            axisRight = camUp.crossProduct(viewDir);
            if (axisRight.getLengthSQ() < 1e-6f) {
                continue;
            }
        }
        axisRight.normalize();

        // Length proportional to projected relative speed * exposure, clamped
        const irr::f32 halfLen = 0.5f * clampF(
            projLen * params.exposureTime,
            params.minStreakLength,
            params.maxStreakLength
        ) * d.sizeScale * (0.35f + 0.65f * sinTheta);

        // Depth-linked width & alpha (near drops softer & wider, far drops thinner & paler without subpixel flicker)
        const irr::f32 depthNorm = clampF((dist - kNearFadeStart) / (kFarFadeEnd - kNearFadeStart), 0.0f, 1.0f);
        const irr::f32 halfWidth = 0.5f * (kBaseWidthNear + (kBaseWidthFar - kBaseWidthNear) * depthNorm) * d.sizeScale;
        const irr::f32 depthAlpha = 0.72f + 0.28f * (1.0f - depthNorm);

        const irr::f32 finalAlpha = clampF(
            state.opacity * activationFade * volumeFade * foreshortenFade * depthAlpha * d.alphaScale,
            0.0f,
            1.0f
        );
        const irr::u32 aByte = static_cast<irr::u32>(finalAlpha * 255.0f + 0.5f);
        if (aByte == 0) {
            continue;
        }

        const irr::video::SColor vertColor(aByte, rByte, gByte, bByte);

        const irr::core::vector3df alongVec = axisAlong * halfLen;
        const irr::core::vector3df rightVec = axisRight * halfWidth;

        const irr::u32 vBase = written * 4;
        vertices[vBase + 0].Pos = d.pos - alongVec - rightVec;
        vertices[vBase + 1].Pos = d.pos - alongVec + rightVec;
        vertices[vBase + 2].Pos = d.pos + alongVec + rightVec;
        vertices[vBase + 3].Pos = d.pos + alongVec - rightVec;

        vertices[vBase + 0].Color = vertColor;
        vertices[vBase + 1].Color = vertColor;
        vertices[vBase + 2].Color = vertColor;
        vertices[vBase + 3].Color = vertColor;

        ++written;
    }

    activeDropCount = written;
}
