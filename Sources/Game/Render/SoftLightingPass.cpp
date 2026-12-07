#include "o2/stdafx.h"
#include "Debug/PerfMeter.h"
#include "SoftLightingPass.h"

#include "Render/SceneLighting.h"
#include "Render/StableShadowPass.h"
#include "o2/Render/Pipeline/RenderPipeline.h"
#include "o2/Render/Render.h"
#include "o2/Scene/CameraActor.h"
#include "o2/Utils/System/Time/Time.h"

#include <cmath>

namespace
{
    Ref<ShaderParamFloatVector> AddVector(const Ref<Material>& material, const String& name, int vectors)
    {
        Vector<float> values;
        values.Resize(vectors*4);
        for (int i = 0; i < values.Count(); i++)
            values[i] = 0.0f;

        auto param = mmake<ShaderParamFloatVector>(name, values);
        material->AddParam(param);
        return param;
    }

    void AddColor(Vector<float>& values, const Color4& color, float scale)
    {
        values.Add((float)color.r/255.0f*scale);
        values.Add((float)color.g/255.0f*scale);
        values.Add((float)color.b/255.0f*scale);
    }

    void AddPoint(Vector<float>& values, const Vec3F& point)
    {
        values.Add(point.x);
        values.Add(point.y);
        values.Add(point.z);
    }
}

SoftLightingPass::SoftLightingPass()
{}

SoftLightingPass::SoftLightingPass(const SoftLightingPass& other):
    DeferredLightingPass(other), skyColor(other.skyColor), groundColor(other.groundColor), ambient(other.ambient),
    sunWrap(other.sunWrap), shadowStrength(other.shadowStrength), shadowSoftness(other.shadowSoftness),
    shadowBias(other.shadowBias), normalOffset(other.normalOffset), rimStrength(other.rimStrength),
    fogColor(other.fogColor), fogStart(other.fogStart), fogEnd(other.fogEnd), fogMax(other.fogMax),
    groundNoise(other.groundNoise), groundNoiseScale(other.groundNoiseScale), aimColor(other.aimColor),
    aimOpacity(other.aimOpacity), aimSpin(other.aimSpin), aimPulse(other.aimPulse), waterColor(other.waterColor),
    waveSize(other.waveSize), occlusionRadius(other.occlusionRadius), occlusionStrength(other.occlusionStrength),
    ownMaterial(other.ownMaterial),
    flipY(other.flipY), shadowFlipY(other.shadowFlipY), debugView(other.debugView), vertexShader(other.vertexShader),
    fragmentShader(other.fragmentShader), pieceVertexShader(other.pieceVertexShader), pieceFragmentShader(other.pieceFragmentShader),
    terrainFragmentShader(other.terrainFragmentShader), waterFragmentShader(other.waterFragmentShader), groundDetail(other.groundDetail), groundFlowers(other.groundFlowers),
    groundTexture(other.groundTexture), groundTile(other.groundTile), grassTint(other.grassTint),
    horizonFogStart(other.horizonFogStart), horizonFogEnd(other.horizonFogEnd),
    cloudShadows(other.cloudShadows), cloudSize(other.cloudSize), cloudSpeed(other.cloudSpeed), specular(other.specular),
    shoreFoam(other.shoreFoam), scorchDarkness(other.scorchDarkness)
{}

SoftLightingPass::~SoftLightingPass()
{
    if (mPieceMaterial && SceneLighting::GetPieceMaterial() == mPieceMaterial)
        SceneLighting::SetPieceMaterial(nullptr);

    if (mTerrainMaterial && SceneLighting::GetTerrainMaterial() == mTerrainMaterial)
        SceneLighting::SetTerrainMaterial(nullptr);

    if (mWaterMaterial && SceneLighting::GetWaterMaterial() == mWaterMaterial)
        SceneLighting::SetWaterMaterial(nullptr);
}

