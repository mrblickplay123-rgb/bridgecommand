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

#ifndef __RADAR_GEOMETRY_HPP_INCLUDED__
#define __RADAR_GEOMETRY_HPP_INCLUDED__

#include "irrlicht.h"
#include "Angles.hpp"
#include <cmath>

namespace RadarGeometry
{
    inline irr::f32 rangeAtAngle(irr::f32 checkAngle, irr::f32 centreX, irr::f32 centreZ, irr::f32 heading)
    {
        // Special case: if heading and checkAngle are identical, return the centre point if it lies on the angle, and 0 if not
        if (std::abs(Angles::normaliseAngle(checkAngle - heading)) < 0.001) {
            if (Angles::normaliseAngle(irr::core::RADTODEG * std::atan2(centreX, centreZ) - checkAngle) < 0.1) {
                return std::sqrt(std::pow(centreX, 2) + std::pow(centreZ, 2));
            } else {
                return 0;
            }
        }

        const irr::f32 lambda =
            (centreX - centreZ * std::tan(irr::core::DEGTORAD * checkAngle)) /
            (std::cos(irr::core::DEGTORAD * heading) * std::tan(irr::core::DEGTORAD * checkAngle) - std::sin(irr::core::DEGTORAD * heading));

        const irr::f32 distanceSqr =
            std::pow(lambda, 2) +
            lambda * (2 * centreX * std::sin(irr::core::DEGTORAD * heading) + 2 * centreZ * std::cos(irr::core::DEGTORAD * heading)) +
            (std::pow(centreX, 2) + std::pow(centreZ, 2));

        irr::f32 distance = 0;
        if (distanceSqr > 0) {
            distance = std::sqrt(distanceSqr);
        }
        return distance;
    }

    inline bool isPointInEllipse(
        irr::f32 pointX,
        irr::f32 pointZ,
        irr::f32 centreX,
        irr::f32 centreZ,
        irr::f32 width,
        irr::f32 length,
        irr::f32 angle)
    {
        const irr::f32 dx = pointX - centreX;
        const irr::f32 dz = pointZ - centreZ;

        // Quick first check
        if (std::fmax(std::fabs(dx), std::fabs(dz)) > std::fmax(width, length)) {
            return false;
        }

        // Detailed check
        const irr::f32 halfWidth2 = (width * 0.5f) * (width * 0.5f);
        const irr::f32 halfLength2 = (length * 0.5f) * (length * 0.5f);

        if (halfLength2 == 0.0f || halfWidth2 == 0.0f) {
            return false;
        }

        // See https://stackoverflow.com/a/16824748/12829372
        const irr::f32 rad = -angle * irr::core::DEGTORAD;
        const irr::f32 cosAngle = std::cos(rad);
        const irr::f32 sinAngle = std::sin(rad);

        const irr::f32 termA = cosAngle * dx + sinAngle * dz;
        const irr::f32 termB = sinAngle * dx - cosAngle * dz;

        const irr::f32 ellipse = (termA * termA) / halfWidth2 + (termB * termB) / halfLength2;

        return (ellipse <= 1.0f);
    }

    inline irr::f32 sartStrength(
        irr::f32 radarFactorSART,
        irr::f32 sartRange,
        irr::f32 localRange,
        irr::f32 relativeSARTAngle,
        irr::f32 mInNm)
    {
        const irr::f32 relativeSARTRange = localRange - sartRange;
        const irr::f32 sartEchoStrength = radarFactorSART * std::pow(mInNm / sartRange, 2);

        // radar sidelobes, following 'Target detection by marine radar', section 2.8.1
        const irr::f32 widthFactor = 3.0f;
        const irr::f32 waveLength = 0.1f;
        const irr::f32 relativeAngleRadians = relativeSARTAngle * irr::core::DEGTORAD;

        const irr::f32 intermediateCalculation = widthFactor * relativeAngleRadians / waveLength;
        irr::f32 angleFactor = 1.0f;
        if (intermediateCalculation != 0.0f) {
            angleFactor = std::pow(std::sin(intermediateCalculation) / intermediateCalculation, 2);
        }

        irr::f32 returnStrength = 0.0f;

        const irr::f32 mainReturnStart = 0.32f * mInNm;
        const irr::f32 additionalReturnStart = 100.0f;
        const irr::f32 returnSpacing = 0.64f * mInNm;
        const irr::f32 mainReturnLength = 0.1f * mInNm;
        const irr::f32 additionalReturnLength = 0.05f * mInNm;
        const irr::f32 additionalReturnFactor = 0.01f;
        const int numberOfReturns = 12;
        const irr::f32 mainReturnEnd = mainReturnStart + returnSpacing * (numberOfReturns - 1);
        const irr::f32 additionalReturnEnd = additionalReturnStart + returnSpacing * (numberOfReturns - 1);

        if ((relativeSARTRange >= mainReturnStart - 0.5f * mainReturnLength) &&
            (relativeSARTRange <= mainReturnEnd + 0.5f * mainReturnLength)) {
            for (int i = 0; i < numberOfReturns; i++) {
                const irr::f32 thisReturnDist = mainReturnStart + i * returnSpacing;
                const irr::f32 thisReturnDistMin = thisReturnDist - mainReturnLength / 2.0f;
                const irr::f32 thisReturnDistMax = thisReturnDistMin + mainReturnLength;

                if ((relativeSARTRange >= thisReturnDistMin) && (relativeSARTRange <= thisReturnDistMax)) {
                    returnStrength += angleFactor * sartEchoStrength;
                }
            }
        }

        if ((relativeSARTRange >= additionalReturnStart - 0.5f * additionalReturnLength) &&
            (relativeSARTRange <= additionalReturnEnd + 0.5f * additionalReturnLength)) {
            for (int i = 0; i < numberOfReturns; i++) {
                const irr::f32 thisReturnDist = additionalReturnStart + i * returnSpacing;
                const irr::f32 thisReturnDistMin = thisReturnDist - additionalReturnLength / 2.0f;
                const irr::f32 thisReturnDistMax = thisReturnDistMin + additionalReturnLength;

                if ((relativeSARTRange >= thisReturnDistMin) && (relativeSARTRange <= thisReturnDistMax)) {
                    returnStrength += angleFactor * sartEchoStrength * additionalReturnFactor;
                }
            }
        }

        return returnStrength;
    }

