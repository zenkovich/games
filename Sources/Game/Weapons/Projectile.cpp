#include "o2/stdafx.h"
#include "Projectile.h"

#include "Effects/EffectPool.h"
#include "Effects/SoundBank.h"
#include "Physics/PhysicsUtils.h"
#include "Render/SceneLighting.h"
#include "Weapons/ChainLinks.h"
#include "Weapons/WeaponMath.h"
#include "o2/Scene/Scene.h"

#include <cmath>

namespace
{
    bool SameBody(b3BodyId a, b3BodyId b)
    {
        return a.index1 == b.index1 && a.generation == b.generation && a.world0 == b.world0;
    }

    // Projectile models look along +Y
    Quat Heading(const Vec3F& direction)
    {
        Vec3F forward = direction.Normalized();
        return Quat::FromAxisAngle(Vec3F(0.0f, 0.0f, 1.0f), std::atan2(-forward.x, forward.y))*
            Quat::FromAxisAngle(Vec3F(1.0f, 0.0f, 0.0f), std::asin(Math::Clamp(forward.z, -1.0f, 1.0f)));
    }

    b3BodyId OtherBody(b3JointId joint, b3BodyId self)
    {
        b3BodyId a = b3Joint_GetBodyA(joint);
        return SameBody(a, self) ? b3Joint_GetBodyB(joint) : a;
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

    // One disc hull per size for the whole game: the shapes made of it refer to it
    b3HullData* GetDiscHull(float radius, float thickness)
    {
        struct Disc { float radius; float thickness; b3HullData* hull; };
        static std::vector<Disc> discs;
        for (auto& disc : discs)
        {
            if (disc.radius == radius && disc.thickness == thickness)
                return disc.hull;
        }

        b3HullData* cylinder = b3CreateCylinder(thickness, radius, -thickness*0.5f, 16);
        float half = std::sqrt(0.5f);
        b3Transform turn = { b3Vec3{ 0.0f, 0.0f, 0.0f }, b3Quat{ b3Vec3{ half, 0.0f, 0.0f }, half } };
        b3HullData* hull = b3CloneAndTransformHull(cylinder, turn, b3Vec3{ 1.0f, 1.0f, 1.0f });
        b3DestroyHull(cylinder);
        discs.push_back({ radius, thickness, hull });
        return hull;
    }
}

// A shot is launched many times: its actor is switched off when the flight is over and reused
void Projectile::Launch(const Ref<Castle>& castle, const Vec3F& velocity)
{
    mCastle = castle;
    mVelocity = velocity;
    mPierceLeft = pierce;
    mAge = 0.0f;
    mPending = true;
    mFlying = false;
    mHit = false;
    mExploded = false;
    mDead = false;
    mStuck = false;
    mPulling = false;
    mRopeLeft = 0.0f;
    mHoldTime = 0.0f;
    mStickBody = {};
    mGrabs.clear();
    mTeeth.clear();
    mReleased = false;
    mSplashed = false;
    mFuelLeft = powered ? fuel : 0.0f;
    mSplitWanted = false;
    mSplit = false;
    mFalling = 0.0f;
    mStick = {};
    mLastHitsSignature = 0;
    mPartner = nullptr;
    mLeader = false;
    mChain = {};
    mChainMade = false;
    mCutsLeft = chainCuts;
    mChainTouched.clear();
    mSpin = spin;
    mPulls = 0;
}

bool Projectile::TakeExplosion()
{
    bool exploded = mExploded;
    mExploded = false;
    return exploded;
}

bool Projectile::TakeSplash(Vec3F& point)
{
    if (!mSplashed)
        return false;

    mSplashed = false;
    point = mSplashPoint;
    return true;
}

bool Projectile::IsDead() const
{
    return mDead;
}

bool Projectile::IsControllable() const
{
    if (mDead)
        return false;

    if (harpoon)
        return mStuck && mRopeLeft > 0.0f && !mReleased;

    if (clusterCount > 0)
        return mFlying && !mHit && !mSplit;

    return false;
}

bool Projectile::IsFlying() const
{
    return (mFlying || mPending) && !mHit && !mDead;
}

bool Projectile::IsHooked() const
{
    return harpoon && mStuck && mRopeLeft > 0.0f && !mDead && !mReleased;
}

bool Projectile::HasRope() const
{
    return harpoon && !mDead && !mReleased && ((mFlying && !mHit) || IsHooked());
}

int Projectile::GetBitingTeeth() const
{
    int count = 0;
    for (auto& tooth : mTeeth)
        count += b3Joint_IsValid(tooth) ? 1 : 0;

    return count;
}

void Projectile::Release()
{
    if (!harpoon || mDead || mReleased)
        return;

    if (mStuck)
        Unhook();

    mReleased = true;
    mPulling = false;
}

Vec3F Projectile::GetRopeEnd() const
{
    auto transform = GetActor()->transform;
    return transform->GetWorldPosition() + transform->GetWorldRotation()*ropeEye;
}

bool Projectile::IsArmed() const
{
    return sticky && mStuck && !mDead;
}

void Projectile::SetRopeAnchor(const Vec3F& anchor)
{
    mRopeAnchor = anchor;
}

const Vec3F& Projectile::GetRopeAnchor() const
{
    return mRopeAnchor;
}

void Projectile::SetPulling(bool pulling)
{
    bool was = mPulling;
    mPulling = pulling && IsHooked();
    if (mPulling && !was)
        SoundBank::PlayAt("chain_pull", GetActor()->transform->GetWorldPosition());

    if (was && !mPulling && ++mPulls >= pullsToRelease && pullsToRelease > 0)
        Unhook();
}

bool Projectile::IsPulling() const
{
    return mPulling;
}

void Projectile::SetChainPartner(const Ref<Projectile>& partner, bool leader)
{
    mPartner = partner;
    mLeader = leader;
    mChainMade = false;
    mChain = {};
}

bool Projectile::IsChained() const
{
    return mChainMade && !B3_IS_NULL(mChain) && b3Joint_IsValid(mChain);
}

void Projectile::RequestSplit()
{
    if (clusterCount > 0 && mFlying && !mSplit)
        mSplitWanted = true;
}

bool Projectile::TakeSplit()
{
    if (!mSplitWanted || mSplit)
        return false;

    mSplitWanted = false;
    mSplit = true;
    return true;
}

Vec3F Projectile::GetPosition() const
{
    return GetActor()->transform->GetWorldPosition();
}

Vec3F Projectile::GetVelocity() const
{
    return mVelocity;
}

void Projectile::SetUpgrade(int level, float damageGrowth, float reachGrowth, float impulseGrowth)
{
    if (!mHasBase)
    {
        mHasBase = true;
        mBaseShockDamage = shockDamage;
        mBaseShockRadius = shockRadius;
        mBaseExplosionDamage = explosionDamage;
        mBaseExplosionRadius = explosionRadius;
        mBaseIgniteRadius = igniteRadius;
        mBasePullForceMax = pullForceMax;
        mBasePierce = pierce;
        mBaseClusterCount = clusterCount;
        mBaseCorrodeDamage = corrodeDamage;
        mBaseCorrodeRadius = corrodeRadius;
        mBaseShockwaveImpulse = shockwaveImpulse;
        mBaseShockImpulse = shockImpulse;
        mBaseExplosionImpulse = explosionImpulse;
    }

    level = Math::Clamp(level, 0, 4);
    float damage = 1.0f + damageGrowth*(float)level;
    float reach = 1.0f + reachGrowth*(float)level;
    float push = 1.0f + impulseGrowth*(float)level;
    mUpgradePush = push - 1.0f;

    shockDamage = mBaseShockDamage*damage;
    shockRadius = mBaseShockRadius*reach;
    explosionDamage = mBaseExplosionDamage*damage;
    explosionRadius = mBaseExplosionRadius*reach;
    igniteRadius = mBaseIgniteRadius*reach;
    pullForceMax = mBasePullForceMax*damage;
    pierce = mBasePierce > 0 ? mBasePierce + level/2 : 0;
    clusterCount = mBaseClusterCount > 0 ? mBaseClusterCount + level/2 : 0;
    corrodeDamage = mBaseCorrodeDamage*damage;
    corrodeRadius = mBaseCorrodeRadius*reach;
    shockwaveImpulse = mBaseShockwaveImpulse*damage;
    shockImpulse = mBaseShockImpulse*push;
    explosionImpulse = mBaseExplosionImpulse*push;
}

void Projectile::OnUpdate(float dt)
{
    auto body = DynamicCast<RigidBody3D>(GetActor());
    if (!body || mDead)
        return;

    // The engine creates the Box3D body a moment after the actor: the launch waits for it
    if (mPending && PhysicsUtils::IsBodyActive(body))
    {
        b3BodyId id = body->GetBodyId();
        if (discRadius > 0.0f)
            AddDisc();

        // Shots pass through debris and through each other
        PhysicsUtils::SetupShapes(id, PhysicsLayers::Projectile,
                                  PhysicsLayers::All & ~(PhysicsLayers::Debris | PhysicsLayers::Projectile), true);
        b3Body_SetBullet(id, true);
        b3Body_SetLinearVelocity(id, PhysicsUtils::VectorToPhysics(mVelocity));
        if (auto castle = mCastle.Lock())
            castle->ForgetShot(id);
        b3Body_SetGravityScale(id, powered ? 0.0f : gravity);
        body->SetIsFixedRotation(keepHeading || powered);

        Vec3F spinVelocity = body->transform->GetWorldRotation()*Vec3F(0.0f, 0.0f, spin);
        b3Body_SetAngularVelocity(id, b3Vec3{ spinVelocity.x, spinVelocity.y, spinVelocity.z });

        mPending = false;
        mFlying = true;
    }

    if (chainLength > 0.0f)
        UpdateChain();

    if (!mFlying && !mStuck)
        return;

    if (mFlying)
    {
        ProcessHits();
        if (mDead)
            return;

        mVelocity = PhysicsUtils::VectorToWorld(b3Body_GetLinearVelocity(body->GetBodyId()));

        if (spinDecay > 0.0f && mHit)
            KeepSpinning(dt);

        if (powered)
            UpdateEngine(dt);
        else if (faceCourse && !mHit)
            FaceVelocity();
    }

    if (mStuck && harpoon)
        UpdateHarpoon(dt);

    if (mDead)
        return;

    mAge += dt;
    bool expired = !mStuck && mAge > lifetime;
    if (expired || body->transform->GetWorldPosition().z < -1000.0f)
        Remove();
}

void Projectile::OnFixedUpdate(float dt)
{
    if (mFlying && !mDead)
        ProcessHits();

    if (mLeader && IsChained() && !mDead)
        CutWithChain();
}

// The engine keeps the shot on its launch course at a steady speed; a hit or the end of the fuel gives it to the
// gravity
void Projectile::UpdateEngine(float dt)
{
    auto body = DynamicCast<RigidBody3D>(GetActor());
    b3BodyId id = body->GetBodyId();

    if (mFuelLeft <= 0.0f || mHit)
        return;

    mFuelLeft -= dt;
    if (mFuelLeft <= 0.0f)
    {
        b3Body_SetGravityScale(id, 1.0f);
        body->SetIsFixedRotation(false);
        return;
    }

    Vec3F direction = mVelocity.Normalized();
    if (direction.SqrLength() < 0.5f)
        direction = Vec3F(0.0f, 1.0f, 0.0f);

    mVelocity = direction*thrust;
    b3Body_SetLinearVelocity(id, PhysicsUtils::VectorToPhysics(mVelocity));
    FaceVelocity();
}

// A disc spins on by inertia after its hits, the spin around its own axis dying down; the rest of its turning is the
// physics': it bounces and tumbles freely
void Projectile::KeepSpinning(float dt)
{
    auto body = DynamicCast<RigidBody3D>(GetActor());
    b3BodyId id = body->GetBodyId();
    mSpin *= std::exp(-spinDecay*dt);
    if (Math::Abs(mSpin) < 1.0f)
        return;

    Vec3F axis = body->transform->GetWorldRotation()*Vec3F(0.0f, 0.0f, 1.0f);
    b3Vec3 current = b3Body_GetAngularVelocity(id);
    Vec3F turning(current.x, current.y, current.z);
    Vec3F kept = turning + axis*(mSpin - turning.Dot(axis));
    b3Body_SetAngularVelocity(id, b3Vec3{ kept.x, kept.y, kept.z });
}

void Projectile::FaceVelocity()
{
    auto body = DynamicCast<RigidBody3D>(GetActor());
    b3BodyId id = body->GetBodyId();
    if (mVelocity.SqrLength() < 1.0f)
        return;

    Quat heading = Heading(mVelocity);
    b3Body_SetTransform(id, b3Body_GetPosition(id), b3Quat{ b3Vec3{ heading.x, heading.y, heading.z }, heading.w });
}

// The winch reels the harpoon in at a steady speed, pulling harder the longer it is held, until what it
// drags comes close to the battery; the rope runs out in time. Every piece of the bundle is pulled by its
// share, so the bundle keeps coming when one of its pieces breaks. A tooth pulled harder than it holds slips
// out; the hook lets go when the last one has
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
            listed = listed || SameBody(body, other);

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

void Projectile::ProcessHits()
{
    auto body = DynamicCast<RigidBody3D>(GetActor());
    if (!PhysicsUtils::IsBodyReady(body))
        return;

    b3BodyId id = body->GetBodyId();
    b3ContactEvents events = PhysicsUtils::GetHits(mLastHitsSignature);

    for (int i = 0; i < events.hitCount && !mDead && !mStuck; i++)
    {
        const b3ContactHitEvent& hit = events.hitEvents[i];
        bool validA = b3Shape_IsValid(hit.shapeIdA);
        bool validB = b3Shape_IsValid(hit.shapeIdB);
        bool mineA = validA && SameBody(b3Shape_GetBody(hit.shapeIdA), id);
        bool mineB = validB && SameBody(b3Shape_GetBody(hit.shapeIdB), id);
        if (!mineA && !mineB)
            continue;

        bool otherValid = mineA ? validB : validA;
        b3BodyId other = {};
        if (otherValid)
            other = b3Shape_GetBody(mineA ? hit.shapeIdB : hit.shapeIdA);

        OnHit(other, otherValid, PhysicsUtils::PointToWorld(hit.point));
    }
}

void Projectile::OnHit(b3BodyId other, bool otherValid, const Vec3F& point)
{
    auto body = DynamicCast<RigidBody3D>(GetActor());
    auto castle = mCastle.Lock();

    if (!mHit)
    {
        mHit = true;
        EffectPool::Play(hitEffect, point);

        // The ground takes the shot with a thud; the castle sounds its pieces by itself
        if (castle && otherValid && castle->FindPiece(other) < 0 && explosionRadius <= 0.0f && corrodeRadius <= 0.0f)
            SoundBank::PlayAt("ground_hit", point, Math::Clamp(mVelocity.Length()/2500.0f, 0.4f, 1.0f));

        if (castle && shockRadius > 0.0f)
            castle->Explode(point, shockRadius, shockDamage, shockImpulse);

        // An upgraded ball bursts on its hit: the more upgrades, the brighter
        if (mUpgradePush > 0.0f && shockRadius > 0.0f && explosionRadius <= 0.0f)
        {
            SceneLighting::AddFlash(point + Vec3F(0.0f, 0.0f, 40.0f), shockRadius*(1.6f + mUpgradePush), Color4(255, 190, 110, 255),
                                    0.5f + mUpgradePush*0.9f, 0.3f, false);
            SceneLighting::AddScorch(point, shockRadius*0.3f*mUpgradePush);
        }

        if (castle && igniteRadius > 0.0f)
        {
            castle->Ignite(point, igniteRadius);
            SoundBank::PlayAt("ignite", point);
        }

        // An acid blob bursts on whatever it meets
        if (corrodeRadius > 0.0f)
        {
            mSplashed = true;
            mSplashPoint = point;
            EffectPool::Play(explosionEffect, point);
            SoundBank::PlayAt("acid_hit", point);
            SceneLighting::AddFlash(point + Vec3F(0.0f, 0.0f, 40.0f), corrodeRadius*2.0f, Color4(140, 255, 80, 255), 1.2f, 0.5f);
            Remove();
            return;
        }
    }

    if ((harpoon && !mReleased) || sticky)
    {
        Stick(other, otherValid, point);
        return;
    }

    if (explosionRadius > 0.0f)
    {
        if (castle)
            castle->Explode(point - Vec3F(0.0f, 0.0f, blastDepth), explosionRadius, explosionDamage, explosionImpulse);

        EffectPool::Play(explosionEffect, point);
        float flash = shockwaveRadius > 0.0f ? 4.0f : 2.6f;
        SceneLighting::AddFlash(point + Vec3F(0.0f, 0.0f, 60.0f), explosionRadius*flash, Color4(255, 176, 90, 255), 1.7f, 0.45f);
        SceneLighting::AddScorch(point, explosionRadius*0.85f);
        mExploded = true;
        Remove();
        return;
    }

    // An invalid shape here is a piece the castle has already broken by the same hit
    int piece = castle && otherValid ? castle->FindPiece(other) : -1;
    bool cut = false;
    if (mPierceLeft > 0 && castle && (piece >= 0 || !otherValid))
    {
        cut = piece < 0 || Cut(piece, point);
        if (!cut && chainLength > 0.0f)
            castle->DamagePieceBy(piece, chainDamage);
    }

    // A spinning disc bounces off the ground and goes on cutting
    bool bounced = !cut && spin != 0.0f && piece < 0 && otherValid;
    if (bounced)
    {
        b3BodyId id = body->GetBodyId();
        Vec3F spinVelocity = body->transform->GetWorldRotation()*Vec3F(0.0f, 0.0f, mSpin);
        b3Body_SetAngularVelocity(id, b3Vec3{ spinVelocity.x, spinVelocity.y, spinVelocity.z });
    }
    else if (cut)
    {
        mPierceLeft--;
        mVelocity = mVelocity*pierceSpeedKeep;

        b3BodyId id = body->GetBodyId();
        b3Body_SetLinearVelocity(id, PhysicsUtils::VectorToPhysics(mVelocity));
        Vec3F spinVelocity = body->transform->GetWorldRotation()*Vec3F(0.0f, 0.0f, mSpin);
        b3Body_SetAngularVelocity(id, b3Vec3{ spinVelocity.x, spinVelocity.y, spinVelocity.z });
    }
    else
        mPierceLeft = 0;

    if (keepHeading && mPierceLeft == 0 && body->IsFixedRotation())
        body->SetIsFixedRotation(false);
}

// Breaks the piece when this shot cuts through it: wood and thin pieces for a cutter with a limit of thickness,
// anything but iron for one stopped by iron, anything at all for the rest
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

// A harpoon or a charge welds itself to what it hit, at the place it stands now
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

