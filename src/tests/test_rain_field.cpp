/*   Bridge Command 5.0 Ship Simulator
     Copyright (C) 2026 Bridge Command contributors

     This program is free software; you can redistribute it and/or modify
     it under the terms of the GNU General Public License version 2 as
     published by the Free Software Foundation.

     This program is distributed in the hope that it will be useful,
     but WITHOUT ANY WARRANTY; without even the implied warranty of
     MERCHANTABILITY Or FITNESS FOR A PARTICULAR PURPOSE.  See the
     GNU General Public License for more details.

     You should have received a copy of the GNU General Public License along
     with this program; if not, write to the Free Software Foundation, Inc.,
     51 Franklin Street, Fifth Floor, Boston, MA 02110-1301 USA. */

#include "../RainField.hpp"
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

static void testTintMapping()
{
    const irr::video::SColor ambient(255, 200, 100, 50);

    const RainTint full = RainField::computeTint(ambient, 1.0f);
    check(full.r == 200 && full.g == 100 && full.b == 50, "level 1 -> ambient colour unchanged");
    check(approx(full.scale, 1.0f), "level 1 -> scale 1");

    const RainTint half = RainField::computeTint(ambient, 0.5f);
    check(half.r < full.r && half.g < full.g && half.b < full.b, "level 0.5 -> darker than full");
    check(half.r > 0, "level 0.5 -> still visible");
    check(approx(half.scale, 0.625f), "level 0.5 -> scale 0.625");

    const RainTint night = RainField::computeTint(ambient, 0.0f);
    check(night.r < half.r && approx(night.scale, 0.25f), "level 0 -> night dimming");

    const RainTint clampedHigh = RainField::computeTint(ambient, 5.0f);
    check(clampedHigh.r == full.r && clampedHigh.g == full.g && clampedHigh.b == full.b,
          "level > 1 -> clamped to 1");
    const RainTint clampedLow = RainField::computeTint(ambient, -3.0f);
    check(clampedLow.r == night.r, "level < 0 -> clamped to 0");

    const irr::video::SColor darkAmbient(255, 20, 20, 20);
    const RainTint darkTint = RainField::computeTint(darkAmbient, 0.0f);
    check(darkTint.r < darkAmbient.getRed(), "night ambient stays strictly darker than source");
}

static void testAngularAndWidthHelpers()
{
    const irr::f32 angleDeg = 7.0f;
    const irr::f32 angleRad = angleDeg * irr::core::DEGTORAD;

    irr::f32 prev = 0.0f;
    for (irr::f32 dist = 2.0f; dist <= 30.0f; dist += 4.0f) {
        const irr::f32 len = RainField::maxStreakLengthForDistance(dist, angleRad);
        const irr::f32 expected = 2.0f * dist * std::tan(0.5f * angleRad);
        check(approx(len, expected, 1e-4f), "angular streak cap formula");
        check(len > prev, "angular streak cap grows with distance");
        prev = len;
    }
    check(RainField::maxStreakLengthForDistance(0.0f, angleRad) == 0.0f, "zero distance -> zero cap");
    check(approx(RainField::maxStreakLengthForDistance(10.0f, 100.0f),
                 RainField::maxStreakLengthForDistance(10.0f, 1.4f)),
          "extreme angle clamped to finite maximum");

    const irr::f32 mid = RainField::widthForDistance(10.0f, 1.8f, 1800.0f, 0.0032f, 0.075f);
    check(approx(mid, 0.01f, 1e-5f), "width proportional to distance");
    check(approx(RainField::widthForDistance(0.5f, 1.8f, 1800.0f, 0.0032f, 0.075f), 0.0032f),
          "tiny near width clamped to min");
    check(approx(RainField::widthForDistance(500.0f, 1.8f, 1800.0f, 0.0032f, 0.075f), 0.075f),
          "huge far width clamped to max");
    check(approx(RainField::widthForDistance(10.0f, 1.8f, 0.0f, 0.0032f, 0.075f), 0.0032f),
          "invalid pixels-per-radian falls back to min width");
}

