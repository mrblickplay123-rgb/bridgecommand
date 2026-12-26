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

#include "RadarCalculation.hpp"

#include "Terrain.hpp"
#include "OwnShip.hpp"
#include "Buoys.hpp"
#include "OtherShips.hpp"
#include "OtherShip.hpp"
#include "RadarData.hpp"
#include "Angles.hpp"
#include "Constants.hpp"
#include "IniFile.hpp"
#include "NumberToImage.hpp"
#include "RadarGeometry.hpp"
#include "Utilities.hpp"

#include <iostream>
#include <cmath>
#include <cstring>
#include <cstdlib> //For rand()
#include <algorithm> //For sort()

#ifdef WITH_PROFILING
#include "iprof.hpp"
#else
#define IPROF(a) //intentionally empty placeholder
#endif

////using namespace irr;

RadarCalculation::RadarCalculation() : rangeResolution(128), angularResolution(360), radarGain(50), radarRainClutterReduction(0), radarSeaClutterReduction(0), lastBitmapWidth(0), polarLUTWidth(0), polarLUTOffCentre(-1.0f), polarLUTAngRes(0), polarLUTRangeRes(0), lastRenderedHeading(-999.0f), lastRenderedHeadUp(false), lastLUTbrill(-1.0f), colorLUTValid(false)
{
    currentRadarColourChoice=0;

    EBLRangeNm=0;
    EBLBrg=0;

    CursorRangeNm = 0;
    CursorBrg = 0;
    cursorRangeXNm = 0;
    cursorRangeYNm = 0;

    radarCursorsLastUpdated = clock();

    radarOn = true;

    brilliance = 1.0;

    //Radar modes: North up (false, false). Course up (true, true). Head up (true, false)
    headUp = false;
    stabilised = false;
    offCentreFraction = 0.0f;
    lastEffectiveRangeScale = 1.0f;
    trueVectors = true;
    vectorLengthMinutes = 6;
    arpaMode = 0;

    // What's selected in the GUI arpa list
    arpaListSelection = -1;

    //Hard coded in GUI and here for 10 parallel index lines
    for(irr::u32 i=0; i<10; i++) {
        piBearings.push_back(0.0);
        piRanges.push_back(0.0);
    }

    radarScreenStale = true;
    radarRadiusPx = 10; //Set to an arbitrary value initially, will be set later.

    currentScanAngle = 0;
    currentScanLine  = 0;
}

RadarCalculation::~RadarCalculation()
{
    //dtor
}

void RadarCalculation::load(std::string radarConfigFile, irr::IrrlichtDevice* dev)
{
    device = dev;

    // Radar resolution defaults from bc5.ini
    std::string userFolder = Utilities::getUserDir();
    std::string iniFilename = "bc5.ini";
    if (Utilities::pathExists(userFolder + iniFilename)) {
        iniFilename = userFolder + iniFilename;
    }
    rangeResolution = IniFile::iniFileTou32(iniFilename, "RADAR_RangeRes", rangeResolution);
    angularResolution = IniFile::iniFileTou32(iniFilename, "RADAR_AngularRes", angularResolution);
    irr::u32 rangeResolution_max = IniFile::iniFileTou32(iniFilename, "RADAR_RangeRes_Max");
    irr::u32 angularResolution_max = IniFile::iniFileTou32(iniFilename, "RADAR_AngularRes_Max");
    
    //Initial values for controls, all 0-100:
    radarGain = IniFile::iniFileTof32(iniFilename, "RADAR_InitialGain", radarGain);
    radarRainClutterReduction = IniFile::iniFileTof32(iniFilename, "RADAR_InitialRainClutter", radarRainClutterReduction);
    radarSeaClutterReduction = IniFile::iniFileTof32(iniFilename, "RADAR_InitialSeaClutter", radarSeaClutterReduction);

    if (radarGain > 100) { radarGain = 100; }
    if (radarGain < 0) { radarGain = 0; }
    
    if (radarRainClutterReduction > 100) { radarRainClutterReduction = 100; }
    if (radarRainClutterReduction < 0) { radarRainClutterReduction = 0; }
    
    if (radarSeaClutterReduction > 100) { radarSeaClutterReduction = 100; }
    if (radarSeaClutterReduction < 0) { radarSeaClutterReduction = 0; }

    //Load parameters from the radarConfig file (if it exists)
    irr::u32 numberOfRadarRanges = IniFile::iniFileTou32(radarConfigFile,"NumberOfRadarRanges");
    if (numberOfRadarRanges==0) {
        //Assume file doesn't exist, and load defaults

        //Set radar ranges:
        radarRangeNm.push_back(0.5);
        radarRangeNm.push_back(1.0);
        radarRangeNm.push_back(1.5);
        radarRangeNm.push_back(3.0);
        radarRangeNm.push_back(6.0);
        radarRangeNm.push_back(12.0);
        radarRangeNm.push_back(24.0);
        //Initial radar range
        radarRangeIndex=3;

        radarScannerHeight = 2.0;
        radarNoiseLevel = 0.000000000005;
        radarSeaClutter = 0.000000001;
        radarRainClutter = 0.00001;

        rangeSensitivity = 20;

        irr::video::SColor radarBackgroundColour;
        irr::video::SColor radarForegroundColour;
        irr::video::SColor radarSurroundColour;

        radarBackgroundColour.setAlpha(255);
        radarBackgroundColour.setRed(0);
        radarBackgroundColour.setGreen(0);
        radarBackgroundColour.setBlue(200);

        radarForegroundColour.setAlpha(255);
        radarForegroundColour.setRed(255);
        radarForegroundColour.setGreen(220);
        radarForegroundColour.setBlue(0);

        radarSurroundColour.setAlpha(255);
        radarSurroundColour.setRed(128);
        radarSurroundColour.setGreen(128);
        radarSurroundColour.setBlue(128);

        
        radarBackgroundColours.push_back(radarBackgroundColour);
        radarForegroundColours.push_back(radarForegroundColour);
        radarSurroundColours.push_back(radarSurroundColour);

        // Check in case resolution is set to an invalid value
        if (rangeResolution < 1) {rangeResolution = 128;}
        if (angularResolution < 1) {angularResolution = 360;}
        // Limit to maximum (if set)
        if (rangeResolution_max > 0 && rangeResolution > rangeResolution_max) {
            rangeResolution = rangeResolution_max;
        }
        if (angularResolution_max > 0 && angularResolution > angularResolution_max) {
            angularResolution = angularResolution_max;
        }
    
    } else {
        //Load from file, but check plausibility where required

        //Use numberOfRadarRanges, which we know is at least 1, to fill the radarRangeNm vector
        for (unsigned int i = 1; i <= numberOfRadarRanges; i++) {
            irr::f32 thisRadarRange = IniFile::iniFileTof32(radarConfigFile,IniFile::enumerate1("RadarRange",i));
            if (thisRadarRange<=0) {thisRadarRange = 1;} //Check value is reasonable
            radarRangeNm.push_back(thisRadarRange);
        }
        std::sort(radarRangeNm.begin(), radarRangeNm.end());

        //Initial radar range
        radarRangeIndex=numberOfRadarRanges/2;

        //Radar scanner height (Metres)
        radarScannerHeight = IniFile::iniFileTof32(radarConfigFile,"radar_height");

        //Noise parameters
        radarNoiseLevel = IniFile::iniFileTof32(radarConfigFile,"radar_noise");
        radarSeaClutter = IniFile::iniFileTof32(radarConfigFile,"radar_sea_clutter");
        radarRainClutter=IniFile::iniFileTof32(radarConfigFile,"radar_rain_clutter");
        rangeSensitivity = IniFile::iniFileTof32(radarConfigFile,"radar_range_sensitivity");
        if (radarNoiseLevel < 0) {radarNoiseLevel = 0.000000000005;}
        if (radarSeaClutter < 0) {radarSeaClutter = 0.000000001;}
        if (radarRainClutter< 0) {radarRainClutter= 0.00001;}
        if (rangeSensitivity< 0) {rangeSensitivity=20;}

        irr::u32 numberOfRadarColourSets = IniFile::iniFileTof32(radarConfigFile,"NumberOfRadarColourSets");
        if (numberOfRadarColourSets == 0) {
            //legacy loading
            irr::video::SColor radarBackgroundColour;
            irr::video::SColor radarForegroundColour;
            irr::video::SColor radarSurroundColour;

            radarBackgroundColour.setAlpha(255);
            radarBackgroundColour.setRed(IniFile::iniFileTou32(radarConfigFile,"radar_bg_red"));
            radarBackgroundColour.setGreen(IniFile::iniFileTou32(radarConfigFile,"radar_bg_green"));
            radarBackgroundColour.setBlue(IniFile::iniFileTou32(radarConfigFile,"radar_bg_blue"));

            radarForegroundColour.setAlpha(255);
            radarForegroundColour.setRed(IniFile::iniFileTou32(radarConfigFile,"radar1_red"));
            radarForegroundColour.setGreen(IniFile::iniFileTou32(radarConfigFile,"radar1_green"));
            radarForegroundColour.setBlue(IniFile::iniFileTou32(radarConfigFile,"radar1_blue"));

            radarSurroundColour.setAlpha(255);
            radarSurroundColour.setRed(IniFile::iniFileTou32(radarConfigFile, "radar_surround_red", 128));
            radarSurroundColour.setGreen(IniFile::iniFileTou32(radarConfigFile, "radar_surround_green", 128));
            radarSurroundColour.setBlue(IniFile::iniFileTou32(radarConfigFile, "radar_surround_blue", 128));

            radarBackgroundColours.push_back(radarBackgroundColour);
            radarForegroundColours.push_back(radarForegroundColour);
            radarSurroundColours.push_back(radarSurroundColour);
        } else {
            for (unsigned int i = 1; i <= numberOfRadarColourSets; i++) {
                irr::video::SColor radarBackgroundColour;
                irr::video::SColor radarForegroundColour;
                irr::video::SColor radarSurroundColour;

                radarBackgroundColour.setAlpha(255);
                radarBackgroundColour.setRed(IniFile::iniFileTou32(radarConfigFile,IniFile::enumerate1("radar_bg_red",i)));
                radarBackgroundColour.setGreen(IniFile::iniFileTou32(radarConfigFile,IniFile::enumerate1("radar_bg_green",i)));
                radarBackgroundColour.setBlue(IniFile::iniFileTou32(radarConfigFile,IniFile::enumerate1("radar_bg_blue",i)));

                radarForegroundColour.setAlpha(255);
                radarForegroundColour.setRed(IniFile::iniFileTou32(radarConfigFile,IniFile::enumerate1("radar1_red",i)));
                radarForegroundColour.setGreen(IniFile::iniFileTou32(radarConfigFile,IniFile::enumerate1("radar1_green",i)));
                radarForegroundColour.setBlue(IniFile::iniFileTou32(radarConfigFile,IniFile::enumerate1("radar1_blue",i)));

                radarSurroundColour.setAlpha(255);
                radarSurroundColour.setRed(IniFile::iniFileTou32(radarConfigFile, IniFile::enumerate1("radar_surround_red", i), 128));
                radarSurroundColour.setGreen(IniFile::iniFileTou32(radarConfigFile, IniFile::enumerate1("radar_surround_green", i), 128));
                radarSurroundColour.setBlue(IniFile::iniFileTou32(radarConfigFile, IniFile::enumerate1("radar_surround_blue", i), 128));

                radarBackgroundColours.push_back(radarBackgroundColour);
                radarForegroundColours.push_back(radarForegroundColour);    
                radarSurroundColours.push_back(radarSurroundColour);
            }
        }

        // Resolution settings:

        // Override resolution if set in own ship's radar.ini file
        rangeResolution = IniFile::iniFileTou32(radarConfigFile, "RADAR_RangeRes", rangeResolution);
        angularResolution = IniFile::iniFileTou32(radarConfigFile, "RADAR_AngularRes", angularResolution);
        // Check in case resolution is still not valid
        if (rangeResolution < 1) {rangeResolution = 128;}
        if (angularResolution < 1) {angularResolution = 360;}
        // Limit to maximum (if set)
        if (rangeResolution_max > 0 && rangeResolution > rangeResolution_max) {
            rangeResolution = rangeResolution_max;
        }
        if (angularResolution_max > 0 && angularResolution > angularResolution_max) {
            angularResolution = angularResolution_max;
        }

    }

    //initialise scanArray size (angularResolution x rangeResolution points per scan)
    scanArray.resize(angularResolution,std::vector<irr::f32>(rangeResolution,0.0));
    scanArrayAmplified.resize(angularResolution,std::vector<irr::f32>(rangeResolution,0.0));
    scanArrayToPlot.resize(angularResolution,std::vector<irr::f32>(rangeResolution,0.0));
    scanArrayToPlotPrevious.resize(angularResolution,std::vector<irr::f32>(rangeResolution,0.0));
    flatScanQuantised.assign(static_cast<std::size_t>(angularResolution) * rangeResolution, 0);
    toReplot.resize(angularResolution);
    polarLUTWidth = 0; // force LUT rebuild if resolutions changed
    colorLUTValid = false;

    //initialise arrays
    for(irr::u32 i = 0; i<angularResolution; i++) {
        for(irr::u32 j = 0; j<rangeResolution; j++) {
            scanArray[i][j] = 0.0;
            scanArrayAmplified[i][j] = 0.0;
            scanArrayToPlot[i][j] = 0.0;
            scanArrayToPlotPrevious[i][j] = -1.0;
        }
    }

    scanAngleStep = 360.0f / (irr::f32) angularResolution;
}

void RadarCalculation::decreaseRange()
{
    if (radarRangeIndex>0) {
        radarRangeIndex--;
    }
}

void RadarCalculation::increaseRange()
{
    if (radarRangeIndex<radarRangeNm.size()-1) {
        radarRangeIndex++;
    }
}

irr::f32 RadarCalculation::getRangeNm() const
{
    return radarRangeNm.at(radarRangeIndex); //Assume that radarRangeIndex is in bounds
}

void RadarCalculation::setGain(irr::f32 value)
{
    radarGain = value;
}

void RadarCalculation::setClutter(irr::f32 value)
{
    radarSeaClutterReduction = value;
}

void RadarCalculation::setRainClutter(irr::f32 value)
{
    radarRainClutterReduction = value;
}

irr::f32 RadarCalculation::getGain() const
{
    return radarGain;
}

irr::f32 RadarCalculation::getClutter() const
{
    return radarSeaClutterReduction;
}

irr::f32 RadarCalculation::getRainClutter() const
{
    return radarRainClutterReduction;
}

void RadarCalculation::increaseClutter(irr::f32 value)
{
    radarSeaClutterReduction += value;
    if (radarSeaClutterReduction > 100) {
        radarSeaClutterReduction = 100;
    }
}

void RadarCalculation::decreaseClutter(irr::f32 value)
{
    radarSeaClutterReduction -= value;
    if (radarSeaClutterReduction < 0) {
        radarSeaClutterReduction = 0;
    }
}

void RadarCalculation::increaseRainClutter(irr::f32 value)
{
    radarRainClutterReduction += value;
    if (radarRainClutterReduction > 100) {
        radarRainClutterReduction = 100;
    }
}

void RadarCalculation::decreaseRainClutter(irr::f32 value)
{
    radarRainClutterReduction -= value;
    if (radarRainClutterReduction < 0) {
        radarRainClutterReduction = 0;
    }
}

void RadarCalculation::increaseGain(irr::f32 value)
{
    radarGain += value;
    if (radarGain > 100) {
        radarGain = 100;
    }
}

void RadarCalculation::decreaseGain(irr::f32 value)
{
    radarGain -= value;
    if (radarGain < 0) {
        radarGain = 0;
    }
}

irr::f32 RadarCalculation::getEBLRangeNm() const
{
    return EBLRangeNm;
}

irr::f32 RadarCalculation::getCursorBrg() const
{
    return CursorBrg;
}

irr::f32 RadarCalculation::getCursorRangeNm() const
{
    return CursorRangeNm;
}

irr::f32 RadarCalculation::getEBLBrg() const
{
    return EBLBrg;
}

