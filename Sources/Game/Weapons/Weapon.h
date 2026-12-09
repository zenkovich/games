#pragma once

#include "o2/Assets/Types/ActorAsset.h"
#include "o2/Scene/ActorLinkRef.h"
#include "o2/Scene/Component.h"

#include "Castle/Castle.h"

using namespace o2;

// Where and how the selected weapon is aimed now: what a shot of it is made from
struct WeaponAim
{
    Vec3F       muzzle;
    Vec3F       velocity; // Launch velocity, world units a second
    Vec3F       target;   // The aimed point
    Vec3F       eye;      // The camera
    Ref<Castle> castle;
};

// One of the player's weapons: its balance, the projectile it fires and the parts of its model that
// follow the aim. The model turns around Z on the weapon actor itself; the pitch pivot is its child
// and tilts around X, the muzzle is a child of the pivot. A held weapon fires while the finger is down: one
// shot of its ammo is a burst. A weapon that fires no projectile - a flame, a discharge - does its shot itself
class Weapon: public Component
{
public:
    String title = String("Cannon"); // Name shown in the HUD @SERIALIZABLE @EDITOR_PROPERTY

    int   ammo = 5;               // Shots per level @SERIALIZABLE @EDITOR_PROPERTY
    float muzzleSpeed = 2800.0f;  // Launch speed, world units per second @SERIALIZABLE @EDITOR_PROPERTY
    float ropeTie = 0.3f;         // Where a rope is tied, from the base of the weapon (0) to its muzzle (1): under it, its end hidden @SERIALIZABLE @EDITOR_PROPERTY
    bool  highArc = false;        // Lobs the shot over instead of firing flat @SERIALIZABLE @EDITOR_PROPERTY
    bool  straight = false;       // Fires straight at the aim without an arc: shots with an engine @SERIALIZABLE @EDITOR_PROPERTY
    int   shots = 1;              // Projectiles in one shot @SERIALIZABLE @EDITOR_PROPERTY
    float spread = 0.0f;          // Scatter of the projectiles of one shot, degrees @SERIALIZABLE @EDITOR_PROPERTY
    float reloadTime = 0.7f;      // Seconds before the next shot @SERIALIZABLE @EDITOR_PROPERTY

    bool  held = false;           // Fires while the finger is down; a burst spends one shot of the ammo @SERIALIZABLE @EDITOR_PROPERTY
    float fireRate = 12.0f;       // Projectiles a second of a held weapon at full spin @SERIALIZABLE @EDITOR_PROPERTY
    float spinUpTime = 0.6f;      // Seconds a held weapon takes to come to full spin @SERIALIZABLE @EDITOR_PROPERTY
    float burstTime = 2.0f;       // Longest burst, seconds @SERIALIZABLE @EDITOR_PROPERTY

    int   upgrade = 0;            // Level of the upgrade, 0..4 @SERIALIZABLE @EDITOR_PROPERTY
    float damageGrowth = 0.25f;   // Damage added by every level, share of the base @SERIALIZABLE @EDITOR_PROPERTY
    float reachGrowth = 0.1f;     // Radius of the blasts and the shocks added by every level @SERIALIZABLE @EDITOR_PROPERTY
    float impulseGrowth = 0.0f;   // Push of the blasts and the shocks added by every level, share of the base @SERIALIZABLE @EDITOR_PROPERTY
    float aimError = 0.0f;        // How far from the aimed point a shot may land, world units; the upgrades make it less @SERIALIZABLE @EDITOR_PROPERTY

    AssetRef<ActorAsset> projectile; // Projectile prototype: a RigidBody3D with a Projectile component @SERIALIZABLE @EDITOR_PROPERTY
    AssetRef<ActorAsset> fireEffect; // Spawned at the muzzle on a shot, looking along the barrel @SERIALIZABLE @EDITOR_PROPERTY

