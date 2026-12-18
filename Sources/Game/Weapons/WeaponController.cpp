#include "o2/stdafx.h"
#include "WeaponController.h"

#include "Camera/SlowMotion.h"
#include "Debug/PerfMeter.h"
#include "Effects/SoundBank.h"
#include "Physics/PhysicsUtils.h"
#include "Render/SceneLighting.h"
#include "Weapons/WeaponMath.h"

#include <cmath>

void WeaponController::OnStart()
{
    // A clone of a running controller starts from scratch: what it holds belongs to the original
    mWeapons.Clear();
    mShots.Clear();
    mSpares.Clear();
    mPath.Clear();
    mCollected = false;
    mShown = false;
    mAiming = false;
}

void WeaponController::OnUpdate(float dt)
{
    PerfMeter::Scope perfScope("weapons");
    SoundBank::SetListener(mMuzzle);
    // Not in OnStart: showing and hiding actors while the scene starts its entities is not safe
    if (!mShown)
    {
        mShown = true;
        SelectWeapon(mSelected);
        HideAim();
    }

    SlowMotion::Update();

    mReload = Math::Max(0.0f, mReload - dt);
    UpdateGround();
    UpdateProjectiles();
    UpdateWaves(dt);
    mCorrosion.Update(dt);
    UpdateChase();

    Vec3F eye = GetActor()->transform->GetWorldPosition() + Vec3F(0.0f, -1000.0f, 400.0f);
    if (auto cameraActor = camera.Get())
        eye = cameraActor->transform->GetWorldPosition();

    if (auto weapon = GetWeapon(mSelected))
    {
        weapon->UpdateWeapon(dt, eye);
        if (mReload <= 0.0f && !mBursting && (weapon->GetAmmoLeft() > 0 || mEndless) && !IsHookActive())
            weapon->ShowLoaded(true);
    }

    Vec3F base = GetActor()->transform->GetWorldPosition();
    Vec3F around(shadowFocus, shadowFocus, 0.0f);
    SceneLighting::SetFocusPart(SceneLighting::batteryPart, base - around,
                                base + around + Vec3F(0.0f, 0.0f, shadowFocus));

    // The turning barrel and the shots in the air move their shadows
    if (mAiming || demoAim || !mShots.IsEmpty() || mBursting)
        SceneLighting::MarkShadowsDirty();

    auto area = aimArea.Get();
    if (!area)
        return;

    bool pressed = area->TakePress();
    bool released = area->TakeRelease();

    if (!inputEnabled)
    {
        if (mAiming)
        {
            mAiming = false;
            EndBurst();
            HideAim();
        }

        return;
    }

    // A shot in the air that obeys the finger takes the presses instead of the aiming
    if (UpdateControl())
    {
        if (mAiming)
        {
            mAiming = false;
            EndBurst();
            HideAim();
        }

        return;
    }

    if (pressed)
        mAiming = true;

    if (demoAim && !mAiming)
    {
        UpdateAim();
        return;
    }

    if (!mAiming)
        return;

    UpdateAim();

    auto weapon = GetWeapon(mSelected);
    bool held = weapon && weapon->held;
    if (held)
    {
        if (pressed)
            StartBurst();

        if (mBursting)
        {
            UpdateBurst(dt);

            // The stream shows the way itself; the mark stays
            if (auto line = trajectory.Get())
                line->Hide();
        }
    }

    // A press broken by the events system ends the aim without a shot
    if (released || !area->IsDown())
    {
        if (released && !held)
            Fire();

        EndBurst();
        mAiming = false;
        HideAim();
    }
}

void WeaponController::CollectWeapons()
{
    if (mCollected)
        return;

    mCollected = true;

    for (auto& child : GetActor()->GetChildren())
    {
        if (auto weapon = child->GetComponent<Weapon>())
            mWeapons.Add(weapon);
    }
}

Ref<Weapon> WeaponController::GetWeapon(int index)
{
    CollectWeapons();
    return index >= 0 && index < mWeapons.Count() ? mWeapons[index] : Ref<Weapon>();
}

