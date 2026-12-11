#include "o2/stdafx.h"
#include "Projectile.h"

#include "Effects/EffectPool.h"
#include "Effects/SoundBank.h"
#include "Physics/PhysicsUtils.h"
#include "Weapons/ChainLinks.h"
#include "Weapons/WeaponMath.h"

#include <cmath>

namespace
{
    b3BodyId OtherBody(b3JointId joint, b3BodyId self)
    {
        b3BodyId a = b3Joint_GetBodyA(joint);
        return PhysicsUtils::SameBody(a, self) ? b3Joint_GetBodyB(joint) : a;
    }

    b3JointId Weld(b3BodyId a, b3BodyId b, const Vec3F& point)
    {
        b3Pos anchor = PhysicsUtils::ToPhysics(point);
        b3WeldJointDef weld = b3DefaultWeldJointDef();
        weld.base.bodyIdA = a;
        weld.base.bodyIdB = b;
        weld.base.localFrameA.p = b3Body_GetLocalPoint(a, anchor);
        weld.base.localFrameA.q = b3Conjugate(b3Body_GetRotation(a));
        weld.base.localFrameB.p = b3Body_GetLocalPoint(b, anchor);
        weld.base.localFrameB.q = b3Conjugate(b3Body_GetRotation(b));
        weld.base.collideConnected = false;
        PhysicsUtils::OrderWeldBodies(weld);
        return b3CreateWeldJoint(b3Body_GetWorld(a), &weld);
    }

    // Pieces near a tooth tip: the closest point of every castle shape around it
    struct ToothSearch
    {
        Castle*  castle = nullptr;
        b3Vec3   tip = {};
        float    grip = 0.0f;
        int      tooth = 0;
        Vector<WeaponMath::ToothCandidate>* candidates = nullptr;
    };

    bool CollectToothPiece(b3ShapeId shape, void* context)
    {
        auto search = (ToothSearch*)context;
        int piece = search->castle->FindPiece(b3Shape_GetBody(shape));
        if (piece < 0)
            return true;

        b3Vec3 closest = b3Shape_GetClosestPoint(shape, search->tip);
        b3Vec3 delta = b3Sub(closest, search->tip);
        float distance = std::sqrt(b3Dot(delta, delta));
        if (distance > search->grip)
            return true;

        WeaponMath::ToothCandidate candidate;
        candidate.tooth = search->tooth;
        candidate.piece = piece;
        candidate.distance = distance;
        search->candidates->Add(candidate);
        return true;
    }

    // Pieces the chain passes through in one step
    struct ChainSearch
    {
        Castle*       castle = nullptr;
        Vector<int>   pieces;
        Vector<Vec3F> points;
    };

    float CollectChainPiece(b3ShapeId shape, b3Pos point, b3Vec3 normal, float fraction, uint64_t material,
                            int triangle, int child, void* context)
    {
        auto search = (ChainSearch*)context;
        int piece = search->castle->FindPiece(b3Shape_GetBody(shape));
        if (piece >= 0 && !search->pieces.Contains(piece))
        {
            search->pieces.Add(piece);
            search->points.Add(PhysicsUtils::PointToWorld(point));
        }

        return 1.0f;
    }
}