    LinkRef<Actor> pitchPivot; // Child that tilts up and down with the aim @SERIALIZABLE @EDITOR_PROPERTY
    LinkRef<Actor> muzzle;     // Child of the pivot where the projectiles appear @SERIALIZABLE @EDITOR_PROPERTY
    LinkRef<Actor> loaded;     // The shot lying in the weapon: hidden when it flies, back when reloaded @SERIALIZABLE @EDITOR_PROPERTY
    LinkRef<Actor> spinner;    // Part that spins up with the fire: barrels, a disc @SERIALIZABLE @EDITOR_PROPERTY

    Vec3F spinAxis = Vec3F(0.0f, 1.0f, 0.0f); // Axis the spinner turns around, in its own space @SERIALIZABLE @EDITOR_PROPERTY
    float spinSpeed = 25.0f;  // Radians a second of the spinner at full spin @SERIALIZABLE @EDITOR_PROPERTY
    float idleSpin = 0.0f;    // Spin kept while the weapon is in hands and silent @SERIALIZABLE @EDITOR_PROPERTY
    float spinDown = 1.2f;    // Seconds the spin takes to die down @SERIALIZABLE @EDITOR_PROPERTY

    String fireAnimation = String("fire"); // State of the weapon's AnimationComponent played on a shot @SERIALIZABLE @EDITOR_PROPERTY

    float armRest = 0.0f;        // A throwing arm cocked, degrees around X from along +Y; differing from armThrow the pitch pivot is the arm, not the aim @SERIALIZABLE @EDITOR_PROPERTY
    float armThrow = 0.0f;       // The arm against the beam: the shot leaves it here @SERIALIZABLE @EDITOR_PROPERTY
    float armRoll = 0.0f;        // The arm turned around its length, degrees: its cup open up when cocked and along the swing @SERIALIZABLE @EDITOR_PROPERTY
    float armSwingTime = 0.11f;  // Seconds of the swing from cocked to the beam @SERIALIZABLE @EDITOR_PROPERTY
    float armBounce = 14.0f;     // Degrees it bounces back off the beam @SERIALIZABLE @EDITOR_PROPERTY

public:
    // Returns the name shown in the HUD @SCRIPTABLE
    String GetTitle() const;

    // Returns the shots left @SCRIPTABLE
    int GetAmmoLeft() const;

    // Gives the full ammo back @SCRIPTABLE
    void Refill();

    // Sets the shots left
    void SetAmmoLeft(int shots);

    // Spends one shot unless the ammo is endless; false when there is none left
    bool TakeShot(bool endless);

    // Turns the model along the direction and returns the muzzle position in the world
    Vec3F AimAt(const Vec3F& direction);

    // Plays the fire animation of the model and spawns the fire effect at the muzzle
    void PlayFire(const Vec3F& muzzlePosition, const Quat& heading);

    // Shows or hides the shot lying in the weapon
    void ShowLoaded(bool visible);

    // Spins the spinner up towards the share of its full speed, 0..1, over the spin up time
    void SpinUp(float dt);

    // Returns the share of the full spin, 0..1
    float GetSpin() const;

    // Returns how many times the upgrades make the damage and the reach of its own shots
    float GetDamageScale() const;
    float GetReachScale() const;

    // Fires a shot of its own instead of a projectile; false lets the controller launch the projectile
    virtual bool Discharge(const WeaponAim& aim);

    // Called every frame of the burst of a held weapon without a projectile
    virtual void Stream(const WeaponAim& aim, float dt);

    // Called when the burst of a held weapon is over
    virtual void EndStream();

    // Called every frame while the weapon is in hands: the spinner slows down, the effects fade, the arm winds back
    virtual void UpdateWeapon(float dt, const Vec3F& eye);

    // Returns true when the pitch pivot is a throwing arm
    bool HasArm() const;

    // Returns the angle of the arm now, degrees
    float GetArmAngle() const;

    // Returns the turn of the arm at the angle, degrees: its swing and its roll
    Quat ArmRotation(float angle) const;

    SERIALIZABLE(Weapon);
    CLONEABLE_REF(Weapon);

protected:
    int   mAmmoLeft = 0;
    bool  mStarted = false;
    float mSpin = 0.0f;
    float mSpinAngle = 0.0f;
    bool  mSpinning = false; // Spun up this frame
    float mArmTime = -1.0f;  // Seconds since the arm was let go; below zero while it lies cocked

protected:
    void OnStart() override;

