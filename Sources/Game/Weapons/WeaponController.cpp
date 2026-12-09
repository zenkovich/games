#include "o2/stdafx.h"
#include "Debug/PerfMeter.h"
#include "WeaponController.h"
#include "Effects/SoundBank.h"

#include "Camera/CameraMath.h"
#include "Camera/SlowMotion.h"
#include "Physics/PhysicsUtils.h"
#include "Effects/EffectPool.h"
#include "Render/SceneLighting.h"
#include "Weapons/WeaponMath.h"
#include "o2/Scene/Components/AnimationComponent.h"
#include "o2/Scene/Scene.h"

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
    SceneLighting::SetFocusPart(SceneLighting::batteryPart, base - around, base + around + Vec3F(0.0f, 0.0f, shadowFocus));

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

// The last shot fired that obeys the finger now
Ref<Projectile> WeaponController::GetControlled() const
{
    for (int i = mShots.Count() - 1; i >= 0; i--)
    {
        if (mShots[i].projectile->IsControllable())
            return mShots[i].projectile;
    }

    return nullptr;
}

// Hands the presses to the controlled shot: a harpoon is reeled in while held, a cluster shot splits on a tap. Returns false when there is nothing to control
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

// The rope of a hooked harpoon: from the launcher to the harpoon, hanging lower the slacker it is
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

    // Both cameras fill the same view, so a point of the HUD frame is the same point of the 3D one.
    // The camera looks along its -Z
    Vec2F cursor = GetCursor(lifted);
    float tangent = std::tan(cameraActor->GetFov()*0.5f);
    Vec3F local(cursor.x*tangent*area->GetAspect(), cursor.y*tangent, -1.0f);

    origin = cameraActor->transform->GetWorldPosition();
    direction = (cameraActor->transform->GetWorldRotation()*local).Normalized();

    return true;
}

// The point a finger aims at stands a little above it, out from under the finger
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
    if (result.hit)
    {
        target = PhysicsUtils::PointToWorld(result.point);
        return true;
    }

    // Nothing under the cursor: the aim goes to the vertical plane through the castle
    float planeY = 0.0f;
    if (auto castleComponent = castle.Get())
        planeY = castleComponent->GetActor()->transform->GetWorldPosition().y;

    if (Math::Abs(direction.y) < 0.001f)
        return false;

    float distance = (planeY - origin.y)/direction.y;
    if (distance <= 0.0f)
        return false;

    target = origin + direction*distance;
    return true;
}

// Ballistic launch velocity to hit the point with the given speed; a point out of its reach gets the least speed that
// reaches it: the shot lands where it is aimed, as the trajectory shows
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
    float markRadius = WeaponMath::MarkRadius(weapon->aimError, weapon->spread, (mTarget - mMuzzle).Length(), markMinRadius);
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

void WeaponController::Fire()
{
    auto weapon = GetWeapon(mSelected);
    if (!weapon || mReload > 0.0f)
        return;

    Vec3F miss = PickMiss(weapon);
    WeaponAim aim = MakeMissedAim(weapon, miss);
    if (!weapon->projectile)
    {
        if (!weapon->TakeShot(mEndless))
            return;

        mReload = weapon->reloadTime;
        mShotsFired++;
        PlayFireSound(weapon);
        weapon->Discharge(aim);

        Vec3F forward = mVelocity.Normalized();
        Quat heading = Quat::FromAxisAngle(Vec3F(0.0f, 0.0f, 1.0f), std::atan2(-forward.x, forward.y))*
            Quat::FromAxisAngle(Vec3F(1.0f, 0.0f, 0.0f), std::asin(Math::Clamp(forward.z, -1.0f, 1.0f)));
        weapon->PlayFire(mMuzzle, heading);
        PlayShake(shotShake);
        return;
    }

    if (!weapon->TakeShot(mEndless))
        return;

    mReload = weapon->reloadTime;
    mShotsFired++;
    PlayFireSound(weapon);
    weapon->ShowLoaded(false);
    LaunchVolley(weapon, Math::Max(1, weapon->shots), aim.velocity);
    PlayShake(shotShake);

    if (debugLog)
    {
        Vec2F cursor = aimArea ? aimArea.Get()->GetCursor() : Vec2F();
        o2Debug.LogStr(String("Shot: cursor ") + String(cursor) + ", muzzle " + String(mMuzzle.x) + " " +
                       String(mMuzzle.y) + " " + String(mMuzzle.z) + ", velocity " + String(mVelocity.x) + " " +
                       String(mVelocity.y) + " " + String(mVelocity.z));
    }
}

