#pragma once

#include "o2/Assets/Types/ActorAsset.h"
#include "o2/Scene/Component.h"
#include "o2/Scene/Physics3D/RigidBody3D.h"

#include "Castle/Castle.h"

using namespace o2;

// What a weapon fires. Lives on a RigidBody3D actor of a projectile prototype: the body does the
// flying and the hitting, this component adds what the type of the shot is about - smashing or cutting
// through several pieces, exploding, setting wood on fire, splashing acid, biting in with the teeth of a
// grappling hook and being pulled back on a rope, following the finger, splitting into bomblets, flying in
// a pair joined by a chain, waiting stuck for the detonation - and removes the shot when its time is over.
// A shot is used again and again
class Projectile: public Component
{
public:
    float lifetime = 7.0f; // Seconds before the shot disappears @SERIALIZABLE @EDITOR_PROPERTY
    float gravity = 1.0f;  // Share of the gravity it falls with @SERIALIZABLE @EDITOR_PROPERTY

    int   pierce = 0;              // Castle pieces smashed through without losing the course @SERIALIZABLE @EDITOR_PROPERTY
    float pierceSpeedKeep = 0.85f; // Share of speed kept after each smashed piece @SERIALIZABLE @EDITOR_PROPERTY
    bool  keepHeading = false;     // Flies without tumbling until it stops piercing @SERIALIZABLE @EDITOR_PROPERTY
    bool  faceCourse = false;      // Turns its nose along the course until the first hit: a bomb @SERIALIZABLE @EDITOR_PROPERTY
    float cutThickness = 0.0f;     // Pierces only wood and pieces thinner than this when above zero @SERIALIZABLE @EDITOR_PROPERTY
    bool  metalStops = false;      // Iron is not pierced @SERIALIZABLE @EDITOR_PROPERTY
    float spin = 0.0f;             // Radians a second it spins around its up axis, kept up through the pieces it cuts @SERIALIZABLE @EDITOR_PROPERTY
    float spinDecay = 0.0f;        // Share of that spin lost every second after the first hit: it spins on by inertia, bouncing, slower and slower @SERIALIZABLE @EDITOR_PROPERTY
    float discRadius = 0.0f;       // A disc of this radius across its up axis is added to its body: a saw @SERIALIZABLE @EDITOR_PROPERTY
    float discThickness = 14.0f;   // @SERIALIZABLE @EDITOR_PROPERTY
    float discDensity = 3.0f;      // @SERIALIZABLE @EDITOR_PROPERTY
    float discBounce = 0.35f;      // How the disc bounces off what it hits @SERIALIZABLE @EDITOR_PROPERTY

    float shockRadius = 0.0f;  // The first hit shatters and shakes loose the pieces this close to it, world units @SERIALIZABLE @EDITOR_PROPERTY
    float shockDamage = 0.0f;  // Damage of that hit to a piece at its very point, fading to the radius @SERIALIZABLE @EDITOR_PROPERTY
    float shockImpulse = 0.0f; // Push of that hit per square meter of the surface facing it @SERIALIZABLE @EDITOR_PROPERTY

    float explosionRadius = 0.0f;  // Explodes on the first hit when above zero, world units @SERIALIZABLE @EDITOR_PROPERTY
    float explosionDamage = 0.0f;  // Damage to a piece at the center of the explosion @SERIALIZABLE @EDITOR_PROPERTY
    float explosionImpulse = 0.0f; // Push of the explosion per square meter of the surface facing it @SERIALIZABLE @EDITOR_PROPERTY
    float blastDepth = 0.0f;       // The blast goes off this far under the point of the hit: it heaves what it lands on @SERIALIZABLE @EDITOR_PROPERTY

    float igniteRadius = 0.0f; // Sets the flammable pieces this close to the first hit on fire @SERIALIZABLE @EDITOR_PROPERTY

