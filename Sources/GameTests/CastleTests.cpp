#include "o2/stdafx.h"
#include <gtest/gtest.h>

#include "Castle/Castle.h"
#include "Castle/CastleArchitect.h"
#include "Castle/CastleFracture.h"

using namespace o2;

namespace
{
    typedef CastlePieceDef::Kind Kind;
    typedef CastleJointDef::Kind JointKind;
    namespace M = CastleMaterials;

    float SumOfAreas(const Vector<CastleFracture::Cell>& cells)
    {
        float sum = 0.0f;
        for (auto& cell : cells)
            sum += CastleFracture::Area(cell.points);

        return sum;
    }

    CastleBlueprint BuildOne(CastleArchitect::StagePlan plan, int seed = 5)
    {
        Vector<CastleArchitect::StagePlan> plans;
        plans.Add(plan);
        CastleArchitect architect;
        return architect.Build(seed, plans, CastleArchitect::Settings());
    }

    int CountKind(const CastleBlueprint& blueprint, Kind kind)
    {
        int count = 0;
        for (auto& piece : blueprint.pieces)
            count += piece.kind == kind ? 1 : 0;

        return count;
    }

    int CountLoot(const CastleBlueprint& blueprint)
    {
        int count = 0;
        for (auto& piece : blueprint.pieces)
            count += piece.loot > 0 ? 1 : 0;

        return count;
    }

    int CountJoints(const CastleBlueprint& blueprint, JointKind kind)
    {
        int count = 0;
        for (auto& joint : blueprint.joints)
            count += joint.kind == kind ? 1 : 0;

        return count;
    }
}

// The cells of a cracked pane cover it whole, none of them twice
TEST(CastleFracture, RadialCellsCoverThePane)
{
    Vector<Vec2F> pane = CastleFracture::Rectangle(Vec2F(80.0f, 60.0f));
    Vector<CastleFracture::Cell> cells = CastleFracture::Radial(pane, Vec2F(15.0f, -10.0f), 7, 2, 11u, 0.14f, 2.1f,
                                                                0.0f);

    ASSERT_GE(cells.Count(), 14);
    EXPECT_NEAR(SumOfAreas(cells), CastleFracture::Area(pane), CastleFracture::Area(pane)*0.01f);

    for (auto& cell : cells)
    {
        EXPECT_GT(CastleFracture::DoubleArea(cell.points), 0.0f);
        for (auto& point : cell.points)
        {
            EXPECT_LE(Math::Abs(point.x), 80.01f);
            EXPECT_LE(Math::Abs(point.y), 60.01f);
        }
    }
}

// Shards are small next to the point of the hit and grow towards the edges
TEST(CastleFracture, ShardsGrowAwayFromTheHit)
{
    Vector<Vec2F> pane = CastleFracture::Rectangle(Vec2F(100.0f, 100.0f));
    Vector<CastleFracture::Cell> cells = CastleFracture::Radial(pane, Vec2F(-20.0f, 30.0f), 8, 2, 3u, 0.14f, 2.1f,
                                                                0.0f);

    float inner = 0.0f, outer = 0.0f;
    int innerCount = 0, outerCount = 0;
    for (auto& cell : cells)
    {
        float area = CastleFracture::Area(cell.points);
        if (cell.ring == 0)
        {
            inner += area;
            innerCount++;
        }
        else if (cell.ring == 2)
        {
            outer += area;
            outerCount++;
        }
    }

    ASSERT_GT(innerCount, 0);
    ASSERT_GT(outerCount, 0);
    EXPECT_LT(inner/(float)innerCount*4.0f, outer/(float)outerCount);

    // The first ring holds the impact itself
    bool found = false;
    for (auto& cell : cells)
    {
        if (cell.ring != 0)
            continue;

        for (auto& point : cell.points)
            found = found || (point - Vec2F(-20.0f, 30.0f)).Length() < 0.01f;
    }

    EXPECT_TRUE(found);
}

