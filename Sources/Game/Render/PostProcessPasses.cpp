#include "o2/stdafx.h"
#include "PostProcessPasses.h"

#include "Debug/PerfMeter.h"
#include "Render/SceneLighting.h"
#include "Render/SoftLightingPass.h"
#include "Render/StableShadowPass.h"
#include "o2/Integration.h"
#include "o2/Render/Pipeline/DeferredPasses.h"
#include "o2/Render/Pipeline/RenderPipeline.h"
#include "o2/Render/Render.h"
#include "o2/Utils/Debug/Debug.h"
#include "o2/Utils/System/Time/Time.h"

#include <cmath>

namespace
{
    // A quad over a target of the size, in the space of a camera of that size
    void FillQuad(const Ref<Mesh>& quad, const Vec2I& size, bool flip, const RectF& uv)
    {
        float halfWidth = (float)size.x*0.5f;
        float halfHeight = (float)size.y*0.5f;
        float topV = flip ? uv.bottom : uv.top;
        float bottomV = flip ? uv.top : uv.bottom;
        UInt white = Color4::White().ABGR();

        Vertex* vertices = quad->GetVertices<Vertex>();
        vertices[0] = Vertex(-halfWidth, halfHeight, 0.0f, white, uv.left, topV);
        vertices[1] = Vertex(halfWidth, halfHeight, 0.0f, white, uv.right, topV);
        vertices[2] = Vertex(halfWidth, -halfHeight, 0.0f, white, uv.right, bottomV);
        vertices[3] = Vertex(-halfWidth, -halfHeight, 0.0f, white, uv.left, bottomV);

        VertexIndex* indexes = quad->GetIndexes();
        const VertexIndex triangles[6] = { 0, 1, 2, 0, 2, 3 };
        for (int i = 0; i < 6; i++)
            indexes[i] = triangles[i];

        quad->vertexCount = 4;
        quad->polyCount = 2;
    }

    RectF WholeUV()
    {
        RectF rect;
        rect.left = 0.0f;
        rect.right = 1.0f;
        rect.bottom = 0.0f;
        rect.top = 1.0f;
        return rect;
    }
}

// One step of the post effects: the engine's material of a full frame quad with the fragment shader of the
// effects swapped in, so it draws to whatever targets the engine's own does
class PostEffectStage: public DeferredLightingPass
{
public:
    bool Prepare(const AssetRef<BinaryAsset>& shader)
    {
        if (mReady)
            return true;

        if (!DeferredLightingPass::EnsureResources() || !mMaterial)
            return false;

        auto fragment = SceneLighting::CompileShader(shader, Shader::Type::Fragment);
        if (!fragment)
            return false;

        mMaterial->SetFragmentShader(fragment);
        mPost = AddVector("u_post", 3);
        mTint = AddVector("u_tint", 2);
        mShock = AddVector("u_shock", SceneLighting::maxShockwaves);
        mGrade = AddVector("u_grade", 3);

        if (!mMaterial->Build())
        {
            o2Debug.LogError("PostProcessPass: the shader of the effects is not linked");
            return false;
        }

        mQuad = mmake<Mesh>(TextureRef(), 4, 2);
        mReady = true;
        return true;
    }