int WeaponController::GetWeaponsCount()
{
    CollectWeapons();
    return mWeapons.Count();
}

void WeaponController::SelectWeapon(int index)
{
    CollectWeapons();
    if (mWeapons.IsEmpty())
        return;

    while (mAvailable.Count() < mWeapons.Count())
        mAvailable.Add(1);

    index = Math::Clamp(index, 0, mWeapons.Count() - 1);
    if (!mAvailable[index])
    {
        for (int i = 0; i < mWeapons.Count(); i++)
        {
            if (mAvailable[i])
            {
                index = i;
                break;
            }
        }
    }

    if (index != mSelected)
        EndBurst();

    mSelected = index;

    for (int i = 0; i < mWeapons.Count(); i++)
        mWeapons[i]->GetActor()->SetEnabled(i == mSelected);
}

int WeaponController::GetSelectedWeapon() const
{
    return mSelected;
}

void WeaponController::SetWeaponUpgrade(int index, int level)
{
    if (auto weapon = GetWeapon(index))
        weapon->upgrade = Math::Clamp(level, 0, 4);
}

void WeaponController::SetWeaponAimError(int index, float error)
{
    if (auto weapon = GetWeapon(index))
        weapon->aimError = Math::Max(error, 0.0f);
}

int WeaponController::GetAmmo(int index)
{
    auto weapon = GetWeapon(index);
    return weapon ? weapon->GetAmmoLeft() : 0;
}

int WeaponController::GetTotalAmmo()
{
    CollectWeapons();

    int total = 0;
    for (auto& weapon : mWeapons)
        total += weapon->GetAmmoLeft();

    return total;
}

String WeaponController::GetWeaponTitle(int index)
{
    auto weapon = GetWeapon(index);
    return weapon ? weapon->GetTitle() : String();
}

void WeaponController::RefillAmmo()
{
    CollectWeapons();

    for (auto& weapon : mWeapons)
        weapon->Refill();

    mShotsFired = 0;
    mReload = 0.0f;
}

void WeaponController::SetInputEnabled(bool enabled)
{
    inputEnabled = enabled;
}

void WeaponController::ClearProjectiles()
{
    for (auto& shot : mShots)
    {
        if (!shot.projectile->IsDead())
            shot.projectile->Remove();

        mSpares.Add(shot);
    }

    mShots.Clear();
    mWaves.Clear();
    mCorrosion.Clear();
    EndBurst();

    mBlastSlow = 0.0f;
    SlowMotion::Set("blast", 1.0f);
    mChased = nullptr;
    mChasing = false;
    mChaseWeight = 0.0f;
    RestoreCamera();
}

bool WeaponController::IsAiming() const
{
    return mAiming;
}

int WeaponController::GetFlyingProjectiles() const
{
    return mShots.Count();
}

int WeaponController::GetShotsFired() const
{
    return mShotsFired;
}

void WeaponController::SetWeaponAvailable(int index, bool available)
{
    CollectWeapons();
    while (mAvailable.Count() < mWeapons.Count())
        mAvailable.Add(1);

    if (index >= 0 && index < mAvailable.Count())
        mAvailable[index] = available ? 1 : 0;
}

bool WeaponController::IsWeaponAvailable(int index)
{
    CollectWeapons();
    return index >= 0 && index < mWeapons.Count() && (index >= mAvailable.Count() || mAvailable[index]);
}

void WeaponController::SetWeaponAmmo(int index, int ammo)
{
    if (auto weapon = GetWeapon(index))
        weapon->SetAmmoLeft(ammo);
}

void WeaponController::SetEndlessAmmo(bool endless)
{
    mEndless = endless;
}

bool WeaponController::IsEndlessAmmo() const
{
    return mEndless;
}

int WeaponController::GetArmedCharges() const
{
    int count = 0;
    for (auto& shot : mShots)
        count += shot.projectile->IsArmed() ? 1 : 0;

    return count;
}

void WeaponController::DetonateCharges()
{
    for (auto& shot : mShots)
    {
        if (shot.projectile->IsArmed())
            shot.projectile->Detonate();
    }

    PlayShake(explosionShake);
}

