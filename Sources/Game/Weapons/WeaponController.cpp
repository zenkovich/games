#include "o2/stdafx.h"
#include "WeaponController.h"

#include "Physics/PhysicsUtils.h"
#include "Render/SceneLighting.h"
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
    // Not in OnStart: showing and hiding actors while the scene starts its entities is not safe
    if (!mShown)
    {
        mShown = true;
        SelectWeapon(mSelected);
        HideAim();
    }

    mReload = Math::Max(0.0f, mReload - dt);
    UpdateProjectiles();

    Vec3F base = GetActor()->transform->GetWorldPosition();
    Vec3F around(shadowFocus, shadowFocus, 0.0f);
    SceneLighting::SetFocusPart(SceneLighting::batteryPart, base - around, base + around + Vec3F(0.0f, 0.0f, shadowFocus));

    // The turning barrel and the shots in the air move their shadows
    if (mAiming || demoAim || !mShots.IsEmpty())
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

    // A press broken by the events system ends the aim without a shot
    if (released || !area->IsDown())
    {
        if (released)
            Fire();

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

    mSelected = Math::Clamp(index, 0, mWeapons.Count() - 1);

    for (int i = 0; i < mWeapons.Count(); i++)
        mWeapons[i]->GetActor()->SetEnabled(i == mSelected);
}

int WeaponController::GetSelectedWeapon() const
{
    return mSelected;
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

bool WeaponController::GetCursorRay(Vec3F& origin, Vec3F& direction)
{
    auto cameraActor = camera.Get();
    auto area = aimArea.Get();
    if (!cameraActor || !area)
        return false;

    // Both cameras fill the same view, so a point of the HUD frame is the same point of the 3D one.
    // The camera looks along its -Z
    Vec2F cursor = GetCursor();
    float tangent = std::tan(cameraActor->GetFov()*0.5f);
    Vec3F local(cursor.x*tangent*area->GetAspect(), cursor.y*tangent, -1.0f);

    origin = cameraActor->transform->GetWorldPosition();
    direction = (cameraActor->transform->GetWorldRotation()*local).Normalized();

    return true;
}

Vec2F WeaponController::GetCursor() const
{
    if (demoAim && !mAiming)
        return demoCursor;

    auto area = aimArea.Get();
    return area ? area->GetCursor() : Vec2F();
}

bool WeaponController::FindTarget(Vec3F& target)
{
    Vec3F origin, direction;
    if (!GetCursorRay(origin, direction))
        return false;

    const float reach = 30000.0f;

    b3QueryFilter filter = b3DefaultQueryFilter();
    filter.maskBits = PhysicsLayers::All & ~(PhysicsLayers::Projectile | PhysicsLayers::Debris);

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

// Ballistic launch velocity to hit the point with the given speed; out of range it fires at 45 degrees
Vec3F WeaponController::SolveVelocity(const Vec3F& from, const Vec3F& to, float speed, bool highArc, float& flightTime)
{
    float gravity = Math::Abs(o2Config.physics3D.gravity.z)*PhysicsUtils::Scale();

    Vec3F delta = to - from;
    float distance = Math::Max(1.0f, std::sqrt(delta.x*delta.x + delta.y*delta.y));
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
        velocity = SolveVelocity(muzzle, target, weapon->muzzleSpeed, weapon->highArc, flightTime);
        muzzle = weapon->AimAt(velocity.Normalized());
    }

    mMuzzle = muzzle;
    mTarget = target;
    mVelocity = SolveVelocity(muzzle, target, weapon->muzzleSpeed, weapon->highArc, flightTime);

    ShowTrajectory(flightTime, weapon->markRadius);
}

void WeaponController::ShowTrajectory(float flightTime, float markRadius)
{
    Vec3F gravity = o2Config.physics3D.gravity*PhysicsUtils::Scale();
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

void WeaponController::Fire()
{
    auto weapon = GetWeapon(mSelected);
    if (!weapon || mReload > 0.0f || !weapon->projectile)
        return;

    if (!weapon->TakeShot())
        return;

    mReload = weapon->reloadTime;
    mShotsFired++;

    float speed = mVelocity.Length();
    Vec3F forward = mVelocity.Normalized();
    Vec3F side = forward.Cross(Vec3F(0.0f, 0.0f, 1.0f)).Normalized();
    Vec3F up = side.Cross(forward);

    // Projectile models look along +Y, like the weapons
    Quat heading = Quat::FromAxisAngle(Vec3F(0.0f, 0.0f, 1.0f), std::atan2(-forward.x, forward.y))*
        Quat::FromAxisAngle(Vec3F(1.0f, 0.0f, 0.0f), std::asin(Math::Clamp(forward.z, -1.0f, 1.0f)));

    auto prevMode = Actor::GetDefaultCreationMode();
    Actor::SetDefaultCreationMode(ActorCreateMode::InScene);

    int shots = Math::Max(1, weapon->shots);
    for (int i = 0; i < shots; i++)
    {
        Vec3F velocity = mVelocity;
        Vec3F position = mMuzzle;

        if (shots > 1)
        {
            float around = Math::Random(0.0f, Math::PI()*2.0f);
            float away = std::tan(Math::Deg2rad(weapon->spread))*std::sqrt(Math::Random(0.0f, 1.0f));
            Vec3F scatter = side*std::cos(around) + up*std::sin(around);

            velocity = (forward + scatter*away).Normalized()*(speed*Math::Random(0.95f, 1.05f));
            position += scatter*Math::Random(0.0f, 18.0f);
        }

        Shot shot;
        shot.source = weapon->projectile.Get();

        // A landed shot of the same prototype flies again; a new one is made when there is none
        for (int k = mSpares.Count() - 1; k >= 0; k--)
        {
            if (mSpares[k].source != shot.source)
                continue;

            shot.projectile = mSpares[k].projectile;
            mSpares.RemoveAt(k);
            break;
        }

        if (shot.projectile)
            PhysicsUtils::ReviveBody(DynamicCast<RigidBody3D>(shot.projectile->GetActor()), position, heading);
        else if (auto actor = weapon->projectile.Get()->Instantiate())
        {
            actor->transform->SetWorldPosition(position);
            actor->transform->SetRotation(heading);
            shot.projectile = actor->GetComponent<Projectile>();
        }

        if (!shot.projectile)
            continue;

        shot.projectile->Launch(castle.GetRef(), velocity);
        mShots.Add(shot);
    }

    Actor::SetDefaultCreationMode(prevMode);

    weapon->PlayFire(mMuzzle, heading);
    PlayShake(shotShake);

    if (debugLog)
    {
        Vec2F cursor = aimArea ? aimArea.Get()->GetCursor() : Vec2F();
        o2Debug.LogStr(String("Shot: cursor ") + String(cursor) + ", muzzle " + String(mMuzzle.x) + " " +
                       String(mMuzzle.y) + " " + String(mMuzzle.z) + ", velocity " + String(mVelocity.x) + " " +
                       String(mVelocity.y) + " " + String(mVelocity.z));
    }
}

void WeaponController::UpdateProjectiles()
{
    for (int i = mShots.Count() - 1; i >= 0; i--)
    {
        if (mShots[i].projectile->TakeExplosion())
            PlayShake(explosionShake);

        if (mShots[i].projectile->IsDead())
        {
            mSpares.Add(mShots[i]);
            mShots.RemoveAt(i);
        }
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
