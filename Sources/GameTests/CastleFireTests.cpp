#include "o2/stdafx.h"
#include <gtest/gtest.h>

#include "CastleTestHelpers.h"
#include "o2/Assets/Types/ActorAsset.h"
#include "o2/Render/Particles/ParticlesEmitterShapes.h"
#include "o2/Scene/Components/ParticlesEmitterComponent.h"

using namespace CastleTestHelpers;

namespace
{
    // A flame of the castle's fire views without pictures: one emitter of world-space particles that stay where born
    Ref<ActorAsset> PlainFlame()
    {
        auto root = mmake<Actor>(ActorCreateMode::NotInScene);
        auto layer = mmake<Actor>(ActorCreateMode::NotInScene);
        auto emitter = layer->AddComponent<ParticlesEmitterComponent>();
        emitter->SetIs3D(true);
        emitter->SetParticlesRelativity(false);
        emitter->SetShape(mmake<SphereParticlesEmitterShape>());
        emitter->SetParticlesPerSecond(120.0f);
        emitter->SetMaxParticles(60);
        emitter->SetParticlesLifetime(0.5f);
        emitter->SetEmissionDuration(1.0f);
        emitter->SetInitialSpeed(0.0f);
        emitter->SetInitialSpeedRange(0.0f);
        emitter->SetLoop(Loop::Repeat);
        emitter->Play();
        root->AddChild(layer);
        return mmake<ActorAsset>(root);
    }

    struct FireFixture : CastleFixture
    {
        float middle = 0.0f;
        int left = -1;
        int right = -1;

        FireFixture() : CastleFixture(kTwoHouses)
        {
            castle->fireEffect = AssetRef<ActorAsset>(PlainFlame());
            castle->maxFires = 1;
            castle->SetFireSpread(100.0f, 0.0f, 0.0f);
            for (auto& material : castle->materials)
                material.burnTime = 0.3f;

            float minX = 1e9f, maxX = -1e9f;
            for (int i = 0; i < castle->GetPieceSlots(); i++)
            {
                if (!castle->IsPieceAlive(i) || !castle->IsPieceWood(i))
                    continue;

                float x = castle->GetPiecePosition(i).x;
                if (x < minX)
                {
                    minX = x;
                    left = i;
                }

                if (x > maxX)
                {
                    maxX = x;
                    right = i;
                }
            }

            middle = (minX + maxX)*0.5f;
        }

        Vector<Vec3F> Flames()
        {
            Vector<Vec3F> points;
            castle->GetFlameParticles(points);
            return points;
        }

        void BurnOut()
        {
            for (int i = 0; i < 120 && castle->GetBurningCount() > 0; i++)
                Step(1);
        }
    };
}

// A flame that showed one piece and goes to the next one starts there whole: none of it is left at the old piece
TEST(CastleFire, ReusedFlameStartsAtItsNewPiece)
{
    FireFixture fixture;
    Castle& castle = *fixture.castle;
    ASSERT_GE(fixture.left, 0);
    ASSERT_GT(castle.GetPiecePosition(fixture.right).x - castle.GetPiecePosition(fixture.left).x, 300.0f);

    castle.Ignite(castle.GetPiecePosition(fixture.left), 1.0f);
    fixture.Step(10);
    ASSERT_EQ(castle.GetFiresShown(), 1);
    ASSERT_FALSE(fixture.Flames().IsEmpty());

    fixture.BurnOut();
    ASSERT_EQ(castle.GetBurningCount(), 0);

    castle.Ignite(castle.GetPiecePosition(fixture.right), 1.0f);
    fixture.Step(1);
    Vector<Vec3F> flames = fixture.Flames();
    ASSERT_FALSE(flames.IsEmpty());
    for (auto& point : flames)
        EXPECT_GT(point.x, fixture.middle) << "a particle at " << point.x << " of the left house's fire";
}

// The flames of a fire gone out die out in the air, then its view is off
TEST(CastleFire, FlamesDieOutAfterTheFire)
{
    FireFixture fixture;
    Castle& castle = *fixture.castle;
    ASSERT_GE(fixture.left, 0);

    castle.Ignite(castle.GetPiecePosition(fixture.left), 1.0f);
    fixture.Step(10);
    ASSERT_FALSE(fixture.Flames().IsEmpty());

    fixture.BurnOut();
    ASSERT_EQ(castle.GetBurningCount(), 0);
    fixture.Step(1);
    EXPECT_FALSE(fixture.Flames().IsEmpty());
    EXPECT_EQ(castle.GetFiresShown(), 1);

    fixture.Step(40);
    EXPECT_TRUE(fixture.Flames().IsEmpty());
    EXPECT_EQ(castle.GetFiresShown(), 0);
}

// A view switched off and on again for another piece emits there from its first frame, not where it was made
TEST(CastleFire, FlameBackOnStartsAtItsNewPiece)
{
    FireFixture fixture;
    Castle& castle = *fixture.castle;
    ASSERT_GE(fixture.left, 0);

    castle.Ignite(castle.GetPiecePosition(fixture.left), 1.0f);
    fixture.Step(10);
    fixture.BurnOut();
    fixture.Step(40);
    ASSERT_EQ(castle.GetFiresShown(), 0);

    castle.Ignite(castle.GetPiecePosition(fixture.right), 1.0f);
    fixture.Step(1);
    Vector<Vec3F> flames = fixture.Flames();
    ASSERT_FALSE(flames.IsEmpty());
    for (auto& point : flames)
        EXPECT_GT(point.x, fixture.middle) << "a particle at " << point.x << " where the view was made";
}
