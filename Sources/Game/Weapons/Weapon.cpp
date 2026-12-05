#include "o2/stdafx.h"
#include "Weapon.h"

#include "Effects/TimedDestroy.h"
#include "o2/Scene/Components/AnimationComponent.h"

#include <cmath>

void Weapon::OnStart()
{
    if (!mStarted)
        Refill();
}

String Weapon::GetTitle() const
{
    return title;
}

int Weapon::GetAmmoLeft() const
{
    return mStarted ? mAmmoLeft : ammo;
}

void Weapon::Refill()
{
    mAmmoLeft = ammo;
    mStarted = true;
}

bool Weapon::TakeShot()
{
    if (!mStarted)
        Refill();

    if (mAmmoLeft <= 0)
        return false;

    mAmmoLeft--;
    return true;
}

Vec3F Weapon::AimAt(const Vec3F& direction)
{
    auto owner = GetActor();

    // The model looks along +Y at rest
    float yaw = std::atan2(-direction.x, direction.y);
    float pitch = std::asin(Math::Clamp(direction.z, -1.0f, 1.0f));
    Quat yawRotation = Quat::FromAxisAngle(Vec3F(0.0f, 0.0f, 1.0f), yaw);
    Quat pitchRotation = Quat::FromAxisAngle(Vec3F(1.0f, 0.0f, 0.0f), pitch);

    owner->transform->SetRotation(yawRotation);
    Vec3F result = owner->transform->GetWorldPosition();

    if (auto pivot = pitchPivot.Get())
    {
        pivot->transform->SetRotation(pitchRotation);
        result += yawRotation*pivot->transform->GetPosition();

        if (auto muzzleActor = muzzle.Get())
            result += yawRotation*(pitchRotation*muzzleActor->transform->GetPosition());
    }

    return result;
}

void Weapon::PlayFire(const Vec3F& muzzlePosition, const Quat& heading)
{
    auto animation = GetActor()->GetComponent<AnimationComponent>();
    if (animation && animation->GetState(fireAnimation))
        animation->RewindAndPlay(fireAnimation);

    TimedDestroy::Spawn(fireEffect, muzzlePosition, heading);
}
// --- META ---

DECLARE_CLASS(Weapon, Weapon);
// --- END META ---
