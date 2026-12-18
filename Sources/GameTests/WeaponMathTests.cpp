#include "o2/stdafx.h"
#include <gtest/gtest.h>

#include "Weapons/WeaponMath.h"

#include <cmath>

using namespace o2;
using namespace WeaponMath;

namespace
{
    ToothCandidate Candidate(int tooth, int piece, float distance)
    {
        ToothCandidate candidate;
        candidate.tooth = tooth;
        candidate.piece = piece;
        candidate.distance = distance;
        return candidate;
    }
}

// Every tooth of the grappling hook takes a piece of its own while there are enough of them
TEST(WeaponMath, TeethBiteDifferentPieces)
{
    Vector<ToothCandidate> candidates;
    candidates.Add(Candidate(0, 7, 5.0f));
    candidates.Add(Candidate(1, 7, 3.0f));
    candidates.Add(Candidate(1, 8, 9.0f));
    candidates.Add(Candidate(2, 9, 4.0f));
    candidates.Add(Candidate(3, 9, 6.0f));
    candidates.Add(Candidate(3, 10, 12.0f));

    Vector<int> bitten = AssignTeeth(candidates, 4);
    ASSERT_EQ(bitten.Count(), 4);
    EXPECT_EQ(bitten[1], 7);
    EXPECT_EQ(bitten[2], 9);
    EXPECT_EQ(bitten[3], 10);

    // Tooth 0 found only piece 7, already taken: it shares it rather than hang in the air
    EXPECT_EQ(bitten[0], 7);
}

TEST(WeaponMath, ToothWithoutPieceStaysInTheAir)
{
    Vector<ToothCandidate> candidates;
    candidates.Add(Candidate(2, 4, 1.0f));

    Vector<int> bitten = AssignTeeth(candidates, 4);
    EXPECT_EQ(bitten[0], -1);
    EXPECT_EQ(bitten[1], -1);
    EXPECT_EQ(bitten[2], 4);
    EXPECT_EQ(bitten[3], -1);
}

// The discharge runs along a row of pieces as far as their spacing allows; iron carries it over a wider gap
TEST(WeaponMath, ArcChainJumpsAndIronCarriesFurther)
{
    Vector<Vec3F> points;
    Vector<int> metal;
    for (int i = 0; i < 5; i++)
    {
        points.Add(Vec3F((float)i*100.0f, 0.0f, 0.0f));
        metal.Add(0);
    }

    points.Add(Vec3F(800.0f, 0.0f, 0.0f)); // 400 past the last one
    metal.Add(0);

    auto chain = BuildArcChain(points, metal, 0, 150.0f, 450.0f, 20, 2);
    EXPECT_EQ(chain.Count(), 4);
    for (auto& jump : chain)
        EXPECT_NE(jump.to, 5);

    metal[4] = 1;
    chain = BuildArcChain(points, metal, 0, 150.0f, 450.0f, 20, 2);
    ASSERT_EQ(chain.Count(), 5);
    EXPECT_EQ(chain.Last().from, 4);
    EXPECT_EQ(chain.Last().to, 5);
}

TEST(WeaponMath, ArcChainKeepsToItsJumps)
{
    Vector<Vec3F> points;
    Vector<int> metal;
    for (int i = 0; i < 30; i++)
    {
        points.Add(Vec3F((float)(i % 6)*50.0f, (float)(i/6)*50.0f, 0.0f));
        metal.Add(0);
    }

    auto chain = BuildArcChain(points, metal, 0, 80.0f, 200.0f, 7, 2);
    EXPECT_EQ(chain.Count(), 7);

    // Every point is struck once
    Vector<int> struck;
    struck.Add(0);
    for (auto& jump : chain)
    {
        EXPECT_FALSE(struck.Contains(jump.to));
        EXPECT_TRUE(struck.Contains(jump.from));
        struck.Add(jump.to);
    }
}

// The two balls leave side by side, flying apart and turning around each other, and keep the course on average
TEST(WeaponMath, ChainShotSplitsAroundTheCourse)
{
    Vec3F muzzle(10.0f, 20.0f, 30.0f);
    Vec3F velocity(0.0f, 2000.0f, 600.0f);
    Vec3F positionA, velocityA, positionB, velocityB;
    SplitChainShot(muzzle, velocity, 60.0f, 400.0f, 650.0f, positionA, velocityA, positionB, velocityB);

    Vec3F middle = (positionA + positionB)*0.5f;
    EXPECT_NEAR((middle - muzzle).Length(), 0.0f, 0.01f);
    EXPECT_NEAR((positionB - positionA).Length(), 60.0f, 0.01f);

    // Across the course and level
    Vec3F across = (positionB - positionA).Normalized();
    EXPECT_NEAR(across.Dot(velocity.Normalized()), 0.0f, 0.001f);
    EXPECT_NEAR(across.z, 0.0f, 0.001f);

    Vec3F average = (velocityA + velocityB)*0.5f;
    EXPECT_NEAR((average - velocity).Length(), 0.0f, 0.01f);

    // They part along the line between them and turn the opposite ways
    EXPECT_GT((velocityB - velocityA).Dot(across), 0.0f);
    Vec3F relative = velocityB - velocityA;
    Vec3F turning = relative - across*relative.Dot(across);
    EXPECT_NEAR(turning.Length(), 1300.0f, 1.0f);
}