// The sound of a shot by the kind of the weapon, and a knock in the hand: the guns kick, the machines only jolt
void WeaponController::PlayFireSound(const Ref<Weapon>& weapon)
{
    const String& title = weapon->title;
    struct Voice { const char* title; const char* cue; const char* haptic; float strength; };
    static const Voice voices[] = {
        { "Cannon", "fire_cannon", "shot_heavy", 0.85f }, { "Mortar", "fire_mortar", "shot_heavy", 0.9f },
        { "Grapeshot", "fire_grapeshot", "shot_heavy", 0.85f }, { "Chainshot", "fire_chainshot", "shot_heavy", 0.85f },
        { "Nuke", "fire_nuke", "shot_heavy", 1.0f }, { "Ballista", "fire_ballista", "shot", 0.7f },
        { "Catapult", "fire_catapult", "shot", 0.8f }, { "Harpoon", "fire_harpoon", "shot", 0.7f },
        { "Rocket", "fire_rocket", "shot", 0.75f }, { "Cluster", "fire_cluster", "shot_heavy", 0.75f },
        { "Mine", "fire_mine", "shot", 0.55f }, { "Fire", "fire_firepot", "shot", 0.7f }, { "Acid", "fire_acid", "shot", 0.5f },
        { "Saw", "fire_saw", "shot", 0.6f }, { "Gatling", "fire_gatling", "tick", 1.0f },
        { "Flamethrower", "fire_flame", "tick", 0.8f }, { "Tesla", "fire_tesla", "shot", 0.8f } };

    const Voice* voice = &voices[0];
    for (auto& candidate : voices)
    {
        if (title == candidate.title)
            voice = &candidate;
    }

    SoundBank::Play(voice->cue);
    SoundBank::Haptic(voice->haptic, voice->strength);
}

// The projectiles of one shot leave the muzzle along the aim, scattered by the spread of the weapon; the
// balls of a chain shot leave in pairs joined by their chain
void WeaponController::LaunchVolley(const Ref<Weapon>& weapon, int count, const Vec3F& aimVelocity)
{
    float speed = aimVelocity.Length();
    Vec3F forward = aimVelocity.Normalized();
    Vec3F side = forward.Cross(Vec3F(0.0f, 0.0f, 1.0f)).Normalized();
    Vec3F up = side.Cross(forward);

    // Projectile models look along +Y, like the weapons
    Quat heading = Quat::FromAxisAngle(Vec3F(0.0f, 0.0f, 1.0f), std::atan2(-forward.x, forward.y))*
        Quat::FromAxisAngle(Vec3F(1.0f, 0.0f, 0.0f), std::asin(Math::Clamp(forward.z, -1.0f, 1.0f)));

    const ActorAsset* source = weapon->projectile.Get();
    Ref<Projectile> prototype;
    if (source && source->GetActor())
        prototype = source->GetActor()->GetComponent<Projectile>();

    for (int i = 0; i < count; i++)
    {
        Vec3F velocity = aimVelocity;
        Vec3F position = mMuzzle;

        if (count > 1 || weapon->spread > 0.0f)
        {
            float around = Math::Random(0.0f, Math::PI()*2.0f);
            float away = std::tan(Math::Deg2rad(weapon->spread))*std::sqrt(Math::Random(0.0f, 1.0f));
            Vec3F scatter = side*std::cos(around) + up*std::sin(around);

            velocity = (forward + scatter*away).Normalized()*(speed*Math::Random(0.95f, 1.05f));
            if (count > 1)
                position += scatter*Math::Random(0.0f, 18.0f);
        }

        if (prototype && prototype->chainLength > 0.0f)
        {
            Vec3F positionA, velocityA, positionB, velocityB;
            WeaponMath::SplitChainShot(position, velocity, prototype->chainSpacing, prototype->chainSpread,
                                       prototype->chainSpin, positionA, velocityA, positionB, velocityB);

            auto first = LaunchShot(source, positionA, heading, velocityA);
            auto second = LaunchShot(source, positionB, heading, velocityB);
            if (first && second)
            {
                first->SetChainPartner(second, true);
                second->SetChainPartner(first, false);
            }

            continue;
        }

        if (auto shot = LaunchShot(source, position, heading, velocity))
        {
            Vec3F base = weapon->GetActor()->transform->GetWorldPosition();
            shot->SetRopeAnchor(Math::Lerp(base, mMuzzle, Math::Clamp01(weapon->ropeTie)));
        }
    }

    weapon->PlayFire(mMuzzle, heading);
}