    // Maximum ray distance (as a fraction of display radius R) from own ship at
    // normalized screen offset (0, -offCentreFraction) to the unit display circle x^2 + y^2 = 1.
    // screenAngleRad = 0 is straight up (bow in Head Up / Course Up), clockwise positive.
    inline irr::f32 maxRayFractionVertical(irr::f32 offCentreFraction, irr::f32 screenAngleRad)
    {
        const irr::f32 f = offCentreFraction;
        if (f <= 0.0f) {
            return 1.0f;
        }
        const irr::f32 sinA = std::sin(screenAngleRad);
        const irr::f32 cosA = std::cos(screenAngleRad);
        const irr::f32 disc = 1.0f - (f * f) * (sinA * sinA);
        const irr::f32 root = (disc > 0.0f) ? std::sqrt(disc) : 0.0f;
        const irr::f32 dist = f * cosA + root;
        return (dist > 0.0f) ? dist : 0.0f;
    }

    // Clip a 2D line segment (x1,y1)-(x2,y2) to a circle centred at (cx,cy) with radius r.
    // Returns true if a non-empty clipped segment lies inside or on the circle.
    inline bool clipLineToCircle(
        irr::f32 x1, irr::f32 y1,
        irr::f32 x2, irr::f32 y2,
        irr::f32 cx, irr::f32 cy,
        irr::f32 radius,
        irr::f32& outX1, irr::f32& outY1,
        irr::f32& outX2, irr::f32& outY2)
    {
        const irr::f32 dx = x2 - x1;
        const irr::f32 dy = y2 - y1;
        const irr::f32 fx = x1 - cx;
        const irr::f32 fy = y1 - cy;

        const irr::f32 a = dx * dx + dy * dy;
        if (a <= 0.0f) {
            if (fx * fx + fy * fy <= radius * radius) {
                outX1 = x1;
                outY1 = y1;
                outX2 = x2;
                outY2 = y2;
                return true;
            }
            return false;
        }

        const irr::f32 b = 2.0f * (fx * dx + fy * dy);
        const irr::f32 c = (fx * fx + fy * fy) - radius * radius;
        const irr::f32 disc = b * b - 4.0f * a * c;
        if (disc < 0.0f) {
            return false;
        }

        const irr::f32 sqrtDisc = std::sqrt(disc);
        const irr::f32 inv2a = 1.0f / (2.0f * a);
        const irr::f32 tEnter = (-b - sqrtDisc) * inv2a;
        const irr::f32 tExit = (-b + sqrtDisc) * inv2a;

        if (tExit < 0.0f || tEnter > 1.0f) {
            return false;
        }

        const irr::f32 t0 = (tEnter > 0.0f) ? tEnter : 0.0f;
        const irr::f32 t1 = (tExit < 1.0f) ? tExit : 1.0f;
        if (t0 > t1) {
            return false;
        }

        outX1 = x1 + t0 * dx;
        outY1 = y1 + t0 * dy;
        outX2 = x1 + t1 * dx;
        outY2 = y1 + t1 * dy;
        return true;
    }
}

#endif // __RADAR_GEOMETRY_HPP_INCLUDED__
