#include "o2/stdafx.h"
#include "ForwardScenePass.h"

#include "Debug/PerfMeter.h"
#include "Render/SceneLighting.h"
#include "Render/StableShadowPass.h"
#include "o2/Integration.h"
#include "o2/Render/Pipeline/RenderPipeline.h"
#include "o2/Render/Pipeline/ScenePasses.h"
#include "o2/Render/Render.h"
#include "o2/Render/Resources/RenderGeometry.h"
#include "o2/Scene/CameraActor.h"
#include "o2/Scene/SceneDrawableCategory.h"
#include "o2/Utils/System/Time/Time.h"

#include <cmath>

namespace
{
    // The lighting every lit material gets each frame: the name and the count of its float4
    const char* const kLightNames[] = { "u_sun", "u_skyLight", "u_shadowVP", "u_shadow", "u_view", "u_aim", "u_misc",
                                        "u_glow", "u_extra", "u_look", "u_scorch", "u_grade" };
    const int kLightSizes[] = { 2, 2, 4, 3, 2, 3, 2, SceneLighting::maxGlows*3, 3, 2, SceneLighting::maxScorches*2, 6 };
    const int kLightCount = sizeof(kLightSizes)/sizeof(kLightSizes[0]);

    enum Light { Sun, SkyLight, ShadowVP, Shadow, View, Aim, Misc, Glow, Extra, Look, Scorch, Grade };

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
        values.Add(color.RF()*scale);
        values.Add(color.GF()*scale);
        values.Add(color.BF()*scale);
    }

    void AddPoint(Vector<float>& values, const Vec3F& point)
    {
        values.Add(point.x);
        values.Add(point.y);
        values.Add(point.z);
    }

    void FillQuad(const Ref<Mesh>& quad, const Vec2I& size, bool flip)
    {
        float halfWidth = (float)size.x*0.5f;
        float halfHeight = (float)size.y*0.5f;
        float topV = flip ? 0.0f : 1.0f;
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

    struct DomeIndexes: public RefCounterable
    {
        Vector<VertexIndex> indexes;
    };
}

namespace
{
    Color4 LerpColor(const Color4& a, const Color4& b, float t)
    {
        auto channel = [t](int x, int y) { return Math::Clamp((int)std::lround((float)x + (float)(y - x)*t), 0, 255); };
        return Color4(channel(a.r, b.r), channel(a.g, b.g), channel(a.b, b.b), channel(a.a, b.a));
    }
}

ForwardScenePass::ForwardScenePass()
{}

ForwardScenePass::ForwardScenePass(const ForwardScenePass& other):
    RenderPass(other), fillColor(other.fillColor), skyColor(other.skyColor), groundColor(other.groundColor),
    ambient(other.ambient), sunWrap(other.sunWrap), shadowStrength(other.shadowStrength),
    shadowSoftness(other.shadowSoftness), shadowBias(other.shadowBias), normalOffset(other.normalOffset),
    rimStrength(other.rimStrength), fogColor(other.fogColor), fogStart(other.fogStart), fogEnd(other.fogEnd),
    fogMax(other.fogMax), horizonFogStart(other.horizonFogStart), horizonFogEnd(other.horizonFogEnd),
    groundNoise(other.groundNoise), groundNoiseScale(other.groundNoiseScale), cloudShadows(other.cloudShadows),
    cloudSize(other.cloudSize), cloudSpeed(other.cloudSpeed), specular(other.specular),
    scorchDarkness(other.scorchDarkness), aimColor(other.aimColor), aimOpacity(other.aimOpacity),
    aimFill(other.aimFill), waterColor(other.waterColor), waveSize(other.waveSize),
    shoreFoam(other.shoreFoam), shadowFlipY(other.shadowFlipY), groundDetail(other.groundDetail),
    groundFlowers(other.groundFlowers), groundTexture(other.groundTexture), groundTile(other.groundTile),
    groundCache(other.groundCache), groundCacheShift(other.groundCacheShift),
    groundCacheAcross(other.groundCacheAcross),
    grassTint(other.grassTint), propsTexture(other.propsTexture),
    skyTexture(other.skyTexture), hillsTexture(other.hillsTexture),
    skyHeight(other.skyHeight), skyWraps(other.skyWraps), hillsWraps(other.hillsWraps), hillsRise(other.hillsRise),
    hillsSink(other.hillsSink), hillsHaze(other.hillsHaze), sunGlow(other.sunGlow), zenith(other.zenith),
    skyTint(other.skyTint), overcast(other.overcast), overcastColor(other.overcastColor), skyRadius(other.skyRadius),
    saturation(other.saturation), contrast(other.contrast), brightness(other.brightness),
    shadowTint(other.shadowTint), highlightTint(other.highlightTint), exposure(other.exposure),
    filmic(other.filmic), lift(other.lift), liftColor(other.liftColor), midTint(other.midTint),
    midTintStrength(other.midTintStrength), flipFrame(other.flipFrame), glassBend(other.glassBend),
    glassRipple(other.glassRipple), glassTint(other.glassTint), glassMirror(other.glassMirror),
    glassGlint(other.glassGlint), glassCopyScale(other.glassCopyScale),
    surfaceVertexShader(other.surfaceVertexShader), surfaceFragmentShader(other.surfaceFragmentShader),
    pieceVertexShader(other.pieceVertexShader), pieceFragmentShader(other.pieceFragmentShader),
    splinterFragmentShader(other.splinterFragmentShader),
    terrainFragmentShader(other.terrainFragmentShader), waterFragmentShader(other.waterFragmentShader),
    propsFragmentShader(other.propsFragmentShader), skyVertexShader(other.skyVertexShader),
    skyFragmentShader(other.skyFragmentShader), glassVertexShader(other.glassVertexShader),
    glassFragmentShader(other.glassFragmentShader)
{}

