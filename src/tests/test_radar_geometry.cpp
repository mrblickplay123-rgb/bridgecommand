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
#include <iostream>

static int g_failures = 0;

static void check(bool cond, const char* msg)
{
    if (!cond) {
        std::cerr << "FAIL: " << msg << "\n";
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

    if (g_failures > 0) {
        std::cerr << "test_radar_geometry: " << g_failures << " failure(s)\n";
        return 1;
    }
    std::cout << "test_radar_geometry: OK\n";
    return 0;
}
