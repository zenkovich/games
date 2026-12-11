#include "o2/stdafx.h"
#include "SceneLighting.h"

#include <algorithm>
#include <cmath>

#include "o2/Assets/Assets.h"
#include "o2/Render/Render.h"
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
    bool stillShadowsDirty = true;
    bool drawingShadows = false;
    SceneLighting::ShadowLayer shadowLayer = SceneLighting::ShadowLayer::All;

    SceneLighting::Glow flashes[SceneLighting::maxGlows];
    SceneLighting::Shockwave shockwaves[SceneLighting::maxShockwaves];
    int nextShockwave = 0;
    int nextFlash = 0;
    Vector<SceneLighting::Glow> fireLights;

    Ref<Material> pieceMaterial;
    Ref<Material> piecePlainMaterial;
    Ref<Material> splinterMaterial;
    Ref<Material> piecePropsMaterial;
    Ref<Material> pieceShadowMaterial;
    Ref<Material> glassMaterial;
    Function<void()> glassDraw;
    Function<void()> groundDraw;
    Function<int(const Ref<Material>&, const Vec2F&, const Vec2F&)> groundBake;
    int groundVersion = 0;
    struct CutPropsDraw
    {
        const void*      owner = nullptr;
        Function<void()> draw;
    };
    Vector<CutPropsDraw> cutPropsDraws;
    Ref<Material> terrainMaterial;
    Ref<Material> waterMaterial;
    Ref<Material> propsMaterial;
    Ref<Material> propsSolidMaterial;
    Ref<Material> propsShadowMaterial;
    TextureRef    propsAtlas;
    RectF         propsAtlasRect;
    Vec3F viewPoint;

    bool  water = false;
    float waterLevel = 0.0f;
    int   quality = 2;

    struct ScorchSlot
    {
        SceneLighting::Scorch scorch;
        float start = -1.0f;
        float length = 1.0f;
    };

    ScorchSlot scorches[SceneLighting::maxScorches];
    int nextScorch = 0;

    Vec2F roadStart;
    Vec2F roadGate;
    Vec2F roadEnd;
    float roadWidth = 0.0f;
    bool  roadPaved = false;

    TextureRef groundFields;
    Vec2F      groundFieldsCorner;
    Vec2F      groundFieldsSize;

    TextureRef groundPaint;
    Vec2F      groundPaintCorner;
    Vec2F      groundPaintSize;
}

namespace
{
    float storm = 0.0f;
    float skyFlashStart = -100.0f;
    float skyFlashPower = 0.0f;
}

void SceneLighting::SetStorm(float amount)
{
    storm = Math::Clamp01(amount);
}

float SceneLighting::GetStorm()
{
    return storm;
}

void SceneLighting::AddSkyFlash(float power)
{
    float now = o2Time.GetApplicationTime();
    skyFlashPower = Math::Max(GetSkyFlash(), Math::Clamp01(power));
    skyFlashStart = now;
}

float SceneLighting::GetSkyFlash()
{
    // A lightning flickers: bright, nearly out, bright again, and dies away
    float t = o2Time.GetApplicationTime() - skyFlashStart;
    if (t < 0.0f || t > 0.45f)
        return 0.0f;

    float shape = t < 0.06f ? 1.0f : (t < 0.1f ? 0.25f : (t < 0.16f ? 0.85f : std::pow(1.0f - (t - 0.16f)/0.29f, 2.0f)*0.85f));
    return skyFlashPower*shape;
}

void SceneLighting::AddFlash(const Vec3F& position, float radius, const Color4& color, float intensity, float duration,
                             bool wave)
{
    Glow& flash = flashes[nextFlash];
    nextFlash = (nextFlash + 1)%maxGlows;

    flash.position = position;
    flash.radius = radius;
    flash.color = color;
    flash.intensity = intensity;
    flash.start = o2Time.GetApplicationTime();
    flash.duration = Math::Max(duration, 0.05f);

    if (wave && radius >= 200.0f)
        AddShockwave(position, radius*0.85f, 0.5f);
}

void SceneLighting::AddShockwave(const Vec3F& position, float radius, float duration)
{
    Shockwave& wave = shockwaves[nextShockwave];
    nextShockwave = (nextShockwave + 1)%maxShockwaves;

    wave.position = position;
    wave.radius = radius;
    wave.start = o2Time.GetApplicationTime();
    wave.duration = Math::Max(duration, 0.05f);
}

