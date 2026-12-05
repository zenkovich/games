#include "o2/stdafx.h"
#include "WeaponController.h"

#include "Physics/PhysicsUtils.h"
#include "o2/Application/Input.h"
#include "o2/Events/EventSystem.h"
#include "o2/Render/Render.h"
#include "o2/Scene/Components/AnimationComponent.h"
#include "o2/Scene/Components/MeshPrimitiveComponent.h"
#include "o2/Scene/Scene.h"

#include <cmath>

void WeaponController::OnStart()
{
    // A clone of a running controller starts from scratch: what it holds belongs to the original
    mWeapons.Clear();
    mProjectiles.Clear();
    mDots.Clear();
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

    if (!inputEnabled)
    {
        if (mAiming)
        {
            mAiming = false;
            HideAim();
        }

        return;
    }

    bool pressed = o2Input.IsCursorPressed();
    bool down = o2Input.IsCursorDown();
    bool released = o2Input.IsCursorReleased();

    if (pressed && !mAiming && !IsCursorOverUI())
        mAiming = true;

    if (!mAiming)
        return;

    UpdateAim();

    if (released || (!down && !pressed))
    {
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
    for (auto& projectile : mProjectiles)
    {
        if (!projectile->IsDead())
            projectile->Remove();
    }

    mProjectiles.Clear();
}

bool WeaponController::IsAiming() const
{
    return mAiming;
}

int WeaponController::GetFlyingProjectiles() const
{
    return mProjectiles.Count();
}

int WeaponController::GetShotsFired() const
{
    return mShotsFired;
}

bool WeaponController::IsCursorOverUI()
{
    return !o2Events.GetAllCursorListenersUnderCursor(0).IsEmpty();
}

bool WeaponController::GetCursorRay(Vec3F& origin, Vec3F& direction)
{
    auto cameraActor = camera.Get();
    if (!cameraActor)
        return false;

    Vec2F resolution = cameraActor->GetRenderResolution();
    if (resolution.x < 1.0f || resolution.y < 1.0f)
    {
        Vec2I screen = o2Render.GetResolution();
        resolution = Vec2F((float)screen.x, (float)screen.y);
    }

    // The cursor comes in pixels from the screen center, Y up; the camera looks along its -Z
    Vec2F cursor = o2Input.GetCursorPos();
    float tangent = std::tan(cameraActor->GetFov()*0.5f);
    Vec3F local(cursor.x/(resolution.y*0.5f)*tangent, cursor.y/(resolution.y*0.5f)*tangent, -1.0f);

    origin = cameraActor->transform->GetWorldPosition();
    direction = (cameraActor->transform->GetWorldRotation()*local).Normalized();

    return true;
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
    mVelocity = SolveVelocity(muzzle, target, weapon->muzzleSpeed, weapon->highArc, flightTime);

    ShowTrajectory(flightTime);

    if (auto marker = aimMarker.Get())
    {
        marker->SetEnabled(true);
        marker->transform->SetWorldPosition(target);
    }
}

void WeaponController::ShowTrajectory(float flightTime)
{
    auto prevMode = Actor::GetDefaultCreationMode();
    Actor::SetDefaultCreationMode(ActorCreateMode::InScene);

    while (mDots.Count() < trajectoryDots)
    {
        Ref<Actor> dot;
        if (trajectoryDot)
            dot = trajectoryDot.Get()->Instantiate();

        if (!dot)
        {
            dot = mmake<Actor>();
            dot->SetName("dot");

            auto mesh = mmake<MeshPrimitiveComponent>();
            mesh->SetPrimitiveType(PrimitiveType3D::Sphere);
            mesh->SetSize(Vec3F(9.0f, 9.0f, 9.0f));
            mesh->SetSegments(8);
            dot->AddComponent(mesh);
        }

        GetActor()->AddChild(dot);
        dot->SetLayer(GetActor()->GetLayer());
        mDots.Add(dot);
    }

    Actor::SetDefaultCreationMode(prevMode);

    Vec3F gravity = o2Config.physics3D.gravity*PhysicsUtils::Scale();
    int count = Math::Min(trajectoryDots, mDots.Count());

    for (int i = 0; i < mDots.Count(); i++)
    {
        auto& dot = mDots[i];
        if (i >= count)
        {
            dot->SetEnabled(false);
            continue;
        }

        float time = flightTime*trajectoryLength*(float)(i + 1)/(float)count;
        dot->SetEnabled(true);
        dot->transform->SetWorldPosition(mMuzzle + mVelocity*time + gravity*(0.5f*time*time));
    }
}

void WeaponController::HideAim()
{
    for (auto& dot : mDots)
        dot->SetEnabled(false);

    if (auto marker = aimMarker.Get())
        marker->SetEnabled(false);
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

        auto actor = weapon->projectile.Get()->Instantiate();
        if (!actor)
            continue;

        actor->transform->SetWorldPosition(position);
        actor->transform->SetRotation(heading);

        if (auto projectile = actor->GetComponent<Projectile>())
        {
            projectile->Launch(castle.GetRef(), velocity);
            mProjectiles.Add(projectile);
        }
    }

    Actor::SetDefaultCreationMode(prevMode);

    weapon->PlayFire(mMuzzle, heading);
    PlayShake(shotShake);

    if (debugLog)
    {
        Vec2F cursor = o2Input.GetCursorPos();
        o2Debug.LogStr(String("Shot: cursor ") + String(cursor) + ", muzzle " + String(mMuzzle.x) + " " +
                       String(mMuzzle.y) + " " + String(mMuzzle.z) + ", velocity " + String(mVelocity.x) + " " +
                       String(mVelocity.y) + " " + String(mVelocity.z));
    }
}

void WeaponController::UpdateProjectiles()
{
    for (int i = mProjectiles.Count() - 1; i >= 0; i--)
    {
        if (mProjectiles[i]->TakeExplosion())
            PlayShake(explosionShake);

        if (mProjectiles[i]->IsDead())
            mProjectiles.RemoveAt(i);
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