ForwardScenePass::~ForwardScenePass()
{
    auto giveBack = [](const LitMaterial& lit, const Ref<Material>& (*get)(), void (*set)(const Ref<Material>&))
    {
        if (lit.material && get() == lit.material)
            set(nullptr);
    };

    giveBack(mPiece, SceneLighting::GetPieceMaterial, SceneLighting::SetPieceMaterial);
    giveBack(mPiecePlain, SceneLighting::GetPiecePlainMaterial, SceneLighting::SetPiecePlainMaterial);
    giveBack(mSplinter, SceneLighting::GetSplinterMaterial, SceneLighting::SetSplinterMaterial);
    giveBack(mPieceProps, SceneLighting::GetPiecePropsMaterial, SceneLighting::SetPiecePropsMaterial);
    giveBack(mTerrain, SceneLighting::GetTerrainMaterial, SceneLighting::SetTerrainMaterial);
    giveBack(mGroundCached, SceneLighting::GetTerrainMaterial, SceneLighting::SetTerrainMaterial);
    giveBack(mWater, SceneLighting::GetWaterMaterial, SceneLighting::SetWaterMaterial);
    giveBack(mProps, SceneLighting::GetPropsMaterial, SceneLighting::SetPropsMaterial);
    giveBack(mPropsSolid, SceneLighting::GetPropsSolidMaterial, SceneLighting::SetPropsSolidMaterial);
    giveBack(mGlass, SceneLighting::GetGlassMaterial, SceneLighting::SetGlassMaterial);
}

const Vector<float>& ForwardScenePass::GetGrade() const
{
    return mGrade;
}

ForwardScenePass::LitMaterial ForwardScenePass::MakeLit(const Ref<Shader>& vertex,
                                                        const AssetRef<BinaryAsset>& fragmentShader,
                                                        const Vector<String>& samplers, const String& extraParam,
                                                        int extraVectors, Ref<ShaderParamFloatVector>* extra,
                                                        const Vector<String>& defines)
{
    LitMaterial lit;
    auto fragment = vertex ? SceneLighting::CompileShader(fragmentShader, Shader::Type::Fragment, defines) : nullptr;
    if (!fragment)
        return lit;

    auto material = mmake<Material>();
    material->SetVertexShader(vertex);
    material->SetFragmentShader(fragment);

    TextureSampler shadowSampler;
    shadowSampler.samplerUniformName = "u_shadowMap";
    material->AddTextureSampler(shadowSampler);
    for (auto& name : samplers)
    {
        TextureSampler sampler;
        sampler.samplerUniformName = name;
        material->AddTextureSampler(sampler);
    }

#if !defined(PLATFORM_MAC) && !defined(PLATFORM_IOS)
    TextureSampler noiseSampler;
    noiseSampler.samplerUniformName = "u_noiseTex";
    material->AddTextureSampler(noiseSampler);

    TextureSampler gradeSampler;
    gradeSampler.samplerUniformName = "u_gradeTable";
    material->AddTextureSampler(gradeSampler);
#endif

    for (int i = 0; i < kLightCount; i++)
        lit.params.Add(AddVector(material, kLightNames[i], kLightSizes[i]));

    if (extraVectors > 0)
    {
        auto param = AddVector(material, extraParam, extraVectors);
        if (extra)
            *extra = param;
    }

    if (!material->Build())
    {
        o2Debug.LogError(String("ForwardScenePass: the shader is not linked: ") + fragmentShader->GetPath());
        lit.params.Clear();
        return lit;
    }

#if !defined(PLATFORM_MAC) && !defined(PLATFORM_IOS)
    material->SetSamplerTextureOverride("u_noiseTex", mNoise);
    material->SetSamplerTextureOverride("u_gradeTable", mGradeTable);
#endif

    lit.material = material;
    return lit;
}