    float shockwaveRadius = 0.0f;  // The explosion sends a wave this far that throws everything outwards @SERIALIZABLE @EDITOR_PROPERTY
    float shockwaveImpulse = 0.0f; // Push of the wave at its start, per square meter @SERIALIZABLE @EDITOR_PROPERTY
    float shockwaveTime = 0.7f;    // Seconds the wave takes to run out @SERIALIZABLE @EDITOR_PROPERTY
    AssetRef<ActorAsset> cloudEffect; // Rises over the blast a moment after it: the cap of the mushroom @SERIALIZABLE @EDITOR_PROPERTY
    float cloudHeight = 1100.0f;   // @SERIALIZABLE @EDITOR_PROPERTY
    float cloudDelay = 0.45f;      // Seconds after the blast @SERIALIZABLE @EDITOR_PROPERTY

    float corrodeRadius = 0.0f;    // Splashes acid on the first hit: the pieces this close corrode @SERIALIZABLE @EDITOR_PROPERTY
    float corrodeDamage = 0.0f;    // What a piece at the center of the splash loses over the time @SERIALIZABLE @EDITOR_PROPERTY
    float corrodeTime = 4.0f;      // Seconds the acid eats @SERIALIZABLE @EDITOR_PROPERTY

    bool  harpoon = false;     // Sticks into what it hits; held, the rope reels it back @SERIALIZABLE @EDITOR_PROPERTY
    float pullForce = 110.0f;  // Force the winch starts pulling with, newtons @SERIALIZABLE @EDITOR_PROPERTY
    float pullForceMax = 2600.0f; // Most the winch pulls with @SERIALIZABLE @EDITOR_PROPERTY
    float pullRamp = 1500.0f;  // Newtons the pull grows by every second it is held @SERIALIZABLE @EDITOR_PROPERTY
    float pullSpeed = 4.5f;    // Speed the winch reels in at, meters a second @SERIALIZABLE @EDITOR_PROPERTY
    float holdForce = 160.0f;  // Pull that tears the harpoon out of what it is stuck in @SERIALIZABLE @EDITOR_PROPERTY
    float ropeTime = 7.0f;     // Seconds the rope holds after the harpoon has stuck @SERIALIZABLE @EDITOR_PROPERTY
    int   pullsToRelease = 2;  // The hook lets go when the finger leaves the winch after this many pulls @SERIALIZABLE @EDITOR_PROPERTY
    float grabRadius = 85.0f;  // Pieces this close to where the harpoon sticks are dragged out with the one it holds @SERIALIZABLE @EDITOR_PROPERTY
    int   grabCount = 7;       // Most of them @SERIALIZABLE @EDITOR_PROPERTY
    Vector<Vec3F> teeth;       // Tips of the teeth of a grappling hook in its own space: each bites into a piece it touches @SERIALIZABLE @EDITOR_PROPERTY
    float toothGrip = 42.0f;   // How far from a tip a piece is bitten @SERIALIZABLE @EDITOR_PROPERTY
    float bite = 24.0f;        // How deep the hook goes in when it bites @SERIALIZABLE @EDITOR_PROPERTY
    Vec3F ropeEye;             // Where the rope is tied, in its own space @SERIALIZABLE @EDITOR_PROPERTY
    float releaseDistance = 520.0f; // The winch lets go of what it has pulled this close to the battery @SERIALIZABLE @EDITOR_PROPERTY
    float pullTravel = 420.0f;      // ... or once it has dragged it this far out, world units @SERIALIZABLE @EDITOR_PROPERTY

    bool  powered = false;     // An engine keeps it on the launch course at the thrust speed, out of the gravity, while the fuel lasts @SERIALIZABLE @EDITOR_PROPERTY
    float thrust = 2300.0f;    // Speed the engine keeps while the fuel lasts, world units a second @SERIALIZABLE @EDITOR_PROPERTY
    float fuel = 4.0f;         // Seconds the engine works @SERIALIZABLE @EDITOR_PROPERTY
    bool  followCamera = false; // The camera flies after it and watches where it ends @SERIALIZABLE @EDITOR_PROPERTY

    float chainLength = 0.0f;  // Two of them fly joined by a chain this long when above zero @SERIALIZABLE @EDITOR_PROPERTY
    float chainSpacing = 50.0f; // How far apart the two leave the muzzle @SERIALIZABLE @EDITOR_PROPERTY
    float chainSpread = 420.0f; // Speed they fly apart with, world units a second @SERIALIZABLE @EDITOR_PROPERTY
    float chainSpin = 650.0f;  // Speed they turn around each other with @SERIALIZABLE @EDITOR_PROPERTY
    int   chainCuts = 10;      // Pieces the chain cuts through at most @SERIALIZABLE @EDITOR_PROPERTY
    float chainDamage = 2.5f;  // Damage of the chain to a piece it can not cut @SERIALIZABLE @EDITOR_PROPERTY

