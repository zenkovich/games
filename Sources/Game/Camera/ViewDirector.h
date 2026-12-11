#pragma once

#include "Camera/CameraMath.h"
#include "Castle/Castle.h"
#include "o2/Scene/CameraActor.h"
#include "o2/Scene/Component.h"
#include "o2/Scene/ComponentLinkRef.h"

using namespace o2;

// Moves the 3D camera off its scene pose and back: look-around, fly-in, travel and slow-motion show; stays above ground
class ViewDirector: public Component
{
public:
    bool  orbitEnabled = true;     // Touch/mouse look-around; off = free cam @SERIALIZABLE @EDITOR_PROPERTY @SCRIPTABLE
    float orbitYawLimit = 38.0f;   // Max look-around turn to either side, degrees @SERIALIZABLE @EDITOR_PROPERTY
    float orbitPitchUp = 22.0f;    // Degrees it rises above the battery at most @SERIALIZABLE @EDITOR_PROPERTY
    float orbitPitchDown = 6.0f;   // Degrees it sinks at most @SERIALIZABLE @EDITOR_PROPERTY
    float orbitSpeed = 0.18f;      // Degrees per pixel of the fingers' move @SERIALIZABLE @EDITOR_PROPERTY
    float orbitZoomMin = 0.7f;     // Closest pinch zoom, share of the distance @SERIALIZABLE @EDITOR_PROPERTY
    float orbitReturn = 4.0f;      // Return speed once the fingers are off, per second @SERIALIZABLE @EDITOR_PROPERTY

    float flyInFov = 9.0f;         // Degrees wider at the fly-in start @SERIALIZABLE @EDITOR_PROPERTY
    float travelFov = 5.0f;        // ... in the middle of a travel @SERIALIZABLE @EDITOR_PROPERTY
    float hurrySeconds = 0.55f;    // A hurried fly-in, show or travel takes this long @SERIALIZABLE @EDITOR_PROPERTY
    float clearance = 140.0f;      // Minimum height above the ground away from rest @SERIALIZABLE @EDITOR_PROPERTY
    float clearStep = 200.0f;      // Rise step to see over obstacles to the stage @SERIALIZABLE @EDITOR_PROPERTY
    int   clearSteps = 6;          // ... at most @SERIALIZABLE @EDITOR_PROPERTY
    float clearTime = 0.3f;        // Real seconds the rise eases over @SERIALIZABLE @EDITOR_PROPERTY

    LinkRef<Castle> castle;        // Its ground keeps the camera above it @SERIALIZABLE @EDITOR_PROPERTY

public:
    // Sets the point the look around and the show turn around: the middle of the barrier in play @SCRIPTABLE
    void SetPivot(float x, float y, float z);

    // Sets the box of the site the fly-in sweeps around: middle on the ground, width (X), depth (Y), height @SCRIPTABLE
    void SetSite(float x, float y, float z, float width, float depth, float height);

    // Slow-motion shot around the pivot, then back to rest: swing/rise degrees, closer share of distance @SCRIPTABLE
    void PlayShow(float seconds, float swing, float closer, float rise, float slow);

    // PlayShow as a crane every time: rises by the degrees, stands back by -closer of the distance @SCRIPTABLE
    void PlayCrane(float seconds, float swing, float closer, float rise, float slow);

    // Sweeps in from `back` site sizes away, risen and swung, to the rest pose; a press hurries it @SCRIPTABLE
    void PlayFlyIn(float seconds, float back, float rise, float swing);

    // Flies the camera while its parents travel to the next stage: rises, looks at the point, settles @SCRIPTABLE
    void PlayTravel(float seconds, float rise, float lookX, float lookY, float lookZ);

    // Ends the show at once and gives the normal speed back @SCRIPTABLE
    void StopShow();

    // Tap through a fly-in, show or travel: the first tap hurries it, the second skips the rest @SCRIPTABLE
    void Hurry();

    // Returns true while the fly-in, the show or the travel is hurried @SCRIPTABLE
    bool IsHurried() const;

    // Returns true while a show, a fly-in or a travel plays @SCRIPTABLE
    bool IsShowPlaying() const;

