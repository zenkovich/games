#pragma once

#include "o2/Assets/Types/ActorAsset.h"
#include "o2/Scene/Component.h"
#include "o2/Scene/Physics3D/RigidBody3D.h"

#include "Castle/Castle.h"

using namespace o2;

// What a weapon fires. Lives on a RigidBody3D actor of a projectile prototype: the body does the
// flying and the hitting, this component adds what the type of the shot is about - smashing through
// several pieces, exploding, setting wood on fire, sticking in and being pulled back on a rope, following
// the finger, splitting into bomblets, waiting stuck for the detonation - and removes the shot when its
// time is over. A shot is used again and again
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

    float igniteRadius = 0.0f; // Sets the flammable pieces this close to the first hit on fire @SERIALIZABLE @EDITOR_PROPERTY

    bool  harpoon = false;     // Sticks into what it hits; held, the rope reels it back @SERIALIZABLE @EDITOR_PROPERTY
    float pullForce = 110.0f;  // Force the winch starts pulling with, newtons @SERIALIZABLE @EDITOR_PROPERTY
    float pullForceMax = 2600.0f; // Most the winch pulls with @SERIALIZABLE @EDITOR_PROPERTY
    float pullRamp = 1500.0f;  // Newtons the pull grows by every second it is held @SERIALIZABLE @EDITOR_PROPERTY
    float pullSpeed = 4.5f;    // Speed the winch reels in at, meters a second @SERIALIZABLE @EDITOR_PROPERTY
    float holdForce = 160.0f;  // Pull that tears the harpoon out of what it is stuck in @SERIALIZABLE @EDITOR_PROPERTY
    float ropeTime = 7.0f;     // Seconds the rope holds after the harpoon has stuck; pulling spends it slower @SERIALIZABLE @EDITOR_PROPERTY
    float grabRadius = 85.0f;  // Pieces this close to where the harpoon sticks are dragged out with the one it holds @SERIALIZABLE @EDITOR_PROPERTY
    int   grabCount = 7;       // Most of them @SERIALIZABLE @EDITOR_PROPERTY
    float releaseDistance = 520.0f; // The winch lets go of what it has pulled this close to the battery @SERIALIZABLE @EDITOR_PROPERTY
    float pullTravel = 420.0f;      // ... or once it has dragged it this far out, world units @SERIALIZABLE @EDITOR_PROPERTY

    bool  guided = false;      // Turns towards the point under the finger while it is held @SERIALIZABLE @EDITOR_PROPERTY
    float turnRate = 2.4f;     // Radians a second @SERIALIZABLE @EDITOR_PROPERTY
    float thrust = 2300.0f;    // Speed the engine keeps while the fuel lasts, world units a second @SERIALIZABLE @EDITOR_PROPERTY
    float fuel = 4.0f;         // Seconds the engine works @SERIALIZABLE @EDITOR_PROPERTY

    int   clusterCount = 0;        // Bomblets it splits into on a tap, or by itself when it starts to fall @SERIALIZABLE @EDITOR_PROPERTY
    float clusterSpread = 380.0f;  // Speed the bomblets fly apart with, world units a second @SERIALIZABLE @EDITOR_PROPERTY
    AssetRef<ActorAsset> cluster;  // Prototype of a bomblet @SERIALIZABLE @EDITOR_PROPERTY

    bool  sticky = false;      // Sticks where it hits and waits for the detonation @SERIALIZABLE @EDITOR_PROPERTY

    AssetRef<ActorAsset> hitEffect;       // Played at the first hit @SERIALIZABLE @EDITOR_PROPERTY
    AssetRef<ActorAsset> explosionEffect; // Played where it explodes @SERIALIZABLE @EDITOR_PROPERTY

