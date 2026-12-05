#include "o2/stdafx.h"
#include "Projectile.h"

#include "Effects/TimedDestroy.h"
#include "Physics/PhysicsUtils.h"
#include "o2/Scene/Scene.h"

namespace
{
    bool SameBody(b3BodyId a, b3BodyId b)
    {
        return a.index1 == b.index1 && a.generation == b.generation && a.world0 == b.world0;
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
        body->SetIsFixedRotation(keepHeading);

        mPending = false;
        mFlying = true;
    }

    if (!mFlying)
        return;

    ProcessHits();
    if (mDead)
        return;

    mVelocity = PhysicsUtils::VectorToWorld(b3Body_GetLinearVelocity(body->GetBodyId()));

    mAge += dt;
    if (mAge > lifetime || body->transform->GetWorldPosition().z < -1000.0f)
        Remove();
}

void Projectile::OnFixedUpdate(float dt)
{
    if (mFlying && !mDead)
        ProcessHits();
}

void Projectile::ProcessHits()
{
    auto body = DynamicCast<RigidBody3D>(GetActor());
    if (!PhysicsUtils::IsBodyReady(body))
        return;

    b3BodyId id = body->GetBodyId();
    b3ContactEvents events = PhysicsUtils::GetHits(mLastHitsSignature);

    for (int i = 0; i < events.hitCount && !mDead; i++)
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
        TimedDestroy::Spawn(hitEffect, point);

        if (castle && shockRadius > 0.0f)
            castle->Explode(point, shockRadius, shockDamage, shockImpulse);
    }

    if (explosionRadius > 0.0f)
    {
        if (castle)
            castle->Explode(point, explosionRadius, explosionDamage, explosionImpulse);

        TimedDestroy::Spawn(explosionEffect, point);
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

void Projectile::Remove()
{
    mDead = true;
    mFlying = false;
    PhysicsUtils::RetireBody(DynamicCast<RigidBody3D>(GetActor()));
}
// --- META ---

DECLARE_CLASS(Projectile, Projectile);
// --- END META ---