    int   clusterCount = 0;        // Bomblets it splits into on a tap; left alone it lands whole @SERIALIZABLE @EDITOR_PROPERTY
    float clusterSpread = 380.0f;  // Speed the bomblets fly apart with, world units a second @SERIALIZABLE @EDITOR_PROPERTY
    AssetRef<ActorAsset> cluster;  // Prototype of a bomblet @SERIALIZABLE @EDITOR_PROPERTY

    bool  sticky = false;      // Sticks where it hits and waits for the detonation @SERIALIZABLE @EDITOR_PROPERTY

    AssetRef<ActorAsset> hitEffect;       // Played at the first hit @SERIALIZABLE @EDITOR_PROPERTY
    AssetRef<ActorAsset> explosionEffect; // Played where it explodes @SERIALIZABLE @EDITOR_PROPERTY
    AssetRef<ActorAsset> cutEffect;       // Played at every piece it cuts or pierces @SERIALIZABLE @EDITOR_PROPERTY
    AssetRef<ActorAsset> corrodeEffect;   // Fumes over the pieces the acid eats @SERIALIZABLE @EDITOR_PROPERTY

public:
    // Starts the flight with a velocity in world units per second
    void Launch(const Ref<Castle>& castle, const Vec3F& velocity);

    // Returns true once after the shot has exploded
    bool TakeExplosion();

    // Returns true once after the shot has splashed acid, with the place
    bool TakeSplash(Vec3F& point);

    // Returns true when the shot is gone
    bool IsDead() const;

    // Takes the shot out of the game
    void Remove();

    // Returns true while the player may split or pull it
    bool IsControllable() const;

    // Returns true while it is in the air and has hit nothing yet
    bool IsFlying() const;

    // Returns true when it is a harpoon stuck in something, on its rope
    bool IsHooked() const;

    // Returns true while a harpoon has its rope: flying out or hooked
    bool HasRope() const;

    // Returns the number of teeth of a grappling hook holding a piece
    int GetBitingTeeth() const;

    // Cuts the rope of a harpoon: it lets go of what it holds, or falls if still flying
    void Release();

    // Returns the world point the rope is tied to
    Vec3F GetRopeEnd() const;

    // Returns true when it is a charge stuck and waiting for the detonation
    bool IsArmed() const;

    // Where the rope of a harpoon goes from
    void SetRopeAnchor(const Vec3F& anchor);

    const Vec3F& GetRopeAnchor() const;

    // Reels a hooked harpoon in while true
    void SetPulling(bool pulling);

    bool IsPulling() const;

    // Joins the shot to its pair by a chain once both bodies are made; the leader draws the chain and cuts with it
    void SetChainPartner(const Ref<Projectile>& partner, bool leader);

    // Returns true while the chain holds the pair
    bool IsChained() const;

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
    void SetUpgrade(int level, float damageGrowth, float reachGrowth, float impulseGrowth = 0.0f);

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
    int   mPulls = 0;         // Pulls of the winch since the hook bit
    float mSpin = 0.0f;       // Spin a disc keeps, radians a second
    float mHookDistance = 0.0f; // From the battery to where the harpoon stuck
    bool  mStuck = false;
    bool  mPulling = false;
    float mRopeLeft = 0.0f;
    Vec3F mRopeAnchor;

    float mFuelLeft = 0.0f;

    bool  mSplitWanted = false;
    bool  mSplit = false;
    float mFalling = 0.0f;

    UInt64 mLastHitsSignature = 0;

    std::vector<b3JointId> mTeeth; // Welds of the teeth of a grappling hook
    bool  mReleased = false;      // The rope was cut: it never sticks again

    bool  mSplashed = false;
    Vec3F mSplashPoint;

