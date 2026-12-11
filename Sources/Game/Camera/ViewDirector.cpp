#include "o2/stdafx.h"
#include "Debug/PerfMeter.h"
#include "ViewDirector.h"

#include "Camera/SlowMotion.h"
#include "Physics/PhysicsUtils.h"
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

    float WrapAngle(float angle)
    {
        while (angle > Math::PI())
            angle -= Math::PI()*2.0f;

        while (angle < -Math::PI())
            angle += Math::PI()*2.0f;

        return angle;
    }

    CameraMath::Key MakeKey(float time, float a, float b, float c, float d)
    {
        CameraMath::Key key;
        key.time = time;
        key.values[0] = a;
        key.values[1] = b;
        key.values[2] = c;
        key.values[3] = d;
        return key;
    }

    const char* showKey = "show";
}

void ViewDirector::SetPivot(float x, float y, float z)
{
    mPivot = Vec3F(x, y, z);
    mHasPivot = true;
}

void ViewDirector::SetSite(float x, float y, float z, float width, float depth, float height)
{
    mSite = Vec3F(x, y, z);
    mSiteSize = Vec3F(Math::Max(width, 100.0f), Math::Max(depth, 100.0f), Math::Max(height, 50.0f));
    mHasSite = true;
}

void ViewDirector::PlayShow(float seconds, float swing, float closer, float rise, float slow)
{
    mMove = Move::Show;
    mTime = 0.0f;
    mLength = Math::Max(0.5f, seconds);
    mSpeed = 1.0f;
    mHurry = false;
    mSlow = slow;
    mOrbiting = false;

    // Yaw and pitch in degrees, the share of the distance, degrees added to the field of view
    int style = mShowCount++ % 3;
    if (style == 0)
    {
        // A sweep around the stage: it leaves to the side, drifts on across and comes back
        mKeys[0] = MakeKey(0.0f, 0.0f, 0.0f, 1.0f, 0.0f);
        mKeys[1] = MakeKey(0.26f, swing*0.32f, rise*0.75f, 1.0f - closer*0.8f, -2.0f);
        mKeys[2] = MakeKey(0.7f, swing*0.85f, rise, 1.0f - closer, -3.0f);
        mKeys[3] = MakeKey(1.0f, 0.0f, 0.0f, 1.0f, 0.0f);
        mKeysCount = 4;
    }
    else if (style == 1)
    {
        // A low dolly up to the stage, the view widening as it comes
        mKeys[0] = MakeKey(0.0f, 0.0f, 0.0f, 1.0f, 0.0f);
        mKeys[1] = MakeKey(0.3f, swing*0.12f, -rise*0.15f, 1.0f - closer*1.4f, 4.0f);
        mKeys[2] = MakeKey(0.72f, swing*0.24f, rise*0.25f, 1.0f - closer*1.65f, 7.0f);
        mKeys[3] = MakeKey(1.0f, 0.0f, 0.0f, 1.0f, 0.0f);
        mKeysCount = 4;
    }
    else
    {
        // A crane rising over the stage and looking down at it while it slowly turns
        mKeys[0] = MakeKey(0.0f, 0.0f, 0.0f, 1.0f, 0.0f);
        mKeys[1] = MakeKey(0.3f, swing*0.2f, rise*1.5f, 0.96f, -1.0f);
        mKeys[2] = MakeKey(0.72f, swing*0.45f, rise*2.1f, 0.9f, -2.0f);
        mKeys[3] = MakeKey(1.0f, 0.0f, 0.0f, 1.0f, 0.0f);
        mKeysCount = 4;
    }
}

void ViewDirector::PlayCrane(float seconds, float swing, float closer, float rise, float slow)
{
    mMove = Move::Show;
    mTime = 0.0f;
    mLength = Math::Max(0.5f, seconds);
    mSpeed = 1.0f;
    mHurry = false;
    mSlow = slow;
    mOrbiting = false;

    float rising = Math::Max(rise, 5.0f);
    mKeys[0] = MakeKey(0.0f, 0.0f, 0.0f, 1.0f, 0.0f);
    mKeys[1] = MakeKey(0.25f, swing*0.2f, rising*0.9f, 1.0f - closer*0.6f, -1.0f);
    mKeys[2] = MakeKey(0.75f, swing*0.4f, rising*1.2f, 1.0f - closer, -2.0f);
    mKeys[3] = MakeKey(1.0f, 0.0f, 0.0f, 1.0f, 0.0f);
    mKeysCount = 4;
}