    // Draws the source over the whole of the target, or of the camera's target when there is none
    void Draw(const TextureRef& source, const TextureRef& extra, const TextureRef& target, const Vec2I& size, bool flip,
              const Vector<float>& post, const Vector<float>& tint, const Vector<float>& shock, const Vector<float>& grade)
    {
        if (target)
            o2Render.PushRenderTargets({ target });

        FillQuad(mQuad, size, flip, WholeUV());
        mPost->SetValue(post);
        mTint->SetValue(tint);
        mShock->SetValue(shock);
        mGrade->SetValue(grade);

        mMaterial->SetSamplerTextureOverride("u_normalsTex", extra ? extra : source);
        mMaterial->InvalidateHash();

        Camera frameCamera = Camera::FixedSize(Vec2F((float)size.x, (float)size.y));
        o2Render.SetCamera(frameCamera);
        o2Render.BindMaterial(mMaterial);
        o2Render.DrawBuffer(PrimitiveType::Polygon, mQuad->GetVertices<Vertex>(), mQuad->vertexCount, mQuad->GetIndexes(),
                            mQuad->polyCount, mMaterial, source, RectI(), true);

        // Binding a material does not draw the batch: the camera's set flushes it while the step's program is on
        o2Render.SetCamera(frameCamera);
        o2Render.BindMaterial(o2Render.GetDefaultMaterial());

        if (target)
            o2Render.PopRenderTargets();
    }

    bool IsCompatible() const
    {
        return mMaterial && mMaterial->IsReady() && o2Render.IsMaterialCompatibleWithCurrentTargets(mMaterial);
    }

private:
    Ref<Mesh> mQuad;
    Ref<ShaderParamFloatVector> mPost;
    Ref<ShaderParamFloatVector> mTint;
    Ref<ShaderParamFloatVector> mShock;
    Ref<ShaderParamFloatVector> mGrade;
    bool mReady = false;

private:
    Ref<ShaderParamFloatVector> AddVector(const String& name, int vectors)
    {
        Vector<float> values;
        values.Resize(vectors*4);
        for (int i = 0; i < values.Count(); i++)
            values[i] = 0.0f;

        auto param = mmake<ShaderParamFloatVector>(name, values);
        mMaterial->AddParam(param);
        return param;
    }
};

// The sky: the engine's material of a full frame quad with the shader of the sky swapped in
class SkyStage: public DeferredLightingPass
{
public:
    bool Prepare(const AssetRef<BinaryAsset>& shader)
    {
        if (mReady)
            return true;

        if (!DeferredLightingPass::EnsureResources() || !mMaterial)
            return false;

        auto fragment = SceneLighting::CompileShader(shader, Shader::Type::Fragment);
        if (!fragment)
            return false;

        mMaterial->SetFragmentShader(fragment);
        Vector<float> values;
        values.Resize(10*4);
        for (int i = 0; i < values.Count(); i++)
            values[i] = 0.0f;

        mParams = mmake<ShaderParamFloatVector>("u_sky", values);
        mMaterial->AddParam(mParams);

        if (!mMaterial->Build())
        {
            o2Debug.LogError("PostProcessBeginPass: the shader of the sky is not linked");
            return false;
        }

        mQuad = mmake<Mesh>(TextureRef(), 4, 2);
        mReady = true;
        return true;
    }

    void Draw(const TextureRef& sky, const TextureRef& hills, const Vec2I& size, const Vector<float>& params)
    {
        FillQuad(mQuad, size, false, WholeUV());
        mParams->SetValue(params);
        mMaterial->SetSamplerTextureOverride("u_normalsTex", hills);
        mMaterial->InvalidateHash();

        Camera frameCamera = Camera::FixedSize(Vec2F((float)size.x, (float)size.y));
        o2Render.SetCamera(frameCamera);
        o2Render.BindMaterial(mMaterial);
        o2Render.DrawBuffer(PrimitiveType::Polygon, mQuad->GetVertices<Vertex>(), mQuad->vertexCount, mQuad->GetIndexes(),
                            mQuad->polyCount, mMaterial, sky, RectI(), true);

        // Binding a material does not draw the batch: the camera's set flushes it while the sky's program is on
        o2Render.SetCamera(frameCamera);
        o2Render.BindMaterial(o2Render.GetDefaultMaterial());
    }

private:
    Ref<Mesh> mQuad;
    Ref<ShaderParamFloatVector> mParams;
    bool mReady = false;
};

PostProcessBeginPass::PostProcessBeginPass()
{}

