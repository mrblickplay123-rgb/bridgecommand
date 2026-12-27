/*   Bridge Command 5.0 Ship Simulator
     Copyright (C) 2026 James Packer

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

#include "TerrainShader.hpp"

#include <cmath>
#include <iostream>

namespace
{
    void colorToFloats(const irr::video::SColor& color, irr::f32 out[3])
    {
        out[0] = static_cast<irr::f32>(color.getRed()) / 255.0f;
        out[1] = static_cast<irr::f32>(color.getGreen()) / 255.0f;
        out[2] = static_cast<irr::f32>(color.getBlue()) / 255.0f;
    }
}

TerrainShader::TerrainShader()
    : driver(0), materialType(-1), enabled(false), constantsInitialised(false),
      idBaseMap(-1), idAmbientColor(-1), idSunColor(-1),
      idSunDirection(-1), idTideHeight(-1), tideHeight(0.0f)
{
    for (irr::u32 i = 0; i < 4; ++i) {
        idDetailMaps[i] = -1;
    }

    ambientColor[0] = ambientColor[1] = ambientColor[2] = 0.5f;
    sunColor[0] = sunColor[1] = sunColor[2] = 1.0f;
    sunDirectionVec[0] = 0.0f;
    sunDirectionVec[1] = 0.5f;
    sunDirectionVec[2] = -0.8660254f;
}

TerrainShader::~TerrainShader()
{
}

bool TerrainShader::create(irr::IrrlichtDevice* device)
{
    if (enabled || !device) {
        return enabled;
    }

    driver = device->getVideoDriver();

    // The terrain shader is OpenGL only, matching the water shader. DirectX
    // and disable_shaders=1 keep the original fixed-function material.
    if (!driver || driver->getDriverType() != irr::video::EDT_OPENGL) {
        return false;
    }

    const irr::s32 shader = driver->getGPUProgrammingServices()->addHighLevelShaderMaterialFromFiles(
        "shaders/Terrain_vs.glsl",
        "main",
        irr::video::EVST_VS_2_0,
        "shaders/Terrain_ps.glsl",
        "main",
        irr::video::EPST_PS_2_0,
        this,
        irr::video::EMT_SOLID
    );

    if (shader < 0) {
        std::cerr << "Could not create terrain shader; falling back to fixed-function terrain." << std::endl;
        return false;
    }

    materialType = shader;
    enabled = true;
    return true;
}

void TerrainShader::setLighting(const irr::video::SColor& ambient,
                                const irr::video::SColor& sun,
                                const irr::core::vector3df& sunDir)
{
    colorToFloats(ambient, ambientColor);
    colorToFloats(sun, sunColor);

    irr::core::vector3df direction = sunDir;
    if (direction.getLengthSQ() < 1e-8f) {
        direction.set(0.0f, 1.0f, 0.0f);
    }
    direction.normalize();
    sunDirectionVec[0] = direction.X;
    sunDirectionVec[1] = direction.Y;
    sunDirectionVec[2] = direction.Z;
}

void TerrainShader::setTideHeight(irr::f32 height)
{
    tideHeight = height;
}

void TerrainShader::OnSetConstants(irr::video::IMaterialRendererServices* services, irr::s32 userData)
{
    (void)userData;

    if (!enabled || !services) {
        return;
    }

    if (!constantsInitialised) {
        constantsInitialised = true;

        idBaseMap = services->getPixelShaderConstantID("baseMap");
        idDetailMaps[0] = services->getPixelShaderConstantID("detailMap0");
        idDetailMaps[1] = services->getPixelShaderConstantID("detailMap1");
        idDetailMaps[2] = services->getPixelShaderConstantID("detailMap2");
        idDetailMaps[3] = services->getPixelShaderConstantID("detailMap3");
        idAmbientColor = services->getPixelShaderConstantID("ambientColor");
        idSunColor = services->getPixelShaderConstantID("sunColor");
        idSunDirection = services->getPixelShaderConstantID("sunDirection");
        idTideHeight = services->getPixelShaderConstantID("tideHeight");
    }

    const irr::s32 baseSampler = 0;
    services->setPixelShaderConstant(idBaseMap, &baseSampler, 1);
    for (irr::s32 i = 0; i < 4; ++i) {
        const irr::s32 detailSampler = i + 1;
        services->setPixelShaderConstant(idDetailMaps[i], &detailSampler, 1);
    }
    services->setPixelShaderConstant(idAmbientColor, ambientColor, 3);
    services->setPixelShaderConstant(idSunColor, sunColor, 3);
    services->setPixelShaderConstant(idSunDirection, sunDirectionVec, 3);
    services->setPixelShaderConstant(idTideHeight, &tideHeight, 1);
}