bool ForwardScenePass::EnsureMaterials()
{
    if (mSurface.material)
        return true;

    if (mFailed)
        return false;

    mFailed = true;
    if (!mNoise)
    {
        // One filtered read of these replaces four sine hashes in the GL shaders, most of the ground's cost
        const int side = 512;
        std::vector<Byte> texels((size_t)side*side*4);
        UInt state = 2463534242u;
        for (auto& texel : texels)
        {
            state ^= state << 13;
            state ^= state >> 17;
            state ^= state << 5;
            texel = (Byte)(state >> 24);
        }

        auto noise = mmake<Texture>();
        noise->Create(Vec2I(side, side), texels.data(), TextureFormat::R8G8B8A8);
        noise->SetWrap(Texture::Wrap::Repeat);
        mNoise = TextureRef(noise);
    }

    auto surfaceVertex = SceneLighting::CompileShader(surfaceVertexShader, Shader::Type::Vertex);
    auto pieceVertex = SceneLighting::CompileShader(pieceVertexShader, Shader::Type::Vertex);

#if !defined(PLATFORM_MAC) && !defined(PLATFORM_IOS)
    // The grading's tone costs a phone more than all the rest of the lighting: the shaders read it from a table
    mGradeTable = TextureRef(Vec2I(1024, 32), TextureFormat::R8G8B8A8, Texture::Usage::RenderTarget);
    mGradeTable->SetDepthKept(false);
    auto tableFragment = surfaceVertex ? SceneLighting::CompileShader(surfaceFragmentShader, Shader::Type::Fragment,
                                                                      { "GRADE_TABLE_MAKER" }) : nullptr;
    if (tableFragment)
    {
        auto maker = mmake<Material>();
        maker->SetVertexShader(surfaceVertex);
        maker->SetFragmentShader(tableFragment);
        mGradeTableParam = AddVector(maker, "u_grade", 6);
        maker->SetBlendMode(BlendMode::Opaque);
        if (maker->Build())
            mGradeTableMaker = maker;
    }

    mGradeTableQuad = mmake<Mesh>(TextureRef(), 4, 2);
    mGradeTableOf.Clear();
#endif

    mSurface = MakeLit(surfaceVertex, surfaceFragmentShader, {}, String(), 0, nullptr);
    mPiece = MakeLit(pieceVertex, pieceFragmentShader, {}, "u_burn", 2, nullptr);
    mPiecePlain = MakeLit(surfaceVertex, pieceFragmentShader, {}, "u_burn", 2, nullptr);
    if (splinterFragmentShader)
        mSplinter = MakeLit(pieceVertex, splinterFragmentShader, {}, "u_burn", 2, nullptr);
    mTerrain = MakeLit(surfaceVertex, terrainFragmentShader, { "u_groundTex", "u_fieldsTex", "u_paintTex" },
                       "u_ground", 8, &mGroundParam);
    mWater = MakeLit(surfaceVertex, waterFragmentShader, {}, String(), 0, nullptr);
#if defined(PLATFORM_ANDROID) || defined(PLATFORM_IOS)
    // Painting the ground is most of a phone's frame: its colors are baked around the view and only lit each frame
    mGroundBake = MakeLit(surfaceVertex, terrainFragmentShader, { "u_groundTex", "u_fieldsTex", "u_paintTex" },
                          "u_ground", 8, &mGroundBakeParam, { "GROUND_BAKE" });
    mGroundCached = MakeLit(surfaceVertex, terrainFragmentShader,
                            { "u_cache0", "u_cache1", "u_cache2", "u_cache3", "u_cache4", "u_cache5" }, "u_cache",
                            GroundCache::rings + 1, &mCacheParam, { "GROUND_CACHE" });
    mGroundCache.Reset();
    mCacheBound = false;
    mGroundCacheOf.Clear();
#endif
    if (glassVertexShader && glassFragmentShader)
    {
        auto glassVertex = SceneLighting::CompileShader(glassVertexShader, Shader::Type::Vertex);
        mGlass = MakeLit(glassVertex, glassFragmentShader, { "u_sceneTex" }, "u_glass", 2, &mGlassParam);
    }
    if (!mSurface.material)
        return false;

    TextureRef propsAtlas = propsTexture ? propsTexture->GetTextureSource().texture : TextureRef();
    if (propsAtlas)
    {
        mProps = MakeLit(surfaceVertex, propsFragmentShader, { "u_propsTex" }, "u_props", 1, &mPropsParam);
        if (mProps.material)
            mProps.material->SetSamplerTextureOverride("u_propsTex", propsAtlas);

        mPropsSolid = MakeLit(surfaceVertex, propsFragmentShader, { "u_propsTex" }, "u_props", 1, &mPropsSolidParam,
                              { "PROPS_SOLID" });
        if (mPropsSolid.material)
            mPropsSolid.material->SetSamplerTextureOverride("u_propsTex", propsAtlas);

        mPieceProps = MakeLit(pieceVertex, propsFragmentShader, { "u_propsTex" }, "u_props", 1, &mPiecePropsParam);
        if (mPieceProps.material)
            mPieceProps.material->SetSamplerTextureOverride("u_propsTex", propsAtlas);

        SceneLighting::SetPropsAtlas(propsAtlas, SceneLighting::GetTextureRect(propsTexture));
    }

    if (mTerrain.material && groundTexture)
    {
        TextureRef texture = groundTexture->GetTextureSource().texture;
        if (texture)
        {
            mTerrain.material->SetSamplerTextureOverride("u_groundTex", texture);
            if (mGroundBake.material)
                mGroundBake.material->SetSamplerTextureOverride("u_groundTex", texture);

            mGroundBound = true;
        }
    }

    auto skyVertex = SceneLighting::CompileShader(skyVertexShader, Shader::Type::Vertex);
    auto skyFragment = skyVertex ? SceneLighting::CompileShader(skyFragmentShader, Shader::Type::Fragment) : nullptr;
    if (skyFragment)
    {
        auto sky = mmake<Material>();
        sky->SetVertexShader(skyVertex);
        sky->SetFragmentShader(skyFragment);

        TextureSampler hills;
        hills.samplerUniformName = "u_hillsTex";
        sky->AddTextureSampler(hills);
        mSkyParam = AddVector(sky, "u_sky", 8);
        mSkyGradeParam = AddVector(sky, "u_grade", 6);
        if (sky->Build())
            mSky = sky;
        else
            o2Debug.LogError("ForwardScenePass: the sky shader is not linked");
    }

    mBlank = TextureRef(Vec2I(1, 1), TextureFormat::R16G16B16A16F, Texture::Usage::RenderTarget);
    mFrameQuad = mmake<Mesh>(TextureRef(), 4, 2);
    mCopyQuad = mmake<Mesh>(TextureRef(), 4, 2);
    if (mGlass.material)
        mGlass.material->SetSamplerTextureOverride("u_sceneTex", mBlank);

    // The ground is seen from above only and the rest of these is closed or has its open parts both ways (TwoSided)
    for (auto& material : { mPiece.material, mPieceProps.material, mTerrain.material, mProps.material,
                            mPropsSolid.material, mGroundCached.material })
    {
        if (material)
            material->SetCullMode(CullMode::Back);
    }

    // All of them write whole pixels: with no blending the GPU drops the ones hidden by later ones before shading them
    for (auto& material : { mPiece.material, mPiecePlain.material, mSplinter.material, mPieceProps.material,
                            mTerrain.material, mWater.material, mProps.material, mPropsSolid.material,
                            mSurface.material, mSky, mGroundBake.material, mGroundCached.material })
    {
        if (material)
            material->SetBlendMode(BlendMode::Opaque);
    }

    SceneLighting::SetPieceMaterial(mPiece.material);
    SceneLighting::SetPiecePlainMaterial(mPiecePlain.material);
    SceneLighting::SetSplinterMaterial(mSplinter.material);
    SceneLighting::SetPiecePropsMaterial(mPieceProps.material);
    SceneLighting::SetTerrainMaterial(mTerrain.material);
    SceneLighting::SetWaterMaterial(mWater.material);
    SceneLighting::SetPropsMaterial(mProps.material);
    SceneLighting::SetPropsSolidMaterial(mPropsSolid.material);
    SceneLighting::SetGlassMaterial(mGlass.material);

    mFailed = false;
    return true;
}