// A hit at a corner still cracks the whole pane, and the same seed cracks it the same way
TEST(CastleFracture, CornerHitAndDeterminism)
{
    Vector<Vec2F> pane = CastleFracture::Rectangle(Vec2F(50.0f, 90.0f));
    Vector<CastleFracture::Cell> a = CastleFracture::Radial(pane, Vec2F(48.0f, -88.0f), 6, 2, 77u, 0.14f, 2.1f, 0.0f);
    Vector<CastleFracture::Cell> b = CastleFracture::Radial(pane, Vec2F(48.0f, -88.0f), 6, 2, 77u, 0.14f, 2.1f, 0.0f);

    EXPECT_NEAR(SumOfAreas(a), CastleFracture::Area(pane), CastleFracture::Area(pane)*0.01f);
    ASSERT_EQ(a.Count(), b.Count());
    for (int i = 0; i < a.Count(); i++)
        EXPECT_EQ(a[i].points.Count(), b[i].points.Count());
}

// A shard cracks again inside its own outline
TEST(CastleFracture, CracksAConvexShard)
{
    Vector<Vec2F> shard;
    shard.Add(Vec2F(0.0f, 0.0f));
    shard.Add(Vec2F(60.0f, 10.0f));
    shard.Add(Vec2F(40.0f, 50.0f));
    shard.Add(Vec2F(-5.0f, 35.0f));

    Vector<CastleFracture::Cell> cells = CastleFracture::Radial(shard, CastleFracture::Centroid(shard), 4, 0, 9u, 0.14f,
                                                                2.1f, 0.0f);
    EXPECT_EQ(cells.Count(), 4);
    EXPECT_NEAR(SumOfAreas(cells), CastleFracture::Area(shard), CastleFracture::Area(shard)*0.01f);
}

TEST(CastleFracture, ClipAndHull)
{
    Vector<Vec2F> big = CastleFracture::Rectangle(Vec2F(10.0f, 10.0f));
    Vector<Vec2F> small = CastleFracture::Rectangle(Vec2F(2.0f, 3.0f));
    EXPECT_NEAR(CastleFracture::Area(CastleFracture::Clip(big, small)), 24.0f, 0.01f);

    Vector<Vec2F> points = small;
    points.Add(Vec2F(0.0f, 0.0f));
    points.Add(Vec2F(1.0f, 1.0f));
    Vector<Vec2F> hull = CastleFracture::ConvexHull(points);
    EXPECT_EQ(hull.Count(), 4);
    EXPECT_GT(CastleFracture::DoubleArea(hull), 0.0f);
}

// The plan keys of the steel age reach the stages, the ground keys the level
TEST(CastlePlan, ParsesModernKeys)
{
    Vector<CastleArchitect::StagePlan> plans;
    int terrain = 0, water = 0;
    float trees = 1.0f, rocks = 1.0f;
    bool parsed = Castle::ParsePlan("layout=office,floors=5,wall=concrete,width=16,chests=3,loot=40,dynamite=2,gas=1,"
                                    "terrain=hills,water=river|layout=skyscraper,roof=flat,budget=600|layout=factory,"
                                    "wall=brick|layout=watertower|layout=hangar,wall=sheet|layout=bridge,wall=steel",
                                    plans, terrain, water, trees, rocks);

    ASSERT_TRUE(parsed);
    ASSERT_EQ(plans.Count(), 6);
    EXPECT_EQ(plans[0].layout, CastleArchitect::Layout::Office);
    EXPECT_EQ(plans[0].floors, 5);
    EXPECT_EQ(plans[0].wall, M::Concrete);
    EXPECT_EQ(plans[0].width, 16);
    EXPECT_EQ(plans[0].chests, 3);
    EXPECT_EQ(plans[0].loot, 40);
    EXPECT_EQ(plans[0].dynamite, 2);
    EXPECT_EQ(plans[0].gas, 1);
    EXPECT_EQ(terrain, 3);
    EXPECT_EQ(water, 2);
    EXPECT_EQ(plans[1].layout, CastleArchitect::Layout::Skyscraper);
    EXPECT_EQ(plans[1].roof, (int)CastleArchitect::Top::Flat);
    EXPECT_EQ(plans[1].budget, 600);
    EXPECT_EQ(plans[2].layout, CastleArchitect::Layout::Factory);
    EXPECT_EQ(plans[2].wall, M::Brick);
    EXPECT_EQ(plans[3].layout, CastleArchitect::Layout::WaterTower);
    EXPECT_EQ(plans[4].layout, CastleArchitect::Layout::Hangar);
    EXPECT_EQ(plans[4].wall, M::Sheet);
    EXPECT_EQ(plans[5].layout, CastleArchitect::Layout::Bridge);
    EXPECT_EQ(plans[5].wall, M::Steel);
}

