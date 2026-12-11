#include "o2/stdafx.h"
#include <gtest/gtest.h>

#include "Castle/Castle.h"
#include "Castle/CastleArchitect.h"
#include "Physics/PhysicsUtils.h"
#include "Scene/SceneTestHelpers.h"
#include "o2/Physics/PhysicsWorld3D.h"
#include "o2/Scene/Scene.h"

#include <cmath>
#include <map>

using namespace o2;

namespace
{
    typedef CastlePieceDef::Kind Kind;
    typedef CastlePieceDef::Shape Shape;
    typedef CastleJointDef::Kind JointKind;
    namespace M = CastleMaterials;

    CastleBlueprint BuildPlanText(const String& plan, int seed = 5)
    {
        Vector<CastleArchitect::StagePlan> plans;
        int terrain = 0, water = 0;
        float trees = 1.0f, rocks = 1.0f;
        Castle::ParsePlan(plan, plans, terrain, water, trees, rocks);
        CastleArchitect architect;
        return architect.Build(seed, plans, CastleArchitect::Settings());
    }

    // The outline from above of an upright piece: a box turned about z or a prism
    Vector<Vec2F> Outline(const CastlePieceDef& piece)
    {
        Vector<Vec2F> result;
        if (piece.shape == Shape::Box)
        {
            Vec3F half = piece.size*0.5f;
            Quat q = piece.rotation;
            float angle = 2.0f*std::atan2(q.z, q.w);
            Vec2F x(std::cos(angle), std::sin(angle)), y(-std::sin(angle), std::cos(angle));
            Vec2F c(piece.position.x, piece.position.y);
            result.Add(c - x*half.x - y*half.y);
            result.Add(c + x*half.x - y*half.y);
            result.Add(c + x*half.x + y*half.y);
            result.Add(c - x*half.x + y*half.y);
            return result;
        }

        for (int i = 0; i < piece.points.Count()/2; i++)
            result.Add(Vec2F(piece.position.x + piece.points[i].x, piece.position.y + piece.points[i].y));

        return result;
    }

    float Area(const Vector<Vec2F>& polygon)
    {
        float area = 0.0f;
        for (int i = 0; i < polygon.Count(); i++)
            area += polygon[i].Cross(polygon[(i + 1)%polygon.Count()]);

        return Math::Abs(area)*0.5f;
    }

    // How deep two convex outlines cut into each other, zero when apart
    float Penetration(const Vector<Vec2F>& a, const Vector<Vec2F>& b)
    {
        float least = 1e9f;
        for (const Vector<Vec2F>* shape : { &a, &b })
        {
            for (int i = 0; i < shape->Count(); i++)
            {
                Vec2F edge = (*shape)[(i + 1)%shape->Count()] - (*shape)[i];
                Vec2F axis = Vec2F(edge.y, -edge.x).Normalized();
                float minA = 1e9f, maxA = -1e9f, minB = 1e9f, maxB = -1e9f;
                for (auto& p : a) { minA = Math::Min(minA, p.Dot(axis)); maxA = Math::Max(maxA, p.Dot(axis)); }
                for (auto& p : b) { minB = Math::Min(minB, p.Dot(axis)); maxB = Math::Max(maxB, p.Dot(axis)); }
                least = Math::Min(least, Math::Min(maxA - minB, maxB - minA));
            }
        }

        return Math::Max(least, 0.0f);
    }

    struct Counts
    {
        int pieces = 0, bricks = 0, joints = 0, prisms = 0;
    };

    Counts CountOf(const CastleBlueprint& blueprint)
    {
        Counts counts;
        counts.pieces = blueprint.pieces.Count();
        counts.joints = blueprint.joints.Count();
        for (auto& piece : blueprint.pieces)
        {
            counts.bricks += piece.kind == Kind::Brick ? 1 : 0;
            counts.prisms += piece.shape == Shape::Prism && piece.style == CastlePieceDef::blockStyle ? 1 : 0;
        }

        return counts;
    }
}

TEST(CastleShapes, PlanTakesTheShape)
{
    Vector<CastleArchitect::StagePlan> plans;
    int terrain = 0, water = 0;
    float trees = 1.0f, rocks = 1.0f;
    ASSERT_TRUE(Castle::ParsePlan("layout=tower,shape=hex|layout=house,shape=OCT|layout=house,shape=round|layout=tower", plans,
                                  terrain, water, trees, rocks));
    ASSERT_EQ(plans.Count(), 4);
    EXPECT_EQ(plans[0].shape, CastleArchitect::Footprint::Hex);
    EXPECT_EQ(plans[1].shape, CastleArchitect::Footprint::Oct);
    EXPECT_EQ(plans[2].shape, CastleArchitect::Footprint::Round);
    EXPECT_EQ(plans[3].shape, CastleArchitect::Footprint::Rect);
}