void ForwardScenePass::UpdateValues(RenderPassContext& context)
{
    mValues.Resize(kLightCount);
    for (auto& values : mValues)
        values.Clear();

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

    // A storm closes the sun up and darkens the sky's light; a lightning lights everything up for a moment
    float storm = SceneLighting::GetStorm();
    float skyFlash = SceneLighting::GetSkyFlash();
    sunIntensity *= 1.0f - 0.6f*storm;
    float skyLight = ambient*(1.0f - 0.3f*storm + 1.4f*skyFlash);

    toSun = toSun.Normalized();
    AddPoint(mValues[Sun], toSun);
    mValues[Sun].Add(sunWrap);
    AddColor(mValues[Sun], sunColor, sunIntensity);
    mValues[Sun].Add(0.0f);

    AddColor(mValues[SkyLight], LerpColor(skyColor, Color4(205, 215, 255, 255), skyFlash*0.6f), skyLight);
    mValues[SkyLight].Add(0.0f);
    AddColor(mValues[SkyLight], groundColor, skyLight);
    mValues[SkyLight].Add(rimStrength);

    Ref<StableShadowPass> shadows = context.pipeline ? context.pipeline->GetPass<StableShadowPass>() : nullptr;
    bool hasShadows = shadows && shadows->IsReady();
    if (hasShadows)
    {
        mValues[ShadowVP] = shadows->GetLightViewProj();

        float texel = shadows->GetTexelSize();
        float mapTexel = 1.0f/(float)Math::Max(shadows->GetMapSize(), 1);
        AddPoint(mValues[Shadow], shadows->GetDirection());
        mValues[Shadow].Add(shadows->GetDepthNear());
        mValues[Shadow].Add(shadows->GetDepthScale());
        mValues[Shadow].Add(shadowBias*shadows->GetDepthScale());
        mValues[Shadow].Add(normalOffset*texel);
        mValues[Shadow].Add(shadowSoftness*mapTexel);
        mValues[Shadow].Add(1.0f);
        mValues[Shadow].Add(Math::Clamp01(shadowStrength));
        mValues[Shadow].Add(shadowFlipY ? 1.0f : 0.0f);
        mValues[Shadow].Add((float)SceneLighting::GetShadowSamples());
    }
    else
    {
        mValues[ShadowVP].Resize(16);
        mValues[Shadow].Resize(12);
        for (auto& value : mValues[ShadowVP])
            value = 0.0f;

        for (auto& value : mValues[Shadow])
            value = 0.0f;

        mValues[Shadow][4] = 1.0f;
    }

    Vec3F camera = context.cameraActor ? context.cameraActor->transform->GetWorldPosition()
                                       : context.camera.GetPosition();
    SceneLighting::SetViewPoint(camera);
    AddPoint(mValues[View], camera);
    mValues[View].Add(fogStart);
    AddColor(mValues[View], fogColor, 1.0f);
    mValues[View].Add(fogEnd);

    const SceneLighting::AimMark& mark = SceneLighting::GetAimMark();
    AddPoint(mValues[Aim], mark.point);
    mValues[Aim].Add(Math::Max(mark.radius, 1.0f));
    AddPoint(mValues[Aim], mark.direction.Normalized());
    mValues[Aim].Add(Math::Max(mark.depth, 1.0f));
    AddColor(mValues[Aim], aimColor, 1.0f);
    mValues[Aim].Add(mark.visible ? aimOpacity : 0.0f);

    mValues[Misc] = { o2Time.GetApplicationTime(), 0.0f, groundNoise, Math::Max(groundNoiseScale, 1.0f),
                      fogMax, Math::Clamp01(aimFill), 0.0f, 0.0f };

    SceneLighting::Glow glows[SceneLighting::maxGlows];
    int glowsCount = SceneLighting::CollectGlows(glows, SceneLighting::maxGlows);
    for (int i = 0; i < SceneLighting::maxGlows; i++)
    {
        bool used = i < glowsCount;
        AddPoint(mValues[Glow], used ? glows[i].position : Vec3F());
        mValues[Glow].Add(used ? Math::Max(glows[i].radius, 1.0f) : 0.0f);
        AddColor(mValues[Glow], used ? glows[i].color : Color4::Black(), used ? glows[i].intensity : 0.0f);
        mValues[Glow].Add(0.0f);
        mValues[Glow].Add(used ? glows[i].start : 0.0f);
        mValues[Glow].Add(used ? glows[i].duration : 1.0f);
        mValues[Glow].Add(0.0f);
        mValues[Glow].Add(0.0f);
    }

    float level = 0.0f;
    bool water = SceneLighting::GetWater(level);
    mValues[Extra] = { level, water ? 1.0f : 0.0f, 0.0f, Math::Max(waveSize, 1.0f), 0.0f, 0.0f, 0.0f, 0.0f };
    AddColor(mValues[Extra], waterColor, 1.0f);
    mValues[Extra].Add(0.0f);

    mValues[Look] = { cloudShadows, 1.0f/Math::Max(cloudSize, 1.0f), cloudSpeed.x, cloudSpeed.y, specular, shoreFoam,
                      horizonFogStart, Math::Max(horizonFogEnd, horizonFogStart + 1.0f) };

    SceneLighting::Scorch scorches[SceneLighting::maxScorches];
    int scorchesCount = SceneLighting::CollectScorches(scorches, SceneLighting::maxScorches);
    for (int i = 0; i < SceneLighting::maxScorches; i++)
    {
        bool used = i < scorchesCount;
        AddPoint(mValues[Scorch], used ? scorches[i].position : Vec3F());
        mValues[Scorch].Add(used ? scorches[i].radius : 0.0f);
        mValues[Scorch].Add(used ? scorches[i].strength*scorchDarkness : 0.0f);
        mValues[Scorch].Add(used ? scorches[i].seed : 0.0f);
        mValues[Scorch].Add(0.0f);
        mValues[Scorch].Add(0.0f);
    }

    bool scaled = false;
    Vec2I frame = DrawnSize(scaled);
    mGrade = { exposure*(1.0f - 0.18f*storm + 0.35f*skyFlash), Math::Clamp01(filmic), Math::Clamp01(lift),
               saturation*(1.0f - 0.3f*storm),
               shadowTint.RF(), shadowTint.GF(), shadowTint.BF(), brightness,
               highlightTint.RF(), highlightTint.GF(), highlightTint.BF(), contrast,
               midTint.RF(), midTint.GF(), midTint.BF(), Math::Clamp01(midTintStrength),
               liftColor.RF(), liftColor.GF(), liftColor.BF(), vibrance,
               1.0f/(float)Math::Max(frame.x, 1), 1.0f/(float)Math::Max(frame.y, 1),
               frame.x > 1 ? vignette : 0.0f, 0.0f };
    mValues[Grade] = mGrade;
}

