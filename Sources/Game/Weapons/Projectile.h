#pragma once

#include "o2/Assets/Types/ActorAsset.h"
#include "o2/Scene/Component.h"
#include "o2/Scene/Physics3D/RigidBody3D.h"

#include "Castle/Castle.h"

using namespace o2;

// What a weapon fires. Lives on a RigidBody3D actor of a projectile prototype: the body does the
// flying and the hitting, this component adds what the type of the shot is about - smashing through
// several pieces, exploding on the first hit - and removes the shot when its time is over
class Projectile: public Component
{
public:
    float lifetime = 7.0f; // Seconds before the shot disappears @SERIALIZABLE @EDITOR_PROPERTY

    int   pierce = 0;              // Castle pieces smashed through without losing the course @SERIALIZABLE @EDITOR_PROPERTY
    float pierceSpeedKeep = 0.85f; // Share of speed kept after each smashed piece @SERIALIZABLE @EDITOR_PROPERTY
    bool  keepHeading = false;     // Flies without tumbling until it stops piercing @SERIALIZABLE @EDITOR_PROPERTY

    float shockRadius = 0.0f;  // The first hit shatters and shakes loose the pieces this close to it, world units @SERIALIZABLE @EDITOR_PROPERTY
    float shockDamage = 0.0f;  // Damage of that hit to a piece at its very point, fading to the radius @SERIALIZABLE @EDITOR_PROPERTY
    float shockImpulse = 0.0f; // Push of that hit per square meter of the surface facing it @SERIALIZABLE @EDITOR_PROPERTY

    float explosionRadius = 0.0f;  // Explodes on the first hit when above zero, world units @SERIALIZABLE @EDITOR_PROPERTY
    float explosionDamage = 0.0f;  // Damage to a piece at the center of the explosion @SERIALIZABLE @EDITOR_PROPERTY
    float explosionImpulse = 0.0f; // Push of the explosion per square meter of the surface facing it @SERIALIZABLE @EDITOR_PROPERTY

    AssetRef<ActorAsset> hitEffect;       // Spawned at the first hit @SERIALIZABLE @EDITOR_PROPERTY
    AssetRef<ActorAsset> explosionEffect; // Spawned where it explodes @SERIALIZABLE @EDITOR_PROPERTY

public:
    // Starts the flight with a velocity in world units per second
    void Launch(const Ref<Castle>& castle, const Vec3F& velocity);

    // Returns true once after the shot has exploded
    bool TakeExplosion();

    // Returns true when the shot is gone
    bool IsDead() const;

    // Takes the shot out of the game
    void Remove();

    SERIALIZABLE(Projectile);
    CLONEABLE_REF(Projectile);

private:
    WeakRef<Castle> mCastle;

    Vec3F mVelocity; // Launch velocity, then the velocity before the last physics step
    float mAge = 0.0f;
    int   mPierceLeft = 0;
    bool  mPending = false;
    bool  mFlying = false;
    bool  mHit = false;
    bool  mExploded = false;
    bool  mDead = false;

    UInt64 mLastHitsSignature = 0;

private:
    void OnUpdate(float dt) override;
    void OnFixedUpdate(float dt) override;

    void ProcessHits();
    void OnHit(b3BodyId other, bool otherValid, const Vec3F& point);

    REF_COUNTERABLE_IMPL(Component);
};
// --- META ---

CLASS_BASES_META(Projectile)
{
    BASE_CLASS(Component);
}
END_META;
CLASS_FIELDS_META(Projectile)
{
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(7.0f).NAME(lifetime);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0).NAME(pierce);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.85f).NAME(pierceSpeedKeep);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(false).NAME(keepHeading);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.0f).NAME(shockRadius);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.0f).NAME(shockDamage);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.0f).NAME(shockImpulse);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.0f).NAME(explosionRadius);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.0f).NAME(explosionDamage);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.0f).NAME(explosionImpulse);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().NAME(hitEffect);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().NAME(explosionEffect);
    FIELD().PRIVATE().NAME(mCastle);
    FIELD().PRIVATE().NAME(mVelocity);
    FIELD().PRIVATE().DEFAULT_VALUE(0.0f).NAME(mAge);
    FIELD().PRIVATE().DEFAULT_VALUE(0).NAME(mPierceLeft);
    FIELD().PRIVATE().DEFAULT_VALUE(false).NAME(mPending);
    FIELD().PRIVATE().DEFAULT_VALUE(false).NAME(mFlying);
    FIELD().PRIVATE().DEFAULT_VALUE(false).NAME(mHit);
    FIELD().PRIVATE().DEFAULT_VALUE(false).NAME(mExploded);
    FIELD().PRIVATE().DEFAULT_VALUE(false).NAME(mDead);
    FIELD().PRIVATE().DEFAULT_VALUE(0).NAME(mLastHitsSignature);
}
END_META;
CLASS_METHODS_META(Projectile)
{

    FUNCTION().PUBLIC().SIGNATURE(void, Launch, const Ref<Castle>&, const Vec3F&);
    FUNCTION().PUBLIC().SIGNATURE(bool, TakeExplosion);
    FUNCTION().PUBLIC().SIGNATURE(bool, IsDead);
    FUNCTION().PUBLIC().SIGNATURE(void, Remove);
    FUNCTION().PRIVATE().SIGNATURE(void, OnUpdate, float);
    FUNCTION().PRIVATE().SIGNATURE(void, OnFixedUpdate, float);
    FUNCTION().PRIVATE().SIGNATURE(void, ProcessHits);
    FUNCTION().PRIVATE().SIGNATURE(void, OnHit, b3BodyId, bool, const Vec3F&);
}
END_META;
// --- END META ---
