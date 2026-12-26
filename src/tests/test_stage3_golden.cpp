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

#include "../Application.hpp"
#include "../FrameState.hpp"
#include "../InputCommand.hpp"
#include "../RadarGeometry.hpp"
#include "../ShipDynamics.hpp"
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

static bool approx(float a, float b, float eps = 1e-2f)
{
    return std::fabs(a - b) <= eps;
}

int main()
{
    // 1. Application::parseArgs golden checks
    {
        const char* argvDefault[] = { "bridgecommand-bc.exe" };
        const ApplicationConfig cfg = Application::parseArgs(1, argvDefault, "user/bc5.ini");
        check(cfg.iniFilename == "user/bc5.ini", "parseArgs default ini path");
        check(!cfg.overrideIniFromCli, "parseArgs default override flag false");
    }
    {
        const char* argvOverride[] = { "bridgecommand-bc.exe", "-c", "custom.ini" };
        const ApplicationConfig cfg = Application::parseArgs(3, argvOverride, "user/bc5.ini");
        check(cfg.iniFilename == "custom.ini", "parseArgs -c override path");
        check(cfg.overrideIniFromCli, "parseArgs -c override flag true");
    }
    {
        const char* argvIncomplete[] = { "bridgecommand-bc.exe", "-c" };
        const ApplicationConfig cfg = Application::parseArgs(2, argvIncomplete, "user/bc5.ini");
        check(cfg.iniFilename == "user/bc5.ini", "parseArgs incomplete -c keeps default");
        check(!cfg.overrideIniFromCli, "parseArgs incomplete -c override false");
    }

    // 2. FrameState read-only defaults
    {
        FrameState state;
        check(state.guiData == nullptr, "FrameState default guiData null");
        check(state.frameDeltaTime == 0.0f, "FrameState default dt 0");
        check(!state.paused && state.radarOn && !state.isSecondary, "FrameState default flags");
    }

    // 3. InputCommandQueue FIFO behavior
    {
        InputCommandQueue q;
        check(q.empty(), "InputCommandQueue starts empty");
        q.push(InputCommand(InputCommandType::SetRudder, 15.0f));
        q.push(InputCommand(InputCommandType::TogglePause, 0.0f, true));
        check(q.size() == 2, "InputCommandQueue size 2");

        InputCommand c1;
        check(q.pop(c1), "InputCommandQueue pop first");
        check(c1.type == InputCommandType::SetRudder && approx(c1.value, 15.0f), "first command matches");

        InputCommand c2;
        check(q.pop(c2), "InputCommandQueue pop second");
        check(c2.type == InputCommandType::TogglePause && c2.flag, "second command matches");
        check(q.empty(), "InputCommandQueue empty after pops");
    }

    // 4. RadarGeometry::rangeAtAngle golden checks
    // Contact centred at (0, 100) heading 90 deg (east-west line z=100), checkAngle 0 deg (north) -> distance 100
    check(approx(RadarGeometry::rangeAtAngle(0.0f, 0.0f, 100.0f, 90.0f), 100.0f),
          "rangeAtAngle perpendicular line at 0 deg == 100");
    // Contact at (0, 100) heading 0 deg, checkAngle 0 deg (same bearing) -> distance 100
    check(approx(RadarGeometry::rangeAtAngle(0.0f, 0.0f, 100.0f, 0.0f), 100.0f),
          "rangeAtAngle collinear on ray == 100");
    // Contact at (50, 100) heading 0 deg, checkAngle 0 deg (not on ray) -> 0
    check(approx(RadarGeometry::rangeAtAngle(0.0f, 50.0f, 100.0f, 0.0f), 0.0f),
          "rangeAtAngle parallel off ray == 0");
    // Contact at (0, 100) heading 90 deg (line z=100), checkAngle 45 deg -> 100 * sqrt(2)
    check(approx(RadarGeometry::rangeAtAngle(45.0f, 0.0f, 100.0f, 90.0f), 141.42135f, 0.05f),
          "rangeAtAngle 45 deg intersection == 141.42");

    // 5. ShipDynamics golden checks
    check(approx(ShipDynamics::stepRateLimited(0.0f, 1.0f, 0.25f), 0.25f, 1e-4f),
          "stepRateLimited ramps up");
    check(approx(ShipDynamics::stepRateLimited(0.9f, 1.0f, 0.25f), 1.0f, 1e-4f),
          "stepRateLimited snaps to upper target");
    check(approx(ShipDynamics::stepRateLimited(1.0f, 0.0f, 0.3f), 0.7f, 1e-4f),
          "stepRateLimited ramps down");
    check(approx(ShipDynamics::stepRateLimited(0.1f, 0.0f, 0.3f), 0.0f, 1e-4f),
          "stepRateLimited snaps to lower target");
    check(approx(ShipDynamics::clampToIdle(0.05f, 0.1f), 0.1f, 1e-4f),
          "clampToIdle raises positive below idle");
    check(approx(ShipDynamics::clampToIdle(-0.05f, 0.1f), -0.1f, 1e-4f),
          "clampToIdle preserves negative sign");
    check(approx(ShipDynamics::clampToIdle(0.0f, 0.1f), 0.0f, 1e-4f),
          "clampToIdle keeps exact zero");
    check(approx(ShipDynamics::stepAzimuthEngine(0.2f, 0.02f, 0.5f, 0.1f), 0.1f, 1e-4f),
          "stepAzimuthEngine rate-limits and clamps to idle");
    check(approx(ShipDynamics::stepClamped(0.8f, 1.0f, 0.5f, -1.0f, 1.0f), 1.0f, 1e-4f),
          "stepClamped clamps upper bound");
    check(approx(ShipDynamics::stepClamped(-0.8f, -1.0f, 0.5f, -1.0f, 1.0f), -1.0f, 1e-4f),
          "stepClamped clamps lower bound");
    check(approx(ShipDynamics::windDragForce(10.0f, 1.225f, 100.0f), -6125.0f, 0.1f),
          "windDragForce positive relative wind");
    check(approx(ShipDynamics::windDragForce(-10.0f, 1.225f, 100.0f), 6125.0f, 0.1f),
          "windDragForce negative relative wind");
    check(approx(ShipDynamics::windDragForce(0.0f, 1.225f, 100.0f), 0.0f, 1e-4f),
          "windDragForce zero relative wind");

    // 6. RadarGeometry::sartStrength golden checks
    const float mInNm = 1852.0f;
    // At sartRange == 1 Nm, localRange == sartRange + 0.32 Nm (centre of first main return), angle == 0
    check(approx(RadarGeometry::sartStrength(1.0f, mInNm, mInNm + 0.32f * mInNm, 0.0f, mInNm), 1.0f, 1e-4f),
          "sartStrength first main return at 0 deg == 1.0");
    // Between returns -> 0
    check(approx(RadarGeometry::sartStrength(1.0f, mInNm, mInNm + 0.60f * mInNm, 0.0f, mInNm), 0.0f, 1e-4f),
          "sartStrength between pulses == 0.0");
    // Off-axis sidelobe attenuation must be strictly less than on-axis peak
    const float offAxis = RadarGeometry::sartStrength(1.0f, mInNm, mInNm + 0.32f * mInNm, 5.0f, mInNm);
    check(offAxis >= 0.0f && offAxis < 1.0f, "sartStrength off-axis attenuated");

    if (g_failures > 0) {
        std::cerr << "test_stage3_golden: " << g_failures << " failure(s)\n";
        return 1;
    }
    std::cout << "test_stage3_golden: OK\n";
    return 0;
}
