#pragma once

#include "o2/Scene/CameraActor.h"
#include "o2/Scene/Component.h"
#include "o2/Utils/Math/Color.h"

using namespace o2;

// The look of a level: the hour and the weather - the sun, the light of the sky, the haze, the sky's tint and its
// clouds - and the color grading of a film over all of it, with the tints of the grass and the leaves
class LookPreset: public ISerializable
{
public:
    String name;                                         // @SERIALIZABLE
    Color4 sunColor = Color4(255, 244, 222, 255);        // @SERIALIZABLE
    float  sunIntensity = 0.95f;                         // @SERIALIZABLE
    float  sunElevation = 40.0f;                         // Degrees over the horizon @SERIALIZABLE
    float  sunHeading = 242.0f;                          // Degrees around the vertical the sun stands at: 0 behind the castle, 180 behind the battery @SERIALIZABLE
    Color4 skyLight = Color4(214, 230, 255, 255);        // Light of the sky on faces looking up @SERIALIZABLE
    Color4 groundLight = Color4(176, 160, 128, 255);     // ... of the ground on faces looking down @SERIALIZABLE
    float  ambient = 0.5f;                               // @SERIALIZABLE
    Color4 fogColor = Color4(206, 226, 236, 255);        // Haze of the distance and of the horizon @SERIALIZABLE
    float  fogStart = 3500.0f;                           // @SERIALIZABLE
    float  fogEnd = 12500.0f;                            // @SERIALIZABLE
    float  fogMax = 0.8f;                                // @SERIALIZABLE
    Color4 zenith = Color4(70, 140, 230, 255);           // @SERIALIZABLE
    Color4 skyTint = Color4(255, 255, 255, 255);         // Multiplies the painted sky and half as much the hills @SERIALIZABLE
    float  overcast = 0.0f;                              // @SERIALIZABLE
    Color4 overcastColor = Color4(196, 202, 210, 255);   // @SERIALIZABLE
    float  sunGlow = 1.0f;                               // @SERIALIZABLE
    float  exposure = 1.12f;                             // @SERIALIZABLE
    float  filmic = 0.85f;                               // @SERIALIZABLE
    float  saturation = 0.88f;                           // @SERIALIZABLE
    float  vibrance = 0.35f;                             // The dull colors gain more than the vivid ones @SERIALIZABLE
    float  contrast = 1.05f;                             // @SERIALIZABLE
    float  brightness = 0.0f;                            // @SERIALIZABLE
    Color4 shadowTint = Color4(222, 236, 255, 255);      // @SERIALIZABLE
    Color4 highlightTint = Color4(255, 244, 222, 255);   // @SERIALIZABLE
    float  vignette = 0.22f;                             // @SERIALIZABLE
    float  lift = 0.03f;                                 // @SERIALIZABLE
    Color4 liftColor = Color4(46, 42, 52, 255);          // @SERIALIZABLE
    Color4 grassTint = Color4(255, 255, 255, 255);       // Multiplies the grass of the ground @SERIALIZABLE
    Color4 foliage = Color4(86, 138, 62, 255);           // Leaves of the trees and the bushes @SERIALIZABLE
    Color4 foliageAlt = Color4(122, 156, 70, 255);       // ... of some of them @SERIALIZABLE

    bool operator==(const LookPreset& other) const { return name == other.name; }

    SERIALIZABLE(LookPreset);
};

// Holds the looks of the levels and gives the camera's passes and the sun the one of the level in play. A level names
// its look, or it is picked by the number of the level and its ground, the same one every time. Lives on the 3D
// camera; while a screen covers the camera its passes are away, the look is given to them when they come back
class WorldLook: public Component
{
public:
    Vector<LookPreset> presets; // The looks; the built-in ones when empty @SERIALIZABLE @EDITOR_PROPERTY
    int levelsPerLook = 4;      // Neighbouring levels share a look @SERIALIZABLE @EDITOR_PROPERTY
    float frontLight = 20.0f;   // Degrees the sun's light falls at least onto the faces turned to the battery: it always
                                // reaches into the buildings @SERIALIZABLE @EDITOR_PROPERTY
    float minSunElevation = 20.0f; // Degrees over the horizon the sun stands at least @SERIALIZABLE @EDITOR_PROPERTY

public:
    // Applies the look by its name; an unknown name applies the first one. Returns the name applied @SCRIPTABLE
    String Apply(const String& name);

