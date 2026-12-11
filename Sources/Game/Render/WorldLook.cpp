#include "o2/stdafx.h"
#include "WorldLook.h"

#include <cstdlib>

#include "Render/ForwardScenePass.h"
#include "Render/SceneLighting.h"
#include "Render/StableShadowPass.h"
#include "Debug/PerfMeter.h"
#include "Platform/Device.h"
#include "Platform/SplashCover.h"
#include "o2/Render/Pipeline/RenderPipeline.h"
#include "o2/Scene/Actor.h"
#include "o2/Scene/Components/LightComponent.h"

#include <cmath>

namespace
{
    WorldLook* instance = nullptr;
    const LookPreset* current = nullptr;
    int era = 0;

    LookPreset MakePreset(const char* name)
    {
        LookPreset preset;
        preset.name = name;
        return preset;
    }

    // The heading nearest to the given one at which the sun lights the faces turned to the battery (heading 180) at the
    // angle at least, degrees; 0 is behind the castle
    float SunHeadingInto(float heading, float elevation, float angle)
    {
        float needed = std::sin(Math::Deg2rad(angle))/Math::Max(std::cos(Math::Deg2rad(elevation)), 0.01f);
        if (needed >= 1.0f)
            return 180.0f;

        float limit = Math::Rad2deg(std::acos(-needed));
        float wrapped = heading - 360.0f*std::floor(heading/360.0f);
        if (wrapped >= limit && wrapped <= 360.0f - limit)
            return wrapped;

        return wrapped < 180.0f ? limit : 360.0f - limit;
    }