    REF_COUNTERABLE_IMPL(Component);
};
// --- META ---

CLASS_BASES_META(Weapon)
{
    BASE_CLASS(Component);
}
END_META;
CLASS_FIELDS_META(Weapon)
{
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(String("Cannon")).NAME(title);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(5).NAME(ammo);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(2800.0f).NAME(muzzleSpeed);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.3f).NAME(ropeTie);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(false).NAME(highArc);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(false).NAME(straight);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(1).NAME(shots);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.0f).NAME(spread);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.7f).NAME(reloadTime);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(false).NAME(held);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(12.0f).NAME(fireRate);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.6f).NAME(spinUpTime);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(2.0f).NAME(burstTime);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0).NAME(upgrade);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.25f).NAME(damageGrowth);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.1f).NAME(reachGrowth);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.0f).NAME(impulseGrowth);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.0f).NAME(aimError);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().NAME(projectile);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().NAME(fireEffect);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().NAME(pitchPivot);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().NAME(muzzle);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().NAME(loaded);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().NAME(spinner);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(Vec3F(0.0f, 1.0f, 0.0f)).NAME(spinAxis);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(25.0f).NAME(spinSpeed);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.0f).NAME(idleSpin);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(1.2f).NAME(spinDown);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(String("fire")).NAME(fireAnimation);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.0f).NAME(armRest);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.0f).NAME(armThrow);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.0f).NAME(armRoll);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.11f).NAME(armSwingTime);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(14.0f).NAME(armBounce);
    FIELD().PROTECTED().DEFAULT_VALUE(0).NAME(mAmmoLeft);
    FIELD().PROTECTED().DEFAULT_VALUE(false).NAME(mStarted);
    FIELD().PROTECTED().DEFAULT_VALUE(0.0f).NAME(mSpin);
    FIELD().PROTECTED().DEFAULT_VALUE(0.0f).NAME(mSpinAngle);
    FIELD().PROTECTED().DEFAULT_VALUE(false).NAME(mSpinning);
    FIELD().PROTECTED().DEFAULT_VALUE(-1.0f).NAME(mArmTime);
}
END_META;
CLASS_METHODS_META(Weapon)
{

    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(String, GetTitle);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(int, GetAmmoLeft);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(void, Refill);
    FUNCTION().PUBLIC().SIGNATURE(void, SetAmmoLeft, int);
    FUNCTION().PUBLIC().SIGNATURE(bool, TakeShot, bool);
    FUNCTION().PUBLIC().SIGNATURE(Vec3F, AimAt, const Vec3F&);
    FUNCTION().PUBLIC().SIGNATURE(void, PlayFire, const Vec3F&, const Quat&);
    FUNCTION().PUBLIC().SIGNATURE(void, ShowLoaded, bool);
    FUNCTION().PUBLIC().SIGNATURE(void, SpinUp, float);
    FUNCTION().PUBLIC().SIGNATURE(float, GetSpin);
    FUNCTION().PUBLIC().SIGNATURE(float, GetDamageScale);
    FUNCTION().PUBLIC().SIGNATURE(float, GetReachScale);
    FUNCTION().PUBLIC().SIGNATURE(bool, Discharge, const WeaponAim&);
    FUNCTION().PUBLIC().SIGNATURE(void, Stream, const WeaponAim&, float);
    FUNCTION().PUBLIC().SIGNATURE(void, EndStream);
    FUNCTION().PUBLIC().SIGNATURE(void, UpdateWeapon, float, const Vec3F&);
    FUNCTION().PUBLIC().SIGNATURE(bool, HasArm);
    FUNCTION().PUBLIC().SIGNATURE(float, GetArmAngle);
    FUNCTION().PUBLIC().SIGNATURE(Quat, ArmRotation, float);
    FUNCTION().PROTECTED().SIGNATURE(void, OnStart);
}
END_META;
// --- END META ---