static void testGustField()
{
    RainFieldParams p;
    const irr::core::vector3df pos(3.0f, 12.0f, -4.0f);
    const irr::core::vector3df a = RainField::gustOffset(pos, 1.0f, 10.0f, p);
    const irr::core::vector3df b = RainField::gustOffset(pos, 1.0f, 10.0f, p);
    check(a.X == b.X && a.Y == b.Y && a.Z == b.Z, "gust field deterministic");

    const irr::f32 windSpeed = 10.0f;
    const irr::f32 amp = p.gustAmplitude + windSpeed * p.gustWindFactor;
    check(std::sqrt(a.X * a.X + a.Z * a.Z) <= amp * 1.45f + 1e-4f, "gust horizontal magnitude bounded");
    check(std::fabs(a.Y) <= p.turbulenceAmplitude + 1e-4f, "gust vertical turbulence bounded");

    const irr::core::vector3df near = RainField::gustOffset(pos + irr::core::vector3df(0.001f, 0.0f, 0.0f), 1.0f, 10.0f, p);
    check(std::fabs(near.X - a.X) < 0.02f && std::fabs(near.Z - a.Z) < 0.02f, "gust field spatially smooth");

    const irr::core::vector3df later = RainField::gustOffset(pos, 2.0f, 10.0f, p);
    check(std::fabs(later.X - a.X) + std::fabs(later.Z - a.Z) > 1e-4f, "gust field evolves over time");

    const irr::core::vector3df calm = RainField::gustOffset(pos, 1.0f, 0.0f, p);
    check(std::fabs(calm.X) <= p.gustAmplitude * 1.45f + 1e-4f, "zero wind gust bounded by base amplitude");
}

static void testDensityFraction()
{
    RainFieldParams p;
    p.dropCount = 4000;
    p.maxSplashes = 0;

    RainField field(p);
    RainModelParams modelParams;
    RainFieldInput in;
    in.dt = 0.0f;
    in.time = 0.0f;
    in.cameraPos = irr::core::vector3df(0.0f, 20.0f, 0.0f);
    in.opacity = 0.6f;
    in.ambientLevel = 1.0f;
    in.hasWater = true;
    in.waterLevelY = 0.0f;

    irr::u32 previous = 0;
    const irr::f32 densities[] = {0.0f, 0.25f, 0.5f, 0.75f, 1.0f};
    for (int i = 0; i < 5; ++i) {
        in.density = densities[i];
        field.update(in, modelParams);
        const irr::u32 eligible = field.getEligibleDropCount();
        const irr::u32 expected = static_cast<irr::u32>(densities[i] * static_cast<irr::f32>(p.dropCount) + 0.5f);
        check(std::abs(static_cast<int>(eligible) - static_cast<int>(expected)) <= 2,
              "eligible drop count matches density fraction");
        check(eligible >= previous, "eligible drop count monotonic with density");
        check(field.getActiveDropCount() <= eligible, "rendered drops never exceed eligible drops");
        previous = eligible;
    }

    check(field.getActiveDropCount() > 0, "dense field renders visible drops");
}