// The courses of a polygonal wall fill the ring: their blocks never cut into each other and leave only the mortar
// between them; a polygonal tower costs about what a square one of its width does
TEST(CastleShapes, PolygonalWallsCloseAndStayInBudget)
{
    const float unit = CastleArchitect::Settings().unit;
    for (const char* shape : { "hex", "oct", "round" })
    {
        for (const char* kind : { "layout=tower,width=7,wall=stone,roof=battlements", "layout=tower,width=6,wall=stone,roof=cone",
                                  "layout=house,width=7,wall=stone", "layout=house,width=7,wall=planks" })
        {
            String plan = String(kind) + ",shape=" + shape;
            SCOPED_TRACE(plan.Data());
            CastleBlueprint polygon = BuildPlanText(plan);
            CastleBlueprint square = BuildPlanText(kind);
            Counts p = CountOf(polygon), s = CountOf(square);
            printf("%-60s pieces %4d (square %4d) bricks %3d (%3d) joints %4d (%4d) prisms %3d\n", plan.Data(), p.pieces, s.pieces,
                   p.bricks, s.bricks, p.joints, s.joints, p.prisms);

            EXPECT_GT(p.prisms, 4);
            EXPECT_LT(p.pieces, s.pieces*1.35f + 20);
            EXPECT_LT(p.joints, s.joints*1.35f + 20);

            for (auto& joint : polygon.joints)
            {
                ASSERT_GE(joint.pieceA, 0);
                ASSERT_LT(joint.pieceA, polygon.pieces.Count());
                ASSERT_LT(joint.pieceB, polygon.pieces.Count());
            }

            // Every two blocks of one height stand apart but for their gap
            Vector<int> blocks;
            for (int i = 0; i < polygon.pieces.Count(); i++)
            {
                const CastlePieceDef& piece = polygon.pieces[i];
                EXPECT_FALSE(std::isnan(piece.position.x) || std::isnan(piece.position.y) || std::isnan(piece.position.z));
                if (piece.style == CastlePieceDef::blockStyle && (piece.kind == Kind::Brick || piece.material == M::Planks) &&
                    piece.kind != Kind::Door)
                    blocks.Add(i);
            }

            int deep = 0;
            for (int a = 0; a < blocks.Count(); a++)
            {
                const CastlePieceDef& first = polygon.pieces[blocks[a]];
                float lowA = first.shape == Shape::Box ? first.position.z - first.size.z*0.5f : first.position.z;
                Vector<Vec2F> outlineA = Outline(first);
                for (int b = a + 1; b < blocks.Count(); b++)
                {
                    const CastlePieceDef& second = polygon.pieces[blocks[b]];
                    float lowB = second.shape == Shape::Box ? second.position.z - second.size.z*0.5f : second.position.z;
                    float highA = lowA + first.size.z, highB = lowB + second.size.z;
                    if (Math::Min(highA, highB) - Math::Max(lowA, lowB) < unit*0.05f)
                        continue;

                    if (Penetration(outlineA, Outline(second)) > unit*0.02f)
                        deep++;
                }
            }

            EXPECT_EQ(deep, 0);

            // The fullest course of the wall: its blocks cover the ring between the faces but for the mortar
            if (String(kind).Contains("width=7,wall=stone,roof=battlements"))
            {
                int sides = String(shape) == "hex" ? 6 : (String(shape) == "oct" ? 8 : 10);
                float slope = std::tan(Math::PI()/(float)sides);
                float ring = (float)sides*slope*(3.5f*3.5f - 2.5f*2.5f)*unit*unit;
                std::map<int, float> courses;
                for (int index : blocks)
                {
                    const CastlePieceDef& piece = polygon.pieces[index];
                    float low = piece.shape == Shape::Box ? piece.position.z - piece.size.z*0.5f : piece.position.z;
                    if (piece.kind == Kind::Brick)
                        courses[(int)std::round(low/unit*10.0f)] += Area(Outline(piece));
                }

                float fullest = 0.0f;
                for (auto& course : courses)
                    fullest = Math::Max(fullest, course.second/ring);

                EXPECT_GT(fullest, 0.95f);
                EXPECT_LT(fullest, 1.001f);
            }
        }
    }

    // Powder is kept inside a polygonal tower too
    CastleBlueprint tower = BuildPlanText("layout=tower,width=7,wall=stone,shape=hex,crates=3");
    Vec3F min(1e9f, 1e9f, 1e9f), max(-1e9f, -1e9f, -1e9f);
    for (auto& piece : tower.pieces)
    {
        if (piece.kind == Kind::Brick)
        {
            min = Vec3F(Math::Min(min.x, piece.position.x), Math::Min(min.y, piece.position.y), 0.0f);
            max = Vec3F(Math::Max(max.x, piece.position.x), Math::Max(max.y, piece.position.y), 0.0f);
        }
    }

    int inside = 0;
    for (auto& piece : tower.pieces)
    {
        if (piece.material == M::Powder && piece.position.x > min.x && piece.position.x < max.x && piece.position.y > min.y &&
            piece.position.y < max.y)
            inside++;
    }

    EXPECT_GE(inside, 1);
}

