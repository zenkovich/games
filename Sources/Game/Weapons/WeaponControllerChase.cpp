#include "o2/stdafx.h"
#include "WeaponController.h"

#include "Camera/CameraMath.h"
#include "Camera/SlowMotion.h"
#include "Render/SceneLighting.h"
#include "Weapons/WeaponMath.h"
#include "o2/Scene/Components/AnimationComponent.h"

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
        WeaponMath::ChaseView(followed->GetPosition(), followed->GetVelocity(), chaseBack, chaseUp, chaseAhead,
                              eye, look);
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
    cameraActor->transform->SetWorldRotation(
        Quat::Slerp(restRotation, CameraMath::LookAt(mChaseEye, mChaseLook), weight));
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
