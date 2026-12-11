#include "o2/stdafx.h"
#include <gtest/gtest.h>

#include "Castle/Castle.h"
#include "Castle/CastleArchitect.h"
#include "Physics/PhysicsUtils.h"
#include "Render/SceneLighting.h"
#include "Scene/SceneTestHelpers.h"
#include "o2/Physics/PhysicsWorld3D.h"
#include "o2/Scene/Scene.h"

#include "rapidjson/document.h"

#include <cmath>
#include <vector>
#include <fstream>
#include <sstream>

using namespace o2;

namespace
{
    typedef CastleArchitect::Role Role;

    String RepoPath(const char* relative)
    {
        std::string file = __FILE__;
        size_t at = file.rfind("/Sources/GameTests/");
        return String((file.substr(0, at + 1) + relative).c_str());
    }

    String ValueText(const rapidjson::Value& value)
    {
        if (value.IsString())
            return String(value.GetString());

        if (value.IsBool())
            return value.GetBool() ? "true" : "false";

        if (value.IsInt())
            return String(value.GetInt());

        char text[64];
        snprintf(text, sizeof(text), "%g", value.GetDouble());
        return String(text);
    }

    // The plan of a level the way GameFlow.PlanText makes it: the structures of the stages by '|', each with its stage
    // number, the ground of the level with the first one
    String PlanOf(const rapidjson::Value& level)
    {
        Vector<String> structures;
        const rapidjson::Value& stages = level["stages"];
        for (rapidjson::SizeType s = 0; s < stages.Size(); s++)
        {
            const rapidjson::Value& parts = stages[s]["parts"];
            for (rapidjson::SizeType p = 0; p < parts.Size(); p++)
            {
                String text = String("stage=") + String((int)s);
                for (auto it = parts[p].MemberBegin(); it != parts[p].MemberEnd(); ++it)
                    text += String(",") + it->name.GetString() + "=" + ValueText(it->value);

                structures.Add(text);
            }
        }

        for (const char* key : { "terrain", "water", "trees", "rocks" })
        {
            if (level.HasMember(key) && !structures.IsEmpty())
                structures[0] += String(",") + key + "=" + ValueText(level[key]);
        }

        String plan;
        for (auto& text : structures)
            plan += (plan.IsEmpty() ? "" : "|") + text;

        return plan;
    }

    bool LoadLevels(rapidjson::Document& document)
    {
        std::ifstream file(RepoPath("Assets/Config/Levels.json").Data());
        if (!file)
            return false;

        std::stringstream text;
        text << file.rdbuf();
        document.Parse(text.str().c_str());
        return !document.HasParseError() && document.HasMember("levels");
    }

    CastleBlueprint BuildPlan(const String& plan, int seed)
    {
        Vector<CastleArchitect::StagePlan> plans;
        int terrain = 0, water = 0;
        float trees = 1.0f, rocks = 1.0f;
        Castle::ParsePlan(plan, plans, terrain, water, trees, rocks);
        CastleArchitect architect;
        return architect.Build(seed, plans, CastleArchitect::Settings());
    }

    bool Paired(int role)
    {
        Role r = (Role)role;
        return r == Role::Flank || r == Role::InnerFlank || r == Role::Row || r == Role::Aside;
    }

    const char* kStoneCastle =
        "stage=0,layout=fort,role=gate,width=14,wall=stone|stage=0,layout=wall,role=enclosure,wall=stone,height=0.55|"
        "stage=0,layout=wall,role=enclosure,wall=stone,height=0.55|stage=0,layout=wall,role=enclosure,wall=stone,height=0.55|"
        "stage=1,layout=tower,role=watch,width=5,wall=stone|stage=1,layout=tower,role=watch,width=5,wall=stone|"
        "stage=2,layout=house,role=row,width=7,wall=stone|stage=2,layout=house,role=row,width=7,wall=stone|"
        "stage=3,layout=keep,role=main,width=16,wall=stone,archetype=fortress";
}