String WeaponController::GetControlHint() const
{
    auto shot = GetControlled();
    if (!shot)
        return String();

    if (shot->harpoon)
        return String("pull");

    return String("split");
}

void WeaponController::ReleaseHook()
{
    for (auto& shot : mShots)
    {
        if (shot.projectile->HasRope())
            shot.projectile->Release();
    }

    ShowRope();
}

bool WeaponController::IsHookActive() const
{
    for (auto& shot : mShots)
    {
        if (shot.projectile->HasRope())
            return true;
    }

    return false;
}

int WeaponController::GetHookTeeth() const
{
    int count = 0;
    for (auto& shot : mShots)
        count += shot.projectile->GetBitingTeeth();

    return count;
}

bool WeaponController::IsFollowingShot() const
{
    return mChaseWeight > 0.0f || mChasing;
}

int WeaponController::GetCorrodingPieces() const
{
    return mCorrosion.GetCount();
}

bool WeaponController::IsBursting() const
{
    return mBursting;
}

bool WeaponController::CanFire()
{
    return mReload <= 0.0f && !IsFireBlocked();
}

bool WeaponController::IsFireBlocked()
{
    auto weapon = GetWeapon(mSelected);
    if (!inputEnabled || !weapon || GetControlled())
        return true;

    return !mEndless && weapon->GetAmmoLeft() <= 0;
}

float WeaponController::GetReloadShare()
{
    auto weapon = GetWeapon(mSelected);
    if (!weapon || mReload <= 0.0f)
        return 0.0f;

    return Math::Clamp01(mReload/Math::Max(weapon->reloadTime, 0.01f));
}

Ref<Projectile> WeaponController::GetControlled() const
{
    for (int i = mShots.Count() - 1; i >= 0; i--)
    {
        if (mShots[i].projectile->IsControllable())
            return mShots[i].projectile;
    }

    return nullptr;
}

bool WeaponController::UpdateControl()
{
    auto area = aimArea.Get();
    auto shot = GetControlled();

    for (auto& other : mShots)
    {
        if (other.projectile != shot && other.projectile->IsHooked())
            other.projectile->SetPulling(false);
    }

    ShowRope();

    if (!shot || !area)
        return false;

    bool down = area->IsDown() || holdControl;

    if (shot->harpoon)
        shot->SetPulling(down);
    else if (down)
        shot->RequestSplit();

    SceneLighting::MarkShadowsDirty();
    return true;
}

void WeaponController::ShowRope()
{
    auto line = rope.Get();
    if (!line)
        return;

    Ref<Projectile> hooked;
    for (auto& shot : mShots)
    {
        if (shot.projectile->HasRope())
            hooked = shot.projectile;
    }

    if (!hooked)
    {
        if (line->IsShown())
            line->Hide();

        return;
    }

    Vec3F from = hooked->GetRopeAnchor();
    Vec3F to = hooked->GetRopeEnd();
    float sag = hooked->IsPulling() ? ropeSag*0.1f : ropeSag;
    int count = Math::Max(ropePoints, 2);

    Vector<Vec3F> points;
    for (int i = 0; i < count; i++)
    {
        float t = (float)i/(float)(count - 1);
        points.Add(from + (to - from)*t - Vec3F(0.0f, 0.0f, sag*4.0f*t*(1.0f - t)));
    }

    Vec3F eye = from + Vec3F(0.0f, -1000.0f, 400.0f);
    if (auto cameraActor = camera.Get())
        eye = cameraActor->transform->GetWorldPosition();

    line->Show(points, eye);
}

bool WeaponController::GetCursorRay(Vec3F& origin, Vec3F& direction, bool lifted)
{
    auto cameraActor = camera.Get();
    auto area = aimArea.Get();
    if (!cameraActor || !area)
        return false;

    // Both cameras fill the same view, so a HUD frame point is the same 3D point; the camera looks along -Z
    Vec2F cursor = GetCursor(lifted);
    float tangent = std::tan(cameraActor->GetFov()*0.5f);
    Vec3F local(cursor.x*tangent*area->GetAspect(), cursor.y*tangent, -1.0f);

    origin = cameraActor->transform->GetWorldPosition();
    direction = (cameraActor->transform->GetWorldRotation()*local).Normalized();

    return true;
}