    // A harpoon is torn out by a strong pull; it is checked by the joint's force each frame. It drags out
    // a bundle of the pieces around the one it holds
    if (harpoon)
    {
        b3Joint_SetForceThreshold(mStick, holdForce);
        if (piece && castle)
            castle->GrabAround(id, other, point, grabRadius, grabCount, mGrabs);
    }
}

// The grappling hook drives on a little into what it hit, and every tooth bites into the piece nearest to its
// tip - a different one for each while there are enough around. The piece it hit is held by the nearest tooth
// at least. Ground with no piece around holds the hook by its head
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

// Two balls on one chain: the leader joins them by a rope joint once both bodies are made, draws the chain
// and cuts with it; a lone ball flies on as any other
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

// The chain sweeps through the castle between the balls: it cuts the wood and the thin pieces in its way while
// it has cuts left, and only hurts the rest, once a piece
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

// A saw: a thin disc across the up axis joins the body for the rest of its life
void Projectile::AddDisc()
{
    auto body = DynamicCast<RigidBody3D>(GetActor());
    b3BodyId id = body->GetBodyId();

    b3ShapeId shapes[8];
    int count = b3Body_GetShapes(id, shapes, 8);
    for (int i = 0; i < count; i++)
    {
        if (b3Shape_GetType(shapes[i]) == b3_hullShape)
            return;
    }

    float scale = PhysicsUtils::Scale();
    b3ShapeDef def = b3DefaultShapeDef();
    def.density = discDensity;
    def.baseMaterial.friction = 0.35f;
    def.baseMaterial.restitution = discBounce;
    def.enableHitEvents = true;
    b3CreateHullShape(id, &def, GetDiscHull(discRadius/scale, discThickness/scale));
}