void ForwardScenePass::UpdateGradeTable()
{
    if (!mGradeTableMaker || !mGradeTable || mGrade.Count() < 24)
        return;

    // [0] the exposure and [20-23] the frame's size and the vignette are applied over the table
    bool same = mGradeTableOf.Count() == mGrade.Count();
    for (int i = 1; same && i < 20; i++)
        same = mGradeTableOf[i] == mGrade[i];

    if (same)
        return;

    mGradeTableOf = mGrade;
    mGradeTableParam->SetValue(mGrade);
    mGradeTableMaker->InvalidateHash();

    Vec2I size = mGradeTable->GetSize();
    FillQuad(mGradeTableQuad, size, false);

    Ref<Material> previousOverride = o2Render.GetOverrideMaterial();
    o2Render.SetDepthTestEnabled(false);
    o2Render.PushRenderTargets({ mGradeTable });
    o2Render.SetCamera(Camera::FixedSize(Vec2F((float)size.x, (float)size.y)));
    o2Render.SetOverrideMaterial(mGradeTableMaker);
    mGradeTableQuad->Draw();
    o2Render.SetOverrideMaterial(previousOverride);
    o2Render.PopRenderTargets();
}

void ForwardScenePass::Apply(const LitMaterial& lit, const TextureRef& shadowMap)
{
    if (!lit.material)
        return;

    for (int i = 0; i < kLightCount && i < lit.params.Count(); i++)
        lit.params[i]->SetValue(mValues[i]);

    lit.material->SetSamplerTextureOverride("u_shadowMap", shadowMap);
    lit.material->InvalidateHash();
}

