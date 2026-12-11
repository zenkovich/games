#include "o2/stdafx.h"
#include <gtest/gtest.h>

#include "CastleTestHelpers.h"
#include "Render/SceneLighting.h"

using namespace CastleTestHelpers;

// Everything standing takes damage from the start: a later stage waits asleep, not static, and counts hits early
TEST(CastleStages, LaterStagesTakeDamageFromTheStart)
{
    CastleFixture fixture(kTwoStages);
    Castle& castle = *fixture.castle;
    ASSERT_EQ(castle.GetStagesCount(), 2);
    castle.SetFocusStage(0);

    EXPECT_EQ(fixture.CountType(1, b3_staticBody), 0);
    EXPECT_GT(fixture.CountType(1, b3_dynamicBody), 20);
    EXPECT_EQ(castle.GetAwakeBodies(), 0);

    Vec3F middle(castle.GetStageCenterX(1), (castle.GetStageFront(1) + castle.GetStageBack(1))*0.5f, 150.0f);
    castle.ExplodeAt(middle.x, middle.y, middle.z, 400.0f, 1000.0f, 50.0f);
    fixture.Step(30);
    EXPECT_GT(castle.GetStageDestruction(1), 0.1f);
    EXPECT_GT(castle.GetStageProgress(1, 0.4f), 0.2f);

    // Taken out of its turn, it falls and freezes all the same; only the shards of its windows fly on and expire
    castle.CollapseStage(1);
    fixture.Step((int)((castle.rubbleSettle + 0.5f)*60.0f));
    EXPECT_LE(fixture.CountType(1, b3_dynamicBody), castle.GetShardsCount());
    EXPECT_GT(castle.GetRubbleCount(), 5);
}

// A taken stage slumps and freezes: its pieces end static, counted as rubble, the stage beyond untouched
TEST(CastleStages, TakenStageFreezesIntoRubble)
{
    CastleFixture fixture(kTwoStages);
    Castle& castle = *fixture.castle;
    castle.SetFocusStage(0);
    int pieces = castle.GetPiecesCount();

    float wait = castle.CollapseStage(0);
    EXPECT_GT(wait, 0.0f);
    EXPECT_EQ(castle.CollapseStage(0), 0.0f);

    fixture.Step((int)((castle.rubbleSettle + castle.rubbleTrimSpread + castle.rubbleVanishTime + 0.5f)*60.0f));

    int rubble = castle.GetRubbleCount();
    EXPECT_GT(rubble, 5);
    EXPECT_LT(rubble, pieces);
    EXPECT_EQ(fixture.CountType(0, b3_dynamicBody), 0);
    EXPECT_FLOAT_EQ(castle.GetStageDestruction(1), 0.0f);

    // Frozen pieces stay where they lie
    Vector<Vec3F> before;
    for (int i = 0; i < castle.GetPieceSlots(); i++)
        before.Add(castle.IsPieceAlive(i) ? castle.GetPiecePosition(i) : Vec3F());

    castle.ExplodeAt(castle.GetStageCenterX(0), castle.GetStageFront(0), 50.0f, 500.0f, 1000.0f, 80.0f);
    fixture.Step(20);
    int moved = 0;
    for (int i = 0; i < castle.GetPieceSlots() && i < before.Count(); i++)
    {
        if (castle.IsPieceAlive(i) && castle.GetPieceStage(i) == 0 &&
            (castle.GetPiecePosition(i) - before[i]).Length() > 1.0f)
            moved++;
    }

    EXPECT_EQ(moved, 0);
    EXPECT_EQ(castle.GetRubbleCount(), rubble);

    // The battery clears its place
    int cleared = castle.ClearRubbleAround(castle.GetStageCenterX(0), castle.GetStageFront(0), 2000.0f);
    EXPECT_GT(cleared, 0);
    EXPECT_EQ(castle.GetRubbleCount(), rubble - cleared);
}