Vec2F WeaponController::GetCursor(bool lifted) const
{
    if (demoAim && !mAiming)
        return demoCursor;

    auto area = aimArea.Get();
    return area ? area->GetCursor() + Vec2F(0.0f, lifted ? aimLift : 0.0f) : Vec2F();
}

bool WeaponController::FindTarget(Vec3F& target, bool lifted)
{
    Vec3F origin, direction;
    if (!GetCursorRay(origin, direction, lifted))
        return false;

    const float reach = 30000.0f;

    b3QueryFilter filter = b3DefaultQueryFilter();
    filter.maskBits = PhysicsLayers::All & ~(PhysicsLayers::Projectile | PhysicsLayers::Debris | PhysicsLayers::Wreck);

    b3RayResult result = b3World_CastRayClosest(o2Physics3D.GetWorldId(), PhysicsUtils::ToPhysics(origin),
                                                PhysicsUtils::VectorToPhysics(direction*reach), filter);
    Vec3F muzzle = GetActor()->transform->GetWorldPosition();
    if (auto weapon = GetWeapon(mSelected))
        muzzle = weapon->GetActor()->transform->GetWorldPosition();

    if (result.hit)
    {
        target = WeaponMath::KeepAhead(muzzle, PhysicsUtils::PointToWorld(result.point), aimAhead);
        return true;
    }

    // Nothing under the cursor: the aim rests on a backdrop behind the stage in play, past the battery at any stage
    float backY = muzzle.y;
    if (auto castleComponent = castle.Get())
        backY = castleComponent->GetStageBack(castleComponent->GetFocusStage()) + backdropGap;

    target = WeaponMath::BackdropPoint(origin, direction, muzzle, backY, aimAhead);
    return true;
}

Vec3F WeaponController::SolveVelocity(const Vec3F& from, const Vec3F& to, float speed, bool highArc, float& flightTime)
{
    float gravity = Math::Abs(o2Config.physics3D.gravity.z)*PhysicsUtils::Scale();

    // Without gravity there is no arc to solve: 0/0 would launch the shot with a NaN velocity
    if (gravity < 1e-3f)
        return SolveStraight(from, to, speed, flightTime);

    Vec3F delta = to - from;
    float distance = Math::Max(1.0f, std::sqrt(delta.x*delta.x + delta.y*delta.y));
    speed = Math::Max(speed, WeaponMath::ReachSpeed(distance, delta.z, gravity));
    float speedSqr = speed*speed;
    float discriminant = speedSqr*speedSqr - gravity*(gravity*distance*distance + 2.0f*delta.z*speedSqr);

    float angle = Math::PI()*0.25f;
    if (discriminant >= 0.0f)
    {
        float root = std::sqrt(discriminant);
        angle = std::atan((speedSqr + (highArc ? root : -root))/(gravity*distance));
    }

    Vec3F heading(delta.x/distance, delta.y/distance, 0.0f);
    float horizontal = std::cos(angle)*speed;

    flightTime = distance/Math::Max(1.0f, horizontal);
    return heading*horizontal + Vec3F(0.0f, 0.0f, std::sin(angle)*speed);
}

