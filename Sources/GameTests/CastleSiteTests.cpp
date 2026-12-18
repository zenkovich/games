#include "o2/stdafx.h"
#include <gtest/gtest.h>

#include "CastleTestHelpers.h"

#include <algorithm>

using namespace CastleTestHelpers;

// Every level and bonus castle is one site: structures apart on own ground, stages in depth, pairs mirrored
TEST(CastleSite, EveryLevelIsALogicalSite)
{
    rapidjson::Document document;
    ASSERT_TRUE(LoadLevels(document));
    const rapidjson::Value& levels = document["levels"];
    ASSERT_EQ(levels.Size(), 300u);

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
        CastleBlueprint blueprint = BuildPlan(PlanOf(level), LevelSeed(level, (int)n + 1));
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
                EXPECT_FALSE(overlap) << a.name.Data() << " (role " << a.role << ") and " << b.name.Data()
                                      << " (role " << b.role << ")";
            }
        }

        // The stages go one behind another: the middle of every next one is not before the middle of the one before
        float previous = -1e9f;
        for (auto& stage : blueprint.stages)
        {
            float middle = (stage.zoneMin.y + stage.zoneMax.y)*0.5f;
            EXPECT_GE(middle, previous - unit*2.5f) << stage.name.Data();
            previous = Math::Max(previous, middle);
            EXPECT_LE(stage.zoneMax.x - stage.zoneMin.x, unit*(n >= levels.Size() ? 40.0f : 35.0f))
                << stage.name.Data();
        }

        // No barrier is walked round: outer and inner lines are closed by their walls; a bridge spans a river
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
                EXPECT_LT(walls[3]->zoneMin.x, leftX + unit*0.6f)
                    << "the wall from the line's end does not reach the side";
                EXPECT_GT(walls[4]->zoneMax.x, rightX - unit*0.6f)
                    << "the wall from the line's end does not reach the side";
                EXPECT_LT(leftX, x0) << "the side wall stands in the line";
                EXPECT_GT(rightX, x1) << "the side wall stands in the line";
                EXPECT_LE(left->boundsMin.y, walls[3]->boundsMax.y + unit*0.5f) << "a gap in the corner";
            }
            else
            {
                for (float x : { leftX, rightX })
                {
                    EXPECT_TRUE(x > x0 - unit*0.5f && x < x1 + unit*0.5f) << "the side wall is off the line";
                    EXPECT_LT(Math::Min(Math::Abs(x - x0), Math::Abs(x - x1)), unit*4.0f)
                        << "the side wall does not meet the line";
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
            EXPECT_GT(part.boundsMax.y - part.boundsMin.y, part.boundsMax.x - part.boundsMin.x)
                << "a bridge across the road";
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
    EXPECT_LE(blueprint.stages[0].zoneMax.x - blueprint.stages[0].zoneMin.x,
              blueprint.parts[0].zoneMax.x - blueprint.parts[0].zoneMin.x + 1.0f);
}

// A bridge spans its river: water under its middle, dry banks under its piers, a ford beside it
TEST(CastleSite, BridgeSpansItsRiverWithAFordBeside)
{
    const char* plan =
        "stage=0,layout=bridge,role=front,width=16,gap=18,wall=brick,water=river|"
        "stage=0,layout=tower,role=front,width=5,wall=brick|"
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

// A site on a landform stands on raised ground: flat under structures, a slope down to the field; a pass has high sides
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
        String plan = String("terrain=") + terrain + ",stage=0,layout=fort,role=gate,width=12,wall=stone,rise=" +
                      String(line);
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

        // From the battery the first stage's foot is in sight: a long slope up, never bulging over the line
        float x = castle.GetStageCenterX(0), front = castle.GetStageFront(0);
        float target = castle.GetStageBase(0) + castle.GetStageHeight(0)*0.25f;
        for (float back : { 1400.0f, 1900.0f, 2400.0f })
        {
            float y = front - back, z = castle.GetGroundHeight(x, y) + 100.0f;
            for (int k = 1; k < 12; k++)
            {
                float share = (float)k/12.0f;
                EXPECT_LT(castle.GetGroundHeight(x, y + back*share), z + (target - z)*share + 20.0f)
                    << "from " << back << " at " << share;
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
    // The steepest rise or fall of the way over a stretch of about 200 units, the ditches it bridges left out
    float SteepestOfWay(const Castle& castle, int way, const std::vector<std::pair<Vec2F, Vec2F>>& bridged, Vec2F& where)
    {
        const std::vector<Vec2F>& points = castle.GetGroundWay(way);
        float steepest = 0.0f;
        for (size_t i = 0; i + 5 < points.size(); i++)
        {
            Vec2F a = points[i], b = points[i + 5];
            bool overBridge = false;
            for (auto& banks : bridged)
            {
                Vec2F along = banks.second - banks.first;
                float length = along.Length();
                Vec2F dir = along/Math::Max(length, 1.0f);
                for (Vec2F p : { a, b, (a + b)*0.5f })
                {
                    float t = (p - banks.first).Dot(dir);
                    float side = Math::Abs((p - banks.first).Cross(dir));
                    overBridge = overBridge || (t > -60.0f && t < length + 60.0f && side < 150.0f);
                }
            }

            if (overBridge)
                continue;

            float slope = Math::Abs(castle.GetGroundHeight(b.x, b.y) - castle.GetGroundHeight(a.x, a.y))/
                          Math::Max((b - a).Length(), 1.0f);
            if (slope > steepest)
            {
                steepest = slope;
                where = a;
            }
        }

        return steepest;
    }
}

// The road from the field to the gate climbs and falls gently all the way; where it dips into a ditch a bridge spans it
TEST(CastleSite, RoadsClimbGently)
{
    rapidjson::Document document;
    ASSERT_TRUE(LoadLevels(document));
    std::vector<const rapidjson::Value*> order;
    CampaignOrder(document, order);

    std::vector<std::pair<float, int>> slopes;
    for (size_t n = 0; n < order.size(); n++)
    {
        SceneCleanGuard guard;
        Ref<Actor> actor = MakeActor("castle");
        Ref<Castle> castle = actor->AddComponent<Castle>();
        castle->generateOnStart = false;
        castle->decor.Clear();
        TickFrame(0.016f);
        castle->BuildLevel(LevelSeed(*order[n], (int)n + 1), PlanOf(*order[n]));

        ASSERT_GE(castle->GetGroundWaysCount(), 2) << "level " << n + 1;
        std::vector<Vec3F> banks;
        castle->GetRoadGaps(banks);
        std::vector<std::pair<Vec2F, Vec2F>> bridged;
        for (size_t k = 0; k + 1 < banks.size(); k += 2)
            bridged.push_back({ Vec2F(banks[k].x, banks[k].y), Vec2F(banks[k + 1].x, banks[k + 1].y) });

        Vec2F where;
        float slope = SteepestOfWay(*castle, 0, bridged, where);
        slopes.push_back({ slope, (int)n + 1 });
        EXPECT_LT(slope, 0.36f) << "level " << n + 1 << " at " << where.x << ", " << where.y;
        castle->Clear();
    }

    std::sort(slopes.begin(), slopes.end(), [](auto& a, auto& b) { return a.first > b.first; });
    String top;
    for (size_t i = 0; i < Math::Min<size_t>(slopes.size(), 15); i++)
        top += String(slopes[i].second) + ":" + String(slopes[i].first) + " ";
    printf("RoadsClimbGently steepest %s\n", top.Data());
}
