#include "o2/stdafx.h"
#include "ViewDirector.h"

#include "Camera/SlowMotion.h"
#include "o2/Application/Input.h"
#include "o2/Scene/Actor.h"

#include <cmath>

namespace
{
    Quat Inverse(const Quat& q)
    {
        Quat result = q;
        result.x = -q.x;
        result.y = -q.y;
        result.z = -q.z;
        return result;
    }

    float Smooth(float t)
    {
        t = Math::Clamp01(t);
        return t*t*(3.0f - 2.0f*t);
    }

    const char* showKey = "show";
}

void ViewDirector::SetPivot(float x, float y, float z)
{
    mPivot = Vec3F(x, y, z);
    mHasPivot = true;
}

void ViewDirector::PlayShow(float seconds, float swing, float closer, float rise, float slow)
{
    mShow = true;
    mFlyIn = false;
    mShowTime = 0.0f;
    mShowLength = Math::Max(0.5f, seconds);
    mShowSwing = swing;
    mShowCloser = closer;
    mShowRise = rise;
    mShowSlow = slow;
    mOrbiting = false;
}

void ViewDirector::PlayFlyIn(float seconds, float back, float rise, float swing)
{
    PlayShow(seconds, swing, -back, rise, 1.0f);
    mFlyIn = true;
}

void ViewDirector::StopShow()
{
    mShow = false;
    SlowMotion::Set(showKey, 1.0f);
}

bool ViewDirector::IsShowPlaying() const
{
    return mShow;
}

bool ViewDirector::IsOrbiting() const
{
    return mOrbiting;
}

bool ViewDirector::IsAway() const
{
    return mShow || mOrbiting || Math::Abs(mYaw) > 0.05f || Math::Abs(mPitch) > 0.05f || Math::Abs(mZoom - 1.0f) > 0.002f;
}

void ViewDirector::SetSlowMotion(const String& key, float scale)
{
    SlowMotion::Set(key, scale);
}

void ViewDirector::SetDrawn(bool drawn)
{
    auto camera = DynamicCast<CameraActor>(GetActor());
    if (!camera || drawn == mDrawn)
        return;

    mDrawn = drawn;
    if (!drawn)
    {
        mPipeline = camera->GetRenderPipeline();
        mDrawLayers = camera->drawLayers;
        camera->SetRenderPipeline(mmake<RenderPipeline>());
        camera->drawLayers = SceneLayersList(Vector<String>());
        return;
    }

    camera->SetRenderPipeline(mPipeline);
    camera->drawLayers = mDrawLayers;
    mPipeline = nullptr;
}

float ViewDirector::GetRealDelta() const
{
    return SlowMotion::GetRealDelta();
}

Vec3F ViewDirector::ToCameraSpace(const Vec3F& world) const
{
    return Inverse(GetActor()->transform->GetWorldRotation())*(world - GetActor()->transform->GetWorldPosition());
}

float ViewDirector::ProjectX(float x, float y, float z, float aspect) const
{
    auto camera = DynamicCast<CameraActor>(GetActor());
    Vec3F local = ToCameraSpace(Vec3F(x, y, z));
    float tangent = std::tan((camera ? camera->GetFov() : 1.0f)*0.5f);
    return local.z < -1.0f ? local.x/(-local.z)/(tangent*Math::Max(aspect, 0.1f)) : 0.0f;
}

float ViewDirector::ProjectY(float x, float y, float z, float aspect) const
{
    auto camera = DynamicCast<CameraActor>(GetActor());
    Vec3F local = ToCameraSpace(Vec3F(x, y, z));
    float tangent = std::tan((camera ? camera->GetFov() : 1.0f)*0.5f);
    return local.z < -1.0f ? local.y/(-local.z)/tangent : 0.0f;
}

void ViewDirector::OnUpdate(float dt)
{
    SlowMotion::Update();
    float realDt = SlowMotion::GetRealDelta();

    if (mShow)
        UpdateShow(realDt);
    else
        UpdateOrbit(realDt);

    ApplyPose();
}

