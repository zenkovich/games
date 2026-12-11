#include "o2/stdafx.h"
#include "Debug/PerfMeter.h"
#include "StableShadowPass.h"

#include "Castle/Castle.h"
#include "Render/SceneLighting.h"
#include "Render/Scenery.h"
#include "o2/Render/Pipeline/ScenePasses.h"
#include "o2/Render/Render.h"
#include "o2/Scene/Scene.h"
#include "o2/Scene/SceneDrawableCategory.h"

#include <cmath>

StableShadowPass::StableShadowPass()
{
    mLightViewProj.Resize(16);
}

StableShadowPass::StableShadowPass(const StableShadowPass& other):
    ShadowMapPass(other), sizeStep(other.sizeStep), casterReach(other.casterReach),
    redrawEveryFrame(other.redrawEveryFrame), dirtyInterval(other.dirtyInterval), ownMaterial(other.ownMaterial), vertexShader(other.vertexShader),
    fragmentShader(other.fragmentShader), pieceVertexShader(other.pieceVertexShader), pieceFragmentShader(other.pieceFragmentShader),
    propsVertexShader(other.propsVertexShader), propsFragmentShader(other.propsFragmentShader), stillLayer(other.stillLayer),
    copyVertexShader(other.copyVertexShader), copyFragmentShader(other.copyFragmentShader)
{
    mLightViewProj.Resize(16);
}

bool StableShadowPass::IsReady() const
{
    return mReady;
}

int StableShadowPass::GetMapSize() const
{
    return mShadowMapSize;
}

const Vec3F& StableShadowPass::GetDirection() const
{
    return mDirection;
}

float StableShadowPass::GetDepthNear() const
{
    return mDepthNear;
}

float StableShadowPass::GetDepthScale() const
{
    return mDepthScale;
}

float StableShadowPass::GetTexelSize() const
{
    return mTexelSize;
}

Ref<LightComponent> StableShadowPass::FindSun()
{
    for (auto& weakLight : o2Scene.GetLights())
    {
        auto light = weakLight.Lock();
        if (light && light->GetLightType() == LightComponent::Type::Directional && light->IsEnabledInHierarchy())
            return light;
    }

    return nullptr;
}