// Every level of the campaign and every castle of its bonus levels is one site: its structures stand apart, each on its
// own ground, the stages one behind another from the player, pairs mirrored, every stage narrow enough for the
// portrait view - a bonus row along the horizon a little wider
TEST(CastleSite, EveryLevelIsALogicalSite)
{
    rapidjson::Document document;
    ASSERT_TRUE(LoadLevels(document));
    const rapidjson::Value& levels = document["levels"];
    ASSERT_EQ(levels.Size(), 100u);

    std::vector<std::pair<const rapidjson::Value*, String>> sites;
    for (rapidjson::SizeType n = 0; n < levels.Size(); n++)
        sites.push_back({ &levels[n], String("level ") + String((int)n + 1) });

    ASSERT_TRUE(document.HasMember("bonusCastles"));
    const rapidjson::Value& bonus = document["bonusCastles"];
    ASSERT_GE(bonus.Size(), 1u);
    for (rapidjson::SizeType n = 0; n < bonus.Size(); n++)
        sites.push_back({ &bonus[n], String("bonus castle ") + String((int)n + 1) });

    const float unit = CastleArchitect::Settings().unit;
    for (size_t n = 0; n < sites.size(); n++)
    {
        const rapidjson::Value& level = *sites[n].first;
        SCOPED_TRACE(sites[n].second);
        CastleBlueprint blueprint = BuildPlan(PlanOf(level), (int)(n + 1)*7919);
        const auto& parts = blueprint.parts;
        ASSERT_EQ(blueprint.stages.Count(), (int)level["stages"].Size());

        for (int i = 0; i < parts.Count(); i++)
        {
            const CastlePartDef& a = parts[i];

            // Stands on its ground, nothing under it, nothing floating
            EXPECT_NEAR(a.boundsMin.z, a.base, unit*0.6f) << a.name.Data();

            for (int j = i + 1; j < parts.Count(); j++)
            {
                const CastlePartDef& b = parts[j];
                // The framing walls meet at their corners
                bool frameA = (Role)a.role == Role::Enclosure || (Role)a.role == Role::InnerEnclosure;
                bool frameB = (Role)b.role == Role::Enclosure || (Role)b.role == Role::InnerEnclosure;
                if (frameA && frameB)
                    continue;

                float shrink = unit*0.3f;
                bool overlap = a.zoneMin.x + shrink < b.zoneMax.x && b.zoneMin.x + shrink < a.zoneMax.x &&
                    a.boundsMin.y + shrink < b.boundsMax.y && b.boundsMin.y + shrink < a.boundsMax.y;
                EXPECT_FALSE(overlap) << a.name.Data() << " (role " << a.role << ") and " << b.name.Data() << " (role " << b.role << ")";
            }
        }

        // The stages go one behind another: the middle of every next one is not before the middle of the one before
        float previous = -1e9f;
        for (auto& stage : blueprint.stages)
        {
            float middle = (stage.zoneMin.y + stage.zoneMax.y)*0.5f;
            EXPECT_GE(middle, previous - unit*2.5f) << stage.name.Data();
            previous = Math::Max(previous, middle);
            EXPECT_LE(stage.zoneMax.x - stage.zoneMin.x, unit*(n >= levels.Size() ? 40.0f : 35.0f)) << stage.name.Data();
        }

        // No barrier stands alone to be walked round: an outer line and an inner one are closed by their walls. The
        // walls of an outer line run from its ends out to the corners of a wide yard, back along the sides past every
        // structure standing on its ground (a raised ground behind it is closed by the slope up to it) and across;
        // the ring of an inner line starts at its ends. A bridge spans a river along the road
        auto closed = [&](std::initializer_list<Role> line, Role frame)
        {
            float x0 = 1e9f, x1 = -1e9f, back = -1e9f, deepest = -1e9f, base = 0.0f;
            std::vector<const CastlePartDef*> walls;
            for (auto& part : parts)
            {
                for (Role role : line)
                {
                    if ((Role)part.role != role)
                        continue;

                    x0 = Math::Min(x0, part.zoneMin.x);
                    x1 = Math::Max(x1, part.zoneMax.x);
                    back = Math::Max(back, part.boundsMax.y);
                    base = part.base;
                }

                if ((Role)part.role == frame)
                    walls.push_back(&part);
            }

            if (x0 > x1)
                return;

            for (auto& part : parts)
            {
                Role role = (Role)part.role;
                if (role != Role::Enclosure && role != Role::InnerEnclosure && role != Role::Front &&
                    Math::Abs(part.base - base) < unit*0.5f)
                    deepest = Math::Max(deepest, part.boundsMax.y);
            }

            ASSERT_GE(walls.size(), 3u) << "a line not closed";
            const CastlePartDef* left = walls[0];
            const CastlePartDef* right = walls[1];
            float leftX = (left->zoneMin.x + left->zoneMax.x)*0.5f;
            float rightX = (right->zoneMin.x + right->zoneMax.x)*0.5f;
            if (walls.size() >= 5)
            {
                EXPECT_NEAR(walls[3]->zoneMax.x, x0, unit*0.6f) << "the wall from the line's end does not meet it";
                EXPECT_NEAR(walls[4]->zoneMin.x, x1, unit*0.6f) << "the wall from the line's end does not meet it";
                EXPECT_LT(walls[3]->zoneMin.x, leftX + unit*0.6f) << "the wall from the line's end does not reach the side";
                EXPECT_GT(walls[4]->zoneMax.x, rightX - unit*0.6f) << "the wall from the line's end does not reach the side";
                EXPECT_LT(leftX, x0) << "the side wall stands in the line";
                EXPECT_GT(rightX, x1) << "the side wall stands in the line";
                EXPECT_LE(left->boundsMin.y, walls[3]->boundsMax.y + unit*0.5f) << "a gap in the corner";
            }
            else
            {
                for (float x : { leftX, rightX })
                {
                    EXPECT_TRUE(x > x0 - unit*0.5f && x < x1 + unit*0.5f) << "the side wall is off the line";
                    EXPECT_LT(Math::Min(Math::Abs(x - x0), Math::Abs(x - x1)), unit*4.0f) << "the side wall does not meet the line";
                }

                EXPECT_LE(left->boundsMin.y, back + unit*1.0f) << "a gap behind the line";
            }

            for (const CastlePartDef* side : { left, right })
                EXPECT_GE(side->boundsMax.y, deepest) << "the walls end before what stands on their ground";
        };

        closed({ Role::Outer, Role::Gate, Role::Flank }, Role::Enclosure);
        closed({ Role::Inner, Role::InnerFlank }, Role::InnerEnclosure);

        bool river = level.HasMember("water") && String(level["water"].GetString()) == "river";
        for (auto& part : parts)
        {
            if (part.name != "Bridge")
                continue;

            EXPECT_TRUE(river) << "a bridge over no river";
            EXPECT_GT(part.boundsMax.y - part.boundsMin.y, part.boundsMax.x - part.boundsMin.x) << "a bridge across the road";
            EXPECT_NEAR((part.zoneMin.x + part.zoneMax.x)*0.5f, 0.0f, unit) << "a bridge off the road";
        }

        // Pairs stand mirrored about the line of fire
        for (int i = 0; i + 1 < parts.Count(); i++)
        {
            if (!Paired(parts[i].role) || parts[i + 1].role != parts[i].role || parts[i].stage != parts[i + 1].stage)
                continue;

            float left = (parts[i].zoneMin.x + parts[i].zoneMax.x)*0.5f;
            float right = (parts[i + 1].zoneMin.x + parts[i + 1].zoneMax.x)*0.5f;
            EXPECT_NEAR(left + right, 0.0f, unit*1.5f) << parts[i].name.Data();
            i++;
        }
    }
}

