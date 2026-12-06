#pragma once

#include "o2/Scene/CameraActor.h"
#include "o2/Scene/Component.h"

using namespace o2;

// Turns the 3D camera away from the pose its parents give it, and back: two fingers held on the screen (or the right
// mouse button) look around the castle a little, the show of a collapse flies the camera around it in slow motion.
// Lives on the camera actor; with nothing to show it keeps the local pose it has in the scene
class ViewDirector: public Component
{
public:
    bool  orbitEnabled = true;     // Two fingers or the right mouse button look around @SERIALIZABLE @EDITOR_PROPERTY @SCRIPTABLE
    float orbitYawLimit = 38.0f;   // Degrees the look around turns at most to either side @SERIALIZABLE @EDITOR_PROPERTY
    float orbitPitchUp = 22.0f;    // Degrees it rises above the battery at most @SERIALIZABLE @EDITOR_PROPERTY
    float orbitPitchDown = 6.0f;   // Degrees it sinks at most @SERIALIZABLE @EDITOR_PROPERTY
    float orbitSpeed = 0.18f;      // Degrees per pixel of the fingers' move @SERIALIZABLE @EDITOR_PROPERTY
    float orbitZoomMin = 0.7f;     // The pinch brings the camera this close at most, share of the distance @SERIALIZABLE @EDITOR_PROPERTY
    float orbitReturn = 4.0f;      // How fast the view comes back once the fingers are off, per second @SERIALIZABLE @EDITOR_PROPERTY

public:
    // Sets the point the look around and the show turn around: the middle of the barrier in play @SCRIPTABLE
    void SetPivot(float x, float y, float z);

    // Flies the camera around the pivot in slow motion for the real seconds: it swings by the degrees, comes closer by
    // the share and rises by the degrees, and comes back; slow is the speed of the game meanwhile @SCRIPTABLE
    void PlayShow(float seconds, float swing, float closer, float rise, float slow);

    // Brings the camera in from afar to its rest pose over the real seconds: from back times farther, risen by the
    // degrees and swung by the degrees @SCRIPTABLE
    void PlayFlyIn(float seconds, float back, float rise, float swing);

    // Ends the show at once and gives the normal speed back @SCRIPTABLE
    void StopShow();

    // Returns true while the show plays @SCRIPTABLE
    bool IsShowPlaying() const;

    // Returns true while the fingers look around @SCRIPTABLE
    bool IsOrbiting() const;

    // Returns true while the view is away from its rest pose: looked around, showing or coming back @SCRIPTABLE
    bool IsAway() const;

    // Asks the whole game to run at the speed under the key; 1 takes the request back @SCRIPTABLE
    void SetSlowMotion(const String& key, float scale);

    // Returns the real duration of the last frame, seconds: the animations of the screen go on in slow motion @SCRIPTABLE
    float GetRealDelta() const;

    // Stops the camera drawing and starts it again: a screen covers the whole view @SCRIPTABLE
    void SetDrawn(bool drawn);

    // Returns where the world point is on the screen, -1..1 from left to right; aspect is the width to height of the
    // screen @SCRIPTABLE
    float ProjectX(float x, float y, float z, float aspect) const;

    // Returns where the world point is on the screen, -1..1 from bottom to top @SCRIPTABLE
    float ProjectY(float x, float y, float z, float aspect) const;

    SERIALIZABLE(ViewDirector);
    CLONEABLE_REF(ViewDirector);

private:
    Vec3F mPivot;
    bool  mHasPivot = false;

    float mYaw = 0.0f;   // Degrees of the current turn around the pivot
    float mPitch = 0.0f;
    float mZoom = 1.0f;
    bool  mOrbiting = false;
    Vec2F mLastCentroid;
    float mLastSpread = 0.0f;
    float mOrbitYaw = 0.0f; // Where the fingers turned the view to
    float mOrbitPitch = 0.0f;
    float mOrbitZoom = 1.0f;

    bool  mShow = false;
    float mShowTime = 0.0f;
    float mShowLength = 3.0f;
    float mShowSwing = 60.0f;
    float mShowCloser = 0.3f;
    float mShowRise = 10.0f;
    float mShowSlow = 0.3f;
    bool  mFlyIn = false;

    bool  mPosed = false; // The local pose differs from the rest one
    bool  mHasRest = false;
    bool  mDrawn = true;
    Ref<RenderPipeline> mPipeline;   // The camera's own, kept while it does not draw
    SceneLayersList     mDrawLayers;
    Vec3F mRestPosition;  // Local pose of the camera in the scene
    Quat  mRestRotation;

private:
    void OnUpdate(float dt) override;

    void UpdateOrbit(float realDt);
    void UpdateShow(float realDt);
    void ApplyPose();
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
    FIELD().PRIVATE().NAME(mPivot);
    FIELD().PRIVATE().DEFAULT_VALUE(false).NAME(mHasPivot);
    FIELD().PRIVATE().DEFAULT_VALUE(0.0f).NAME(mYaw);
    FIELD().PRIVATE().DEFAULT_VALUE(0.0f).NAME(mPitch);
    FIELD().PRIVATE().DEFAULT_VALUE(1.0f).NAME(mZoom);
    FIELD().PRIVATE().DEFAULT_VALUE(false).NAME(mOrbiting);
    FIELD().PRIVATE().NAME(mLastCentroid);
    FIELD().PRIVATE().DEFAULT_VALUE(0.0f).NAME(mLastSpread);
    FIELD().PRIVATE().DEFAULT_VALUE(0.0f).NAME(mOrbitYaw);
    FIELD().PRIVATE().DEFAULT_VALUE(0.0f).NAME(mOrbitPitch);
    FIELD().PRIVATE().DEFAULT_VALUE(1.0f).NAME(mOrbitZoom);
    FIELD().PRIVATE().DEFAULT_VALUE(false).NAME(mShow);
    FIELD().PRIVATE().DEFAULT_VALUE(0.0f).NAME(mShowTime);
    FIELD().PRIVATE().DEFAULT_VALUE(3.0f).NAME(mShowLength);
    FIELD().PRIVATE().DEFAULT_VALUE(60.0f).NAME(mShowSwing);
    FIELD().PRIVATE().DEFAULT_VALUE(0.3f).NAME(mShowCloser);
    FIELD().PRIVATE().DEFAULT_VALUE(10.0f).NAME(mShowRise);
    FIELD().PRIVATE().DEFAULT_VALUE(0.3f).NAME(mShowSlow);
    FIELD().PRIVATE().DEFAULT_VALUE(false).NAME(mFlyIn);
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
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(void, PlayShow, float, float, float, float, float);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(void, PlayFlyIn, float, float, float, float);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(void, StopShow);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(bool, IsShowPlaying);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(bool, IsOrbiting);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(bool, IsAway);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(void, SetSlowMotion, const String&, float);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(float, GetRealDelta);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(void, SetDrawn, bool);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(float, ProjectX, float, float, float, float);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(float, ProjectY, float, float, float, float);
    FUNCTION().PRIVATE().SIGNATURE(void, OnUpdate, float);
    FUNCTION().PRIVATE().SIGNATURE(void, UpdateOrbit, float);
    FUNCTION().PRIVATE().SIGNATURE(void, UpdateShow, float);
    FUNCTION().PRIVATE().SIGNATURE(void, ApplyPose);
    FUNCTION().PRIVATE().SIGNATURE(Vec3F, ToCameraSpace, const Vec3F&);
}
END_META;
// --- END META ---
