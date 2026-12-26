/*   Bridge Command 5.0 Ship Simulator
     Copyright (C) 2026 Bridge Command contributors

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

#include "../RadarGeometry.hpp"
#include <cmath>
#include <iostream>

static int g_failures = 0;

static void check(bool cond, const char* msg)
{
    if (!cond) {
        std::cerr << "FAIL: " << msg << "\n";
        g_failures++;
    }
}

static void checkNear(float a, float b, float eps, const char* msg)
{
    if (std::fabs(a - b) > eps) {
        std::cerr << "FAIL: " << msg << " (got " << a << ", expected " << b << ")\n";
        g_failures++;
    }
}

int main()
{
    // Centre point
    check(RadarGeometry::isPointInEllipse(0.0f, 0.0f, 0.0f, 0.0f, 10.0f, 20.0f, 0.0f),
          "centre inside ellipse");

    // Along axes (angle=0: width along X -> half=5, length along Z -> half=10)
    check(RadarGeometry::isPointInEllipse(4.9f, 0.0f, 0.0f, 0.0f, 10.0f, 20.0f, 0.0f),
          "inside X semi-axis");
    check(!RadarGeometry::isPointInEllipse(5.1f, 0.0f, 0.0f, 0.0f, 10.0f, 20.0f, 0.0f),
          "outside X semi-axis");
    check(RadarGeometry::isPointInEllipse(0.0f, 9.9f, 0.0f, 0.0f, 10.0f, 20.0f, 0.0f),
          "inside Z semi-axis");
    check(!RadarGeometry::isPointInEllipse(0.0f, 10.1f, 0.0f, 0.0f, 10.0f, 20.0f, 0.0f),
          "outside Z semi-axis");

    // Rotated 90 deg: semi-axes swap
    check(RadarGeometry::isPointInEllipse(9.0f, 0.0f, 0.0f, 0.0f, 10.0f, 20.0f, 90.0f),
          "rotated 90deg inside along X");
    check(!RadarGeometry::isPointInEllipse(0.0f, 6.0f, 0.0f, 0.0f, 10.0f, 20.0f, 90.0f),
          "rotated 90deg outside along Z");

    // Zero dimensions
    check(!RadarGeometry::isPointInEllipse(0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 10.0f, 0.0f),
          "zero width returns false");

    // Far point quick reject
    check(!RadarGeometry::isPointInEllipse(100.0f, 100.0f, 0.0f, 0.0f, 10.0f, 20.0f, 0.0f),
          "far point outside");

    // maxRayFractionVertical tests
    checkNear(RadarGeometry::maxRayFractionVertical(0.0f, 0.0f), 1.0f, 1e-5f,
              "centred ray up");
    checkNear(RadarGeometry::maxRayFractionVertical(0.0f, 1.5707963f), 1.0f, 1e-5f,
              "centred ray right");
    checkNear(RadarGeometry::maxRayFractionVertical(0.66f, 0.0f), 1.66f, 1e-4f,
              "off-centre 0.66 ray ahead");
    checkNear(RadarGeometry::maxRayFractionVertical(0.66f, 3.14159265f), 0.34f, 1e-4f,
              "off-centre 0.66 ray astern");
    checkNear(RadarGeometry::maxRayFractionVertical(0.66f, 1.5707963f), std::sqrt(1.0f - 0.66f * 0.66f), 1e-4f,
              "off-centre 0.66 ray beam");

    // clipLineToCircle tests
    irr::f32 ox1 = 0, oy1 = 0, ox2 = 0, oy2 = 0;
    check(RadarGeometry::clipLineToCircle(-5.0f, 0.0f, 5.0f, 0.0f, 0.0f, 0.0f, 10.0f, ox1, oy1, ox2, oy2),
          "segment fully inside");
    checkNear(ox1, -5.0f, 1e-4f, "inside x1");
    checkNear(ox2, 5.0f, 1e-4f, "inside x2");

    check(RadarGeometry::clipLineToCircle(-20.0f, 0.0f, 20.0f, 0.0f, 0.0f, 0.0f, 10.0f, ox1, oy1, ox2, oy2),
          "segment crosses diameter");
    checkNear(ox1, -10.0f, 1e-4f, "cross x1");
    checkNear(ox2, 10.0f, 1e-4f, "cross x2");

    check(RadarGeometry::clipLineToCircle(0.0f, 6.0f, 0.0f, -20.0f, 0.0f, 0.0f, 10.0f, ox1, oy1, ox2, oy2),
          "ray from off-centre inside down");
    checkNear(oy1, 6.0f, 1e-4f, "ray y1 kept");
    checkNear(oy2, -10.0f, 1e-4f, "ray y2 clipped");

    check(!RadarGeometry::clipLineToCircle(-20.0f, 15.0f, 20.0f, 15.0f, 0.0f, 0.0f, 10.0f, ox1, oy1, ox2, oy2),
          "segment completely outside");

    if (g_failures > 0) {
        std::cerr << "test_radar_geometry: " << g_failures << " failure(s)\n";
        return 1;
    }
    std::cout << "test_radar_geometry: OK\n";
    return 0;
}