TEST(WeaponMath, StreamShotsFollowRateAndSpin)
{
    float carry = 0.0f;
    int shots = 0;
    for (int i = 0; i < 60; i++)
        shots += TakeStreamShots(18.0f, 1.0f, 1.0f/60.0f, carry);

    EXPECT_NEAR((float)shots, 18.0f, 1.0f);

    carry = 0.0f;
    shots = 0;
    for (int i = 0; i < 60; i++)
        shots += TakeStreamShots(18.0f, 0.5f, 1.0f/60.0f, carry);

    EXPECT_NEAR((float)shots, 9.0f, 1.0f);
}

TEST(WeaponMath, ChaseViewStaysBehindAndAbove)
{
    Vec3F eye, look;
    ChaseView(Vec3F(0.0f, 1000.0f, 300.0f), Vec3F(0.0f, 2000.0f, 0.0f), 400.0f, 150.0f, 800.0f, eye, look);

    EXPECT_NEAR(eye.y, 600.0f, 0.01f);
    EXPECT_NEAR(eye.z, 450.0f, 0.01f);
    EXPECT_NEAR(look.y, 1800.0f, 0.01f);
}

// The chain of a chain shot is a rope: slack while the balls are close, holding the pair at its length when they part
TEST(WeaponMath, RopeHoldsThePairAtItsLength)
{
    b3WorldDef worldDef = b3DefaultWorldDef();
    worldDef.gravity = b3Vec3{ 0.0f, 0.0f, 0.0f };
    b3WorldId world = b3CreateWorld(&worldDef);

    auto makeBall = [&](float x, float vx, float vy)
    {
        b3BodyDef bodyDef = b3DefaultBodyDef();
        bodyDef.type = b3_dynamicBody;
        bodyDef.position = b3Pos{ x, 0.0f, 0.0f };
        bodyDef.linearVelocity = b3Vec3{ vx, vy, 0.0f };
        b3BodyId body = b3CreateBody(world, &bodyDef);

        b3Sphere sphere = { b3Vec3{ 0.0f, 0.0f, 0.0f }, 0.2f };
        b3ShapeDef shapeDef = b3DefaultShapeDef();
        b3CreateSphereShape(body, &shapeDef, &sphere);
        return body;
    };

    b3BodyId a = makeBall(-0.3f, -4.0f, 6.0f);
    b3BodyId b = makeBall(0.3f, 4.0f, -6.0f);

    b3DistanceJointDef rope = MakeRope(a, b, 2.4f);
    b3CreateDistanceJoint(world, &rope);

    float longest = 0.0f;
    float shortestLater = 100.0f;
    for (int step = 0; step < 240; step++)
    {
        b3World_Step(world, 1.0f/60.0f, 4);

        b3Pos pa = b3Body_GetPosition(a);
        b3Pos pb = b3Body_GetPosition(b);
        float dx = (float)(pb.x - pa.x), dy = (float)(pb.y - pa.y), dz = (float)(pb.z - pa.z);
        float distance = std::sqrt(dx*dx + dy*dy + dz*dz);
        longest = Math::Max(longest, distance);
        if (step > 60)
            shortestLater = Math::Min(shortestLater, distance);
    }

    b3DestroyWorld(world);

    EXPECT_LT(longest, 2.4f*1.05f);
    EXPECT_GT(shortestLater, 2.4f*0.6f);
}

// A shot lands within the error of the weapon, across the way to the target, and spreads over the whole disc
TEST(WeaponMath, MissStaysInTheDiscAcrossTheWay)
{
    Vec3F muzzle(0.0f, 0.0f, 50.0f);
    Vec3F target(300.0f, 2500.0f, 400.0f);
    Vec3F way = (target - muzzle).Normalized();
    float error = 130.0f;

    float farthest = 0.0f, sum = 0.0f;
    bool left = false, right = false, above = false, below = false;
    const int count = 400;
    for (int i = 0; i < count; i++)
    {
        Vec3F miss = WeaponMath::PickMiss(muzzle, target, error, (float)(i % 20)/20.0f, (float)(i/20 + 0.5f)/20.0f);
        float distance = miss.Length();
        EXPECT_LE(distance, error + 0.01f);
        EXPECT_NEAR(miss.Dot(way), 0.0f, 0.01f);
        farthest = Math::Max(farthest, distance);
        sum += distance;
        left = left || miss.x < -error*0.5f;
        right = right || miss.x > error*0.5f;
        above = above || miss.z > error*0.5f;
        below = below || miss.z < -error*0.5f;
    }

    EXPECT_GT(farthest, error*0.95f);
    EXPECT_NEAR(sum/(float)count, error*2.0f/3.0f, error*0.05f);
    EXPECT_TRUE(left && right && above && below);
}