static void testDtIndependence()
{
    RainFieldParams p;
    p.dropCount = 500;
    p.maxSplashes = 0;
    p.seed = 0x1234567u;
    p.gustAmplitude = 0.0f;
    p.turbulenceAmplitude = 0.0f;
    p.topAboveCamera = 100.0f;
    p.bottomBelowCamera = 100.0f;

    RainField coarse(p);
    RainField fine(p);
    RainModelParams modelParams;

    RainFieldInput in;
    in.time = 0.0f;
    in.density = 1.0f;
    in.opacity = 0.6f;
    in.dropVelocity = irr::core::vector3df(0.4f, -0.2f, 0.3f);
    in.cameraPos = irr::core::vector3df(0.0f, 0.0f, 0.0f);
    in.hasWater = false;

    // Initialise both fields with dt=0 so they start from identical drop positions.
    in.dt = 0.0f;
    coarse.update(in, modelParams);
    fine.update(in, modelParams);

    // Only compare drops that will not hit a recycling boundary during the test.
    const irr::f32 totalDt = 0.05f;
    const irr::f32 maxHorizontalStep =
        (std::fabs(in.dropVelocity.X) + std::fabs(in.dropVelocity.Z)) * totalDt + 0.01f;
    std::vector<bool> safe(p.dropCount, false);
    for (irr::u32 i = 0; i < p.dropCount; ++i) {
        const irr::core::vector3df pos = coarse.getDropPosition(i);
        const irr::f32 radius = coarse.isDropNearLayer(i) ? p.nearRadius : p.farRadius;
        const irr::f32 dx = pos.X - in.cameraPos.X;
        const irr::f32 dz = pos.Z - in.cameraPos.Z;
        const irr::f32 safeRadius = std::max(0.0f, radius - maxHorizontalStep);
        const bool insideRadius = (dx * dx + dz * dz) < safeRadius * safeRadius;
        const bool insideVertical = (pos.Y > -100.0f + 1.0f) && (pos.Y < 100.0f - 1.0f);
        safe[i] = insideRadius && insideVertical;
    }

    in.dt = totalDt;
    coarse.update(in, modelParams);

    in.dt = 0.01f;
    for (int i = 0; i < 5; ++i) {
        fine.update(in, modelParams);
    }

    irr::u32 compared = 0;
    irr::u32 mismatched = 0;
    for (irr::u32 i = 0; i < p.dropCount; ++i) {
        if (!safe[i]) {
            continue;
        }
        ++compared;
        const irr::core::vector3df diff = coarse.getDropPosition(i) - fine.getDropPosition(i);
        if (diff.getLength() > 1e-4f) {
            ++mismatched;
        }
    }
    check(compared > p.dropCount / 2u, "dt test compares a representative drop set");
    check(mismatched == 0, "drop advection independent of dt subdivision");
    check(coarse.getEligibleDropCount() == fine.getEligibleDropCount(), "eligible count independent of dt subdivision");
}

static void testRecycleBoundsAndSplashes()
{
    RainFieldParams p;
    p.dropCount = 2000;
    p.maxSplashes = 48;
    p.splashSpawnChance = 0.6f;
    p.seed = 0xABCDEF01u;

    RainField field(p);
    RainModelParams modelParams;

    RainFieldInput in;
    in.dt = 0.05f;
    in.density = 1.0f;
    in.opacity = 0.8f;
    in.dropVelocity = irr::core::vector3df(8.0f, -9.0f, 3.0f);
    in.cameraVelocity = irr::core::vector3df(2.0f, 0.0f, 0.0f);
    in.cameraPos = irr::core::vector3df(0.0f, 20.0f, 0.0f);
    in.hasWater = true;
    in.waterLevelY = 0.0f;
    in.ambientLevel = 0.9f;
    in.pixelsPerRadian = 1800.0f;

    bool everSplash = false;
    bool allInside = true;
    for (int step = 0; step < 240; ++step) {
        in.time += in.dt;
        in.cameraPos.X += 0.1f;
        if (step == 120) {
            // Simulate coordinate normalisation / large teleport
            in.cameraPos += irr::core::vector3df(1000.0f, 0.0f, -1000.0f);
        }
        field.update(in, modelParams);

        const irr::f32 bottom = field.getLastBottomY();
        const irr::f32 top = field.getLastTopY();
        for (irr::u32 i = 0; i < p.dropCount; ++i) {
            const irr::core::vector3df pos = field.getDropPosition(i);
            const irr::f32 dx = pos.X - in.cameraPos.X;
            const irr::f32 dz = pos.Z - in.cameraPos.Z;
            const irr::f32 radius = field.isDropNearLayer(i) ? p.nearRadius : p.farRadius;
            if (pos.Y < bottom - 1e-2f || pos.Y > top + 1e-2f || dx * dx + dz * dz > radius * radius + 1e-2f) {
                allInside = false;
                break;
            }
        }
        if (field.getActiveSplashCount() > 0) {
            everSplash = true;
        }
    }

    check(allInside, "all drops stay inside camera-following layer bounds");
    check(field.getActiveDropCount() > 0, "moving-camera field keeps rendering drops");
    check(everSplash, "water impacts produce visible splash rings");

    // Land / non-water surfaces should not receive splashes
    RainField dryField(p);
    RainFieldInput dryInput = in;
    dryInput.cameraPos = irr::core::vector3df(0.0f, 20.0f, 0.0f);
    dryInput.time = 0.0f;
    dryInput.isWaterAt = [](irr::f32, irr::f32) { return false; };
    bool drySplash = false;
    for (int step = 0; step < 120; ++step) {
        dryInput.time += dryInput.dt;
        dryField.update(dryInput, modelParams);
        if (dryField.getActiveSplashCount() > 0) {
            drySplash = true;
        }
    }
    check(!drySplash, "isWaterAt=false suppresses splashes");
}