void ForwardScenePass::UpdateCastleParams()
{
    if (!mTerrain.material || !mGroundParam)
        return;

    // Every quality paints the ground with its textures; only the high one adds the extra layers (IsGroundDetailed)
    float detail = groundDetail;
    float level = 0.0f;
    bool water = SceneLighting::GetWater(level);
    Vec2F start, gate, end;
    float road = SceneLighting::GetRoad(start, gate, end);
    RectF rect = SceneLighting::GetTextureRect(groundTexture);
    bool textured = groundTexture && mGroundBound && detail > 0.0f;

    // The fields of the level's ground, the blank texture while there are none: every sampler of the shader is bound
    Vec2F fieldsCorner, fieldsSize;
    const TextureRef& fields = SceneLighting::GetGroundFields(fieldsCorner, fieldsSize);
    bool hasFields = fields && fieldsSize.x > 1.0f && fieldsSize.y > 1.0f;
    TextureRef fieldsBound = hasFields ? fields : mBlank;
    if (fieldsBound != mFieldsBound)
    {
        for (auto& material : { mTerrain.material, mGroundBake.material })
        {
            if (material)
            {
                material->SetSamplerTextureOverride("u_fieldsTex", fieldsBound);
                material->InvalidateHash();
            }
        }

        mFieldsBound = fieldsBound;
    }

    Vec2F paintCorner, paintSize;
    const TextureRef& paint = SceneLighting::GetGroundPaint(paintCorner, paintSize);
    bool hasPaint = paint && paintSize.x > 1.0f && paintSize.y > 1.0f;
    TextureRef paintBound = hasPaint ? paint : mBlank;
    if (paintBound != mPaintBound)
    {
        for (auto& material : { mTerrain.material, mGroundBake.material })
        {
            if (material)
            {
                material->SetSamplerTextureOverride("u_paintTex", paintBound);
                material->InvalidateHash();
            }
        }

        mPaintBound = paintBound;
    }

    mGroundValues = Vector<float>({ detail, groundFlowers, water ? level : -1e6f, textured ? 1.0f : 0.0f,
                             rect.left, rect.top, rect.right, rect.bottom,
                             start.x, start.y, gate.x, gate.y,
                             end.x, end.y, road, Math::Max(groundTile, 10.0f),
                             grassTint.RF(), grassTint.GF(), grassTint.BF(),
                             SceneLighting::IsGroundDetailed() ? 1.0f : 0.0f,
                             fieldsCorner.x, fieldsCorner.y, hasFields ? 1.0f/fieldsSize.x : 0.0f,
                             hasFields ? 1.0f/fieldsSize.y : 0.0f,
                             SceneLighting::IsRoadPaved() ? 1.0f : 0.0f, groundSand, 0.0f, 0.0f,
                             paintCorner.x, paintCorner.y, hasPaint ? 1.0f/paintSize.x : 0.0f,
                             hasPaint ? 1.0f/paintSize.y : 0.0f });
    mGroundParam->SetValue(mGroundValues);
    if (mGroundBakeParam)
    {
        mGroundBakeParam->SetValue(mGroundValues);
        mGroundBake.material->InvalidateHash();
    }
}

void ForwardScenePass::UpdateGroundCache(RenderPassContext& context, const TextureRef& shadowMap)
{
    if (!mGroundBake.material || !mGroundCached.material || !mTerrain.material)
        return;

    bool painted = groundCache && groundTexture && mGroundBound && groundDetail > 0.0f && mGroundValues.Count() > 0;
    Vec2F fieldsCorner, fieldsSize;
    bool hasGround = SceneLighting::GetGroundFields(fieldsCorner, fieldsSize) && fieldsSize.x > 1.0f;
    mCacheWanted = painted && hasGround;
    if (!mCacheWanted)
    {
        SceneLighting::SetTerrainMaterial(mTerrain.material);
        return;
    }

    // Baked anew when what the ground is painted by changes: the level, the quality, the textures
    int version = SceneLighting::GetGroundVersion();
    if (version != mGroundCacheVersion || mGroundValues != mGroundCacheOf)
    {
        mGroundCache.Reset();
        mGroundCacheVersion = version;
        mGroundCacheOf = mGroundValues;
    }

    Vec3F eye = context.cameraActor ? context.cameraActor->transform->GetWorldPosition()
                                    : context.camera.GetPosition();
    Quat rotation = context.cameraActor ? context.cameraActor->transform->GetWorldRotation()
                                        : context.camera.GetRotation();
    float finest = Math::Max(groundTile, 10.0f)/512.0f;
    mGroundCache.Update(eye, rotation*Vec3F(0.0f, 0.0f, -1.0f), fieldsCorner + fieldsSize*0.5f, finest,
                        mGroundBake.material, GroundCache::budget*Math::Max(mCacheHurry, 1));

    if (!mCacheBound && mGroundCache.GetTexture(GroundCache::rings - 1))
    {
        const char* names[GroundCache::rings] = { "u_cache0", "u_cache1", "u_cache2", "u_cache3", "u_cache4",
                                                  "u_cache5" };
        for (int i = 0; i < GroundCache::rings; i++)
            mGroundCached.material->SetSamplerTextureOverride(names[i], mGroundCache.GetTexture(i));

        mCacheBound = true;
    }

    mGroundCache.FillValues(mCacheValues, groundCacheShift, Math::Clamp01(groundCacheAcross));
    mCacheParam->SetValue(mCacheValues);
    Apply(mGroundCached, shadowMap);

    SceneLighting::SetTerrainMaterial(mCacheBound && mGroundCache.IsReady() ? mGroundCached.material
                                                                            : mTerrain.material);
}

void ForwardScenePass::SetGroundCacheHurry(int times)
{
    mCacheHurry = Math::Max(times, 1);
}

bool ForwardScenePass::IsGroundSettled() const
{
    return !mCacheWanted || (mGroundCache.IsReady() && mGroundCacheVersion == SceneLighting::GetGroundVersion());
}

Vec2I ForwardScenePass::DrawnSize(bool& scaled) const
{
    // The screen's resolution is in points on dense screens: the frame counts the target's pixels
    Vec2I target = o2Render.GetCurrentResolution();
    TextureRef current = o2Render.GetRenderTexture();
    float density = current ? 1.0f : Math::Max(o2Integration.GetGraphicsScale(), 1.0f);
    Vec2I pixels = current ? current->GetSize() : Vec2I((int)((float)target.x*density), (int)((float)target.y*density));
    float scale = Math::Clamp(SceneLighting::GetRenderScale(pixels), SceneLighting::minRenderScale, 1.0f);
    scaled = scale <= 0.999f && target.x >= 2 && target.y >= 2;
    if (!scaled)
        return pixels;

    return Vec2I(Math::Max(2, (int)((float)pixels.x*scale)), Math::Max(2, (int)((float)pixels.y*scale)));
}

