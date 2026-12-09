#pragma once

#include "o2/Assets/Types/ActorAsset.h"
#include "o2/Scene/ActorLinkRef.h"
#include "o2/Scene/CameraActor.h"
#include "o2/Scene/Component.h"
#include "o2/Scene/ComponentLinkRef.h"

#include "Castle/Castle.h"
#include "Weapons/AimArea.h"
#include "Weapons/Corrosion.h"
#include "Weapons/Projectile.h"
#include "Weapons/TrajectoryLine.h"
#include "Weapons/Weapon.h"

using namespace o2;

// The player's battery. Its weapons are the Weapon components on the children of its actor, in the
// order of the HUD buttons; one is selected and shown. Pressing on the field aims the selected weapon
// at the point under the cursor - the model turns, a dashed line shows the flight and the lighting lays
// the aim mark over the place it comes down to - and releasing fires; a held weapon fires while the finger
// is down. Presses on UI widgets are left to the UI. A shot that asks for it takes the camera along; a grappling
// hook on its rope is let go by a tap on any weapon. The battery stands on the ground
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
    float markMinRadius = 30.0f;    // The mark shows where the shot may land, but never smaller than this @SERIALIZABLE @EDITOR_PROPERTY
    float shadowFocus = 450.0f;     // Half of the box around the battery the shadows are kept sharp in @SERIALIZABLE @EDITOR_PROPERTY

    String shotShake = String("shot");           // Shake state played on a shot @SERIALIZABLE @EDITOR_PROPERTY
    String explosionShake = String("explosion"); // Shake state played on an explosion @SERIALIZABLE @EDITOR_PROPERTY

    bool inputEnabled = true; // Aiming and firing react to the cursor @SERIALIZABLE @EDITOR_PROPERTY
    bool  demoAim = false;    // Holds the aim at demoCursor without a press: for checking the aim visuals @SERIALIZABLE @EDITOR_PROPERTY
    Vec2F demoCursor;         // Point of the screen the demo aim holds, -1..1 @SERIALIZABLE @EDITOR_PROPERTY
    float aimLift = 0.2f;      // The aim stands this far above the finger, share of the half height of the view @SERIALIZABLE @EDITOR_PROPERTY
    bool  holdControl = false; // A controlled shot acts as if the finger were held down: for checking the controls @SERIALIZABLE @EDITOR_PROPERTY @SCRIPTABLE
    bool debugLog = false;    // Logs every shot @SERIALIZABLE @EDITOR_PROPERTY

    float footprint = 90.0f;  // The ground is felt this far around the battery: it stands on the highest point @SERIALIZABLE @EDITOR_PROPERTY

    float chaseBack = 460.0f;  // How far behind a followed shot the camera flies @SERIALIZABLE @EDITOR_PROPERTY
    float chaseUp = 170.0f;    // ... and how high over it @SERIALIZABLE @EDITOR_PROPERTY
    float chaseAhead = 900.0f; // The camera looks at the point this far ahead of the shot @SERIALIZABLE @EDITOR_PROPERTY
    float chaseLag = 0.16f;    // Real seconds the springs of the camera smooth its way over @SERIALIZABLE @EDITOR_PROPERTY
    float chaseBlend = 0.6f;   // Real seconds the camera takes to fly to the shot and back @SERIALIZABLE @EDITOR_PROPERTY
    float chaseHold = 1.1f;    // Real seconds the camera stays looking at the place the shot ended @SERIALIZABLE @EDITOR_PROPERTY
    float watchBack = 1300.0f; // ... backing off this far from it along the course @SERIALIZABLE @EDITOR_PROPERTY
    float watchUp = 420.0f;    // ... and rising this high @SERIALIZABLE @EDITOR_PROPERTY

    float blastSlowMotion = 0.4f; // Speed of the game right after a shot with a shock wave @SERIALIZABLE @EDITOR_PROPERTY
    float blastSlowTime = 1.2f;   // Real seconds of it @SERIALIZABLE @EDITOR_PROPERTY