public:
    // Starts the flight with a velocity in world units per second
    void Launch(const Ref<Castle>& castle, const Vec3F& velocity);

    // Returns true once after the shot has exploded
    bool TakeExplosion();

    // Returns true when the shot is gone
    bool IsDead() const;

    // Takes the shot out of the game
    void Remove();

    // Returns true while the player may steer, split or pull it
    bool IsControllable() const;

    // Returns true when it is a harpoon stuck in something, on its rope
    bool IsHooked() const;

    // Returns true while a harpoon has its rope: flying out or hooked
    bool HasRope() const;

    // Returns true when it is a charge stuck and waiting for the detonation
    bool IsArmed() const;

    // Where the rope of a harpoon goes from
    void SetRopeAnchor(const Vec3F& anchor);

    const Vec3F& GetRopeAnchor() const;

    // Reels a hooked harpoon in while true
    void SetPulling(bool pulling);

    bool IsPulling() const;

    // Turns a guided shot towards the point; StopSteering lets it fly on
    void Steer(const Vec3F& target);

    void StopSteering();

    // Asks a cluster shot to split
    void RequestSplit();

    // Returns true once when a cluster shot should split now
    bool TakeSplit();

    // Sets a stuck charge off
    void Detonate();

    // Returns the position of the shot
    Vec3F GetPosition() const;

    // Returns the velocity of the shot, world units a second
    Vec3F GetVelocity() const;

    // Makes the shot stronger by the upgrade level of its weapon: the damage and the reach grow by the shares
    // per level, a level of two adds a piece to pierce and a bomblet
    void SetUpgrade(int level, float damageGrowth, float reachGrowth);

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

    b3JointId mStick = {};    // Weld of a harpoon or a charge to what it is stuck in
    b3BodyId  mStickBody = {};
    std::vector<b3JointId> mGrabs; // Welds of the pieces a harpoon drags out together
    float mHoldTime = 0.0f;   // Seconds the winch has been pulling
    float mHookDistance = 0.0f; // From the battery to where the harpoon stuck
    bool  mStuck = false;
    bool  mPulling = false;
    float mRopeLeft = 0.0f;
    Vec3F mRopeAnchor;

    float mFuelLeft = 0.0f;
    bool  mSteering = false;
    Vec3F mSteerTarget;

    bool  mSplitWanted = false;
    bool  mSplit = false;
    float mFalling = 0.0f;

    UInt64 mLastHitsSignature = 0;

    bool  mHasBase = false; // The values of the prototype the upgrade scales
    float mBaseShockDamage = 0.0f;
    float mBaseShockRadius = 0.0f;
    float mBaseExplosionDamage = 0.0f;
    float mBaseExplosionRadius = 0.0f;
    float mBaseIgniteRadius = 0.0f;
    float mBasePullForceMax = 0.0f;
    int   mBasePierce = 0;
    int   mBaseClusterCount = 0;

