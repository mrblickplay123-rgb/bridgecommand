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
    check(s10.fallSpeed > 16.5f && s10.fallSpeed <= 17.26f, "intensity 10 -> fallSpeed ~17.25 m/s");
    check(s10.opacity > 0.95f && s10.opacity <= 1.0f, "intensity 10 -> full storm opacity");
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

static void testWind270TiltsPlusX()
{
    RainModel model;
    RainModelInput in;
    in.dt = 0.25f;
    in.targetIntensity = 5.0f;
    in.windFromDeg = 270.0f;
    in.windSpeedKts = 15.0f;
    in.cameraPos = irr::core::vector3df(0.0f, 0.0f, 0.0f);

    for (int i = 0; i < 20; ++i) {
        model.update(in);
    }

    const RainModelState& s = model.getState();
    check(s.relativeVelocity.X > 0.0f, "wind 270 stationary cam -> tilt +X");
    check(s.relativeVelocity.Y < 0.0f, "wind 270 stationary cam -> falling down");
    check(approx(s.relativeVelocity.Z, 0.0f, 1e-3f), "wind 270 stationary cam -> Z=0");
}

static void testMovingShip15KtsNoWind()
{
    RainModel model;
    RainModelInput in;
    in.dt = 0.05f;
    in.targetIntensity = 6.0f;
    in.windFromDeg = 0.0f;
    in.windSpeedKts = 0.0f;

    const irr::f32 speedMps = 15.0f * KTS_TO_MPS;
    for (int i = 0; i < 60; ++i) {
        in.cameraPos = irr::core::vector3df(0.0f, 0.0f, speedMps * in.dt * static_cast<irr::f32>(i));
        model.update(in);
    }

    const RainModelState& s = model.getState();
    check(approx(s.cameraVelocity.Z, speedMps, 0.2f), "15 kts ship -> cameraVelocity.Z ~ 15 kts");
    check(s.relativeVelocity.Z < -speedMps * 0.9f, "15 kts ship no wind -> rain trails backwards (-Z)");
    check(s.relativeVelocity.Y < 0.0f, "15 kts ship no wind -> falling down");
}

static void testExtremeStormClamping()
{
    RainModel model;
    RainModelInput in;
    in.dt = 0.05f;
    in.targetIntensity = 10.0f;
    in.windFromDeg = 270.0f;
    in.windSpeedKts = 80.0f; // extreme storm

    const irr::f32 shipSpeed = 30.0f * KTS_TO_MPS;
    for (int i = 0; i < 60; ++i) {
        in.cameraPos = irr::core::vector3df(-shipSpeed * in.dt * static_cast<irr::f32>(i), 0.0f, 0.0f);
        model.update(in);
    }

    const RainModelState& s = model.getState();
    const RainModelParams& p = model.getParams();
    check(s.relativeVelocity.getLength() <= p.maxRelativeSpeedMps + 1e-3f,
          "extreme storm + 30 kts -> relative speed clamped");
    const irr::f32 horiz = std::sqrt(s.relativeVelocity.X * s.relativeVelocity.X +
                                     s.relativeVelocity.Z * s.relativeVelocity.Z);
    check(horiz <= std::fabs(s.relativeVelocity.Y) * p.maxTiltRatio + 1e-2f,
          "extreme storm + 30 kts -> tilt ratio clamped");
}

static void testContinuityLowAndHigh()
{
    RainModel lowModel;
    RainModel highModel;
    RainModelInput in;
    in.dt = 0.5f;

    in.targetIntensity = 0.5f;
    for (int i = 0; i < 40; ++i) {
        lowModel.update(in);
    }
    in.targetIntensity = 10.0f;
    for (int i = 0; i < 40; ++i) {
        highModel.update(in);
    }

    const RainModelState& low = lowModel.getState();
    const RainModelState& high = highModel.getState();
    check(low.active && low.density > 0.05f && low.density < 0.20f,
          "intensity 0.5 -> active and sparse");
    check(high.active && high.density > 0.98f && high.opacity > 0.85f && high.opacity <= 1.0f,
          "intensity 10.0 -> maximum storm density and opacity");
}

static void testSaturationAroundFive()
{
    const RainModelParams defaultParams;
    check(approx(RainModel::normalizeIntensity(0.0f, defaultParams), 0.0f),
          "level 0 -> normalized 0");
    check(approx(RainModel::normalizeIntensity(2.5f, defaultParams), 0.5f),
          "level 2.5 -> normalized 0.5");
    check(approx(RainModel::normalizeIntensity(5.0f, defaultParams), 1.0f),
          "level 5 -> normalized 1 (former full storm)");
    check(approx(RainModel::normalizeIntensity(7.5f, defaultParams), 1.25f),
          "level 7.5 -> normalized 1.25 (keeps growing)");
    check(approx(RainModel::normalizeIntensity(10.0f, defaultParams), 1.5f),
          "level 10 -> normalized 1.5 (max storm growth)");

    RainModel atFive;
    RainModel atTen;
    RainModelInput in;
    in.dt = 0.5f;
    in.targetIntensity = 5.0f;
    for (int i = 0; i < 40; ++i) {
        atFive.update(in);
    }
    in.targetIntensity = 10.0f;
    for (int i = 0; i < 40; ++i) {
        atTen.update(in);
    }

    const RainModelState& s5 = atFive.getState();
    const RainModelState& s10 = atTen.getState();
    check(approx(s5.effectScale, 1.0f) && approx(s10.effectScale, 1.5f),
          "effect scale follows normalized intensity 1.0 -> 1.5");
    check(approx(s5.density, 0.6667f, 0.01f),
          "level 5 activates 15k of 22.5k drops (1.5x previous count)");
    check(approx(s5.opacity, 1.0f, 0.01f),
          "level 5 reaches full alpha after the 1.5x opacity boost");
    check(approx(s5.fallSpeed, 13.5f, 0.01f),
          "level 5 matches 1.5x former max fall speed");
    check(s10.density > s5.density + 0.30f && approx(s10.density, 1.0f, 0.01f),
          "level 10 increases density to all 22.5k drops");
    check(s10.opacity >= s5.opacity - 1e-4f && approx(s10.opacity, 1.0f, 0.01f),
          "level 10 keeps maximum opacity");
    check(s10.fallSpeed > s5.fallSpeed && approx(s10.fallSpeed, 17.25f, 0.01f),
          "level 10 increases fall speed beyond level 5");
}

static void testMidIntensityVisibility()
{
    RainModel model;
    RainModelInput in;
    in.dt = 0.5f;
    in.targetIntensity = 5.0f;
    for (int i = 0; i < 40; ++i) {
        model.update(in);
    }
    const RainModelState& mid = model.getState();
    check(mid.density > 0.50f, "mid intensity keeps at least half the drops eligible");
    check(mid.opacity > 0.45f, "mid intensity has readable streak opacity");

    in.targetIntensity = 3.0f;
    for (int i = 0; i < 40; ++i) {
        model.update(in);
    }
    const RainModelState& lowMid = model.getState();
    check(lowMid.density > 0.30f, "low-mid intensity still has substantial drop density");
    check(lowMid.opacity > 0.35f, "low-mid intensity remains visible");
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
    testWind270TiltsPlusX();
    testMovingShip15KtsNoWind();
    testExtremeStormClamping();
    testContinuityLowAndHigh();
    testMidIntensityVisibility();
    testSaturationAroundFive();

    if (g_failures > 0) {
        std::cerr << "test_rain_model: " << g_failures << " failure(s)\n";
        return 1;
    }
    std::cout << "test_rain_model: OK\n";
    return 0;
}