PostProcessBeginPass::PostProcessBeginPass(const PostProcessBeginPass& other):
    RenderPass(other), backdrop(other.backdrop), fillColor(other.fillColor), flipBackdrop(other.flipBackdrop),
    skyShader(other.skyShader), skyTexture(other.skyTexture), hillsTexture(other.hillsTexture), skyHeight(other.skyHeight),
    skyWraps(other.skyWraps), hillsWraps(other.hillsWraps), hillsRise(other.hillsRise), hillsSink(other.hillsSink),
    hillsHaze(other.hillsHaze), sunGlow(other.sunGlow), zenith(other.zenith), horizon(other.horizon), skyFlipY(other.skyFlipY),
    skyTint(other.skyTint), overcast(other.overcast), overcastColor(other.overcastColor)
{}

void PostProcessBeginPass::Execute(RenderPassContext& context)
{
    PerfMeter::SceneDrawStart();
    mOpen = false;

    // A frame smaller than the target is drawn when the quality asks for it, and stretched over the target at the end.
    // The screen's resolution is in points on dense screens: the frame counts the target's pixels
    Vec2I target = o2Render.GetCurrentResolution();
    TextureRef current = o2Render.GetRenderTexture();
    float density = current ? 1.0f : Math::Max(o2Integration.GetGraphicsScale(), 1.0f);
    Vec2I pixels = current ? current->GetSize() : Vec2I((int)((float)target.x*density), (int)((float)target.y*density));
    float scale = Math::Clamp(SceneLighting::GetRenderScale(pixels), 0.25f, 1.0f);
    Vec2I size(Math::Max(2, (int)((float)pixels.x*scale)), Math::Max(2, (int)((float)pixels.y*scale)));
    if (target.x < 2 || target.y < 2)
        return;

    if (!mFrame || mSize != size)
    {
        mFrame = TextureRef(size, TextureFormat::R8G8B8A8, Texture::Usage::RenderTarget);
        mSize = size;
    }

    if (!mFrame)
        return;

    o2Render.PushRenderTargets({ mFrame });
    o2Render.Clear(fillColor);
    mOpen = true;

    Ref<Material> previousOverride = o2Render.GetOverrideMaterial();
    o2Render.SetOverrideMaterial(nullptr);
    o2Render.SetDepthTestEnabled(false);

    if (!DrawSky(context, size))
        DrawBackdrop(context, size);

    o2Render.SetCamera(context.camera);
    o2Render.SetOverrideMaterial(previousOverride);
}

bool PostProcessBeginPass::DrawSky(RenderPassContext& context, const Vec2I& size)
{
    PerfMeter::Scope perfScope("sky");
    if (mSkyFailed || !skyShader || !skyTexture || !hillsTexture ||
        context.camera.projection != Camera::Projection::Perspective)
        return false;

    if (!mSky)
    {
        auto sky = mmake<SkyStage>();
        if (!sky->Prepare(skyShader))
        {
            mSkyFailed = true;
            return false;
        }

        mSky = sky;
    }

    TextureRef skyPicture = skyTexture->GetTextureSource().texture;
    TextureRef hillsPicture = hillsTexture->GetTextureSource().texture;
    if (!skyPicture || !hillsPicture)
        return false;

    // The camera's axes in the world; it looks along its -Z
    Quat rotation = context.camera.GetRotation();
    Vec3F forward = (rotation*Vec3F(0.0f, 0.0f, -1.0f)).Normalized();
    Vec3F right = (rotation*Vec3F(1.0f, 0.0f, 0.0f)).Normalized();
    Vec3F up = (rotation*Vec3F(0.0f, 1.0f, 0.0f)).Normalized();
    float halfHeight = std::tan(context.camera.fov*0.5f);
    float halfWidth = halfHeight*(float)size.x/(float)Math::Max(size.y, 1);

    Color4 haze = horizon;
    if (auto lighting = context.pipeline ? context.pipeline->GetPass<SoftLightingPass>() : nullptr)
        haze = lighting->fogColor;

    Vec3F toSun(-0.5f, -0.3f, 0.8f);
    if (auto sun = StableShadowPass::FindSun())
        toSun = sun->GetWorldDirection()*-1.0f;

    RectF rect = SceneLighting::GetTextureRect(skyTexture);
    Vector<float> params = {
        forward.x, forward.y, forward.z, skyFlipY ? 1.0f : 0.0f,
        right.x*halfWidth, right.y*halfWidth, right.z*halfWidth, 0.0f,
        up.x*halfHeight, up.y*halfHeight, up.z*halfHeight, 0.0f,
        toSun.x, toSun.y, toSun.z, sunGlow,
        haze.RF(), haze.GF(), haze.BF(), Math::Max(skyHeight, 1.0f),
        Math::Max(skyWraps, 1.0f), Math::Max(hillsWraps, 1.0f), hillsRise, hillsSink,
        zenith.RF(), zenith.GF(), zenith.BF(), hillsHaze,
        rect.left, rect.top, rect.right, rect.bottom,
        skyTint.RF(), skyTint.GF(), skyTint.BF(), Math::Clamp01(overcast),
        overcastColor.RF(), overcastColor.GF(), overcastColor.BF(), 0.0f };

    DynamicCast<SkyStage>(mSky)->Draw(skyPicture, hillsPicture, size, params);

    return true;
}