    Vector<LookPreset> MakeBuiltIn()
    {
        Vector<LookPreset> result;

        // A clear summer day: a warm sun, blue shade, the greens kept from going acid
        LookPreset noon = MakePreset("noon");
        noon.sunColor = Color4(255, 240, 214, 255);
        noon.sunIntensity = 1.0f;
        noon.skyLight = Color4(198, 216, 248, 255);
        noon.ambient = 0.46f;
        noon.saturation = 1.08f;
        noon.vibrance = 0.55f;
        noon.contrast = 1.16f;
        noon.lift = 0.02f;
        noon.grassTint = Color4(228, 238, 206, 255);
        noon.foliage = Color4(80, 128, 60, 255);
        result.Add(noon);

        // Low golden sun from the left, warm haze, long soft shadows
        LookPreset morning = MakePreset("morning");
        morning.sunColor = Color4(255, 222, 172, 255);
        morning.sunIntensity = 1.0f;
        morning.sunElevation = 24.0f;
        morning.sunHeading = 250.0f;
        morning.skyLight = Color4(206, 216, 236, 255);
        morning.groundLight = Color4(186, 160, 120, 255);
        morning.fogColor = Color4(226, 220, 204, 255);
        morning.zenith = Color4(92, 146, 214, 255);
        morning.skyTint = Color4(255, 238, 214, 255);
        morning.saturation = 1.06f;
        morning.vibrance = 0.45f;
        morning.shadowTint = Color4(226, 236, 255, 255);
        morning.highlightTint = Color4(255, 242, 214, 255);
        morning.liftColor = Color4(52, 44, 50, 255);
        morning.grassTint = Color4(255, 248, 226, 255);
        result.Add(morning);

        // Grey sky, soft light without hard shadows, thick mist
        LookPreset overcast = MakePreset("overcast");
        overcast.sunColor = Color4(220, 226, 232, 255);
        overcast.sunIntensity = 0.5f;
        overcast.sunElevation = 50.0f;
        overcast.skyLight = Color4(214, 222, 232, 255);
        overcast.groundLight = Color4(160, 158, 146, 255);
        overcast.ambient = 0.78f;
        overcast.fogColor = Color4(196, 204, 208, 255);
        overcast.fogStart = 2200.0f;
        overcast.fogEnd = 10000.0f;
        overcast.fogMax = 0.88f;
        overcast.zenith = Color4(150, 162, 178, 255);
        overcast.skyTint = Color4(214, 220, 228, 255);
        overcast.overcast = 0.62f;
        overcast.overcastColor = Color4(188, 194, 202, 255);
        overcast.sunGlow = 0.2f;
        overcast.saturation = 0.86f;
        overcast.contrast = 0.98f;
        overcast.shadowTint = Color4(232, 242, 255, 255);
        overcast.highlightTint = Color4(252, 252, 248, 255);
        overcast.lift = 0.045f;
        overcast.liftColor = Color4(60, 64, 70, 255);
        overcast.grassTint = Color4(236, 246, 236, 255);
        overcast.foliage = Color4(78, 120, 66, 255);
        overcast.foliageAlt = Color4(104, 132, 74, 255);
        result.Add(overcast);

        // The sun low on the right, orange light, violet shadows, a warm sky
        LookPreset sunset = MakePreset("sunset");
        sunset.sunColor = Color4(255, 172, 112, 255);
        sunset.sunIntensity = 1.08f;
        sunset.sunElevation = 13.0f;
        sunset.sunHeading = 100.0f;
        sunset.skyLight = Color4(184, 182, 220, 255);
        sunset.groundLight = Color4(190, 140, 110, 255);
        sunset.ambient = 0.62f;
        sunset.exposure = 1.08f;
        sunset.fogColor = Color4(232, 196, 166, 255);
        sunset.zenith = Color4(86, 108, 176, 255);
        sunset.skyTint = Color4(255, 206, 172, 255);
        sunset.sunGlow = 1.6f;
        sunset.saturation = 1.0f;
        sunset.shadowTint = Color4(214, 220, 255, 255);
        sunset.highlightTint = Color4(255, 232, 196, 255);
        sunset.liftColor = Color4(58, 40, 56, 255);
        sunset.grassTint = Color4(255, 236, 200, 255);
        sunset.foliage = Color4(98, 130, 58, 255);
        result.Add(sunset);

        // A cold clear north: pale light, blue shadows, cool grass
        LookPreset north = MakePreset("north");
        north.sunColor = Color4(226, 234, 255, 255);
        north.sunIntensity = 0.88f;
        north.sunElevation = 26.0f;
        north.sunHeading = 220.0f;
        north.skyLight = Color4(206, 224, 255, 255);
        north.groundLight = Color4(150, 150, 140, 255);
        north.fogColor = Color4(206, 220, 234, 255);
        north.zenith = Color4(90, 136, 210, 255);
        north.skyTint = Color4(226, 236, 255, 255);
        north.saturation = 0.9f;
        north.contrast = 1.04f;
        north.shadowTint = Color4(220, 236, 255, 255);
        north.highlightTint = Color4(248, 250, 255, 255);
        north.liftColor = Color4(40, 48, 62, 255);
        north.grassTint = Color4(214, 236, 230, 255);
        north.foliage = Color4(58, 100, 74, 255);
        north.foliageAlt = Color4(80, 116, 84, 255);
        result.Add(north);

        // Autumn: golden leaves, dry grass, a soft warm haze
        LookPreset autumn = MakePreset("autumn");
        autumn.sunColor = Color4(255, 214, 162, 255);
        autumn.sunIntensity = 0.95f;
        autumn.sunElevation = 30.0f;
        autumn.sunHeading = 236.0f;
        autumn.skyLight = Color4(210, 218, 236, 255);
        autumn.groundLight = Color4(190, 160, 118, 255);
        autumn.fogColor = Color4(222, 210, 186, 255);
        autumn.zenith = Color4(96, 140, 204, 255);
        autumn.skyTint = Color4(255, 240, 220, 255);
        autumn.saturation = 1.05f;
        autumn.vibrance = 0.45f;
        autumn.shadowTint = Color4(228, 236, 255, 255);
        autumn.highlightTint = Color4(255, 238, 208, 255);
        autumn.grassTint = Color4(255, 230, 160, 255);
        autumn.foliage = Color4(196, 118, 46, 255);
        autumn.foliageAlt = Color4(214, 168, 62, 255);
        result.Add(autumn);

        return result;
    }

    Color4 Scaled(const Color4& color, float scale)
    {
        return Color4((int)Math::Clamp((float)color.r*scale, 0.0f, 255.0f), (int)Math::Clamp((float)color.g*scale, 0.0f, 255.0f),
                      (int)Math::Clamp((float)color.b*scale, 0.0f, 255.0f), color.a);
    }
}