// The G-buffer materials of the castle: the pieces with the char and the coal of burning wood, the ground
// with its details, the water. Each is given to the castle through the SceneLighting
void SoftLightingPass::EnsurePieceMaterial()
{
    if (mPieceFailed || mPieceMaterial || mTerrainMaterial)
    {
        if (mTerrainMaterial && mGroundParam)
        {
            // The low quality keeps the plain ground: the details cost the most on the weakest phones
            float detail = SceneLighting::GetQuality() > 0 ? groundDetail : 0.0f;
            float level = 0.0f;
            bool water = SceneLighting::GetWater(level);
            Vec2F start, gate, end;
            float road = SceneLighting::GetRoad(start, gate, end);
            RectF rect = SceneLighting::GetTextureRect(groundTexture);
            bool textured = groundTexture && mGroundTextureBound && detail > 0.0f;
            mGroundParam->SetValue({ detail, groundFlowers, water ? level : -1e6f, textured ? 1.0f : 0.0f,
                                     rect.left, rect.top, rect.right, rect.bottom,
                                     start.x, start.y, gate.x, gate.y,
                                     end.x, end.y, road, Math::Max(groundTile, 10.0f),
                                     grassTint.RF(), grassTint.GF(), grassTint.BF(), SceneLighting::IsGroundDetailed() ? 1.0f : 0.0f });
            mTerrainMaterial->InvalidateHash();
        }

        return;
    }

    mPieceFailed = true;
    if (!pieceVertexShader || !o2Render.IsMRTSupported())
        return;

    auto vertex = SceneLighting::CompileShader(pieceVertexShader, Shader::Type::Vertex);
    if (!vertex)
        return;

    mPieceMaterial = MakeSurfaceMaterial(vertex, pieceFragmentShader, "u_burn", 2, nullptr);
    mTerrainMaterial = MakeSurfaceMaterial(vertex, terrainFragmentShader, "u_ground", 5, &mGroundParam, "u_groundTex");
    mWaterMaterial = MakeSurfaceMaterial(vertex, waterFragmentShader, String(), 0, nullptr);
    if (mTerrainMaterial && groundTexture)
    {
        TextureRef texture = groundTexture->GetTextureSource().texture;
        if (texture)
        {
            mTerrainMaterial->SetSamplerTextureOverride("u_groundTex", texture);
            mGroundTextureBound = true;
        }
    }
    SceneLighting::SetPieceMaterial(mPieceMaterial);
    SceneLighting::SetTerrainMaterial(mTerrainMaterial);
    SceneLighting::SetWaterMaterial(mWaterMaterial);
    mPieceFailed = !mPieceMaterial && !mTerrainMaterial;
}

Ref<Material> SoftLightingPass::MakeSurfaceMaterial(const Ref<Shader>& vertex, const AssetRef<BinaryAsset>& fragmentShader,
                                                    const String& param, int vectors, Ref<ShaderParamFloatVector>* made,
                                                    const String& sampler)
{
    auto fragment = SceneLighting::CompileShader(fragmentShader, Shader::Type::Fragment);
    if (!fragment)
        return nullptr;

    auto material = mmake<Material>();
    material->SetVertexShader(vertex);
    material->SetFragmentShader(fragment);
    if (!sampler.IsEmpty())
    {
        TextureSampler textureSampler;
        textureSampler.samplerUniformName = sampler;
        material->AddTextureSampler(textureSampler);
    }

    material->SetColorAttachmentFormats({ TextureFormat::R8G8B8A8, TextureFormat::R16G16B16A16F, TextureFormat::R16G16B16A16F });
    if (vectors > 0)
    {
        auto values = AddVector(material, param, vectors);
        if (made)
            *made = values;
    }

    if (!material->Build())
    {
        o2Debug.LogError(String("SoftLightingPass: the G-buffer shader is not linked: ") + fragmentShader->GetPath());
        return nullptr;
    }

    return material;
}

void SoftLightingPass::Execute(RenderPassContext& context)
{
    PerfMeter::Scope perfScope("light");
    EnsurePieceMaterial();

    if (ownMaterial)
    {
        ExecuteOwn(context);
        return;
    }

    // The engine's material gets the shader once it is made; the engine binds the G-buffer and the
    // shadow map to it and draws the frame
    if (!mPatched && !mMaterialFailed && DeferredLightingPass::EnsureResources() && !PatchEngineMaterial())
        mMaterialFailed = true;

    if (mPatched)
        UpdateParams(context, mMaterial, false);

    DeferredLightingPass::Execute(context);
    LogState(mMaterial);
}

bool SoftLightingPass::PatchEngineMaterial()
{
    auto fragment = SceneLighting::CompileShader(fragmentShader, Shader::Type::Fragment);
    if (!fragment || !mMaterial)
        return false;

    Ref<Shader> original = mMaterial->GetFragmentShader();
    mMaterial->SetFragmentShader(fragment);
    AddParams(mMaterial);

    if (!mMaterial->Build())
    {
        o2Debug.LogError("SoftLightingPass: the lighting shader is not linked, the engine's lighting is used");
        mMaterial->SetFragmentShader(original);
        mMaterial->Build();
        return false;
    }

    mPatched = true;
    return true;
}

