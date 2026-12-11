#include "o2/stdafx.h"
#include "Castle.h"

#include "Castle/CastleDetail.h"
#include "Physics/PhysicsUtils.h"
#include "o2/Render/Render.h"
#include "o2/Utils/Debug/Debug.h"

#include <cmath>

using namespace CastleDetail;

void Castle::UpdateStats(float frameTime, float updateTime)
{
    b3WorldId world = o2Physics3D.GetWorldId();
    float physics = b3World_GetProfile(world).step*0.001f;

    mStats.frames++;
    mStats.frameSum += frameTime;
    mStats.frameMax = Math::Max(mStats.frameMax, frameTime);
    mStats.physicsSum += physics;
    mStats.physicsMax = Math::Max(mStats.physicsMax, physics);
    mStats.updateSum += updateTime;
    mStats.updateMax = Math::Max(mStats.updateMax, updateTime);
    mStats.drawSum += mDrawTime;
    mStats.drawMax = Math::Max(mStats.drawMax, mDrawTime);
    mStats.contactsMax = Math::Max(mStats.contactsMax, b3World_GetCounters(world).contactCount);
    mStats.awakeMax = Math::Max(mStats.awakeMax, GetAwakeBodies());
    mStats.drawCalls = Math::Max(mStats.drawCalls, o2Render.GetDrawCallsCount());

    mStatsTimer -= frameTime;
    if (mStatsTimer > 0.0f)
        return;

    mStatsTimer = 2.0f;

    if (mStats.frames > 0 && !IsSweeping())
    {
        float frames = (float)mStats.frames;
        o2Debug.LogStr(String("Castle stats: ") + String(mStats.frames) + " frames, frame avg " +
                       Milliseconds(mStats.frameSum/frames) + " max " + Milliseconds(mStats.frameMax) +
                       " | physics avg " + Milliseconds(mStats.physicsSum/frames) + " max " +
                       Milliseconds(mStats.physicsMax) +
                       " | castle update avg " + Milliseconds(mStats.updateSum/frames) + " max " +
                       Milliseconds(mStats.updateMax) +
                       " | castle draw avg " + Milliseconds(mStats.drawSum/frames) + " max " +
                       Milliseconds(mStats.drawMax) +
                       " ms | awake " + String(mStats.awakeMax) + ", moved " + String(mStats.movedMax) + ", contacts " +
                       String(mStats.contactsMax) + ", hits " + String(mStats.hits) + ", breaks " +
                       String(mStats.breaks) +
                       ", splits " + String(mStats.splits) + ", bent " + String(mStats.bent) + ", torn joints " +
                       String(mStats.tornJoints) + ", debris " + String(mStats.debris) + ", burning " +
                       String(mStats.burning) + ", pieces " + String(mPieces.Count()) + ", substeps " +
                       String(o2Config.physics3D.subStepCount) + ", draw calls " + String(mStats.drawCalls) +
                       ", destroyed " + String((int)(GetDestruction()*100.0f)) + "%");
    }

    mStats = Stats();
}

void Castle::StartSweepCastle()
{
    typedef CastleArchitect::Layout Layout;

    CastleArchitect::StagePlan plan;
    const int kinds = 18;
    int kind = mSweepIndex%kinds;
    int round = mSweepIndex/kinds;

    switch (kind)
    {
        case 11: plan.layout = Layout::Office; plan.width = 12 + (round%3)*2; plan.floors = 3 + round%3; break;
        case 12: plan.layout = Layout::Skyscraper; plan.width = 12 - (round%2)*4; plan.floors = 12 - round%4; break;
        case 13: plan.layout = Layout::Factory; plan.wall = M::Brick; plan.width = 14 + round%5; break;
        case 14: plan.layout = Layout::WaterTower; plan.width = 5 + round%2; break;
        case 15: plan.layout = Layout::Hangar; plan.width = 14 + round%6; break;
        case 16: plan.layout = Layout::Bridge; plan.width = 16 + round%6; break;
        case 17: plan.layout = Layout::Fort; plan.wall = M::Brick; plan.width = 16 + round%6; plan.iron = 0.5f; break;
        case 0: plan.layout = Layout::House; plan.wall = M::Planks; plan.width = 6 + round%5; break;
        case 1: plan.layout = Layout::House; plan.wall = M::Adobe; plan.width = 8 + round%7; break;
        case 2: plan.layout = Layout::Tower; plan.wall = M::Sandstone; plan.width = 5 + round%3;
                plan.iron = 0.5f; break;
        case 3: plan.layout = Layout::Palisade; plan.width = 12 + round%8; break;
        case 4: plan.layout = Layout::Wall; plan.wall = M::Stone; plan.width = 12 + round%10; plan.iron = 0.4f; break;
        case 5: plan.layout = Layout::Fort; plan.wall = M::Granite; plan.width = 16 + round%6; plan.iron = 0.7f; break;
        default: plan.layout = Layout::Keep; plan.archetype = kind - 6; plan.width = 14 + round%8;
                 plan.iron = 0.3f; break;
    }

    plan.barrels = 2;
    plan.crates = 1;
    plan.dynamite = kind >= 11 ? 1 : 0;
    plan.gas = kind >= 11 ? 1 : 0;
    plan.chests = 2;
    plan.glass = 0.8f;
    plan.budget = kind >= 11 ? 520 : 420;

    Vector<CastleArchitect::StagePlan> plans;
    plans.Add(plan);

    mSweepBuilding = true;
    Build(sweepFirstSeed + mSweepIndex, plans);
    mSweepBuilding = false;

    for (auto& piece : mPieces)
        b3Body_SetAwake(piece.body, true);

    mSweepTime = 0.0f;
}