void StableShadowPass::Execute(RenderPassContext& context)
{
    PerfMeter::Scope perfScope("shadow");
    mReady = false;
    mShadowAvailable = false;

    auto sun = FindSun();
    Vec3F focusMin, focusMax;
    bool ready = sun && SceneLighting::GetFocus(focusMin, focusMax) && EnsureMaterial();

    float now = o2Time.GetApplicationTime();
    if (now > mStateLogTime)
    {
        mStateLogTime = now + 5.0f;
        o2Debug.LogStr(String("StableShadowPass: sun ") + String(sun ? 1 : 0) + ", ready " + String(ready ? 1 : 0) +
                       ", patched " + String(mPatched ? 1 : 0) + ", material " +
                       String(mMaterial && mMaterial->IsReady() ? 1 : 0) + ", drawn " + String(mDrawn ? 1 : 0) +
                       ", texel " + String(mTexelSize));
    }

    if (!ready)
        return;

    Quat rotation = sun->GetWorldRotation();
    Vec3F forward = rotation*Vec3F(0.0f, 0.0f, -1.0f);
    Vec3F right = rotation*Vec3F(1.0f, 0.0f, 0.0f);
    Vec3F up = rotation*Vec3F(0.0f, 1.0f, 0.0f);

    // The focus box in the axes of the light
    Vec3F low(1e9f, 1e9f, 1e9f);
    Vec3F high(-1e9f, -1e9f, -1e9f);
    for (int i = 0; i < 8; i++)
    {
        Vec3F corner((i & 1) ? focusMax.x : focusMin.x, (i & 2) ? focusMax.y : focusMin.y, (i & 4) ? focusMax.z : focusMin.z);
        Vec3F local(corner.Dot(right), corner.Dot(up), corner.Dot(forward));
        low = Vec3F(Math::Min(low.x, local.x), Math::Min(low.y, local.y), Math::Min(low.z, local.z));
        high = Vec3F(Math::Max(high.x, local.x), Math::Max(high.y, local.y), Math::Max(high.z, local.z));
    }

    float step = Math::Max(sizeStep, 1.0f);
    float size = std::ceil(Math::Max(high.x - low.x, high.y - low.y)/step)*step;
    float texel = size/(float)mShadowMapSize;
    float centerX = std::floor((low.x + high.x)*0.5f/texel)*texel;
    float centerY = std::floor((low.y + high.y)*0.5f/texel)*texel;
    float depthNear = std::floor((low.z - casterReach)/step)*step;
    // The ground behind the focus along the light takes its shadows too; past the map's far side it is lit
    float depthFar = std::ceil((high.z + casterReach*0.5f)/step)*step;

    Camera camera = Camera::Orthographic3D(size, size, 1.0f, depthFar - depthNear + 2.0f);
    camera.SetPosition(right*centerX + up*centerY + forward*(depthNear - 1.0f));
    camera.SetRotation(rotation);

    Mat4 viewProjection = camera.GetProjectionMatrix(Vec2F((float)mShadowMapSize, (float)mShadowMapSize))*
        camera.GetViewMatrix3D();

    mLightViewProj.Resize(16);
    bool moved = forward != mDirection || depthNear != mDepthNear || texel != mTexelSize;
    for (int i = 0; i < 16 && !moved; i++)
        moved = Math::Abs(viewProjection.m[i] - mLightViewProj[i]) > 1e-7f;

    for (int i = 0; i < 16; i++)
        mLightViewProj[i] = viewProjection.m[i];

    mDirection = forward;
    mDepthNear = depthNear;
    mDepthScale = 1.0f/(depthFar - depthNear);
    mTexelSize = texel;

    mPendingDirty = SceneLighting::TakeShadowsDirty() || mPendingDirty;
    bool stillDue = SceneLighting::TakeStillShadowsDirty() || moved;
    bool due = mPendingDirty && now - mLastDrawTime >= Math::Max(dirtyInterval, SceneLighting::GetShadowInterval());
    if (moved || due || stillDue || redrawEveryFrame || !mDrawn)
    {
        DrawCasters(context, camera, stillDue);
        mPendingDirty = false;
        mLastDrawTime = now;
    }

    mReady = mDrawn;
    mShadowAvailable = mDrawn;
}

