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

#ifndef __TERRAINSHADER_HPP_INCLUDED__
#define __TERRAINSHADER_HPP_INCLUDED__

#include "irrlicht.h"

// Owns the optional OpenGL terrain shader material. The material renderer
// keeps a reference to this callback, so after a successful create() the
// caller must drop() its own reference (or simply use the helper in Terrain).
class TerrainShader : public irr::video::IShaderConstantSetCallBack
{
    public:
        TerrainShader();
        virtual ~TerrainShader();

        // Creates the shader material. Returns false when shaders are disabled,
        // the driver is not OpenGL, or the shader failed to compile.
        bool create(irr::IrrlichtDevice* device);
        bool isEnabled() const { return enabled; }
        irr::s32 getMaterialType() const { return materialType; }

        void setLighting(const irr::video::SColor& ambient,
                         const irr::video::SColor& sun,
                         const irr::core::vector3df& sunDirection);
        void setTideHeight(irr::f32 tideHeight);

        virtual void OnSetConstants(irr::video::IMaterialRendererServices* services, irr::s32 userData) IRR_OVERRIDE;

    private:
        irr::video::IVideoDriver* driver;
        irr::s32 materialType;
        bool enabled;
        bool constantsInitialised;

        irr::s32 idBaseMap;
        irr::s32 idDetailMaps[4];
        irr::s32 idAmbientColor;
        irr::s32 idSunColor;
        irr::s32 idSunDirection;
        irr::s32 idTideHeight;

        irr::f32 ambientColor[3];
        irr::f32 sunColor[3];
        irr::f32 sunDirectionVec[3];
        irr::f32 tideHeight;
};

#endif // __TERRAINSHADER_HPP_INCLUDED__