// The walls round a site frame it: static pieces that do not count, the stage spans the gate alone
TEST(CastleSite, EnclosureFramesTheSiteAndDoesNotCount)
{
    CastleBlueprint blueprint = BuildPlan(kStoneCastle, 11);
    ASSERT_EQ(blueprint.stages.Count(), 4);

    int decor = 0;
    for (auto& piece : blueprint.pieces)
    {
        const CastlePartDef& part = blueprint.parts[piece.part];
        if ((Role)part.role == Role::Enclosure)
        {
            EXPECT_TRUE(piece.decor);
            EXPECT_TRUE(piece.fixed);
            decor++;
        }
        else
            EXPECT_FALSE(piece.decor);
    }

    EXPECT_GT(decor, 100);

    // The side walls reach from the line back past the main building
    const CastlePartDef& left = blueprint.parts[1];
    const CastlePartDef& keep = blueprint.parts.Last();
    EXPECT_GE(left.boundsMax.y, keep.boundsMax.y);
    EXPECT_LE(blueprint.stages[0].zoneMax.x - blueprint.stages[0].zoneMin.x, blueprint.parts[0].zoneMax.x - blueprint.parts[0].zoneMin.x + 1.0f);
}

namespace
{
    struct CastleFixture
    {
        SceneCleanGuard guard;
        Ref<Actor> actor;
        Ref<Castle> castle;