void SoftLightingPass::LogState(const Ref<Material>& material)
{
    float now = o2Time.GetApplicationTime();
    if (now < mStateLogTime)
        return;

    mStateLogTime = now + 5.0f;

    TextureRef target = o2Render.GetRenderTexture();
    o2Debug.LogStr(String("SoftLightingPass: own ") + String(ownMaterial ? 1 : 0) + ", patched " + String(mPatched ? 1 : 0) +
                   ", failed " + String(mMaterialFailed ? 1 : 0) + ", ready " + String(material && material->IsReady() ? 1 : 0) +
                   ", compatible " + String(material && o2Render.IsMaterialCompatibleWithCurrentTargets(material) ? 1 : 0) +
                   ", channels " + String(material ? material->GetTotalTextureChannelsCount() : 0) + ", target " +
                   (target ? String((int)target->GetFormat()) : String("screen")));
}

void SoftLightingPass::ExecuteOwn(RenderPassContext& context)
{
    Ref<GBufferPass> gbuffer = context.pipeline ? context.pipeline->GetPass<GBufferPass>() : nullptr;
    if (!gbuffer || !EnsureOwnResources())
    {
        DeferredLightingPass::Execute(context);
        return;
    }

    Ref<Material> previousOverride = o2Render.GetOverrideMaterial();
    Ref<Material> previousMaterial = o2Render.GetCurrentMaterial();

    o2Render.SetOverrideMaterial(nullptr);
    o2Render.SetDepthTestEnabled(false);

    Vec2I size = o2Render.GetCurrentResolution();
    UpdateQuad(size);
    UpdateParams(context, mOwnMaterial, true);

    mOwnMaterial->SetSamplerTextureOverride("u_normalsTex", gbuffer->GetNormalsTarget());
    mOwnMaterial->SetSamplerTextureOverride("u_positionsTex", gbuffer->GetPositionsTarget());
    mOwnMaterial->InvalidateHash();

    o2Render.SetCamera(Camera::FixedSize(Vec2F((float)size.x, (float)size.y)));
    o2Render.BindMaterial(mOwnMaterial);
    o2Render.DrawBuffer(PrimitiveType::Polygon, mOwnQuad->GetVertices<Vertex>(), mOwnQuad->vertexCount,
                        mOwnQuad->GetIndexes(), mOwnQuad->polyCount, mOwnMaterial, gbuffer->GetAlbedoTarget(), RectI(), true);
    LogState(mOwnMaterial);
    o2Render.BindMaterial(previousMaterial ? previousMaterial : o2Render.GetDefaultMaterial());
    o2Render.SetCamera(context.camera);
    o2Render.SetOverrideMaterial(previousOverride);
}

bool SoftLightingPass::EnsureOwnResources()
{
    if (mOwnMaterial)
        return true;

    if (mMaterialFailed || !vertexShader || !fragmentShader)
        return false;

    auto vertex = SceneLighting::CompileShader(vertexShader, Shader::Type::Vertex);
    auto fragment = SceneLighting::CompileShader(fragmentShader, Shader::Type::Fragment);
    if (!vertex || !fragment)
    {
        mMaterialFailed = true;
        return false;
    }

    mOwnMaterial = mmake<Material>();
    mOwnMaterial->SetVertexShader(vertex);
    mOwnMaterial->SetFragmentShader(fragment);

    const char* samplers[] = { "u_normalsTex", "u_positionsTex", "u_shadowMap" };
    for (const char* name : samplers)
    {
        TextureSampler sampler;
        sampler.samplerUniformName = name;
        mOwnMaterial->AddTextureSampler(sampler);
    }

    AddParams(mOwnMaterial);

    if (!mOwnMaterial->Build())
    {
        o2Debug.LogError("SoftLightingPass: the lighting material is not built, the engine's lighting is used");
        mOwnMaterial = nullptr;
        mMaterialFailed = true;
        return false;
    }

    mBlank = TextureRef(Vec2I(1, 1), TextureFormat::R16G16B16A16F, Texture::Usage::RenderTarget);
    mOwnQuad = mmake<Mesh>(TextureRef(), 4, 2);

    return true;
}