void RadarCalculation::setPIData(irr::s32 PIid, irr::f32 PIbearing, irr::f32 PIrange)
{
    if (PIid >= 0 && PIid < (irr::s32)piBearings.size() && PIid < (irr::s32)piRanges.size()) {
        piBearings.at(PIid) = PIbearing;
        piRanges.at(PIid) = PIrange;
    }
}

irr::f32 RadarCalculation::getPIbearing(irr::s32 PIid) const
{
    if (PIid >= 0 && PIid < (irr::s32)piBearings.size()) {
        return piBearings.at(PIid);
    } else {
        return 0;
    }
}

irr::f32 RadarCalculation::getPIrange(irr::s32 PIid) const
{
    if (PIid >= 0 && PIid < (irr::s32)piRanges.size()) {
        return piRanges.at(PIid);
    } else {
        return 0;
    }
}

void RadarCalculation::increaseCursorRangeXNm()
{
    //Only trigger this if there's been enough time since the last update.
    clock_t clockNow = clock();
    float elapsed = (float)(clockNow - radarCursorsLastUpdated)/CLOCKS_PER_SEC;
    if (elapsed > 0.03) {
        radarCursorsLastUpdated = clockNow;
        irr::f32 oldCursorRangeXNm = cursorRangeXNm;
        const irr::f32 nominalRange = getRangeNm();
        cursorRangeXNm += nominalRange/100;

        // Limit to display circle (accounting for vertical off-centre in Head Up / Course Up)
        const irr::f32 offYNm = headUp ? (offCentreFraction * nominalRange) : 0.0f;
        const irr::f32 dispY = cursorRangeYNm - offYNm;
        const irr::f32 testDist = std::sqrt(cursorRangeXNm*cursorRangeXNm + dispY*dispY);
        if (testDist > nominalRange) {
            cursorRangeXNm = oldCursorRangeXNm;
        }
    }
}

void RadarCalculation::decreaseCursorRangeXNm()
{
    //Only trigger this if there's been enough time since the last update.
    clock_t clockNow = clock();
    float elapsed = (float)(clockNow - radarCursorsLastUpdated)/CLOCKS_PER_SEC;
    if (elapsed > 0.03) {
        radarCursorsLastUpdated = clockNow;
        irr::f32 oldCursorRangeXNm = cursorRangeXNm;
        const irr::f32 nominalRange = getRangeNm();
        cursorRangeXNm -= nominalRange/100;
        // Limit to display circle
        const irr::f32 offYNm = headUp ? (offCentreFraction * nominalRange) : 0.0f;
        const irr::f32 dispY = cursorRangeYNm - offYNm;
        const irr::f32 testDist = std::sqrt(cursorRangeXNm*cursorRangeXNm + dispY*dispY);
        if (testDist > nominalRange) {
            cursorRangeXNm = oldCursorRangeXNm;
        }
    }
}

void RadarCalculation::increaseCursorRangeYNm()
{
    //Only trigger this if there's been enough time since the last update.
    clock_t clockNow = clock();
    float elapsed = (float)(clockNow - radarCursorsLastUpdated)/CLOCKS_PER_SEC;
    if (elapsed > 0.03) {
        radarCursorsLastUpdated = clockNow;
        irr::f32 oldCursorRangeYNm = cursorRangeYNm;
        const irr::f32 nominalRange = getRangeNm();
        cursorRangeYNm += nominalRange/100;
        // Limit to display circle
        const irr::f32 offYNm = headUp ? (offCentreFraction * nominalRange) : 0.0f;
        const irr::f32 dispY = cursorRangeYNm - offYNm;
        const irr::f32 testDist = std::sqrt(cursorRangeXNm*cursorRangeXNm + dispY*dispY);
        if (testDist > nominalRange) {
            cursorRangeYNm = oldCursorRangeYNm;
        }
    }
}

void RadarCalculation::decreaseCursorRangeYNm()
{
    //Only trigger this if there's been enough time since the last update.
    clock_t clockNow = clock();
    float elapsed = (float)(clockNow - radarCursorsLastUpdated)/CLOCKS_PER_SEC;
    if (elapsed > 0.03) {
        radarCursorsLastUpdated = clockNow;
        irr::f32 oldCursorRangeYNm = cursorRangeYNm;
        const irr::f32 nominalRange = getRangeNm();
        cursorRangeYNm -= nominalRange/100;
        // Limit to display circle
        const irr::f32 offYNm = headUp ? (offCentreFraction * nominalRange) : 0.0f;
        const irr::f32 dispY = cursorRangeYNm - offYNm;
        const irr::f32 testDist = std::sqrt(cursorRangeXNm*cursorRangeXNm + dispY*dispY);
        if (testDist > nominalRange) {
            cursorRangeYNm = oldCursorRangeYNm;
        }
    }
}

void RadarCalculation::increaseEBLRange()
{
    //Only trigger this if there's been enough time since the last update.
    clock_t clockNow = clock();
    float elapsed = (float)(clockNow - radarCursorsLastUpdated)/CLOCKS_PER_SEC;
    if (elapsed > 0.03) {
        radarCursorsLastUpdated = clockNow;

        EBLRangeNm += getRangeNm()/100;

    }
}

void RadarCalculation::decreaseEBLRange()
{
    //Only trigger this if there's been enough time since the last update.
    clock_t clockNow = clock();
    float elapsed = (float)(clockNow - radarCursorsLastUpdated)/CLOCKS_PER_SEC;
    if (elapsed > 0.03) {
        radarCursorsLastUpdated = clockNow;

        EBLRangeNm -= getRangeNm()/100;
        if (EBLRangeNm<0) {
            EBLRangeNm = 0;
        }
    }
}

void RadarCalculation::increaseEBLBrg()
{
    //Only trigger this if there's been enough time since the last update.
    clock_t clockNow = clock();
    float elapsed = (float)(clockNow - radarCursorsLastUpdated)/CLOCKS_PER_SEC;
    if (elapsed > 0.03) {
        radarCursorsLastUpdated = clockNow;

        EBLBrg++;
        while (EBLBrg >= 360) {
            EBLBrg -= 360;
        }
    }
}

void RadarCalculation::decreaseEBLBrg()
{
    //Only trigger this if there's been enough time since the last update.
    clock_t clockNow = clock();
    float elapsed = (float)(clockNow - radarCursorsLastUpdated)/CLOCKS_PER_SEC;
    if (elapsed > 0.03) {
        radarCursorsLastUpdated = clockNow;

        EBLBrg--;
        while (EBLBrg < 0) {
            EBLBrg += 360;
        }
    }
}

void RadarCalculation::setNorthUp()
{
    //Radar modes: North up (false, false). Course up (true, true). Head up (true, false)
    headUp = false;
    stabilised = false;
    offCentreFraction = 0.0f;
    radarScreenStale = true;
}

void RadarCalculation::setCourseUp()
{
    //Radar modes: North up (false, false). Course up (true, true). Head up (true, false)
    headUp = true;
    stabilised = true;
    radarScreenStale = true;
}

void RadarCalculation::setHeadUp()
{
    //Radar modes: North up (false, false). Course up (true, true). Head up (true, false)
    headUp = true;
    stabilised = false;
    radarScreenStale = true;
}

bool RadarCalculation::getHeadUp() const//Head or course up
{
    return headUp;
}

bool RadarCalculation::getStabilised() const
{
    return stabilised;
}

void RadarCalculation::setOffCentreFraction(irr::f32 fraction)
{
    // Off-centre is only available in Head Up / Course Up modes
    if (!headUp) {
        fraction = 0.0f;
    }
    if (fraction < 0.0f) {
        fraction = 0.0f;
    }
    if (fraction > MAX_OFF_CENTRE_FRACTION) {
        fraction = MAX_OFF_CENTRE_FRACTION;
    }
    if (std::fabs(offCentreFraction - fraction) > 1e-4f) {
        offCentreFraction = fraction;
        radarScreenStale = true;
    }
}

irr::f32 RadarCalculation::getOffCentreFraction() const
{
    return headUp ? offCentreFraction : 0.0f;
}

void RadarCalculation::toggleRadarOn()
{
	radarOn = !radarOn;

	if (!radarOn) {
		//Reset array to empty
		for (irr::u32 i = 0; i < angularResolution; i++) {
			for (irr::u32 j = 0; j < rangeResolution; j++) {
				scanArrayToPlot[i][j] = 0.0;
			}
		}
        radarScreenStale = true;
	}
}

bool RadarCalculation::isRadarOn() const
{
    return radarOn;
}

int RadarCalculation::getArpaMode() const
{
    return arpaMode;
}

void RadarCalculation::setArpaMode(int mode)
{
    // 0: Off/Manual, 1: MARPA, 2: ARPA
    arpaMode = mode;
    if (arpaMode < 1) {
        // Clear arpa scans:
        // Remove all ARPA (not manual) contacts from arpaContacts. Clear arpaTracks, but reset estimate.displayID to 0 for manual contacts, so it is regenerated 
        for (int i = arpaContacts.size() - 1; i >= 0; i--) {
            // Iterate from end to start, as we may be removing items
            if (arpaContacts.at(i).contactType == CONTACT_MANUAL) {
                arpaContacts.at(i).estimate.displayID = 0;
            } else {
                // Remove it
                arpaContacts.erase(arpaContacts.begin() + i);
            }
        }
        arpaTracks.clear(); // This will be regenerated as we have set display ID to 0
    }
}

void RadarCalculation::setRadarARPARel()
{
    trueVectors = false;
}

void RadarCalculation::setRadarARPATrue()
{
    trueVectors = true;
}

void RadarCalculation::setArpaListSelection(irr::s32 selection) 
{
    arpaListSelection = selection;
}

irr::s32 RadarCalculation::getArpaListSelection() const
{
    return arpaListSelection;
}

void RadarCalculation::setRadarARPAVectors(irr::f32 vectorMinutes)
{
    vectorLengthMinutes = vectorMinutes;
}

void RadarCalculation::setRadarDisplayRadius(irr::u32 radiusPx)
{
    if (radarRadiusPx != radiusPx) { //If changed
        radarRadiusPx = radiusPx;
        radarScreenStale=true;
    }
}

irr::u32 RadarCalculation::getARPATracksSize() const
{
    return arpaTracks.size();
}

int RadarCalculation::getARPAContactIDFromTrackIndex(irr::u32 trackIndex) const
{
    if (trackIndex >= 0 && trackIndex < arpaTracks.size()) {
        return arpaTracks.at(trackIndex);
    } else {
        // Not found
        return -1;
    }
}

ARPAContact RadarCalculation::getARPAContactFromTrackIndex(irr::u32 trackIndex) const
{
    
    int contactID = getARPAContactIDFromTrackIndex(trackIndex);

    if(contactID >=0 && contactID < arpaContacts.size()){
        return arpaContacts.at(contactID);
    } else {
        ARPAContact emptyContact;
        return emptyContact;
    }
}

const ARPAEstimatedState& RadarCalculation::getARPAEstimateFromTrackIndex(irr::u32 trackIndex) const
{
    static const ARPAEstimatedState emptyEstimate;
    int contactID = getARPAContactIDFromTrackIndex(trackIndex);
    if (contactID >= 0 && static_cast<size_t>(contactID) < arpaContacts.size()) {
        return arpaContacts[contactID].estimate;
    }
    return emptyEstimate;
}

void RadarCalculation::changeRadarColourChoice() 
{
    currentRadarColourChoice++;
    if (currentRadarColourChoice >= radarBackgroundColours.size()) {
        //Assume radarBackgroundColours and radarForegroundColours are the same size
        //We check size of both before using currentRadarColourChoice
        currentRadarColourChoice = 0;
    }
    radarScreenStale = true;
}

void RadarCalculation::update(irr::video::IImage * radarImage, irr::video::IImage * radarImageOverlaid, irr::core::vector3d<int64_t> offsetPosition, const Terrain& terrain, const OwnShip& ownShip, const Buoys& buoys, const OtherShips& otherShips, irr::f32 weather, irr::f32 rain, irr::f32 tideHeight, irr::f32 deltaTime, uint64_t absoluteTime, irr::f32 scenarioTime, irr::core::vector2di mouseRelPosition, bool isMouseDown)
{

    #ifdef WITH_PROFILING
    IPROF_FUNC;
    #endif

    { IPROF("Set up");

    //Reset screen if needed
    if(radarScreenStale) {
        radarImage->fill(getRadarSurroundColour());
        //Reset 'previous' array so it will all get re-drawn
        for(irr::u32 i = 0; i<angularResolution; i++) {
            toReplot[i] = true;
            for(irr::u32 j = 0; j<rangeResolution; j++) {
                scanArrayToPlotPrevious[i][j] = -1.0;
            }
        }
        radarScreenStale = false;
    }

    } { IPROF("Mouse cursor");

    //Find position of mouse cursor for radar cursor
    if (isMouseDown && radarRadiusPx > 0) {
        const irr::f32 nominalRange = radarRangeNm.at(radarRangeIndex);
        const irr::f32 radiusF = static_cast<irr::f32>(radarRadiusPx);
        const irr::f32 dispDistSq = static_cast<irr::f32>(mouseRelPosition.X) * static_cast<irr::f32>(mouseRelPosition.X) +
                                    static_cast<irr::f32>(mouseRelPosition.Y) * static_cast<irr::f32>(mouseRelPosition.Y);
        // Check if click is inside the radar display circle
        if (dispDistSq <= radiusF * radiusF) {
            const irr::f32 activeOffYPx = headUp ? (offCentreFraction * radiusF) : 0.0f;
            cursorRangeXNm = static_cast<irr::f32>(mouseRelPosition.X) / radiusF * nominalRange;
            cursorRangeYNm = -1.0f * (static_cast<irr::f32>(mouseRelPosition.Y) - activeOffYPx) / radiusF * nominalRange;
        }
    }

    // Always update the CursorRangeNm and CursorBrg from the current cursorRangeXNm and cursorRangeYNm 
    CursorBrg = irr::core::RADTODEG*std::atan2(cursorRangeXNm,cursorRangeYNm);
    if (headUp) {
        // Adjust angle if needed
        CursorBrg += ownShip.getHeading();
    }
    CursorBrg = Angles::normaliseAngle(CursorBrg);
    CursorRangeNm = pow(pow(cursorRangeXNm,2)+pow(cursorRangeYNm,2),0.5);

    } { IPROF("Scan");
    scan(offsetPosition, terrain, ownShip, buoys, otherShips, weather, rain, tideHeight, deltaTime, absoluteTime, scenarioTime); // scan into scanArray[row (angle)][column (step)], and with filtering and amplification into scanArrayAmplified[][]
    } { IPROF("Update ARPA");
	updateARPA(offsetPosition, ownShip, absoluteTime); //From data in arpaContacts, updated in scan()
	} { IPROF("Render");
	render(radarImage, radarImageOverlaid, ownShip.getCOG(), ownShip.getSOG()); //From scanArrayAmplified[row (angle)][column (step)], render to radarImage
	}

}