// The backdrop covers the frame and is cropped at the sides or at the top and bottom
void PostProcessBeginPass::DrawBackdrop(RenderPassContext& context, const Vec2I& size)
{
    if (!backdrop)
        return;

    if (!mQuad)
        mQuad = mmake<Mesh>(TextureRef(), 4, 2);

    RectF uv = SceneLighting::GetTextureRect(backdrop);
    Vec2F picture = backdrop->GetSize();
    float frameAspect = (float)size.x/(float)size.y;
    float pictureAspect = picture.y > 0.0f ? picture.x/picture.y : frameAspect;
    if (pictureAspect > frameAspect)
    {
        float keep = frameAspect/pictureAspect;
        float middle = (uv.left + uv.right)*0.5f;
        float half = (uv.right - uv.left)*keep*0.5f;
        uv.left = middle - half;
        uv.right = middle + half;
    }
    else
    {
        float keep = pictureAspect/frameAspect;
        float middle = (uv.bottom + uv.top)*0.5f;
        float half = (uv.top - uv.bottom)*keep*0.5f;
        uv.bottom = middle - half;
        uv.top = middle + half;
    }

    FillQuad(mQuad, size, flipBackdrop, uv);
    mQuad->SetTexture(backdrop->GetTextureSource().texture);
    o2Render.SetCamera(Camera::FixedSize(Vec2F((float)size.x, (float)size.y)));
    mQuad->Draw();
}

TextureRef PostProcessBeginPass::TakeFrame()
{
    if (!mOpen)
        return TextureRef();

    mOpen = false;
    o2Render.PopRenderTargets();
    return mFrame;
}

PostProcessPass::PostProcessPass()
{}

PostProcessPass::PostProcessPass(const PostProcessPass& other):
    RenderPass(other), bloomThreshold(other.bloomThreshold), bloomSoftness(other.bloomSoftness),
    bloomIntensity(other.bloomIntensity), bloomScale(other.bloomScale), bloomTint(other.bloomTint),
    saturation(other.saturation), contrast(other.contrast), brightness(other.brightness), shadowTint(other.shadowTint),
    highlightTint(other.highlightTint), exposure(other.exposure), filmic(other.filmic), lift(other.lift),
    liftColor(other.liftColor), midTint(other.midTint), midTintStrength(other.midTintStrength),
    shockStrength(other.shockStrength), shockFlipY(other.shockFlipY), flipY(other.flipY),
    debugView(other.debugView), fragmentShader(other.fragmentShader)
{}

