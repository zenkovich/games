#include "o2/stdafx.h"
#include <gtest/gtest.h>

#include "CameraTestHelpers.h"

using namespace o2;

using namespace CameraTestHelpers;

TEST(SlowMotion, TheSlowestRequestWinsAndShortensTheFixedStep)
{
    SlowMotionGuard guard;
    int normalFixed = o2Integration.fixedFPS;

    SlowMotion::Set("a", 0.5f);
    SlowMotion::Set("b", 0.25f);
    Settle(0.25f);

    EXPECT_NEAR(SlowMotion::GetScale(), 0.25f, 0.01f);
    EXPECT_GT(Integration::forcedFrameDeltaTime, 0.0f);
    EXPECT_EQ(o2Integration.fixedFPS, normalFixed*4);

    SlowMotion::Set("b", 1.0f);
    Settle(0.5f);
    EXPECT_NEAR(SlowMotion::GetScale(), 0.5f, 0.01f);

    SlowMotion::Reset();
    Settle(1.0f);
    EXPECT_FLOAT_EQ(SlowMotion::GetScale(), 1.0f);
    EXPECT_EQ(Integration::forcedFrameDeltaTime, 0.0f);
    EXPECT_EQ(o2Integration.fixedFPS, normalFixed);
}

// A recording's fixed delta lasts every frame at the normal speed too, not only the slowed ones
TEST(SlowMotion, AFixedDeltaHoldsTheNormalSpeedFrames)
{
    SlowMotionGuard guard;
    SlowMotion::SetFixedDelta(1.0f/30.0f);
    Settle(1.0f);
    EXPECT_FLOAT_EQ(Integration::forcedFrameDeltaTime, 1.0f/30.0f);

    SlowMotion::SetFixedDelta(0.0f);
    Settle(1.0f);
    EXPECT_EQ(Integration::forcedFrameDeltaTime, 0.0f);
}

TEST(SlowMotion, PauseKeepsTheFixedStepBounded)
{
    SlowMotionGuard guard;
    int normalFixed = o2Integration.fixedFPS;

    SlowMotion::Set("pause", 0.001f);
    Settle(0.001f);

    EXPECT_LT(SlowMotion::GetScale(), 0.01f);
    EXPECT_LE(o2Integration.fixedFPS, normalFixed*12);
}
