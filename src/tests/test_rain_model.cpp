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

#include "../RainModel.hpp"
#include "../Constants.hpp"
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

static bool approx(irr::f32 a, irr::f32 b, irr::f32 eps = 1e-3f)
{
    return std::fabs(a - b) <= eps;
}

static void testBoundsZeroAndTen()
{
    RainModel model;
    RainModelInput in;
    in.dt = 1.0f;
    in.targetIntensity = 0.0f;
    in.windFromDeg = 0.0f;
    in.windSpeedKts = 0.0f;
    in.cameraPos = irr::core::vector3df(0.0f, 0.0f, 0.0f);

    const RainModelState& s0 = model.update(in);
    check(!s0.active, "intensity 0 -> inactive");
    check(approx(s0.intensity, 0.0f), "intensity 0 -> smoothed 0");
    check(approx(s0.density, 0.0f), "intensity 0 -> density 0");
    check(approx(s0.opacity, 0.0f), "intensity 0 -> opacity 0");
    check(approx(s0.streakLength, 0.0f), "intensity 0 -> streakLength 0");

    // Drive to max (10) over many steps
    in.targetIntensity = 15.0f; // clamped to 10
    in.dt = 0.5f;
    for (int i = 0; i < 40; ++i) {
        model.update(in);
    }
    const RainModelState& s10 = model.getState();
    check(s10.active, "intensity 10 -> active");
    check(approx(s10.intensity, 10.0f, 1e-2f), "intensity clamped to 10");
    check(approx(s10.density, 1.0f, 1e-2f), "intensity 10 -> density ~1");
    check(s10.fallSpeed > 8.5f && s10.fallSpeed <= 9.01f, "intensity 10 -> fallSpeed ~9 m/s");
    check(s10.opacity > 0.0f && s10.opacity <= 1.0f, "intensity 10 -> valid opacity");
    check(s10.streakLength >= model.getParams().minStreakLength &&
          s10.streakLength <= model.getParams().maxStreakLength,
          "intensity 10 -> streakLength within bounds");
}

static void testMonotonicity()
{
    irr::f32 prevDensity = -1.0f;
    irr::f32 prevFall = -1.0f;
    irr::f32 prevOpacity = -1.0f;
    irr::f32 prevStreak = -1.0f;

    for (int level = 0; level <= 10; ++level) {
        RainModel model;
        RainModelInput in;
        in.dt = 0.5f;
        in.targetIntensity = static_cast<irr::f32>(level);
        for (int i = 0; i < 40; ++i) {
            model.update(in);
        }
        const RainModelState& s = model.getState();
        check(s.density >= prevDensity, "density monotonically non-decreasing");
        check(s.fallSpeed >= prevFall, "fallSpeed monotonically non-decreasing");
        check(s.opacity >= prevOpacity, "opacity monotonically non-decreasing");
        check(s.streakLength >= prevStreak, "streakLength monotonically non-decreasing");
        prevDensity = s.density;
        prevFall = s.fallSpeed;
        prevOpacity = s.opacity;
        prevStreak = s.streakLength;
    }
}

static void testTimestepIndependence()
{
    RainModel coarse;
    RainModel fine;

    RainModelInput in;
    in.targetIntensity = 7.0f;
    in.windFromDeg = 180.0f;
    in.windSpeedKts = 10.0f;

    // 1 step of 1.0 s
    in.dt = 1.0f;
    coarse.update(in);

    // 100 steps of 0.01 s
    in.dt = 0.01f;
    for (int i = 0; i < 100; ++i) {
        fine.update(in);
    }

    check(approx(coarse.getState().intensity, fine.getState().intensity, 1e-3f),
          "intensity smoothing independent of dt subdivision");
    check(approx(coarse.getState().density, fine.getState().density, 1e-3f),
          "density independent of dt subdivision");
}