void ForwardScenePass::OpenFrame()
{
    mFrameOpen = false;

    bool scaled = false;
    Vec2I size = DrawnSize(scaled);
    mGlassFrame = mGlass.material && SceneLighting::HasGlass() && size.x >= 2 && size.y >= 2;
    if (!scaled && !mGlassFrame)
        return;

    if (!mFrame || mFrame->GetSize() != size)
        mFrame = TextureRef(size, TextureFormat::R8G8B8A8, Texture::Usage::RenderTarget);

    if (!mFrame)
        return;

    mFrame->SetDepthKept(mGlassFrame);

    o2Render.PushRenderTargets({ mFrame });
    mFrameOpen = true;
}

void ForwardScenePass::PresentFrame(RenderPassContext& context)
{
    if (!mFrameOpen)
        return;

    mFrameOpen = false;
    o2Render.PopRenderTargets();

    Vec2I size = o2Render.GetCurrentResolution();
    FillQuad(mFrameQuad, size, flipFrame);
    mFrameQuad->SetTexture(mFrame);

    Ref<Material> previousOverride = o2Render.GetOverrideMaterial();
    o2Render.SetOverrideMaterial(nullptr);
    o2Render.SetCamera(Camera::FixedSize(Vec2F((float)size.x, (float)size.y)));
    mFrameQuad->Draw();
    o2Render.SetCamera(context.camera);
    o2Render.SetOverrideMaterial(previousOverride);
}

void ForwardScenePass::DrawGlass(RenderPassContext& context)
{
    if (!mFrameOpen || !mGlassFrame || !mGlass.material || !mGlassParam)
        return;

    float scale = Math::Clamp(glassCopyScale, 0.125f, 1.0f);
    Vec2I size(Math::Max(2, (int)((float)mFrame->GetSize().x*scale)),
               Math::Max(2, (int)((float)mFrame->GetSize().y*scale)));
    if (!mCopy || mCopy->GetSize() != size)
    {
        mCopy = TextureRef(size, TextureFormat::R8G8B8A8, Texture::Usage::RenderTarget);
        if (!mCopy)
            return;

        mCopy->SetDepthKept(false);
        mGlass.material->SetSamplerTextureOverride("u_sceneTex", mCopy);
    }

    o2Render.SetDepthTestEnabled(false);
    o2Render.PushRenderTargets({ mCopy });
    FillQuad(mCopyQuad, size, false);
    mCopyQuad->SetTexture(mFrame);
    o2Render.SetCamera(Camera::FixedSize(Vec2F((float)size.x, (float)size.y)));
    mCopyQuad->Draw();
    o2Render.PopRenderTargets();

    o2Render.SetCamera(context.camera);
    o2Render.SetDepthTestEnabled(true);
    mGlassParam->SetValue({ glassBend, Math::Max(glassRipple, 0.1f), Math::Clamp01(glassTint), glassMirror,
                            zenith.RF(), zenith.GF(), zenith.BF(), glassGlint });
    mGlass.material->InvalidateHash();
    SceneLighting::DrawGlass();
}

void ForwardScenePass::BuildDome()
{
    const float elevations[] = { -20.0f, -10.0f, -5.0f, -2.5f, -1.0f, 0.0f, 1.0f, 2.0f, 3.5f, 5.0f, 7.0f, 9.0f, 12.0f,
                                 16.0f, 20.0f, 26.0f, 33.0f, 41.0f, 50.0f, 62.0f, 75.0f, 90.0f };
    const int rings = sizeof(elevations)/sizeof(elevations[0]);
    const int segments = 96;

    mDome = mmake<RenderGeometry>();
    mDome->persistent = true;
    UInt white = Color4::White().ABGR();
    for (int r = 0; r < rings; r++)
    {
        float elevation = Math::Deg2rad(elevations[r]);
        for (int s = 0; s <= segments; s++)
        {
            float heading = (float)s/(float)segments*Math::PI()*2.0f;
            Vec3F direction(std::sin(heading)*std::cos(elevation), std::cos(heading)*std::cos(elevation),
                            std::sin(elevation));
            Vertex vertex(direction.x, direction.y, direction.z, white, (float)s/(float)segments, elevations[r]);
            vertex.nx = direction.x;
            vertex.ny = direction.y;
            vertex.nz = direction.z;
            mDome->vertices.Add(vertex);
        }
    }

    auto indexes = mmake<DomeIndexes>();
    for (int r = 0; r + 1 < rings; r++)
    {
        for (int s = 0; s < segments; s++)
        {
            VertexIndex a = (VertexIndex)(r*(segments + 1) + s), b = a + 1;
            VertexIndex c = a + (VertexIndex)(segments + 1), d = c + 1;
            indexes->indexes.Add(a);
            indexes->indexes.Add(c);
            indexes->indexes.Add(b);
            indexes->indexes.Add(b);
            indexes->indexes.Add(c);
            indexes->indexes.Add(d);
        }
    }

    mDome->indexes = indexes->indexes.Data();
    mDome->trianglesCount = (UInt)(indexes->indexes.Count()/3);
    mDome->indexesOwner = indexes;
    mDome->OnChanged();
}

