#include "o2/stdafx.h"
#include "Projectile.h"

#include "Effects/EffectPool.h"
#include "Effects/SoundBank.h"
#include "Physics/PhysicsUtils.h"
#include "Render/SceneLighting.h"

#include <cmath>

namespace
{
    // Projectile models look along +Y
    Quat Heading(const Vec3F& direction)
    {
        Vec3F forward = direction.Normalized();
        return Quat::FromAxisAngle(Vec3F(0.0f, 0.0f, 1.0f), std::atan2(-forward.x, forward.y))*
            Quat::FromAxisAngle(Vec3F(1.0f, 0.0f, 0.0f), std::asin(Math::Clamp(forward.z, -1.0f, 1.0f)));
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

        // The model looks along +Y: turning about -X rolls its top forward
        Vec3F spinVelocity = body->transform->GetWorldRotation()*Vec3F(-tumble, 0.0f, spin);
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
        bool mineA = validA && PhysicsUtils::SameBody(b3Shape_GetBody(hit.shapeIdA), id);
        bool mineB = validB && PhysicsUtils::SameBody(b3Shape_GetBody(hit.shapeIdB), id);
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
            SceneLighting::AddFlash(point + Vec3F(0.0f, 0.0f, 40.0f), shockRadius*(1.6f + mUpgradePush),
                                    Color4(255, 190, 110, 255),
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
            SceneLighting::AddFlash(point + Vec3F(0.0f, 0.0f, 40.0f), corrodeRadius*2.0f,
                                    Color4(140, 255, 80, 255), 1.2f, 0.5f);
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
        SceneLighting::AddFlash(point + Vec3F(0.0f, 0.0f, 60.0f), explosionRadius*flash,
                                Color4(255, 176, 90, 255), 1.7f, 0.45f);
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
    SceneLighting::AddFlash(point + Vec3F(0.0f, 0.0f, 60.0f), explosionRadius*2.6f,
                            Color4(255, 176, 90, 255), 1.7f, 0.45f);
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
