#include "o2/stdafx.h"
#include <gtest/gtest.h>

#include "CastleTestHelpers.h"
#include "Castle/CastleEditable.h"

using namespace o2;
using namespace CastleTestHelpers;

namespace
{
    template<typename _type>
    Vector<Ref<_type>> ChildrenOf(const Ref<SceneEditableObject>& object)
    {
        Vector<Ref<_type>> res;
        for (auto& child : object->GetEditableChildren())
        {
            if (auto typed = DynamicCast<_type>(child))
                res.Add(typed);
        }

        return res;
    }

    Ref<SceneEditableObject> ActorOf(CastleFixture& fixture)
    {
        return DynamicCast<SceneEditableObject>(fixture.actor);
    }

    // Counts the calls of the tree's event about the castle's objects while it lives
    struct ChangesCounter
    {
        int calls = 0;
        Function<void(const Ref<SceneEditableObject>&)> handler = [this](const Ref<SceneEditableObject>&) { calls++; };

        ChangesCounter() { o2Scene.onEditableChildrenChanged += handler; }
        ~ChangesCounter() { o2Scene.onEditableChildrenChanged -= handler; }
    };
}

// The castle's actor shows its stages, their structures, the pieces of every structure and the joints of every piece
TEST(CastleEditable, TreeFollowsTheCastle)
{
    CastleFixture fixture(kStoneCastle);
    Castle& castle = *fixture.castle;
    auto actor = ActorOf(fixture);

    auto stages = ChildrenOf<CastleStageEditable>(actor);
    ASSERT_EQ(stages.Count(), castle.GetStagesCount());

    int pieces = 0;
    int joints = 0;
    for (int s = 0; s < stages.Count(); s++)
    {
        auto& stage = stages[s];
        EXPECT_EQ(stage->index, s);
        EXPECT_EQ(stage->GetEditableParent(), actor);
        EXPECT_EQ(stage->layouts, castle.GetStageName(s));
        EXPECT_TRUE(stage->IsEnabledInHierarchy());

        int stageParts = 0;
        for (int p = 0; p < castle.GetPartsCount(); p++)
            stageParts += castle.GetPartStage(p) == s ? 1 : 0;

        auto structures = ChildrenOf<CastleStructureEditable>(stage);
        EXPECT_EQ(structures.Count(), stageParts);
        EXPECT_EQ(stage->structures, structures.Count());

        int stagePieces = 0;
        for (auto& structure : structures)
        {
            EXPECT_EQ(structure->stage, s);
            EXPECT_EQ(structure->GetEditableParent(), stage);
            EXPECT_EQ(castle.GetPartStage(structure->index), s);

            auto structurePieces = ChildrenOf<CastlePieceEditable>(structure);
            EXPECT_EQ(structure->pieces, structurePieces.Count()) << structure->GetName();
            EXPECT_EQ(structure->piecesAlive, structurePieces.Count());
            stagePieces += structurePieces.Count();

            float weight = 0.0f;
            for (auto& piece : structurePieces)
            {
                weight += piece->weight;
                EXPECT_EQ(piece->structure, structure->index);
                EXPECT_EQ(piece->stage, s);
                EXPECT_TRUE(piece->alive);
                EXPECT_FALSE(piece->material.IsEmpty());
                EXPECT_EQ(piece->position, castle.GetPiecePosition(piece->index));

                auto pieceJoints = ChildrenOf<CastleJointEditable>(piece);
                EXPECT_EQ(piece->joints, pieceJoints.Count());
                for (auto& joint : pieceJoints)
                {
                    EXPECT_EQ(joint->piece, piece->index);
                    EXPECT_NE(joint->otherPiece, piece->index);
                    EXPECT_EQ(joint->GetEditableParent(), piece);
                }

                joints += pieceJoints.Count();
            }

            EXPECT_NEAR(structure->weight, weight, 0.01f + weight*1e-4f) << structure->GetName();
        }

        EXPECT_EQ(stage->pieces, stagePieces);
        pieces += stagePieces;
    }

    EXPECT_GT(pieces, 100);
    EXPECT_GT(joints, 100);
}