    WeakRef<Projectile> mPartner;
    bool      mLeader = false;
    b3JointId mChain = {};
    bool      mChainMade = false;
    int       mCutsLeft = 0;
    std::vector<int> mChainTouched; // Pieces the chain could not cut and has hurt already
    Vector<Ref<Actor>> mLinks;     // Links of the chain drawn by the leader
    bool      mLinksFound = false;

    bool  mHasBase = false; // The values of the prototype the upgrade scales
    float mBaseShockDamage = 0.0f;
    float mBaseShockRadius = 0.0f;
    float mBaseExplosionDamage = 0.0f;
    float mBaseExplosionRadius = 0.0f;
    float mBaseIgniteRadius = 0.0f;
    float mBasePullForceMax = 0.0f;
    float mBaseCorrodeDamage = 0.0f;
    float mBaseCorrodeRadius = 0.0f;
    float mBaseShockwaveImpulse = 0.0f;
    float mBaseShockImpulse = 0.0f;
    float mUpgradePush = 0.0f; // What the upgrades add to the push: the hit of a shot flashes the brighter
    float mBaseExplosionImpulse = 0.0f;
    int   mBasePierce = 0;
    int   mBaseClusterCount = 0;

private:
    void OnUpdate(float dt) override;
    void OnFixedUpdate(float dt) override;

    void ProcessHits();
    void OnHit(b3BodyId other, bool otherValid, const Vec3F& point);
    void Stick(b3BodyId other, bool otherValid, const Vec3F& point);
    void BiteTeeth(b3BodyId other, bool otherValid, const Vec3F& point);
    void TearTeeth();

    // A disc spins on by inertia after its hits, slower and slower
    void KeepSpinning(float dt);

