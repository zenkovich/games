#pragma once

#include "o2/Assets/Types/ActorAsset.h"
#include "o2/Scene/ActorLinkRef.h"
#include "o2/Scene/CameraActor.h"
#include "o2/Scene/Component.h"
#include "o2/Scene/ComponentLinkRef.h"

#include "Castle/Castle.h"
#include "Weapons/AimArea.h"
#include "Weapons/Projectile.h"
#include "Weapons/TrajectoryLine.h"
#include "Weapons/Weapon.h"

using namespace o2;

// The player's battery. Its weapons are the Weapon components on the children of its actor, in the
// order of the HUD buttons; one is selected and shown. Pressing on the field aims the selected weapon
// at the point under the cursor - the model turns, a dashed line shows the flight and the lighting lays
// the aim mark over the place it comes down to - and releasing fires. Presses on UI widgets are left to the UI
class WeaponController: public Component
{
public:
    LinkRef<CameraActor> camera;  // Camera the aim ray is cast through @SERIALIZABLE @EDITOR_PROPERTY
    LinkRef<Castle>      castle;  // Castle the shots are fired at @SERIALIZABLE @EDITOR_PROPERTY
    LinkRef<AimArea>     aimArea; // Field of the HUD the presses are taken from @SERIALIZABLE @EDITOR_PROPERTY

    LinkRef<Actor>          cameraRig;  // Its AnimationComponent plays the shake states @SERIALIZABLE @EDITOR_PROPERTY
    LinkRef<TrajectoryLine> trajectory; // Shows the flight of the aimed shot @SERIALIZABLE @EDITOR_PROPERTY
    LinkRef<TrajectoryLine> rope;       // Shows the rope of a harpoon @SERIALIZABLE @EDITOR_PROPERTY
    float ropeSag = 90.0f;              // How low a slack rope hangs, world units @SERIALIZABLE @EDITOR_PROPERTY
    int   ropePoints = 16;              // Points the rope is drawn through @SERIALIZABLE @EDITOR_PROPERTY

    int   trajectoryPoints = 32;    // Points the flight is drawn through @SERIALIZABLE @EDITOR_PROPERTY
    float trajectoryLength = 0.92f; // Share of the flight the line covers @SERIALIZABLE @EDITOR_PROPERTY
    float markDepth = 160.0f;       // How deep along the shot the aim mark is laid on the scene @SERIALIZABLE @EDITOR_PROPERTY
    float shadowFocus = 450.0f;     // Half of the box around the battery the shadows are kept sharp in @SERIALIZABLE @EDITOR_PROPERTY

    String shotShake = String("shot");           // Shake state played on a shot @SERIALIZABLE @EDITOR_PROPERTY
    String explosionShake = String("explosion"); // Shake state played on an explosion @SERIALIZABLE @EDITOR_PROPERTY

    bool inputEnabled = true; // Aiming and firing react to the cursor @SERIALIZABLE @EDITOR_PROPERTY
    bool  demoAim = false;    // Holds the aim at demoCursor without a press: for checking the aim visuals @SERIALIZABLE @EDITOR_PROPERTY
    Vec2F demoCursor;         // Point of the screen the demo aim holds, -1..1 @SERIALIZABLE @EDITOR_PROPERTY
    float aimLift = 0.12f;     // The aim stands this far above the finger, share of the half height of the view @SERIALIZABLE @EDITOR_PROPERTY
    bool  holdControl = false; // A controlled shot acts as if the finger were held down: for checking the controls @SERIALIZABLE @EDITOR_PROPERTY @SCRIPTABLE
    bool debugLog = false;    // Logs every shot @SERIALIZABLE @EDITOR_PROPERTY

public:
    // Returns the number of weapons @SCRIPTABLE
    int GetWeaponsCount();

    // Selects the weapon by its index and shows its model @SCRIPTABLE
    void SelectWeapon(int index);

    // Returns the index of the selected weapon @SCRIPTABLE
    int GetSelectedWeapon() const;

    // Sets the upgrade level of the weapon, 0..4 @SCRIPTABLE
    void SetWeaponUpgrade(int index, int level);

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

    // Makes the weapon available in this level or not; an unavailable one is never selected @SCRIPTABLE
    void SetWeaponAvailable(int index, bool available);

    // Returns true when the weapon may be used in this level @SCRIPTABLE
    bool IsWeaponAvailable(int index);

    // Sets the shots left for the weapon @SCRIPTABLE
    void SetWeaponAmmo(int index, int ammo);

    // Shots are not spent while true @SCRIPTABLE
    void SetEndlessAmmo(bool endless);

    // Returns true when shots are not spent @SCRIPTABLE
    bool IsEndlessAmmo() const;

    // Returns the number of charges stuck and waiting for the detonation @SCRIPTABLE
    int GetArmedCharges() const;

    // Sets off all the charges stuck @SCRIPTABLE
    void DetonateCharges();

    // Returns what a press does now: "pull" for a harpoon on its rope, "steer" for a guided shot, "split" for a
    // cluster shot, or an empty string when a press aims @SCRIPTABLE
    String GetControlHint() const;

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
    Vector<Vec3F> mPath;

    Vector<int> mAvailable;
    bool  mEndless = false;
    int   mSelected = 0;
    int   mShotsFired = 0;
    float mReload = 0.0f;
    bool  mAiming = false;
    bool  mCollected = false;
    bool  mShown = false;

    Vec3F mMuzzle;
    Vec3F mVelocity;
    Vec3F mTarget;

private:
    void OnStart() override;
    void OnUpdate(float dt) override;