const Vector<LookPreset>& WorldLook::GetBuiltIn()
{
    static Vector<LookPreset> builtIn = MakeBuiltIn();
    return builtIn;
}

const LookPreset& WorldLook::GetCurrent()
{
    if (current)
        return *current;

    return GetBuiltIn()[0];
}

const Vector<LookPreset>& WorldLook::Presets() const
{
    return presets.IsEmpty() ? GetBuiltIn() : presets;
}

String WorldLook::Apply(const String& name)
{
    const auto& list = Presets();
    mCurrent = 0;
    for (int i = 0; i < list.Count(); i++)
    {
        if (list[i].name == name)
            mCurrent = i;
    }

    mDirty = true;
    instance = this;
    current = &list[mCurrent];
    Push();
    return list[mCurrent].name;
}

String WorldLook::ApplyFor(const String& grade, int level, const String& terrain)
{
    const auto& list = Presets();
    for (auto& preset : list)
    {
        if (!grade.IsEmpty() && preset.name == grade)
            return Apply(grade);
    }

    // Groups of neighbouring levels share a look, the ground shifts it: the same level always looks the same
    int shift = terrain == "hills" ? 1 : terrain == "valley" ? 2 : terrain == "cliff" ? 3 : terrain == "terraces" ? 4 :
                terrain == "mounds" ? 5 : 0;
    int group = Math::Max(level - 1, 0)/Math::Max(levelsPerLook, 1);
    int index = (group + shift) % Math::Max(list.Count(), 1);
    return Apply(list[index].name);
}

int WorldLook::SetPassEnabled(const String& name, bool enabled)
{
    auto camera = DynamicCast<CameraActor>(GetActor());
    Ref<RenderPipeline> pipeline = camera ? camera->GetRenderPipeline() : nullptr;
    if (!pipeline)
        return 0;

    int found = 0;
    for (auto& pass : pipeline->GetPasses())
    {
        if (pass && pass->GetType().GetName().Contains(name))
        {
            pass->SetEnabled(enabled);
            found++;
        }
    }

    return found;
}

static Ref<ForwardScenePass> ScenePassOf(const Component& look)
{
    auto camera = DynamicCast<CameraActor>(look.GetActor());
    Ref<RenderPipeline> pipeline = camera ? camera->GetRenderPipeline() : nullptr;
    return pipeline ? pipeline->GetPass<ForwardScenePass>() : nullptr;
}

bool WorldLook::SetLightTweak(const String& name, float value)
{
    if (name == "samples")
    {
        SceneLighting::SetShadowSamplesOverride((int)value);
        return true;
    }

    if (name == "shadowSize")
    {
        SceneLighting::SetShadowMapSizeOverride((int)value);
        return true;
    }

    Ref<ForwardScenePass> pass = ScenePassOf(*this);
    if (!pass)
        return false;

    if (name == "clouds")
        pass->cloudShadows = value;
    else if (name == "noise")
        pass->groundNoise = value;
    else if (name == "specular")
        pass->specular = value;
    else if (name == "groundCache")
        pass->groundCache = value > 0.5f;
    else if (name == "cacheShift")
        pass->groundCacheShift = value;
    else if (name == "cacheAcross")
        pass->groundCacheAcross = value;
    else
        return false;

    return true;
}

void WorldLook::SetHeatRelief(int level)
{
    SceneLighting::SetHeatRelief(level);
}

void WorldLook::SetRenderScaleOverride(float scale)
{
    SceneLighting::SetRenderScaleOverride(scale);
}

void WorldLook::HideSplash(float seconds)
{
    SplashCover::Hide(seconds);
}

void WorldLook::SetGroundHurry(int times)
{
    if (auto pass = ScenePassOf(*this))
        pass->SetGroundCacheHurry(times);
}

bool WorldLook::IsGroundSettled() const
{
    auto pass = ScenePassOf(*this);
    return !pass || pass->IsGroundSettled();
}

bool WorldLook::IsFreshRun() const
{
    return getenv("CC_FRESH") != nullptr;
}