private:
    void OnUpdate(float dt) override;
    void OnFixedUpdate(float dt) override;

    void ProcessHits();
    void OnHit(b3BodyId other, bool otherValid, const Vec3F& point);
    void Stick(b3BodyId other, bool otherValid, const Vec3F& point);
    void Unhook();
    void UpdateHarpoon(float dt);
    void UpdateGuidance(float dt);
    void FaceVelocity();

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
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.0f).NAME(igniteRadius);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(false).NAME(harpoon);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(110.0f).NAME(pullForce);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(2600.0f).NAME(pullForceMax);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(1500.0f).NAME(pullRamp);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(4.5f).NAME(pullSpeed);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(160.0f).NAME(holdForce);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(7.0f).NAME(ropeTime);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(85.0f).NAME(grabRadius);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(7).NAME(grabCount);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(520.0f).NAME(releaseDistance);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(420.0f).NAME(pullTravel);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(false).NAME(guided);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(2.4f).NAME(turnRate);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(2300.0f).NAME(thrust);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(4.0f).NAME(fuel);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0).NAME(clusterCount);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(380.0f).NAME(clusterSpread);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().NAME(cluster);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(false).NAME(sticky);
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
    FIELD().PRIVATE().NAME(mStick);
    FIELD().PRIVATE().NAME(mStickBody);
    FIELD().PRIVATE().NAME(mGrabs);
    FIELD().PRIVATE().DEFAULT_VALUE(0.0f).NAME(mHoldTime);
    FIELD().PRIVATE().DEFAULT_VALUE(0.0f).NAME(mHookDistance);
    FIELD().PRIVATE().DEFAULT_VALUE(false).NAME(mStuck);
    FIELD().PRIVATE().DEFAULT_VALUE(false).NAME(mPulling);
    FIELD().PRIVATE().DEFAULT_VALUE(0.0f).NAME(mRopeLeft);
    FIELD().PRIVATE().NAME(mRopeAnchor);
    FIELD().PRIVATE().DEFAULT_VALUE(0.0f).NAME(mFuelLeft);
    FIELD().PRIVATE().DEFAULT_VALUE(false).NAME(mSteering);
    FIELD().PRIVATE().NAME(mSteerTarget);
    FIELD().PRIVATE().DEFAULT_VALUE(false).NAME(mSplitWanted);
    FIELD().PRIVATE().DEFAULT_VALUE(false).NAME(mSplit);
    FIELD().PRIVATE().DEFAULT_VALUE(0.0f).NAME(mFalling);
    FIELD().PRIVATE().DEFAULT_VALUE(0).NAME(mLastHitsSignature);
    FIELD().PRIVATE().DEFAULT_VALUE(false).NAME(mHasBase);
    FIELD().PRIVATE().DEFAULT_VALUE(0.0f).NAME(mBaseShockDamage);
    FIELD().PRIVATE().DEFAULT_VALUE(0.0f).NAME(mBaseShockRadius);
    FIELD().PRIVATE().DEFAULT_VALUE(0.0f).NAME(mBaseExplosionDamage);
    FIELD().PRIVATE().DEFAULT_VALUE(0.0f).NAME(mBaseExplosionRadius);
    FIELD().PRIVATE().DEFAULT_VALUE(0.0f).NAME(mBaseIgniteRadius);
    FIELD().PRIVATE().DEFAULT_VALUE(0.0f).NAME(mBasePullForceMax);
    FIELD().PRIVATE().DEFAULT_VALUE(0).NAME(mBasePierce);
    FIELD().PRIVATE().DEFAULT_VALUE(0).NAME(mBaseClusterCount);
}
END_META;
CLASS_METHODS_META(Projectile)
{

    FUNCTION().PUBLIC().SIGNATURE(void, Launch, const Ref<Castle>&, const Vec3F&);
    FUNCTION().PUBLIC().SIGNATURE(bool, TakeExplosion);
    FUNCTION().PUBLIC().SIGNATURE(bool, IsDead);
    FUNCTION().PUBLIC().SIGNATURE(void, Remove);
    FUNCTION().PUBLIC().SIGNATURE(bool, IsControllable);
    FUNCTION().PUBLIC().SIGNATURE(bool, IsHooked);
    FUNCTION().PUBLIC().SIGNATURE(bool, HasRope);
    FUNCTION().PUBLIC().SIGNATURE(bool, IsArmed);
    FUNCTION().PUBLIC().SIGNATURE(void, SetRopeAnchor, const Vec3F&);
    FUNCTION().PUBLIC().SIGNATURE(const Vec3F&, GetRopeAnchor);
    FUNCTION().PUBLIC().SIGNATURE(void, SetPulling, bool);
    FUNCTION().PUBLIC().SIGNATURE(bool, IsPulling);
    FUNCTION().PUBLIC().SIGNATURE(void, Steer, const Vec3F&);
    FUNCTION().PUBLIC().SIGNATURE(void, StopSteering);
    FUNCTION().PUBLIC().SIGNATURE(void, RequestSplit);
    FUNCTION().PUBLIC().SIGNATURE(bool, TakeSplit);
    FUNCTION().PUBLIC().SIGNATURE(void, Detonate);
    FUNCTION().PUBLIC().SIGNATURE(Vec3F, GetPosition);
    FUNCTION().PUBLIC().SIGNATURE(Vec3F, GetVelocity);
    FUNCTION().PUBLIC().SIGNATURE(void, SetUpgrade, int, float, float);
    FUNCTION().PRIVATE().SIGNATURE(void, OnUpdate, float);
    FUNCTION().PRIVATE().SIGNATURE(void, OnFixedUpdate, float);
    FUNCTION().PRIVATE().SIGNATURE(void, ProcessHits);
    FUNCTION().PRIVATE().SIGNATURE(void, OnHit, b3BodyId, bool, const Vec3F&);
    FUNCTION().PRIVATE().SIGNATURE(void, Stick, b3BodyId, bool, const Vec3F&);
    FUNCTION().PRIVATE().SIGNATURE(void, Unhook);
    FUNCTION().PRIVATE().SIGNATURE(void, UpdateHarpoon, float);
    FUNCTION().PRIVATE().SIGNATURE(void, UpdateGuidance, float);
    FUNCTION().PRIVATE().SIGNATURE(void, FaceVelocity);
}
END_META;
// --- END META ---