    // Returns true while the fly-in plays @SCRIPTABLE
    bool IsFlyingIn() const;

    // Returns true while the fingers look around @SCRIPTABLE
    bool IsOrbiting() const;

    // Returns true while the view is away from its rest pose: looked around, showing or coming back @SCRIPTABLE
    bool IsAway() const;

    // Asks the whole game to run at the speed under the key; 1 takes the request back @SCRIPTABLE
    void SetSlowMotion(const String& key, float scale);

    // Returns the real duration of the last frame, seconds: screen animations ignore slow motion @SCRIPTABLE
    float GetRealDelta() const;

    // Stops the camera drawing and starts it again: a screen covers the whole view @SCRIPTABLE
    void SetDrawn(bool drawn);

    // Returns where the world point is on the screen, -1..1 from left to right; aspect = width / height @SCRIPTABLE
    float ProjectX(float x, float y, float z, float aspect) const;

    // Returns where the world point is on the screen, -1..1 from bottom to top @SCRIPTABLE
    float ProjectY(float x, float y, float z, float aspect) const;

    SERIALIZABLE(ViewDirector);
    CLONEABLE_REF(ViewDirector);

private:
    enum class Move { None, Show, FlyIn, Travel };

    Vec3F mPivot;
    bool  mHasPivot = false;
    Vec3F mSite;
    Vec3F mSiteSize = Vec3F(1000.0f, 1000.0f, 500.0f);
    bool  mHasSite = false;

    float mYaw = 0.0f;   // Degrees of the current turn around the pivot by the fingers
    float mPitch = 0.0f;
    float mZoom = 1.0f;
    bool  mOrbiting = false;
    Vec2F mLastCentroid;
    float mLastSpread = 0.0f;
    float mOrbitYaw = 0.0f; // Where the fingers turned the view to
    float mOrbitPitch = 0.0f;
    float mOrbitZoom = 1.0f;

    Move  mMove = Move::None;
    float mTime = 0.0f;     // Real seconds of the move played
    float mLength = 3.0f;
    float mSpeed = 1.0f;    // Pace of the move: above 1 when hurried
    bool  mHurry = false;
    float mSlow = 1.0f;
    int   mShowCount = 0;
    CameraMath::Key mKeys[4]; // Of the show: yaw and pitch in degrees, share of the distance, degrees of the view
    int   mKeysCount = 0;
    float mFlySwing = 0.0f;   // Radians the fly-in starts turned around the site by
    float mFlyBack = 1.0f;    // ... times the size of the site away
    float mFlyRise = 0.5f;    // ... risen by the radians over the site
    float mTravelRise = 0.0f;
    Vec3F mTravelLook;

    float mLift = 0.0f;       // Height the camera has risen by to see over what is in the way
    float mLiftSpeed = 0.0f;
    Vec3F mLastEye;           // Where the eye was in the last frame before the rise: the rise looks ahead of its way
    bool  mHasLastEye = false;
    float mFovShift = 0.0f;   // Degrees added to the field of view now
    float mBaseFov = 0.0f;    // The field of view of the scene
    bool  mPosed = false;     // The local pose differs from the rest one
    bool  mHasRest = false;
    bool  mDrawn = true;
    Ref<RenderPipeline> mPipeline;   // The camera's own, kept while it does not draw
    SceneLayersList     mDrawLayers;
    Vec3F mRestPosition;  // Local pose of the camera in the scene
    Quat  mRestRotation;

private:
    void OnUpdate(float dt) override;