void RadarCalculation::scan(irr::core::vector3d<int64_t> offsetPosition, const Terrain& terrain, const OwnShip& ownShip, const Buoys& buoys, const OtherShips& otherShips, irr::f32 weather, irr::f32 rain, irr::f32 tideHeight, irr::f32 deltaTime, uint64_t absoluteTime, irr::f32 scenarioTime)
{

    //IPROF_FUNC;
    const irr::u32 SECONDS_BETWEEN_SCANS = 2;

    irr::core::vector3df position = ownShip.getPosition();
    //Get absolute position relative to SW corner of world model
    irr::core::vector3d<int64_t> absolutePosition = offsetPosition;
    absolutePosition.X += position.X;
    absolutePosition.Y += position.Y;
    absolutePosition.Z += position.Z;

    //Some tuning constants
    irr::f32 radarFactorLand=2.0;
    irr::f32 radarFactorVessel=0.0001;
    irr::f32 radarFactorRACON = radarFactorVessel * pow(1852.0/200.0, 2); // for Equivalent RCS of 1m2 at 200m(Fig 8.11, Target detection by marine radar)
    irr::f32 radarFactorSART = radarFactorRACON * 0.1; // Like RACON, but lower strength;

    //Convert range to cell size (extended when Off-centre is active in Head Up / Course Up, keeping rangeResolution fixed)
    const irr::f32 activeOffCentre = headUp ? offCentreFraction : 0.0f;
    const irr::f32 effectiveRangeScale = 1.0f + activeOffCentre;
    irr::f32 cellLength = M_IN_NM * radarRangeNm.at(radarRangeIndex) * effectiveRangeScale / rangeResolution; //Assume that radarRangeIndex is in bounds

    //Load radar data for other contacts
    std::vector<RadarData> radarData;
    radarData.reserve(otherShips.getNumber() + buoys.getNumber());
    //For other ships
    for (std::vector<RadarData>::size_type contactID=1; contactID<=otherShips.getNumber(); contactID++) {
        radarData.push_back(otherShips.getRadarData(contactID,position));
    }
    //For buoys
    for (std::vector<RadarData>::size_type contactID=1; contactID<=buoys.getNumber(); contactID++) {
        radarData.push_back(buoys.getRadarData(contactID,position));
    }

    const irr::f32 RADAR_RPM = 25; //Todo: Make a ship parameter
    const irr::f32 RPMtoDEGPERSECOND = 6;
    irr::u32 scansPerLoop = RADAR_RPM * RPMtoDEGPERSECOND * deltaTime / (irr::f32) scanAngleStep + (irr::f32) rand() / RAND_MAX ; //Add random value (0-1, mean 0.5), so with rounding, we get the correct radar speed, even though we can only do an integer number of scans

    if (scansPerLoop > 30) {scansPerLoop = 30;} //Limit to reasonable bounds

    // By default show SART returns if scanned within 3s, but may need to be longer with high time acceleration)
    // 30 here is max number of scans per loop
    uint64_t maxTimeForSARTDetected = std::max(3, int(2 * deltaTime * 360 / (30 * scanAngleStep)));

    // Precompute loop-invariant gain and filter parameters
    const irr::f32 rainFilter = std::pow(radarRainClutterReduction / 100.0f, 0.1f);
    const irr::f32 oneMinusRainFilter = 1.0f - rainFilter;
    const irr::f32 maxSTCdistance = 8.0f * M_IN_NM * radarSeaClutterReduction / 100.0f;
    const irr::f32 radarBaseGain = 500000.0f * (8.0f * std::pow(radarGain / 100.0f, 4));
    const irr::f32 invTwoEarthRad = 1.0f / (2.0f * EARTH_RAD_M * EARTH_RAD_CORRECTION);
    const irr::f32 maxScanRange = cellLength * (static_cast<irr::f32>(rangeResolution) + 0.5f);

    std::vector<std::size_t> activeContacts;
    activeContacts.reserve(radarData.size());

    for(irr::u32 i = 0; i<scansPerLoop;i++) { //Start of repeatable scan section

        // the actual angle we want to work with has to be determined here
        currentScanAngle = ((irr::f32) currentScanLine / (irr::f32) angularResolution) * 360.0f;

        // Precompute angle trig outside the rangeResolution loop
        const irr::f32 minCellAngle = Angles::normaliseAngle(currentScanAngle - scanAngleStep/2.0f);
        const irr::f32 maxCellAngle = Angles::normaliseAngle(currentScanAngle + scanAngleStep/2.0f);
        const irr::f32 sinScanAngle = std::sin(currentScanAngle * irr::core::DEGTORAD);
        const irr::f32 cosScanAngle = std::cos(currentScanAngle * irr::core::DEGTORAD);
        const irr::f32 sinMinAngle = std::sin(minCellAngle * irr::core::DEGTORAD);
        const irr::f32 cosMinAngle = std::cos(minCellAngle * irr::core::DEGTORAD);
        const irr::f32 sinMaxAngle = std::sin(maxCellAngle * irr::core::DEGTORAD);
        const irr::f32 cosMaxAngle = std::cos(maxCellAngle * irr::core::DEGTORAD);

        // Pre-filter contacts that can possibly intersect this scan beam
        activeContacts.clear();
        for (std::size_t ci = 0; ci < radarData.size(); ++ci) {
            const RadarData& c = radarData[ci];
            const bool sartActive = c.SART && (c.SARTtimeStamp > 0) && (absoluteTime - c.SARTtimeStamp <= maxTimeForSARTDetected);
            if (sartActive) {
                activeContacts.push_back(ci);
                continue;
            }
            const irr::f32 maxDim = std::fmax(c.width, c.length);
            if (c.minRange > maxScanRange + maxDim && (c.range - maxDim) > maxScanRange) {
                continue;
            }
            const bool nearOwnShip = (c.range <= maxDim * 1.5f + cellLength);
            if (nearOwnShip ||
                Angles::isAngleBetween(c.angle, minCellAngle, maxCellAngle) ||
                Angles::isAngleBetween(c.minAngle, minCellAngle, maxCellAngle) ||
                Angles::isAngleBetween(c.maxAngle, minCellAngle, maxCellAngle) ||
                (Angles::normaliseAngle(c.minAngle - minCellAngle) > 270.0f && Angles::normaliseAngle(c.maxAngle - maxCellAngle) < 90.0f)) {
                activeContacts.push_back(ci);
            }
        }

        irr::f32 scanSlope = -0.5; //Slope at start of scan (in metres/metre) - Make slightly negative so vessel contacts close in get detected
        
        // clear this line (before the main scan loop, so we can add things like racon which will appear beyond contact
        for (irr::u32 currentStep = 1; currentStep < rangeResolution; currentStep++) { //Note that currentStep starts as 1, not 0. This is used in anti-rain clutter filter, which checks element at currentStep-1
            scanArray[currentScanLine][currentStep] = 0.0;
        }

        // Clip beam scan length analytically to the display circle when off-centre is active
        irr::u32 maxScanStep = rangeResolution;
        if (activeOffCentre > 0.0f) {
            const irr::f32 screenAngleRad = (currentScanAngle - ownShip.getHeading()) * irr::core::DEGTORAD;
            const irr::f32 maxRayFrac = RadarGeometry::maxRayFractionVertical(activeOffCentre, screenAngleRad);
            const irr::u32 clippedStep = static_cast<irr::u32>(std::ceil(maxRayFrac * static_cast<irr::f32>(rangeResolution) / effectiveRangeScale)) + 1;
            if (clippedStep < maxScanStep) {
                maxScanStep = clippedStep;
            }
        }

        for (irr::u32 currentStep = 1; currentStep<maxScanStep; currentStep++) { //Note that currentStep starts as 1, not 0. This is used in anti-rain clutter filter, which checks element at currentStep-1
            //scan into array, accessed as  scanArray[row (angle)][column (step)]

            //Get location of area being scanned
            irr::f32 localRange = cellLength*currentStep;
            irr::f32 relX = localRange*sinScanAngle; //Distance from ship
            irr::f32 relZ = localRange*cosScanAngle;
            irr::f32 localX = position.X + relX;
            irr::f32 localZ = position.Z + relZ;

            //get extents
            irr::f32 minCellRange = localRange - cellLength/2.0f;
            irr::f32 maxCellRange = localRange + cellLength/2.0f;

            // Get extreme points
            irr::f32 relXCorner1 = minCellRange*sinMinAngle;
            irr::f32 relXCorner2 = minCellRange*sinMaxAngle;
            irr::f32 relXCorner3 = maxCellRange*sinMinAngle;
            irr::f32 relXCorner4 = maxCellRange*sinMaxAngle;
            irr::f32 relZCorner1 = minCellRange*cosMinAngle;
            irr::f32 relZCorner2 = minCellRange*cosMaxAngle;
            irr::f32 relZCorner3 = maxCellRange*cosMinAngle;
            irr::f32 relZCorner4 = maxCellRange*cosMaxAngle;

            //get adjustment of height for earth's curvature
            irr::f32 dropWithCurvature = (localRange * localRange) * invTwoEarthRad;

            //Calculate noise
            irr::f32 localNoise = radarNoise(radarNoiseLevel,radarSeaClutter,radarRainClutter,weather,localRange,currentScanAngle,0,scanSlope,rain); //FIXME: Needs wind direction

            //Scan pre-filtered contacts for this beam
            for (std::size_t activeIdx = 0; activeIdx < activeContacts.size(); ++activeIdx) {
                const std::size_t thisContact = activeContacts[activeIdx];
                const RadarData& contact = radarData[thisContact];
                
                // Extra check for SART contacts
                if (contact.SART &&
                    (contact.SARTtimeStamp > 0) &&
                    (absoluteTime - contact.SARTtimeStamp <= maxTimeForSARTDetected)) 
                {
                    // Relative angle in range -180 to 180 degrees
                    irr::f32 relativeSARTAngle = currentScanAngle - contact.angle;
                    if (relativeSARTAngle > 180) {
                        relativeSARTAngle -= 360;
                    }
                    if (relativeSARTAngle < -180) {
                        relativeSARTAngle += 360;
                    }

                    scanArray[currentScanLine][currentStep] += getSARTStrength(radarFactorSART, contact.range, localRange, relativeSARTAngle);
                }

                irr::f32 contactHeightAboveLine = (contact.height - radarScannerHeight - dropWithCurvature) - scanSlope*localRange;
                if (contactHeightAboveLine > 0) {
                    // Quick range reject before running ellipse trig checks
                    const irr::f32 maxDim = std::fmax(contact.width, contact.length);
                    if (contact.maxRange + maxDim < minCellRange && contact.range + maxDim < minCellRange) {
                        continue;
                    }
                    if (contact.minRange - maxDim > maxCellRange && contact.range - maxDim > maxCellRange) {
                        continue;
                    }

                    //Contact would be visible if in this cell. Check if it is
                    
                    //Ellipse based check - check if any corner point of the cell is within the contact ellipse. If so, then it's definitely visible. If not, fall back to old checks
                    bool contactEllipseFound = false;
                    
                    if (isPointInEllipse(relX, relZ, contact.relX, contact.relZ, contact.width, contact.length, contact.heading)) {
                        contactEllipseFound = true;
                    } else if (isPointInEllipse(relXCorner1, relZCorner1, contact.relX, contact.relZ, contact.width, contact.length, contact.heading)) {
                        contactEllipseFound = true;
                    } else if (isPointInEllipse(relXCorner2, relZCorner2, contact.relX, contact.relZ, contact.width, contact.length, contact.heading)) {
                        contactEllipseFound = true;
                    } else if (isPointInEllipse(relXCorner3, relZCorner3, contact.relX, contact.relZ, contact.width, contact.length, contact.heading)) {
                        contactEllipseFound = true;
                    } else if (isPointInEllipse(relXCorner4, relZCorner4, contact.relX, contact.relZ, contact.width, contact.length, contact.heading)) {
                        contactEllipseFound = true;
                    }
                    

                    //Start of B3D code
                    //Check if centre of target within the cell. If not then check if Either min range or max range of contact is within the cell, or min and max span the cell
                    if (contactEllipseFound 
                            || (radarData.at(thisContact).range >= minCellRange && radarData.at(thisContact).range <= maxCellRange) 
                            || (radarData.at(thisContact).minRange >= minCellRange && radarData.at(thisContact).minRange <= maxCellRange)
                            || (radarData.at(thisContact).maxRange >= minCellRange && radarData.at(thisContact).maxRange <= maxCellRange) 
                            || (radarData.at(thisContact).minRange < minCellRange && radarData.at(thisContact).maxRange > maxCellRange)) {

                        //Check if centre of target within the cell. If not then check if either min angle or max angle of contact is within the cell, or min and max span the cell
                        if (contactEllipseFound 
                            || (Angles::isAngleBetween(radarData.at(thisContact).angle,minCellAngle,maxCellAngle)) 
                            || (Angles::isAngleBetween(radarData.at(thisContact).minAngle,minCellAngle,maxCellAngle))
                            || (Angles::isAngleBetween(radarData.at(thisContact).maxAngle,minCellAngle,maxCellAngle))
                            || (Angles::normaliseAngle(radarData.at(thisContact).minAngle-minCellAngle) > 270 && Angles::normaliseAngle(radarData.at(thisContact).maxAngle-maxCellAngle) < 90)) {

                            irr::f32 rangeAtCellMin = rangeAtAngle(minCellAngle,radarData.at(thisContact).relX,radarData.at(thisContact).relZ,radarData.at(thisContact).heading);
                            irr::f32 rangeAtCellMax = rangeAtAngle(maxCellAngle,radarData.at(thisContact).relX,radarData.at(thisContact).relZ,radarData.at(thisContact).heading);

                            //check if the contact intersects this exact cell, if its extremes overlap it
                            //Also check if the target centre is in the cell, or the extended target spans the cell (ie RangeAtCellMin less than minCellRange and rangeAtCellMax greater than maxCellRange and vice versa)
                            if (contactEllipseFound 
                                    || (((radarData.at(thisContact).range >= minCellRange && radarData.at(thisContact).range <= maxCellRange) 
                                            && (Angles::isAngleBetween(radarData.at(thisContact).angle,minCellAngle,maxCellAngle)))
                                        || (rangeAtCellMin >= minCellRange && rangeAtCellMin <= maxCellRange)
                                        || (rangeAtCellMax >= minCellRange && rangeAtCellMax <= maxCellRange)
                                        || (rangeAtCellMin < minCellRange && rangeAtCellMax > maxCellRange)
                                        || (rangeAtCellMax < minCellRange && rangeAtCellMin > maxCellRange))) {

                                irr::f32 radarEchoStrength = radarFactorVessel * std::pow(M_IN_NM/localRange,4) * radarData.at(thisContact).rcs;
                                scanArray[currentScanLine][currentStep] += radarEchoStrength;

                                if (radarData.at(thisContact).racon != "") {
                                    if (std::fmod(scenarioTime + radarData.at(thisContact).raconOffsetTime, 60.0f) <= radarData.at(thisContact).raconOnTime) {
                                        irr::f32 raconEchoStrength = radarFactorRACON * std::pow(M_IN_NM / localRange, 2); //RACON / SART goes with inverse square law as we are receiving the direct signal, not echo
                                        addRaconString(raconEchoStrength, cellLength, localRange, radarData.at(thisContact).racon);
                                    }
                                }

                                // If SART on, and contact is detectable in noise
                                if (radarData.at(thisContact).SART) {
                                    if (radarEchoStrength*2 > localNoise) { 
                                        // Check contact type before casting!
                                        if (radarData.at(thisContact).contactType == otherShipContact) {
                                            OtherShip* shipContact = static_cast<OtherShip*>(radarData.at(thisContact).contact);
                                            shipContact->setSARTtimeStamp(absoluteTime);
                                        }
                                    }
                                }

                                //Start ARPA section
                                // ARPA mode - 0: Off/Manual, 1: MARPA, 2: ARPA
                                if (arpaMode > 0 && radarEchoStrength*2 > localNoise) {
                                    //Contact is detectable in noise

                                    //Iterate through arpaContacts array, checking if this contact is in the list (by checking the if the 'contact' pointer is to the same underlying ship/buoy)
                                    int existingArpaContact=-1;
                                    for (unsigned int j = 0; j<arpaContacts.size(); j++) {
                                        if (arpaContacts.at(j).contact == radarData.at(thisContact).contact) {
                                            existingArpaContact = j;
                                        }
                                    }
                                    //If it doesn't exist, add it, and make existingArpaContact point to it
                                    if (existingArpaContact<0) {
                                        ARPAContact newContact;
                                        newContact.contact = radarData.at(thisContact).contact;
                                        newContact.contactType=CONTACT_NORMAL;
                                        //newContact.displayID = 0; //Initially not displayed
                                        newContact.totalXMovementEst = 0;
                                        newContact.totalZMovementEst = 0;

                                        //Zeros for estimated state
                                        newContact.estimate.displayID = 0;
                                        newContact.estimate.stationary = true;
                                        newContact.estimate.lost = false;
                                        newContact.estimate.absVectorX = 0;
                                        newContact.estimate.absVectorZ = 0;
                                        newContact.estimate.absHeading = 0;
                                        newContact.estimate.bearing = 0;
                                        newContact.estimate.range = 0;
                                        newContact.estimate.speed = 0;
                                        newContact.estimate.contactType = newContact.contactType; //Redundant here, but useful to pass to the GUI later

                                        arpaContacts.push_back(newContact);
                                        existingArpaContact = arpaContacts.size()-1;
                                        //std::cout << "Adding contact " << existingArpaContact << std::endl;
                                    }
                                    //Add this scan (if not already scanned in the last X seconds
                                    size_t scansSize = arpaContacts.at(existingArpaContact).scans.size();
                                    if (scansSize==0 || absoluteTime > SECONDS_BETWEEN_SCANS + arpaContacts.at(existingArpaContact).scans.at(scansSize-1).timeStamp) {
                                        ARPAScan newScan;
                                        newScan.timeStamp = absoluteTime;

                                        //Add noise/uncertainty
                                        irr::f32 angleUncertainty = scanAngleStep/2.0 * (2.0*(irr::f32)rand()/RAND_MAX - 1);
                                        irr::f32 rangeUncertainty = rangeSensitivity * (2.0*(irr::f32)rand()/RAND_MAX - 1)/M_IN_NM;

                                        newScan.bearingDeg = angleUncertainty + radarData.at(thisContact).angle;
                                        newScan.rangeNm = rangeUncertainty + radarData.at(thisContact).range / M_IN_NM;

                                        newScan.x = absolutePosition.X + newScan.rangeNm*M_IN_NM * sin(newScan.bearingDeg*RAD_IN_DEG);
                                        newScan.z = absolutePosition.Z + newScan.rangeNm*M_IN_NM * cos(newScan.bearingDeg*RAD_IN_DEG);;
                                        //newScan.estimatedRCS = 100;//Todo: Implement

                                        //Keep track of estimated total movement if in full ARPA
                                        // 0: Off/Manual, 1: MARPA, 2: ARPA
                                        if (scansSize > 0 && arpaMode == 2) {
                                            arpaContacts.at(existingArpaContact).totalXMovementEst += arpaContacts.at(existingArpaContact).scans.at(scansSize-1).x - newScan.x;
                                            arpaContacts.at(existingArpaContact).totalZMovementEst += arpaContacts.at(existingArpaContact).scans.at(scansSize-1).z - newScan.z;
                                        } else {
                                            arpaContacts.at(existingArpaContact).totalXMovementEst = 0;
                                            arpaContacts.at(existingArpaContact).totalZMovementEst = 0;
                                        }

                                        if (arpaContacts.at(existingArpaContact).estimate.stationary) {
                                            // If stationary, don't keep previous scans (we are about to add the most recent)
                                            arpaContacts.at(existingArpaContact).scans.clear();
                                        }
                                            
                                        arpaContacts.at(existingArpaContact).scans.push_back(newScan);
                                        // Limit scan history so memory does not grow unboundedly (updateArpaEstimate looks back at most 60 scans)
                                        const std::size_t MAX_ARPA_SCANS = 120;
                                        if (arpaContacts.at(existingArpaContact).scans.size() > MAX_ARPA_SCANS) {
                                            arpaContacts.at(existingArpaContact).scans.erase(arpaContacts.at(existingArpaContact).scans.begin());
                                        }
                                        //std::cout << "ARPA update on " << existingArpaContact << std::endl;

                                    }


                                } //End ARPA Section
                                //Todo: Also check for contacts beyond the current scan range.

                                /*
                                ;check how visible against noise/clutter. If visible, record as detected for ARPA tracking
                                If radarEchoStrength#*2 > radarNoiseValueNoBlock(radarNoiseLevel#, radarSeaClutter#, radarRainClutter#, weather#, AllRadarTargets(i)\range, rainIntensity)

                                    ;DebugLog "Contact:"
                                    ;DebugLog Str(radarNoiseValueNoBlock(radarNoiseLevel#, radarSeaClutter#, radarRainClutter#, weather#, AllRadarTargets(i)\range, rainIntensity))
                                    ;DebugLog radarEchoStrength#*2

                                    contactLastDetected(i) = absolute_time
                                EndIf

                                RadarIntensity#(Int(radarBrg#),RadarCurrentStep) = RadarIntensity#(Int(radarBrg#),RadarCurrentStep) + radarEchoStrength# ;add target reflection to array

                                ;RACON code
                                ;make an echo line behind the contact
                                If AllRadarTargets(i)\racon <> ""

                                    If Float(time#+AllRadarTargets(i)\raconOffsetTime) Mod 60 <= RaconOnTime# ;Show for RaconOnTime# seconds per minute

                                        Local raconEchoStrength# = radarFactorRACON * (1852/radarRange#)^2;RACON/SART goes with inverse square law as we are receiving the direct signal, not echo

                                        ;set start point for racon echo (global variable)
                                        raconCurrentStep = RadarCurrentStep

                                        addRaconString(raconEchoStrength, radarBrg#, 750, radarStep#, AllRadarTargets(i)\racon$)

                                    EndIf

                                EndIf
                                */
                                //if a target entirely covers the angle of a cell, then use its blocking height and increase radarHeight, so it blocks reflections from behind
                                if ( Angles::normaliseAngle(radarData.at(thisContact).minAngle-minCellAngle) > 270 && Angles::normaliseAngle(radarData.at(thisContact).maxAngle-maxCellAngle) < 90) {
                                    //reset scanSlope to new value if the solid height is higher
                                    scanSlope = std::max(scanSlope,(radarData.at(thisContact).solidHeight-radarScannerHeight-dropWithCurvature)/localRange);

                                }
                            }


                        }
                    }
                    //End of B3D code
                }
            }

            //Add land scan
            irr::f32 terrainHeightAboveSea = terrain.getHeight(localX,localZ) - tideHeight;
            irr::f32 radarHeight = terrainHeightAboveSea - dropWithCurvature - radarScannerHeight;
            irr::f32 localSlope = radarHeight/localRange;
            irr::f32 heightAboveLine = radarHeight - scanSlope*localRange; //Find height above previous maximum scan slope

            if (heightAboveLine>0 && terrainHeightAboveSea>0) {
                irr::f32 radarLocalGradient = heightAboveLine/cellLength;
                scanSlope = localSlope; //Highest so far on scan
                irr::f32 rangeNm = localRange / M_IN_NM;
                scanArray[currentScanLine][currentStep] += radarFactorLand*std::atan(radarLocalGradient)*(2/PI)/(rangeNm*rangeNm*rangeNm); //make a reflection off a plane wall at 1nm have a magnitude of 1*radarFactorLand
            }

            //Add radar noise
            scanArray[currentScanLine][currentStep] += localNoise;

            //Do amplification: scanArrayAmplified between 0 and 1 will set displayed intensity, values above 1 will be limited at max intensity

            //Calculate from parameters
            //localRange is range in metres
            irr::f32 radarSTCGain;
            if(maxSTCdistance>0) {
                irr::f32 ratio = localRange / maxSTCdistance;
                radarSTCGain = ratio * ratio * ratio;
                if (radarSTCGain > 1) {radarSTCGain=1;} //Gain should never be increased (above 1.0)
            } else {
                radarSTCGain = 1;
            }

            //calculate high pass filter
            irr::f32 intensityGradient = scanArray[currentScanLine][currentStep] - scanArray[currentScanLine][currentStep-1];
            if (intensityGradient<0) {intensityGradient=0;}

            irr::f32 filteredSignal = intensityGradient*rainFilter + scanArray[currentScanLine][currentStep]*oneMinusRainFilter;
            irr::f32 radarLocalGain = radarBaseGain * radarSTCGain;

            //take log (natural) of signal
            irr::f32 logSignal = log(filteredSignal*radarLocalGain);
            scanArrayAmplified[currentScanLine][currentStep] = std::max(0.0f,logSignal);

            //Generate a filtered version, based on the angles around. Lag behind by (for example) 3 steps, so we can filter on what's ahead, as well as what's behind
            irr::s32 filterAngle = (irr::s32)currentScanLine - 3;
                while(filterAngle < 0) {filterAngle+=angularResolution;}
                while(filterAngle >= angularResolution) {filterAngle-=angularResolution;}
            irr::s32 filterAngle_1 = filterAngle - 3;
                while(filterAngle_1 < 0) {filterAngle_1+=angularResolution;}
                while(filterAngle_1 >= angularResolution) {filterAngle_1-=angularResolution;}
            irr::s32 filterAngle_2 = filterAngle - 2;
                while(filterAngle_2 < 0) {filterAngle_2+=angularResolution;}
                while(filterAngle_2 >= angularResolution) {filterAngle_2-=angularResolution;}
            irr::s32 filterAngle_3 = filterAngle - 1;
                while(filterAngle_3 < 0) {filterAngle_3+=angularResolution;}
                while(filterAngle_3 >= angularResolution) {filterAngle_3-=angularResolution;}
            irr::s32 filterAngle_4 = filterAngle;
                while(filterAngle_4 < 0) {filterAngle_4+=angularResolution;}
                while(filterAngle_4 >= angularResolution) {filterAngle_4-=angularResolution;}
            irr::s32 filterAngle_5 = filterAngle + 1;
                while(filterAngle_5 < 0) {filterAngle_5+=angularResolution;}
                while(filterAngle_5 >= angularResolution) {filterAngle_5-=angularResolution;}
            irr::s32 filterAngle_6 = filterAngle + 2;
                while(filterAngle_6 < 0) {filterAngle_6+=angularResolution;}
                while(filterAngle_6 >= angularResolution) {filterAngle_6-=angularResolution;}
            irr::s32 filterAngle_7 = filterAngle + 3;
                while(filterAngle_7 < 0) {filterAngle_7+=angularResolution;}
                while(filterAngle_7 >= angularResolution) {filterAngle_7-=angularResolution;}
            if (currentStep < rangeResolution * 0.1) {
                scanArrayToPlot[filterAngle][currentStep] = std::max({
                    scanArrayAmplified[filterAngle_1][currentStep],
                    scanArrayAmplified[filterAngle_2][currentStep],
                    scanArrayAmplified[filterAngle_3][currentStep],
                    scanArrayAmplified[filterAngle_4][currentStep],
                    scanArrayAmplified[filterAngle_5][currentStep],
                    scanArrayAmplified[filterAngle_6][currentStep],
                    scanArrayAmplified[filterAngle_7][currentStep]
                });

            } else if (currentStep < rangeResolution * 0.2) {
                scanArrayToPlot[filterAngle][currentStep] = std::max({
                    scanArrayAmplified[filterAngle_2][currentStep],
                    scanArrayAmplified[filterAngle_3][currentStep],
                    scanArrayAmplified[filterAngle_4][currentStep],
                    scanArrayAmplified[filterAngle_5][currentStep],
                    scanArrayAmplified[filterAngle_6][currentStep]
                });
            } else if (currentStep < rangeResolution * 0.3) {
                scanArrayToPlot[filterAngle][currentStep] = std::max({
                    scanArrayAmplified[filterAngle_3][currentStep],
                    scanArrayAmplified[filterAngle_4][currentStep],
                    scanArrayAmplified[filterAngle_5][currentStep],
                });
            } else {
                scanArrayToPlot[filterAngle][currentStep] = scanArrayAmplified[filterAngle_4][currentStep];
            }
            toReplot[filterAngle] = true;

            //Clamp between 0 and 1
            if (scanArrayToPlot[filterAngle][currentStep] < 0) {
                scanArrayToPlot[filterAngle][currentStep] = 0;
            }
            if (scanArrayToPlot[filterAngle][currentStep] > 1) {
                scanArrayToPlot[filterAngle][currentStep] = 1;
            }

        } //End of for loop scanning out



        //Increment scan line for next time
        currentScanLine++;
        if (currentScanLine >= angularResolution) {
            currentScanLine = 0;
        }
    } //End of repeatable scan section



}