int SceneLighting::CollectShockwaves(Shockwave* out, int max)
{
    float now = o2Time.GetApplicationTime();
    int count = 0;
    for (int i = 0; i < maxShockwaves && count < max; i++)
    {
        if (shockwaves[i].start >= 0.0f && now < shockwaves[i].start + shockwaves[i].duration)
            out[count++] = shockwaves[i];
    }

    return count;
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

void SceneLighting::SetViewPoint(const Vec3F& point)
{
    viewPoint = point;
}

const Vec3F& SceneLighting::GetViewPoint()
{
    return viewPoint;
}

void SceneLighting::SetPieceMaterial(const Ref<Material>& material)
{
    pieceMaterial = material;
}

const Ref<Material>& SceneLighting::GetPieceMaterial()
{
    return pieceMaterial;
}

void SceneLighting::SetGlassDraw(const Function<void()>& draw)
{
    glassDraw = draw;
}

bool SceneLighting::HasGlass()
{
    return !glassDraw.IsEmpty();
}

void SceneLighting::DrawGlass()
{
    if (!glassDraw.IsEmpty())
        glassDraw();
}

void SceneLighting::SetGroundDraw(const Function<void()>& draw)
{
    groundDraw = draw;
}

void SceneLighting::DrawGround()
{
    if (!groundDraw.IsEmpty())
        groundDraw();
}

void SceneLighting::SetGroundBake(const Function<int(const Ref<Material>&, const Vec2F&, const Vec2F&)>& bake)
{
    groundBake = bake;
}

int SceneLighting::BakeGround(const Ref<Material>& material, const Vec2F& low, const Vec2F& high)
{
    return groundBake.IsEmpty() ? -1 : groundBake(material, low, high);
}

int SceneLighting::GetGroundVersion()
{
    return groundVersion;
}

void SceneLighting::SetCutPropsDraw(const void* owner, const Function<void()>& draw)
{
    cutPropsDraws.RemoveAll([&](const CutPropsDraw& entry) { return entry.owner == owner; });
    if (!draw.IsEmpty())
        cutPropsDraws.Add({ owner, draw });
}

void SceneLighting::DrawCutProps()
{
    for (auto& entry : cutPropsDraws)
        entry.draw();
}

void SceneLighting::SetGlassMaterial(const Ref<Material>& material)
{
    glassMaterial = material;
}

const Ref<Material>& SceneLighting::GetGlassMaterial()
{
    return glassMaterial;
}

void SceneLighting::SetPiecePlainMaterial(const Ref<Material>& material)
{
    piecePlainMaterial = material;
}

const Ref<Material>& SceneLighting::GetPiecePlainMaterial()
{
    return piecePlainMaterial;
}

void SceneLighting::SetPiecePropsMaterial(const Ref<Material>& material)
{
    piecePropsMaterial = material;
}

const Ref<Material>& SceneLighting::GetPiecePropsMaterial()
{
    return piecePropsMaterial;
}

void SceneLighting::SetSplinterMaterial(const Ref<Material>& material)
{
    splinterMaterial = material;
}

const Ref<Material>& SceneLighting::GetSplinterMaterial()
{
    return splinterMaterial;
}

void SceneLighting::SetPieceShadowMaterial(const Ref<Material>& material)
{
    pieceShadowMaterial = material;
}

const Ref<Material>& SceneLighting::GetPieceShadowMaterial()
{
    return pieceShadowMaterial;
}

void SceneLighting::SetTerrainMaterial(const Ref<Material>& material)
{
    terrainMaterial = material;
}

const Ref<Material>& SceneLighting::GetTerrainMaterial()
{
    return terrainMaterial;
}

void SceneLighting::SetPropsMaterial(const Ref<Material>& material)
{
    propsMaterial = material;
}

const Ref<Material>& SceneLighting::GetPropsMaterial()
{
    return propsMaterial;
}

void SceneLighting::SetPropsSolidMaterial(const Ref<Material>& material)
{
    propsSolidMaterial = material;
}

const Ref<Material>& SceneLighting::GetPropsSolidMaterial()
{
    return propsSolidMaterial;
}

void SceneLighting::SetPropsAtlas(const TextureRef& texture, const RectF& rect)
{
    propsAtlas = texture;
    propsAtlasRect = rect;
}

const TextureRef& SceneLighting::GetPropsAtlas(RectF& rect)
{
    rect = propsAtlasRect;
    return propsAtlas;
}

void SceneLighting::SetPropsShadowMaterial(const Ref<Material>& material)
{
    propsShadowMaterial = material;
}

const Ref<Material>& SceneLighting::GetPropsShadowMaterial()
{
    return propsShadowMaterial;
}

void SceneLighting::SetWaterMaterial(const Ref<Material>& material)
{
    waterMaterial = material;
}

const Ref<Material>& SceneLighting::GetWaterMaterial()
{
    return waterMaterial;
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

void SceneLighting::AddScorch(const Vec3F& position, float radius, float seconds)
{
    ScorchSlot& slot = scorches[nextScorch];
    nextScorch = (nextScorch + 1)%maxScorches;

    slot.scorch.position = position;
    slot.scorch.radius = Math::Max(radius, 10.0f);
    slot.scorch.seed = Math::Random(0.0f, 100.0f);
    slot.start = o2Time.GetApplicationTime();
    slot.length = Math::Max(seconds, 0.5f);
}

int SceneLighting::CollectScorches(Scorch* out, int max)
{
    float now = o2Time.GetApplicationTime();
    int count = 0;
    for (int i = 0; i < maxScorches && count < max; i++)
    {
        const ScorchSlot& slot = scorches[i];
        if (slot.start < 0.0f)
            continue;

        float age = (now - slot.start)/slot.length;
        if (age >= 1.0f || age < 0.0f)
            continue;

        // It darkens in a moment and fades away slowly at the end
        out[count] = slot.scorch;
        out[count].strength = Math::Clamp01((now - slot.start)*8.0f)*(1.0f - age*age*age);
        count++;
    }

    return count;
}

void SceneLighting::ClearScorches()
{
    for (auto& slot : scorches)
        slot.start = -1.0f;
}

void SceneLighting::SetRoad(const Vec2F& start, const Vec2F& gate, const Vec2F& end, float width)
{
    roadStart = start;
    roadGate = gate;
    roadEnd = end;
    roadWidth = Math::Max(width, 0.0f);
}

float SceneLighting::GetRoad(Vec2F& start, Vec2F& gate, Vec2F& end)
{
    start = roadStart;
    gate = roadGate;
    end = roadEnd;
    return roadWidth;
}

void SceneLighting::SetRoadPaved(bool paved)
{
    roadPaved = paved;
}

bool SceneLighting::IsRoadPaved()
{
    return roadPaved;
}

void SceneLighting::SetGroundFields(const TextureRef& texture, const Vec2F& corner, const Vec2F& size)
{
    groundFields = texture;
    groundFieldsCorner = corner;
    groundFieldsSize = size;
    groundVersion++;
}

const TextureRef& SceneLighting::GetGroundFields(Vec2F& corner, Vec2F& size)
{
    corner = groundFieldsCorner;
    size = groundFieldsSize;
    return groundFields;
}

void SceneLighting::SetGroundPaint(const TextureRef& texture, const Vec2F& corner, const Vec2F& size)
{
    groundPaint = texture;
    groundPaintCorner = corner;
    groundPaintSize = size;
    groundVersion++;
}

const TextureRef& SceneLighting::GetGroundPaint(Vec2F& corner, Vec2F& size)
{
    corner = groundPaintCorner;
    size = groundPaintSize;
    return groundPaint;
}

void SceneLighting::SetQuality(int level)
{
    int clamped = Math::Clamp(level, 0, 2);
    if (clamped != quality)
    {
        shadowsDirty = true;
        stillShadowsDirty = true;
    }

    quality = clamped;
}

int SceneLighting::GetQuality()
{
    return quality;
}

namespace
{
    Vec2I lastTarget;
    int   heatRelief = 0;
    float scaleOverride = 0.0f;
}

void SceneLighting::SetRenderScaleOverride(float scale)
{
    scaleOverride = Math::Max(scale, 0.0f);
}

float SceneLighting::GetRenderScale(const Vec2I& target)
{
    // The G-buffer, the lighting and the post effects cost by the pixel: a 1080x2400 phone at the full size is
    // five times a 450x975 window. The budgets are per platform; the auto quality steps down where frames are slow
    const float scales[3] = { 0.62f, 0.8f, 1.0f };
#if defined(PLATFORM_ANDROID)
    // A realme 8 (Helio G95, Mali-G76 MC4) is at the 0.5 floor in both: the medium and the high differ by their shadows
    const float pixels[3] = { 300000.0f, 420000.0f, 680000.0f };
#elif defined(PLATFORM_IOS)
    // An iPhone 12 Pro (1170x2532): high 60 fps on a cool phone; a little less than it could, so it heats slower
    const float pixels[3] = { 750000.0f, 900000.0f, 1400000.0f };
#else
    // Desktops and browsers draw the high quality at the full size
    const float pixels[3] = { 900000.0f, 1600000.0f, 1.0e9f };
#endif
    lastTarget = target;
    if (scaleOverride > 0.0f)
        return Math::Max(scaleOverride, minRenderScale);

    float area = (float)Math::Max(target.x, 1)*(float)Math::Max(target.y, 1);
    float relief = heatRelief > 0 ? 0.8f : 1.0f;
    return Math::Max(Math::Min(scales[quality], std::sqrt(pixels[quality]/area))*relief, minRenderScale);
}

float SceneLighting::GetRenderScale()
{
    return GetRenderScale(lastTarget.x > 0 ? lastTarget : Vec2I(450, 975));
}

namespace
{
    int mapSizeOverride = 0;
}

void SceneLighting::SetShadowMapSizeOverride(int size)
{
    mapSizeOverride = Math::Max(size, 0);
}

int SceneLighting::GetShadowMapSize()
{
#if defined(PLATFORM_ANDROID)
    // A realme 8 draws a battle of the high quality 2 ms faster with the map at 1024
    const int sizes[3] = { 768, 1024, 1024 };
#else
    const int sizes[3] = { 768, 1024, 2048 };
#endif
    return mapSizeOverride > 0 ? mapSizeOverride : sizes[quality];
}

namespace
{
    int samplesOverride = 0;
}

void SceneLighting::SetShadowSamplesOverride(int samples)
{
    samplesOverride = Math::Max(samples, 0);
}

void SceneLighting::SetHeatRelief(int level)
{
    heatRelief = Math::Clamp(level, 0, 1);
}

int SceneLighting::GetShadowSamples()
{
    const int samples[3] = { 1, 4, 12 };
    if (samplesOverride > 0)
        return samplesOverride;

    return heatRelief > 0 ? Math::Min(samples[quality], 4) : samples[quality];
}

float SceneLighting::GetShadowInterval()
{
    // The high and medium qualities draw the casters again every frame something moves; the low one less often
    const float intervals[3] = { 0.25f, 0.0f, 0.0f };
    return intervals[quality];
}

void SceneLighting::SortNearFirst(Vector<int>& indices, const Vector<AABB>& boxes)
{
    const Vec3F& eye = viewPoint;
    auto distance = [&](int i)
    {
        const AABB& box = boxes[i];
        Vec3F nearest(Math::Clamp(eye.x, box.min.x, box.max.x), Math::Clamp(eye.y, box.min.y, box.max.y),
                      Math::Clamp(eye.z, box.min.z, box.max.z));
        return (nearest - eye).SqrLength();
    };

    std::stable_sort(indices.begin(), indices.end(), [&](int a, int b) { return distance(a) < distance(b); });
}

bool SceneLighting::IsVisible(const AABB& box)
{
    Camera camera = o2Render.GetCamera();
    if (camera.projection == Camera::Projection::Orthographic)
        return true;

    Vec2I size = o2Render.GetCurrentResolution();
    Mat4 viewProjection = camera.GetProjectionMatrix(Vec2F((float)Math::Max(size.x, 1), (float)Math::Max(size.y, 1)))*
        camera.GetViewMatrix3D();
    const float* m = viewProjection.m;

    // Out of the view when all its corners are beyond the same side of it
    int left = 0, right = 0, bottom = 0, top = 0, behind = 0, beyond = 0;
    for (int i = 0; i < 8; i++)
    {
        Vec3F c((i & 1) ? box.max.x : box.min.x, (i & 2) ? box.max.y : box.min.y, (i & 4) ? box.max.z : box.min.z);
        float x = m[0]*c.x + m[4]*c.y + m[8]*c.z + m[12];
        float y = m[1]*c.x + m[5]*c.y + m[9]*c.z + m[13];
        float z = m[2]*c.x + m[6]*c.y + m[10]*c.z + m[14];
        float w = m[3]*c.x + m[7]*c.y + m[11]*c.z + m[15];
        left += x < -w ? 1 : 0;
        right += x > w ? 1 : 0;
        bottom += y < -w ? 1 : 0;
        top += y > w ? 1 : 0;
        behind += w <= 0.0f ? 1 : 0;
        beyond += z > w ? 1 : 0;
    }

    return left < 8 && right < 8 && bottom < 8 && top < 8 && behind < 8 && beyond < 8;
}

float SceneLighting::GetParticleShare()
{
    const float shares[3] = { 0.4f, 0.55f, 0.8f };
    return shares[quality];
}

bool SceneLighting::IsGroundDetailed()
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

void SceneLighting::SetShadowLayer(ShadowLayer layer)
{
    shadowLayer = layer;
}

SceneLighting::ShadowLayer SceneLighting::GetShadowLayer()
{
    return shadowLayer;
}

void SceneLighting::MarkStillShadowsDirty()
{
    stillShadowsDirty = true;
}

bool SceneLighting::TakeStillShadowsDirty()
{
    bool dirty = stillShadowsDirty;
    stillShadowsDirty = false;
    return dirty;
}

void SceneLighting::SetAimMark(const AimMark& mark)
{
    aimMark = mark;
}

const SceneLighting::AimMark& SceneLighting::GetAimMark()
{
    return aimMark;
}

Ref<Shader> SceneLighting::CompileShader(const AssetRef<BinaryAsset>& source, Shader::Type type,
                                         const Vector<String>& defines)
{
    if (!source)
        return nullptr;

    // Metal takes the MSL twin of the GLSL text: the asset of the same name with ".metal" added
    String path = Shader::ResolvePlatformSourcePath(source->GetPath());
    bool twin = path != source->GetPath();

    // The built file is read anew: a loaded asset keeps its first text until the page restarts
    String text = FileSystem::ReadFile(o2Assets.GetBuiltAssetsPath() + path);
    if (text.IsEmpty())
    {
        AssetRef<BinaryAsset> asset = twin ? AssetRef<BinaryAsset>(path) : source;
        if (asset && asset->GetData() && asset->GetDataSize() > 0)
            text = String(std::string(asset->GetData(), asset->GetDataSize()));
    }

    if (text.IsEmpty())
    {
        o2Debug.LogError(String("Shader text is not found: ") + path);
        return nullptr;
    }

    // The lines that take in another text of the shaders' folder
    const String includeMark = "#include \"";
    for (int start = text.Find(includeMark); start >= 0; start = text.Find(includeMark, start))
    {
        int nameStart = start + includeMark.Length();
        int nameEnd = text.Find("\"", nameStart);
        if (nameEnd < 0)
            break;

        String name = text.SubStr(nameStart, nameEnd);
        String includePath = Shader::ResolvePlatformSourcePath(String("Shaders/") + name);
        String included = FileSystem::ReadFile(o2Assets.GetBuiltAssetsPath() + includePath);
        if (included.IsEmpty())
        {
            AssetRef<BinaryAsset> asset(includePath);
            if (asset && asset->GetData() && asset->GetDataSize() > 0)
                included = String(std::string(asset->GetData(), asset->GetDataSize()));
        }

        if (included.IsEmpty())
        {
            o2Debug.LogError(String("Shader include is not found: ") + includePath + " in " + path);
            return nullptr;
        }

        text = text.SubStr(0, start) + included + text.SubStr(nameEnd + 1);
        start += included.Length();
    }

    if (!defines.IsEmpty())
    {
        String lines;
        for (auto& define : defines)
            lines += String("#define ") + define + "\n";

        // GLSL wants its #version first
        int top = text.StartsWith("#version") ? text.Find("\n") + 1 : 0;
        text = text.SubStr(0, top) + lines + text.SubStr(top);
    }

    auto shader = mmake<Shader>();
    shader->SetFileName(path);
    if (!shader->Compile(text, type))
    {
        o2Debug.LogError(String("Shader is not compiled: ") + path);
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
// --- META ---

ENUM_META(SceneLighting::ShadowLayer, SceneLighting__ShadowLayer)
{
    ENUM_ENTRY(All);
    ENUM_ENTRY(Moving);
    ENUM_ENTRY(Still);
}
END_ENUM_META;

ENUM_META(SceneLighting::PropsTile, SceneLighting__PropsTile)
{
    ENUM_ENTRY(Bark);
    ENUM_ENTRY(Cliff);
    ENUM_ENTRY(Cloth);
    ENUM_ENTRY(Crops);
    ENUM_ENTRY(Grass);
    ENUM_ENTRY(Leaves);
    ENUM_ENTRY(Masonry);
    ENUM_ENTRY(Metal);
    ENUM_ENTRY(Needles);
    ENUM_ENTRY(Plain);
    ENUM_ENTRY(Planks);
    ENUM_ENTRY(Plaster);
    ENUM_ENTRY(Rock);
    ENUM_ENTRY(Roof);
    ENUM_ENTRY(Soil);
    ENUM_ENTRY(Straw);
}
END_ENUM_META;
// --- END META ---