void SoftLightingPass::AddParams(const Ref<Material>& material)
{
    mSunParam = AddVector(material, "u_sun", 2);
    mAmbientParam = AddVector(material, "u_skyLight", 2);
    mShadowMatrixParam = AddVector(material, "u_shadowVP", 4);
    mShadowParam = AddVector(material, "u_shadow", 3);
    mViewParam = AddVector(material, "u_view", 2);
    mAimParam = AddVector(material, "u_aim", 3);
    mMiscParam = AddVector(material, "u_misc", 2);
    mGlowParam = AddVector(material, "u_glow", SceneLighting::maxGlows*3);
    mExtraParam = AddVector(material, "u_extra", 3);
    mLookParam = AddVector(material, "u_look", 2);
    mScorchParam = AddVector(material, "u_scorch", SceneLighting::maxScorches*2);
}

// A quad over the whole target, in the space of a camera of the target's size
void SoftLightingPass::UpdateQuad(const Vec2I& size)
{
    if (mQuadSize == size && mQuadFlipped == flipY)
        return;

    Ref<Mesh> quad = mOwnQuad;

    mQuadSize = size;
    mQuadFlipped = flipY;

    float halfWidth = (float)size.x*0.5f;
    float halfHeight = (float)size.y*0.5f;
    float topV = flipY ? 1.0f : 0.0f;
    float bottomV = 1.0f - topV;
    UInt white = Color4::White().ABGR();

    Vertex* vertices = quad->GetVertices<Vertex>();
    vertices[0] = Vertex(-halfWidth, halfHeight, 0.0f, white, 0.0f, topV);
    vertices[1] = Vertex(halfWidth, halfHeight, 0.0f, white, 1.0f, topV);
    vertices[2] = Vertex(halfWidth, -halfHeight, 0.0f, white, 1.0f, bottomV);
    vertices[3] = Vertex(-halfWidth, -halfHeight, 0.0f, white, 0.0f, bottomV);

    VertexIndex* indexes = quad->GetIndexes();
    const VertexIndex triangles[6] = { 0, 1, 2, 0, 2, 3 };
    for (int i = 0; i < 6; i++)
        indexes[i] = triangles[i];

    quad->vertexCount = 4;
    quad->polyCount = 2;
}

