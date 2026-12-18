#pragma once

#include <algorithm>

#include "Castle/Castle.h"
#include "Castle/CastleArchitect.h"
#include "Physics/PhysicsUtils.h"
#include "Scene/SceneTestHelpers.h"
#include "o2/Physics/PhysicsWorld3D.h"
#include "o2/Scene/Scene.h"

#include "rapidjson/document.h"

#include <fstream>
#include <sstream>
#include <vector>

using namespace o2;

// Castles built from plans in a headless scene: the levels of the game, small sites, the fixture that steps them
namespace CastleTestHelpers
{
    typedef CastleArchitect::Role Role;

    inline String RepoPath(const char* relative)
    {
        std::string file = __FILE__;
        size_t at = file.rfind("/Sources/GameTests/");
        return String((file.substr(0, at + 1) + relative).c_str());
    }

    inline String ValueText(const rapidjson::Value& value)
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

    // The plan of a level as GameFlow.PlanText makes it: structures joined by '|' with stage numbers, ground first
    inline String PlanOf(const rapidjson::Value& level)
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

    // The levels as the game numbers them (GameFlow.LevelConfig): the bonus levels among the campaign's; the seed goes
    // by that number
    inline void CampaignOrder(const rapidjson::Document& document, std::vector<const rapidjson::Value*>& order)
    {
        const rapidjson::Value& levels = document["levels"];
        const rapidjson::Value& bonuses = document["bonusCastles"];
        const rapidjson::Value& rule = document["bonusLevels"];
        std::vector<int> at;
        for (auto& n : rule["at"].GetArray())
            at.push_back(n.GetInt());

        int every = rule.HasMember("every") ? rule["every"].GetInt() : 0;
        int last = at.empty() ? 0 : at.back();
        order.clear();
        for (int level = 1, regular = 0, bonus = 0; regular < (int)levels.Size(); level++)
        {
            bool isBonus = std::find(at.begin(), at.end(), level) != at.end() ||
                           (every > 0 && level > last && (level - last)%every == 0);
            if (isBonus && bonuses.Size() > 0)
                order.push_back(&bonuses[(rapidjson::SizeType)(bonus++%(int)bonuses.Size())]);
            else
                order.push_back(&levels[(rapidjson::SizeType)regular++]);
        }
    }

    // The seed the game builds a level with (GameFlowLevel.LevelSeed): its own "seed", else by its campaign number
    inline int LevelSeed(const rapidjson::Value& level, int number)
    {
        return level.HasMember("seed") ? level["seed"].GetInt() : number*7919;
    }

    inline bool LoadLevels(rapidjson::Document& document)
    {
        std::ifstream file(RepoPath("Assets/Config/Levels.json").Data());
        if (!file)
            return false;

        std::stringstream text;
        text << file.rdbuf();
        document.Parse(text.str().c_str());
        return !document.HasParseError() && document.HasMember("levels");
    }

    inline CastleBlueprint BuildPlan(const String& plan, int seed)
    {
        Vector<CastleArchitect::StagePlan> plans;
        int terrain = 0, water = 0;
        float trees = 1.0f, rocks = 1.0f;
        Castle::ParsePlan(plan, plans, terrain, water, trees, rocks);
        CastleArchitect architect;
        return architect.Build(seed, plans, CastleArchitect::Settings());
    }

    inline bool Paired(int role)
    {
        Role r = (Role)role;
        return r == Role::Flank || r == Role::InnerFlank || r == Role::Row || r == Role::Aside;
    }

    constexpr const char* kStoneCastle =
        "stage=0,layout=fort,role=gate,width=14,wall=stone|stage=0,layout=wall,role=enclosure,wall=stone,height=0.55|"
        "stage=0,layout=wall,role=enclosure,wall=stone,height=0.55|"
        "stage=0,layout=wall,role=enclosure,wall=stone,height=0.55|"
        "stage=1,layout=tower,role=watch,width=5,wall=stone|stage=1,layout=tower,role=watch,width=5,wall=stone|"
        "stage=2,layout=house,role=row,width=7,wall=stone|stage=2,layout=house,role=row,width=7,wall=stone|"
        "stage=3,layout=keep,role=main,width=16,wall=stone,archetype=fortress";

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
                if (castle->IsPieceAlive(i) && castle->GetPieceStage(i) == stage &&
                    b3Body_GetType(castle->GetPieceBody(i)) == type)
                    count++;
            }

            return count;
        }
    };

    constexpr const char* kTwoStages =
        "stage=0,layout=palisade,role=outer,width=12,wall=planks|stage=1,layout=house,role=main,width=9,wall=planks";

    constexpr const char* kTwoHouses =
        "stage=0,layout=house,role=row,width=7,wall=planks|stage=0,layout=house,role=row,width=7,wall=planks";

    // A box one unit wide and high, standing on its bottom
    inline Ref<Mesh3DAsset> UnitBoxModel()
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

    inline rapidjson::Document ParseAudit(Castle& castle)
    {
        rapidjson::Document audit;
        audit.Parse(castle.AuditLooseProps().Data());
        return audit;
    }
}