        CastleFixture(const String& plan, bool ground = false)
        {
            actor = MakeActor("castle");
            castle = actor->AddComponent<Castle>();
            castle->generateOnStart = false;
            if (!ground)
                castle->terrainCell = 0.0f;

            castle->decor.Clear();
            TickFrame(0.016f);
            castle->BuildLevel(5, plan);
        }

        ~CastleFixture()
        {
            castle->Clear();
        }

        void Step(int frames)
        {
            for (int i = 0; i < frames; i++)
            {
                b3World_Step(o2Physics3D.GetWorldId(), 1.0f/60.0f, 4);
                TickFrame(1.0f/60.0f);
            }
        }

        int CountType(int stage, b3BodyType type)
        {
            int count = 0;
            for (int i = 0; i < castle->GetPieceSlots(); i++)
            {
                if (castle->IsPieceAlive(i) && castle->GetPieceStage(i) == stage && b3Body_GetType(castle->GetPieceBody(i)) == type)
                    count++;
            }

            return count;
        }
    };

    const char* kTwoStages = "stage=0,layout=palisade,role=outer,width=12,wall=planks|stage=1,layout=house,role=main,width=9,wall=planks";
    const char* kTwoHouses = "stage=0,layout=house,role=row,width=7,wall=planks|stage=0,layout=house,role=row,width=7,wall=planks";
}

// Everything standing takes damage from the start: a later stage waits asleep, not static, and what is knocked off it
// counts towards it before its turn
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
        if (castle.IsPieceAlive(i) && castle.GetPieceStage(i) == 0 && (castle.GetPiecePosition(i) - before[i]).Length() > 1.0f)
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

    std::sort(consoles.begin(), consoles.end(), [&](int a, int b) { return castle.GetPiecePosition(a).x < castle.GetPiecePosition(b).x; });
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

    std::sort(boulders.begin(), boulders.end(), [&](int a, int b) { return castle.GetPiecePosition(a).x < castle.GetPiecePosition(b).x; });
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

// A bridge spans its river along the road: water under its middle, dry banks under its piers, and a ford beside it
// for the battery to cross once the bridge is down
TEST(CastleSite, BridgeSpansItsRiverWithAFordBeside)
{
    const char* plan =
        "stage=0,layout=bridge,role=front,width=16,gap=18,wall=brick,water=river|stage=0,layout=tower,role=front,width=5,wall=brick|"
        "stage=0,layout=tower,role=front,width=5,wall=brick|stage=1,layout=palisade,role=outer,width=14,wall=sheet|"
        "stage=1,layout=palisade,role=enclosure,wall=sheet|stage=1,layout=palisade,role=enclosure,wall=sheet|"
        "stage=1,layout=palisade,role=enclosure,wall=sheet|stage=2,layout=factory,role=main,width=14,wall=brick";

    CastleBlueprint blueprint = BuildPlan(plan, 5);
    const CastlePartDef* bridge = nullptr;
    for (auto& part : blueprint.parts)
    {
        if (part.name == "Bridge")
            bridge = &part;
    }

    ASSERT_TRUE(bridge);

    SceneCleanGuard guard;
    Ref<Actor> actor = MakeActor("castle");
    Ref<Castle> castle = actor->AddComponent<Castle>();
    castle->generateOnStart = false;
    castle->decor.Clear();
    TickFrame(0.016f);
    castle->BuildLevel(5, plan);

    float middle = (bridge->boundsMin.y + bridge->boundsMax.y)*0.5f;
    float unit = CastleArchitect::Settings().unit;
    EXPECT_LT(castle->GetGroundHeight(0.0f, middle), castle->waterLevel);
    EXPECT_GT(castle->GetGroundHeight(0.0f, bridge->boundsMin.y + unit), castle->waterLevel);
    EXPECT_GT(castle->GetGroundHeight(0.0f, bridge->boundsMax.y - unit), castle->waterLevel);

    // The river runs on to both sides under water, but for a ford downstream of the bridge
    EXPECT_LT(castle->GetGroundHeight(-unit*25.0f, middle), castle->waterLevel);
    bool ford = false;
    for (float x = bridge->boundsMax.x; x < bridge->boundsMax.x + unit*30.0f; x += unit)
        ford = ford || castle->GetGroundHeight(x, middle) > castle->waterLevel + 10.0f;

    EXPECT_TRUE(ford);
    castle->Clear();
}