void SoftLightingPass::UpdateParams(RenderPassContext& context, const Ref<Material>& material, bool bindShadows)
{
    auto sun = StableShadowPass::FindSun();
    Vec3F toSun(0.3f, -0.5f, 0.8f);
    Color4 sunColor = Color4::White();
    float sunIntensity = 0.0f;
    if (sun)
    {
        toSun = sun->GetWorldDirection()*-1.0f;
        sunColor = sun->GetColor();
        sunIntensity = sun->GetIntensity();
    }

    toSun = toSun.Normalized();

    Vector<float> values;
    AddPoint(values, toSun);
    values.Add(sunWrap);
    AddColor(values, sunColor, sunIntensity);
    values.Add(0.0f);
    mSunParam->SetValue(values);

    values.Clear();
    AddColor(values, skyColor, ambient);
    values.Add(0.0f);
    AddColor(values, groundColor, ambient);
    values.Add(rimStrength);
    mAmbientParam->SetValue(values);

    Ref<StableShadowPass> shadows = context.pipeline ? context.pipeline->GetPass<StableShadowPass>() : nullptr;
    bool hasShadows = shadows && shadows->IsReady();

    if (bindShadows)
        material->SetSamplerTextureOverride("u_shadowMap", hasShadows ? shadows->GetShadowMap() : mBlank);

    values.Clear();
    if (hasShadows)
    {
        mShadowMatrixParam->SetValue(shadows->GetLightViewProj());

        float texel = shadows->GetTexelSize();
        float mapTexel = 1.0f/(float)Math::Max(shadows->GetMapSize(), 1);

        AddPoint(values, shadows->GetDirection());
        values.Add(shadows->GetDepthNear());
        values.Add(shadows->GetDepthScale());
        values.Add(shadowBias*shadows->GetDepthScale());
        values.Add(normalOffset*texel);
        values.Add(shadowSoftness*mapTexel);
        values.Add(1.0f);
        values.Add(Math::Clamp01(shadowStrength));
        values.Add(shadowFlipY ? 1.0f : 0.0f);
        values.Add((float)SceneLighting::GetShadowSamples());
    }
    else
    {
        for (int i = 0; i < 12; i++)
            values.Add(0.0f);

        values[4] = 1.0f;
    }

    mShadowParam->SetValue(values);

    Vec3F cameraPosition;
    if (context.cameraActor)
        cameraPosition = context.cameraActor->transform->GetWorldPosition();

    SceneLighting::SetViewPoint(cameraPosition);

    values.Clear();
    AddPoint(values, cameraPosition);
    values.Add(fogStart);
    AddColor(values, fogColor, 1.0f);
    values.Add(fogEnd);
    mViewParam->SetValue(values);

    const SceneLighting::AimMark& mark = SceneLighting::GetAimMark();
    values.Clear();
    AddPoint(values, mark.point);
    values.Add(Math::Max(mark.radius, 1.0f));
    AddPoint(values, mark.direction.Normalized());
    values.Add(Math::Max(mark.depth, 1.0f));
    AddColor(values, aimColor, 1.0f);
    values.Add(mark.visible ? aimOpacity : 0.0f);
    mAimParam->SetValue(values);

    values.Clear();
    values.Add(o2Time.GetApplicationTime());
    values.Add((float)debugView);
    values.Add(groundNoise);
    values.Add(Math::Max(groundNoiseScale, 1.0f));
    values.Add(fogMax);
    values.Add(aimSpin);
    values.Add(aimPulse);
    values.Add(0.0f);
    mMiscParam->SetValue(values);

    // Lights of the explosions and the fires: position and reach, color by strength, the moment and the length
    SceneLighting::Glow glows[SceneLighting::maxGlows];
    int glowsCount = SceneLighting::CollectGlows(glows, SceneLighting::maxGlows);
    values.Clear();
    for (int i = 0; i < SceneLighting::maxGlows; i++)
    {
        bool used = i < glowsCount;
        AddPoint(values, used ? glows[i].position : Vec3F());
        values.Add(used ? Math::Max(glows[i].radius, 1.0f) : 1.0f);
        AddColor(values, used ? glows[i].color : Color4::Black(), used ? glows[i].intensity : 0.0f);
        values.Add(0.0f);
        values.Add(used ? glows[i].start : 0.0f);
        values.Add(used ? glows[i].duration : 1.0f);
        values.Add(0.0f);
        values.Add(0.0f);
    }

    mGlowParam->SetValue(values);

    float level = 0.0f;
    bool water = SceneLighting::GetWater(level);
    Vec2I resolution = o2Render.GetCurrentResolution();
    float fov = context.cameraActor ? context.cameraActor->GetFov() : Math::Deg2rad(64.0f);
    float focal = (float)Math::Max(resolution.y, 1)*0.5f/Math::Max(std::tan(fov*0.5f), 0.01f);

    values.Clear();
    values.Add(level);
    values.Add(water ? 1.0f : 0.0f);
    values.Add(SceneLighting::IsOcclusionOn() ? occlusionStrength : 0.0f);
    values.Add(Math::Max(waveSize, 1.0f));
    values.Add(1.0f/(float)Math::Max(resolution.x, 1));
    values.Add(1.0f/(float)Math::Max(resolution.y, 1));
    values.Add(focal);
    values.Add(occlusionRadius);
    AddColor(values, waterColor, 1.0f);
    values.Add(0.0f);
    mExtraParam->SetValue(values);

    // Scorches of the explosions: the middle and the radius, then the strength, the seed of the edge and the darkness
    SceneLighting::Scorch scorches[SceneLighting::maxScorches];
    int scorchesCount = SceneLighting::CollectScorches(scorches, SceneLighting::maxScorches);
    values.Clear();
    for (int i = 0; i < SceneLighting::maxScorches; i++)
    {
        bool used = i < scorchesCount;
        AddPoint(values, used ? scorches[i].position : Vec3F());
        values.Add(used ? scorches[i].radius : 0.0f);
        values.Add(used ? scorches[i].strength*scorchDarkness : 0.0f);
        values.Add(used ? scorches[i].seed : 0.0f);
        values.Add(0.0f);
        values.Add(0.0f);
    }

    mScorchParam->SetValue(values);

    values.Clear();
    values.Add(cloudShadows);
    values.Add(1.0f/Math::Max(cloudSize, 1.0f));
    values.Add(cloudSpeed.x);
    values.Add(cloudSpeed.y);
    values.Add(specular);
    values.Add(shoreFoam);
    values.Add(horizonFogStart);
    values.Add(Math::Max(horizonFogEnd, horizonFogStart + 1.0f));
    mLookParam->SetValue(values);

    material->InvalidateHash();
}
// --- META ---

DECLARE_CLASS(SoftLightingPass, SoftLightingPass);
// --- END META ---