void ForwardScenePass::DrawSky(RenderPassContext& context)
{
    if (!mSky || !skyTexture || !hillsTexture || context.camera.projection != Camera::Projection::Perspective)
        return;

    TextureRef sky = skyTexture->GetTextureSource().texture;
    TextureRef hills = hillsTexture->GetTextureSource().texture;
    if (!sky || !hills)
        return;

    if (!mDome)
        BuildDome();

    if (!mSkyBound)
    {
        mSky->SetSamplerTextureOverride("u_hillsTex", hills);
        mSkyBound = true;
    }

    Vec3F camera = context.cameraActor ? context.cameraActor->transform->GetWorldPosition()
                                       : context.camera.GetPosition();
    Vec3F toSun(-0.5f, -0.3f, 0.8f);
    if (auto sun = StableShadowPass::FindSun())
        toSun = sun->GetWorldDirection()*-1.0f;

    // The storm's deck of dark cloud over the sky, lit through by the lightnings
    float storm = SceneLighting::GetStorm();
    float skyFlash = SceneLighting::GetSkyFlash();
    float cloudDeck = Math::Max(Math::Clamp01(overcast), storm*0.85f);
    Color4 deckColor = LerpColor(LerpColor(overcastColor, Color4(96, 100, 112, 255), storm), Color4(225, 230, 255, 255),
                                  skyFlash*0.8f);
    Color4 tint = LerpColor(LerpColor(skyTint, Color4(150, 152, 160, 255), storm*0.7f), Color4(255, 255, 255, 255),
                             skyFlash*0.5f);

    RectF rect = SceneLighting::GetTextureRect(skyTexture);
    mSkyParam->SetValue({
        camera.x, camera.y, camera.z, skyRadius,
        toSun.x, toSun.y, toSun.z, sunGlow,
        fogColor.RF(), fogColor.GF(), fogColor.BF(), Math::Max(skyHeight, 1.0f),
        Math::Max(skyWraps, 1.0f), Math::Max(hillsWraps, 1.0f), hillsRise, hillsSink,
        zenith.RF(), zenith.GF(), zenith.BF(), hillsHaze,
        rect.left, rect.top, rect.right, rect.bottom,
        tint.RF(), tint.GF(), tint.BF(), cloudDeck,
        deckColor.RF(), deckColor.GF(), deckColor.BF(), 0.0f });
    mSkyGradeParam->SetValue(mGrade);
    mSky->InvalidateHash();

    // Only where nothing stands in front of it
    o2Render.SetDepthTestEnabled(true, false);
    o2Render.DrawGeometry(mDome, mSky, sky);
    o2Render.SetDepthTestEnabled(true);
}

void ForwardScenePass::Execute(RenderPassContext& context)
{
    PerfMeter::SceneDrawStart();
    if (!Render::IsSingletonInitialzed() || !EnsureMaterials())
        return;

    UpdateValues(context);
    UpdateCastleParams();
    UpdateGradeTable();

    // The scene, its particles and the interface are drawn into the screen in one pass: its depth is not stored
    o2Render.SetBackBufferDepthKept(false);

    Ref<StableShadowPass> shadows = context.pipeline ? context.pipeline->GetPass<StableShadowPass>() : nullptr;
    TextureRef shadowMap = shadows && shadows->IsReady() ? shadows->GetShadowMap() : mBlank;
    Apply(mSurface, shadowMap);
    Apply(mPiece, shadowMap);
    Apply(mPiecePlain, shadowMap);
    if (mSplinter.material)
        Apply(mSplinter, shadowMap);
    Apply(mTerrain, shadowMap);
    UpdateGroundCache(context, shadowMap);
    Apply(mWater, shadowMap);
    Apply(mProps, shadowMap);
    Apply(mPropsSolid, shadowMap);
    if (mPieceProps.material)
        Apply(mPieceProps, shadowMap);
    if (mGlass.material)
        Apply(mGlass, shadowMap);

    RectF propsRect = SceneLighting::GetTextureRect(propsTexture);
    if (mPropsParam)
        mPropsParam->SetValue({ propsRect.left, propsRect.top, propsRect.right, propsRect.bottom });

    if (mPropsSolidParam)
        mPropsSolidParam->SetValue({ propsRect.left, propsRect.top, propsRect.right, propsRect.bottom });

    if (mPiecePropsParam)
        mPiecePropsParam->SetValue({ propsRect.left, propsRect.top, propsRect.right, propsRect.bottom });

    OpenFrame();
    o2Render.Clear(fillColor);
    o2Render.SetCamera(context.camera);
    o2Render.SetDepthTestEnabled(true);

    Ref<Material> previousOverride = o2Render.GetOverrideMaterial();
    o2Render.SetOverrideMaterial(mSurface.material);

    // Raw albedo: the meshes that would bake the lighting into their colors leave it to the shaders
    bool rawAlbedo = ScenePassFilters::IsRawAlbedoMode();
    ScenePassFilters::SetRawAlbedoMode(true);
    {
        ScenePassCategoryScope scope(SceneDrawableCategory::Scene3D);
        Scene3DForwardPass::DrawScene3DContent(context, false);
        SceneLighting::DrawCutProps();
        SceneLighting::DrawGround();
    }
    ScenePassFilters::SetRawAlbedoMode(rawAlbedo);
    o2Render.SetOverrideMaterial(previousOverride);

    DrawSky(context);
    DrawGlass(context);
    o2Render.SetDepthTestEnabled(false);
}
// --- META ---

DECLARE_CLASS(ForwardScenePass, ForwardScenePass);
// --- END META ---