namespace
{
    // The world of the game: z up, a unit of the physics a hundred of the world - the runner of the tests has neither
    struct ShapeFixture
    {
        SceneCleanGuard guard;
        Ref<Actor> actor;
        Ref<Castle> castle;
        float scale = 1.0f;
        b3Vec3 gravity = {};

        ShapeFixture(const String& plan)
        {
            scale = o2Config.physics3D.scale;
            gravity = b3World_GetGravity(o2Physics3D.GetWorldId());
            o2Config.physics3D.scale = 100.0f;
            b3World_SetGravity(o2Physics3D.GetWorldId(), b3Vec3{ 0.0f, 0.0f, -9.81f });

            actor = MakeActor("castle");
            castle = actor->AddComponent<Castle>();
            castle->generateOnStart = false;
            castle->decor.Clear();
            TickFrame(0.016f);
            castle->BuildLevel(5, plan);
        }

        ~ShapeFixture()
        {
            castle->Clear();
            o2Config.physics3D.scale = scale;
            b3World_SetGravity(o2Physics3D.GetWorldId(), gravity);
        }

        void Step(int frames)
        {
            for (int i = 0; i < frames; i++)
            {
                b3World_Step(o2Physics3D.GetWorldId(), 1.0f/60.0f, 4);
                TickFrame(1.0f/60.0f);
            }
        }
    };
}

// Polygonal towers and houses stand still as built, all awake; a block round a corner splits, a blast at the foot
// breaks them, a house of boards burns down
TEST(CastleShapes, PolygonsStandBreakAndBurn)
{
    const float unit = CastleArchitect::Settings().unit;
    for (const char* plan : { "layout=tower,width=7,wall=stone,shape=hex,roof=battlements,crates=2",
                              "layout=house,width=7,wall=planks,shape=hex,roof=pyramid",
                              "layout=tower,width=7,wall=granite,shape=round,roof=overhang",
                              "layout=house,width=7,wall=stone,shape=oct" })
    {
        SCOPED_TRACE(plan);
        ShapeFixture fixture(plan);
        Castle& castle = *fixture.castle;
        ASSERT_GT(castle.GetPiecesCount(), 60);

        Vector<Vec3F> before;
        for (int i = 0; i < castle.GetPieceSlots(); i++)
            before.Add(castle.IsPieceAlive(i) ? castle.GetPiecePosition(i) : Vec3F());

        castle.WakeAll();
        fixture.Step(240);
        int moved = 0;
        float worst = 0.0f;
        for (int i = 0; i < before.Count(); i++)
        {
            if (!castle.IsPieceAlive(i))
                continue;

            float shift = (castle.GetPiecePosition(i) - before[i]).Length();
            worst = Math::Max(worst, shift);
            moved += shift > unit*0.2f ? 1 : 0;
        }

        EXPECT_EQ(moved, 0) << worst/unit;
        EXPECT_LT(castle.GetStageDestruction(0), 0.01f);

        // A block round a corner breaks in two blocks as a brick in two bricks: the thickest piece of the ground course
        if (String(plan).Contains("tower") && String(plan).Contains("shape="))
        {
            int corner = -1;
            for (int i = 0; i < castle.GetPieceSlots(); i++)
            {
                if (castle.IsPieceAlive(i) && !castle.IsPieceWood(i) && castle.GetPiecePosition(i).z < unit &&
                    (corner < 0 || castle.GetPieceThickness(i) > castle.GetPieceThickness(corner)))
                    corner = i;
            }

            ASSERT_GE(corner, 0);
            EXPECT_GT(castle.GetPieceThickness(corner), unit*1.02f);
            int slots = castle.GetPieceSlots();
            castle.DamagePieceBy(corner, 1e6f);
            EXPECT_FALSE(castle.IsPieceAlive(corner));
            ASSERT_EQ(castle.GetPieceSlots(), slots + 2);
            EXPECT_TRUE(castle.IsPieceAlive(slots) && castle.IsPieceAlive(slots + 1));
            fixture.Step(30);
        }

        float x = castle.GetStageCenterX(0);
        float y = castle.GetStageFront(0);
        float height = castle.GetStageHeight(0);
        if (String(plan).Contains("planks"))
        {
            castle.IgniteAround(x, y, height*0.2f, unit*1.5f);
            fixture.Step(30);
            int burning = castle.GetBurningCount();
            fixture.Step(720);
            EXPECT_GT(burning, 0);
            EXPECT_GT(castle.GetStageDestruction(0), 0.15f);
            continue;
        }

        castle.ExplodeAt(x, y - unit, castle.GetStageBase(0) + unit*1.5f, unit*2.0f, 40.0f, 30.0f);
        fixture.Step(120);
        EXPECT_GT(castle.GetStageDestruction(0), 0.02f);
    }
}