// A stage of two houses is not taken by knocking down one of them alone
TEST(CastleStages, OneStructureAloneDoesNotTakeAStage)
{
    CastleFixture fixture(kTwoHouses);
    Castle& castle = *fixture.castle;
    ASSERT_EQ(castle.GetStagesCount(), 1);
    ASSERT_EQ(castle.GetStagePartsCount(0), 2);

    // The left house down to the ground, the right one untouched
    float left = castle.GetStageCenterX(0) - castle.GetStageWidth(0)*0.3f;
    float middle = (castle.GetStageFront(0) + castle.GetStageBack(0))*0.5f;
    for (int i = 0; i < 4; i++)
    {
        castle.ExplodeAt(left, middle, 120.0f, 220.0f, 1000.0f, 60.0f);
        fixture.Step(20);
    }

    EXPECT_GT(castle.GetStageDestruction(0), 0.2f);
    EXPECT_LT(castle.GetStageProgress(0, 0.2f), 1.0f);
}

// Boulders rolled down onto a fort are its weapon, not its goal: gone from their height, they take nothing of the stage
TEST(CastleStages, BouldersAreNoGoalOfTheirStage)
{
    CastleFixture fixture("stage=0,layout=house,role=row,width=7,wall=planks|stage=0,layout=boulders,role=row,count=2");
    Castle& castle = *fixture.castle;
    ASSERT_EQ(castle.GetStagePartsCount(0), 2);

    float thickest = 0.0f;
    for (int i = 0; i < castle.GetPieceSlots(); i++)
        thickest = Math::Max(thickest, castle.IsPieceAlive(i) ? castle.GetPieceThickness(i) : 0.0f);

    Vector<int> boulders;
    for (int i = 0; i < castle.GetPieceSlots(); i++)
    {
        if (castle.IsPieceAlive(i) && castle.GetPieceThickness(i) > thickest*0.8f &&
            castle.GetPiecePosition(i).z < castle.GetPieceThickness(i))
            boulders.Add(i);
    }

    ASSERT_EQ(boulders.Count(), 2);
    for (int boulder : boulders)
        castle.BreakPiece(boulder);

    fixture.Step(10);
    EXPECT_LT(castle.GetStageProgress(0, 0.4f), 0.05f);
}

// A hit anywhere on a hut of the powder village blows it up from inside: its wall lights the crate within
TEST(CastleStages, VillageHutWallLightsItsCrate)
{
    CastleFixture fixture("stage=0,layout=village,role=row,count=2,crates=1,barrels=1");
    Castle& castle = *fixture.castle;

    int wall = -1;
    for (int i = 0; i < castle.GetPieceSlots(); i++)
    {
        if (castle.IsPieceAlive(i) && !castle.IsPieceExplosive(i) &&
            (wall < 0 || castle.GetPiecePosition(i).x < castle.GetPiecePosition(wall).x))
            wall = i;
    }

    ASSERT_GE(wall, 0);
    ASSERT_EQ(castle.GetLitCount(), 0);
    castle.DamagePieceBy(wall, 1.0f);
    EXPECT_EQ(castle.GetLitCount(), 1);
}

// Every console of the launch site fires its own rocket: the pieces nearest to the battery are the desks and buttons
TEST(CastleStages, LaunchConsolesFireTheirRockets)
{
    CastleFixture fixture("stage=0,layout=launch,role=row,count=3,loot=30");
    Castle& castle = *fixture.castle;

    float front = 1e9f;
    for (int i = 0; i < castle.GetPieceSlots(); i++)
    {
        if (castle.IsPieceAlive(i))
            front = Math::Min(front, castle.GetPiecePosition(i).y);
    }

    std::vector<int> consoles;
    for (int i = 0; i < castle.GetPieceSlots(); i++)
    {
        if (castle.IsPieceAlive(i) && castle.GetPiecePosition(i).y < front + 40.0f)
            consoles.push_back(i);
    }

    std::sort(consoles.begin(), consoles.end(),
              [&](int a, int b) { return castle.GetPiecePosition(a).x < castle.GetPiecePosition(b).x; });
    ASSERT_EQ(consoles.size(), 6u);
    for (int k = 0; k < 3; k++)
    {
        castle.DamagePieceBy(consoles[(size_t)(k*2 + 1)], 1.0f);
        EXPECT_EQ(castle.GetLitCount(), k + 1) << "console " << k;
    }
}