public:
    // Returns the number of weapons @SCRIPTABLE
    int GetWeaponsCount();

    // Selects the weapon by its index and shows its model @SCRIPTABLE
    void SelectWeapon(int index);

    // Returns the index of the selected weapon @SCRIPTABLE
    int GetSelectedWeapon() const;

    // Sets the upgrade level of the weapon, 0..4 @SCRIPTABLE
    void SetWeaponUpgrade(int index, int level);

    // Sets how far from the aimed point a shot of the weapon may land, world units @SCRIPTABLE
    void SetWeaponAimError(int index, float error);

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

    // Returns what a press does now: "pull" for a harpoon on its rope, "split" for a
    // cluster shot, or an empty string when a press aims @SCRIPTABLE
    String GetControlHint() const;

    // Lets go of what the grappling hooks hold and cuts the ropes of the flying ones @SCRIPTABLE
    void ReleaseHook();

    // Returns true while a grappling hook has its rope: flying out or holding @SCRIPTABLE
    bool IsHookActive() const;

    // Returns the number of teeth of the grappling hooks biting into the castle @SCRIPTABLE
    int GetHookTeeth() const;

    // Returns true while the camera flies after a shot or comes back from it @SCRIPTABLE
    bool IsFollowingShot() const;

    // Returns the number of castle pieces the acid eats now @SCRIPTABLE
    int GetCorrodingPieces() const;

    // Returns true during the burst of a held weapon @SCRIPTABLE
    bool IsBursting() const;

    // Returns true when a release would fire: aiming is on, no shot in the air takes the presses, the weapon in hands
    // is reloaded and has shots @SCRIPTABLE
    bool CanFire();

    // Returns true when the battery cannot fire whatever the reload: aiming is off, a shot in the air takes the presses
    // or the weapon in hands has no shots @SCRIPTABLE
    bool IsFireBlocked();

    // Returns the share of the reload of the weapon in hands still to go, 1..0; 0 when it is ready @SCRIPTABLE
    float GetReloadShare();

    SERIALIZABLE(WeaponController);
    CLONEABLE_REF(WeaponController);

