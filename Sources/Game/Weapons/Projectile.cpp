#include "o2/stdafx.h"
#include "Projectile.h"

#include "Render/SceneLighting.h"

#include "Effects/EffectPool.h"
#include "Physics/PhysicsUtils.h"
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
    mFuelLeft = guided ? fuel : 0.0f;
    mSteering = false;
    mSplitWanted = false;
    mSplit = false;
    mFalling = 0.0f;
    mStick = {};
    mLastHitsSignature = 0;
}

bool Projectile::TakeExplosion()
{
    bool exploded = mExploded;
    mExploded = false;
    return exploded;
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
        return mStuck && mRopeLeft > 0.0f;

    if (guided)
        return mFlying && !mHit && mFuelLeft > 0.0f;

    if (clusterCount > 0)
        return mFlying && !mHit && !mSplit;

    return false;
}

bool Projectile::IsHooked() const
{
    return harpoon && mStuck && mRopeLeft > 0.0f && !mDead;
}

bool Projectile::HasRope() const
{
    return harpoon && !mDead && ((mFlying && !mHit) || IsHooked());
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
    mPulling = pulling && IsHooked();
}

bool Projectile::IsPulling() const
{
    return mPulling;
}

void Projectile::Steer(const Vec3F& target)
{
    mSteering = true;
    mSteerTarget = target;
}

void Projectile::StopSteering()
{
    mSteering = false;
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

void Projectile::SetUpgrade(int level, float damageGrowth, float reachGrowth)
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
    }

    level = Math::Clamp(level, 0, 4);
    float damage = 1.0f + damageGrowth*(float)level;
    float reach = 1.0f + reachGrowth*(float)level;

    shockDamage = mBaseShockDamage*damage;
    shockRadius = mBaseShockRadius*reach;
    explosionDamage = mBaseExplosionDamage*damage;
    explosionRadius = mBaseExplosionRadius*reach;
    igniteRadius = mBaseIgniteRadius*reach;
    pullForceMax = mBasePullForceMax*damage;
    pierce = mBasePierce > 0 ? mBasePierce + level/2 : 0;
    clusterCount = mBaseClusterCount > 0 ? mBaseClusterCount + level/2 : 0;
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
        // Shots pass through debris and through each other
        PhysicsUtils::SetupShapes(id, PhysicsLayers::Projectile,
                                  PhysicsLayers::All & ~(PhysicsLayers::Debris | PhysicsLayers::Projectile), true);
        b3Body_SetBullet(id, true);
        b3Body_SetLinearVelocity(id, PhysicsUtils::VectorToPhysics(mVelocity));
        b3Body_SetAngularVelocity(id, b3Vec3{ 0.0f, 0.0f, 0.0f });
        b3Body_SetGravityScale(id, guided ? 0.0f : 1.0f);
        body->SetIsFixedRotation(keepHeading || guided);

        mPending = false;
        mFlying = true;
    }

    if (!mFlying && !mStuck)
        return;

    if (mFlying)
    {
        ProcessHits();
        if (mDead)
            return;

        mVelocity = PhysicsUtils::VectorToWorld(b3Body_GetLinearVelocity(body->GetBodyId()));

        if (guided)
            UpdateGuidance(dt);

        // A cluster shot left alone splits as it starts to come down
        if (clusterCount > 0 && !mSplit && !mHit)
        {
            mFalling = mVelocity.z < 0.0f ? mFalling + dt : 0.0f;
            if (mFalling > 0.12f)
                mSplitWanted = true;
        }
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
}

