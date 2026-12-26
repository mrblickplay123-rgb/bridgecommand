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

#include "../Tide.hpp"
#include "../ScenarioDataStructure.hpp"
#include <cmath>
#include <iostream>

namespace IniFile { irr::ILogger* irrlichtLogger = 0; }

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
    Tide tide;
    ScenarioData scenario;
    tide.load("__nonexistent_world_for_unit_test__", scenario);
    tide.update(1700000000ULL);

    check(std::fabs(tide.getTideHeight()) < 1e-5f, "missing tide files -> height 0");

    const irr::core::vector2df stream = tide.getTidalStream(0.0f, 0.0f, 1700000000ULL);
    check(std::fabs(stream.X) < 1e-5f && std::fabs(stream.Y) < 1e-5f,
          "missing tidalstream files -> stream (0,0)");

    if (g_failures > 0) {
        std::cerr << "test_tide: " << g_failures << " failure(s)\n";
        return 1;
    }
    std::cout << "test_tide: OK\n";
    return 0;
}
