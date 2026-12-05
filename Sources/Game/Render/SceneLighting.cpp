#include "o2/stdafx.h"
#include "SceneLighting.h"

#include "o2/Assets/Assets.h"
#include "o2/Render/Resources/Texture.h"
#include "o2/Utils/FileSystem/FileSystem.h"
#include "o2/Utils/Debug/Debug.h"
#include "o2/Utils/Math/Math.h"
#include "o2/Utils/System/Time/Time.h"

#include <string>

namespace
{
    const int partsCount = 4;

    struct Part
    {
        bool  set = false;
        Vec3F min;
        Vec3F max;
    };

    Part parts[partsCount];
    SceneLighting::AimMark aimMark;
    bool shadowsDirty = true;
    bool drawingShadows = false;

    SceneLighting::Glow flashes[SceneLighting::maxGlows];
    int nextFlash = 0;
    Vector<SceneLighting::Glow> fireLights;

    bool  water = false;
    float waterLevel = 0.0f;
    int   quality = 2;
}

void SceneLighting::AddFlash(const Vec3F& position, float radius, const Color4& color, float intensity, float duration)
{
    Glow& flash = flashes[nextFlash];
    nextFlash = (nextFlash + 1)%maxGlows;

    flash.position = position;
    flash.radius = radius;
    flash.color = color;
    flash.intensity = intensity;
    flash.start = o2Time.GetApplicationTime();
    flash.duration = Math::Max(duration, 0.05f);
}

void SceneLighting::SetFireLights(const Vector<Vec3F>& points, float radius, const Color4& color, float intensity)
{
    fireLights.Clear();
    for (int i = 0; i < points.Count() && i < maxGlows; i++)
    {
        Glow glow;
        glow.position = points[i];
        glow.radius = radius;
        glow.color = color;
        glow.intensity = intensity;
        glow.start = -1.0f;
        fireLights.Add(glow);
    }
}

int SceneLighting::CollectGlows(Glow* out, int max)
{
    float now = o2Time.GetApplicationTime();
    int count = 0;
    for (int i = 0; i < maxGlows && count < max; i++)
    {
        if (flashes[i].start >= 0.0f && now < flashes[i].start + flashes[i].duration)
            out[count++] = flashes[i];
    }

    for (int i = 0; i < fireLights.Count() && count < max; i++)
        out[count++] = fireLights[i];

    return count;
}

void SceneLighting::SetWater(bool enabled, float level)
{
    water = enabled;
    waterLevel = level;
}

bool SceneLighting::GetWater(float& level)
{
    level = waterLevel;
    return water;
}

void SceneLighting::SetQuality(int level)
{
    int clamped = Math::Clamp(level, 0, 2);
    if (clamped != quality)
        shadowsDirty = true;

    quality = clamped;
}

int SceneLighting::GetQuality()
{
    return quality;
}

float SceneLighting::GetRenderScale()
{
    const float scales[3] = { 0.62f, 0.8f, 1.0f };
    return scales[quality];
}

int SceneLighting::GetShadowMapSize()
{
    const int sizes[3] = { 768, 1280, 2048 };
    return sizes[quality];
}

int SceneLighting::GetShadowSamples()
{
    const int samples[3] = { 4, 8, 12 };
    return samples[quality];
}

bool SceneLighting::IsBloomOn()
{
    return quality >= 1;
}

bool SceneLighting::IsOcclusionOn()
{
    return quality >= 2;
}

void SceneLighting::SetFocusPart(int part, const Vec3F& min, const Vec3F& max)
{
    if (part < 0 || part >= partsCount)
        return;

    if (parts[part].set && parts[part].min == min && parts[part].max == max)
        return;

    parts[part].set = true;
    parts[part].min = min;
    parts[part].max = max;
    shadowsDirty = true;
}

bool SceneLighting::GetFocus(Vec3F& min, Vec3F& max)
{
    bool any = false;
    for (auto& part : parts)
    {
        if (!part.set)
            continue;

        if (!any)
        {
            min = part.min;
            max = part.max;
            any = true;
            continue;
        }

        min = Vec3F(Math::Min(min.x, part.min.x), Math::Min(min.y, part.min.y), Math::Min(min.z, part.min.z));
        max = Vec3F(Math::Max(max.x, part.max.x), Math::Max(max.y, part.max.y), Math::Max(max.z, part.max.z));
    }

    return any;
}

void SceneLighting::MarkShadowsDirty()
{
    shadowsDirty = true;
}

bool SceneLighting::TakeShadowsDirty()
{
    bool dirty = shadowsDirty;
    shadowsDirty = false;
    return dirty;
}

void SceneLighting::SetDrawingShadows(bool drawing)
{
    drawingShadows = drawing;
}

bool SceneLighting::IsDrawingShadows()
{
    return drawingShadows;
}

void SceneLighting::SetAimMark(const AimMark& mark)
{
    aimMark = mark;
}

const SceneLighting::AimMark& SceneLighting::GetAimMark()
{
    return aimMark;
}

Ref<Shader> SceneLighting::CompileShader(const AssetRef<BinaryAsset>& source, Shader::Type type)
{
    if (!source)
        return nullptr;

    // The built file is read anew: a loaded asset keeps its first text until the page restarts
    String text = FileSystem::ReadFile(o2Assets.GetBuiltAssetsPath() + source->GetPath());
    if (text.IsEmpty() && source->GetData() && source->GetDataSize() > 0)
        text = String(std::string(source->GetData(), source->GetDataSize()));

    if (text.IsEmpty())
        return nullptr;

    auto shader = mmake<Shader>();
    if (!shader->Compile(text, type))
    {
        o2Debug.LogError(String("Shader is not compiled: ") + source->GetPath());
        return nullptr;
    }

    return shader;
}

RectF SceneLighting::GetTextureRect(const AssetRef<ImageAsset>& image)
{
    RectF whole;
    whole.left = 0.0f;
    whole.right = 1.0f;
    whole.bottom = 0.0f;
    whole.top = 1.0f;

    if (!image)
        return whole;

    TextureSource source = image->GetTextureSource();
    RectF part = source.sourceRect;
    if (Math::Abs(part.right - part.left) < 0.0001f || Math::Abs(part.top - part.bottom) < 0.0001f)
        return whole;

    // In pixels of the page
    if (source.texture && (Math::Abs(part.right) > 1.5f || Math::Abs(part.top) > 1.5f || Math::Abs(part.bottom) > 1.5f))
    {
        Vec2I size = source.texture->GetSize();
        part.left /= (float)size.x;
        part.right /= (float)size.x;
        part.top /= (float)size.y;
        part.bottom /= (float)size.y;
    }

    return part;
}