    void UpdateOrbit(float realDt);
    void UpdateMove(float realDt);
    void ApplyPose(float realDt);
    void EndMove();
    // Turns the rest pose around the pivot, the stage keeping its place in the frame
    bool PoseShow(const Vec3F& restEye, const Quat& restRotation, float t, Vec3F& eye, Quat& rotation,
                  float& fov) const;
    // Goes around the middle of the site looking at the stage, lands in the rest pose over the last third
    void PoseFlyIn(const Vec3F& restEye, const Quat& restRotation, float t, Vec3F& eye, Quat& rotation,
                   float& fov) const;
    // Rises over the way while the parents carry the rest pose to the next stage, looking ahead at it
    void PoseTravel(const Vec3F& restEye, const Quat& restRotation, float t, Vec3F& eye, Quat& rotation,
                    float& fov) const;
    Vec3F RestLook(const Vec3F& restEye, const Quat& restRotation) const;
    void KeepAboveGround(Vec3F& eye) const;
    // Whether something stands between the eye and the point; the last quarter of the way (the stage) is not checked
    bool IsBlocked(const Vec3F& eye, const Vec3F& look) const;
    // The height the eye has to rise by to see the point over what is in the way
    float LiftToSee(const Vec3F& eye, const Vec3F& look) const;
    // Whether the camera in its current pose does not see the stage
    bool NeedsLift() const;
    // Rises in steps until the stage is seen and comes back down once clear; looks ahead of its way
    void SeeOver(Vec3F& eye, Quat& rotation, float realDt);
    Vec3F ToCameraSpace(const Vec3F& world) const;

    REF_COUNTERABLE_IMPL(Component);
};
// --- META ---