private:
    struct Shot
    {
        Ref<Projectile>   projectile;
        const ActorAsset* source = nullptr; // Prototype it was made from

        bool operator==(const Shot& other) const { return projectile == other.projectile; }
    };

    struct Wave
    {
        Vec3F center;
        float radius = 0.0f;
        float impulse = 0.0f;
        float time = 0.0f;
        float age = 0.0f;
        float pulse = 0.0f;
        float cloudDelay = 0.0f;
        float cloudHeight = 0.0f;
        bool  cloudShown = false;

        AssetRef<ActorAsset> cloud;

        bool operator==(const Wave& other) const { return false; }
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

    bool  mBursting = false;
    float mBurstTime = 0.0f;
    Vec3F mBurstMiss;               // Where the stream of a burst goes off the aim
    float mStreamCarry = 0.0f;
    float mStreamShake = 0.0f;
    float mBurstSound = 0.0f; // Seconds till the roar of a stream sounds again

    Corrosion    mCorrosion;
    Vector<Wave> mWaves;
    float        mBlastSlow = 0.0f;

    Vec2F mGroundAt = Vec2F(1e9f, 1e9f);

    WeakRef<Projectile> mChased;     // The shot the camera follows
    float mChaseWeight = 0.0f;       // 0 the camera is in its place, 1 behind the shot
    float mChaseHoldLeft = 0.0f;
    bool  mChasing = false;
    bool  mCameraMoved = false;
    Vec3F mChaseEye;
    Vec3F mChaseLook;
    Vec3F mChaseEyeSpeed;            // Of the springs the camera follows on
    Vec3F mChaseLookSpeed;
    Vec3F mChaseCourse;
    Vec3F mRestPosition;             // The camera's own pose in its parent
    Quat  mRestRotation;

private:
    void OnStart() override;
    void OnUpdate(float dt) override;

    void CollectWeapons();
    Ref<Weapon> GetWeapon(int index);

    bool GetCursorRay(Vec3F& origin, Vec3F& direction, bool lifted = true);
    Vec2F GetCursor(bool lifted = true) const;
    bool FindTarget(Vec3F& target, bool lifted = true);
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

    WeaponAim MakeAim() const;
    WeaponAim MakeMissedAim(const Ref<Weapon>& weapon, const Vec3F& miss);
    Vec3F PickMiss(const Ref<Weapon>& weapon) const;
    Vec3F VelocityTo(const Ref<Weapon>& weapon, const Vec3F& target);
    void StartBurst();
    void UpdateBurst(float dt);
    void EndBurst();
    void LaunchVolley(const Ref<Weapon>& weapon, int count, const Vec3F& aimVelocity);
    void PlayFireSound(const Ref<Weapon>& weapon);
    void UpdateGround();
    void UpdateWaves(float dt);
    void UpdateChase();
    Ref<Projectile> GetFollowed() const;
    void RestoreCamera();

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
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(30.0f).NAME(markMinRadius);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(450.0f).NAME(shadowFocus);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(String("shot")).NAME(shotShake);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(String("explosion")).NAME(explosionShake);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(true).NAME(inputEnabled);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(false).NAME(demoAim);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().NAME(demoCursor);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.2f).NAME(aimLift);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SCRIPTABLE_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(false).NAME(holdControl);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(false).NAME(debugLog);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(90.0f).NAME(footprint);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(460.0f).NAME(chaseBack);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(170.0f).NAME(chaseUp);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(900.0f).NAME(chaseAhead);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.16f).NAME(chaseLag);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.6f).NAME(chaseBlend);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(1.1f).NAME(chaseHold);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(1300.0f).NAME(watchBack);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(420.0f).NAME(watchUp);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.4f).NAME(blastSlowMotion);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(1.2f).NAME(blastSlowTime);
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
    FIELD().PRIVATE().DEFAULT_VALUE(false).NAME(mBursting);
    FIELD().PRIVATE().DEFAULT_VALUE(0.0f).NAME(mBurstTime);
    FIELD().PRIVATE().NAME(mBurstMiss);
    FIELD().PRIVATE().DEFAULT_VALUE(0.0f).NAME(mStreamCarry);
    FIELD().PRIVATE().DEFAULT_VALUE(0.0f).NAME(mStreamShake);
    FIELD().PRIVATE().DEFAULT_VALUE(0.0f).NAME(mBurstSound);
    FIELD().PRIVATE().NAME(mCorrosion);
    FIELD().PRIVATE().NAME(mWaves);
    FIELD().PRIVATE().DEFAULT_VALUE(0.0f).NAME(mBlastSlow);
    FIELD().PRIVATE().DEFAULT_VALUE(Vec2F(1e9f, 1e9f)).NAME(mGroundAt);
    FIELD().PRIVATE().NAME(mChased);
    FIELD().PRIVATE().DEFAULT_VALUE(0.0f).NAME(mChaseWeight);
    FIELD().PRIVATE().DEFAULT_VALUE(0.0f).NAME(mChaseHoldLeft);
    FIELD().PRIVATE().DEFAULT_VALUE(false).NAME(mChasing);
    FIELD().PRIVATE().DEFAULT_VALUE(false).NAME(mCameraMoved);
    FIELD().PRIVATE().NAME(mChaseEye);
    FIELD().PRIVATE().NAME(mChaseLook);
    FIELD().PRIVATE().NAME(mChaseEyeSpeed);
    FIELD().PRIVATE().NAME(mChaseLookSpeed);
    FIELD().PRIVATE().NAME(mChaseCourse);
    FIELD().PRIVATE().NAME(mRestPosition);
    FIELD().PRIVATE().NAME(mRestRotation);
}
END_META;
CLASS_METHODS_META(WeaponController)
{

    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(int, GetWeaponsCount);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(void, SelectWeapon, int);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(int, GetSelectedWeapon);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(void, SetWeaponUpgrade, int, int);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(void, SetWeaponAimError, int, float);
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
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(void, ReleaseHook);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(bool, IsHookActive);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(int, GetHookTeeth);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(bool, IsFollowingShot);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(int, GetCorrodingPieces);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(bool, IsBursting);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(bool, CanFire);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(bool, IsFireBlocked);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(float, GetReloadShare);
    FUNCTION().PRIVATE().SIGNATURE(void, OnStart);
    FUNCTION().PRIVATE().SIGNATURE(void, OnUpdate, float);
    FUNCTION().PRIVATE().SIGNATURE(void, CollectWeapons);
    FUNCTION().PRIVATE().SIGNATURE(Ref<Weapon>, GetWeapon, int);
    FUNCTION().PRIVATE().SIGNATURE(bool, GetCursorRay, Vec3F&, Vec3F&, bool);
    FUNCTION().PRIVATE().SIGNATURE(Vec2F, GetCursor, bool);
    FUNCTION().PRIVATE().SIGNATURE(bool, FindTarget, Vec3F&, bool);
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
    FUNCTION().PRIVATE().SIGNATURE(WeaponAim, MakeAim);
    FUNCTION().PRIVATE().SIGNATURE(WeaponAim, MakeMissedAim, const Ref<Weapon>&, const Vec3F&);
    FUNCTION().PRIVATE().SIGNATURE(Vec3F, PickMiss, const Ref<Weapon>&);
    FUNCTION().PRIVATE().SIGNATURE(Vec3F, VelocityTo, const Ref<Weapon>&, const Vec3F&);
    FUNCTION().PRIVATE().SIGNATURE(void, StartBurst);
    FUNCTION().PRIVATE().SIGNATURE(void, UpdateBurst, float);
    FUNCTION().PRIVATE().SIGNATURE(void, EndBurst);
    FUNCTION().PRIVATE().SIGNATURE(void, LaunchVolley, const Ref<Weapon>&, int, const Vec3F&);
    FUNCTION().PRIVATE().SIGNATURE(void, PlayFireSound, const Ref<Weapon>&);
    FUNCTION().PRIVATE().SIGNATURE(void, UpdateGround);
    FUNCTION().PRIVATE().SIGNATURE(void, UpdateWaves, float);
    FUNCTION().PRIVATE().SIGNATURE(void, UpdateChase);
    FUNCTION().PRIVATE().SIGNATURE(Ref<Projectile>, GetFollowed);
    FUNCTION().PRIVATE().SIGNATURE(void, RestoreCamera);
}
END_META;
// --- END META ---
