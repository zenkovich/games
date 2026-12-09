#include "o2/stdafx.h"
#include "FlameThrower.h"

#include "Render/SceneLighting.h"
#include "o2/Scene/Components/ParticlesEmitterComponent.h"

#include <cmath>

void FlameThrower::Stream(const WeaponAim& aim, float dt)
{
    EnsureFlame();
    if (!mFlame)
        return;

    if (!mPouring)
    {
        mPouring = true;
        mGlow = 0.0f;
    }

    float reach = range*GetReachScale();
    Vec3F target = aim.target;
    Vec3F offset = target - aim.muzzle;
    if (offset.Length() > reach)
        target = aim.muzzle + offset.Normalized()*reach;

    mFlame->Pour(aim.muzzle, AimFuel(aim.muzzle, target, mFlame->GetGravity()), reach + 80.0f, aim.castle,
                 GetDamageScale());

    mLength = (mFlame->GetFront() - aim.muzzle).Length();

    mGlow -= dt;
    if (mGlow <= 0.0f && mFlame->IsBurning())
    {
        mGlow = glowTime;
        SceneLighting::AddFlash(mFlame->GetFront() + Vec3F(0.0f, 0.0f, 50.0f), 420.0f, Color4(255, 150, 60, 255), 1.3f,
                                glowTime*1.4f, false);
    }
}

void FlameThrower::EndStream()
{
    mPouring = false;
    if (mFlame)
        mFlame->Stop();
}

bool FlameThrower::IsPouring() const
{
    return mPouring;
}

float FlameThrower::GetFlameLength() const
{
    return mPouring ? mLength : 0.0f;
}

void FlameThrower::EnsureFlame()
{
    if (mFlame)
        return;

    // The fire is drawn with the 3D content from the stream's actor; its old particles are off
    Ref<Actor> holder = stream ? Ref<Actor>(stream.Get()) : GetActor();
    for (auto& emitter : holder->GetComponentsInChildren<ParticlesEmitterComponent>())
        emitter->Component::SetEnabled(false);

    mFlame = holder->GetComponent<FlameStream>();
    if (!mFlame)
    {
        // A component added at runtime does not know its actor is on until it is switched (o2 AddComponent)
        mFlame = holder->AddComponent<FlameStream>();
        mFlame->SetEnabled(false);
        mFlame->SetEnabled(true);
    }

    mFlame->SetSplash(splashEffect);
}

// The fuel is thrown up a little to fall where it is aimed: the low arc at its speed, or the farthest one when the
// aim is out of its reach
Vec3F FlameThrower::AimFuel(const Vec3F& from, const Vec3F& to, float gravity) const
{
    Vec3F delta = to - from;
    float distance = Vec2F(delta.x, delta.y).Length();
    float speed = flameSpeed;
    if (distance < 1.0f || gravity < 1e-3f)
        return delta.SqrLength() > 1e-6f ? delta.Normalized()*speed : Vec3F(0.0f, speed, 0.0f);

    Vec3F heading(delta.x/distance, delta.y/distance, 0.0f);
    float speedSqr = speed*speed;
    float discriminant = speedSqr*speedSqr - gravity*(gravity*distance*distance + 2.0f*delta.z*speedSqr);
    float angle = Math::PI()*0.25f;
    if (discriminant >= 0.0f)
        angle = std::atan((speedSqr - std::sqrt(discriminant))/(gravity*distance));

    return heading*(std::cos(angle)*speed) + Vec3F(0.0f, 0.0f, std::sin(angle)*speed);
}

DECLARE_TEMPLATE_CLASS(o2::LinkRef<FlameThrower>);
// --- META ---

DECLARE_CLASS(FlameThrower, FlameThrower);
// --- END META ---
