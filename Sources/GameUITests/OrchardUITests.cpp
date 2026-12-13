#include "o2/stdafx.h"
#include <gtest/gtest.h>
#include "o2/Application/Application.h"
#include "o2/Application/Input.h"
#include "o2/Application/VKCodes.h"
#include "o2/Assets/Assets.h"
#include "o2/Scene/Scene.h"
#include "o2/Scripts/ScriptEngine.h"
#include "o2/Utils/Test/AppTestDriver.h"

using namespace o2;

class OrchardUI: public ::testing::Test
{
protected:
    void SetUp() override
    {
        o2Application.SetWindowSize(Vec2I(486,864));
        o2Scene.Load(o2Assets.GetBuiltAssetsPath() + "Orchard.scn");
        AppTestDriver::PumpFrames(12);
    }

    void TearDown() override
    {
        o2Scene.Clear();
        o2Scene.UpdateDestroyingEntities();
        AppTestDriver::PumpFrames(3);
    }

    float Measure(const String& code) { return o2Scripts.Eval(code).ToNumber(); }
};

TEST_F(OrchardUI, PlayOnMac)
{
    ASSERT_TRUE(o2Scene.FindActor("Orchard/Gardens"));
    ASSERT_TRUE(o2Scene.FindActor("Orchard/Farm crew/Sahur/Sahur/Upper/Forearm/LeftHand/Prop"));
    auto camera = o2Scene.FindActor("Orchard Camera");
    ASSERT_TRUE(camera);
    EXPECT_LT(camera->transform->GetPosition().z, 600);
    AppTestDriver::SaveScreenshot("../../Work/ScreenShots/00-face.png");
    AppTestDriver::Wait(1.93f);
    AppTestDriver::SaveScreenshot("../../Work/ScreenShots/00-full.png");
    AppTestDriver::Wait(1.78f);
    EXPECT_NEAR(camera->transform->GetPosition().z, 2353, .1f);
    AppTestDriver::SaveScreenshot("../../Work/ScreenShots/01-mac.png");
    AppTestDriver::PressCursor(Vec2F(0, -210));
    AppTestDriver::PumpFrames(3);
    AppTestDriver::MoveCursor(Vec2F(-76, -144));
    AppTestDriver::Wait(.64f);
    AppTestDriver::ReleaseCursor();
    AppTestDriver::Wait(.28f);
    EXPECT_LT(Measure("orchard._team[0].x"), -100);
    EXPECT_GT(Measure("orchard._picked"), 0);
    AppTestDriver::SaveScreenshot("../../Work/ScreenShots/02-mac.png");
    o2Input.OnKeyPressed(VK_D);
    AppTestDriver::Wait(.34f);
    o2Input.OnKeyReleased(VK_D);
    o2Input.OnKeyPressed(VK_W);
    AppTestDriver::Wait(.8f);
    o2Input.OnKeyReleased(VK_W);
    AppTestDriver::Wait(1.4f);
    EXPECT_GT(Measure("orchard._money"), 0);
    o2Scripts.Eval("orchard._money=438");
    for (int i : {0,1,2,0,1,2})
    {
        AppTestDriver::Click(Vec2F(154.f*(i-1), -357));
        AppTestDriver::PumpFrames(5);
    }
    EXPECT_EQ(Measure("orchard._stages.reduce((a,b)=>a+b)"),6);
    AppTestDriver::Wait(2.4f);
    AppTestDriver::SaveScreenshot("../../Work/ScreenShots/03-mac.png");
    o2Scripts.Eval("for(let i=0;i<500;++i) orchard.Update(.04)");
    AppTestDriver::PumpFrames(5);
    ASSERT_TRUE(Measure("+orchard._won"));
    AppTestDriver::SaveScreenshot("../../Work/ScreenShots/04-mac.png");
    AppTestDriver::Click(Vec2F(0, -69));
    AppTestDriver::PumpFrames(5);
    EXPECT_EQ(Measure("+orchard._won"), 0);
}

TEST_F(OrchardUI, TapBetweenFrames)
{
    auto tap = [](Vec2F point) {
        o2Input.OnCursorPressed(point, 73);
        o2Input.OnCursorReleased(73);
        AppTestDriver::PumpFrames(4);
    };
    auto camera = o2Scene.FindActor("Orchard Camera");
    ASSERT_TRUE(camera);
    EXPECT_LT(camera->transform->GetPosition().z, 600);
    tap(Vec2F(-124,46));
    EXPECT_NEAR(camera->transform->GetPosition().z, 2353, .1f);
    AppTestDriver::Wait(.91f);
    EXPECT_GT(Measure("orchard._picked"), 0);
    tap(Vec2F(-25,160));
    AppTestDriver::Wait(1.9f);
    EXPECT_GT(Measure("orchard._money"), 0);
    o2Scripts.Eval("orchard._money=100");
    tap(Vec2F(-154,-357));
    EXPECT_EQ(Measure("orchard._money"), 76);
    EXPECT_EQ(Measure("orchard._stages[0]"), 1);
}
