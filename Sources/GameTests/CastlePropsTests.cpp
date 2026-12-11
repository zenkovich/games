#include "o2/stdafx.h"
#include <gtest/gtest.h>

#include "CastleTestHelpers.h"

using namespace CastleTestHelpers;

// The loose props keep out of the walls and apart from each other, and a castle built anew counts them from zero
TEST(CastleProps, LoosePropsKeepClearOfWallsAndEachOther)
{
    const char* plan =
        "stage=0,layout=tower,role=main,width=6,wall=stone|stage=1,layout=house,role=main,width=9,wall=planks";
    CastleFixture fixture(plan, true);
    Castle& castle = *fixture.castle;
    auto model = UnitBoxModel();
    Vec3F scale(40.0f, 40.0f, 40.0f);

    // Inside the lowest piece of the tower: taken
    int lowest = -1;
    float lowestZ = FLT_MAX;
    for (int i = 0; i < castle.GetPieceSlots(); i++)
    {
        if (castle.IsPieceAlive(i) && castle.GetPieceStage(i) == 0 && castle.GetPiecePosition(i).z < lowestZ)
        {
            lowestZ = castle.GetPiecePosition(i).z;
            lowest = i;
        }
    }

    ASSERT_GE(lowest, 0);
    Vec3F wall = castle.GetPiecePosition(lowest);
    wall.z = castle.GetGroundHeight(wall.x, wall.y);
    EXPECT_FALSE(castle.IsPropSpotFree(model.Get(), wall, 0.0f, scale));
    EXPECT_FALSE(castle.AddLooseProp(model.Get(), wall, 0.0f, scale));

    // Out on the field before the castle: free, then taken by the prop put there and too near it beside
    auto groundAt = [&](float x, float y) { return Vec3F(x, y, castle.GetGroundHeight(x, y)); };
    float x = castle.GetStageCenterX(0), y = castle.GetStageFront(0) - 700.0f;
    EXPECT_TRUE(castle.AddLooseProp(model.Get(), groundAt(x, y), 0.3f, scale));
    EXPECT_FALSE(castle.AddLooseProp(model.Get(), groundAt(x, y), 0.0f, scale));
    EXPECT_FALSE(castle.AddLooseProp(model.Get(), groundAt(x + 30.0f, y), 0.0f, scale));
    EXPECT_TRUE(castle.AddLooseProp(model.Get(), groundAt(x + 120.0f, y), 0.0f, scale));

    rapidjson::Document audit = ParseAudit(castle);
    ASSERT_TRUE(audit.IsObject());
    EXPECT_EQ(audit["count"].GetInt(), 2);
    EXPECT_EQ(audit["inPieces"].GetInt(), 0);
    EXPECT_EQ(audit["pressed"].GetInt(), 0);

    // At the cap no more; a new build of the castle takes the old ones away and counts anew
    castle.maxLooseProps = 2;
    EXPECT_FALSE(castle.AddLooseProp(model.Get(), groundAt(x - 200.0f, y), 0.0f, scale));
    castle.BuildLevel(5, plan);
    EXPECT_EQ(ParseAudit(castle)["count"].GetInt(), 0);
    EXPECT_TRUE(castle.AddLooseProp(model.Get(), groundAt(x - 200.0f, y), 0.0f, scale));
}
