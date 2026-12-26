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

static bool approx(float a, float b, float eps = 1e-3f)
{
    return std::fabs(a - b) <= eps;
}

int main()
{
    LegData leg;
    leg.bearing = 123.5f;
    leg.speed = 11.2f;
    leg.distance = 4.75f;

    LegData legOut;
    legOut.deserialise(leg.serialise(false));
    check(approx(legOut.bearing, leg.bearing), "LegData bearing round-trip");
    check(approx(legOut.speed, leg.speed), "LegData speed round-trip");
    check(approx(legOut.distance, leg.distance), "LegData distance round-trip");

    ScenarioData s;
    s.scenarioName = "UnitTestScenario";
    s.worldName = "TestWorld";
    s.startTime = 9.5f;
    s.sunRise = 6.0f;
    s.sunSet = 18.5f;
    s.weather = 2.0f;
    s.rainIntensity = 0.5f;
    s.visibilityRange = 8.0f;
    s.windDirection = 210.0f;
    s.windSpeed = 14.0f;
    s.startDay = 15;
    s.startMonth = 7;
    s.startYear = 2026;

    s.ownShipData.ownShipName = "Alkmini";
    s.ownShipData.initialSpeed = 8.0f;
    s.ownShipData.initialLong = -4.25f;
    s.ownShipData.initialLat = 50.125f;
    s.ownShipData.initialBearing = 90.0f;

    OtherShipData other;
    other.shipName = "CargoA";
    other.mmsi = 123456789u;
    other.initialLong = -4.20f;
    other.initialLat = 50.130f;
    other.drifting = false;
    other.SART = false;
    other.legs.push_back(leg);
    s.otherShipsData.push_back(other);

    ScenarioData out;
    out.deserialise(s.serialise(false));

    check(out.scenarioName == s.scenarioName, "ScenarioData scenarioName");
    check(out.worldName == s.worldName, "ScenarioData worldName");
    check(out.startDay == s.startDay && out.startMonth == s.startMonth && out.startYear == s.startYear,
          "ScenarioData date");
    check(approx(out.windDirection, s.windDirection) && approx(out.windSpeed, s.windSpeed),
          "ScenarioData wind");
    check(out.ownShipData.ownShipName == s.ownShipData.ownShipName, "OwnShipData name");
    check(approx(out.ownShipData.initialBearing, s.ownShipData.initialBearing), "OwnShipData bearing");
    check(out.otherShipsData.size() == 1, "OtherShipsData size");
    if (out.otherShipsData.size() == 1) {
        check(out.otherShipsData[0].shipName == other.shipName, "OtherShipData name");
        check(out.otherShipsData[0].mmsi == other.mmsi, "OtherShipData mmsi");
        check(out.otherShipsData[0].legs.size() == 1, "OtherShipData legs size");
        if (out.otherShipsData[0].legs.size() == 1) {
            check(approx(out.otherShipsData[0].legs[0].bearing, leg.bearing), "OtherShipData leg bearing");
        }
    }

    if (g_failures > 0) {
        std::cerr << "test_scenario: " << g_failures << " failure(s)\n";
        return 1;
    }
    std::cout << "test_scenario: OK\n";
    return 0;
}