static void testApplyOffset()
{
    RainFieldParams p;
    p.dropCount = 200;
    p.maxSplashes = 0;

    RainField field(p);
    RainModelParams modelParams;
    RainFieldInput in;
    in.dt = 0.0f;
    in.density = 1.0f;
    in.opacity = 0.8f;
    in.cameraPos = irr::core::vector3df(0.0f, 20.0f, 0.0f);
    in.hasWater = false;
    field.update(in, modelParams);

    const irr::core::vector3df before = field.getDropPosition(0);
    const irr::core::vector3df offset(100.0f, 0.0f, -50.0f);
    field.applyOffset(offset.X, offset.Y, offset.Z);
    in.cameraPos += offset;
    field.update(in, modelParams);

    const irr::core::vector3df after = field.getDropPosition(0);
    check((after - (before + offset)).getLength() < 1e-4f,
          "applyOffset moves field with normalised world coordinates");
    check(field.getActiveDropCount() > 0, "offset field remains renderable");
}

static void testBillboardGeometryAndTopDown()
{
    RainFieldParams p;
    p.dropCount = 1500;
    p.maxSplashes = 0;
    p.maxStreakAngleDeg = 7.0f;
    p.seed = 0x77777777u;

    RainField field(p);
    RainModelParams modelParams;

    RainFieldInput in;
    in.dt = 0.05f;
    in.time = 0.0f;
    in.density = 1.0f;
    in.opacity = 0.85f;
    in.dropVelocity = irr::core::vector3df(0.0f, -9.0f, 0.0f);
    in.cameraPos = irr::core::vector3df(0.0f, 30.0f, 0.0f);
    in.cameraUp = irr::core::vector3df(0.0f, 1.0f, 0.0f); // looking straight down over the field
    in.pixelsPerRadian = 1800.0f;
    in.hasWater = true;
    in.waterLevelY = 0.0f;
    in.ambientLevel = 1.0f;

    field.update(in, modelParams);

    check(field.getActiveDropCount() > 0, "top-down view keeps rain draws visible");

    const irr::f32 maxAngleRad = p.maxStreakAngleDeg * irr::core::DEGTORAD;
    const std::vector<irr::video::S3DVertex>& verts = field.getRainVertices();
    bool geometryOk = true;
    for (irr::u32 i = 0; i < field.getActiveDropCount(); ++i) {
        const irr::u32 base = i * 4;
        const irr::core::vector3df v0 = verts[base + 0].Pos;
        const irr::core::vector3df v1 = verts[base + 1].Pos;
        const irr::core::vector3df v2 = verts[base + 2].Pos;
        const irr::core::vector3df center = (v2 + v0) * 0.5f;
        const irr::f32 fullLength = (v2 - v1).getLength();
        const irr::f32 fullWidth = (v1 - v0).getLength();
        const irr::f32 dist = (center - in.cameraPos).getLength();
        const irr::f32 cap = RainField::maxStreakLengthForDistance(dist, maxAngleRad);

        if (fullLength <= 0.0f || fullLength > cap + 1e-4f) {
            geometryOk = false;
            break;
        }
        if (fullWidth <= 0.0f || fullWidth > p.maxWidthWorld * 2.5f + 1e-4f) {
            geometryOk = false;
            break;
        }
        const irr::video::SColor c = verts[base + 0].Color;
        if (c.getAlpha() == 0) {
            geometryOk = false;
            break;
        }
    }
    check(geometryOk, "rain quads respect angular length cap and screen-space width");
}

