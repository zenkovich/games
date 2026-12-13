#include "o2/stdafx.h"
#include <gtest/gtest.h>

#include "OrchardView.h"
#include "Scene/SceneTestHelpers.h"
#include "o2/Assets/Assets.h"
#include "o2/Scene/Scene.h"
#include "o2/Scripts/ScriptEngine.h"
#include "o2/Utils/FileSystem/FileSystem.h"

using namespace o2;

TEST(OrchardScene, GenerateBootstrap)
{
    SceneCleanGuard guard;
    CreateOrchardScene();
    o2Scene.UpdateAddedEntities();
    ASSERT_TRUE(o2Scene.FindActor("Orchard"));
    auto file = o2Assets.GetAssetsPath() + "Orchard.scn";
    if (!o2FileSystem.IsFileExist(file))
        o2Scene.Save(file);
    ASSERT_TRUE(o2FileSystem.IsFileExist(file));
}

class OrchardRules: public ::testing::Test
{
protected:
    SceneCleanGuard guard;

    void SetUp() override
    {
        CreateOrchardScene();
        TickFrames(2, .02f);
    }

    int Run(const String& body)
    {
        auto result = o2Scripts.Eval(String("((g, tick) => {") + body +
            "})(orchard, n => { for (let i=0; i<n; ++i) orchard.Update(.025); })");
        EXPECT_EQ(result.GetValueType(), ScriptValue::ValueType::Number);
        return result.GetValue<int>();
    }
};

TEST_F(OrchardRules, SahurTurnsBackToCameraAtRest)
{
    EXPECT_EQ(Run("g._x=1; tick(12); return +(g._team[0].facing > 1.4);"), 1);
    EXPECT_EQ(Run(R"(
        const hero = g._team[0];
        const x = hero.x, y = hero.y;
        g._x = 0; tick(60);
        return +(Math.abs(Math.sin(hero.facing/2)) < .001 && hero.x === x && hero.y === y);
    )"), 1);
}

TEST_F(OrchardRules, ManualSaleAndRegrowth)
{
    EXPECT_EQ(Run(R"(
        g._x = -1; g._y = 1; tick(22);
        g._x = 0; g._y = 0; tick(30);
        return g._team[0].load.length;
    )"), 6);
    EXPECT_EQ(Run("return g._money"), 0);
    EXPECT_EQ(Run(R"(
        g._x = 1; tick(11); g._x = 0; g._y = 1; tick(30); g._y = 0;
        tick(240); return +(g._money > 0 && g._money === g._sales*3 &&
          !g._team[0].load.length && g._crops.slice(0,24).every(c => c.ready <= g._time));
    )"), 1);
}

TEST_F(OrchardRules, NoOverdraftOrDoublePurchase)
{
    EXPECT_EQ(Run("g.buy(2); return g._stages[2]"), 0);
    EXPECT_EQ(Run("g._money = 100; g.buy(0); g.buy(0); g.buy(0); return g._money"), 28);
    EXPECT_EQ(Run("tick(40); return g._crops.filter(c => c.ready <= g._time).length"), 48);
}

TEST_F(OrchardRules, FullCrewCompletesOrderAndContinues)
{
    EXPECT_EQ(Run(R"(
        g._money = 438;
        for (const item of [1,0,2,0,1,2]) g.buy(item);
        tick(1300);
        return +(g._won && g._team.slice(1).every(t=>t.delivered > 0));
    )"), 1);
    EXPECT_EQ(Run(R"(
        const count = g._sales;
        g._won = false; tick(1600);
        return +(g._sales > count && !g._won && g._money === g._revenue &&
                 g._picked === g._sales + g._stock.length + g._team.reduce((n,u)=>n+u.load.length,0));
    )"), 1);
}