void Projectile::Detonate()
{
    if (!IsArmed())
        return;

    auto castle = mCastle.Lock();
    Vec3F point = GetPosition();

    if (castle)
        castle->Explode(point, explosionRadius, explosionDamage, explosionImpulse);

    EffectPool::Play(explosionEffect, point);
    SceneLighting::AddFlash(point + Vec3F(0.0f, 0.0f, 60.0f), explosionRadius*2.6f, Color4(255, 176, 90, 255), 1.7f, 0.45f);
    SceneLighting::AddScorch(point, explosionRadius*0.85f);
    mExploded = true;
    Remove();
}

void Projectile::Remove()
{
    if (!B3_IS_NULL(mStick) && b3Joint_IsValid(mStick))
        b3DestroyJoint(mStick, true);

    for (auto& tooth : mTeeth)
    {
        if (!B3_IS_NULL(tooth) && b3Joint_IsValid(tooth))
            b3DestroyJoint(tooth, true);
    }

    for (auto& grab : mGrabs)
    {
        if (b3Joint_IsValid(grab))
            b3DestroyJoint(grab, true);
    }

    mTeeth.clear();
    mGrabs.clear();
    BreakChain();

    mStick = {};
    mStuck = false;
    mPulling = false;
    mDead = true;
    mFlying = false;
    PhysicsUtils::RetireBody(DynamicCast<RigidBody3D>(GetActor()));
}
// --- META ---

DECLARE_CLASS(Projectile, Projectile);
// --- END META ---