void RadarCalculation::addRaconString(irr::f32 raconEchoStrength, irr::f32 cellLength, irr::f32 contactRange, std::string raconCode) 
{
    const irr::f32 racon_pulse_length = 750; // 'Short' racon pulse length in metres

    irr::f32 raconEchoStart = contactRange + racon_pulse_length/4; // Start 1/4th of a pulse beyond the target
    
    int stringLength = raconCode.length();
    for (int i = 0; i < stringLength; i++) {
        switch (raconCode[i]) {
        case 'A':
        case 'a':
            addRaconReturn(raconEchoStrength, cellLength, racon_pulse_length * 1, racon_pulse_length * 1, raconEchoStart); // Short
            addRaconReturn(raconEchoStrength, cellLength, racon_pulse_length * 3, racon_pulse_length * 1, raconEchoStart); // Long
            break;
        case 'B':
        case 'b':
            addRaconReturn(raconEchoStrength, cellLength, racon_pulse_length * 3, racon_pulse_length * 1, raconEchoStart); // Long
            addRaconReturn(raconEchoStrength, cellLength, racon_pulse_length * 1, racon_pulse_length * 1, raconEchoStart); // Short
            addRaconReturn(raconEchoStrength, cellLength, racon_pulse_length * 1, racon_pulse_length * 1, raconEchoStart); // Short
            addRaconReturn(raconEchoStrength, cellLength, racon_pulse_length * 1, racon_pulse_length * 1, raconEchoStart); // Short
            break;
        case 'C':
        case 'c':
            addRaconReturn(raconEchoStrength, cellLength, racon_pulse_length * 3, racon_pulse_length * 1, raconEchoStart); // Long
            addRaconReturn(raconEchoStrength, cellLength, racon_pulse_length * 1, racon_pulse_length * 1, raconEchoStart); // Short
            addRaconReturn(raconEchoStrength, cellLength, racon_pulse_length * 3, racon_pulse_length * 1, raconEchoStart); // Long
            addRaconReturn(raconEchoStrength, cellLength, racon_pulse_length * 1, racon_pulse_length * 1, raconEchoStart); // Short
            break;
        case 'D':
        case 'd':
            addRaconReturn(raconEchoStrength, cellLength, racon_pulse_length * 3, racon_pulse_length * 1, raconEchoStart); // Long
            addRaconReturn(raconEchoStrength, cellLength, racon_pulse_length * 1, racon_pulse_length * 1, raconEchoStart); // Short
            addRaconReturn(raconEchoStrength, cellLength, racon_pulse_length * 1, racon_pulse_length * 1, raconEchoStart); // Short
            break;
        case 'E':
        case 'e':
            addRaconReturn(raconEchoStrength, cellLength, racon_pulse_length * 1, racon_pulse_length * 1, raconEchoStart); // Short
            break;
        case 'F':
        case 'f':
            addRaconReturn(raconEchoStrength, cellLength, racon_pulse_length * 1, racon_pulse_length * 1, raconEchoStart); // Short
            addRaconReturn(raconEchoStrength, cellLength, racon_pulse_length * 1, racon_pulse_length * 1, raconEchoStart); // Short
            addRaconReturn(raconEchoStrength, cellLength, racon_pulse_length * 3, racon_pulse_length * 1, raconEchoStart); // Long
            addRaconReturn(raconEchoStrength, cellLength, racon_pulse_length * 1, racon_pulse_length * 1, raconEchoStart); // Short
            break;
        case 'G':
        case 'g':
            addRaconReturn(raconEchoStrength, cellLength, racon_pulse_length * 3, racon_pulse_length * 1, raconEchoStart); // Long
            addRaconReturn(raconEchoStrength, cellLength, racon_pulse_length * 3, racon_pulse_length * 1, raconEchoStart); // Long
            addRaconReturn(raconEchoStrength, cellLength, racon_pulse_length * 1, racon_pulse_length * 1, raconEchoStart); // Short
            break;
        case 'H':
        case 'h':
            addRaconReturn(raconEchoStrength, cellLength, racon_pulse_length * 1, racon_pulse_length * 1, raconEchoStart); // Short
            addRaconReturn(raconEchoStrength, cellLength, racon_pulse_length * 1, racon_pulse_length * 1, raconEchoStart); // Short
            addRaconReturn(raconEchoStrength, cellLength, racon_pulse_length * 1, racon_pulse_length * 1, raconEchoStart); // Short
            addRaconReturn(raconEchoStrength, cellLength, racon_pulse_length * 1, racon_pulse_length * 1, raconEchoStart); // Short
            break;
        case 'I':
        case 'i':
            addRaconReturn(raconEchoStrength, cellLength, racon_pulse_length * 1, racon_pulse_length * 1, raconEchoStart); // Short
            addRaconReturn(raconEchoStrength, cellLength, racon_pulse_length * 1, racon_pulse_length * 1, raconEchoStart); // Short
            break;
        case 'J':
        case 'j':
            addRaconReturn(raconEchoStrength, cellLength, racon_pulse_length * 1, racon_pulse_length * 1, raconEchoStart); // Short
            addRaconReturn(raconEchoStrength, cellLength, racon_pulse_length * 3, racon_pulse_length * 1, raconEchoStart); // Long
            addRaconReturn(raconEchoStrength, cellLength, racon_pulse_length * 3, racon_pulse_length * 1, raconEchoStart); // Long
            addRaconReturn(raconEchoStrength, cellLength, racon_pulse_length * 3, racon_pulse_length * 1, raconEchoStart); // Long
            break;
        case 'K':
        case 'k':
            addRaconReturn(raconEchoStrength, cellLength, racon_pulse_length * 3, racon_pulse_length * 1, raconEchoStart); // Long
            addRaconReturn(raconEchoStrength, cellLength, racon_pulse_length * 1, racon_pulse_length * 1, raconEchoStart); // Short
            addRaconReturn(raconEchoStrength, cellLength, racon_pulse_length * 3, racon_pulse_length * 1, raconEchoStart); // Long
            break;
        case 'L':
        case 'l':
            addRaconReturn(raconEchoStrength, cellLength, racon_pulse_length * 1, racon_pulse_length * 1, raconEchoStart); // Short
            addRaconReturn(raconEchoStrength, cellLength, racon_pulse_length * 3, racon_pulse_length * 1, raconEchoStart); // Long
            addRaconReturn(raconEchoStrength, cellLength, racon_pulse_length * 1, racon_pulse_length * 1, raconEchoStart); // Short
            addRaconReturn(raconEchoStrength, cellLength, racon_pulse_length * 1, racon_pulse_length * 1, raconEchoStart); // Short
            break;
        case 'M':
        case 'm':
            addRaconReturn(raconEchoStrength, cellLength, racon_pulse_length * 3, racon_pulse_length * 1, raconEchoStart); // Long
            addRaconReturn(raconEchoStrength, cellLength, racon_pulse_length * 3, racon_pulse_length * 1, raconEchoStart); // Long
            break;
        case 'N':
        case 'n':
            addRaconReturn(raconEchoStrength, cellLength, racon_pulse_length * 3, racon_pulse_length * 1, raconEchoStart); // Long
            addRaconReturn(raconEchoStrength, cellLength, racon_pulse_length * 1, racon_pulse_length * 1, raconEchoStart); // Short
            break;
        case 'O':
        case 'o':
            addRaconReturn(raconEchoStrength, cellLength, racon_pulse_length * 3, racon_pulse_length * 1, raconEchoStart); // Long
            addRaconReturn(raconEchoStrength, cellLength, racon_pulse_length * 3, racon_pulse_length * 1, raconEchoStart); // Long
            addRaconReturn(raconEchoStrength, cellLength, racon_pulse_length * 3, racon_pulse_length * 1, raconEchoStart); // Long
            break;
        case 'P':
        case 'p':
            addRaconReturn(raconEchoStrength, cellLength, racon_pulse_length * 1, racon_pulse_length * 1, raconEchoStart); // Short
            addRaconReturn(raconEchoStrength, cellLength, racon_pulse_length * 3, racon_pulse_length * 1, raconEchoStart); // Long
            addRaconReturn(raconEchoStrength, cellLength, racon_pulse_length * 3, racon_pulse_length * 1, raconEchoStart); // Long
            addRaconReturn(raconEchoStrength, cellLength, racon_pulse_length * 1, racon_pulse_length * 1, raconEchoStart); // Short
            break;
        case 'Q':
        case 'q':
            addRaconReturn(raconEchoStrength, cellLength, racon_pulse_length * 3, racon_pulse_length * 1, raconEchoStart); // Long
            addRaconReturn(raconEchoStrength, cellLength, racon_pulse_length * 3, racon_pulse_length * 1, raconEchoStart); // Long
            addRaconReturn(raconEchoStrength, cellLength, racon_pulse_length * 1, racon_pulse_length * 1, raconEchoStart); // Short
            addRaconReturn(raconEchoStrength, cellLength, racon_pulse_length * 3, racon_pulse_length * 1, raconEchoStart); // Long
            break;
        case 'R':
        case 'r':
            addRaconReturn(raconEchoStrength, cellLength, racon_pulse_length * 1, racon_pulse_length * 1, raconEchoStart); // Short
            addRaconReturn(raconEchoStrength, cellLength, racon_pulse_length * 3, racon_pulse_length * 1, raconEchoStart); // Long
            addRaconReturn(raconEchoStrength, cellLength, racon_pulse_length * 1, racon_pulse_length * 1, raconEchoStart); // Short
            break;
        case 'S':
        case 's':
            addRaconReturn(raconEchoStrength, cellLength, racon_pulse_length * 1, racon_pulse_length * 1, raconEchoStart); // Short
            addRaconReturn(raconEchoStrength, cellLength, racon_pulse_length * 1, racon_pulse_length * 1, raconEchoStart); // Short
            addRaconReturn(raconEchoStrength, cellLength, racon_pulse_length * 1, racon_pulse_length * 1, raconEchoStart); // Short
            break;
        case 'T':
        case 't':
            addRaconReturn(raconEchoStrength, cellLength, racon_pulse_length * 3, racon_pulse_length * 1, raconEchoStart); // Long
            break;
        case 'U':
        case 'u':
            addRaconReturn(raconEchoStrength, cellLength, racon_pulse_length * 1, racon_pulse_length * 1, raconEchoStart); // Short
            addRaconReturn(raconEchoStrength, cellLength, racon_pulse_length * 1, racon_pulse_length * 1, raconEchoStart); // Short
            addRaconReturn(raconEchoStrength, cellLength, racon_pulse_length * 3, racon_pulse_length * 1, raconEchoStart); // Long
            break;
        case 'V':
        case 'v':
            addRaconReturn(raconEchoStrength, cellLength, racon_pulse_length * 1, racon_pulse_length * 1, raconEchoStart); // Short
            addRaconReturn(raconEchoStrength, cellLength, racon_pulse_length * 1, racon_pulse_length * 1, raconEchoStart); // Short
            addRaconReturn(raconEchoStrength, cellLength, racon_pulse_length * 1, racon_pulse_length * 1, raconEchoStart); // Short
            addRaconReturn(raconEchoStrength, cellLength, racon_pulse_length * 3, racon_pulse_length * 1, raconEchoStart); // Long
            break;
        case 'W':
        case 'w':
            addRaconReturn(raconEchoStrength, cellLength, racon_pulse_length * 1, racon_pulse_length * 1, raconEchoStart); // Short
            addRaconReturn(raconEchoStrength, cellLength, racon_pulse_length * 3, racon_pulse_length * 1, raconEchoStart); // Long
            addRaconReturn(raconEchoStrength, cellLength, racon_pulse_length * 3, racon_pulse_length * 1, raconEchoStart); // Long
            break;
        case 'X':
        case 'x':
            addRaconReturn(raconEchoStrength, cellLength, racon_pulse_length * 3, racon_pulse_length * 1, raconEchoStart); // Long
            addRaconReturn(raconEchoStrength, cellLength, racon_pulse_length * 1, racon_pulse_length * 1, raconEchoStart); // Short
            addRaconReturn(raconEchoStrength, cellLength, racon_pulse_length * 1, racon_pulse_length * 1, raconEchoStart); // Short
            addRaconReturn(raconEchoStrength, cellLength, racon_pulse_length * 3, racon_pulse_length * 1, raconEchoStart); // Long
            break;
        case 'Y':
        case 'y':
            addRaconReturn(raconEchoStrength, cellLength, racon_pulse_length * 3, racon_pulse_length * 1, raconEchoStart); // Long
            addRaconReturn(raconEchoStrength, cellLength, racon_pulse_length * 1, racon_pulse_length * 1, raconEchoStart); // Short
            addRaconReturn(raconEchoStrength, cellLength, racon_pulse_length * 3, racon_pulse_length * 1, raconEchoStart); // Long
            addRaconReturn(raconEchoStrength, cellLength, racon_pulse_length * 3, racon_pulse_length * 1, raconEchoStart); // Long
            break;
        case 'Z':
        case 'z':
            addRaconReturn(raconEchoStrength, cellLength, racon_pulse_length * 3, racon_pulse_length * 1, raconEchoStart); // Long
            addRaconReturn(raconEchoStrength, cellLength, racon_pulse_length * 3, racon_pulse_length * 1, raconEchoStart); // Long
            addRaconReturn(raconEchoStrength, cellLength, racon_pulse_length * 1, racon_pulse_length * 1, raconEchoStart); // Short
            addRaconReturn(raconEchoStrength, cellLength, racon_pulse_length * 1, racon_pulse_length * 1, raconEchoStart); // Short
            break;
        default:
            break;
        }

        // Add space after each character
        raconEchoStart = raconEchoStart + 3 * racon_pulse_length;

    }    

}