// A held weapon spends one shot of its ammo on a burst, which lasts while the finger is down
void WeaponController::StartBurst()
{
    auto weapon = GetWeapon(mSelected);
    if (!weapon || !weapon->held || mBursting || mReload > 0.0f)
        return;

    if (!weapon->TakeShot(mEndless))
        return;

    mBursting = true;
    mBurstTime = 0.0f;
    mBurstMiss = PickMiss(weapon);
    mStreamCarry = 0.7f;
    mStreamShake = 0.0f;
    mBurstSound = 0.0f;
    mShotsFired++;
}

void WeaponController::UpdateBurst(float dt)
{
    auto weapon = GetWeapon(mSelected);
    if (!weapon)
        return;

    weapon->SpinUp(dt);
    mBurstTime += dt;

    if (weapon->projectile)
    {
        // The barrels give the first rounds as soon as they turn
        float spin = Math::Max(0.25f, weapon->GetSpin());
        int count = WeaponMath::TakeStreamShots(weapon->fireRate, spin, dt, mStreamCarry);
        if (count > 0)
        {
            Vec3F velocity = mBurstMiss.SqrLength() > 0.0f ? VelocityTo(weapon, mTarget + mBurstMiss) : mVelocity;
            LaunchVolley(weapon, count, velocity);
            PlayFireSound(weapon);
        }
    }
    else
    {
        weapon->Stream(MakeMissedAim(weapon, mBurstMiss), dt);

        // The roar of the flame overlaps itself, the hand feels it pulse
        mBurstSound -= dt;
        if (mBurstSound <= 0.0f)
        {
            mBurstSound = 0.15f;
            if (std::fmod(mBurstTime, 0.9f) < 0.15f)
                SoundBank::Play("fire_flame");

            SoundBank::Haptic("tick", 0.6f);
        }
    }

    mStreamShake -= dt;
    if (mStreamShake <= 0.0f)
    {
        mStreamShake = 0.3f;
        PlayShake(shotShake);
    }

    if (mBurstTime >= weapon->burstTime)
        EndBurst();
}

void WeaponController::EndBurst()
{
    if (!mBursting)
        return;

    mBursting = false;
    if (auto weapon = GetWeapon(mSelected))
    {
        weapon->EndStream();
        mReload = weapon->reloadTime;
    }
}

// A landed shot of the same prototype flies again; a new one is made when there is none
Ref<Projectile> WeaponController::LaunchShot(const ActorAsset* source, const Vec3F& position, const Quat& heading,
                                             const Vec3F& velocity)
{
    if (!source)
        return nullptr;

    Shot shot;
    shot.source = source;

    for (int k = mSpares.Count() - 1; k >= 0; k--)
    {
        if (mSpares[k].source != source)
            continue;

        shot.projectile = mSpares[k].projectile;
        mSpares.RemoveAt(k);
        break;
    }

    auto prevMode = Actor::GetDefaultCreationMode();
    Actor::SetDefaultCreationMode(ActorCreateMode::InScene);

    if (shot.projectile)
        PhysicsUtils::ReviveBody(DynamicCast<RigidBody3D>(shot.projectile->GetActor()), position, heading);
    else if (auto actor = source->Instantiate())
    {
        actor->transform->SetWorldPosition(position);
        actor->transform->SetRotation(heading);
        shot.projectile = actor->GetComponent<Projectile>();
    }

    Actor::SetDefaultCreationMode(prevMode);

    if (!shot.projectile)
        return nullptr;

    if (auto weapon = GetWeapon(mSelected))
        shot.projectile->SetUpgrade(weapon->upgrade, weapon->damageGrowth, weapon->reachGrowth, weapon->impulseGrowth);

    shot.projectile->Launch(castle.GetRef(), velocity);
    mShots.Add(shot);
    return shot.projectile;
}

// A cluster shot gives way to its bomblets flying apart around its course
void WeaponController::SplitCluster(const Ref<Projectile>& shot)
{
    SoundBank::PlayAt("split", shot->GetActor()->transform->GetWorldPosition());
    const ActorAsset* bomblet = shot->cluster ? shot->cluster.Get() : nullptr;
    Vec3F position = shot->GetPosition();
    Vec3F velocity = shot->GetVelocity();
    int count = shot->clusterCount;
    float spread = shot->clusterSpread;

    shot->Remove();
    EffectPool::Play(shot->hitEffect, position);

    for (int i = 0; i < count; i++)
    {
        float angle = Math::PI()*2.0f*((float)i + Math::Random(0.0f, 0.6f))/(float)count;
        Vec3F scatter(std::cos(angle), std::sin(angle)*0.6f, Math::Random(-0.3f, 0.5f));
        LaunchShot(bomblet, position + scatter*20.0f, Quat(), velocity*0.85f + scatter*(spread*Math::Random(0.6f, 1.0f)));
    }
}