// The heaps of the taken stages stay low over the ground: what sticks up out of them shrinks away, the rest stays
TEST(CastleStages, RubbleHeapsStayLow)
{
    const char* plan = "stage=0,layout=tower,role=row,width=6,wall=stone|stage=0,layout=tower,role=row,width=6,wall=stone|"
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

// A structure counts as down only when it practically is: its top knocked off leaves it standing high and short of
// its goal; brought down to a low heap it is done
TEST(CastleStages, StageIsTakenOnlyWhenPracticallyDown)
{
    CastleFixture fixture("stage=0,layout=tower,role=main,width=6,wall=stone|stage=1,layout=house,role=main,width=9,wall=planks", true);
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

// A site on a landform stands on its raised ground: flat under every structure, the slope down before it to the field
// the battery fires from; a pass closes its sides with high slopes past the walls from the ends of the line
TEST(CastleSite, LandformsCarryTheSite)
{
    const char* encl = "|stage=0,layout=wall,role=enclosure,wall=stone,height=0.55,rise=%d";
    for (const char* terrain : { "hilltop", "crag", "hillfort", "mountain", "pass" })
    {
        SCOPED_TRACE(terrain);
        String t = terrain;
        int high = t == "pass" ? 0 : 8;
        int line = t == "hillfort" || t == "pass" ? 0 : (t == "mountain" ? 2 : high);
        int main = t == "mountain" ? 10 : high;
        char buffer[160];
        String plan = String("terrain=") + terrain + ",stage=0,layout=fort,role=gate,width=12,wall=stone,rise=" + String(line);
        for (int i = 0; i < 5; i++)
        {
            snprintf(buffer, sizeof(buffer), encl, line);
            plan += buffer;
        }

        plan += String("|stage=1,layout=house,role=row,width=7,wall=stone,rise=") + String(line) +
                "|stage=1,layout=house,role=row,width=7,wall=stone,rise=" + String(line) +
                "|stage=2,layout=keep,role=main,width=12,wall=stone,rise=" + String(main);
        CastleFixture fixture(plan, true);
        Castle& castle = *fixture.castle;
        ASSERT_EQ(castle.GetStagesCount(), 3);

        for (int k = 0; k < castle.GetStagesCount(); k++)
        {
            float x = castle.GetStageCenterX(k), y = (castle.GetStageFront(k) + castle.GetStageBack(k))*0.5f;
            EXPECT_NEAR(castle.GetGroundHeight(x, y), castle.GetStageBase(k), 12.0f) << "stage " << k;
        }

        EXPECT_NEAR(castle.GetStageBase(2), main*50.0f, 1.0f);
        if (t != "hilltop")
        {
            float field = castle.GetGroundHeight(0.0f, castle.GetStageFront(0) - 1900.0f);
            EXPECT_LT(field, 60.0f) << "the battery's field before the site";
        }

        // From the battery's stands before the site the foot of the first stage is in sight: no edge of the raised
        // ground between - a hill comes up to the battery in a long slope that never bulges over the line
        float x = castle.GetStageCenterX(0), front = castle.GetStageFront(0);
        float target = castle.GetStageBase(0) + castle.GetStageHeight(0)*0.25f;
        for (float back : { 1400.0f, 1900.0f, 2400.0f })
        {
            float y = front - back, z = castle.GetGroundHeight(x, y) + 100.0f;
            for (int k = 1; k < 12; k++)
            {
                float share = (float)k/12.0f;
                EXPECT_LT(castle.GetGroundHeight(x, y + back*share), z + (target - z)*share + 20.0f) << "from " << back << " at " << share;
            }
        }
        if (t == "pass")
            EXPECT_GT(castle.GetGroundHeight(castle.GetStageCenterX(0) + castle.GetStageWidth(0)*0.5f + 1400.0f,
                                             castle.GetStageFront(0) + 100.0f), 700.0f) << "no slope beside the line";
    }
}

// The walls framing the site stand a blast that breaks a piece of a stage's wall; a long battering breaks theirs
TEST(CastleSite, FramingWallsGiveWayOnlyToABattering)
{
    String plan = "stage=0,layout=wall,role=outer,width=12,wall=stone";
    for (int i = 0; i < 5; i++)
        plan += "|stage=0,layout=wall,role=enclosure,wall=stone,height=0.55";

    CastleFixture fixture(plan);
    Castle& castle = *fixture.castle;
    int hard = -1;
    std::vector<int> plain;
    for (int i = 0; i < castle.GetPiecesCount(); i++)
    {
        if (castle.IsPieceHard(i))
            hard = hard < 0 ? i : hard;
        else if (castle.IsPieceAlive(i) && castle.GetPieceStage(i) == 0)
            plain.push_back(i);
    }

    ASSERT_GE(hard, 0);
    ASSERT_GE(plain.size(), 6u);

    // The smallest blast that breaks a piece of the stage's own wall, halving the range on fresh pieces
    float low = 0.0f, high = 400.0f;
    size_t next = 0;
    for (int step = 0; step < 6 && next < plain.size(); step++, next += plain.size()/7 + 1)
    {
        float tryDamage = (low + high)*0.5f;
        Vec3F at = castle.GetPiecePosition(plain[next]);
        castle.ExplodeAt(at.x, at.y, at.z, 1.0f, tryDamage, 0.0f);
        (castle.IsPieceAlive(plain[next]) ? low : high) = tryDamage;
    }

    float damage = high;

    Vec3F at = castle.GetPiecePosition(hard);
    castle.ExplodeAt(at.x, at.y, at.z, 1.0f, damage, 0.0f);
    fixture.Step(5);
    EXPECT_TRUE(castle.IsPieceHard(hard)) << "one blast of " << damage;
    EXPECT_EQ(castle.TakeHardHits(), 0) << "only shots tell the player";

    int blasts = 1;
    for (; blasts < 40 && castle.IsPieceHard(hard); blasts++)
        castle.ExplodeAt(at.x, at.y, at.z, 1.0f, damage, 0.0f);

    EXPECT_FALSE(castle.IsPieceAlive(hard)) << "a battering breaks it";
    EXPECT_GE(blasts, 2) << "blasts of " << damage;
}

namespace
{
    // A box one unit wide and high, standing on its bottom
    Ref<Mesh3DAsset> UnitBoxModel()
    {
        auto model = mmake<Mesh3DAsset>();
        for (int i = 0; i < 8; i++)
            model->vertices.Add(Vec3F(i & 1 ? 0.5f : -0.5f, i & 2 ? 0.5f : -0.5f, i & 4 ? 1.0f : 0.0f));

        const UInt faces[] = { 0, 1, 3, 0, 3, 2, 4, 6, 7, 4, 7, 5, 0, 4, 5, 0, 5, 1, 2, 3, 7, 2, 7, 6, 0, 2, 6, 0, 6, 4,
                               1, 5, 7, 1, 7, 3 };
        for (UInt index : faces)
            model->indices.Add(index);

        return model;
    }

    rapidjson::Document ParseAudit(Castle& castle)
    {
        rapidjson::Document audit;
        audit.Parse(castle.AuditLooseProps().Data());
        return audit;
    }
}

// The loose props keep out of the walls and apart from each other, and a castle built anew counts them from zero
TEST(CastleProps, LoosePropsKeepClearOfWallsAndEachOther)
{
    const char* plan = "stage=0,layout=tower,role=main,width=6,wall=stone|stage=1,layout=house,role=main,width=9,wall=planks";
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

// A level built a part a frame, behind the loading screen, is the same as the one built at once
TEST(CastleStages, SteppedBuildMakesTheSameLevel)
{
    const char* plan = "stage=0,layout=tower,role=row,width=6,wall=stone|stage=0,layout=tower,role=row,width=6,wall=stone|"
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

// The shadow map drawn while the level was built a frame at a time misses the pieces of the castle: the frame they
// appear in has to draw it again, even when the level is the same and its shadow focus does not change
TEST(CastleStages, SteppedBuildRedrawsTheShadowsOfItsPieces)
{
    const char* plan = "stage=0,layout=tower,role=row,width=6,wall=stone|stage=1,layout=house,role=main,width=9,wall=planks";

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