    // Returns true when the body is held by this hook only: torn out of the castle, it is dragged, not torn away
    bool IsHeldFree(b3BodyId body) const;
    bool Cut(int piece, const Vec3F& point);
    void AddDisc();
    void UpdateChain();
    void CutWithChain();
    void ShowLinks(bool visible);
    void BreakChain();
    void Unhook();
    void UpdateHarpoon(float dt);
    void UpdateEngine(float dt);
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
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(1.0f).NAME(gravity);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0).NAME(pierce);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.85f).NAME(pierceSpeedKeep);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(false).NAME(keepHeading);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(false).NAME(faceCourse);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.0f).NAME(cutThickness);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(false).NAME(metalStops);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.0f).NAME(spin);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.0f).NAME(spinDecay);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.0f).NAME(discRadius);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(14.0f).NAME(discThickness);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(3.0f).NAME(discDensity);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.35f).NAME(discBounce);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.0f).NAME(shockRadius);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.0f).NAME(shockDamage);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.0f).NAME(shockImpulse);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.0f).NAME(explosionRadius);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.0f).NAME(explosionDamage);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.0f).NAME(explosionImpulse);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.0f).NAME(blastDepth);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.0f).NAME(igniteRadius);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.0f).NAME(shockwaveRadius);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.0f).NAME(shockwaveImpulse);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.7f).NAME(shockwaveTime);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().NAME(cloudEffect);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(1100.0f).NAME(cloudHeight);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.45f).NAME(cloudDelay);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.0f).NAME(corrodeRadius);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.0f).NAME(corrodeDamage);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(4.0f).NAME(corrodeTime);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(false).NAME(harpoon);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(110.0f).NAME(pullForce);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(2600.0f).NAME(pullForceMax);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(1500.0f).NAME(pullRamp);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(4.5f).NAME(pullSpeed);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(160.0f).NAME(holdForce);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(7.0f).NAME(ropeTime);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(2).NAME(pullsToRelease);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(85.0f).NAME(grabRadius);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(7).NAME(grabCount);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().NAME(teeth);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(42.0f).NAME(toothGrip);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(24.0f).NAME(bite);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().NAME(ropeEye);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(520.0f).NAME(releaseDistance);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(420.0f).NAME(pullTravel);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(false).NAME(powered);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(2300.0f).NAME(thrust);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(4.0f).NAME(fuel);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(false).NAME(followCamera);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.0f).NAME(chainLength);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(50.0f).NAME(chainSpacing);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(420.0f).NAME(chainSpread);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(650.0f).NAME(chainSpin);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(10).NAME(chainCuts);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(2.5f).NAME(chainDamage);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0).NAME(clusterCount);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(380.0f).NAME(clusterSpread);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().NAME(cluster);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(false).NAME(sticky);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().NAME(hitEffect);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().NAME(explosionEffect);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().NAME(cutEffect);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().NAME(corrodeEffect);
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
    FIELD().PRIVATE().DEFAULT_VALUE(0).NAME(mPulls);
    FIELD().PRIVATE().DEFAULT_VALUE(0.0f).NAME(mSpin);
    FIELD().PRIVATE().DEFAULT_VALUE(0.0f).NAME(mHookDistance);
    FIELD().PRIVATE().DEFAULT_VALUE(false).NAME(mStuck);
    FIELD().PRIVATE().DEFAULT_VALUE(false).NAME(mPulling);
    FIELD().PRIVATE().DEFAULT_VALUE(0.0f).NAME(mRopeLeft);
    FIELD().PRIVATE().NAME(mRopeAnchor);
    FIELD().PRIVATE().DEFAULT_VALUE(0.0f).NAME(mFuelLeft);
    FIELD().PRIVATE().DEFAULT_VALUE(false).NAME(mSplitWanted);
    FIELD().PRIVATE().DEFAULT_VALUE(false).NAME(mSplit);
    FIELD().PRIVATE().DEFAULT_VALUE(0.0f).NAME(mFalling);
    FIELD().PRIVATE().DEFAULT_VALUE(0).NAME(mLastHitsSignature);
    FIELD().PRIVATE().NAME(mTeeth);
    FIELD().PRIVATE().DEFAULT_VALUE(false).NAME(mReleased);
    FIELD().PRIVATE().DEFAULT_VALUE(false).NAME(mSplashed);
    FIELD().PRIVATE().NAME(mSplashPoint);
    FIELD().PRIVATE().NAME(mPartner);
    FIELD().PRIVATE().DEFAULT_VALUE(false).NAME(mLeader);
    FIELD().PRIVATE().NAME(mChain);
    FIELD().PRIVATE().DEFAULT_VALUE(false).NAME(mChainMade);
    FIELD().PRIVATE().DEFAULT_VALUE(0).NAME(mCutsLeft);
    FIELD().PRIVATE().NAME(mChainTouched);
    FIELD().PRIVATE().NAME(mLinks);
    FIELD().PRIVATE().DEFAULT_VALUE(false).NAME(mLinksFound);
    FIELD().PRIVATE().DEFAULT_VALUE(false).NAME(mHasBase);
    FIELD().PRIVATE().DEFAULT_VALUE(0.0f).NAME(mBaseShockDamage);
    FIELD().PRIVATE().DEFAULT_VALUE(0.0f).NAME(mBaseShockRadius);
    FIELD().PRIVATE().DEFAULT_VALUE(0.0f).NAME(mBaseExplosionDamage);
    FIELD().PRIVATE().DEFAULT_VALUE(0.0f).NAME(mBaseExplosionRadius);
    FIELD().PRIVATE().DEFAULT_VALUE(0.0f).NAME(mBaseIgniteRadius);
    FIELD().PRIVATE().DEFAULT_VALUE(0.0f).NAME(mBasePullForceMax);
    FIELD().PRIVATE().DEFAULT_VALUE(0.0f).NAME(mBaseCorrodeDamage);
    FIELD().PRIVATE().DEFAULT_VALUE(0.0f).NAME(mBaseCorrodeRadius);
    FIELD().PRIVATE().DEFAULT_VALUE(0.0f).NAME(mBaseShockwaveImpulse);
    FIELD().PRIVATE().DEFAULT_VALUE(0.0f).NAME(mBaseShockImpulse);
    FIELD().PRIVATE().DEFAULT_VALUE(0.0f).NAME(mUpgradePush);
    FIELD().PRIVATE().DEFAULT_VALUE(0.0f).NAME(mBaseExplosionImpulse);
    FIELD().PRIVATE().DEFAULT_VALUE(0).NAME(mBasePierce);
    FIELD().PRIVATE().DEFAULT_VALUE(0).NAME(mBaseClusterCount);
}
END_META;
CLASS_METHODS_META(Projectile)
{

    FUNCTION().PUBLIC().SIGNATURE(void, Launch, const Ref<Castle>&, const Vec3F&);
    FUNCTION().PUBLIC().SIGNATURE(bool, TakeExplosion);
    FUNCTION().PUBLIC().SIGNATURE(bool, TakeSplash, Vec3F&);
    FUNCTION().PUBLIC().SIGNATURE(bool, IsDead);
    FUNCTION().PUBLIC().SIGNATURE(void, Remove);
    FUNCTION().PUBLIC().SIGNATURE(bool, IsControllable);
    FUNCTION().PUBLIC().SIGNATURE(bool, IsFlying);
    FUNCTION().PUBLIC().SIGNATURE(bool, IsHooked);
    FUNCTION().PUBLIC().SIGNATURE(bool, HasRope);
    FUNCTION().PUBLIC().SIGNATURE(int, GetBitingTeeth);
    FUNCTION().PUBLIC().SIGNATURE(void, Release);
    FUNCTION().PUBLIC().SIGNATURE(Vec3F, GetRopeEnd);
    FUNCTION().PUBLIC().SIGNATURE(bool, IsArmed);
    FUNCTION().PUBLIC().SIGNATURE(void, SetRopeAnchor, const Vec3F&);
    FUNCTION().PUBLIC().SIGNATURE(const Vec3F&, GetRopeAnchor);
    FUNCTION().PUBLIC().SIGNATURE(void, SetPulling, bool);
    FUNCTION().PUBLIC().SIGNATURE(bool, IsPulling);
    FUNCTION().PUBLIC().SIGNATURE(void, SetChainPartner, const Ref<Projectile>&, bool);
    FUNCTION().PUBLIC().SIGNATURE(bool, IsChained);
    FUNCTION().PUBLIC().SIGNATURE(void, RequestSplit);
    FUNCTION().PUBLIC().SIGNATURE(bool, TakeSplit);
    FUNCTION().PUBLIC().SIGNATURE(void, Detonate);
    FUNCTION().PUBLIC().SIGNATURE(Vec3F, GetPosition);
    FUNCTION().PUBLIC().SIGNATURE(Vec3F, GetVelocity);
    FUNCTION().PUBLIC().SIGNATURE(void, SetUpgrade, int, float, float, float);
    FUNCTION().PRIVATE().SIGNATURE(void, OnUpdate, float);
    FUNCTION().PRIVATE().SIGNATURE(void, OnFixedUpdate, float);
    FUNCTION().PRIVATE().SIGNATURE(void, ProcessHits);
    FUNCTION().PRIVATE().SIGNATURE(void, OnHit, b3BodyId, bool, const Vec3F&);
    FUNCTION().PRIVATE().SIGNATURE(void, Stick, b3BodyId, bool, const Vec3F&);
    FUNCTION().PRIVATE().SIGNATURE(void, BiteTeeth, b3BodyId, bool, const Vec3F&);
    FUNCTION().PRIVATE().SIGNATURE(void, TearTeeth);
    FUNCTION().PRIVATE().SIGNATURE(void, KeepSpinning, float);
    FUNCTION().PRIVATE().SIGNATURE(bool, IsHeldFree, b3BodyId);
    FUNCTION().PRIVATE().SIGNATURE(bool, Cut, int, const Vec3F&);
    FUNCTION().PRIVATE().SIGNATURE(void, AddDisc);
    FUNCTION().PRIVATE().SIGNATURE(void, UpdateChain);
    FUNCTION().PRIVATE().SIGNATURE(void, CutWithChain);
    FUNCTION().PRIVATE().SIGNATURE(void, ShowLinks, bool);
    FUNCTION().PRIVATE().SIGNATURE(void, BreakChain);
    FUNCTION().PRIVATE().SIGNATURE(void, Unhook);
    FUNCTION().PRIVATE().SIGNATURE(void, UpdateHarpoon, float);
    FUNCTION().PRIVATE().SIGNATURE(void, UpdateEngine, float);
    FUNCTION().PRIVATE().SIGNATURE(void, FaceVelocity);
}
END_META;
// --- END META ---