// The odd bonus-level structures are read by name, stand on the ground and put the plan's bombs in themselves
TEST(CastlePlan, ParsesTheOddLayouts)
{
    Vector<CastleArchitect::StagePlan> plans;
    int terrain = 0, water = 0;
    float trees = 1.0f, rocks = 1.0f;
    ASSERT_TRUE(Castle::ParsePlan("layout=jenga|layout=cards|layout=dominoes|layout=henge|layout=rocket|layout=stack",
                                  plans, terrain, water, trees, rocks));
    ASSERT_EQ(plans.Count(), 6);
    typedef CastleArchitect::Layout Layout;
    Layout expected[] = { Layout::Jenga, Layout::Cards, Layout::Dominoes, Layout::Henge, Layout::Rocket,
                          Layout::Stack };
    for (int i = 0; i < 6; i++)
    {
        EXPECT_EQ(plans[i].layout, expected[i]);

        CastleArchitect::StagePlan plan = plans[i];
        plan.width = 10;
        plan.crates = 1;
        plan.dynamite = 2;
        plan.chests = 2;
        CastleBlueprint blueprint = BuildOne(plan, 11);
        const CastleStageDef& stage = blueprint.stages[0];
        EXPECT_NEAR(stage.boundsMin.z, 0.0f, CastleArchitect::Settings().unit*0.1f) << i;
        EXPECT_GE(CountKind(blueprint, Kind::Explosive), 3) << i;
        EXPECT_EQ(CountKind(blueprint, Kind::Chest), 2) << i;
        for (auto& joint : blueprint.joints)
        {
            EXPECT_GE(joint.pieceA, 0);
            EXPECT_LT(joint.pieceB, blueprint.pieces.Count());
            EXPECT_NE(joint.pieceA, joint.pieceB);
        }
    }
}

// Every bonus layout is read by name (none falls out of the plan's list) and builds its pieces with valid joints
TEST(CastlePlan, ParsesTheBonusLayouts)
{
    typedef CastleArchitect::Layout Layout;
    const char* names[] = { "village", "stilts", "word", "darts", "boulders", "mystery", "launch", "eiffel",
                            "greenhouse", "gallery", "bowling", "topple" };
    Layout expected[] = { Layout::Village, Layout::Stilts, Layout::Word, Layout::Darts, Layout::Boulders,
                          Layout::Mystery, Layout::Launch, Layout::Eiffel, Layout::Greenhouse, Layout::Gallery,
                          Layout::Bowling,
                          Layout::Topple };
    for (int i = 0; i < 12; i++)
    {
        Vector<CastleArchitect::StagePlan> plans;
        int terrain = 0, water = 0;
        float trees = 1.0f, rocks = 1.0f;
        ASSERT_TRUE(Castle::ParsePlan(String("layout=") + names[i] + ",count=4,chests=2,loot=10", plans, terrain, water,
                                      trees, rocks)) << names[i];
        ASSERT_EQ(plans.Count(), 1);
        EXPECT_EQ(plans[0].layout, expected[i]) << names[i];

        CastleBlueprint blueprint = BuildOne(plans[0], 7);
        EXPECT_GT(blueprint.pieces.Count(), 3) << names[i];
        if (expected[i] != Layout::Boulders)
            EXPECT_GE(CountLoot(blueprint), 1) << names[i];

        for (auto& joint : blueprint.joints)
        {
            EXPECT_GE(joint.pieceA, 0) << names[i];
            EXPECT_LT(joint.pieceB, blueprint.pieces.Count()) << names[i];
            EXPECT_NE(joint.pieceA, joint.pieceB) << names[i];
        }
    }
}