void Castle::UpdateSweep()
{
    b3WorldId world = o2Physics3D.GetWorldId();

    for (int i = 0; i < sweepStepsPerFrame && mSweepTime < sweepSeconds; i++)
    {
        b3World_Step(world, sweepStep, sweepSubsteps);
        mSweepTime += sweepStep;

        ProcessHits();
        ProcessJoints();
    }

    if (mSweepTime < sweepSeconds)
        return;

    FinishSweepCastle();

    mSweepIndex++;
    if (mSweepIndex < Math::Max(0, sweepFrom) + sweepCastles)
        StartSweepCastle();
    else
    {
        o2Debug.LogStr(String("Sweep done: ") + String(sweepCastles) + " barriers, unstable " + String(mSweepUnstable));
        mSweepIndex = -1;
    }
}

void Castle::FinishSweepCastle()
{
    static const char* kinds[] = { "brick", "wood", "roof", "door", "pole", "glass", "explosive", "metal", "chest" };

    int shifted = 0, fallen = 0, broken = 0, awake = 0, built = 0, bent = 0;
    float worst = 0.0f;
    float shiftLimit = unit*0.25f;

    // The fastest bodies tell what keeps a castle from falling asleep
    int fastest[3] = { -1, -1, -1 };
    float speeds[3] = { 0.0f, 0.0f, 0.0f };

    for (auto& joint : mJoints)
        bent += joint.yielded ? 1 : 0;

    for (int i = 0; i < mPieces.Count(); i++)
    {
        Piece& piece = mPieces[i];
        if (piece.slot >= 0)
            continue;

        built++;
        if (!piece.alive)
        {
            broken++;
            continue;
        }

        float moved = (PhysicsUtils::PointToWorld(b3Body_GetPosition(piece.body)) - piece.home).Length();
        worst = Math::Max(worst, moved);

        if (moved > displacedDistance)
            fallen++;
        else if (moved > shiftLimit)
            shifted++;

        if (b3Body_IsAwake(piece.body))
            awake++;

        b3Vec3 velocity = b3Body_GetLinearVelocity(piece.body);
        b3Vec3 spin = b3Body_GetAngularVelocity(piece.body);
        float speed = std::sqrt(velocity.x*velocity.x + velocity.y*velocity.y + velocity.z*velocity.z) +
            piece.reach/PhysicsUtils::Scale()*std::sqrt(spin.x*spin.x + spin.y*spin.y + spin.z*spin.z);

        for (int k = 0; k < 3; k++)
        {
            if (speed <= speeds[k])
                continue;

            for (int m = 2; m > k; m--)
            {
                speeds[m] = speeds[m - 1];
                fastest[m] = fastest[m - 1];
            }

            speeds[k] = speed;
            fastest[k] = i;
            break;
        }
    }

    bool unstable = fallen + broken > 0 || shifted > built/40;
    if (unstable)
        mSweepUnstable++;

    String moving;
    for (int k = 0; k < 3; k++)
    {
        if (fastest[k] < 0)
            continue;

        const Piece& piece = mPieces[fastest[k]];
        moving += String(" ") + kinds[(int)piece.kind] + "/" + MaterialOf(piece.material).name + "@" +
            String((int)piece.position.z) + ":" + String::Format("%.3f", (double)speeds[k]);
    }

    o2Debug.LogStr(String("Sweep ") + String(mSweepIndex) + ": seed " + String(seed) + " " + GetStageName(0) +
                   ", pieces " + String(built) + ", shifted " + String(shifted) + ", fallen " + String(fallen) +
                   ", broken " +
                   String(broken) + ", worst " + String::Format("%.1f", (double)worst) + ", torn joints " +
                   String(mTornJoints) + " (ties " + String(mTornTies) + "), bent " + String(bent) + ", awake " +
                   String(awake) + ", fastest" + moving + (unstable ? " UNSTABLE" : " ok"));
}

void Castle::StartSweep(int first, int count)
{
    sweepFrom = Math::Max(0, first);
    sweepCastles = Math::Max(1, count);
    mSweepIndex = sweepFrom;
    mSweepUnstable = 0;
    StartSweepCastle();
}