CLASS_BASES_META(ViewDirector)
{
    BASE_CLASS(Component);
}
END_META;
CLASS_FIELDS_META(ViewDirector)
{
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SCRIPTABLE_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(true).NAME(orbitEnabled);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(38.0f).NAME(orbitYawLimit);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(22.0f).NAME(orbitPitchUp);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(6.0f).NAME(orbitPitchDown);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.18f).NAME(orbitSpeed);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.7f).NAME(orbitZoomMin);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(4.0f).NAME(orbitReturn);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(9.0f).NAME(flyInFov);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(5.0f).NAME(travelFov);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.55f).NAME(hurrySeconds);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(140.0f).NAME(clearance);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(200.0f).NAME(clearStep);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(6).NAME(clearSteps);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.3f).NAME(clearTime);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().NAME(castle);
    FIELD().PRIVATE().NAME(mPivot);
    FIELD().PRIVATE().DEFAULT_VALUE(false).NAME(mHasPivot);
    FIELD().PRIVATE().NAME(mSite);
    FIELD().PRIVATE().DEFAULT_VALUE(Vec3F(1000.0f, 1000.0f, 500.0f)).NAME(mSiteSize);
    FIELD().PRIVATE().DEFAULT_VALUE(false).NAME(mHasSite);
    FIELD().PRIVATE().DEFAULT_VALUE(0.0f).NAME(mYaw);
    FIELD().PRIVATE().DEFAULT_VALUE(0.0f).NAME(mPitch);
    FIELD().PRIVATE().DEFAULT_VALUE(1.0f).NAME(mZoom);
    FIELD().PRIVATE().DEFAULT_VALUE(false).NAME(mOrbiting);
    FIELD().PRIVATE().NAME(mLastCentroid);
    FIELD().PRIVATE().DEFAULT_VALUE(0.0f).NAME(mLastSpread);
    FIELD().PRIVATE().DEFAULT_VALUE(0.0f).NAME(mOrbitYaw);
    FIELD().PRIVATE().DEFAULT_VALUE(0.0f).NAME(mOrbitPitch);
    FIELD().PRIVATE().DEFAULT_VALUE(1.0f).NAME(mOrbitZoom);
    FIELD().PRIVATE().DEFAULT_VALUE(Move::None).NAME(mMove);
    FIELD().PRIVATE().DEFAULT_VALUE(0.0f).NAME(mTime);
    FIELD().PRIVATE().DEFAULT_VALUE(3.0f).NAME(mLength);
    FIELD().PRIVATE().DEFAULT_VALUE(1.0f).NAME(mSpeed);
    FIELD().PRIVATE().DEFAULT_VALUE(false).NAME(mHurry);
    FIELD().PRIVATE().DEFAULT_VALUE(1.0f).NAME(mSlow);
    FIELD().PRIVATE().DEFAULT_VALUE(0).NAME(mShowCount);
    FIELD().PRIVATE().NAME(mKeys);
    FIELD().PRIVATE().DEFAULT_VALUE(0).NAME(mKeysCount);
    FIELD().PRIVATE().DEFAULT_VALUE(0.0f).NAME(mFlySwing);
    FIELD().PRIVATE().DEFAULT_VALUE(1.0f).NAME(mFlyBack);
    FIELD().PRIVATE().DEFAULT_VALUE(0.5f).NAME(mFlyRise);
    FIELD().PRIVATE().DEFAULT_VALUE(0.0f).NAME(mTravelRise);
    FIELD().PRIVATE().NAME(mTravelLook);
    FIELD().PRIVATE().DEFAULT_VALUE(0.0f).NAME(mLift);
    FIELD().PRIVATE().DEFAULT_VALUE(0.0f).NAME(mLiftSpeed);
    FIELD().PRIVATE().NAME(mLastEye);
    FIELD().PRIVATE().DEFAULT_VALUE(false).NAME(mHasLastEye);
    FIELD().PRIVATE().DEFAULT_VALUE(0.0f).NAME(mFovShift);
    FIELD().PRIVATE().DEFAULT_VALUE(0.0f).NAME(mBaseFov);
    FIELD().PRIVATE().DEFAULT_VALUE(false).NAME(mPosed);
    FIELD().PRIVATE().DEFAULT_VALUE(false).NAME(mHasRest);
    FIELD().PRIVATE().DEFAULT_VALUE(true).NAME(mDrawn);
    FIELD().PRIVATE().NAME(mPipeline);
    FIELD().PRIVATE().NAME(mDrawLayers);
    FIELD().PRIVATE().NAME(mRestPosition);
    FIELD().PRIVATE().NAME(mRestRotation);
}
END_META;
CLASS_METHODS_META(ViewDirector)
{

    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(void, SetPivot, float, float, float);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(void, SetSite, float, float, float, float, float, float);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(void, PlayShow, float, float, float, float, float);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(void, PlayCrane, float, float, float, float, float);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(void, PlayFlyIn, float, float, float, float);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(void, PlayTravel, float, float, float, float, float);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(void, StopShow);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(void, Hurry);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(bool, IsHurried);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(bool, IsShowPlaying);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(bool, IsFlyingIn);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(bool, IsOrbiting);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(bool, IsAway);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(void, SetSlowMotion, const String&, float);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(float, GetRealDelta);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(void, SetDrawn, bool);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(float, ProjectX, float, float, float, float);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(float, ProjectY, float, float, float, float);
    FUNCTION().PRIVATE().SIGNATURE(void, OnUpdate, float);
    FUNCTION().PRIVATE().SIGNATURE(void, UpdateOrbit, float);
    FUNCTION().PRIVATE().SIGNATURE(void, UpdateMove, float);
    FUNCTION().PRIVATE().SIGNATURE(void, ApplyPose, float);
    FUNCTION().PRIVATE().SIGNATURE(void, EndMove);
    FUNCTION().PRIVATE().SIGNATURE(bool, PoseShow, const Vec3F&, const Quat&, float, Vec3F&, Quat&, float&);
    FUNCTION().PRIVATE().SIGNATURE(void, PoseFlyIn, const Vec3F&, const Quat&, float, Vec3F&, Quat&, float&);
    FUNCTION().PRIVATE().SIGNATURE(void, PoseTravel, const Vec3F&, const Quat&, float, Vec3F&, Quat&, float&);
    FUNCTION().PRIVATE().SIGNATURE(Vec3F, RestLook, const Vec3F&, const Quat&);
    FUNCTION().PRIVATE().SIGNATURE(void, KeepAboveGround, Vec3F&);
    FUNCTION().PRIVATE().SIGNATURE(bool, IsBlocked, const Vec3F&, const Vec3F&);
    FUNCTION().PRIVATE().SIGNATURE(float, LiftToSee, const Vec3F&, const Vec3F&);
    FUNCTION().PRIVATE().SIGNATURE(bool, NeedsLift);
    FUNCTION().PRIVATE().SIGNATURE(void, SeeOver, Vec3F&, Quat&, float);
    FUNCTION().PRIVATE().SIGNATURE(Vec3F, ToCameraSpace, const Vec3F&);
}
END_META;
// --- END META ---