void Projectile::UpdateHarpoon(float dt)
{
    if (mRopeLeft <= 0.0f)
        return;

    auto body = DynamicCast<RigidBody3D>(GetActor());
    b3BodyId id = body->GetBodyId();

    TearTeeth();

    Vector<b3BodyId> dragged;
    bool holds = !B3_IS_NULL(mStick) && b3Joint_IsValid(mStick);
    if (holds && !B3_IS_NULL(mStickBody) && b3Body_IsValid(mStickBody) && b3Body_GetType(mStickBody) == b3_dynamicBody)
        dragged.Add(mStickBody);

    for (auto& tooth : mTeeth)
    {
        if (!b3Joint_IsValid(tooth))
            continue;

        holds = true;
        b3BodyId other = OtherBody(tooth, id);
        bool listed = false;
        for (auto& body : dragged)
            listed = listed || PhysicsUtils::SameBody(body, other);

        if (b3Body_GetType(other) == b3_dynamicBody && !listed)
            dragged.Add(other);
    }

    for (auto& grab : mGrabs)
    {
        if (b3Joint_IsValid(grab))
            dragged.Add(OtherBody(grab, id));
    }

    // The hook was torn out, or all it held broke
    if (!holds && dragged.IsEmpty())
    {
        Unhook();
        return;
    }

    mRopeLeft -= dt;
    if (mRopeLeft <= 0.0f)
    {
        Unhook();
        return;
    }

    // Pulled harder than it holds, a single weld tears out
    if (!B3_IS_NULL(mStick) && b3Joint_IsValid(mStick) && !IsHeldFree(OtherBody(mStick, id)))
    {
        b3Vec3 force = b3Joint_GetConstraintForce(mStick);
        if (force.x*force.x + force.y*force.y + force.z*force.z > holdForce*holdForce)
        {
            b3DestroyJoint(mStick, true);
            mStick = {};
            if (GetBitingTeeth() == 0)
            {
                Unhook();
                return;
            }
        }
    }

    // A boulder dragged through the site lets go of the hook: it brakes there, before the battery
    auto castle = mCastle.Lock();
    bool boulder = false;
    for (auto& part : dragged)
    {
        if (castle && castle->IsBoulderThrough(part))
        {
            Unhook();
            return;
        }

        boulder = boulder || (castle && castle->IsBoulder(part));
    }

    if (!mPulling)
        return;

    mHoldTime += dt;

    Vec3F toAnchor = mRopeAnchor - GetPosition();
    float distance = toAnchor.Length();
    if (distance < releaseDistance || mHookDistance - distance > pullTravel)
    {
        Unhook();
        return;
    }

    dragged.Add(id);
    float mass = 0.0f;
    for (auto& part : dragged)
        mass += b3Body_GetMass(part);

    Vec3F direction = toAnchor*(1.0f/distance);

    // A boulder comes straight down its slope onto what stands below it, not aside to the winch
    if (boulder)
        direction = Vec3F(0.0f, direction.y, direction.z).Normalized();

    float limit = Math::Min(pullForceMax, pullForce + pullRamp*mHoldTime);

    for (auto& part : dragged)
    {
        float share = b3Body_GetMass(part)/Math::Max(mass, 0.001f);
        Vec3F velocity = PhysicsUtils::VectorToWorld(b3Body_GetLinearVelocity(part));
        float along = velocity.Dot(direction)/PhysicsUtils::Scale();
        float wanted = Math::Clamp((pullSpeed - along)*b3Body_GetMass(part)/Math::Max(dt, 0.001f), 0.0f, limit*share);
        b3Vec3 impulse = PhysicsUtils::VectorToPhysics(direction*(wanted*dt*PhysicsUtils::Scale()));
        b3Body_ApplyLinearImpulseToCenter(part, impulse, true);
    }
}

void Projectile::TearTeeth()
{
    auto body = DynamicCast<RigidBody3D>(GetActor());
    b3BodyId id = body->GetBodyId();
    for (auto& tooth : mTeeth)
    {
        if (B3_IS_NULL(tooth) || !b3Joint_IsValid(tooth) || IsHeldFree(OtherBody(tooth, id)))
            continue;

        b3Vec3 force = b3Joint_GetConstraintForce(tooth);
        if (force.x*force.x + force.y*force.y + force.z*force.z > holdForce*holdForce)
        {
            b3DestroyJoint(tooth, true);
            tooth = {};
        }
    }
}

bool Projectile::IsHeldFree(b3BodyId body) const
{
    if (B3_IS_NULL(body) || !b3Body_IsValid(body) || b3Body_GetType(body) != b3_dynamicBody)
        return false;

    b3JointId joints[32];
    int count = b3Body_GetJoints(body, joints, 32);
    if (count >= 32)
        return false;

    auto mine = [&](b3JointId joint)
    {
        auto same = [&](b3JointId other) { return !B3_IS_NULL(other) && B3_ID_EQUALS(other, joint); };
        if (same(mStick))
            return true;

        for (auto& tooth : mTeeth)
        {
            if (same(tooth))
                return true;
        }

        for (auto& grab : mGrabs)
        {
            if (same(grab))
                return true;
        }

        return false;
    };

    for (int i = 0; i < count; i++)
    {
        if (!mine(joints[i]))
            return false;
    }

    return true;
}

void Projectile::Unhook()
{
    if (!B3_IS_NULL(mStick) && b3Joint_IsValid(mStick))
        b3DestroyJoint(mStick, true);

    for (auto& grab : mGrabs)
    {
        if (b3Joint_IsValid(grab))
            b3DestroyJoint(grab, true);
    }

    for (auto& tooth : mTeeth)
    {
        if (!B3_IS_NULL(tooth) && b3Joint_IsValid(tooth))
            b3DestroyJoint(tooth, true);
    }

    mGrabs.clear();
    mTeeth.clear();
    mStickBody = {};
    mHoldTime = 0.0f;

    // Lies a moment where it fell, then goes; it never bites again
    mStick = {};
    mStuck = false;
    mPulling = false;
    mReleased = true;
    mRopeLeft = 0.0f;
    mAge = lifetime - 1.5f;
    mFlying = true;
    mHit = true;
}