    // Applies the look the level asks for by its grade, or the one of its number and ground. Returns its name @SCRIPTABLE
    String ApplyFor(const String& grade, int level, const String& terrain);

    // Returns the name of the look in place @SCRIPTABLE
    String GetName() const;

    // Forces the share of the screen's side the 3D view is drawn at; 0 gives it back to the quality: for measuring @SCRIPTABLE
    void SetRenderScaleOverride(float scale);

    // Turns on or off the passes of the camera's pipeline whose type name has the text in it; returns how many it
    // found: for measuring what every pass costs @SCRIPTABLE
    int SetPassEnabled(const String& name, bool enabled);

    // Sets a value of the forward lighting for measuring what it costs: "samples" of the shadow (0 - as the quality says),
    // "clouds", "noise" (the patches of the grass), "specular"; returns false for an unknown name @SCRIPTABLE
    bool SetLightTweak(const String& name, float value);

    // A hot device keeps its frame rate drawing less: 1 - the 3D view smaller and softer shadows, 0 - as the quality
    // says @SCRIPTABLE
    void SetHeatRelief(int level);

    // Fades the splash of the launch out over the seconds: the first screen of the game is drawn @SCRIPTABLE
    void HideSplash(float seconds);

    // Bakes the colors of the ground that many times faster, 1 as usual: a loading screen hides the frames @SCRIPTABLE
    void SetGroundHurry(int times);

    // Whether the ground of the level is drawn as it will stay: its colors are baked, or they are not cached @SCRIPTABLE
    bool IsGroundSettled() const;

    // Returns the language the device is set to, its two letter code ("en", "ru") @SCRIPTABLE
    String GetSystemLanguage() const;

    // Returns how hot the device runs: 0 nominal, 1 fair, 2 serious, 3 critical @SCRIPTABLE
    int GetThermalState() const;

    // Caps the frames per second the screen is drawn at (iOS) @SCRIPTABLE
    void SetFrameRate(int fps);

    // Returns the frames a second over the last half a second @SCRIPTABLE
    float GetFps() const;

    // Shows or hides the engine's profiler panel (the long tap in the top left corner does too) @SCRIPTABLE
    void SetProfilerShown(bool shown);

    // Returns true while the profiler panel is shown @SCRIPTABLE
    bool IsProfilerShown() const;

    // Returns true when the run starts as the very first one, its progress kept in memory only (CC_FRESH): for the
    // checks of the first launch and the tutorials, the real save untouched @SCRIPTABLE
    bool IsFreshRun() const;

    // Sets the age of the land around the castle - 0 the middle ages, 1 the industrial one, 2 the modern one: the
    // houses around are built in it @SCRIPTABLE
    void SetEra(int era);

    // Returns the age of the land set last
    static int GetEra();

    // Returns the look in place in the running scene, the built-in first one without it
    static const LookPreset& GetCurrent();

    // Returns the built-in looks
    static const Vector<LookPreset>& GetBuiltIn();

    SERIALIZABLE(WorldLook);
    CLONEABLE_REF(WorldLook);

private:
    int   mCurrent = 0;
    bool  mDirty = true;
    void* mAppliedPipeline = nullptr;

private:
    void OnUpdate(float dt) override;
    void OnRemoveFromScene() override;

    const Vector<LookPreset>& Presets() const;
    void Push();

    REF_COUNTERABLE_IMPL(Component);
};
// --- META ---

