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

#include "Light.hpp"

#include <cmath> //For fmod
#include <iostream>
#include "Constants.hpp"

//using namespace irr;

Light::Light()
    : lightLevel(0),
      ambientColor(255, 64, 64, 64),
      directionalColor(255, 205, 205, 205),
      sunDirection(0.0f, 0.5f, -0.8660254f)
{
    //ctor
}

Light::~Light()
{
    //dtor
}

void Light::load(irr::scene::ISceneManager* smgr, irr::f32 sunRise, irr::f32 sunSet, irr::scene::ISceneNode* parent)
{

    this->smgr = smgr;
    this->sunRise = sunRise;
    this->sunSet = sunSet;
    this->parent = parent;

    lightLevel = 0;

    ambientColor = irr::video::SColor(255,64,64,64);
    smgr->setAmbientLight(ambientColor);

    //add a directional light
    directionalLight = smgr->addLightSceneNode();
    directionalLight->setLightType(irr::video::ELT_DIRECTIONAL);
    const irr::core::vector3df lightRotation(30,0,0);
    directionalLight->setRotation(lightRotation); //Light from South, 30 deg above horizon

    // Direction from the ground towards the sun, derived from the light rotation
    // (local -Z of the light, matching Water_ps.glsl's sun direction).
    irr::core::matrix4 rotationMatrix;
    rotationMatrix.setRotationDegrees(lightRotation);
    sunDirection.set(0.0f, 0.0f, -1.0f);
    rotationMatrix.rotateVect(sunDirection);
    sunDirection.normalize();

    //Set non-varying light data
    irr::video::SLight lightData = directionalLight->getLightData();
    lightData.AmbientColor = irr::video::SColor(255,0,0,0);
    lightData.SpecularColor = irr::video::SColor(255,0,0,0);
    lightData.DiffuseColor = directionalColor;
    lightData.Radius = 50000;
    directionalLight->setLightData(lightData);

}

void Light::update(irr::f32 scenarioTime, irr::f32 rainFactor)
{
    //convert scenario time (in seconds) into hours
    irr::f32 hourTime = std::fmod(scenarioTime,SECONDS_IN_DAY)/SECONDS_IN_HOUR;

    //Light parameters
    irr::s32 lightLow=50;
	irr::s32 lightHigh=205;
	irr::s32 lightCos=45;

    if (hourTime >= 0               && hourTime < (sunRise - 0.5)) {lightLevel = lightLow;}
	if (hourTime >= (sunRise - 0.5) && hourTime < (sunRise + 0.5)) {lightLevel = (lightHigh-lightLow) * (hourTime - (sunRise - 0.5)) + lightLow;}
	if (hourTime >= (sunRise + 0.5) && hourTime < (sunSet  - 0.5)) {lightLevel = lightHigh;}
	if (hourTime >= (sunSet  - 0.5) && hourTime < (sunSet  + 0.5)) {lightLevel = (lightLow-lightHigh) * (hourTime - (sunSet - 0.5)) + lightHigh;}
	if (hourTime >= (sunSet  + 0.5) && hourTime <= 24            ) {lightLevel = lightLow;}

	//sinusoidal component
	lightLevel = (irr::s32)lightLevel + lightCos*cos((2*PI/24.0)*(hourTime-12.0));
	if (lightLevel > 255) { lightLevel = 255; }

    // Day/twilight factor for warm directional sun vs cooler ambient sky fill
    const irr::f32 dayFactor = static_cast<irr::f32>(lightLevel - lightLow) / static_cast<irr::f32>(lightHigh - lightLow);
    const irr::f32 clampedDay = (dayFactor < 0.0f) ? 0.0f : ((dayFactor > 1.0f) ? 1.0f : dayFactor);
    const irr::f32 twilight = 4.0f * clampedDay * (1.0f - clampedDay); // Peaks around sunrise/sunset

    auto clampByte = [](irr::f32 v) -> irr::u32 {
        if (v < 0.0f) return 0;
        if (v > 255.0f) return 255;
        return static_cast<irr::u32>(v);
    };

    // Overcast dimming during rain, applied to both ambient fill and directional sun.
    // rainFactor is 1.0 at level 5 and continues growing to maxEffectScale at level 10.
    const irr::f32 clampedRain = (rainFactor < 0.0f) ? 0.0f : ((rainFactor > 2.0f) ? 2.0f : rainFactor);
    const irr::f32 rainDim = 1.0f - 0.42f * clampedRain;

    // Slightly cooler/softer ambient light for realistic shadow contrast on terrain & ships
    const irr::f32 base = static_cast<irr::f32>(lightLevel) * rainDim;
    ambientColor = irr::video::SColor(
        255,
        clampByte(base * (0.82f + 0.08f * twilight)),
        clampByte(base * (0.86f + 0.02f * twilight)),
        clampByte(base * (0.94f - 0.06f * twilight))
    );
    smgr->setAmbientLight(ambientColor);

    // Warmer, stronger directional sunlight for crisp terrain relief and coastlines
    directionalColor = irr::video::SColor(
        255,
        clampByte(base * (1.00f + 0.14f * twilight)),
        clampByte(base * (0.98f - 0.02f * twilight)),
        clampByte(base * (0.92f - 0.18f * twilight))
    );
    irr::video::SLight lightData = directionalLight->getLightData();
    lightData.DiffuseColor = directionalColor;
    directionalLight->setLightData(lightData);

}

irr::video::SColor Light::getLightSColor() const
{
    return ambientColor;
}

irr::video::SColor Light::getDirectionalLightColor() const
{
    return directionalColor;
}

irr::core::vector3df Light::getSunDirection() const
{
    return sunDirection;
}

irr::u32 Light::getLightLevel() const
{
    return lightLevel;
}