// The engine keeps up the speed and turns the shot towards the point under the finger
void Projectile::UpdateGuidance(float dt)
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

    // Turns at a steady rate around the axis to the target, however far round it is
    if (mSteering)
    {
        Vec3F wanted = (mSteerTarget - GetPosition()).Normalized();
        float angle = std::acos(Math::Clamp(direction.Dot(wanted), -1.0f, 1.0f));
        float turn = Math::Min(angle, turnRate*dt);

        Vec3F axis = direction.Cross(wanted);
        if (axis.SqrLength() < 0.000001f)
            axis = direction.Cross(Vec3F(0.0f, 0.0f, 1.0f));

        if (turn > 0.0001f && axis.SqrLength() > 0.000001f)
        {
            axis = axis.Normalized();
            direction = (direction*std::cos(turn) + axis.Cross(direction)*std::sin(turn)).Normalized();
        }
    }

    mVelocity = direction*thrust;
    b3Body_SetLinearVelocity(id, PhysicsUtils::VectorToPhysics(mVelocity));
    FaceVelocity();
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
// share, so the bundle keeps coming when one of its pieces breaks
void Projectile::UpdateHarpoon(float dt)
{
    if (mRopeLeft <= 0.0f)
        return;

    auto body = DynamicCast<RigidBody3D>(GetActor());
    b3BodyId id = body->GetBodyId();

    Vector<b3BodyId> dragged;
    bool holds = !B3_IS_NULL(mStick) && b3Joint_IsValid(mStick);
    if (holds && !B3_IS_NULL(mStickBody) && b3Body_IsValid(mStickBody) && b3Body_GetType(mStickBody) == b3_dynamicBody)
        dragged.Add(mStickBody);

    for (auto& grab : mGrabs)
    {
        if (b3Joint_IsValid(grab))
            dragged.Add(b3Joint_GetBodyB(grab));
    }

    // The harpoon was torn out, or all it held broke
    if (!holds && dragged.IsEmpty())
    {
        bool torn = !B3_IS_NULL(mStick);
        mStick = {};
        if (torn || !mStuck)
        {
            Unhook();
            return;
        }
    }

    mRopeLeft -= dt*(mPulling ? 0.25f : 1.0f);
    if (mRopeLeft <= 0.0f)
    {
        Unhook();
        return;
    }

    // Pulled harder than it holds, the harpoon tears out
    if (holds)
    {
        b3Vec3 force = b3Joint_GetConstraintForce(mStick);
        if (force.x*force.x + force.y*force.y + force.z*force.z > holdForce*holdForce)
        {
            b3DestroyJoint(mStick, true);
            mStick = {};
            Unhook();
            return;
        }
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

void Projectile::Unhook()
{
    if (!B3_IS_NULL(mStick) && b3Joint_IsValid(mStick))
        b3DestroyJoint(mStick, true);

    for (auto& grab : mGrabs)
    {
        if (b3Joint_IsValid(grab))
            b3DestroyJoint(grab, true);
    }

    mGrabs.clear();
    mStickBody = {};
    mHoldTime = 0.0f;

    // Lies a moment where it fell, then goes
    mStick = {};
    mStuck = false;
    mPulling = false;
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

        if (castle && shockRadius > 0.0f)
            castle->Explode(point, shockRadius, shockDamage, shockImpulse);

        if (castle && igniteRadius > 0.0f)
            castle->Ignite(point, igniteRadius);
    }

    if (harpoon || sticky)
    {
        Stick(other, otherValid, point);
        return;
    }

    if (explosionRadius > 0.0f)
    {
        if (castle)
            castle->Explode(point, explosionRadius, explosionDamage, explosionImpulse);

        EffectPool::Play(explosionEffect, point);
        SceneLighting::AddFlash(point + Vec3F(0.0f, 0.0f, 60.0f), explosionRadius*2.6f, Color4(255, 176, 90, 255), 1.7f, 0.45f);
        mExploded = true;
        Remove();
        return;
    }

    // An invalid shape here is a piece the castle has already broken by the same hit
    int piece = castle && otherValid ? castle->FindPiece(other) : -1;
    if (mPierceLeft > 0 && castle && (piece >= 0 || !otherValid))
    {
        if (piece >= 0)
            castle->BreakPiece(piece);

        mPierceLeft--;
        mVelocity = mVelocity*pierceSpeedKeep;

        b3BodyId id = body->GetBodyId();
        b3Body_SetLinearVelocity(id, PhysicsUtils::VectorToPhysics(mVelocity));
        b3Body_SetAngularVelocity(id, b3Vec3{ 0.0f, 0.0f, 0.0f });
    }
    else
        mPierceLeft = 0;

    if (keepHeading && mPierceLeft == 0 && body->IsFixedRotation())
        body->SetIsFixedRotation(false);
}

// A harpoon or a charge welds itself to what it hit, at the place it stands now
void Projectile::Stick(b3BodyId other, bool otherValid, const Vec3F& point)
{
    auto body = DynamicCast<RigidBody3D>(GetActor());
    b3BodyId id = body->GetBodyId();
    auto castle = mCastle.Lock();

    mStuck = true;
    mFlying = false;
    body->SetIsFixedRotation(false);
    b3Body_SetGravityScale(id, 1.0f);

    if (harpoon)
    {
        mRopeLeft = ropeTime;
        mHookDistance = (mRopeAnchor - point).Length();
    }

    bool piece = otherValid && castle && castle->FindPiece(other) >= 0;
    if (!otherValid || (!piece && b3Body_GetType(other) != b3_staticBody))
        return;

    b3Body_SetLinearVelocity(id, b3Vec3{ 0.0f, 0.0f, 0.0f });
    b3Body_SetAngularVelocity(id, b3Vec3{ 0.0f, 0.0f, 0.0f });

    b3Pos anchor = PhysicsUtils::ToPhysics(point);
    b3WeldJointDef weld = b3DefaultWeldJointDef();
    weld.base.bodyIdA = id;
    weld.base.bodyIdB = other;
    weld.base.localFrameA.p = b3Body_GetLocalPoint(id, anchor);
    weld.base.localFrameA.q = b3Conjugate(b3Body_GetRotation(id));
    weld.base.localFrameB.p = b3Body_GetLocalPoint(other, anchor);
    weld.base.localFrameB.q = b3Conjugate(b3Body_GetRotation(other));
    weld.base.collideConnected = false;
    mStick = b3CreateWeldJoint(b3Body_GetWorld(id), &weld);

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
    mExploded = true;
    Remove();
}

void Projectile::Remove()
{
    if (!B3_IS_NULL(mStick) && b3Joint_IsValid(mStick))
        b3DestroyJoint(mStick, true);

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