void ViewDirector::UpdateOrbit(float realDt)
{
    // Two touches, or the right mouse button, turn the view; the first finger alone aims as before
    Vec2F centroid;
    float spread = 0.0f;
    int touches = 0;
    for (auto& cursor : o2Input.GetCursors())
    {
        if (!cursor.isPressed || cursor.id < 0)
            continue;

        centroid += cursor.position;
        touches++;
    }

    bool mouse = o2Input.IsRightMouseDown();
    bool active = orbitEnabled && mHasPivot && (touches >= 2 || mouse);

    if (touches >= 2)
    {
        centroid /= (float)touches;
        for (auto& cursor : o2Input.GetCursors())
        {
            if (cursor.isPressed && cursor.id >= 0)
                spread += (cursor.position - centroid).Length();
        }

        spread /= (float)touches;
    }
    else if (mouse)
        centroid = o2Input.GetCursorPos();

    if (active)
    {
        if (!mOrbiting)
        {
            mOrbiting = true;
            mLastCentroid = centroid;
            mLastSpread = spread;
            mOrbitYaw = mYaw;
            mOrbitPitch = mPitch;
            mOrbitZoom = mZoom;
        }

        // Screen pixels go down; dragging right turns the view to look at the castle from the right
        Vec2F move = centroid - mLastCentroid;
        mOrbitYaw = Math::Clamp(mOrbitYaw - move.x*orbitSpeed, -orbitYawLimit, orbitYawLimit);
        mOrbitPitch = Math::Clamp(mOrbitPitch + move.y*orbitSpeed, -orbitPitchDown, orbitPitchUp);

        if (touches >= 2 && mLastSpread > 10.0f && spread > 10.0f)
            mOrbitZoom = Math::Clamp(mOrbitZoom*(mLastSpread/spread), orbitZoomMin, 1.0f);

        mLastCentroid = centroid;
        mLastSpread = spread;

        float follow = Math::Min(1.0f, realDt*14.0f);
        mYaw = Math::Lerp(mYaw, mOrbitYaw, follow);
        mPitch = Math::Lerp(mPitch, mOrbitPitch, follow);
        mZoom = Math::Lerp(mZoom, mOrbitZoom, follow);
        return;
    }

    mOrbiting = false;

    float back = Math::Min(1.0f, realDt*orbitReturn);
    mYaw = Math::Lerp(mYaw, 0.0f, back);
    mPitch = Math::Lerp(mPitch, 0.0f, back);
    mZoom = Math::Lerp(mZoom, 1.0f, back);

    if (Math::Abs(mYaw) < 0.02f && Math::Abs(mPitch) < 0.02f && Math::Abs(mZoom - 1.0f) < 0.001f)
    {
        mYaw = 0.0f;
        mPitch = 0.0f;
        mZoom = 1.0f;
    }
}

void ViewDirector::UpdateShow(float realDt)
{
    mShowTime += realDt;
    float t = mShowTime/mShowLength;

    // In and out over the first and the last fifth, the swing goes on all the way; a fly-in only comes back
    float weight = mFlyIn ? 1.0f - Smooth(t) : Smooth(t/0.2f)*Smooth((1.0f - t)/0.2f);
    float swing = mFlyIn ? mShowSwing*weight : mShowSwing*(Smooth(t) - 0.5f)*2.0f;

    mYaw = swing*weight;
    mPitch = mShowRise*weight;
    mZoom = 1.0f - mShowCloser*weight;

    SlowMotion::Set(showKey, Math::Lerp(1.0f, mShowSlow, Math::Min(1.0f, weight*1.5f)));

    if (t >= 1.0f)
    {
        mShow = false;
        mYaw = 0.0f;
        mPitch = 0.0f;
        mZoom = 1.0f;
        SlowMotion::Set(showKey, 1.0f);
    }
}

void ViewDirector::ApplyPose()
{
    auto actor = GetActor();
    auto& transform = actor->transform;

    if (!mHasRest)
    {
        mRestPosition = transform->GetPosition();
        mRestRotation = transform->GetRotation();
        mHasRest = true;
    }

    if (!mHasPivot || (mYaw == 0.0f && mPitch == 0.0f && mZoom == 1.0f))
    {
        if (mPosed)
        {
            transform->SetPosition(mRestPosition);
            transform->SetRotation(mRestRotation);
            mPosed = false;
        }

        return;
    }

    mPosed = true;

    // The rest pose is the local one of the scene: it is put back first, then the turned pose is set in the world
    transform->SetPosition(mRestPosition);
    transform->SetRotation(mRestRotation);

    Vec3F restPosition = transform->GetWorldPosition();
    Quat  restRotation = transform->GetWorldRotation();

    Vec3F right = (restRotation*Vec3F(1.0f, 0.0f, 0.0f)).Normalized();
    Quat turn = Quat::FromAxisAngle(Vec3F(0.0f, 0.0f, 1.0f), Math::Deg2rad(mYaw))*
                Quat::FromAxisAngle(right, Math::Deg2rad(-mPitch));

    Vec3F offset = turn*(restPosition - mPivot)*mZoom;
    transform->SetWorldPosition(mPivot + offset);
    transform->SetWorldRotation((turn*restRotation).Normalized());
}
// --- META ---

DECLARE_CLASS(ViewDirector, ViewDirector);
// --- END META ---