bool PostProcessPass::EnsureStages()
{
    if (mComposite)
        return true;

    if (mFailed)
        return false;

    auto bright = mmake<PostEffectStage>();
    auto blurX = mmake<PostEffectStage>();
    auto blurY = mmake<PostEffectStage>();
    auto composite = mmake<PostEffectStage>();
    if (!bright->Prepare(fragmentShader) || !blurX->Prepare(fragmentShader) || !blurY->Prepare(fragmentShader) ||
        !composite->Prepare(fragmentShader))
    {
        mFailed = true;
        return false;
    }

    mBright = bright;
    mBlurX = blurX;
    mBlurY = blurY;
    mComposite = composite;
    return true;
}

// The rings of the explosions in pixels of the frame: the middle, the radius and the strength left
Vector<float> PostProcessPass::Shockwaves(const RenderPassContext& context, const Vec2I& frameSize) const
{
    Vector<float> values;
    values.Resize(SceneLighting::maxShockwaves*4);
    for (int i = 0; i < values.Count(); i++)
        values[i] = 0.0f;

    SceneLighting::Shockwave waves[SceneLighting::maxShockwaves];
    int count = SceneLighting::CollectShockwaves(waves, SceneLighting::maxShockwaves);
    if (count == 0 || shockStrength <= 0.0f || context.camera.projection != Camera::Projection::Perspective)
        return values;

    Vec2F size((float)frameSize.x, (float)frameSize.y);
    Mat4 view = context.camera.GetViewMatrix3D();
    Mat4 projection = context.camera.GetProjectionMatrix(size);
    float focal = size.y*0.5f/Math::Max(std::tan(context.camera.fov*0.5f), 0.01f);
    float now = o2Time.GetApplicationTime();

    for (int i = 0; i < count; i++)
    {
        Vec3F local = view.TransformPoint(waves[i].position);
        float depth = -local.z;
        if (depth < 50.0f)
            continue;

        Vec3F ndc = projection.TransformPoint(local);
        float t = Math::Clamp01((now - waves[i].start)/waves[i].duration);
        float eased = 1.0f - (1.0f - t)*(1.0f - t);

        values[i*4] = (ndc.x*0.5f + 0.5f)*size.x;
        values[i*4 + 1] = (shockFlipY ? 0.5f - ndc.y*0.5f : ndc.y*0.5f + 0.5f)*size.y;
        values[i*4 + 2] = Math::Max(waves[i].radius*focal/depth*eased, 1.0f);
        values[i*4 + 3] = shockStrength*size.y/1000.0f*(1.0f - t)*(1.0f - t);
    }

    return values;
}

// The frame as it is, when the effects cannot be drawn
void PostProcessPass::DrawPlain(const TextureRef& frame, const Vec2I& size)
{
    if (!mPlainQuad)
        mPlainQuad = mmake<Mesh>(TextureRef(), 4, 2);

    FillQuad(mPlainQuad, size, flipY, WholeUV());
    mPlainQuad->SetTexture(frame);
    o2Render.SetCamera(Camera::FixedSize(Vec2F((float)size.x, (float)size.y)));
    mPlainQuad->Draw();
}

