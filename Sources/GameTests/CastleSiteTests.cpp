#include "o2/stdafx.h"
#include <gtest/gtest.h>

#include "Castle/Castle.h"
#include "Castle/CastleArchitect.h"
#include "Physics/PhysicsUtils.h"
#include "Scene/SceneTestHelpers.h"
#include "o2/Physics/PhysicsWorld3D.h"
#include "o2/Scene/Scene.h"

#include "rapidjson/document.h"

#include <cmath>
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

// Every level of the campaign is one site: its structures stand apart, each on its own ground, the stages one behind
// another from the player, pairs mirrored, every stage narrow enough for the portrait view
TEST(CastleSite, EveryLevelIsALogicalSite)
{
    rapidjson::Document document;
    ASSERT_TRUE(LoadLevels(document));
    const rapidjson::Value& levels = document["levels"];
    ASSERT_EQ(levels.Size(), 100u);

    const float unit = CastleArchitect::Settings().unit;
    for (rapidjson::SizeType n = 0; n < levels.Size(); n++)
    {
        SCOPED_TRACE(String("level ") + String((int)n + 1));
        CastleBlueprint blueprint = BuildPlan(PlanOf(levels[n]), (int)(n + 1)*7919);
        const auto& parts = blueprint.parts;
        ASSERT_EQ(blueprint.stages.Count(), (int)levels[n]["stages"].Size());

        for (int i = 0; i < parts.Count(); i++)
        {
            const CastlePartDef& a = parts[i];

            // Stands on its ground, nothing under it, nothing floating
            EXPECT_NEAR(a.boundsMin.z, a.base, unit*0.6f) << a.name.Data();

            for (int j = i + 1; j < parts.Count(); j++)
            {
                const CastlePartDef& b = parts[j];
                if ((Role)a.role == Role::Enclosure && (Role)b.role == Role::Enclosure)
                    continue;

                float shrink = unit*0.3f;
                bool overlap = a.zoneMin.x + shrink < b.zoneMax.x && b.zoneMin.x + shrink < a.zoneMax.x &&
                    a.boundsMin.y + shrink < b.boundsMax.y && b.boundsMin.y + shrink < a.boundsMax.y;
                EXPECT_FALSE(overlap) << a.name.Data() << " and " << b.name.Data();
            }
        }

        // The stages go one behind another: the middle of every next one is not before the middle of the one before
        float previous = -1e9f;
        for (auto& stage : blueprint.stages)
        {
            float middle = (stage.zoneMin.y + stage.zoneMax.y)*0.5f;
            EXPECT_GE(middle, previous - unit*2.5f) << stage.name.Data();
            previous = Math::Max(previous, middle);
            EXPECT_LE(stage.zoneMax.x - stage.zoneMin.x, unit*34.0f) << stage.name.Data();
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

        CastleFixture(const String& plan)
        {
            actor = MakeActor("castle");
            castle = actor->AddComponent<Castle>();
            castle->generateOnStart = false;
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

    fixture.Step((int)((castle.rubbleSettle + 0.5f)*60.0f));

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