void RadarCalculation::addRaconReturn(irr::f32 raconEchoStrength, irr::f32 cellLength, irr::f32 raconEchoLength, irr::f32 raconSpaceLength, irr::f32& raconEchoStart)
{
    irr::f32 raconEchoEnd = raconEchoStart + raconEchoLength;

    // As with other radar scans, start sweep at 1 (0 reserved so we can do rain clutter 'graient' calculation)
    for (irr::u32 raconStep = 1; raconStep < rangeResolution; raconStep++) {

        if ((raconStep * cellLength >= raconEchoStart) && (raconStep * cellLength <= raconEchoEnd)) {
            scanArray[currentScanLine][raconStep] += raconEchoStrength;
        }
    }

    // Update raconEchoStart for the next character
    raconEchoStart = raconEchoEnd + raconSpaceLength;
}

irr::f32 RadarCalculation::getSARTStrength(irr::f32 radarFactorSART, irr::f32 sartRange, irr::f32 localRange, irr::f32 relativeSARTAngle) const
{
    return RadarGeometry::sartStrength(radarFactorSART, sartRange, localRange, relativeSARTAngle, M_IN_NM);
}

void RadarCalculation::addManualPoint(bool newContact, irr::core::vector3d<int64_t> offsetPosition, const OwnShip& ownShip, uint64_t absoluteTime)
{
    // Assumes that CursorRangeNm and CursorBrg reflect the current cursor point
    
    int existingArpaContact=-1;
    
    if (newContact) {
        ARPAContact newContact;
        newContact.contact = 0; // This is a pointer used for ARPA types, not relevant for manual
        newContact.contactType=CONTACT_MANUAL;
        //newContact.displayID = 0; //Initially not displayed
        newContact.totalXMovementEst = 0; // These are also not used for manual
        newContact.totalZMovementEst = 0; // These are also not used for manual

        //Zeros for estimated state
        newContact.estimate.displayID = 0;
        newContact.estimate.stationary = true;
        newContact.estimate.lost = false;
        newContact.estimate.absVectorX = 0;
        newContact.estimate.absVectorZ = 0;
        newContact.estimate.absHeading = 0;
        newContact.estimate.bearing = 0;
        newContact.estimate.range = 0;
        newContact.estimate.speed = 0;
        newContact.estimate.contactType = newContact.contactType; //Redundant here, but useful to pass to the GUI later

        arpaContacts.push_back(newContact);
        existingArpaContact = arpaContacts.size()-1;

        //std::cout << "Created new contact, existingArpaContact now = " << existingArpaContact << std::endl;
    } else {
        // Update existing selected manual Contact:

        // Find if a manual contact is selected
        int selectedID = getARPAContactIDFromTrackIndex(arpaListSelection);
        if (selectedID >= 0 && static_cast<size_t>(selectedID) < arpaContacts.size() &&
            arpaContacts[selectedID].contactType == CONTACT_MANUAL) {
            existingArpaContact = selectedID;
        }
        if (existingArpaContact < 0) {
            // No contact found, don't do anything
            return;
        }
    }

    // Set up
    irr::core::vector3df position = ownShip.getPosition();
    // Get absolute position relative to SW corner of world model
    irr::core::vector3d<int64_t> absolutePosition = offsetPosition;
    absolutePosition.X += position.X;
    absolutePosition.Y += position.Y;
    absolutePosition.Z += position.Z;

    //Add this 'scan' (Actually a MARPA Update) 
    ARPAScan newScan;
    newScan.timeStamp = absoluteTime;

    //Don't add noise/uncertainty
    newScan.bearingDeg = CursorBrg;
    newScan.rangeNm = CursorRangeNm;

    newScan.x = absolutePosition.X + newScan.rangeNm*M_IN_NM * sin(newScan.bearingDeg*RAD_IN_DEG);
    newScan.z = absolutePosition.Z + newScan.rangeNm*M_IN_NM * cos(newScan.bearingDeg*RAD_IN_DEG);;
    //newScan.estimatedRCS = 100;//Todo: Implement

    //Don't need to keep track of totalXMovementEst and totalZMovementEst for manual
    
    arpaContacts.at(existingArpaContact).scans.push_back(newScan);
    //Todo: should we limit the size of this, so it doesn't continue accumulating?
}

void RadarCalculation::clearManualPoints()
{
    int existingArpaContact=-1;
    int selectedID = getARPAContactIDFromTrackIndex(arpaListSelection);
    if (selectedID >= 0 && static_cast<size_t>(selectedID) < arpaContacts.size() &&
        arpaContacts[selectedID].contactType == CONTACT_MANUAL) {
        existingArpaContact = selectedID;
    }

    if (existingArpaContact >= 0) {
        // Found the contact, remove all scans. Estimate will be regenerated later.
        arpaContacts.at(existingArpaContact).scans.clear();
    }

}

void RadarCalculation::clearTargetFromCursor()
{
    // Assumes that CursorRangeNm and CursorBrg reflect the current cursor point
    
    irr::f32 cursorRelX = CursorRangeNm*M_IN_NM * sin(CursorBrg*RAD_IN_DEG);
    irr::f32 cursorRelZ = CursorRangeNm*M_IN_NM * cos(CursorBrg*RAD_IN_DEG);
    
    // Iterate through ARPA contacts and find closest. 
    // If none within 1/10th of radar range, don't do anything
    irr::f32 closestDistance = getRangeNm()*M_IN_NM / 10.0;
    int closeContact = -1;
    for (std::size_t i = 0; i < arpaContacts.size(); i++) {
        // Only check if tracked (i.e. if not marked as 'stationary')
        if (arpaContacts.at(i).estimate.stationary == false) {
            irr::f32 targetRangeNm = arpaContacts.at(i).estimate.range;
            irr::f32 targetBrgDeg = arpaContacts.at(i).estimate.bearing;
            if (!arpaContacts.at(i).scans.empty() && targetRangeNm <= 0.0f) {
                targetRangeNm = arpaContacts.at(i).scans.back().rangeNm;
                targetBrgDeg = arpaContacts.at(i).scans.back().bearingDeg;
            }
            irr::f32 targetRelX = targetRangeNm*M_IN_NM * sin(targetBrgDeg*RAD_IN_DEG);
            irr::f32 targetRelZ = targetRangeNm*M_IN_NM * cos(targetBrgDeg*RAD_IN_DEG);

            irr::f32 targetRelXDiff = targetRelX - cursorRelX;
            irr::f32 targetRelZDiff = targetRelZ - cursorRelZ;
            irr::f32 targetRelDistance = std::sqrt(targetRelXDiff*targetRelXDiff + targetRelZDiff*targetRelZDiff);
            if (targetRelDistance < closestDistance) {
                closeContact = static_cast<int>(i);
                closestDistance = targetRelDistance;    
            }
        }
    }

    if (closeContact >= 0 && static_cast<std::size_t>(closeContact) < arpaContacts.size()) {
        ARPAContact& target = arpaContacts.at(closeContact);
        // Keep the underlying contact pointer for CONTACT_NORMAL so re-scanning does not create duplicates
        // and the target can be re-acquired with MARPA later.
        target.estimate.stationary = true;
        target.estimate.lost = false;
        target.estimate.speed = 0.0f;
        target.estimate.displayID = 0;
        target.totalXMovementEst = 0.0f;
        target.totalZMovementEst = 0.0f;
        if (target.scans.size() > 1) {
            ARPAScan latest = target.scans.back();
            target.scans.clear();
            target.scans.push_back(latest);
        }

        // Remove from arpaTracks and re-number remaining displayIDs
        for (std::size_t t = 0; t < arpaTracks.size(); ) {
            if (arpaTracks[t] == closeContact) {
                arpaTracks.erase(arpaTracks.begin() + t);
            } else {
                const int otherID = arpaTracks[t];
                if (otherID >= 0 && static_cast<std::size_t>(otherID) < arpaContacts.size()) {
                    arpaContacts[otherID].estimate.displayID = static_cast<irr::u32>(t + 1);
                }
                ++t;
            }
        }
    }

}

