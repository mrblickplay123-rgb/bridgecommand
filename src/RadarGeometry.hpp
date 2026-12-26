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
}

#endif // __RADAR_GEOMETRY_HPP_INCLUDED__