// The toppling line: a chest on every fourth domino and two on the last, each tied to its domino
TEST(CastleArchitect, ToppleLineCarriesItsChests)
{
    CastleArchitect::StagePlan plan;
    plan.layout = CastleArchitect::Layout::Topple;
    plan.count = 12;
    plan.loot = 10;
    CastleBlueprint blueprint = BuildOne(plan, 3);
    EXPECT_EQ(CountKind(blueprint, Kind::Chest), 4);

    int tied = 0;
    for (auto& joint : blueprint.joints)
    {
        bool chestA = blueprint.pieces[joint.pieceA].kind == Kind::Chest;
        bool chestB = blueprint.pieces[joint.pieceB].kind == Kind::Chest;
        tied += chestA != chestB ? 1 : 0;
    }

    EXPECT_EQ(tied, 4);
}

TEST(CastleLoot, EventsAsJson)
{
    Vector<int> coins;
    Vector<Vec3F> positions;
    Vector<Vec3F> views;
    EXPECT_EQ(Castle::LootJson(coins, positions, views), String("[]"));

    coins.Add(25);
    positions.Add(Vec3F(10.0f, -20.5f, 300.0f));
    views.Add(Vec3F(0.25f, -0.5f, 1200.0f));
    coins.Add(40);
    positions.Add(Vec3F(0.0f, 0.0f, 0.0f));
    views.Add(Vec3F(0.0f, 0.0f, -1.0f));

    EXPECT_EQ(Castle::LootJson(coins, positions, views),
              String("[{\"coins\":25,\"x\":10.0,\"y\":-20.5,\"z\":300.0,\"vx\":0.250,\"vy\":-0.500},"
                     "{\"coins\":40,\"x\":0.0,\"y\":0.0,\"z\":0.0,\"vx\":0.000,\"vy\":0.000}]"));
}

// An office is a steel frame on plastic joints with glass in front and chests of gold on its floors and roof
TEST(CastleArchitect, OfficeIsSteelGlassAndConcrete)
{
    CastleArchitect::StagePlan plan;
    plan.layout = CastleArchitect::Layout::Office;
    plan.width = 12;
    plan.floors = 3;
    plan.chests = 3;
    plan.loot = 35;
    plan.budget = 600;
    CastleBlueprint blueprint = BuildOne(plan);

    EXPECT_GT(CountKind(blueprint, Kind::Glass), 10);
    EXPECT_GT(CountKind(blueprint, Kind::Metal), 30);
    EXPECT_GT(CountJoints(blueprint, JointKind::Plastic), 40);

    int chests = 0, high = 0, concrete = 0, profiles = 0;
    for (auto& piece : blueprint.pieces)
    {
        if (piece.kind == Kind::Chest)
        {
            chests++;
            EXPECT_EQ(piece.loot, 35);
            high += piece.position.z > 100.0f ? 1 : 0;
        }

        concrete += piece.material == M::Concrete ? 1 : 0;
        if (piece.kind == Kind::Metal && piece.style == 1)
        {
            profiles++;
            EXPECT_GE(piece.along, 0);
        }
    }

    EXPECT_EQ(chests, 3);
    EXPECT_GE(high, 2);
    EXPECT_GT(concrete, 6);
    EXPECT_GT(profiles, 20);
}

