/*   Bridge Command 5.0 Ship Simulator
     Copyright (C) 2014 James Packer

     This program is free software; you can redistribute it and/or modify
     it under the terms of the GNU General Public License version 2 as
     published by the Free Software Foundation

     This program is distributed in the hope that it will be useful,
     but WITHOUT ANY WARRANTY; without even the implied warranty of
     MERCHANTABILITY Or FITNESS FOR A PARTICULAR PURPOSE.  See the
     GNU General Public License For more details.

     You should have received a copy of the GNU General Public License along
     with this program; if not, write to the Free Software Foundation, Inc.,
     51 Franklin Street, Fifth Floor, Boston, MA 02110-1301 USA. */

#include "Rain.hpp"

#include <algorithm>
#include <cmath>

namespace
{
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
        if (IsVisible && owner && (owner->activeDropCount > 0 || owner->activeSplashCount > 0)) {
            irr::scene::ICameraSceneNode* activeCam = SceneManager->getActiveCamera();
            if (owner->allowedCamera == 0 || activeCam == owner->allowedCamera) {
                SceneManager->registerNodeForRendering(this, irr::scene::ESNRP_TRANSPARENT);
            }
        }
        ISceneNode::OnRegisterSceneNode();
    }

    void render() override
    {
        if (!owner || (owner->activeDropCount == 0 && owner->activeSplashCount == 0)) {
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

        driver->setTransform(irr::video::ETS_WORLD, irr::core::IdentityMatrix);

        if (owner->activeSplashCount > 0 && !owner->field.getSplashVertices().empty()) {
            driver->setMaterial(owner->splashMaterial);
            driver->drawVertexPrimitiveList(
                owner->field.getSplashVertices().data(),
                owner->activeSplashCount * 4,
                owner->field.getSplashIndices().data(),
                owner->activeSplashCount * 2,
                irr::video::EVT_STANDARD,
                irr::scene::EPT_TRIANGLES,
                irr::video::EIT_16BIT
            );
        }

        if (owner->activeDropCount > 0 && !owner->field.getRainVertices().empty()) {
            driver->setMaterial(owner->material);
            driver->drawVertexPrimitiveList(
                owner->field.getRainVertices().data(),
                owner->activeDropCount * 4,
                owner->field.getRainIndices().data(),
                owner->activeDropCount * 2,
                irr::video::EVT_STANDARD,
                irr::scene::EPT_TRIANGLES,
                irr::video::EIT_32BIT
            );
        }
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
    , field()
    , rainIntensity(0.0f)
    , activeDropCount(0)
    , activeSplashCount(0)
    , device(0)
    , parent(0)
    , allowedCamera(0)
    , sceneNode(0)
    , streakTexture(0)
    , splashTexture(0)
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

void Rain::load(irr::scene::ISceneManager* smgr, irr::scene::ISceneNode* parent, irr::IrrlichtDevice* dev)
{
    this->device = dev;
    this->parent = parent;
    this->allowedCamera = parent;
    this->rainIntensity = 0.0f;
    this->activeDropCount = 0;
    this->activeSplashCount = 0;

    model.reset();

    if (sceneNode) {
        sceneNode->remove();
        sceneNode->drop();
        sceneNode = 0;
    }

    RainFieldParams fieldParams;
    if (device && device->getTimer()) {
        fieldParams.seed = 0x51A7C0DEu ^ device->getTimer()->getRealTime();
        if (fieldParams.seed == 0u) {
            fieldParams.seed = 0x51A7C0DEu;
        }
    }
    field = RainField(fieldParams);

    irr::video::IVideoDriver* driver = smgr->getVideoDriver();
    createStreakTexture(driver);
    createSplashTexture(driver);

    setupMaterial(material, streakTexture);
    splashMaterial = material;
    splashMaterial.TextureLayer[0].Texture = splashTexture;

    sceneNode = new RainSceneNode(this, smgr);
    sceneNode->setVisible(true);
}

void Rain::setupMaterial(irr::video::SMaterial& mat, irr::video::ITexture* texture) const
{
    mat = irr::video::SMaterial();
    mat.MaterialType = irr::video::EMT_ONETEXTURE_BLEND;
    mat.MaterialTypeParam = irr::video::pack_textureBlendFunc(
        irr::video::EBF_SRC_ALPHA,
        irr::video::EBF_ONE_MINUS_SRC_ALPHA,
        irr::video::EMFN_MODULATE_1X,
        irr::video::EAS_TEXTURE | irr::video::EAS_VERTEX_COLOR
    );
    mat.Lighting = false;
    mat.ZBuffer = irr::video::ECFN_LESSEQUAL;
    mat.ZWriteEnable = irr::video::EZW_OFF;
    mat.BackfaceCulling = false;
    mat.FogEnable = true;
    mat.TextureLayer[0].Texture = texture;
    mat.TextureLayer[0].TextureWrapU = irr::video::ETC_CLAMP_TO_EDGE;
    mat.TextureLayer[0].TextureWrapV = irr::video::ETC_CLAMP_TO_EDGE;
    mat.TextureLayer[0].BilinearFilter = true;
}

void Rain::createStreakTexture(irr::video::IVideoDriver* driver)
{
    if (!driver) {
        return;
    }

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
        const irr::f32 vFadeIn = smoothstep(0.0f, 0.25f, v);
        const irr::f32 vFadeOut = 1.0f - smoothstep(0.75f, 1.0f, v);
        const irr::f32 vAlpha = vFadeIn * vFadeOut * (0.45f + 0.55f * v);

        for (irr::u32 x = 0; x < texW; ++x) {
            const irr::f32 u = (static_cast<irr::f32>(x) + 0.5f) / static_cast<irr::f32>(texW);
            const irr::f32 dx = (u - 0.5f) * 2.0f;
            const irr::f32 hAlpha = (std::fabs(dx) < 1.0f) ? (0.5f * (1.0f + std::cos(dx * kPi))) : 0.0f;
            const irr::f32 a = clampF(hAlpha * vAlpha, 0.0f, 1.0f);
            const irr::u32 alphaByte = static_cast<irr::u32>(a * 255.0f + 0.5f);
            img->setPixel(x, y, irr::video::SColor(alphaByte, 255, 255, 255));
        }
    }

    streakTexture = driver->addTexture("rain_streak_procedural", img);
    img->drop();
}

void Rain::createSplashTexture(irr::video::IVideoDriver* driver)
{
    if (!driver) {
        return;
    }

    splashTexture = driver->findTexture("rain_splash_procedural");
    if (splashTexture) {
        return;
    }

    const irr::u32 texSize = 64;
    irr::video::IImage* img = driver->createImage(irr::video::ECF_A8R8G8B8, irr::core::dimension2d<irr::u32>(texSize, texSize));
    if (!img) {
        return;
    }

    for (irr::u32 y = 0; y < texSize; ++y) {
        const irr::f32 ny = ((static_cast<irr::f32>(y) + 0.5f) / static_cast<irr::f32>(texSize)) * 2.0f - 1.0f;
        for (irr::u32 x = 0; x < texSize; ++x) {
            const irr::f32 nx = ((static_cast<irr::f32>(x) + 0.5f) / static_cast<irr::f32>(texSize)) * 2.0f - 1.0f;
            const irr::f32 r = std::sqrt(nx * nx + ny * ny);
            const irr::f32 ring = std::exp(-((r - 0.62f) * (r - 0.62f)) / (2.0f * 0.10f * 0.10f));
            const irr::f32 inner = 0.35f * std::exp(-((r - 0.30f) * (r - 0.30f)) / (2.0f * 0.08f * 0.08f));
            const irr::f32 edgeFade = 1.0f - smoothstep(0.86f, 1.0f, r);
            const irr::f32 a = clampF((ring + inner) * edgeFade, 0.0f, 1.0f);
            const irr::u32 alphaByte = static_cast<irr::u32>(a * 255.0f + 0.5f);
            img->setPixel(x, y, irr::video::SColor(alphaByte, 255, 255, 255));
        }
    }

    splashTexture = driver->addTexture("rain_splash_procedural", img);
    img->drop();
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
    field.applyOffset(dx, dy, dz);
}

void Rain::update(const RainUpdateContext& ctx)
{
    rainIntensity = clampF(ctx.targetIntensity, 0.0f, 10.0f);
    if (ctx.cameraNode) {
        allowedCamera = ctx.cameraNode;
    }

    RainModelInput input;
    input.dt = ctx.dt;
    input.targetIntensity = rainIntensity;
    input.windFromDeg = ctx.windFromDeg;
    input.windSpeedKts = ctx.windSpeedKts;
    input.cameraPos = ctx.cameraPos;

    const RainModelState& state = model.update(input);

    irr::core::vector3df camUp(0.0f, 1.0f, 0.0f);
    irr::f32 pixelsPerRadian = 1800.0f;
    if (allowedCamera && allowedCamera->getType() == irr::scene::ESNT_CAMERA) {
        irr::scene::ICameraSceneNode* cam = static_cast<irr::scene::ICameraSceneNode*>(allowedCamera);
        if (cam) {
            camUp = cam->getUpVector();
            if (camUp.getLengthSQ() > 1e-6f) {
                camUp.normalize();
            } else {
                camUp.set(0.0f, 1.0f, 0.0f);
            }
            const irr::f32 fov = cam->getFOV();
            irr::u32 screenHeight = 1080;
            if (device && device->getVideoDriver()) {
                screenHeight = device->getVideoDriver()->getScreenSize().Height;
            }
            if (fov > 0.05f && screenHeight > 0) {
                pixelsPerRadian = static_cast<irr::f32>(screenHeight) / fov;
            }
        }
    }

    RainFieldInput fieldInput;
    fieldInput.dt = ctx.dt;
    fieldInput.time = ctx.scenarioTime;
    fieldInput.density = state.density;
    fieldInput.opacity = state.opacity;
    fieldInput.intensityScale = state.effectScale;
    fieldInput.dropVelocity = state.dropVelocity;
    fieldInput.cameraVelocity = state.cameraVelocity;
    fieldInput.cameraPos = ctx.cameraPos;
    fieldInput.cameraUp = camUp;
    fieldInput.pixelsPerRadian = pixelsPerRadian;
    fieldInput.ambientColor = ctx.ambientColor;
    fieldInput.ambientLevel = ctx.ambientLevel;
    fieldInput.hasWater = ctx.hasWater;
    fieldInput.waterLevelY = ctx.waterLevelY;
    fieldInput.isWaterAt = ctx.isWaterAt;

    field.update(fieldInput, model.getParams());
    activeDropCount = field.getActiveDropCount();
    activeSplashCount = field.getActiveSplashCount();
}