void WeaponController::UpdateProjectiles()
{
    for (int i = mShots.Count() - 1; i >= 0; i--)
    {
        if (mShots[i].projectile->TakeSplit())
            SplitCluster(mShots[i].projectile);

        auto& projectile = mShots[i].projectile;
        if (projectile->TakeExplosion())
        {
            PlayShake(explosionShake);
            if (projectile->shockwaveRadius > 0.0f)
            {
                Wave wave;
                wave.center = projectile->GetPosition();
                wave.radius = projectile->shockwaveRadius;
                wave.impulse = projectile->shockwaveImpulse;
                wave.time = Math::Max(projectile->shockwaveTime, 0.05f);
                wave.cloud = projectile->cloudEffect;
                wave.cloudDelay = projectile->cloudDelay;
                wave.cloudHeight = projectile->cloudHeight;
                mWaves.Add(wave);

                // Only a blast to shake the whole field slows the world: a rocket's wave does not
                if (wave.radius > 1500.0f)
                    mBlastSlow = blastSlowTime;
            }
        }

        Vec3F splash;
        if (projectile->TakeSplash(splash))
        {
            mCorrosion.Add(castle.GetRef(), splash, projectile->corrodeRadius, projectile->corrodeDamage,
                           projectile->corrodeTime, projectile->corrodeEffect);
        }

        if (mShots[i].projectile->IsDead())
        {
            mSpares.Add(mShots[i]);
            mShots.RemoveAt(i);
        }
    }
}

// The battery stands on the highest ground under it, wherever the player has been moved
void WeaponController::UpdateGround()
{
    auto castleComponent = castle.Get();
    if (!castleComponent)
        return;

    Vec3F position = GetActor()->transform->GetWorldPosition();
    Vec2F at(position.x, position.y);
    if ((at - mGroundAt).SqrLength() < 1.0f)
        return;

    mGroundAt = at;
    float ground = castleComponent->GetGroundHeight(at.x, at.y);
    for (int i = 0; i < 8; i++)
    {
        float angle = Math::PI()*0.25f*(float)i;
        Vec2F point = at + Vec2F(std::cos(angle), std::sin(angle))*footprint;
        ground = Math::Max(ground, castleComponent->GetGroundHeight(point.x, point.y));
    }

    GetActor()->transform->SetWorldPosition(Vec3F(at.x, at.y, ground));
}

// The wave of a great blast runs out from it, throwing everything it passes outwards, weaker the further it
// goes; the game slows down a moment to show it
void WeaponController::UpdateWaves(float dt)
{
    float realDelta = SlowMotion::GetRealDelta();
    if (mBlastSlow > 0.0f)
    {
        mBlastSlow -= realDelta;
        SlowMotion::Set("blast", mBlastSlow > 0.0f ? blastSlowMotion : 1.0f);
    }

    auto castleComponent = castle.Get();
    for (int i = mWaves.Count() - 1; i >= 0; i--)
    {
        Wave& wave = mWaves[i];
        wave.age += dt;
        wave.pulse -= dt;

        if (!wave.cloudShown && wave.age >= wave.cloudDelay)
        {
            wave.cloudShown = true;
            EffectPool::Play(wave.cloud, wave.center + Vec3F(0.0f, 0.0f, wave.cloudHeight));
        }

        if ((wave.age >= wave.time && wave.cloudShown) || !castleComponent)
        {
            mWaves.RemoveAt(i);
            continue;
        }

        if (wave.pulse > 0.0f || wave.age >= wave.time)
            continue;

        wave.pulse = 0.07f;
        float share = wave.age/wave.time;
        float radius = wave.radius*Math::Max(0.15f, share);
        castleComponent->Push(wave.center, radius, wave.impulse*(1.0f - share));
        castleComponent->Ignite(wave.center, radius*0.45f);
        SceneLighting::MarkShadowsDirty();
    }
}

// The newest shot in the air that takes the camera along
Ref<Projectile> WeaponController::GetFollowed() const
{
    for (int i = mShots.Count() - 1; i >= 0; i--)
    {
        const auto& shot = mShots[i].projectile;
        if (shot->followCamera && shot->IsFlying())
            return shot;
    }

    return nullptr;
}

