#include "o2/stdafx.h"
#include "SceneLighting.h"

#include "o2/Assets/Assets.h"
#include "o2/Render/Resources/Texture.h"
#include "o2/Utils/FileSystem/FileSystem.h"
#include "o2/Utils/Debug/Debug.h"
#include "o2/Utils/Math/Math.h"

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