// Every layout of the steel age builds inside its stage and joins only pieces it has
TEST(CastleArchitect, ModernLayoutsBuild)
{
    typedef CastleArchitect::Layout Layout;
    Layout layouts[] = { Layout::Office, Layout::Skyscraper, Layout::Factory, Layout::WaterTower, Layout::Hangar,
                         Layout::Bridge };
    for (Layout layout : layouts)
    {
        CastleArchitect::StagePlan plan;
        plan.layout = layout;
        plan.width = 14;
        plan.budget = 700;
        plan.gas = 1;
        plan.dynamite = 1;
        CastleBlueprint blueprint = BuildOne(plan, 9);

        ASSERT_GT(blueprint.pieces.Count(), 50) << (int)layout;
        EXPECT_GT(CountKind(blueprint, Kind::Metal), 10) << (int)layout;
        EXPECT_EQ(blueprint.stages.Count(), 1);

        const CastleStageDef& stage = blueprint.stages[0];
        for (auto& piece : blueprint.pieces)
        {
            EXPECT_GE(piece.position.z, stage.boundsMin.z - 1.0f) << (int)layout;
            EXPECT_LE(piece.position.z, stage.boundsMax.z + 1.0f) << (int)layout;
            EXPECT_FALSE(std::isnan(piece.position.x)) << (int)layout;
        }

        for (auto& joint : blueprint.joints)
        {
            EXPECT_GE(joint.pieceA, 0);
            EXPECT_LT(joint.pieceA, blueprint.pieces.Count());
            EXPECT_LT(joint.pieceB, blueprint.pieces.Count());
            EXPECT_NE(joint.pieceA, joint.pieceB);
        }
    }
}

// A skyscraper is taller than wide and narrower at its top
TEST(CastleArchitect, SkyscraperStepsBack)
{
    CastleArchitect::StagePlan plan;
    plan.layout = CastleArchitect::Layout::Skyscraper;
    plan.width = 12;
    plan.floors = 9;
    plan.budget = 700;
    CastleBlueprint blueprint = BuildOne(plan);

    const CastleStageDef& stage = blueprint.stages[0];
    float width = stage.boundsMax.x - stage.boundsMin.x;
    float height = stage.boundsMax.z - stage.boundsMin.z;
    EXPECT_GT(height, width*1.8f);

    float lowMin = 1e9f, lowMax = -1e9f, highMin = 1e9f, highMax = -1e9f;
    for (auto& piece : blueprint.pieces)
    {
        if (piece.kind != Kind::Glass)
            continue;

        if (piece.position.z < height*0.3f)
        {
            lowMin = Math::Min(lowMin, piece.position.x);
            lowMax = Math::Max(lowMax, piece.position.x);
        }
        else if (piece.position.z > height*0.8f)
        {
            highMin = Math::Min(highMin, piece.position.x);
            highMax = Math::Max(highMax, piece.position.x);
        }
    }

    EXPECT_LT(highMax - highMin, lowMax - lowMin);
}

// Old castles keep their layouts: a chest goes on top of what is built and changes nothing under it
TEST(CastleArchitect, ChestsLeaveTheCastleAsItWas)
{
    CastleArchitect::StagePlan plan;
    plan.layout = CastleArchitect::Layout::Keep;
    plan.archetype = 0;
    plan.width = 16;
    CastleBlueprint plain = BuildOne(plan, 21);

    plan.chests = 2;
    plan.loot = 30;
    CastleBlueprint rich = BuildOne(plan, 21);

    ASSERT_EQ(rich.pieces.Count(), plain.pieces.Count() + 2);
    for (int i = 0; i < plain.pieces.Count(); i++)
    {
        EXPECT_EQ(rich.pieces[i].kind, plain.pieces[i].kind);
        EXPECT_NEAR(rich.pieces[i].position.x, plain.pieces[i].position.x, 0.01f);
        EXPECT_NEAR(rich.pieces[i].position.z, plain.pieces[i].position.z, 0.01f);
    }

    EXPECT_EQ(CountKind(rich, Kind::Chest), 2);
}