void ViewDirector::PlayFlyIn(float seconds, float back, float rise, float swing)
{
    mMove = Move::FlyIn;
    mTime = 0.0f;
    mLength = Math::Max(0.5f, seconds);
    mSpeed = 1.0f;
    mHurry = false;
    mSlow = 1.0f;
    mOrbiting = false;
    mYaw = mPitch = 0.0f;
    mZoom = 1.0f;

    mFlySwing = Math::Deg2rad(swing);
    mFlyBack = Math::Max(back, 0.3f);
    mFlyRise = Math::Deg2rad(Math::Clamp(rise, 5.0f, 75.0f));
}

void ViewDirector::PlayTravel(float seconds, float rise, float lookX, float lookY, float lookZ)
{
    mMove = Move::Travel;
    mTime = 0.0f;
    mLength = Math::Max(0.3f, seconds);
    mSpeed = 1.0f;
    mHurry = false;
    mSlow = 1.0f;
    mOrbiting = false;
    mTravelRise = rise;
    mTravelLook = Vec3F(lookX, lookY, lookZ);
}

void ViewDirector::StopShow()
{
    mMove = Move::None;
    SlowMotion::Set(showKey, 1.0f);
}

void ViewDirector::Hurry()
{
    if (mMove == Move::None)
        return;

    if (!mHurry)
    {
        mHurry = true;
        return;
    }

    mTime = mLength;
    EndMove();
}

bool ViewDirector::IsHurried() const
{
    return mMove != Move::None && mHurry;
}

bool ViewDirector::IsShowPlaying() const
{
    return mMove != Move::None;
}

bool ViewDirector::IsFlyingIn() const
{
    return mMove == Move::FlyIn;
}

bool ViewDirector::IsOrbiting() const
{
    return mOrbiting;
}