// The odd structures of the bonus levels stand still awake with their bombs inside; a bomb shot goes off at once and
// lights the fuses of the ones near it, which go off later, one by one
TEST(CastleNovelty, StandAwakeAndBombsGoOffByFuses)
{
    const float unit = CastleArchitect::Settings().unit;
    for (const char* plan : { "layout=jenga,crates=2,dynamite=1,chests=2", "layout=cards,width=10,crates=2,dynamite=2,chests=1",
                              "layout=dominoes,width=10,dynamite=3,chests=2", "layout=henge,width=10,crates=1,dynamite=4,chests=2",
                              "layout=rocket,barrels=2,crates=1,chests=2", "layout=stack,width=8,crates=3,barrels=1,chests=2" })
    {
        SCOPED_TRACE(plan);
        ShapeFixture fixture(plan);
        Castle& castle = *fixture.castle;
        ASSERT_GT(castle.GetPiecesCount(), 15);
        EXPECT_EQ(castle.GetChestsLeft(), String(plan).Contains("chests=1") ? 1 : 2);

        Vector<int> bombs;
        Vector<Vec3F> before;
        for (int i = 0; i < castle.GetPieceSlots(); i++)
        {
            before.Add(castle.IsPieceAlive(i) ? castle.GetPiecePosition(i) : Vec3F());
            if (castle.IsPieceExplosive(i))
                bombs.Add(i);
        }

        EXPECT_GE(bombs.Count(), 3);

        castle.WakeAll();
        fixture.Step(240);
        int moved = 0;
        float worst = 0.0f;
        for (int i = 0; i < before.Count(); i++)
        {
            if (!castle.IsPieceAlive(i))
                continue;

            float shift = (castle.GetPiecePosition(i) - before[i]).Length();
            worst = Math::Max(worst, shift);
            moved += shift > unit*0.2f ? 1 : 0;
        }

        EXPECT_EQ(moved, 0) << worst/unit;
        EXPECT_LT(castle.GetStageDestruction(0), 0.01f);
        if (!String(plan).Contains("jenga"))
            continue;

        castle.SetChainFuse(0.6f);
        castle.DamagePieceBy(bombs[0], 1e6f);
        EXPECT_FALSE(castle.IsPieceAlive(bombs[0]));
        fixture.Step(20);
        EXPECT_GT(castle.GetLitCount(), 0);
        int alive = 0;
        for (int bomb : bombs)
            alive += castle.IsPieceAlive(bomb) ? 1 : 0;

        EXPECT_GT(alive, 0) << "the next bombs wait for their fuses";
        fixture.Step(360);
        EXPECT_EQ(castle.GetLitCount(), 0);
        for (int bomb : bombs)
            EXPECT_FALSE(castle.IsPieceAlive(bomb));

        EXPECT_GT(castle.GetStageDestruction(0), 0.2f);
    }
}

// A domino tipped over onto its neighbour stays near its home and still counts as down
TEST(CastleNovelty, TiltedPiecesOfTopplingStructuresAreDown)
{
    ShapeFixture fixture("layout=dominoes,width=10,dynamite=3,chests=2");
    Castle& castle = *fixture.castle;
    fixture.Step(2);
    EXPECT_LT(castle.GetStageProgress(0, 0.65f), 0.05f);

    b3Quat tilt = b3MakeQuatFromAxisAngle(b3Vec3{ 1.0f, 0.0f, 0.0f }, 50.0f*Math::PI()/180.0f);
    for (int i = 0; i < castle.GetPieceSlots(); i++)
    {
        if (!castle.IsPieceAlive(i) || castle.IsPieceExplosive(i))
            continue;

        b3BodyId body = castle.GetPieceBody(i);
        b3Body_SetTransform(body, b3Body_GetPosition(body), b3MulQuat(tilt, b3Body_GetRotation(body)));
    }

    fixture.Step(1);
    EXPECT_GT(castle.GetStageProgress(0, 0.65f), 0.95f);
}