static void testWindDirection()
{
    // Wind FROM 270 deg blows towards +X
    const irr::core::vector3df w270 = RainModel::computeWindFlowVelocity(270.0f, 10.0f);
    const irr::f32 expectedMps = 10.0f * KTS_TO_MPS;
    check(approx(w270.X, expectedMps, 1e-3f), "wind from 270 -> +X");
    check(approx(w270.Y, 0.0f, 1e-3f), "wind from 270 -> Y=0");
    check(approx(w270.Z, 0.0f, 1e-3f), "wind from 270 -> Z=0");

    // Wind FROM 0 deg (north) blows towards -Z
    const irr::core::vector3df w0 = RainModel::computeWindFlowVelocity(0.0f, 10.0f);
    check(approx(w0.X, 0.0f, 1e-3f), "wind from 0 -> X=0");
    check(approx(w0.Z, -expectedMps, 1e-3f), "wind from 0 -> -Z");
}

static void testStationaryCamera()
{
    RainModel model;
    RainModelInput in;
    in.dt = 0.1f;
    in.targetIntensity = 5.0f;
    in.windFromDeg = 270.0f;
    in.windSpeedKts = 5.0f;
    in.cameraPos = irr::core::vector3df(10.0f, 5.0f, 20.0f);

    for (int i = 0; i < 10; ++i) {
        model.update(in);
    }

    const RainModelState& s = model.getState();
    check(approx(s.cameraVelocity.X, 0.0f, 1e-4f) &&
          approx(s.cameraVelocity.Y, 0.0f, 1e-4f) &&
          approx(s.cameraVelocity.Z, 0.0f, 1e-4f),
          "stationary camera -> zero cameraVelocity");
    check(approx(s.relativeVelocity.X, s.dropVelocity.X, 1e-4f) &&
          approx(s.relativeVelocity.Y, s.dropVelocity.Y, 1e-4f) &&
          approx(s.relativeVelocity.Z, s.dropVelocity.Z, 1e-4f),
          "stationary camera -> relativeVelocity == dropVelocity");
}

static void testCameraJumpReset()
{
    RainModel model;
    RainModelInput in;
    in.dt = 0.1f;
    in.targetIntensity = 5.0f;
    in.windFromDeg = 0.0f;
    in.windSpeedKts = 0.0f;
    in.cameraPos = irr::core::vector3df(0.0f, 0.0f, 0.0f);
    model.update(in);

    // Move gently to build some velocity
    in.cameraPos = irr::core::vector3df(0.0f, 0.0f, 1.0f);
    model.update(in);

    // Simulate 1000 m coordinate normalization jump
    in.cameraPos = irr::core::vector3df(0.0f, 0.0f, -999.0f);
    model.update(in);

    const RainModelState& s = model.getState();
    check(approx(s.cameraVelocity.getLength(), 0.0f, 1e-4f),
          "camera position jump -> cameraVelocity reset to 0");
    check(s.relativeVelocity.getLength() < 20.0f,
          "camera position jump -> no extreme relativeVelocity");
}

static void testZeroDtNoChange()
{
    RainModel model;
    RainModelInput in;
    in.dt = 0.5f;
    in.targetIntensity = 6.0f;
    in.windFromDeg = 90.0f;
    in.windSpeedKts = 8.0f;
    in.cameraPos = irr::core::vector3df(1.0f, 2.0f, 3.0f);
    model.update(in);

    const RainModelState before = model.getState();

    in.dt = 0.0f;
    in.targetIntensity = 0.0f;
    in.windFromDeg = 270.0f;
    in.windSpeedKts = 50.0f;
    in.cameraPos = irr::core::vector3df(100.0f, 200.0f, 300.0f);
    const RainModelState& after = model.update(in);

    check(approx(after.intensity, before.intensity, 1e-6f), "dt=0 -> intensity unchanged");
    check(approx(after.density, before.density, 1e-6f), "dt=0 -> density unchanged");
    check(approx(after.fallSpeed, before.fallSpeed, 1e-6f), "dt=0 -> fallSpeed unchanged");
    check(approx(after.streakLength, before.streakLength, 1e-6f), "dt=0 -> streakLength unchanged");
    check(approx(after.windFlowVelocity.X, before.windFlowVelocity.X, 1e-6f), "dt=0 -> wind unchanged");
}

int main()
{
    testBoundsZeroAndTen();
    testMonotonicity();
    testTimestepIndependence();
    testWindDirection();
    testStationaryCamera();
    testCameraJumpReset();
    testZeroDtNoChange();

    if (g_failures > 0) {
        std::cerr << "test_rain_model: " << g_failures << " failure(s)\n";
        return 1;
    }
    std::cout << "test_rain_model: OK\n";
    return 0;
}