// A broken piece is shown dimmed with its new state a moment later, and the tree is told to update
TEST(CastleEditable, BrokenPieceUpdatesItsObject)
{
    CastleFixture fixture(kTwoHouses);
    Castle& castle = *fixture.castle;
    auto actor = ActorOf(fixture);

    auto stages = ChildrenOf<CastleStageEditable>(actor);
    ASSERT_FALSE(stages.IsEmpty());
    auto structures = ChildrenOf<CastleStructureEditable>(stages[0]);
    ASSERT_FALSE(structures.IsEmpty());
    auto pieces = ChildrenOf<CastlePieceEditable>(structures[0]);
    ASSERT_FALSE(pieces.IsEmpty());

    Ref<CastlePieceEditable> piece;
    for (auto& candidate : pieces)
    {
        if (candidate->jointsAlive > 0)
        {
            piece = candidate;
            break;
        }
    }

    ASSERT_TRUE(piece);
    ASSERT_TRUE(piece->IsEnabled());
    auto joints = ChildrenOf<CastleJointEditable>(piece);
    ASSERT_EQ(joints.Count(), piece->joints);

    ChangesCounter changes;
    castle.BreakPiece(piece->index);
    fixture.Step(10);

    EXPECT_FALSE(castle.IsPieceAlive(piece->index));
    EXPECT_FALSE(piece->alive);
    EXPECT_FALSE(piece->IsEnabled());
    EXPECT_EQ(piece->jointsAlive, 0);
    for (auto& joint : joints)
    {
        EXPECT_FALSE(joint->alive) << joint->GetName();
        EXPECT_FALSE(joint->IsEnabled());
    }

    EXPECT_LT(structures[0]->piecesAlive, structures[0]->pieces);
    EXPECT_GT(changes.calls, 0);
}

// A cleared castle unties its objects and takes them out of the tree; a new level shows new ones
TEST(CastleEditable, ClearForgetsTheObjects)
{
    CastleFixture fixture(kTwoStages);
    Castle& castle = *fixture.castle;
    auto actor = ActorOf(fixture);

    auto stages = ChildrenOf<CastleStageEditable>(actor);
    ASSERT_EQ(stages.Count(), 2);
    auto structures = ChildrenOf<CastleStructureEditable>(stages[1]);
    ASSERT_FALSE(structures.IsEmpty());

    ChangesCounter changes;
    castle.Clear();

    EXPECT_EQ(changes.calls, 1);
    EXPECT_TRUE(ChildrenOf<CastleEditable>(actor).IsEmpty());
    EXPECT_EQ(stages[0]->GetCastle(), nullptr);
    EXPECT_EQ(structures[0]->GetCastle(), nullptr);

    castle.BuildLevel(7, kTwoHouses);
    fixture.Step(10);

    EXPECT_GE(changes.calls, 2);
    auto rebuilt = ChildrenOf<CastleStageEditable>(actor);
    ASSERT_EQ(rebuilt.Count(), 1);
    EXPECT_NE(rebuilt[0], stages[0]);
    EXPECT_NE(rebuilt[0]->GetID(), stages[0]->GetID());
}

// The objects of a castle can't be moved, deleted or made a prototype in the editor
TEST(CastleEditable, ObjectsStayWhereTheCastlePutThem)
{
    CastleFixture fixture(kTwoHouses);
    auto stages = ChildrenOf<CastleStageEditable>(ActorOf(fixture));
    ASSERT_FALSE(stages.IsEmpty());

    auto& stage = stages[0];
    EXPECT_FALSE(stage->CanBeParentedTo(TypeOf(Actor)));
    EXPECT_FALSE(stage->IsSupportsDeleting());
    EXPECT_FALSE(stage->IsSupportsLinking());
    EXPECT_FALSE(stage->IsSupportsTransforming());
    EXPECT_NE(stage->GetID(), 0u);
    EXPECT_EQ(stage->GetName(), String("Stage 1: ") + fixture.castle->GetStageName(0));
}