CLASS_BASES_META(LookPreset)
{
    BASE_CLASS(ISerializable);
}
END_META;
CLASS_FIELDS_META(LookPreset)
{
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().NAME(name);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(Color4(255, 244, 222, 255)).NAME(sunColor);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.95f).NAME(sunIntensity);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(40.0f).NAME(sunElevation);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(242.0f).NAME(sunHeading);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(Color4(214, 230, 255, 255)).NAME(skyLight);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(Color4(176, 160, 128, 255)).NAME(groundLight);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.5f).NAME(ambient);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(Color4(206, 226, 236, 255)).NAME(fogColor);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(3500.0f).NAME(fogStart);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(12500.0f).NAME(fogEnd);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.8f).NAME(fogMax);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(Color4(70, 140, 230, 255)).NAME(zenith);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(Color4(255, 255, 255, 255)).NAME(skyTint);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.0f).NAME(overcast);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(Color4(196, 202, 210, 255)).NAME(overcastColor);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(1.0f).NAME(sunGlow);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(1.12f).NAME(exposure);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.85f).NAME(filmic);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.88f).NAME(saturation);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.35f).NAME(vibrance);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(1.05f).NAME(contrast);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.0f).NAME(brightness);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(Color4(222, 236, 255, 255)).NAME(shadowTint);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(Color4(255, 244, 222, 255)).NAME(highlightTint);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.22f).NAME(vignette);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.03f).NAME(lift);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(Color4(46, 42, 52, 255)).NAME(liftColor);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(Color4(255, 255, 255, 255)).NAME(grassTint);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(Color4(86, 138, 62, 255)).NAME(foliage);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(Color4(122, 156, 70, 255)).NAME(foliageAlt);
}
END_META;
CLASS_METHODS_META(LookPreset)
{
}
END_META;

CLASS_BASES_META(WorldLook)
{
    BASE_CLASS(Component);
}
END_META;
CLASS_FIELDS_META(WorldLook)
{
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().NAME(presets);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(4).NAME(levelsPerLook);
    FIELD().PUBLIC().DEFAULT_VALUE(20.0f).NAME(frontLight);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(20.0f).NAME(minSunElevation);
    FIELD().PRIVATE().DEFAULT_VALUE(0).NAME(mCurrent);
    FIELD().PRIVATE().DEFAULT_VALUE(true).NAME(mDirty);
    FIELD().PRIVATE().DEFAULT_VALUE(nullptr).NAME(mAppliedPipeline);
}
END_META;
CLASS_METHODS_META(WorldLook)
{

    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(String, Apply, const String&);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(String, ApplyFor, const String&, int, const String&);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(String, GetName);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(void, SetRenderScaleOverride, float);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(int, SetPassEnabled, const String&, bool);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(bool, SetLightTweak, const String&, float);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(void, SetHeatRelief, int);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(void, HideSplash, float);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(void, SetGroundHurry, int);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(bool, IsGroundSettled);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(String, GetSystemLanguage);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(int, GetThermalState);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(void, SetFrameRate, int);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(float, GetFps);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(void, SetProfilerShown, bool);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(bool, IsProfilerShown);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(bool, IsFreshRun);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(void, SetEra, int);
    FUNCTION().PUBLIC().SIGNATURE_STATIC(int, GetEra);
    FUNCTION().PUBLIC().SIGNATURE_STATIC(const LookPreset&, GetCurrent);
    FUNCTION().PUBLIC().SIGNATURE_STATIC(const Vector<LookPreset>&, GetBuiltIn);
    FUNCTION().PRIVATE().SIGNATURE(void, OnUpdate, float);
    FUNCTION().PRIVATE().SIGNATURE(void, OnRemoveFromScene);
    FUNCTION().PRIVATE().SIGNATURE(const Vector<LookPreset>&, Presets);
    FUNCTION().PRIVATE().SIGNATURE(void, Push);
}
END_META;
// --- END META ---