void StableShadowPass::DrawCasters(RenderPassContext& context, const Camera& camera, bool stillDue)
{
    mAxisParam->SetValue({ mDirection.x, mDirection.y, mDirection.z, mDepthNear });
    mScaleParam->SetValue(mDepthScale);
    mMaterial->InvalidateHash();

    EnsurePieceMaterial();
    if (mPieceMaterial)
    {
        mPieceAxisParam->SetValue({ mDirection.x, mDirection.y, mDirection.z, mDepthNear });
        mPieceScaleParam->SetValue(mDepthScale);
        mPieceMaterial->InvalidateHash();
    }

    EnsurePropsMaterial();
    if (mPropsMaterial)
    {
        RectF rect;
        TextureRef atlas = SceneLighting::GetPropsAtlas(rect);
        mPropsAxisParam->SetValue({ mDirection.x, mDirection.y, mDirection.z, mDepthNear });
        mPropsScaleParam->SetValue(mDepthScale);
        mPropsAtlasParam->SetValue({ rect.left, rect.top, rect.right, rect.bottom });
        mPropsMaterial->SetSamplerTextureOverride("u_propsTex", atlas);
        mPropsMaterial->InvalidateHash();
    }

    RenderPassContext casters = context;
    casters.camera = camera;
    casters.fillBackground = false;

    bool rawAlbedo = ScenePassFilters::IsRawAlbedoMode();
    Ref<Material> previousOverride = o2Render.GetOverrideMaterial();

    // Raw albedo, like the G-buffer pass: meshes that bake lighting into their colors do not fill again
    ScenePassFilters::SetRawAlbedoMode(true);
    SceneLighting::SetDrawingShadows(true);

    // The casters staying put are half of the vertices of the map: they are drawn again only when they or the map
    // change, the moving ones over their copy
    bool layered = EnsureStillLayer();
    if (layered && (stillDue || !mStillDrawn))
    {
        o2Render.PushRenderTargets({ mStillMap });
        o2Render.Clear(Color4::White());
        o2Render.SetCamera(camera);
        o2Render.SetDepthTestEnabled(true);
        o2Render.SetOverrideMaterial(mMaterial);
        SceneLighting::SetShadowLayer(SceneLighting::ShadowLayer::Still);
        DrawStillCasters(casters);
        o2Render.SetOverrideMaterial(previousOverride);
        o2Render.SetDepthTestEnabled(false);
        o2Render.PopRenderTargets();
        mStillDrawn = true;
    }

    o2Render.PushRenderTargets({ mShadowMap });
    o2Render.Clear(Color4::White());
    o2Render.SetCamera(camera);
    o2Render.SetDepthTestEnabled(true);
    if (layered)
        CopyStillMap();

    o2Render.SetOverrideMaterial(mMaterial);
    SceneLighting::SetShadowLayer(layered ? SceneLighting::ShadowLayer::Moving : SceneLighting::ShadowLayer::All);
    {
        ScenePassCategoryScope scope(SceneDrawableCategory::Scene3D);
        Scene3DForwardPass::DrawScene3DContent(casters, false);
    }
    SceneLighting::SetShadowLayer(SceneLighting::ShadowLayer::All);
    SceneLighting::SetDrawingShadows(false);
    ScenePassFilters::SetRawAlbedoMode(rawAlbedo);

    o2Render.SetOverrideMaterial(previousOverride);
    o2Render.SetDepthTestEnabled(false);
    o2Render.PopRenderTargets();
    o2Render.SetCamera(context.camera);

    mDrawn = true;
}

// The depth goes packed into three bytes: half as much to clear and write out as the engine's half floats
static TextureFormat MapFormat(bool ownMaterial)
{
    return ownMaterial ? TextureFormat::R8G8B8A8 : TextureFormat::R16G16B16A16F;
}

void StableShadowPass::DrawStillCasters(const RenderPassContext& context)
{
    ScenePassCategoryScope scope(SceneDrawableCategory::Scene3D);
    for (auto& weakComponent : o2Scene.GetDrawable3DComponents())
    {
        auto component = weakComponent.Lock();
        if (!component || !component->IsEnabledInHierarchy() || component->Is3DDrawableTransparent())
            continue;

        if (!DynamicCast<Castle>(component) && !DynamicCast<Scenery>(component))
            continue;

        auto actor = component->GetActor();
        if (actor && Scene3DForwardPass::IsActorInContextLayers(context, actor))
            component->Draw();
    }
}

void StableShadowPass::CopyStillMap()
{
    // The depth buffer goes from the near clip at one unit before the map's start to two units past its end
    float depth = 1.0f/Math::Max(mDepthScale, 1e-6f);
    mCopyShareParam->SetValue(depth/(depth + 1.0f));
    mCopyMaterial->InvalidateHash();

    Ref<Material> previousOverride = o2Render.GetOverrideMaterial();
    o2Render.SetOverrideMaterial(nullptr);
    mCopyQuad->SetTexture(mStillMap);
    mCopyQuad->Draw();
    o2Render.SetOverrideMaterial(previousOverride);
}

