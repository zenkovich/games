#pragma once

#include "o2/Assets/Types/ActorAsset.h"
#include "o2/Scene/ActorLinkRef.h"
#include "o2/Scene/CameraActor.h"
#include "o2/Scene/Component.h"
#include "o2/Scene/ComponentLinkRef.h"

#include "Castle/Castle.h"
#include "Weapons/AimArea.h"
#include "Weapons/Projectile.h"
#include "Weapons/Weapon.h"

using namespace o2;

// The player's battery. Its weapons are the Weapon components on the children of its actor, in the
// order of the HUD buttons; one is selected and shown. Pressing on the field aims the selected weapon
// at the point under the cursor - the model turns, a dotted trajectory and a marker show the shot -
// and releasing fires. Presses on UI widgets are left to the UI
class WeaponController: public Component
{
public:
    LinkRef<CameraActor> camera;  // Camera the aim ray is cast through @SERIALIZABLE @EDITOR_PROPERTY
    LinkRef<Castle>      castle;  // Castle the shots are fired at @SERIALIZABLE @EDITOR_PROPERTY
    LinkRef<AimArea>     aimArea; // Field of the HUD the presses are taken from @SERIALIZABLE @EDITOR_PROPERTY

    LinkRef<Actor> aimMarker;  // Shown at the aimed point while aiming @SERIALIZABLE @EDITOR_PROPERTY
    LinkRef<Actor> cameraRig;  // Its AnimationComponent plays the shake states @SERIALIZABLE @EDITOR_PROPERTY

    AssetRef<ActorAsset> trajectoryDot; // Prototype of a dot of the trajectory @SERIALIZABLE @EDITOR_PROPERTY
    int   trajectoryDots = 20;          // Dots of the trajectory @SERIALIZABLE @EDITOR_PROPERTY
    float trajectoryLength = 0.85f;     // Share of the flight the dots cover @SERIALIZABLE @EDITOR_PROPERTY

    String shotShake = String("shot");           // Shake state played on a shot @SERIALIZABLE @EDITOR_PROPERTY
    String explosionShake = String("explosion"); // Shake state played on an explosion @SERIALIZABLE @EDITOR_PROPERTY

    bool inputEnabled = true; // Aiming and firing react to the cursor @SERIALIZABLE @EDITOR_PROPERTY
    bool debugLog = false;    // Logs every shot @SERIALIZABLE @EDITOR_PROPERTY

public:
    // Returns the number of weapons @SCRIPTABLE
    int GetWeaponsCount();

    // Selects the weapon by its index and shows its model @SCRIPTABLE
    void SelectWeapon(int index);

    // Returns the index of the selected weapon @SCRIPTABLE
    int GetSelectedWeapon() const;

    // Returns the shots left for the weapon @SCRIPTABLE
    int GetAmmo(int index);

    // Returns the shots left for all weapons @SCRIPTABLE
    int GetTotalAmmo();

    // Returns the HUD name of the weapon @SCRIPTABLE
    String GetWeaponTitle(int index);

    // Gives every weapon its full ammo back @SCRIPTABLE
    void RefillAmmo();

    // Turns aiming and firing on and off @SCRIPTABLE
    void SetInputEnabled(bool enabled);

    // Removes the shots still in the air @SCRIPTABLE
    void ClearProjectiles();

    // Returns true while the player holds the aim @SCRIPTABLE
    bool IsAiming() const;

    // Returns the number of shots still in the air @SCRIPTABLE
    int GetFlyingProjectiles() const;

    // Returns the number of shots fired since the last refill @SCRIPTABLE
    int GetShotsFired() const;

    SERIALIZABLE(WeaponController);
    CLONEABLE_REF(WeaponController);

private:
    struct Shot
    {
        Ref<Projectile>   projectile;
        const ActorAsset* source = nullptr; // Prototype it was made from

        bool operator==(const Shot& other) const { return projectile == other.projectile; }
    };

private:
    Vector<Ref<Weapon>> mWeapons;
    Vector<Shot> mShots;  // Shots in the air
    Vector<Shot> mSpares; // Shots that have landed, switched off until the same weapon fires again
    Vector<Ref<Actor>>      mDots;