// A fully upgraded weapon without an error hits where it is aimed
TEST(WeaponMath, NoErrorNoMiss)
{
    Vec3F miss = WeaponMath::PickMiss(Vec3F(), Vec3F(0.0f, 2000.0f, 0.0f), 0.0f, 0.3f, 0.9f);
    EXPECT_FLOAT_EQ(miss.Length(), 0.0f);
}

// The mark is as wide as the miss of the weapon plus the scatter of its projectiles at the distance, never too small
TEST(WeaponMath, MarkShowsWhereTheShotMayLand)
{
    EXPECT_FLOAT_EQ(WeaponMath::MarkRadius(130.0f, 0.0f, 2500.0f, 30.0f), 130.0f);
    EXPECT_FLOAT_EQ(WeaponMath::MarkRadius(12.0f, 0.0f, 2500.0f, 30.0f), 30.0f);
    EXPECT_NEAR(WeaponMath::MarkRadius(56.0f, 4.0f, 2000.0f, 30.0f), 56.0f + 2000.0f*std::tan(Math::Deg2rad(4.0f)),
                0.01f);
    EXPECT_GT(WeaponMath::MarkRadius(90.0f, 0.0f, 0.0f, 30.0f), WeaponMath::MarkRadius(30.0f, 0.0f, 0.0f, 30.0f));
}

// A point past the reach of the weapon's own speed gets the speed that reaches it: both arcs land on it
TEST(WeaponMath, FarAimGetsTheSpeedToReachIt)
{
    const float gravity = 980.0f;
    for (float height : { -300.0f, 0.0f, 400.0f })
    {
        const float distance = 4200.0f;
        float speed = ReachSpeed(distance, height, gravity);
        float speedSqr = speed*speed;
        float discriminant = speedSqr*speedSqr - gravity*(gravity*distance*distance + 2.0f*height*speedSqr);
        ASSERT_GE(discriminant, 0.0f);

        for (float sign : { 1.0f, -1.0f })
        {
            float angle = std::atan((speedSqr + sign*std::sqrt(discriminant))/(gravity*distance));
            float horizontal = std::cos(angle)*speed;
            float time = distance/horizontal;
            float landed = std::sin(angle)*speed*time - 0.5f*gravity*time*time;
            EXPECT_NEAR(landed, height, 1.0f);
        }
    }

    EXPECT_LT(ReachSpeed(1000.0f, 0.0f, gravity), 1100.0f);
}

// Above everything at a far stage: the plane through the castle's origin lay behind the battery and turned the gun back
TEST(WeaponMath, BackdropStandsBehindTheStageInPlay)
{
    const Vec3F eye(0.0f, -217.0f, 700.0f);
    const Vec3F muzzle(0.0f, 383.0f, 120.0f);
    const Vec3F direction = Vec3F(0.1f, 0.7f, 0.7f).Normalized();

    Vec3F point = BackdropPoint(eye, direction, muzzle, 3771.0f, 300.0f);
    EXPECT_NEAR(point.y, 3771.0f, 0.5f);
    EXPECT_NEAR((point - eye).Normalized().Dot(direction), 1.0f, 1e-4f);

    Vec3F behind = BackdropPoint(eye, direction, muzzle, 0.0f, 300.0f);
    EXPECT_GE(behind.y, muzzle.y + 300.0f - 0.5f);
}

// A ray straight up or leaning back still gives a finite point ahead of the battery, above it
TEST(WeaponMath, SteepRayStillAimsAhead)
{
    const Vec3F eye(0.0f, -217.0f, 700.0f);
    const Vec3F muzzle(0.0f, 383.0f, 120.0f);
    for (Vec3F direction : { Vec3F(0.0f, 0.0f, 1.0f), Vec3F(0.0f, -0.2f, 1.0f).Normalized(), Vec3F(0.3f, 0.01f, 1.0f).Normalized() })
    {
        Vec3F point = BackdropPoint(eye, direction, muzzle, 3771.0f, 300.0f);
        EXPECT_TRUE(std::isfinite(point.x) && std::isfinite(point.y) && std::isfinite(point.z));
        EXPECT_GE(point.y, muzzle.y + 300.0f - 0.5f);
        EXPECT_GT(point.z, muzzle.z);
        EXPECT_LT(point.z, 100000.0f);
    }
}

// A point under the cursor behind or beside the battery is pushed ahead along the line of fire; one ahead stays
TEST(WeaponMath, TargetIsKeptAheadOfTheBattery)
{
    const Vec3F muzzle(40.0f, 383.0f, 120.0f);

    Vec3F behind = KeepAhead(muzzle, Vec3F(-90.0f, 100.0f, 30.0f), 300.0f);
    EXPECT_NEAR(behind.y, 683.0f, 0.01f);
    EXPECT_NEAR(behind.x, -90.0f, 0.01f);
    EXPECT_NEAR(behind.z, 30.0f, 0.01f);

    Vec3F ahead(500.0f, 2900.0f, 600.0f);
    Vec3F kept = KeepAhead(muzzle, ahead, 300.0f);
    EXPECT_NEAR((kept - ahead).Length(), 0.0f, 1e-3f);
}