bool StableShadowPass::EnsureStillLayer()
{
    if (!stillLayer || !ownMaterial || mCopyFailed || !mShadowMap)
        return false;

    if (!mCopyMaterial)
    {
        mCopyFailed = true;
        auto vertex = SceneLighting::CompileShader(copyVertexShader, Shader::Type::Vertex);
        auto fragment = vertex ? SceneLighting::CompileShader(copyFragmentShader, Shader::Type::Fragment) : nullptr;
        if (!fragment)
            return false;

        auto material = mmake<Material>();
        material->SetVertexShader(vertex);
        material->SetFragmentShader(fragment);
        material->SetColorAttachmentFormats({ MapFormat(true) });
        mCopyShareParam = mmake<ShaderParamFloat>("u_depthShare", 1.0f);
        material->AddParam(mCopyShareParam);
        if (!material->Build())
        {
            o2Debug.LogError("StableShadowPass: the copy shaders are not linked, every caster is drawn on every redraw");
            return false;
        }

        mCopyMaterial = material;
        mCopyQuad = mmake<Mesh>(TextureRef(), 4, 2);
        mCopyQuad->SetMaterial(mCopyMaterial);
        Vertex* vertices = mCopyQuad->GetVertices<Vertex>();
        UInt white = Color4::White().ABGR();
        vertices[0] = Vertex(-1.0f, 1.0f, 0.0f, white, 0.0f, 0.0f);
        vertices[1] = Vertex(1.0f, 1.0f, 0.0f, white, 1.0f, 0.0f);
        vertices[2] = Vertex(1.0f, -1.0f, 0.0f, white, 1.0f, 1.0f);
        vertices[3] = Vertex(-1.0f, -1.0f, 0.0f, white, 0.0f, 1.0f);
        VertexIndex* indexes = mCopyQuad->GetIndexes();
        const VertexIndex triangles[6] = { 0, 1, 2, 0, 2, 3 };
        for (int i = 0; i < 6; i++)
            indexes[i] = triangles[i];

        mCopyQuad->vertexCount = 4;
        mCopyQuad->polyCount = 2;
        mCopyFailed = false;
    }

    if (!mStillMap || mStillMap->GetSize() != mShadowMap->GetSize())
    {
        mStillMap = TextureRef(mShadowMap->GetSize(), MapFormat(true), Texture::Usage::RenderTarget);
        mStillMap->SetDepthKept(false);
        mStillMap->SetFilter(Texture::Filter::Nearest);
        mStillDrawn = false;
    }

    return true;
}

bool StableShadowPass::EnsureMaterial()
{
    // The map follows the quality the game runs at
    mShadowMapSize = Math::Clamp(SceneLighting::GetShadowMapSize(), 256, 4096);

    if (!ownMaterial)
    {
        // The engine makes the map and its depth material; the material gets the shaders of this pass
        if (!ShadowMapPass::EnsureResources())
            return false;

        if (!mPatched && !mMaterialFailed && !PatchEngineMaterial())
            mMaterialFailed = true;

        if (!mPatched)
            return false;
    }
    else
    {
        if (!mShadowMap || mShadowMap->GetSize() != Vec2I(mShadowMapSize, mShadowMapSize))
        {
            mShadowMap = TextureRef(Vec2I(mShadowMapSize, mShadowMapSize), MapFormat(true),
                                    Texture::Usage::RenderTarget);
            mDrawn = false;
        }

        if (!mPatched)
        {
            if (mMaterialFailed)
                return false;

            mMaterial = mmake<Material>();
            mMaterial->SetColorAttachmentFormats({ MapFormat(true) });
            if (!PatchEngineMaterial())
            {
                mMaterial = nullptr;
                mMaterialFailed = true;
                return false;
            }
        }
    }

    // The map is drawn in one pass and only its color is read
    if (mShadowMap && mShadowMap->IsDepthKept())
        mShadowMap->SetDepthKept(false);

    if (mShadowMap && mShadowMap->GetFilter() != Texture::Filter::Nearest)
    {
        mShadowMap->SetFilter(Texture::Filter::Nearest);
        mDrawn = false;
    }

    return true;
}