    void CollectWeapons();
    Ref<Weapon> GetWeapon(int index);

    bool GetCursorRay(Vec3F& origin, Vec3F& direction);
    Vec2F GetCursor() const;
    bool FindTarget(Vec3F& target);
    Vec3F SolveVelocity(const Vec3F& from, const Vec3F& to, float speed, bool highArc, float& flightTime);

    void UpdateAim();
    void ShowTrajectory(float flightTime, float markRadius, bool straight);
    Vec3F SolveStraight(const Vec3F& from, const Vec3F& to, float speed, float& flightTime);
    void HideAim();
    void Fire();
    Ref<Projectile> LaunchShot(const ActorAsset* source, const Vec3F& position, const Quat& heading, const Vec3F& velocity);
    void SplitCluster(const Ref<Projectile>& shot);
    Ref<Projectile> GetControlled() const;
    bool UpdateControl();
    void ShowRope();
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
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().NAME(cameraRig);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().NAME(trajectory);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().NAME(rope);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(90.0f).NAME(ropeSag);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(16).NAME(ropePoints);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(32).NAME(trajectoryPoints);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.92f).NAME(trajectoryLength);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(160.0f).NAME(markDepth);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(450.0f).NAME(shadowFocus);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(String("shot")).NAME(shotShake);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(String("explosion")).NAME(explosionShake);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(true).NAME(inputEnabled);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(false).NAME(demoAim);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().NAME(demoCursor);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.12f).NAME(aimLift);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SCRIPTABLE_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(false).NAME(holdControl);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(false).NAME(debugLog);
    FIELD().PRIVATE().NAME(mWeapons);
    FIELD().PRIVATE().NAME(mShots);
    FIELD().PRIVATE().NAME(mSpares);
    FIELD().PRIVATE().NAME(mPath);
    FIELD().PRIVATE().NAME(mAvailable);
    FIELD().PRIVATE().DEFAULT_VALUE(false).NAME(mEndless);
    FIELD().PRIVATE().DEFAULT_VALUE(0).NAME(mSelected);
    FIELD().PRIVATE().DEFAULT_VALUE(0).NAME(mShotsFired);
    FIELD().PRIVATE().DEFAULT_VALUE(0.0f).NAME(mReload);
    FIELD().PRIVATE().DEFAULT_VALUE(false).NAME(mAiming);
    FIELD().PRIVATE().DEFAULT_VALUE(false).NAME(mCollected);
    FIELD().PRIVATE().DEFAULT_VALUE(false).NAME(mShown);
    FIELD().PRIVATE().NAME(mMuzzle);
    FIELD().PRIVATE().NAME(mVelocity);
    FIELD().PRIVATE().NAME(mTarget);
}
END_META;
CLASS_METHODS_META(WeaponController)
{

    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(int, GetWeaponsCount);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(void, SelectWeapon, int);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(int, GetSelectedWeapon);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(void, SetWeaponUpgrade, int, int);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(int, GetAmmo, int);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(int, GetTotalAmmo);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(String, GetWeaponTitle, int);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(void, RefillAmmo);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(void, SetInputEnabled, bool);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(void, ClearProjectiles);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(bool, IsAiming);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(int, GetFlyingProjectiles);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(int, GetShotsFired);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(void, SetWeaponAvailable, int, bool);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(bool, IsWeaponAvailable, int);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(void, SetWeaponAmmo, int, int);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(void, SetEndlessAmmo, bool);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(bool, IsEndlessAmmo);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(int, GetArmedCharges);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(void, DetonateCharges);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(String, GetControlHint);
    FUNCTION().PRIVATE().SIGNATURE(void, OnStart);
    FUNCTION().PRIVATE().SIGNATURE(void, OnUpdate, float);
    FUNCTION().PRIVATE().SIGNATURE(void, CollectWeapons);
    FUNCTION().PRIVATE().SIGNATURE(Ref<Weapon>, GetWeapon, int);
    FUNCTION().PRIVATE().SIGNATURE(bool, GetCursorRay, Vec3F&, Vec3F&);
    FUNCTION().PRIVATE().SIGNATURE(Vec2F, GetCursor);
    FUNCTION().PRIVATE().SIGNATURE(bool, FindTarget, Vec3F&);
    FUNCTION().PRIVATE().SIGNATURE(Vec3F, SolveVelocity, const Vec3F&, const Vec3F&, float, bool, float&);
    FUNCTION().PRIVATE().SIGNATURE(void, UpdateAim);
    FUNCTION().PRIVATE().SIGNATURE(void, ShowTrajectory, float, float, bool);
    FUNCTION().PRIVATE().SIGNATURE(Vec3F, SolveStraight, const Vec3F&, const Vec3F&, float, float&);
    FUNCTION().PRIVATE().SIGNATURE(void, HideAim);
    FUNCTION().PRIVATE().SIGNATURE(void, Fire);
    FUNCTION().PRIVATE().SIGNATURE(Ref<Projectile>, LaunchShot, const ActorAsset*, const Vec3F&, const Quat&, const Vec3F&);
    FUNCTION().PRIVATE().SIGNATURE(void, SplitCluster, const Ref<Projectile>&);
    FUNCTION().PRIVATE().SIGNATURE(Ref<Projectile>, GetControlled);
    FUNCTION().PRIVATE().SIGNATURE(bool, UpdateControl);
    FUNCTION().PRIVATE().SIGNATURE(void, ShowRope);
    FUNCTION().PRIVATE().SIGNATURE(void, UpdateProjectiles);
    FUNCTION().PRIVATE().SIGNATURE(void, PlayShake, const String&);
}
END_META;
// --- END META ---