void PostProcessPass::Execute(RenderPassContext& context)
{
    PerfMeter::Scope perfScope("post");
    Ref<PostProcessBeginPass> begin = context.pipeline ? context.pipeline->GetPass<PostProcessBeginPass>() : nullptr;
    TextureRef frame = begin ? begin->TakeFrame() : TextureRef();
    if (!frame)
        return;

    Vec2I size = o2Render.GetCurrentResolution();
    Vec2I frameSize = frame->GetSize();
    Ref<Material> previousOverride = o2Render.GetOverrideMaterial();
    o2Render.SetOverrideMaterial(nullptr);
    o2Render.SetDepthTestEnabled(false);

    if (!EnsureStages() || debugView == 1)
    {
        DrawPlain(frame, size);
        o2Render.SetCamera(context.camera);
        o2Render.SetOverrideMaterial(previousOverride);
        return;
    }

    auto bright = DynamicCast<PostEffectStage>(mBright);
    auto blurX = DynamicCast<PostEffectStage>(mBlurX);
    auto blurY = DynamicCast<PostEffectStage>(mBlurY);
    auto composite = DynamicCast<PostEffectStage>(mComposite);

    float scale = Math::Max(bloomScale, 1.0f);
    Vec2I glowSize(Math::Max(2, (int)((float)frameSize.x/scale)), Math::Max(2, (int)((float)frameSize.y/scale)));
    bool bloom = SceneLighting::IsBloomOn() && bloomIntensity > 0.0f;
    if (!mGlowA || mGlowSize != glowSize)
    {
        mGlowA = TextureRef(glowSize, TextureFormat::R8G8B8A8, Texture::Usage::RenderTarget);
        mGlowB = TextureRef(glowSize, TextureFormat::R8G8B8A8, Texture::Usage::RenderTarget);
        mGlowSize = glowSize;
    }

    Vector<float> tint = {
        (float)highlightTint.r/255.0f, (float)highlightTint.g/255.0f, (float)highlightTint.b/255.0f, 0.0f,
        (float)bloomTint.r/255.0f, (float)bloomTint.g/255.0f, (float)bloomTint.b/255.0f, 0.0f };

    auto post = [&](const Vec2I& source, float mode)
    {
        return Vector<float>({
            1.0f/(float)source.x, 1.0f/(float)source.y, mode, !bloom ? 0.0f : (debugView == 2 ? -bloomIntensity : bloomIntensity),
            bloomThreshold, Math::Max(bloomSoftness, 0.01f), saturation, contrast,
            (float)shadowTint.r/255.0f, (float)shadowTint.g/255.0f, (float)shadowTint.b/255.0f, brightness });
    };

    Vector<float> calm;
    calm.Resize(SceneLighting::maxShockwaves*4);
    for (int i = 0; i < calm.Count(); i++)
        calm[i] = 0.0f;

    Vector<float> grade = {
        exposure, Math::Clamp01(filmic), Math::Clamp01(lift), 0.0f,
        (float)midTint.r/255.0f, (float)midTint.g/255.0f, (float)midTint.b/255.0f, Math::Clamp01(midTintStrength),
        (float)liftColor.r/255.0f, (float)liftColor.g/255.0f, (float)liftColor.b/255.0f, 0.0f };

    if (bloom)
    {
        bright->Draw(frame, TextureRef(), mGlowA, glowSize, flipY, post(frameSize, 0.0f), tint, calm, grade);
        blurX->Draw(mGlowA, TextureRef(), mGlowB, glowSize, flipY, post(glowSize, 1.0f), tint, calm, grade);
        blurY->Draw(mGlowB, TextureRef(), mGlowA, glowSize, flipY, post(glowSize, 2.0f), tint, calm, grade);
    }

    composite->Draw(frame, bloom ? mGlowA : frame, TextureRef(), size, flipY, post(frameSize, 3.0f), tint,
                    Shockwaves(context, frameSize), grade);

    float now = o2Time.GetApplicationTime();
    if (now > mLogTime)
    {
        mLogTime = now + 10.0f;
        o2Debug.LogStr(String("PostProcessPass: frame ") + String(size.x) + "x" + String(size.y) + ", glow " +
                       String(glowSize.x) + "x" + String(glowSize.y) + ", compatible " +
                       String(composite->IsCompatible() ? 1 : 0));
    }

    o2Render.SetCamera(context.camera);
    o2Render.SetOverrideMaterial(previousOverride);
}
// --- META ---

DECLARE_CLASS(PostProcessBeginPass, PostProcessBeginPass);

DECLARE_CLASS(PostProcessPass, PostProcessPass);
// --- END META ---