void WeaponController::UpdateAim()
{
    auto weapon = GetWeapon(mSelected);
    if (!weapon)
        return;

    Vec3F target;
    if (!FindTarget(target))
        return;

    // The muzzle moves with the barrel, so the aim is refined from where the barrel has turned to
    float flightTime = 0.0f;
    Vec3F muzzle = weapon->GetActor()->transform->GetWorldPosition();
    Vec3F velocity;
    for (int pass = 0; pass < 3; pass++)
    {
        velocity = weapon->straight ? SolveStraight(muzzle, target, weapon->muzzleSpeed, flightTime) :
            SolveVelocity(muzzle, target, weapon->muzzleSpeed, weapon->highArc, flightTime);
        muzzle = weapon->AimAt(velocity.Normalized());
    }

    mMuzzle = muzzle;
    mTarget = target;
    mVelocity = weapon->straight ? SolveStraight(muzzle, target, weapon->muzzleSpeed, flightTime) :
        SolveVelocity(muzzle, target, weapon->muzzleSpeed, weapon->highArc, flightTime);

    // The mark is as wide as the shot may miss by
    float markRadius = WeaponMath::MarkRadius(weapon->aimError, weapon->spread, (mTarget - mMuzzle).Length(),
                                              markMinRadius);
    ShowTrajectory(flightTime, markRadius, weapon->straight);
}

Vec3F WeaponController::SolveStraight(const Vec3F& from, const Vec3F& to, float speed, float& flightTime)
{
    Vec3F delta = to - from;
    float distance = Math::Max(1.0f, delta.Length());
    flightTime = distance/Math::Max(1.0f, speed);
    return delta*(speed/distance);
}

void WeaponController::ShowTrajectory(float flightTime, float markRadius, bool straight)
{
    Vec3F gravity = straight ? Vec3F() : o2Config.physics3D.gravity*PhysicsUtils::Scale();
    int count = Math::Max(trajectoryPoints, 2);

    mPath.Clear();
    for (int i = 0; i < count; i++)
    {
        float time = flightTime*trajectoryLength*(float)i/(float)(count - 1);
        mPath.Add(mMuzzle + mVelocity*time + gravity*(0.5f*time*time));
    }

    Vec3F eye = mMuzzle + Vec3F(0.0f, -1000.0f, 400.0f);
    if (auto cameraActor = camera.Get())
        eye = cameraActor->transform->GetWorldPosition();

    if (auto line = trajectory.Get())
        line->Show(mPath, eye);

    // The mark lies across the way the shot comes down
    SceneLighting::AimMark mark;
    mark.visible = true;
    mark.point = mTarget;
    mark.direction = (mVelocity + gravity*flightTime).Normalized();
    mark.radius = markRadius;
    mark.depth = markDepth;
    SceneLighting::SetAimMark(mark);
}

void WeaponController::HideAim()
{
    if (auto line = trajectory.Get())
        line->Hide();

    SceneLighting::SetAimMark(SceneLighting::AimMark());
}

WeaponAim WeaponController::MakeAim() const
{
    WeaponAim aim;
    aim.muzzle = mMuzzle;
    aim.velocity = mVelocity;
    aim.target = mTarget;
    aim.castle = castle.GetRef();
    aim.eye = mMuzzle + Vec3F(0.0f, -1000.0f, 400.0f);
    if (auto cameraActor = camera.Get())
        aim.eye = cameraActor->transform->GetWorldPosition();

    return aim;
}

WeaponAim WeaponController::MakeMissedAim(const Ref<Weapon>& weapon, const Vec3F& miss)
{
    WeaponAim aim = MakeAim();
    if (miss.SqrLength() > 0.0f)
    {
        aim.target = mTarget + miss;
        aim.velocity = VelocityTo(weapon, aim.target);
    }

    return aim;
}

Vec3F WeaponController::PickMiss(const Ref<Weapon>& weapon) const
{
    if (!weapon || weapon->aimError <= 0.0f)
        return Vec3F();

    return WeaponMath::PickMiss(mMuzzle, mTarget, weapon->aimError, Math::Random(0.0f, 1.0f), Math::Random(0.0f, 1.0f));
}

Vec3F WeaponController::VelocityTo(const Ref<Weapon>& weapon, const Vec3F& target)
{
    float flightTime = 0.0f;
    return weapon->straight ? SolveStraight(mMuzzle, target, weapon->muzzleSpeed, flightTime) :
        SolveVelocity(mMuzzle, target, weapon->muzzleSpeed, weapon->highArc, flightTime);
}
// --- END META ---
// --- META ---

DECLARE_CLASS(WeaponController, WeaponController);
// --- END META ---