    int   mSelected = 0;
    int   mShotsFired = 0;
    float mReload = 0.0f;
    bool  mAiming = false;
    bool  mCollected = false;
    bool  mShown = false;

    Vec3F mMuzzle;
    Vec3F mVelocity;

private:
    void OnStart() override;
    void OnUpdate(float dt) override;

    void CollectWeapons();
    Ref<Weapon> GetWeapon(int index);

    bool GetCursorRay(Vec3F& origin, Vec3F& direction);
    bool FindTarget(Vec3F& target);
    Vec3F SolveVelocity(const Vec3F& from, const Vec3F& to, float speed, bool highArc, float& flightTime);

    void UpdateAim();
    void ShowTrajectory(float flightTime);
    void HideAim();
    void Fire();
    void UpdateProjectiles();
    void PlayShake(const String& state);

    REF_COUNTERABLE_IMPL(Component);
};
// --- META ---

CLASS_BASES_META(WeaponController)
{
    BASE_CLASS(Component);
}
END_META;
CLASS_FIELDS_META(WeaponController)
{
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().NAME(camera);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().NAME(castle);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().NAME(aimArea);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().NAME(aimMarker);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().NAME(cameraRig);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().NAME(trajectoryDot);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(20).NAME(trajectoryDots);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.85f).NAME(trajectoryLength);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(String("shot")).NAME(shotShake);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(String("explosion")).NAME(explosionShake);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(true).NAME(inputEnabled);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(false).NAME(debugLog);
    FIELD().PRIVATE().NAME(mWeapons);
    FIELD().PRIVATE().NAME(mShots);
    FIELD().PRIVATE().NAME(mSpares);
    FIELD().PRIVATE().NAME(mDots);
    FIELD().PRIVATE().DEFAULT_VALUE(0).NAME(mSelected);
    FIELD().PRIVATE().DEFAULT_VALUE(0).NAME(mShotsFired);
    FIELD().PRIVATE().DEFAULT_VALUE(0.0f).NAME(mReload);
    FIELD().PRIVATE().DEFAULT_VALUE(false).NAME(mAiming);
    FIELD().PRIVATE().DEFAULT_VALUE(false).NAME(mCollected);
    FIELD().PRIVATE().DEFAULT_VALUE(false).NAME(mShown);
    FIELD().PRIVATE().NAME(mMuzzle);
    FIELD().PRIVATE().NAME(mVelocity);
}
END_META;
CLASS_METHODS_META(WeaponController)
{

    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(int, GetWeaponsCount);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(void, SelectWeapon, int);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(int, GetSelectedWeapon);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(int, GetAmmo, int);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(int, GetTotalAmmo);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(String, GetWeaponTitle, int);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(void, RefillAmmo);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(void, SetInputEnabled, bool);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(void, ClearProjectiles);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(bool, IsAiming);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(int, GetFlyingProjectiles);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(int, GetShotsFired);
    FUNCTION().PRIVATE().SIGNATURE(void, OnStart);
    FUNCTION().PRIVATE().SIGNATURE(void, OnUpdate, float);
    FUNCTION().PRIVATE().SIGNATURE(void, CollectWeapons);
    FUNCTION().PRIVATE().SIGNATURE(Ref<Weapon>, GetWeapon, int);
    FUNCTION().PRIVATE().SIGNATURE(bool, GetCursorRay, Vec3F&, Vec3F&);
    FUNCTION().PRIVATE().SIGNATURE(bool, FindTarget, Vec3F&);
    FUNCTION().PRIVATE().SIGNATURE(Vec3F, SolveVelocity, const Vec3F&, const Vec3F&, float, bool, float&);
    FUNCTION().PRIVATE().SIGNATURE(void, UpdateAim);
    FUNCTION().PRIVATE().SIGNATURE(void, ShowTrajectory, float);
    FUNCTION().PRIVATE().SIGNATURE(void, HideAim);
    FUNCTION().PRIVATE().SIGNATURE(void, Fire);
    FUNCTION().PRIVATE().SIGNATURE(void, UpdateProjectiles);
    FUNCTION().PRIVATE().SIGNATURE(void, PlayShake, const String&);
}
END_META;
// --- END META ---