// The boulders lie over the whole width of the fort below them; one gone through to the front of the site brakes there
TEST(CastleStages, BouldersSpreadOverTheFortAndBrakePastIt)
{
    CastleFixture fixture("stage=0,layout=fort,role=front,width=17,wall=timber,height=0.4,chests=3,loot=30,gap=3|"
                          "stage=0,layout=boulders,role=row,count=3,width=17,height=1.8,rise=12,gap=20");
    Castle& castle = *fixture.castle;

    std::vector<int> boulders;
    float front = 1e9f;
    for (int i = 0; i < castle.GetPieceSlots(); i++)
    {
        if (!castle.IsPieceAlive(i))
            continue;

        front = Math::Min(front, castle.GetPiecePosition(i).y);
        if (castle.IsBoulder(castle.GetPieceBody(i)))
            boulders.push_back(i);
    }

    std::sort(boulders.begin(), boulders.end(),
              [&](int a, int b) { return castle.GetPiecePosition(a).x < castle.GetPiecePosition(b).x; });
    ASSERT_EQ(boulders.size(), 3u);
    EXPECT_GT(castle.GetPiecePosition(boulders[2]).x - castle.GetPiecePosition(boulders[0]).x, 500.0f);

    b3BodyId rolled = castle.GetPieceBody(boulders[0]);
    b3BodyId lying = castle.GetPieceBody(boulders[1]);
    EXPECT_FALSE(castle.IsBoulderThrough(rolled));

    Vec3F at = castle.GetPiecePosition(boulders[0]);
    b3Body_SetTransform(rolled, PhysicsUtils::ToPhysics(Vec3F(at.x, front - 300.0f, at.z)), b3Body_GetRotation(rolled));
    EXPECT_TRUE(castle.IsBoulderThrough(rolled));

    fixture.Step(1);
    EXPECT_NEAR(b3Body_GetLinearDamping(rolled), castle.boulderBrake, 1e-4f);
    EXPECT_FALSE(castle.IsBoulderThrough(lying));
    EXPECT_LT(b3Body_GetLinearDamping(lying), castle.boulderBrake*0.5f);
}

// The heaps of the taken stages stay low over the ground: what sticks up out of them shrinks away, the rest stays
TEST(CastleStages, RubbleHeapsStayLow)
{
    const char* plan =
        "stage=0,layout=tower,role=row,width=6,wall=stone|stage=0,layout=tower,role=row,width=6,wall=stone|"
        "stage=1,layout=house,role=main,width=9,wall=planks";

    SceneCleanGuard guard;
    Ref<Actor> actor = MakeActor("castle");
    Ref<Castle> castle = actor->AddComponent<Castle>();
    castle->generateOnStart = false;
    castle->decor.Clear();
    TickFrame(0.016f);
    castle->BuildLevel(5, plan);

    castle->CollapseStage(0);
    int frames = (int)((castle->rubbleSettle + castle->rubbleTrimSpread + castle->rubbleVanishTime + 1.0f)*60.0f);
    for (int i = 0; i < frames; i++)
    {
        b3World_Step(o2Physics3D.GetWorldId(), 1.0f/60.0f, 4);
        TickFrame(1.0f/60.0f);
    }

    int low = 0, tall = 0;
    for (int i = 0; i < castle->GetPieceSlots(); i++)
    {
        if (!castle->IsPieceAlive(i) || castle->GetPieceStage(i) != 0)
            continue;

        Vec3F p = castle->GetPiecePosition(i);
        float over = p.z - castle->GetGroundHeight(p.x, p.y);
        (over > castle->rubbleTrimHeight ? tall : low)++;
    }

    EXPECT_GT(low, 10);
    EXPECT_EQ(tall, 0);
    EXPECT_EQ(castle->GetRubbleCount(), low);
    castle->Clear();
}