void RadarCalculation::trackTargetFromCursor()
{
    // Assumes that CursorRangeNm and CursorBrg reflect the current cursor point
    
    irr::f32 cursorRelX = CursorRangeNm*M_IN_NM * sin(CursorBrg*RAD_IN_DEG);
    irr::f32 cursorRelZ = CursorRangeNm*M_IN_NM * cos(CursorBrg*RAD_IN_DEG);
    
    // Iterate through ARPA contacts and find closest. 
    // If none within 1/10th of radar range, don't do anything
    irr::f32 closestDistance = getRangeNm()*M_IN_NM / 10.0;
    int closeContact = -1;
    for (std::size_t i = 0; i < arpaContacts.size(); i++) {
        // Only check if not already tracked (i.e. if marked as 'stationary') and has at least one scan
        if (arpaContacts.at(i).estimate.stationary == true && !arpaContacts.at(i).scans.empty()) {
            // Use the latest scan position because stationary MARPA contacts may not have an updated estimate yet
            const ARPAScan& latestScan = arpaContacts.at(i).scans.back();
            irr::f32 targetRelX = latestScan.rangeNm*M_IN_NM * sin(latestScan.bearingDeg*RAD_IN_DEG);
            irr::f32 targetRelZ = latestScan.rangeNm*M_IN_NM * cos(latestScan.bearingDeg*RAD_IN_DEG);

            irr::f32 targetRelXDiff = targetRelX - cursorRelX;
            irr::f32 targetRelZDiff = targetRelZ - cursorRelZ;
            irr::f32 targetRelDistance = std::sqrt(targetRelXDiff*targetRelXDiff + targetRelZDiff*targetRelZDiff);
            if (targetRelDistance < closestDistance) {
                closeContact = static_cast<int>(i);
                closestDistance = targetRelDistance;    
            }
        }
    }

    if (closeContact >= 0 && static_cast<std::size_t>(closeContact) < arpaContacts.size()) {
        ARPAContact& target = arpaContacts.at(closeContact);
        target.estimate.stationary = false;
        target.estimate.lost = false;
        target.totalXMovementEst = 0.0f;
        target.totalZMovementEst = 0.0f;
        if (target.estimate.displayID > 0) {
            setArpaListSelection(static_cast<irr::s32>(target.estimate.displayID) - 1);
        }
    }

}

void RadarCalculation::updateARPA(irr::core::vector3d<int64_t> offsetPosition, const OwnShip& ownShip, uint64_t absoluteTime)
{

    //IPROF_FUNC;
    //Own ship absolute position
    irr::core::vector3df position = ownShip.getPosition();
    //Get absolute position relative to SW corner of world model
    irr::core::vector3d<int64_t> absolutePosition = offsetPosition;
    absolutePosition.X += position.X;
    absolutePosition.Y += position.Y;
    absolutePosition.Z += position.Z;

    //Based on scans data in arpaContacts, estimate current speed, heading and position
    for (unsigned int i = 0; i<arpaContacts.size(); i++) {
        updateArpaEstimate(arpaContacts.at(i), i, ownShip, absolutePosition, absoluteTime); //This will update the estimate etc.
    } //For loop through arpa contacts
}

void RadarCalculation::updateArpaEstimate(ARPAContact& thisArpaContact, int contactID, const OwnShip& ownShip, irr::core::vector3d<int64_t> absolutePosition, uint64_t absoluteTime) 
{
    if (arpaMode < 1 && thisArpaContact.contactType == CONTACT_NORMAL) {
        //Set all contacts to zero (untracked) if normal type if ARPA is off
        thisArpaContact.estimate.displayID = 0;
        thisArpaContact.estimate.stationary = true;
        thisArpaContact.estimate.lost = false;
        thisArpaContact.estimate.absVectorX = 0;
        thisArpaContact.estimate.absVectorZ = 0;
        thisArpaContact.estimate.absHeading = 0;
        thisArpaContact.estimate.bearing = 0;
        thisArpaContact.estimate.range = 0;
        thisArpaContact.estimate.speed = 0;
        thisArpaContact.estimate.contactType = CONTACT_NONE;
    } else {
        if (thisArpaContact.scans.size() == 0) {
            // Reset estimate if there are no scans at all
            //thisArpaContact.estimate.displayID = 0; // Don't reset display ID, so contact can be re-used
            thisArpaContact.estimate.stationary = true;
            thisArpaContact.estimate.lost = false;
            thisArpaContact.estimate.absVectorX = 0;
            thisArpaContact.estimate.absVectorZ = 0;
            thisArpaContact.estimate.absHeading = 0;
            thisArpaContact.estimate.bearing = 0;
            thisArpaContact.estimate.range = 0;
            thisArpaContact.estimate.speed = 0;
            thisArpaContact.estimate.cpa = 0;
            thisArpaContact.estimate.tcpa = 0;
            thisArpaContact.estimate.contactType = thisArpaContact.contactType;
        } else {
            // At least one scan

            //Record the contact type in the estimate
            thisArpaContact.estimate.contactType = thisArpaContact.contactType;
            
            //Check stationary contacts to see if they've got detectable motion: TODO: Make this better: Should weight based on current range?
            //TODO: Test this weighting
            if (thisArpaContact.estimate.stationary) {
                irr::f32 latestRangeNm =  thisArpaContact.scans.back().rangeNm;
                if (latestRangeNm < 1) {
                    latestRangeNm = 1;
                }
                irr::f32 weightedMotionX = fabs(thisArpaContact.totalXMovementEst/latestRangeNm);
                irr::f32 weightedMotionZ = fabs(thisArpaContact.totalZMovementEst/latestRangeNm);
                if (thisArpaContact.estimate.contactType == CONTACT_MANUAL || 
                    (weightedMotionX >= 100 || 
                    weightedMotionZ >= 100) ) {
                    // Always show for manually acquired targets, or if movement has been detected
                    thisArpaContact.estimate.stationary = false;
                }
            }

            // Check if contact lost, if last scanned more than 60 seconds ago 
            // (exception for manual, don't detect as lost)
            if ( absoluteTime - thisArpaContact.scans.back().timeStamp > 60 && 
                 thisArpaContact.estimate.contactType == CONTACT_NORMAL) {
                thisArpaContact.estimate.lost=true;
                //std::cout << "Contact " << i << " lost" << std::endl;
            } else {
                if (!thisArpaContact.estimate.stationary) {
                    //If ID is 0 (unassigned), set id and increment
                    if (thisArpaContact.estimate.displayID==0) {
                        arpaTracks.push_back(contactID);
                        thisArpaContact.estimate.displayID = getARPATracksSize(); // The display ID is the current size of the arpaTracks list.
                        // If a manual contact, make it the selected one
                        if (thisArpaContact.contactType == CONTACT_MANUAL) {
                            setArpaListSelection(thisArpaContact.estimate.displayID - 1); // Zero indexed list
                        } 
                    }
                }

                irr::s32 stepsBack = 60; //Default time for tracking (time = stepsBack * SECONDS_BETWEEN_SCANS)
                irr::s32 recentStepsBack = 10; //Shorter time for tracking (if motion has changed significantly)

                irr::s32 currentScanIndex = thisArpaContact.scans.size() - 1;
                irr::s32 referenceScanIndex = currentScanIndex - stepsBack;
                if (referenceScanIndex < 0) {
                    referenceScanIndex = 0;
                }

                ARPAScan currentScanData = thisArpaContact.scans.at(currentScanIndex);
                ARPAScan referenceScanData = thisArpaContact.scans.at(referenceScanIndex);

                //Check if heading/speed has changed dramatically, by taking last 10 scans. If so, reduce steps back to 10
                irr::s32 actualStepsBack = currentScanIndex - referenceScanIndex;
                if (actualStepsBack > recentStepsBack) {
                    ARPAScan recentScanData = thisArpaContact.scans.at(currentScanIndex-recentStepsBack);
                    irr::f32 deltaTimeRecent = currentScanData.timeStamp - recentScanData.timeStamp;
                    irr::f32 deltaTimeFull   = currentScanData.timeStamp - referenceScanData.timeStamp;
                    if (deltaTimeRecent>0 && deltaTimeFull > 0) {
                        irr::f32 deltaXRecent = currentScanData.x - recentScanData.x;
                        irr::f32 deltaZRecent = currentScanData.z - recentScanData.z;
                        irr::f32 deltaXFull   = currentScanData.x - referenceScanData.x;
                        irr::f32 deltaZFull   = currentScanData.z - referenceScanData.z;

                        //Absolute vector
                        irr::f32 absVectorXRecent = deltaXRecent/deltaTimeRecent; //m/s
                        irr::f32 absVectorZRecent = deltaZRecent/deltaTimeRecent; //m/s
                        irr::f32 absVectorXFull = deltaXFull/deltaTimeFull; //m/s
                        irr::f32 absVectorZFull = deltaZFull/deltaTimeFull; //m/s

                        //Difference in estimation
                        irr::f32 changeX = absVectorXRecent - absVectorXFull;
                        irr::f32 changeZ = absVectorZRecent - absVectorZFull;

                        //If speed estimates differ by more than 1m/s in either direction, prefer the more recent estimate. Otherwise, leave unchanged
                        if (std::abs(changeX) > 1.0 || std::abs(changeZ) > 1.0) {
                            referenceScanData = recentScanData; //It seems like the course or speed has changed significantly
                        }
                    }
                }

                //Find difference in time, position x, position z
                irr::f32 deltaTime = currentScanData.timeStamp - referenceScanData.timeStamp;
                if (deltaTime<=0) {
                    // Special case to just show estimated position if nothing else can be calculated
                    irr::f32 relXEst = currentScanData.x - absolutePosition.X;
                    irr::f32 relZEst = currentScanData.z - absolutePosition.Z;
                    thisArpaContact.estimate.bearing = std::atan2(relXEst,relZEst)/RAD_IN_DEG;
                    while (thisArpaContact.estimate.bearing < 0 ) {
                        thisArpaContact.estimate.bearing += 360;
                    }
                    thisArpaContact.estimate.range =  std::sqrt(pow(relXEst,2)+pow(relZEst,2))/M_IN_NM; //Nm
                } else {
                    irr::f32 deltaX = currentScanData.x - referenceScanData.x;
                    irr::f32 deltaZ = currentScanData.z - referenceScanData.z;

                    //Absolute vector
                    thisArpaContact.estimate.absVectorX = deltaX/deltaTime; //m/s
                    thisArpaContact.estimate.absVectorZ = deltaZ/deltaTime; //m/s
                    thisArpaContact.estimate.absHeading = std::atan2(deltaX,deltaZ)/RAD_IN_DEG;
                    while (thisArpaContact.estimate.absHeading < 0 ) {
                        thisArpaContact.estimate.absHeading += 360;
                    }
                    //Relative vector:
                    thisArpaContact.estimate.relVectorX = thisArpaContact.estimate.absVectorX - ownShip.getSOG() * sin((ownShip.getCOG())*irr::core::DEGTORAD);
                    thisArpaContact.estimate.relVectorZ = thisArpaContact.estimate.absVectorZ - ownShip.getSOG() * cos((ownShip.getCOG())*irr::core::DEGTORAD); //ownShipSpeed in m/s
                    thisArpaContact.estimate.relHeading = std::atan2(thisArpaContact.estimate.relVectorX,thisArpaContact.estimate.relVectorZ)/RAD_IN_DEG;
                    while (thisArpaContact.estimate.relHeading < 0 ) {
                        thisArpaContact.estimate.relHeading += 360;
                    }

                    //Estimated current position:
                    irr::f32 relXEst = currentScanData.x - absolutePosition.X + thisArpaContact.estimate.absVectorX * (absoluteTime - currentScanData.timeStamp);
                    irr::f32 relZEst = currentScanData.z - absolutePosition.Z + thisArpaContact.estimate.absVectorZ * (absoluteTime - currentScanData.timeStamp);
                    thisArpaContact.estimate.bearing = std::atan2(relXEst,relZEst)/RAD_IN_DEG;
                    while (thisArpaContact.estimate.bearing < 0 ) {
                        thisArpaContact.estimate.bearing += 360;
                    }
                    thisArpaContact.estimate.range =  std::sqrt(pow(relXEst,2)+pow(relZEst,2))/M_IN_NM; //Nm
                    thisArpaContact.estimate.speed = std::sqrt(pow(thisArpaContact.estimate.absVectorX,2) + pow(thisArpaContact.estimate.absVectorZ,2))*MPS_TO_KTS;

                    //TODO: CPA AND TCPA here: Need checking/testing
                    irr::f32 contactRelAngle = thisArpaContact.estimate.relHeading - (180+thisArpaContact.estimate.bearing);
                    irr::f32 contactRange = thisArpaContact.estimate.range; //(Nm)
                    irr::f32 relDistanceToCPA = contactRange * cos(contactRelAngle*RAD_IN_DEG); //Distance along the other ship's relative motion line
                    irr::f32 relativeSpeed = std::sqrt(pow(thisArpaContact.estimate.relVectorX,2) + pow(thisArpaContact.estimate.relVectorZ,2))*MPS_TO_KTS;
                    if (fabs(relativeSpeed) < 0.001) {relativeSpeed = 0.001;} //Avoid division by zero

                    thisArpaContact.estimate.cpa = contactRange * sin(contactRelAngle*RAD_IN_DEG);
                    thisArpaContact.estimate.tcpa = 60*relDistanceToCPA/relativeSpeed; // (nm / (nm/hr)), so time in hours, converted to minutes
                    //std::cout << "Contact " << thisArpaContact.estimate.displayID << " CPA: " <<  thisArpaContact.estimate.cpa << " nm in " << thisArpaContact.estimate.tcpa << " minutes" << std::endl;


                } //If time between scans > 0 
            } //Contact not lost
        } //If at least 2 scans
    } //If ARPA is on
}

