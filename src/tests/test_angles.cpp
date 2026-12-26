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

#include "../Angles.hpp"
#include <cmath>
#include <iostream>
#include <limits>

static int g_failures = 0;

static void check(bool cond, const char* msg)
{
    if (!cond) {
        std::cerr << "FAIL: " << msg << "\n";
        g_failures++;
    }
}

static bool approx(float a, float b, float eps = 1e-4f)
{
    return std::fabs(a - b) <= eps;
}

int main()
{
    check(approx(Angles::normaliseAngle(0.0f), 0.0f), "normaliseAngle(0)");
    check(approx(Angles::normaliseAngle(360.0f), 0.0f), "normaliseAngle(360)");
    check(approx(Angles::normaliseAngle(450.0f), 90.0f), "normaliseAngle(450)");
    check(approx(Angles::normaliseAngle(-90.0f), 270.0f), "normaliseAngle(-90)");
    check(approx(Angles::normaliseAngle(-725.0f), 355.0f), "normaliseAngle(-725)");

    check(Angles::isAngleBetween(45.0f, 30.0f, 60.0f), "isAngleBetween inside normal sector");
    check(!Angles::isAngleBetween(20.0f, 30.0f, 60.0f), "isAngleBetween outside normal sector");
    // Angles::isAngleBetween expects endAng > 360 when wrapping past 0 deg
    check(Angles::isAngleBetween(5.0f, 350.0f, 375.0f), "isAngleBetween wrap-around (5 in 350..375)");
    check(Angles::isAngleBetween(355.0f, 350.0f, 375.0f), "isAngleBetween wrap-around (355 in 350..375)");
    check(!Angles::isAngleBetween(180.0f, 350.0f, 375.0f), "isAngleBetween wrap-around outside");

    check(Angles::sign(3.5f) == 1, "sign positive");
    check(Angles::sign(-2.1f) == -1, "sign negative");
    check(Angles::sign(0.0f) == 0, "sign zero");

    check(Angles::localisnan(std::numeric_limits<double>::quiet_NaN()) != 0, "localisnan(NaN)");
    check(Angles::localisnan(1.0) == 0, "localisnan(1.0)");
    check(Angles::localisinf(std::numeric_limits<double>::infinity()) != 0, "localisinf(inf)");
    check(Angles::localisinf(1.0) == 0, "localisinf(1.0)");

    const irr::core::vector3df zeroRot = Angles::irrAnglesFromYawPitchRoll(0.0f, 0.0f, 0.0f);
    check(approx(zeroRot.X, 0.0f) && approx(zeroRot.Y, 0.0f) && approx(zeroRot.Z, 0.0f),
          "irrAnglesFromYawPitchRoll zero");

    if (g_failures > 0) {
        std::cerr << "test_angles: " << g_failures << " failure(s)\n";
        return 1;
    }
    std::cout << "test_angles: OK\n";
    return 0;
}