bool StableShadowPass::PatchEngineMaterial()
{
    auto vertex = SceneLighting::CompileShader(vertexShader, Shader::Type::Vertex);
    auto fragment = SceneLighting::CompileShader(fragmentShader, Shader::Type::Fragment);
    if (!vertex || !fragment || !mMaterial)
        return false;

    Ref<Shader> originalVertex = mMaterial->GetVertexShader();
    Ref<Shader> originalFragment = mMaterial->GetFragmentShader();

    mMaterial->SetVertexShader(vertex);
    mMaterial->SetFragmentShader(fragment);

    mAxisParam = mmake<ShaderParamFloatVector>("u_shadowAxis", Vector<float>({ 0.0f, 0.0f, -1.0f, 0.0f }));
    mScaleParam = mmake<ShaderParamFloat>("u_shadowScale", 1.0f);
    mMaterial->AddParam(mAxisParam);
    mMaterial->AddParam(mScaleParam);

    if (!mMaterial->Build())
    {
        o2Debug.LogError("StableShadowPass: the depth shaders are not linked, the shadows are off");
        mMaterial->SetVertexShader(originalVertex);
        mMaterial->SetFragmentShader(originalFragment);
        mMaterial->Build();
        return false;
    }

    mPatched = true;
    mDrawn = false;
    return true;
}
void StableShadowPass::EnsurePieceMaterial()
{
    if (mPieceMaterial || mPieceFailed)
        return;

    mPieceFailed = true;
    auto vertex = SceneLighting::CompileShader(pieceVertexShader, Shader::Type::Vertex);
    auto fragment = vertex ? SceneLighting::CompileShader(pieceFragmentShader, Shader::Type::Fragment) : nullptr;
    if (!fragment)
        return;

    auto material = mmake<Material>();
    material->SetVertexShader(vertex);
    material->SetFragmentShader(fragment);
    material->SetColorAttachmentFormats({ MapFormat(ownMaterial) });
    mPieceAxisParam = mmake<ShaderParamFloatVector>("u_shadowAxis", Vector<float>({ 0.0f, 0.0f, -1.0f, 0.0f }));
    mPieceScaleParam = mmake<ShaderParamFloat>("u_shadowScale", 1.0f);
    material->AddParam(mPieceAxisParam);
    material->AddParam(mPieceScaleParam);
    if (!material->Build())
    {
        o2Debug.LogError("StableShadowPass: the depth shaders of the pieces are not linked, the pieces cast no shadows");
        return;
    }

    material->SetCullMode(CullMode::Back);
    mPieceMaterial = material;
    SceneLighting::SetPieceShadowMaterial(material);
    mPieceFailed = false;
}

// The props into the map with the leaves cut out of their cards: made once the lighting pass has given the atlas
void StableShadowPass::EnsurePropsMaterial()
{
    RectF rect;
    if (mPropsMaterial || mPropsFailed || !SceneLighting::GetPropsAtlas(rect))
        return;

    mPropsFailed = true;
    auto vertex = SceneLighting::CompileShader(propsVertexShader, Shader::Type::Vertex);
    auto fragment = vertex ? SceneLighting::CompileShader(propsFragmentShader, Shader::Type::Fragment) : nullptr;
    if (!fragment)
        return;

    auto material = mmake<Material>();
    material->SetVertexShader(vertex);
    material->SetFragmentShader(fragment);
    material->SetColorAttachmentFormats({ MapFormat(ownMaterial) });

    TextureSampler atlas;
    atlas.samplerUniformName = "u_propsTex";
    material->AddTextureSampler(atlas);
    mPropsAtlasParam = mmake<ShaderParamFloatVector>("u_props", Vector<float>({ 0.0f, 0.0f, 1.0f, 1.0f }));
    mPropsAxisParam = mmake<ShaderParamFloatVector>("u_shadowAxis", Vector<float>({ 0.0f, 0.0f, -1.0f, 0.0f }));
    mPropsScaleParam = mmake<ShaderParamFloat>("u_shadowScale", 1.0f);
    material->AddParam(mPropsAtlasParam);
    material->AddParam(mPropsAxisParam);
    material->AddParam(mPropsScaleParam);
    if (!material->Build())
    {
        o2Debug.LogError("StableShadowPass: the depth shaders of the props are not linked, their leaves cast square shadows");
        return;
    }

    material->SetCullMode(CullMode::Back);
    mPropsMaterial = material;
    SceneLighting::SetPropsShadowMaterial(material);
    mPropsFailed = false;
}
// --- META ---

DECLARE_CLASS(StableShadowPass, StableShadowPass);
// --- END META ---