void RadarCalculation::render(irr::video::IImage * radarImage, irr::video::IImage * radarImageOverlaid, irr::f32 ownShipHeading, irr::f32 ownShipSpeed)
{

    //IPROF_FUNC;
    //*************************
    //generate image from array
    //*************************

    //Render background radar picture into radarImage, then copy to radarImageOverlaid and do any 2d drawing on top (so we don't have to redraw all pixels each time
    irr::u32 bitmapWidth = radarRadiusPx*2; //Set width to use - to map GUI radar display diameter in screen pixels

    //If the image is smaller than ideal, render anyway
    if (radarImage->getDimension().Width < bitmapWidth) {
        bitmapWidth = radarImage->getDimension().Width;
    }
    //if (radarImage->getDimension().Width < bitmapWidth) //Check the image we're rendering into is big enough
    //    {return;}

    //draw from array to image
    const irr::f32 displayCentre = (bitmapWidth-1.0f)/2.0f; //The centre of the display circle. Normally fractional (##.5)
    const irr::f32 displayRadius = static_cast<irr::f32>(bitmapWidth) * 0.5f;
    const irr::f32 displayRadiusSq = displayRadius * displayRadius;
    const irr::f32 activeOffCentre = headUp ? offCentreFraction : 0.0f;
    const irr::f32 effectiveRangeScale = 1.0f + activeOffCentre;
    const irr::f32 ownOriginX = displayCentre;
    const irr::f32 ownOriginY = displayCentre + activeOffCentre * displayRadius;
    const bool clipToDisplayCircle = (activeOffCentre > 0.0f);

    //precalculate cell max/min range for speed outside nested loop
    if (cellMinRange.size() != rangeResolution || lastBitmapWidth != bitmapWidth || std::fabs(lastEffectiveRangeScale - effectiveRangeScale) > 1e-4f) {
        cellMinRange.resize(rangeResolution);
        cellMaxRange.resize(rangeResolution);
        cellMinRange[0] = 0;
        cellMaxRange[0] = 0;
        const irr::f32 halfWidthOverRange = (displayRadius * effectiveRangeScale) / static_cast<irr::f32>(rangeResolution);
        for (irr::u32 currentStep = 1; currentStep < rangeResolution; currentStep++) {
            cellMinRange[currentStep] = (currentStep - 0.5f) * halfWidthOverRange; //Range in pixels from own ship
            cellMaxRange[currentStep] = (currentStep + 0.5f) * halfWidthOverRange;
        }
        lastBitmapWidth = bitmapWidth;
        lastEffectiveRangeScale = effectiveRangeScale;
    }

    //Fast single-pass inverse polar LUT renderer for A8R8G8B8 (10-30x faster in Head Up / Course Up)
    const irr::video::SColor fgColour = getRadarForegroundColour();
    const irr::video::SColor bgColour = getRadarBackgroundColour();
    bool anyReplot = false;
    for (irr::u32 scanLine = 0; scanLine < angularResolution; ++scanLine) {
        if (toReplot[scanLine]) {
            anyReplot = true;
            const std::size_t rowOffset = static_cast<std::size_t>(scanLine) * rangeResolution;
            const std::vector<irr::f32>& srcRow = scanArrayToPlot[scanLine];
            for (irr::u32 step = 1; step < rangeResolution; ++step) {
                irr::f32 val = srcRow[step];
                if (val > 1.0f) { val = 1.0f; }
                else if (val < 0.0f) { val = 0.0f; }
                flatScanQuantised[rowOffset + step] = static_cast<irr::u8>(val * 255.0f + 0.5f);
            }
            toReplot[scanLine] = false;
        }
    }

    if (radarImage->getColorFormat() == irr::video::ECF_A8R8G8B8 && radarImage->getData() != nullptr) {
        // Rebuild colour LUT only when colours or brilliance change
        if (!colorLUTValid || lastLUTfg != fgColour || lastLUTbg != bgColour || std::fabs(lastLUTbrill - brilliance) > 1e-4f) {
            for (int v = 0; v < 256; ++v) {
                const irr::f32 t = static_cast<irr::f32>(v) / 255.0f;
                colorLUT[v] = brill(fgColour.getInterpolated(bgColour, t), brilliance).color;
            }
            lastLUTfg = fgColour;
            lastLUTbg = bgColour;
            lastLUTbrill = brilliance;
            colorLUTValid = true;
            anyReplot = true;
        }

        // Rebuild inverse polar LUT only when bitmap width, off-centre fraction, or resolution changes
        const bool lutStale = (polarLUTWidth != bitmapWidth) ||
                              (std::fabs(polarLUTOffCentre - activeOffCentre) > 1e-4f) ||
                              (polarLUTAngRes != angularResolution) ||
                              (polarLUTRangeRes != rangeResolution);
        if (lutStale) {
            polarLUT.assign(static_cast<std::size_t>(bitmapWidth) * bitmapWidth, 0xFFFFFFFFu);
            const irr::f32 invTwoPi = static_cast<irr::f32>(angularResolution) / (2.0f * PI);
            const irr::f32 rangeScale = static_cast<irr::f32>(rangeResolution) / (displayRadius * effectiveRangeScale);
            const irr::f32 maxAngF = static_cast<irr::f32>(angularResolution);
            for (irr::u32 y = 0; y < bitmapWidth; ++y) {
                const irr::f32 dispY = static_cast<irr::f32>(y) - displayCentre;
                const irr::f32 dispYSq = dispY * dispY;
                const irr::f32 dy = static_cast<irr::f32>(y) - ownOriginY;
                const std::size_t rowOff = static_cast<std::size_t>(y) * bitmapWidth;
                for (irr::u32 x = 0; x < bitmapWidth; ++x) {
                    const irr::f32 dispX = static_cast<irr::f32>(x) - displayCentre;
                    if (dispX * dispX + dispYSq > displayRadiusSq) {
                        continue;
                    }
                    const irr::f32 dx = static_cast<irr::f32>(x) - ownOriginX;
                    const irr::f32 dist = std::sqrt(dx * dx + dy * dy);
                    irr::s32 stepIdx = static_cast<irr::s32>(dist * rangeScale + 0.5f);
                    if (stepIdx < 1) {
                        stepIdx = 0;
                    } else if (stepIdx >= static_cast<irr::s32>(rangeResolution)) {
                        stepIdx = static_cast<irr::s32>(rangeResolution) - 1;
                    }
                    irr::f32 angF = std::atan2(dx, -dy) * invTwoPi;
                    if (angF < 0.0f) { angF += maxAngF; }
                    irr::s32 angIdx = static_cast<irr::s32>(angF + 0.5f);
                    if (angIdx >= static_cast<irr::s32>(angularResolution)) {
                        angIdx -= static_cast<irr::s32>(angularResolution);
                    }
                    polarLUT[rowOff + x] = (static_cast<irr::u32>(angIdx) << 16) | static_cast<irr::u32>(stepIdx);
                }
            }
            polarLUTWidth = bitmapWidth;
            polarLUTOffCentre = activeOffCentre;
            polarLUTAngRes = angularResolution;
            polarLUTRangeRes = rangeResolution;
            lastRenderedHeading = -999.0f; // force redraw
            anyReplot = true;
        }

        const bool headingChanged = headUp && (std::fabs(ownShipHeading - lastRenderedHeading) > 0.05f);
        const bool modeChanged = (headUp != lastRenderedHeadUp);
        if (anyReplot || headingChanged || modeChanged) {
            irr::s32 headingShift = 0;
            if (headUp) {
                const irr::f32 normHdg = Angles::normaliseAngle(ownShipHeading);
                headingShift = static_cast<irr::s32>(normHdg * (static_cast<irr::f32>(angularResolution) / 360.0f) + 0.5f);
                headingShift %= static_cast<irr::s32>(angularResolution);
                if (headingShift < 0) { headingShift += static_cast<irr::s32>(angularResolution); }
            }

            irr::u32* imgData = static_cast<irr::u32*>(radarImage->getData());
            const irr::u32 pitchU32 = radarImage->getPitch() / 4;
            const irr::s32 angResI = static_cast<irr::s32>(angularResolution);
            const irr::u32 rangeResU = rangeResolution;
            const irr::u8* scanPtr = flatScanQuantised.data();
            const irr::u32* lutPtr = polarLUT.data();
            const irr::u32 bgRaw = colorLUT[0];

            for (irr::u32 y = 0; y < bitmapWidth; ++y) {
                irr::u32* dstRow = imgData + static_cast<std::size_t>(y) * pitchU32;
                const irr::u32* lutRow = lutPtr + static_cast<std::size_t>(y) * bitmapWidth;
                for (irr::u32 x = 0; x < bitmapWidth; ++x) {
                    const irr::u32 entry = lutRow[x];
                    if (entry == 0xFFFFFFFFu) {
                        continue;
                    }
                    const irr::u32 stepIdx = entry & 0xFFFFu;
                    if (stepIdx == 0) {
                        dstRow[x] = bgRaw;
                        continue;
                    }
                    irr::s32 angIdx = static_cast<irr::s32>(entry >> 16) + headingShift;
                    if (angIdx >= angResI) { angIdx -= angResI; }
                    dstRow[x] = colorLUT[scanPtr[static_cast<std::size_t>(angIdx) * rangeResU + stepIdx]];
                }
            }
            lastRenderedHeading = ownShipHeading;
            lastRenderedHeadUp = headUp;
        }
    } else {
        // Fallback for non-A8R8G8B8 surfaces
        const irr::f32 invAngularRes = 360.0f / static_cast<irr::f32>(angularResolution);
        const irr::f32 halfScanStep = scanAngleStep / 2.0f;
        for (irr::u32 scanLine = 0; scanLine < angularResolution; scanLine++) {
            irr::f32 scanAngle = static_cast<irr::f32>(scanLine) * invAngularRes;
            irr::f32 cellMinAngle = scanAngle - halfScanStep;
            irr::f32 cellMaxAngle = scanAngle + halfScanStep;
            for (irr::u32 currentStep = 1; currentStep < rangeResolution; currentStep++) {
                if (headUp || scanArrayToPlotPrevious[scanLine][currentStep] != scanArrayToPlot[scanLine][currentStep]) {
                    irr::f32 pixelColour = scanArrayToPlot[scanLine][currentStep];
                    if (pixelColour > 1.0f) { pixelColour = 1.0f; }
                    if (pixelColour < 0.0f) { pixelColour = 0.0f; }
                    irr::video::SColor thisColour = fgColour.getInterpolated(bgColour, pixelColour);
                    drawSector(radarImage,
                            ownOriginX,
                            ownOriginY,
                            cellMinRange[currentStep],
                            cellMaxRange[currentStep],
                            cellMinAngle,
                            cellMaxAngle,
                            brill(thisColour, brilliance),
                            ownShipHeading,
                            displayCentre,
                            displayCentre,
                            displayRadiusSq,
                            clipToDisplayCircle);
                    scanArrayToPlotPrevious[scanLine][currentStep] = scanArrayToPlot[scanLine][currentStep];
                }
            }
        }
    }

    // Copy only the active radar region into overlaid using fast memcpy when formats match
    if (radarImage->getColorFormat() == irr::video::ECF_A8R8G8B8 &&
        radarImageOverlaid->getColorFormat() == irr::video::ECF_A8R8G8B8 &&
        radarImage->getDimension() == radarImageOverlaid->getDimension()) {
        const irr::u32 srcPitch = radarImage->getPitch();
        const irr::u32 dstPitch = radarImageOverlaid->getPitch();
        const irr::u8* src = static_cast<const irr::u8*>(radarImage->getData());
        irr::u8* dst = static_cast<irr::u8*>(radarImageOverlaid->getData());
        if (src && dst) {
            const irr::u32 copyRows = (bitmapWidth < radarImage->getDimension().Height) ? bitmapWidth : radarImage->getDimension().Height;
            if (srcPitch == dstPitch) {
                std::memcpy(dst, src, static_cast<std::size_t>(srcPitch) * copyRows);
            } else {
                const irr::u32 rowBytes = (srcPitch < dstPitch) ? srcPitch : dstPitch;
                for (irr::u32 y = 0; y < copyRows; ++y) {
                    std::memcpy(dst + static_cast<std::size_t>(y) * dstPitch,
                                src + static_cast<std::size_t>(y) * srcPitch,
                                rowBytes);
                }
            }
        }
    } else {
        radarImage->copyTo(radarImageOverlaid);
    }

    //Adjust for head up/course up
    irr::f32 radarOffsetAngle = 0;
    if (headUp) {
        radarOffsetAngle = -1*ownShipHeading;
    }

    //Draw parallel indexes on here
    if (piRanges.size() == piBearings.size()) {
        const irr::f32 maxVisibleRange = getRangeNm() * effectiveRangeScale;
        for(unsigned int i = 0; i< piRanges.size(); i++) {
            irr::f32 thisPIrange = piRanges.at(i);
            irr::f32 thisPIbrg = piBearings.at(i);
            if(fabs(thisPIrange) > 0.0001 && fabs(thisPIrange) < maxVisibleRange) {
                //Not zero range or off screen

                irr::f32 piRangePX = displayRadius * thisPIrange / getRangeNm(); //Find range in Px

                //find sin and cos of PI angle (so we only need once)
                irr::f32 sinPIbrg=sin(-1*(thisPIbrg + radarOffsetAngle)*RAD_IN_DEG);
				irr::f32 cosPIbrg=cos(-1*(thisPIbrg + radarOffsetAngle)*RAD_IN_DEG);

				//find central point on line relative to own ship
                irr::f32 x_a = -1*piRangePX * sin( (90-(-1*(thisPIbrg + radarOffsetAngle)))*RAD_IN_DEG ) + ownOriginX;
                irr::f32 z_a =    piRangePX * cos( (90-(-1*(thisPIbrg + radarOffsetAngle)))*RAD_IN_DEG ) + ownOriginY;

                // Extend beyond display diameter and clip to display circle
                const irr::f32 extLen = static_cast<irr::f32>(bitmapWidth) * 2.0f;
                irr::f32 x_1 = x_a - extLen * sinPIbrg;
                irr::f32 z_1 = z_a - extLen * cosPIbrg;
                irr::f32 x_2 = x_a + extLen * sinPIbrg;
				irr::f32 z_2 = z_a + extLen * cosPIbrg;

                irr::f32 cx1 = 0, cy1 = 0, cx2 = 0, cy2 = 0;
                if (RadarGeometry::clipLineToCircle(x_1, z_1, x_2, z_2, displayCentre, displayCentre, displayRadius, cx1, cy1, cx2, cy2)) {
				    drawLine(radarImageOverlaid,cx1,cy1,cx2,cy2,brill(irr::video::SColor(255,255,255,255), brilliance));

				    //Show line number near midpoint of visible segment
				    irr::f32 midX = 0.5f * (cx1 + cx2);
				    irr::f32 midY = 0.5f * (cy1 + cy2);
				    irr::f32 xDirection = ownOriginX - midX;
				    irr::f32 yDirection = ownOriginY - midY;
				    irr::f32 mag = std::sqrt(xDirection * xDirection + yDirection * yDirection);
				    if (mag > 0.001f) {
                        xDirection /= mag;
                        yDirection /= mag;

                        irr::s32 xTextPos = static_cast<irr::s32>(midX + 15.0f * xDirection);
                        irr::s32 yTextPos = static_cast<irr::s32>(midY + 15.0f * yDirection);

                        irr::video::IImage* idNumberImage = NumberToImage::getImage(i+1, brilliance, device);
                        if (idNumberImage) {
                            irr::core::rect<irr::s32> sourceRect = irr::core::rect<irr::s32>(0,0,idNumberImage->getDimension().Width,idNumberImage->getDimension().Height);
                            idNumberImage->copyToWithAlpha(radarImageOverlaid,irr::core::position2d<irr::s32>(xTextPos,yTextPos),sourceRect,irr::video::SColor(255,255,255,255));
                            idNumberImage->drop();
                        }
				    }
                }
            }
        }
    }

    //Draw ARPA stuff here from arpaContacts, into radarImage
    for(unsigned int i = 0; i < arpaContacts.size(); i++) {
        const ARPAEstimatedState& thisEstimate = arpaContacts[i].estimate;


        if (!thisEstimate.stationary && thisEstimate.range != 0) {
            //range in pixels
            irr::f32 contactRangePx = displayRadius * thisEstimate.range / getRangeNm();

            //Find estimated screen location of contact relative to own ship origin
            irr::s32 deltaX = static_cast<irr::s32>(ownOriginX + contactRangePx * sin((thisEstimate.bearing+radarOffsetAngle)*RAD_IN_DEG));
            irr::s32 deltaY = static_cast<irr::s32>(ownOriginY - contactRangePx * cos((thisEstimate.bearing+radarOffsetAngle)*RAD_IN_DEG));

            // Check if inside display circle
            irr::f32 dispDx = static_cast<irr::f32>(deltaX) - displayCentre;
            irr::f32 dispDy = static_cast<irr::f32>(deltaY) - displayCentre;
            if (dispDx * dispDx + dispDy * dispDy <= displayRadiusSq) {

            //Show contact on screen
            drawCircle(radarImageOverlaid,deltaX,deltaY,radarRadiusPx/40,brill(irr::video::SColor(255,255,255,255), brilliance)); //Draw circle around contact

            //Draw contact's display ID :
            irr::video::IImage* idNumberImage = NumberToImage::getImage(thisEstimate.displayID, brilliance, device);

            if (idNumberImage) {
                irr::core::rect<irr::s32> sourceRect = irr::core::rect<irr::s32>(0,0,idNumberImage->getDimension().Width,idNumberImage->getDimension().Height);
                idNumberImage->copyToWithAlpha(radarImageOverlaid,irr::core::position2d<irr::s32>(deltaX-10,deltaY-10),sourceRect,irr::video::SColor(255,255,255,255));
                idNumberImage->drop();
            }

            //draw a vector
            irr::f32 adjustedVectorX;
            irr::f32 adjustedVectorZ;
            if (trueVectors) {
                adjustedVectorX = thisEstimate.absVectorX;
                adjustedVectorZ = thisEstimate.absVectorZ;
            } else {
                adjustedVectorX = thisEstimate.relVectorX;
                adjustedVectorZ = thisEstimate.relVectorZ;
            }

            //Rotate if in head/course up mode
            if (headUp) {
                irr::f32 cosOffsetAngle = cos(-1*radarOffsetAngle*irr::core::DEGTORAD);
                irr::f32 sinOffsetAngle = sin(-1*radarOffsetAngle*irr::core::DEGTORAD);

                //Implement rotation here
                irr::f32 newX = adjustedVectorX*cosOffsetAngle - adjustedVectorZ*sinOffsetAngle;
                irr::f32 newZ = adjustedVectorX*sinOffsetAngle + adjustedVectorZ*cosOffsetAngle;

                adjustedVectorX = newX;
                adjustedVectorZ = newZ;
            }

            irr::s32 headingVectorX = Utilities::round(displayRadius   * adjustedVectorX * 60 * vectorLengthMinutes / (M_IN_NM * getRangeNm())); //Vector length in pixels
            irr::s32 headingVectorY = Utilities::round(displayRadius*-1* adjustedVectorZ * 60 * vectorLengthMinutes / (M_IN_NM * getRangeNm()));

            //std::cout << headingVectorX << " " << headingVectorY << std::endl;

            drawLine(radarImageOverlaid,deltaX,deltaY,deltaX + headingVectorX,deltaY+headingVectorY,brill(irr::video::SColor(255,255,255,255), brilliance));

            }
        }
    }


}