String WorldLook::GetSystemLanguage() const
{
    return Device::GetLanguage();
}

int WorldLook::GetThermalState() const
{
    return Device::GetThermalState();
}

void WorldLook::SetFrameRate(int fps)
{
    Device::SetFrameRate(fps);
}

float WorldLook::GetFps() const
{
    return PerfMeter::GetFps();
}

void WorldLook::SetProfilerShown(bool shown)
{
    PerfMeter::SetProfilerShown(shown);
}

bool WorldLook::IsProfilerShown() const
{
    return PerfMeter::IsProfilerShown();
}

void WorldLook::SetEra(int newEra)
{
    era = Math::Clamp(newEra, 0, 2);
}

int WorldLook::GetEra()
{
    return era;
}

String WorldLook::GetName() const
{
    const auto& list = Presets();
    return mCurrent < list.Count() ? list[mCurrent].name : String();
}

void WorldLook::OnUpdate(float dt)
{
    instance = this;
    if (mCurrent < Presets().Count())
        current = &Presets()[mCurrent];

    // A screen over the camera takes its passes away: they get the look when they come back
    auto camera = DynamicCast<CameraActor>(GetActor());
    void* pipeline = camera ? (void*)camera->GetRenderPipeline().Get() : nullptr;
    if (mDirty || pipeline != mAppliedPipeline)
        Push();
}

void WorldLook::OnRemoveFromScene()
{
    if (instance == this)
    {
        instance = nullptr;
        current = nullptr;
    }

    Component::OnRemoveFromScene();
}

void WorldLook::Push()
{
    const auto& list = Presets();
    if (mCurrent >= list.Count())
        return;

    const LookPreset& look = list[mCurrent];

    if (auto sun = StableShadowPass::FindSun())
    {
        sun->SetColor(look.sunColor);
        sun->SetIntensity(look.sunIntensity);

        // The light goes from the sun down onto the field: the actor looks along its -Z
        float elevation = Math::Deg2rad(Math::Clamp(look.sunElevation, Math::Max(minSunElevation, 5.0f), 85.0f));
        float heading = Math::Deg2rad(SunHeadingInto(look.sunHeading, Math::Rad2deg(elevation), frontLight));
        Vec3F toSun(std::sin(heading)*std::cos(elevation), std::cos(heading)*std::cos(elevation), std::sin(elevation));
        if (auto owner = sun->GetActor())
            owner->transform->SetWorldRotation(Quat::LookRotation(toSun, Vec3F(0.0f, 0.0f, 1.0f)));
    }

    auto camera = DynamicCast<CameraActor>(GetActor());
    Ref<RenderPipeline> pipeline = camera ? camera->GetRenderPipeline() : nullptr;
    if (!pipeline)
        return;

    auto scene = pipeline->GetPass<ForwardScenePass>();
    if (!scene)
        return;

    scene->skyColor = look.skyLight;
    scene->groundColor = look.groundLight;
    scene->ambient = look.ambient;
    scene->fogColor = look.fogColor;
    scene->fogStart = look.fogStart;
    scene->fogEnd = look.fogEnd;
    scene->fogMax = look.fogMax;
    scene->grassTint = look.grassTint;

    scene->zenith = look.zenith;
    scene->skyTint = look.skyTint;
    scene->overcast = look.overcast;
    scene->overcastColor = look.overcastColor;
    scene->sunGlow = look.sunGlow;
    scene->fillColor = Scaled(look.zenith, 1.2f);

    scene->exposure = look.exposure;
    scene->filmic = look.filmic;
    scene->saturation = look.saturation;
    scene->vibrance = look.vibrance;
    scene->vignette = look.vignette;
    scene->contrast = look.contrast;
    scene->brightness = look.brightness;
    scene->shadowTint = look.shadowTint;
    scene->highlightTint = look.highlightTint;
    scene->lift = look.lift;
    scene->liftColor = look.liftColor;

    mAppliedPipeline = pipeline.Get();
    mDirty = false;
}
// --- META ---

DECLARE_CLASS(LookPreset, LookPreset);

DECLARE_CLASS(WorldLook, WorldLook);
// --- END META ---
