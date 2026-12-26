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

#include "RadarScreen.hpp"
#include <cstring>
#include <iostream>

#ifdef WITH_PROFILING
#include "iprof.hpp"
#else
#define IPROF(a) //intentionally empty placeholder
#endif

//using namespace irr;

RadarScreen::RadarScreen()
    : driver(0),
      radarScreen(0),
      parent(0),
      radarRadiusPx(0),
      tilt(0.0f)
{

}

RadarScreen::~RadarScreen()
{
    //dtor
}


void RadarScreen::load(irr::scene::ISceneManager* smgr, irr::scene::ISceneNode* parent, irr::core::vector3df offset, irr::f32 size, irr::f32 tilt)
{
    driver = smgr->getVideoDriver(); //store video driver so we can work with textures


	irr::scene::IMesh* radarPlane = smgr->getGeometryCreator()->createPlaneMesh(irr::core::dimension2d<irr::f32>(size, size));

    radarScreen = smgr->addMeshSceneNode(radarPlane);
    radarScreen->setMaterialFlag(irr::video::EMF_LIGHTING, false);
    this->parent = parent;
    this->offset = offset;
	this->tilt = tilt;
}

void RadarScreen::setRadarDisplayRadius(irr::u32 radiusPx)
{
    radarRadiusPx = radiusPx;
}

void RadarScreen::update(irr::video::IImage* radarImage)
{
    #ifdef WITH_PROFILING
    IPROF_FUNC;
    #endif

    if (!driver || !radarScreen || !parent || !radarImage) {
        return;
    }

    irr::core::matrix4 m;
    irr::core::vector3df offsetTransformed;
    irr::video::ITexture* oldTexture = 0;

    radarScreen->setVisible(true);

    { IPROF("link camera rotation");
    //link camera rotation to shipNode
    // get transformation matrix of node
    m.setRotationDegrees(parent->getRotation());

    // transform offset('offset' is relative to the local ship coordinates, and stays the same.)
    //'offsetTransformed' is transformed into the global coordinates

    m.transformVect(offsetTransformed,offset);

    //move screen
    radarScreen->setPosition(parent->getPosition() + offsetTransformed);
	radarScreen->setRotation(parent->getRotation()+irr::core::vector3df(-90+tilt,0,0));

    }{ IPROF("Get old texture");

    //Get old texture if it exists

    if (radarScreen->getMaterialCount()>0) {
        oldTexture = radarScreen->getMaterial(0).getTexture(0);
    }
    }{ IPROF("Make texture from image");
    // Reuse existing texture when dimensions & format match to avoid per-frame GPU reallocations
    if (oldTexture != 0 &&
        oldTexture->getOriginalSize() == radarImage->getDimension() &&
        oldTexture->getColorFormat() == radarImage->getColorFormat()) {
        void* texData = oldTexture->lock(irr::video::ETLM_WRITE_ONLY);
        void* imgData = radarImage->getData();
        if (texData && imgData) {
            const irr::u32 fullHeight = radarImage->getDimension().Height;
            const irr::u32 activeDim = (radarRadiusPx > 0 && radarRadiusPx * 2 < fullHeight) ? (radarRadiusPx * 2) : fullHeight;
            const irr::u32 imgPitch = radarImage->getPitch();
            const irr::u32 texPitch = oldTexture->getPitch();
            const irr::u8* src = static_cast<const irr::u8*>(imgData);
            irr::u8* dst = static_cast<irr::u8*>(texData);
            if (imgPitch == texPitch) {
                std::memcpy(dst, src, static_cast<std::size_t>(imgPitch) * activeDim);
            } else {
                const irr::u32 rowBytes = (imgPitch < texPitch) ? imgPitch : texPitch;
                for (irr::u32 y = 0; y < activeDim; y++) {
                    std::memcpy(dst + static_cast<std::size_t>(y) * texPitch,
                                src + static_cast<std::size_t>(y) * imgPitch,
                                rowBytes);
                }
            }
        }
        if (texData) { oldTexture->unlock(); }
        oldTexture = 0; // Keep the reused texture alive
    } else {
        // Disable mipmap generation for the dynamic 2D radar texture to avoid per-frame mipmap rebuild cost
        const bool oldMipMapFlag = driver->getTextureCreationFlag(irr::video::ETCF_CREATE_MIP_MAPS);
        driver->setTextureCreationFlag(irr::video::ETCF_CREATE_MIP_MAPS, false);
        radarScreen->setMaterialTexture(0, driver->addTexture("RadarImage", radarImage));
        driver->setTextureCreationFlag(irr::video::ETCF_CREATE_MIP_MAPS, oldMipMapFlag);
    }
    }{ IPROF("Scale texture");
    //Scale the texture to get 1:1 image to screen pixel mapping
    irr::f32 radarTextureScaling=1;
    if (radarImage->getDimension().Width>0) {
        radarTextureScaling = (irr::f32)radarRadiusPx * 2.0 / radarImage->getDimension().Width;
        if (radarTextureScaling > 1) {radarTextureScaling = 1;} //Don't scale if not needed
    }
    radarScreen->getMaterial(0).getTextureMatrix(0).setTextureScale(radarTextureScaling,radarTextureScaling); //Use this to scale to the correct size: Ratio between radarImage size and the screen pixel diameter.
    }{ IPROF("Remove old texture");
    //Remove old texture if it exists
    if (oldTexture!=0) {
            driver->removeTexture(oldTexture);
    }
    }

}

void RadarScreen::draw2D(const irr::core::rect<irr::s32>& destRect) const
{
    if (!driver || !radarScreen || radarScreen->getMaterialCount() == 0) {
        return;
    }
    irr::video::ITexture* tex = radarScreen->getMaterial(0).getTexture(0);
    if (!tex) {
        return;
    }
    const irr::core::dimension2d<irr::u32>& texSize = tex->getOriginalSize();
    const irr::u32 srcDim = (radarRadiusPx > 0 && radarRadiusPx * 2 < texSize.Width) ? (radarRadiusPx * 2) : texSize.Width;
    const irr::core::rect<irr::s32> srcRect(0, 0, static_cast<irr::s32>(srcDim), static_cast<irr::s32>(srcDim));
    driver->draw2DImage(tex, destRect, srcRect, 0, 0, false);
}

irr::scene::ISceneNode* RadarScreen::getSceneNode() const
{
    return radarScreen;
}