void RadarCalculation::drawSector(irr::video::IImage * radarImage,irr::f32 centreX, irr::f32 centreY, irr::f32 innerRadius, irr::f32 outerRadius, irr::f32 startAngle, irr::f32 endAngle, irr::video::SColor colour, irr::f32 ownShipHeading, irr::f32 displayCentreX, irr::f32 displayCentreY, irr::f32 displayRadiusSq, bool clipToDisplayCircle)
//draw a bounded sector
{

    //IPROF_FUNC;

    if (headUp) {
        startAngle -= ownShipHeading;
        endAngle -= ownShipHeading;
    }

    //find the corner points (Fixme: Not quite right when the extreme point is on the outer curve)
    irr::f32 sinStartAngle = std::sin(irr::core::DEGTORAD*startAngle);
    irr::f32 cosStartAngle = std::cos(irr::core::DEGTORAD*startAngle);
    irr::f32 sinEndAngle = std::sin(irr::core::DEGTORAD*endAngle);
    irr::f32 cosEndAngle = std::cos(irr::core::DEGTORAD*endAngle);

    irr::f32 point1X = centreX + sinStartAngle*innerRadius;
    irr::f32 point1Y = centreY - cosStartAngle*innerRadius;
    irr::f32 point2X = centreX + sinStartAngle*outerRadius;
    irr::f32 point2Y = centreY - cosStartAngle*outerRadius;
    irr::f32 point3X = centreX + sinEndAngle*outerRadius;
    irr::f32 point3Y = centreY - cosEndAngle*outerRadius;
    irr::f32 point4X = centreX + sinEndAngle*innerRadius;
    irr::f32 point4Y = centreY - cosEndAngle*innerRadius;

    //find the 'bounding box'
    irr::s32 minX = std::min(std::min(point1X,point2X),std::min(point3X,point4X));
    irr::s32 maxX = std::max(std::max(point1X,point2X),std::max(point3X,point4X));
    irr::s32 minY = std::min(std::min(point1Y,point2Y),std::min(point3Y,point4Y));
    irr::s32 maxY = std::max(std::max(point1Y,point2Y),std::max(point3Y,point4Y));

    irr::f32 innerRadiusSqr = innerRadius*innerRadius;
    irr::f32 outerRadiusSqr = outerRadius*outerRadius;

    //draw the points
    const irr::s32 imgWidth = static_cast<irr::s32>(radarImage->getDimension().Width);
    const irr::s32 imgHeight = static_cast<irr::s32>(radarImage->getDimension().Height);

    const irr::s32 clampedMinX = std::max(0, minX);
    const irr::s32 clampedMaxX = std::min(imgWidth - 1, maxX);
    const irr::s32 clampedMinY = std::max(0, minY);
    const irr::s32 clampedMaxY = std::min(imgHeight - 1, maxY);

    const irr::core::vector2df startVec(sinStartAngle, cosStartAngle);
    const irr::core::vector2df endVec(sinEndAngle, cosEndAngle);

    if (radarImage->getColorFormat() == irr::video::ECF_A8R8G8B8) {
        irr::u32* data = static_cast<irr::u32*>(radarImage->getData());
        if (data) {
            const irr::u32 pitchU32 = radarImage->getPitch() / 4;
            const irr::u32 rawColour = colour.color;
            for (irr::s32 j = clampedMinY; j <= clampedMaxY; j++) {
                const irr::f32 localY = j - centreY;
                const irr::f32 localYSq = localY * localY;
                const irr::f32 negLocalY = -localY;
                const irr::f32 dispY = j - displayCentreY;
                const irr::f32 dispYSq = dispY * dispY;
                irr::u32* row = data + j * pitchU32;
                for (irr::s32 i = clampedMinX; i <= clampedMaxX; i++) {
                    if (clipToDisplayCircle) {
                        const irr::f32 dispX = i - displayCentreX;
                        if (dispX * dispX + dispYSq > displayRadiusSq) {
                            continue;
                        }
                    }
                    const irr::f32 localX = i - centreX;
                    const irr::f32 localRadiusSqr = localX * localX + localYSq;
                    if (localRadiusSqr >= innerRadiusSqr && localRadiusSqr <= outerRadiusSqr) {
                        if (Angles::isAngleBetween(irr::core::vector2df(localX, negLocalY), startVec, endVec)) {
                            row[i] = rawColour;
                        }
                    }
                }
            }
        }
    } else {
        for (irr::s32 i = clampedMinX; i <= clampedMaxX; i++) {
            irr::f32 localX = i - centreX; //position referred to centre
            irr::f32 localXSq = localX * localX;
            const irr::f32 dispX = i - displayCentreX;
            const irr::f32 dispXSq = dispX * dispX;
            for (irr::s32 j = clampedMinY; j <= clampedMaxY; j++) {
                if (clipToDisplayCircle) {
                    const irr::f32 dispY = j - displayCentreY;
                    if (dispXSq + dispY * dispY > displayRadiusSq) {
                        continue;
                    }
                }
                irr::f32 localY = j - centreY; //position referred to centre
                irr::f32 localRadiusSqr = localXSq + localY * localY;
                if (localRadiusSqr >= innerRadiusSqr && localRadiusSqr <= outerRadiusSqr) {
                    if (Angles::isAngleBetween(irr::core::vector2df(localX, -localY), startVec, endVec)) {
                        radarImage->setPixel(i, j, colour);
                    }
                }
            }
        }
    }

}

void RadarCalculation::drawLine(irr::video::IImage * radarImage, irr::f32 startX, irr::f32 startY, irr::f32 endX, irr::f32 endY, irr::video::SColor colour)//Try with irr::f32 as inputs so we can do interpolation based on the theoretical start and end
{

    irr::f32 deltaX = endX - startX;
    irr::f32 deltaY = endY - startY;

    irr::f32 lengthSum = std::abs(deltaX) + std::abs(deltaY);

    irr::u32 radiusSquared = pow(radarRadiusPx,2);
    const irr::s32 imgWidth = static_cast<irr::s32>(radarImage->getDimension().Width);
    const irr::s32 imgHeight = static_cast<irr::s32>(radarImage->getDimension().Height);

    if (lengthSum > 0) {
        for (irr::f32 i = 0; i<=1; i += 1/lengthSum) {
            irr::s32 thisX = Utilities::round(startX + deltaX * i);
            irr::s32 thisY = Utilities::round(startY + deltaY * i);
            //Find distance from centre
            irr::s32 centreToX = thisX - radarRadiusPx;
            irr::s32 centreToY = thisY - radarRadiusPx;
            if (pow(centreToX,2) + pow(centreToY,2) <= radiusSquared) {
                if (thisX >= 0 && thisY >= 0 && thisX < imgWidth && thisY < imgHeight) {
                    radarImage->setPixel(thisX,thisY,colour);
                }
            }
        }
    } else {
        irr::s32 thisX = Utilities::round(startX);
        irr::s32 thisY = Utilities::round(startY);
        //Find distance from centre
        irr::s32 centreToX = thisX - radarRadiusPx;
        irr::s32 centreToY = thisY - radarRadiusPx;
        if (pow(centreToX,2) + pow(centreToY,2) <= radiusSquared) {
            if (thisX >= 0 && thisY >= 0 && thisX < imgWidth && thisY < imgHeight) {radarImage->setPixel(thisX,thisY, colour);}
        }
    }
}

void RadarCalculation::drawCircle(irr::video::IImage * radarImage, irr::f32 centreX, irr::f32 centreY, irr::f32 radius, irr::video::SColor colour)//Try with irr::f32 as inputs so we can do interpolation based on the theoretical start and end
{
    irr::f32 circumference = 2.0 * PI * radius;

    irr::u32 radiusSquared = pow(radarRadiusPx,2);
    const irr::s32 imgWidth = static_cast<irr::s32>(radarImage->getDimension().Width);
    const irr::s32 imgHeight = static_cast<irr::s32>(radarImage->getDimension().Height);

    if (circumference > 0) {
        for (irr::f32 i = 0; i<=1; i += 1/circumference) {
            irr::s32 thisX = Utilities::round(centreX + radius * sin(i*2*PI));
            irr::s32 thisY = Utilities::round(centreY + radius * cos(i*2*PI));
            //Find distance from centre
            irr::s32 centreToX = thisX - radarRadiusPx;
            irr::s32 centreToY = thisY - radarRadiusPx;
            if (pow(centreToX,2) + pow(centreToY,2) <= radiusSquared) {
                if (thisX >= 0 && thisY >= 0 && thisX < imgWidth && thisY < imgHeight) {
                    radarImage->setPixel(thisX,thisY, colour);
                }
            }
        }
    } else {
        irr::s32 thisX = Utilities::round(centreX);
        irr::s32 thisY = Utilities::round(centreY);
        //Find distance from centre
        irr::s32 centreToX = thisX - radarRadiusPx;
        irr::s32 centreToY = thisY - radarRadiusPx;
        if (pow(centreToX,2) + pow(centreToY,2) <= radiusSquared) {
            if (thisX >= 0 && thisY >= 0 && thisX < imgWidth && thisY < imgHeight) {
                radarImage->setPixel(thisX,thisY, colour);
            }
        }
    }
}

irr::f32 RadarCalculation::rangeAtAngle(irr::f32 checkAngle, irr::f32 centreX, irr::f32 centreZ, irr::f32 heading)
{
    return RadarGeometry::rangeAtAngle(checkAngle, centreX, centreZ, heading);
}

irr::f32 RadarCalculation::radarNoise(irr::f32 radarNoiseLevel, irr::f32 radarSeaClutter, irr::f32 radarRainClutter, irr::f32 weather, irr::f32 radarRange,irr::f32 radarBrgDeg, irr::f32 windDirectionDeg, irr::f32 radarInclinationAngle, irr::f32 rainIntensity)
//radarRange in metres
{
	irr::f32 radarNoiseVal = 0;

	if (radarRange != 0) {

		irr::f32 randomValue = (irr::f32)rand()/RAND_MAX; //store this so we can manipulate the random distribution;
		irr::f32 randomValueSea = (irr::f32)rand()/RAND_MAX; //different value for sea clutter;

		//reshape the uniform random distribution into one with an infinite tail up to high values
		irr::f32 randomValueWithTail=0;
		if (randomValue > 0) {
            //3rd power is to shape distribution so sufficient high energy returns are generated
			randomValueWithTail = randomValue * pow( (1/randomValue) - 1, 3);
		}

		//same for sea clutter noise
		irr::f32 randomValueWithTailSea=0;
		if (randomValueSea > 0) {
            if (radarInclinationAngle > 0) {
                randomValueWithTailSea = 0; //if radar is scanning upwards, must be above sea surface, so don't add clutter
            } else {
                //3rd power is to shape distribution so sufficient high energy returns are generated
                randomValueWithTailSea = randomValueSea * pow((1/randomValueSea) - 1, 3);
            }
		}

		//less high power returns for rain clutter - roughly gaussian, so get an average of independent random numbers
		irr::f32 randomValueWithTailRain = ((irr::f32)rand()/RAND_MAX + (irr::f32)rand()/RAND_MAX + (irr::f32)rand()/RAND_MAX + (irr::f32)rand()/RAND_MAX)/4.0;

		//Apply directional correction to the clutter, so most is upwind, some is downwind. Mean value = 1
		irr::f32 relativeWindAngle = (windDirectionDeg - radarBrgDeg)*RAD_IN_DEG;
		irr::f32 windCorrectionFactor = 2.5*(0.5*(cos(2*relativeWindAngle)+1))*(0.5+sin(relativeWindAngle/2.0)*0.5);
		randomValueWithTailSea = randomValueWithTailSea * windCorrectionFactor;

		//noise is constant
		radarNoiseVal = radarNoiseLevel * randomValueWithTail;
		//clutter falls off with distance^3, and is normalised for weather#=6
		radarNoiseVal += radarSeaClutter * randomValueWithTailSea * (weather/6.0) * pow((M_IN_NM/radarRange),3);
		//rain clutter falls off with distance^2, and is normalised for rainIntensity#=10
		radarNoiseVal += radarRainClutter * randomValueWithTailRain * (rainIntensity/10.0)*(rainIntensity/10.0) * pow((M_IN_NM/radarRange),2);
	}

	return radarNoiseVal;
}

bool RadarCalculation::isPointInEllipse(irr::f32 pointX, irr::f32 pointZ, irr::f32 centreX, irr::f32 centreZ, irr::f32 width, irr::f32 length, irr::f32 angle)
{
    return RadarGeometry::isPointInEllipse(pointX, pointZ, centreX, centreZ, width, length, angle);
}

irr::video::SColor RadarCalculation::getRadarForegroundColour() const
{
    if (currentRadarColourChoice < radarForegroundColours.size()) {
        return radarForegroundColours.at(currentRadarColourChoice);
    }
    else {
        return irr::video::SColor(255, 255, 220, 0);
    }
}

irr::video::SColor RadarCalculation::getRadarBackgroundColour() const
{
    if (currentRadarColourChoice < radarBackgroundColours.size()) {
        return radarBackgroundColours.at(currentRadarColourChoice);
    }
    else {
        return irr::video::SColor(255, 0, 0, 200);
    }
}

irr::video::SColor RadarCalculation::getRadarSurroundColour() const
{
    irr::video::SColor resultColour;
    if (currentRadarColourChoice < radarSurroundColours.size()) {
        resultColour = radarSurroundColours.at(currentRadarColourChoice);
    }
    else {
        resultColour = irr::video::SColor(255, 128, 128, 128);
    }

    return brill(resultColour, brilliance);
}

irr::video::SColor RadarCalculation::brill(irr::video::SColor originalColour, irr::f32 brilliance) const
{
    irr::video::SColor black = irr::video::SColor(255, 0, 0, 0);
    return originalColour.getInterpolated(black, brilliance);

}

irr::f32 RadarCalculation::getBrilliance() const
{
    return brilliance;
}

void RadarCalculation::setBrilliance(irr::f32 brilliance)
{
    if (this->brilliance != brilliance) {
        radarScreenStale = true;
        this->brilliance = brilliance;
    }
}