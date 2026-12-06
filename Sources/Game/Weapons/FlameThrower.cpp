#include "o2/stdafx.h"
#include "FlameThrower.h"

#include "Effects/EffectPool.h"
#include "Physics/PhysicsUtils.h"
#include "Render/SceneLighting.h"

#include <cmath>

void FlameThrower::Stream(const WeaponAim& aim, float dt)
{
    Vec3F direction = aim.target - aim.muzzle;
    float distance = direction.Length();
    direction = distance > 0.001f ? direction*(1.0f/distance) : Vec3F(0.0f, 1.0f, 0.0f);
    float length = Math::Min(range, distance + 60.0f);

    if (!mPouring)
    {
        CollectEmitters();
        for (auto& emitter : mEmitters)
        {
            emitter->SetEmittingCoef(1.0f);
            emitter->Play();
        }

        mPouring = true;
        mLook = 0.0f;
        mSplash = 0.0f;
        mGlow = 0.0f;
        mLength = length;
    }

    mLook -= dt;
    if (mLook <= 0.0f)
    {
        mLook = lookTime;
        Look(aim, direction, length);
    }

    // The emitters throw their particles along a world direction: it follows the nozzle
    float share = Math::Clamp(mLength/Math::Max(range, 1.0f), 0.3f, 1.0f);
    for (int i = 0; i < mEmitters.Count(); i++)
    {
        auto& emitter = mEmitters[i];
        emitter->SetParticlesLifetime(mLifetimes[i]*share);
        emitter->SetEmitParticlesMoveDirection3D(direction);

        // The emitters ride on the turning nozzle, whose moves do not reach them by themselves
        if (auto owner = emitter->GetActor())
            emitter->Set3DBasis(owner->transform->GetWorldBasis3D());
    }

    Vec3F end = mHits ? mHitPoint : aim.muzzle + direction*mLength;

    mSplash -= dt;
    if (mSplash <= 0.0f && mHits)
    {
        mSplash = splashTime;
        EffectPool::Play(splashEffect, end);
    }

    mGlow -= dt;
    if (mGlow <= 0.0f)
    {
        mGlow = glowTime;
        SceneLighting::AddFlash(end + Vec3F(0.0f, 0.0f, 50.0f), 420.0f, Color4(255, 150, 60, 255), 1.3f, glowTime*1.4f);
    }
}

void FlameThrower::EndStream()
{
    if (!mPouring)
        return;

    mPouring = false;
    for (auto& emitter : mEmitters)
        emitter->SetEmittingCoef(0.0f);
}

bool FlameThrower::IsPouring() const
{
    return mPouring;
}

float FlameThrower::GetFlameLength() const
{
    return mPouring ? mLength : 0.0f;
}

void FlameThrower::CollectEmitters()
{
    if (!mEmitters.IsEmpty())
        return;

    auto root = stream.Get();
    if (!root)
        return;

    Vector<Actor*> actors;
    actors.Add(root);
    for (int i = 0; i < actors.Count(); i++)
    {
        for (auto& emitter : actors[i]->GetComponents<ParticlesEmitterComponent>())
        {
            mEmitters.Add(emitter);
            mLifetimes.Add(emitter->GetParticlesLifetime());
        }

        for (auto& child : actors[i]->GetChildren())
            actors.Add(child.Get());
    }
}

// Rays in the cone of the flame: what they reach is lit and scorched, the nearest hit is where the flame ends
void FlameThrower::Look(const WeaponAim& aim, const Vec3F& direction, float length)
{
    Vec3F side = direction.Cross(Vec3F(0.0f, 0.0f, 1.0f));
    side = side.SqrLength() > 0.0001f ? side.Normalized() : Vec3F(1.0f, 0.0f, 0.0f);
    Vec3F up = side.Cross(direction).Normalized();

    b3QueryFilter filter = b3DefaultQueryFilter();
    filter.maskBits = PhysicsLayers::All & ~(PhysicsLayers::Projectile | PhysicsLayers::Debris);
    b3WorldId world = o2Physics3D.GetWorldId();

    float nearest = length;
    bool hits = false;
    for (int i = 0; i < Math::Max(looks, 1); i++)
    {
        Vec3F ray = direction;
        if (i > 0)
        {
            float around = Math::Random(0.0f, Math::PI()*2.0f);
            float away = std::tan(Math::Deg2rad(cone))*std::sqrt(Math::Random(0.0f, 1.0f));
            ray = (direction + (side*std::cos(around) + up*std::sin(around))*away).Normalized();
        }

        b3RayResult hit = b3World_CastRayClosest(world, PhysicsUtils::ToPhysics(aim.muzzle),
                                                 PhysicsUtils::VectorToPhysics(ray*length), filter);
        if (!hit.hit)
            continue;

        Vec3F point = PhysicsUtils::PointToWorld(hit.point);
        float distance = (point - aim.muzzle).Length();
        if (aim.castle)
        {
            aim.castle->Ignite(point, burnRadius*GetReachScale());
            aim.castle->Explode(point, heatRadius*GetReachScale(), heatDamage*GetDamageScale(), heatPush);
        }

        if (distance < nearest || !hits)
        {
            nearest = distance;
            mHitPoint = point;
        }

        hits = true;
    }

    mHits = hits;
    mLength = hits ? nearest : length;
}
// --- META ---

DECLARE_CLASS(FlameThrower, FlameThrower);
// --- END META ---
