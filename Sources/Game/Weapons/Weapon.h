#pragma once

#include "o2/Assets/Types/ActorAsset.h"
#include "o2/Scene/ActorLinkRef.h"
#include "o2/Scene/Component.h"

using namespace o2;

// One of the player's weapons: its balance, the projectile it fires and the parts of its model that
// follow the aim. The model turns around Z on the weapon actor itself; the pitch pivot is its child
// and tilts around X, the muzzle is a child of the pivot
class Weapon: public Component
{
public:
    String title = String("Cannon"); // Name shown in the HUD @SERIALIZABLE @EDITOR_PROPERTY

    int   ammo = 5;               // Shots per level @SERIALIZABLE @EDITOR_PROPERTY
    float muzzleSpeed = 2800.0f;  // Launch speed, world units per second @SERIALIZABLE @EDITOR_PROPERTY
    bool  highArc = false;        // Lobs the shot over instead of firing flat @SERIALIZABLE @EDITOR_PROPERTY
    bool  straight = false;       // Fires straight at the aim without an arc: shots with an engine @SERIALIZABLE @EDITOR_PROPERTY
    int   shots = 1;              // Projectiles in one shot @SERIALIZABLE @EDITOR_PROPERTY
    float spread = 0.0f;          // Scatter of the projectiles of one shot, degrees @SERIALIZABLE @EDITOR_PROPERTY
    float reloadTime = 0.7f;      // Seconds before the next shot @SERIALIZABLE @EDITOR_PROPERTY
    float markRadius = 90.0f;     // Radius of the aim mark laid on the aimed place, world units @SERIALIZABLE @EDITOR_PROPERTY

    int   upgrade = 0;            // Level of the upgrade, 0..4 @SERIALIZABLE @EDITOR_PROPERTY
    float damageGrowth = 0.25f;   // Damage added by every level, share of the base @SERIALIZABLE @EDITOR_PROPERTY
    float reachGrowth = 0.1f;     // Radius of the blasts and the shocks added by every level @SERIALIZABLE @EDITOR_PROPERTY

    AssetRef<ActorAsset> projectile; // Projectile prototype: a RigidBody3D with a Projectile component @SERIALIZABLE @EDITOR_PROPERTY
    AssetRef<ActorAsset> fireEffect; // Spawned at the muzzle on a shot, looking along the barrel @SERIALIZABLE @EDITOR_PROPERTY

    LinkRef<Actor> pitchPivot; // Child that tilts up and down with the aim @SERIALIZABLE @EDITOR_PROPERTY
    LinkRef<Actor> muzzle;     // Child of the pivot where the projectiles appear @SERIALIZABLE @EDITOR_PROPERTY

    String fireAnimation = String("fire"); // State of the weapon's AnimationComponent played on a shot @SERIALIZABLE @EDITOR_PROPERTY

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

    SERIALIZABLE(Weapon);
    CLONEABLE_REF(Weapon);

private:
    int  mAmmoLeft = 0;
    bool mStarted = false;

private:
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
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(false).NAME(highArc);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(false).NAME(straight);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(1).NAME(shots);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.0f).NAME(spread);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.7f).NAME(reloadTime);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(90.0f).NAME(markRadius);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0).NAME(upgrade);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.25f).NAME(damageGrowth);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.1f).NAME(reachGrowth);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().NAME(projectile);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().NAME(fireEffect);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().NAME(pitchPivot);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().NAME(muzzle);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(String("fire")).NAME(fireAnimation);
    FIELD().PRIVATE().DEFAULT_VALUE(0).NAME(mAmmoLeft);
    FIELD().PRIVATE().DEFAULT_VALUE(false).NAME(mStarted);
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
    FUNCTION().PRIVATE().SIGNATURE(void, OnStart);
}
END_META;
// --- END META ---