// A shot that asks for it takes the camera along: it flies behind and above it looking ahead, on springs that smooth
// its way; after the shot is over the camera backs off from the blast and watches it a moment, then flies back to
// its own pose. The blends ease in and out, so the view never jerks. The camera's own pose is kept and given back
// exactly
void WeaponController::UpdateChase()
{
    auto cameraActor = camera.Get();
    if (!cameraActor)
        return;

    float realDelta = SlowMotion::GetRealDelta();
    auto followed = GetFollowed();

    if (followed)
    {
        if (!mChasing)
        {
            if (!mCameraMoved)
            {
                mRestPosition = cameraActor->transform->GetPosition();
                mRestRotation = cameraActor->transform->GetRotation();
                Vec3F eye = cameraActor->transform->GetWorldPosition();
                Vec3F forward = cameraActor->transform->GetWorldRotation()*Vec3F(0.0f, 0.0f, -1.0f);
                mChaseEye = eye;
                mChaseLook = eye + forward*Math::Max((followed->GetPosition() - eye).Length(), 500.0f);
                mChaseEyeSpeed = Vec3F();
                mChaseLookSpeed = Vec3F();
            }

            mChasing = true;
        }

        mChased = followed;
        mChaseHoldLeft = chaseHold;
        if (followed->GetVelocity().SqrLength() > 1.0f)
            mChaseCourse = followed->GetVelocity().Normalized();

        Vec3F eye, look;
        WeaponMath::ChaseView(followed->GetPosition(), followed->GetVelocity(), chaseBack, chaseUp, chaseAhead, eye, look);
        CameraMath::SmoothDamp(mChaseEye, mChaseEyeSpeed, eye, chaseLag, realDelta);
        CameraMath::SmoothDamp(mChaseLook, mChaseLookSpeed, look, chaseLag*0.7f, realDelta);
        mChaseWeight = Math::Min(1.0f, mChaseWeight + realDelta/Math::Max(chaseBlend, 0.01f));
    }
    else if (mChasing || mChaseWeight > 0.0f)
    {
        mChasing = false;

        // The camera backs off from the blast and watches it
        if (mChaseHoldLeft > 0.0f)
        {
            mChaseHoldLeft -= realDelta;
            Vec3F place = mChaseLook;
            if (auto last = mChased.Lock())
                place = last->GetPosition();

            Vec3F course = Vec3F(mChaseCourse.x, mChaseCourse.y, 0.0f);
            course = course.SqrLength() > 0.01f ? course.Normalized() : Vec3F(0.0f, 1.0f, 0.0f);
            Vec3F watch = place - course*watchBack + Vec3F(0.0f, 0.0f, watchUp);
            CameraMath::SmoothDamp(mChaseEye, mChaseEyeSpeed, watch, chaseLag*3.0f, realDelta);
            CameraMath::SmoothDamp(mChaseLook, mChaseLookSpeed, place, chaseLag*2.0f, realDelta);
        }
        else
            mChaseWeight = Math::Max(0.0f, mChaseWeight - realDelta/Math::Max(chaseBlend*1.4f, 0.01f));
    }

    if (mChaseWeight <= 0.0f)
    {
        RestoreCamera();
        return;
    }

    auto parent = cameraActor->GetParent().Lock();
    Vec3F restPosition = mRestPosition;
    Quat restRotation = mRestRotation;
    if (parent)
    {
        restRotation = parent->transform->GetWorldRotation()*mRestRotation;
        restPosition = parent->transform->GetWorldPosition() + parent->transform->GetWorldRotation()*mRestPosition;
    }

    if (auto ground = castle.Get())
        mChaseEye.z = Math::Max(mChaseEye.z, ground->GetGroundHeight(mChaseEye.x, mChaseEye.y) + 120.0f);

    float weight = CameraMath::SmootherStep(mChaseWeight);
    cameraActor->transform->SetWorldPosition(Math::Lerp(restPosition, mChaseEye, weight));
    cameraActor->transform->SetWorldRotation(Quat::Slerp(restRotation, CameraMath::LookAt(mChaseEye, mChaseLook), weight));
    mCameraMoved = true;
    SceneLighting::MarkShadowsDirty();
}

void WeaponController::RestoreCamera()
{
    if (!mCameraMoved)
        return;

    mCameraMoved = false;
    if (auto cameraActor = camera.Get())
    {
        cameraActor->transform->SetPosition(mRestPosition);
        cameraActor->transform->SetRotation(mRestRotation);
    }
}

void WeaponController::PlayShake(const String& state)
{
    auto rig = cameraRig.Get();
    if (!rig)
        return;

    auto animation = rig->GetComponent<AnimationComponent>();
    if (animation && animation->GetState(state))
        animation->RewindAndPlay(state);
}
// --- META ---

DECLARE_CLASS(WeaponController, WeaponController);
// --- END META ---