// A structure counts as down only when practically so: a knocked-off top is short of the goal, a low heap is done
TEST(CastleStages, StageIsTakenOnlyWhenPracticallyDown)
{
    CastleFixture fixture(
        "stage=0,layout=tower,role=main,width=6,wall=stone|stage=1,layout=house,role=main,width=9,wall=planks", true);
    Castle& castle = *fixture.castle;
    fixture.Step(2);
    EXPECT_LT(castle.GetStageProgress(0, 0.7f), 0.15f);

    float x = castle.GetStageCenterX(0), y = (castle.GetStageFront(0) + castle.GetStageBack(0))*0.5f;
    float height = castle.GetStageHeight(0);
    castle.ExplodeAt(x, y, castle.GetStageBase(0) + height*0.95f, height*0.2f, 1000.0f, 30.0f);
    fixture.Step(90);
    float top = castle.GetStageProgress(0, 0.7f);
    EXPECT_GT(castle.GetStageDestruction(0), 0.05f);
    EXPECT_LT(top, 0.9f);

    for (int i = 0; i < 4; i++)
    {
        castle.ExplodeAt(x, y, castle.GetStageBase(0) + height*(0.1f + 0.25f*(float)i), height*0.6f, 1000.0f, 90.0f);
        fixture.Step(40);
    }

    fixture.Step(120);
    EXPECT_GT(castle.GetStageProgress(0, 0.7f), top);
    EXPECT_GE(castle.GetStageProgress(0, 0.7f), 0.999f);
}

// A level built a part a frame, behind the loading screen, is the same as the one built at once
TEST(CastleStages, SteppedBuildMakesTheSameLevel)
{
    const char* plan =
        "stage=0,layout=tower,role=row,width=6,wall=stone|stage=0,layout=tower,role=row,width=6,wall=stone|"
        "stage=1,layout=house,role=main,width=9,wall=planks,water=river";

    struct Level
    {
        int stages = 0, pieces = 0, loot = 0;
        std::vector<Vec3F> positions;
        float ground = 0.0f;
    };

    auto take = [](const Ref<Castle>& castle)
    {
        Level level;
        level.stages = castle->GetStagesCount();
        level.pieces = castle->GetPiecesCount();
        level.loot = castle->GetLootLeft();
        for (int i = 0; i < castle->GetPieceSlots(); i++)
            level.positions.push_back(castle->GetPiecePosition(i));

        level.ground = castle->GetGroundHeight(300.0f, 900.0f);
        return level;
    };

    SceneCleanGuard guard;
    Ref<Actor> actor = MakeActor("castle");
    Ref<Castle> castle = actor->AddComponent<Castle>();
    castle->generateOnStart = false;
    TickFrame(0.016f);
    castle->BuildLevel(5, plan);
    Level once = take(castle);

    castle->BeginBuildLevel(5, plan);
    int frames = 0;
    while (!castle->ContinueBuild())
    {
        EXPECT_TRUE(castle->IsBuilding());
        frames++;
    }

    EXPECT_FALSE(castle->IsBuilding());
    EXPECT_GE(frames, 2);
    Level stepped = take(castle);

    EXPECT_GT(once.pieces, 10);
    EXPECT_EQ(stepped.stages, once.stages);
    EXPECT_EQ(stepped.pieces, once.pieces);
    EXPECT_EQ(stepped.loot, once.loot);
    EXPECT_FLOAT_EQ(stepped.ground, once.ground);
    ASSERT_EQ(stepped.positions.size(), once.positions.size());
    for (size_t i = 0; i < once.positions.size(); i++)
        EXPECT_LT((stepped.positions[i] - once.positions[i]).Length(), 0.01f) << "piece " << i;

    castle->Clear();
}

// A shadow map drawn during a stepped build misses the castle pieces: the frame they appear in must redraw it
TEST(CastleStages, SteppedBuildRedrawsTheShadowsOfItsPieces)
{
    const char* plan =
        "stage=0,layout=tower,role=row,width=6,wall=stone|stage=1,layout=house,role=main,width=9,wall=planks";

    SceneCleanGuard guard;
    Ref<Actor> actor = MakeActor("castle");
    Ref<Castle> castle = actor->AddComponent<Castle>();
    castle->generateOnStart = false;
    TickFrame(0.016f);
    castle->BuildLevel(5, plan);

    castle->BeginBuildLevel(5, plan);
    bool redrawnWithPieces = false;
    while (true)
    {
        bool done = castle->ContinueBuild();
        bool dirty = SceneLighting::TakeShadowsDirty();
        bool stillDirty = SceneLighting::TakeStillShadowsDirty();
        if (castle->GetPiecesCount() > 0)
            redrawnWithPieces = redrawnWithPieces || dirty || stillDirty;
        else
            redrawnWithPieces = false;

        if (done)
            break;
    }

    EXPECT_GT(castle->GetPiecesCount(), 10);
    EXPECT_TRUE(redrawnWithPieces);
    castle->Clear();
}