static void testStormScalingAboveFive()
{
    RainFieldParams p;
    p.maxSplashes = 0;
    p.seed = 0x2468ACE1u;
    check(p.dropCount == 22500u, "default field pool holds 22.5k drops for the 1.5x storm scale");
    check(p.nearWidthPixels > 4.0f && p.farWidthPixels > 2.5f,
          "default field widths carry the 1.5x scale");

    RainModel atFive;
    RainModel atTen;
    RainModelInput modelIn;
    modelIn.dt = 0.5f;
    modelIn.targetIntensity = 5.0f;
    for (int i = 0; i < 40; ++i) {
        atFive.update(modelIn);
    }
    modelIn.targetIntensity = 10.0f;
    for (int i = 0; i < 40; ++i) {
        atTen.update(modelIn);
    }
    const RainModelState& s5 = atFive.getState();
    const RainModelState& s10 = atTen.getState();

    RainField field5(p);
    RainField field10(p);
    RainFieldInput in;
    in.dt = 0.0f;
    in.time = 0.0f;
    in.cameraPos = irr::core::vector3df(0.0f, 20.0f, 0.0f);
    in.opacity = s5.opacity;
    in.pixelsPerRadian = 500.0f;
    in.hasWater = false;

    in.density = s5.density;
    in.intensityScale = s5.effectScale;
    field5.update(in, atFive.getParams());

    in.density = s10.density;
    in.intensityScale = s10.effectScale;
    field10.update(in, atTen.getParams());

    check(field5.getEligibleDropCount() > 14700u && field5.getEligibleDropCount() <= 15300u,
          "level 5 activates about 15k drops");
    check(field10.getEligibleDropCount() == 22500u,
          "level 10 activates the full 22.5k pool");
    check(field10.getActiveDropCount() > field5.getActiveDropCount(),
          "level 10 renders more drops than level 5");
    check(field10.getActiveDropCount() > static_cast<irr::u32>(field5.getActiveDropCount() * 1.30f),
          "level 10 noticeably increases rendered drop count");

    // Storm width growth at fixed drop set: same seed/state, only intensityScale differs.
    RainFieldParams wp;
    wp.dropCount = 1500;
    wp.maxSplashes = 0;
    wp.seed = 0x13579BDFu;
    RainField widthAtFive(wp);
    RainField widthAtTen(wp);

    const RainModelParams modelParams;
    RainFieldInput win;
    win.dt = 0.0f;
    win.cameraPos = irr::core::vector3df(0.0f, 20.0f, 0.0f);
    win.density = 1.0f;
    win.opacity = 0.9f;
    win.pixelsPerRadian = 500.0f;
    win.hasWater = false;

    win.intensityScale = 1.0f;
    widthAtFive.update(win, modelParams);
    win.intensityScale = 1.5f;
    widthAtTen.update(win, modelParams);

    check(widthAtFive.getActiveDropCount() > 0 &&
          widthAtFive.getActiveDropCount() == widthAtTen.getActiveDropCount(),
          "storm width test has matching rendered drops");
    if (widthAtFive.getActiveDropCount() > 0) {
        const std::vector<irr::video::S3DVertex>& v5 = widthAtFive.getRainVertices();
        const std::vector<irr::video::S3DVertex>& v10 = widthAtTen.getRainVertices();
        const irr::f32 w5 = (v5[1].Pos - v5[0].Pos).getLength();
        const irr::f32 w10 = (v10[1].Pos - v10[0].Pos).getLength();
        check(w10 > w5 * 1.05f && w10 < w5 * 1.30f,
              "storm intensity widens streaks beyond level 5");
    }
}

int main()
{
    testTintMapping();
    testAngularAndWidthHelpers();
    testGustField();
    testDensityFraction();
    testDtIndependence();
    testRecycleBoundsAndSplashes();
    testApplyOffset();
    testBillboardGeometryAndTopDown();
    testStormScalingAboveFive();

    if (g_failures > 0) {
        std::cerr << "test_rain_field: " << g_failures << " failure(s)\n";
        return 1;
    }
    std::cout << "test_rain_field: OK\n";
    return 0;
}
