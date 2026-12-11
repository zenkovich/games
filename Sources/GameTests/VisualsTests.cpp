#include "o2/stdafx.h"
#include <gtest/gtest.h>

#include "Platform/Device.h"
#include "Render/SceneLighting.h"
#include "Render/SoftParticlesPass.h"

using namespace o2;

TEST(SoftParticles, FlipbookPlaysOverTheLife)
{
    EXPECT_EQ(SoftParticlesPass::PickFrame(16, 0.0f, false, 0.0f, 1.0f, 0.0f), 0);
    EXPECT_EQ(SoftParticlesPass::PickFrame(16, 0.0f, false, 0.5f, 1.0f, 0.0f), 8);
    EXPECT_EQ(SoftParticlesPass::PickFrame(16, 0.0f, false, 1.0f, 1.0f, 0.0f), 15);
    EXPECT_EQ(SoftParticlesPass::PickFrame(1, 20.0f, true, 0.7f, 1.0f, 0.9f), 0);
}

TEST(SoftParticles, FlipbookLoopsByFrameRate)
{
    EXPECT_EQ(SoftParticlesPass::PickFrame(4, 10.0f, false, 0.25f, 2.0f, 0.0f), 2);
    EXPECT_EQ(SoftParticlesPass::PickFrame(4, 10.0f, false, 0.45f, 2.0f, 0.0f), 0);
    EXPECT_EQ(SoftParticlesPass::PickFrame(4, 10.0f, true, 0.0f, 2.0f, 0.5f), 2);
}

TEST(SoftParticles, FlipbookKeepsOneFrame)
{
    EXPECT_EQ(SoftParticlesPass::PickFrame(4, -1.0f, true, 0.3f, 1.0f, 0.99f), 3);
    EXPECT_EQ(SoftParticlesPass::PickFrame(4, -1.0f, true, 0.9f, 1.0f, 0.99f), 3);
    EXPECT_EQ(SoftParticlesPass::PickFrame(4, -1.0f, false, 0.9f, 1.0f, 0.99f), 0);
}

TEST(SceneLighting, BigFlashSendsShockwave)
{
    SceneLighting::Shockwave waves[SceneLighting::maxShockwaves];
    int before = SceneLighting::CollectShockwaves(waves, SceneLighting::maxShockwaves);

    SceneLighting::AddFlash(Vec3F(100.0f, 200.0f, 50.0f), 50.0f, Color4::White(), 1.0f, 0.3f);
    EXPECT_EQ(SceneLighting::CollectShockwaves(waves, SceneLighting::maxShockwaves), before);

    SceneLighting::AddFlash(Vec3F(100.0f, 200.0f, 50.0f), 400.0f, Color4::White(), 1.0f, 0.3f);
    int count = SceneLighting::CollectShockwaves(waves, SceneLighting::maxShockwaves);
    ASSERT_GE(count, 1);

    bool found = false;
    for (int i = 0; i < count; i++)
        found |= waves[i].position == Vec3F(100.0f, 200.0f, 50.0f) && waves[i].radius > 200.0f;

    EXPECT_TRUE(found);
}

TEST(SceneLighting, FireLightsComeAfterFlashes)
{
    SceneLighting::SetFireLights({ Vec3F(1.0f, 0.0f, 0.0f), Vec3F(2.0f, 0.0f, 0.0f) }, 300.0f, Color4::White(), 1.0f);

    SceneLighting::Glow glows[SceneLighting::maxGlows];
    int count = SceneLighting::CollectGlows(glows, SceneLighting::maxGlows);
    ASSERT_GE(count, 1);
    EXPECT_LE(count, SceneLighting::maxGlows);
    EXPECT_LT(glows[count - 1].start, 0.0f);
    for (int i = 1; i < count; i++)
        EXPECT_FALSE(glows[i - 1].start < 0.0f && glows[i].start >= 0.0f);

    SceneLighting::SetFireLights({}, 300.0f, Color4::White(), 1.0f);
}

TEST(SceneLighting, RenderScaleNeverGoesBelowHalf)
{
    int quality = SceneLighting::GetQuality();
    SceneLighting::SetQuality(0);
    SceneLighting::SetHeatRelief(1);

    EXPECT_GE(SceneLighting::GetRenderScale(Vec2I(8000, 16000)), SceneLighting::minRenderScale);

    SceneLighting::SetRenderScaleOverride(0.3f);
    EXPECT_GE(SceneLighting::GetRenderScale(Vec2I(1080, 2400)), SceneLighting::minRenderScale);

    SceneLighting::SetRenderScaleOverride(0.0f);
    SceneLighting::SetHeatRelief(0);
    SceneLighting::SetQuality(quality);
}

TEST(Device, HighHeadroomIsSeriousWhateverTheStatus)
{
    EXPECT_EQ(Device::ThermalStateOf(0, NAN, 0), 0);
    EXPECT_EQ(Device::ThermalStateOf(1, 0.5f, 0), 1);
    EXPECT_EQ(Device::ThermalStateOf(0, 0.84f, 0), 0);
    EXPECT_EQ(Device::ThermalStateOf(0, Device::seriousHeadroom, 0), 2);
    EXPECT_EQ(Device::ThermalStateOf(1, 1.2f, 1), 2);
    EXPECT_EQ(Device::ThermalStateOf(2, NAN, 0), 2);
    EXPECT_EQ(Device::ThermalStateOf(5, 0.1f, 0), 3);
}

TEST(Device, SeriousHeadroomHoldsTillThePhoneCools)
{
    int state = Device::ThermalStateOf(0, 0.86f, 0);
    EXPECT_EQ(state, 2);
    state = Device::ThermalStateOf(0, 0.80f, state);
    EXPECT_EQ(state, 2);
    state = Device::ThermalStateOf(0, 0.84f, state);
    EXPECT_EQ(state, 2);
    state = Device::ThermalStateOf(0, 0.77f, state);
    EXPECT_EQ(state, 0);
    EXPECT_EQ(Device::ThermalStateOf(0, 0.80f, state), 0);
    EXPECT_EQ(Device::ThermalStateOf(0, NAN, 2), 0);
}