bool Projectile::Cut(int piece, const Vec3F& point)
{
    auto castle = mCastle.Lock();
    if (!castle || !castle->IsPieceAlive(piece))
        return false;

    if (metalStops && castle->IsPieceMetal(piece))
        return false;

    if (cutThickness > 0.0f && !castle->IsPieceWood(piece) && castle->GetPieceThickness(piece) >= cutThickness)
        return false;

    castle->BreakPiece(piece);
    EffectPool::Play(cutEffect, point);
    if (spin != 0.0f)
        SoundBank::PlayAt("saw_cut", point);

    return true;
}

void Projectile::Stick(b3BodyId other, bool otherValid, const Vec3F& point)
{
    auto body = DynamicCast<RigidBody3D>(GetActor());
    b3BodyId id = body->GetBodyId();
    auto castle = mCastle.Lock();

    // The hit may have broken what it hit: its body is gone by now
    otherValid = otherValid && b3Body_IsValid(other);

    mStuck = true;
    mFlying = false;
    body->SetIsFixedRotation(false);
    b3Body_SetGravityScale(id, 1.0f);

    if (harpoon)
    {
        mRopeLeft = ropeTime;
        mPulls = 0;
        mHookDistance = (mRopeAnchor - point).Length();
    }

    if (harpoon && !teeth.IsEmpty())
    {
        BiteTeeth(other, otherValid, point);
        return;
    }

    bool piece = otherValid && castle && castle->FindPiece(other) >= 0;
    if (!otherValid || (!piece && b3Body_GetType(other) != b3_staticBody))
        return;

    b3Body_SetLinearVelocity(id, b3Vec3{ 0.0f, 0.0f, 0.0f });
    b3Body_SetAngularVelocity(id, b3Vec3{ 0.0f, 0.0f, 0.0f });

    mStick = Weld(id, other, point);
    mStickBody = other;

    // A strong pull tears a harpoon out (joint force threshold); it drags a bundle of pieces around the held one
    if (harpoon)
    {
        b3Joint_SetForceThreshold(mStick, holdForce);
        if (piece && castle)
            castle->GrabAround(id, other, point, grabRadius, grabCount, mGrabs);
    }
}

void Projectile::BiteTeeth(b3BodyId other, bool otherValid, const Vec3F& point)
{
    auto body = DynamicCast<RigidBody3D>(GetActor());
    b3BodyId id = body->GetBodyId();
    auto castle = mCastle.Lock();

    Vec3F course = mVelocity.SqrLength() > 1.0f ? mVelocity.Normalized() : Vec3F(0.0f, 1.0f, 0.0f);
    b3Body_SetTransform(id, PhysicsUtils::ToPhysics(GetPosition() + course*bite), b3Body_GetRotation(id));
    b3Body_SetLinearVelocity(id, b3Vec3{ 0.0f, 0.0f, 0.0f });
    b3Body_SetAngularVelocity(id, b3Vec3{ 0.0f, 0.0f, 0.0f });

    int hitPiece = otherValid && castle ? castle->FindPiece(other) : -1;
    Quat rotation = FromBox3D(b3Body_GetRotation(id));
    Vec3F origin = PhysicsUtils::PointToWorld(b3Body_GetPosition(id));

    Vector<Vec3F> tips;
    Vector<WeaponMath::ToothCandidate> candidates;
    float grip = toothGrip/PhysicsUtils::Scale();
    for (int i = 0; i < teeth.Count(); i++)
    {
        Vec3F tip = origin + rotation*teeth[i];
        tips.Add(tip);
        if (!castle)
            continue;

        ToothSearch search;
        search.castle = castle.Get();
        search.tip = PhysicsUtils::ToPhysics(tip);
        search.grip = grip;
        search.tooth = i;
        search.candidates = &candidates;

        b3AABB box;
        box.lowerBound = b3Vec3{ search.tip.x - grip, search.tip.y - grip, search.tip.z - grip };
        box.upperBound = b3Vec3{ search.tip.x + grip, search.tip.y + grip, search.tip.z + grip };

        b3QueryFilter filter = b3DefaultQueryFilter();
        filter.categoryBits = PhysicsLayers::Projectile;
        filter.maskBits = PhysicsLayers::Piece;
        b3World_OverlapAABB(o2Physics3D.GetWorldId(), box, filter, CollectToothPiece, &search);
    }

    // The piece it hit is never left out: the tooth nearest to it takes it when no tooth reaches it
    if (hitPiece >= 0)
    {
        bool reached = false;
        for (auto& candidate : candidates)
            reached = reached || candidate.piece == hitPiece;

        if (!reached && !tips.IsEmpty())
        {
            int nearest = 0;
            for (int i = 1; i < tips.Count(); i++)
            {
                if ((tips[i] - point).SqrLength() < (tips[nearest] - point).SqrLength())
                    nearest = i;
            }

            WeaponMath::ToothCandidate candidate;
            candidate.tooth = nearest;
            candidate.piece = hitPiece;
            candidate.distance = grip*2.0f;
            candidates.Add(candidate);
        }
    }

    Vector<int> bitten = WeaponMath::AssignTeeth(candidates, teeth.Count());
    for (int i = 0; i < bitten.Count(); i++)
    {
        if (bitten[i] < 0)
            continue;

        b3BodyId pieceBody = castle->GetPieceBody(bitten[i]);
        if (B3_IS_NULL(pieceBody) || !b3Body_IsValid(pieceBody))
            continue;

        b3JointId tooth = Weld(id, pieceBody, tips[i]);
        b3Joint_SetForceThreshold(tooth, holdForce);
        b3Body_SetAwake(pieceBody, true);
        mTeeth.push_back(tooth);
    }

    if (!mTeeth.empty())
    {
        if (hitPiece >= 0)
            castle->GrabAround(id, other, point, grabRadius, grabCount, mGrabs);

        return;
    }

    if (otherValid && b3Body_IsValid(other) && b3Body_GetType(other) == b3_staticBody)
    {
        mStick = Weld(id, other, point);
        mStickBody = other;
        b3Joint_SetForceThreshold(mStick, holdForce);
    }
}

