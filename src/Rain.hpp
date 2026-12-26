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

#ifndef __RAIN_HPP_INCLUDED__
#define __RAIN_HPP_INCLUDED__

#include "RainModel.hpp"
#include "irrlicht.h"
#include <vector>

struct RainUpdateContext
{
    irr::f32 dt = 0.0f;
    irr::f32 targetIntensity = 0.0f; // 0..10
    irr::f32 windFromDeg = 0.0f; // degrees, where wind blows FROM
    irr::f32 windSpeedKts = 0.0f; // knots
    irr::core::vector3df cameraPos = irr::core::vector3df(0.0f, 0.0f, 0.0f);
    irr::scene::ISceneNode* cameraNode = 0;
    irr::video::SColor ambientColor = irr::video::SColor(255, 255, 255, 255);
    irr::f32 ambientLevel = 1.0f;
};

class Rain
{
public:
    Rain();
    ~Rain();

    void load(irr::scene::ISceneManager* smgr, irr::scene::ISceneNode* parent, irr::IrrlichtDevice* dev);
    void update(const RainUpdateContext& ctx);
    void setIntensity(irr::f32 intensity);
    void setVisible(bool visible);
    void applyOffset(irr::f32 dx, irr::f32 dy, irr::f32 dz);

    irr::u32 getActiveDropCount() const { return activeDropCount; }
    const RainModelState& getModelState() const { return model.getState(); }

private:
    struct Drop
    {
        irr::core::vector3df pos;
        irr::f32 threshold; // [0, 1) individual activation threshold
        irr::f32 speedScale;
        irr::f32 sizeScale;
        irr::f32 alphaScale;
    };

    class RainSceneNode;

    void initParticles(const irr::core::vector3df& center);
    void createStreakTexture(irr::video::IVideoDriver* driver);
    void wrapDropToVolume(Drop& drop, const irr::core::vector3df& center) const;

    RainModel model;
    irr::f32 rainIntensity;
    irr::u32 activeDropCount;
    bool initializedParticles;

    irr::scene::ISceneNode* parent;
    irr::scene::ISceneNode* allowedCamera;
    RainSceneNode* sceneNode;
    irr::video::ITexture* streakTexture;
    irr::video::SMaterial material;

    std::vector<Drop> drops;
    std::vector<irr::video::S3DVertex> vertices;
    std::vector<irr::u16> indices;
};

#endif
