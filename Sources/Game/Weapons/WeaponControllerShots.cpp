#include "o2/stdafx.h"
#include "WeaponController.h"

#include "Camera/SlowMotion.h"
#include "Effects/EffectPool.h"
#include "Effects/SoundBank.h"
#include "Physics/PhysicsUtils.h"
#include "Render/SceneLighting.h"
#include "Weapons/WeaponMath.h"

#include <cmath>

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
        { "Mine", "fire_mine", "shot", 0.55f }, { "Fire", "fire_firepot", "shot", 0.7f },
        { "Acid", "fire_acid", "shot", 0.5f },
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
        LaunchShot(bomblet, position + scatter*20.0f, Quat(),
                   velocity*0.85f + scatter*(spread*Math::Random(0.6f, 1.0f)));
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