void Projectile::UpdateChain()
{
    auto partner = mPartner.Lock();
    auto links = GetActor()->GetComponent<ChainLinks>();
    bool together = partner && !partner->IsDead() && !mDead;

    if (!mLeader || !together)
    {
        if (mLeader)
            BreakChain();

        if (links && links->IsShown())
            links->Hide();

        return;
    }

    if (!mChainMade)
    {
        if (mPending || partner->mPending)
            return;

        auto body = DynamicCast<RigidBody3D>(GetActor());
        auto other = DynamicCast<RigidBody3D>(partner->GetActor());

        b3DistanceJointDef rope = WeaponMath::MakeRope(body->GetBodyId(), other->GetBodyId(),
                                                       chainLength/PhysicsUtils::Scale());
        mChain = b3CreateDistanceJoint(o2Physics3D.GetWorldId(), &rope);
        mChainMade = true;

        if (links)
            links->Track(body->GetBodyId(), other->GetBodyId(), chainLength);
    }
}

void Projectile::CutWithChain()
{
    auto castle = mCastle.Lock();
    auto partner = mPartner.Lock();
    if (!castle || !partner || mCutsLeft <= 0)
        return;

    Vec3F from = GetPosition();
    Vec3F to = partner->GetPosition();

    ChainSearch search;
    search.castle = castle.Get();

    b3QueryFilter filter = b3DefaultQueryFilter();
    filter.categoryBits = PhysicsLayers::Projectile;
    filter.maskBits = PhysicsLayers::Piece;
    b3World_CastRay(o2Physics3D.GetWorldId(), PhysicsUtils::ToPhysics(from), PhysicsUtils::VectorToPhysics(to - from),
                    filter, CollectChainPiece, &search);

    for (int i = 0; i < search.pieces.Count() && mCutsLeft > 0; i++)
    {
        int piece = search.pieces[i];
        if (Cut(piece, search.points[i]))
        {
            mCutsLeft--;
            continue;
        }

        if (std::find(mChainTouched.begin(), mChainTouched.end(), piece) != mChainTouched.end())
            continue;

        mChainTouched.push_back(piece);
        castle->DamagePieceBy(piece, chainDamage);
    }
}

void Projectile::ShowLinks(bool visible)
{
    if (auto links = GetActor()->GetComponent<ChainLinks>())
    {
        if (!visible)
            links->Hide();
    }
}

void Projectile::BreakChain()
{
    if (!B3_IS_NULL(mChain) && b3Joint_IsValid(mChain))
        b3DestroyJoint(mChain, true);

    mChain = {};
    mChainMade = false;
    ShowLinks(false);
}