bool ViewDirector::IsAway() const
{
    return mMove != Move::None || mOrbiting || Math::Abs(mYaw) > 0.05f || Math::Abs(mPitch) > 0.05f ||
        Math::Abs(mZoom - 1.0f) > 0.002f;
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
    PerfMeter::Scope perfScope("camera");
    SlowMotion::Update();
    float realDt = SlowMotion::GetRealDelta();

    if (mMove != Move::None)
        UpdateMove(realDt);
    else
        UpdateOrbit(realDt);

    ApplyPose(realDt);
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

void ViewDirector::UpdateMove(float realDt)
{
    // Hurried by a tap (Hurry): the pace grows within a few frames, so the view does not jump
    float pace = mHurry ? Math::Max(1.0f, (mLength - mTime)/Math::Max(hurrySeconds, 0.05f)) : 1.0f;
    mSpeed = Math::Max(mSpeed, Math::Lerp(mSpeed, pace, Math::Min(1.0f, realDt*10.0f)));
    mTime += realDt*mSpeed;

    if (mMove == Move::Show)
    {
        float t = mTime/mLength;
        float weight = CameraMath::SmootherStep(t/0.2f)*CameraMath::SmootherStep((1.0f - t)/0.25f);
        SlowMotion::Set(showKey, Math::Lerp(1.0f, mSlow, weight));
    }

    if (mTime >= mLength)
        EndMove();
}

void ViewDirector::EndMove()
{
    if (mMove == Move::Show)
        SlowMotion::Set(showKey, 1.0f);

    mMove = Move::None;
}

Vec3F ViewDirector::RestLook(const Vec3F& restEye, const Quat& restRotation) const
{
    Vec3F forward = restRotation*Vec3F(0.0f, 0.0f, -1.0f);
    float distance = mHasPivot ? Math::Max((mPivot - restEye).Length(), 500.0f) : 2000.0f;
    return restEye + forward*distance;
}

void ViewDirector::KeepAboveGround(Vec3F& eye) const
{
    auto ground = castle.Get();
    if (!ground)
        return;

    float floor = ground->GetGroundHeight(eye.x, eye.y) + clearance;
    if (eye.z < floor)
        eye.z = floor;
}

// Whether a piece of the castle, a rock or a hill stands between the eye and the point it looks at; the last quarter
// of the way is the stage itself and is not looked at
bool ViewDirector::IsBlocked(const Vec3F& eye, const Vec3F& look) const
{
    b3WorldId world = o2Physics3D.GetWorldId();
    if (!b3World_IsValid(world))
        return false;

    b3QueryFilter filter = b3DefaultQueryFilter();
    filter.maskBits = PhysicsLayers::All & ~(PhysicsLayers::Projectile | PhysicsLayers::Debris);

    // From the open air before the stage towards the eye: a ray from inside a wall would not see that wall
    Vec3F from = look + (eye - look)*0.25f;
    Vec3F way = (eye - from)*1.08f;
    return b3World_CastRayClosest(world, PhysicsUtils::ToPhysics(from), PhysicsUtils::VectorToPhysics(way), filter).hit;
}

// Whether the camera in the pose it has now does not see the stage
bool ViewDirector::NeedsLift() const
{
    // Without the look around the camera belongs to someone else - a shot it follows, a screen over it
    if (!mHasPivot || mPosed || clearSteps <= 0 || !orbitEnabled)
        return false;

    auto& transform = GetActor()->transform;
    Vec3F eye = transform->GetWorldPosition();
    Vec3F forward = transform->GetWorldRotation()*Vec3F(0.0f, 0.0f, -1.0f);
    return IsBlocked(eye, eye + forward*Math::Max((mPivot - eye).Length(), 300.0f));
}

// The height the eye has to rise by to see the point over what is in the way
float ViewDirector::LiftToSee(const Vec3F& eye, const Vec3F& look) const
{
    for (int step = 0; step <= clearSteps; step++)
    {
        float lift = clearStep*(float)step;
        if (!IsBlocked(eye + Vec3F(0.0f, 0.0f, lift), look))
            return lift;
    }

    return clearStep*(float)clearSteps;
}

// The camera rises in steps until it sees the stage over what is in the way, and comes back down once it is gone;
// a moving camera looks a little ahead of its way, so it rises before it gets there. It keeps looking at the same point
void ViewDirector::SeeOver(Vec3F& eye, Quat& rotation, float realDt)
{
    Vec3F forward = rotation*Vec3F(0.0f, 0.0f, -1.0f);
    Vec3F look = eye + forward*Math::Max((mPivot - eye).Length(), 300.0f);

    float wanted = 0.0f;
    if (mHasPivot && clearSteps > 0 && (orbitEnabled || mMove != Move::None))
    {
        wanted = LiftToSee(eye, look);
        if (mHasLastEye && realDt > 0.0001f)
        {
            Vec3F ahead = eye + (eye - mLastEye)*(0.35f/realDt);
            if ((ahead - eye).SqrLength() > 100.0f)
                wanted = Math::Max(wanted, LiftToSee(ahead, look));
        }
    }

    mLastEye = eye;
    mHasLastEye = true;

    Vec3F lift(0.0f, 0.0f, mLift);
    Vec3F speed(0.0f, 0.0f, mLiftSpeed);
    CameraMath::SmoothDamp(lift, speed, Vec3F(0.0f, 0.0f, wanted), Math::Max(clearTime, 0.01f), realDt);
    mLift = lift.z < 0.5f && wanted == 0.0f ? 0.0f : lift.z;
    mLiftSpeed = mLift > 0.0f ? speed.z : 0.0f;
    if (mLift <= 0.0f)
        return;

    eye.z += mLift;
    rotation = CameraMath::LookAt(eye, look);
}

// The show turns the rest pose around the pivot: the stage keeps its place in the frame while the view flies around it
bool ViewDirector::PoseShow(const Vec3F& restEye, const Quat& restRotation, float t, Vec3F& eye, Quat& rotation,
                            float& fov) const
{
    if (!mHasPivot)
        return false;

    float values[4];
    CameraMath::EvaluatePath(mKeys, mKeysCount, t, values, 4);

    Vec3F right = (restRotation*Vec3F(1.0f, 0.0f, 0.0f)).Normalized();
    Quat turn = Quat::FromAxisAngle(Vec3F(0.0f, 0.0f, 1.0f), Math::Deg2rad(values[0]))*
                Quat::FromAxisAngle(right, Math::Deg2rad(-values[1]));

    eye = mPivot + turn*(restEye - mPivot)*Math::Max(values[2], 0.2f);
    rotation = (turn*restRotation).Normalized();
    fov = values[3];
    return true;
}

// The fly-in goes around the middle of the site by its heading, radius and height, looking from the site to the
// stage in play, and lands in the rest pose over its last third
void ViewDirector::PoseFlyIn(const Vec3F& restEye, const Quat& restRotation, float t, Vec3F& eye, Quat& rotation,
                             float& fov) const
{
    Vec3F site = mHasSite ? mSite : (mHasPivot ? Vec3F(mPivot.x, mPivot.y, 0.0f) : restEye + Vec3F(0.0f, 2500.0f, -300.0f));
    Vec3F size = mHasSite ? mSiteSize : Vec3F(1000.0f, 1000.0f, 500.0f);
    float siteRadius = std::sqrt(size.x*size.x + size.y*size.y)*0.5f;

    Vec3F fromSite = restEye - site;
    float restHeading = CameraMath::Heading(Vec3F(fromSite.x, fromSite.y, 0.0f));
    float restRadius = Vec2F(fromSite.x, fromSite.y).Length();

    float swing = mFlySwing;
    float startRadius = Math::Max(siteRadius*mFlyBack + 900.0f, restRadius*0.9f);
    float startHeight = site.z + size.z*0.5f + startRadius*std::tan(mFlyRise);
    float restHeight = restEye.z;

    CameraMath::Key keys[4];
    keys[0] = MakeKey(0.0f, restHeading + swing, startRadius, startHeight, flyInFov);
    keys[1] = MakeKey(0.38f, restHeading + swing*0.62f, Math::Lerp(startRadius, restRadius, 0.35f),
                      Math::Lerp(startHeight, restHeight, 0.4f), flyInFov*0.7f);
    keys[2] = MakeKey(0.72f, restHeading + swing*0.18f, Math::Lerp(startRadius, restRadius, 0.82f),
                      Math::Lerp(startHeight, restHeight, 0.85f) + size.z*0.15f, flyInFov*0.2f);
    keys[3] = MakeKey(1.0f, restHeading, restRadius, restHeight, 0.0f);

    float values[4];
    CameraMath::EvaluatePath(keys, 4, t, values, 4);

    Vec3F path(site.x + std::sin(values[0])*values[1], site.y + std::cos(values[0])*values[1], values[2]);
    Vec3F siteLook = site + Vec3F(0.0f, 0.0f, size.z*0.35f);
    Vec3F look = Math::Lerp(siteLook, RestLook(restEye, restRotation), CameraMath::SmootherStep((t - 0.15f)/0.75f));

    float land = CameraMath::SmootherStep((t - 0.7f)/0.3f);
    eye = Math::Lerp(path, restEye, land);
    rotation = Quat::Slerp(CameraMath::LookAt(eye, look), restRotation, land);
    fov = values[3];
}

// The travel rises over the way while the parents carry the rest pose to the next stage, looking ahead at it
void ViewDirector::PoseTravel(const Vec3F& restEye, const Quat& restRotation, float t, Vec3F& eye, Quat& rotation,
                              float& fov) const
{
    float bump = CameraMath::Bump(t);
    Vec3F forward = restRotation*Vec3F(0.0f, 0.0f, -1.0f);
    Vec3F flat = Vec3F(forward.x, forward.y, 0.0f);
    flat = flat.SqrLength() > 0.0001f ? flat.Normalized() : Vec3F(0.0f, 1.0f, 0.0f);

    eye = restEye + Vec3F(0.0f, 0.0f, mTravelRise*bump) - flat*(mTravelRise*0.3f*bump);
    Vec3F look = Math::Lerp(RestLook(restEye, restRotation), mTravelLook, CameraMath::SmootherStep(bump*1.25f)*0.85f);
    rotation = Quat::Slerp(restRotation, CameraMath::LookAt(eye, look), CameraMath::SmootherStep(bump*2.0f));
    fov = travelFov*bump;
}

void ViewDirector::ApplyPose(float realDt)
{
    auto actor = GetActor();
    auto& transform = actor->transform;
    auto camera = DynamicCast<CameraActor>(actor);

    if (!mHasRest)
    {
        mRestPosition = transform->GetPosition();
        mRestRotation = transform->GetRotation();
        mHasRest = true;
    }

    if (camera && mBaseFov <= 0.0f)
        mBaseFov = camera->GetFov();

    bool orbited = mHasPivot && (mYaw != 0.0f || mPitch != 0.0f || mZoom != 1.0f);
    bool settled = Math::Abs(mRoll) < 0.0005f && Math::Abs(mFovShift) < 0.01f && mLift <= 0.0f && !NeedsLift();
    if (mMove == Move::None && !orbited && settled)
    {
        if (mPosed)
        {
            transform->SetPosition(mRestPosition);
            transform->SetRotation(mRestRotation);
            if (camera && mBaseFov > 0.0f)
                camera->SetPerspective(mBaseFov, camera->GetNearClip(), camera->GetFarClip());

            mPosed = false;
        }

        mRoll = 0.0f;
        mFovShift = 0.0f;
        mHasHeading = false;
        mHasLastEye = false;
        return;
    }

    mPosed = true;

    // The rest pose is the local one of the scene: it is put back first, then the moved pose is set in the world
    transform->SetPosition(mRestPosition);
    transform->SetRotation(mRestRotation);

    Vec3F restEye = transform->GetWorldPosition();
    Quat  restRotation = transform->GetWorldRotation();

    Vec3F eye = restEye;
    Quat rotation = restRotation;
    float fov = 0.0f;
    float t = Math::Clamp01(mTime/Math::Max(mLength, 0.001f));

    if (mMove == Move::Show)
        PoseShow(restEye, restRotation, t, eye, rotation, fov);
    else if (mMove == Move::FlyIn)
        PoseFlyIn(restEye, restRotation, t, eye, rotation, fov);
    else if (mMove == Move::Travel)
        PoseTravel(restEye, restRotation, t, eye, rotation, fov);
    else if (orbited)
    {
        Vec3F right = (restRotation*Vec3F(1.0f, 0.0f, 0.0f)).Normalized();
        Quat turn = Quat::FromAxisAngle(Vec3F(0.0f, 0.0f, 1.0f), Math::Deg2rad(mYaw))*
                    Quat::FromAxisAngle(right, Math::Deg2rad(-mPitch));

        eye = mPivot + turn*(restEye - mPivot)*mZoom;
        rotation = (turn*restRotation).Normalized();
    }

    if (mMove != Move::None)
        KeepAboveGround(eye);

    SeeOver(eye, rotation, realDt);

    // The view stays level: no roll in the turns
    mRoll = 0.0f;
    mHasHeading = false;

    mFovShift = mMove != Move::None ? fov : Math::Lerp(mFovShift, 0.0f, Math::Min(1.0f, realDt*6.0f));
    if (camera && mBaseFov > 0.0f)
        camera->SetPerspective(mBaseFov + Math::Deg2rad(mFovShift), camera->GetNearClip(), camera->GetFarClip());

    transform->SetWorldPosition(eye);
    transform->SetWorldRotation(rotation.Normalized());
}
// --- META ---

DECLARE_CLASS(ViewDirector, ViewDirector);
// --- END META ---
