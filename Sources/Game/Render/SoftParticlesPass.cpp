#include "o2/stdafx.h"
#include "Debug/PerfMeter.h"
#include "SoftParticlesPass.h"

#include "Effects/ParticleLook.h"
#include "Render/SceneLighting.h"
#include "o2/Integration.h"
#include "o2/Render/Pipeline/DeferredPasses.h"
#include "o2/Render/Pipeline/RenderPipeline.h"
#include "o2/Render/Pipeline/ScenePasses.h"
#include "o2/Render/Render.h"
#include "o2/Scene/Actor.h"
#include "o2/Scene/CameraActor.h"
#include "o2/Scene/Components/ParticlesEmitterComponent.h"
#include "o2/Scene/Scene.h"
#include "o2/Utils/Debug/Debug.h"
#include "o2/Utils/System/Time/Time.h"

#include <algorithm>
#include <cmath>

namespace
{
    // A stable random number of a particle, 0..1
    float ParticleRandom(int index, float lifetime, int salt)
    {
        UInt h = (UInt)index*73856093u ^ (UInt)(lifetime*4096.0f)*19349663u ^ (UInt)salt*83492791u;
        h ^= h >> 13;
        h *= 0x5bd1e995u;
        h ^= h >> 15;
        return (float)(h & 0xFFFFu)/65535.0f;
    }

    void SetVertex(Vertex& vertex, const Vec3F& position, Color32Bit color, float u, float v)
    {
        vertex.x = position.x;
        vertex.y = position.y;
        vertex.z = position.z;
        vertex.color = color;
        vertex.tu = u;
        vertex.tv = v;
        vertex.nx = 0.0f;
        vertex.ny = 0.0f;
        vertex.nz = 1.0f;
    }
}

SoftParticlesPass::SoftParticlesPass()
{}

SoftParticlesPass::SoftParticlesPass(const SoftParticlesPass& other):
    RenderPass(other), softness(other.softness), flipY(other.flipY), sortParticles(other.sortParticles),
    debugView(other.debugView), vertexShader(other.vertexShader), fragmentShader(other.fragmentShader)
{}

bool SoftParticlesPass::EnsureSoft()
{
    if (mSoftBlend)
        return true;

    if (mSoftFailed)
        return false;

    mSoftFailed = true;

    auto vertex = SceneLighting::CompileShader(vertexShader, Shader::Type::Vertex);
    auto fragment = SceneLighting::CompileShader(fragmentShader, Shader::Type::Fragment);
    if (!vertex || !fragment)
        return false;

    auto make = [&](BlendMode mode, Ref<ShaderParamFloatVector>& params) -> Ref<Material>
    {
        auto material = mmake<Material>();
        material->SetVertexShader(vertex);
        material->SetFragmentShader(fragment);
        material->SetBlendMode(mode);

        TextureSampler sampler;
        sampler.samplerUniformName = "u_positionsTex";
        material->AddTextureSampler(sampler);

        Vector<float> values;
        values.Resize(12);
        for (int i = 0; i < values.Count(); i++)
            values[i] = 0.0f;

        params = mmake<ShaderParamFloatVector>("u_soft", values);
        material->AddParam(params);

        return material->Build() ? material : Ref<Material>();
    };

    mSoftBlend = make(BlendMode::Normal, mSoftBlendParams);
    mSoftAdd = make(BlendMode::Add, mSoftAddParams);
    if (!mSoftBlend || !mSoftAdd)
    {
        o2Debug.LogError("SoftParticlesPass: the particles shader is not linked, the particles are drawn over everything");
        mSoftBlend = nullptr;
        mSoftAdd = nullptr;
        return false;
    }

    mSoftFailed = false;
    return true;
}

bool SoftParticlesPass::EnsurePlain()
{
    if (mPlainBlend)
        return true;

    if (mPlainFailed)
        return false;

    mPlainFailed = true;
    auto blend = Material::CreateFromBuiltinShaders("Default");
    auto add = Material::CreateFromBuiltinShaders("Default");
    if (!blend || !add)
        return false;

    blend->SetBlendMode(BlendMode::Normal);
    add->SetBlendMode(BlendMode::Add);
    if (!blend->Build() || !add->Build())
        return false;

    mPlainBlend = blend;
    mPlainAdd = add;
    mPlainFailed = false;
    return true;
}

void SoftParticlesPass::CollectItems(const RenderPassContext& context, const Vec3F& camera)
{
    mItems.Clear();

    for (auto& weakComponent : o2Scene.GetDrawable3DComponents())
    {
        auto component = weakComponent.Lock();
        if (!component || !component->Is3DDrawableTransparent() || !component->IsEnabledInHierarchy())
            continue;

        auto actor = component->GetActor();
        if (!actor || !Scene3DForwardPass::IsActorInContextLayers(context, actor))
            continue;

        Item item;
        item.component = component.Get();
        item.emitter = dynamic_cast<ParticlesEmitterComponent*>(component.Get());
        if (item.emitter && item.emitter->GetParticlesCount() == 0)
            continue;

        item.look = actor->GetComponent<ParticleLook>().Get();

        Vec3F center = actor->transform->GetWorldPosition();
        AABB bounds;
        if (component->Get3DDrawableBounds(bounds))
            center = bounds.GetCenter();

        item.distance = (center - camera).SqrLength();
        mItems.Add(item);
    }

    std::sort(mItems.begin(), mItems.end(), [](const Item& a, const Item& b) { return a.distance > b.distance; });
}

void SoftParticlesPass::Execute(RenderPassContext& context)
{
    PerfMeter::Scope perfScope("particles");
    if (!Render::IsSingletonInitialzed() || !Scene::IsSingletonInitialzed())
        return;

    Vec3F camera = context.cameraActor ? context.cameraActor->transform->GetWorldPosition() : context.camera.GetPosition();
    CollectItems(context, camera);
    if (mItems.IsEmpty())
        return;

    Ref<GBufferPass> gbuffer = context.pipeline ? context.pipeline->GetPass<GBufferPass>() : nullptr;
    TextureRef positions = gbuffer ? gbuffer->GetPositionsTarget() : TextureRef();
    bool soft = positions && EnsureSoft();
    bool plain = soft || EnsurePlain();

    Ref<Material> previousOverride = o2Render.GetOverrideMaterial();
    o2Render.SetOverrideMaterial(nullptr);
    o2Render.SetDepthTestEnabled(false);
    o2Render.SetCamera(context.camera);

    TextureRef target = o2Render.GetRenderTexture();
    Vec2F frame = target ? (Vec2F)target->GetSize() : (Vec2F)o2Render.GetResolution()*o2Integration.GetGraphicsScale();

    Quat rotation = context.camera.GetRotation();
    Vec3F right = rotation*Vec3F(1.0f, 0.0f, 0.0f);
    Vec3F up = rotation*Vec3F(0.0f, 1.0f, 0.0f);
    Vec3F forward = right.Cross(up).Normalized();

    int particles = 0;
    for (auto& item : mItems)
    {
        if (!item.emitter || !plain)
        {
            item.component->Draw();
            continue;
        }

        bool additive = item.look && item.look->additive;
        Ref<Material> material = soft ? (additive ? mSoftAdd : mSoftBlend) : (additive ? mPlainAdd : mPlainBlend);

        if (soft)
        {
            float itemSoftness = item.look ? item.look->softness : softness;
            float brightness = item.look ? item.look->brightness : 1.0f;
            float nearFade = item.look ? item.look->nearFade : 120.0f;
            float depthBias = item.look ? item.look->depthBias : 0.0f;

            mValues.Clear();
            mValues.Add(camera.x);
            mValues.Add(camera.y);
            mValues.Add(camera.z);
            mValues.Add(itemSoftness);
            mValues.Add(1.0f/Math::Max(frame.x, 1.0f));
            mValues.Add(1.0f/Math::Max(frame.y, 1.0f));
            mValues.Add(flipY ? 1.0f : 0.0f);
            mValues.Add(brightness);
            mValues.Add(nearFade);
            mValues.Add((float)debugView);
            mValues.Add(depthBias);
            mValues.Add(0.0f);

            (additive ? mSoftAddParams : mSoftBlendParams)->SetValue(mValues);
            material->SetSamplerTextureOverride("u_positionsTex", positions);
            material->InvalidateHash();
        }

        particles += item.emitter->GetParticlesCount();
        DrawEmitter(item, material, camera, right, up, forward);
    }

    o2Render.SetOverrideMaterial(previousOverride);

    float now = o2Time.GetApplicationTime();
    if (now > mLogTime)
    {
        mLogTime = now + 10.0f;
        o2Debug.LogStr(String("SoftParticlesPass: soft ") + String(soft ? 1 : 0) + ", emitters " + String(mItems.Count()) +
                       ", particles " + String(particles) + ", frame " + String((int)frame.x) + "x" + String((int)frame.y));
    }
}

int SoftParticlesPass::PickFrame(int frames, float frameRate, bool randomFrame, float age, float lifetime, float random)
{
    if (frames <= 1)
        return 0;

    if (frameRate < 0.0f)
        return randomFrame ? Math::Min((int)(random*(float)frames), frames - 1) : 0;

    float life = lifetime > 0.0f ? Math::Clamp01(age/lifetime) : 0.0f;
    float position = frameRate > 0.0f ? age*frameRate : life*(float)frames;
    if (randomFrame)
        position += random*(float)frames;
    else if (frameRate <= 0.0f)
        position = Math::Min(position, (float)frames - 0.5f);

    return Math::Max((int)std::floor(position), 0)%frames;
}

void SoftParticlesPass::DrawEmitter(const Item& item, const Ref<Material>& material, const Vec3F& camera,
                                    const Vec3F& right, const Vec3F& up, const Vec3F& forward)
{
    auto source = DynamicCast<SingleSpriteParticleSource>(item.emitter->GetParticlesSource());
    if (!source || !source->image)
    {
        item.component->Draw();
        return;
    }

    TextureSource texture = source->image->GetTextureSource();
    if (!texture.texture)
        return;

    Vec2F textureSize = texture.texture->GetSize();
    Vec2F inverse(1.0f/Math::Max(textureSize.x, 1.0f), 1.0f/Math::Max(textureSize.y, 1.0f));
    float left = texture.sourceRect.left*inverse.x;
    float right_ = texture.sourceRect.right*inverse.x;
    float top = 1.0f - texture.sourceRect.bottom*inverse.y;
    float bottom = 1.0f - texture.sourceRect.top*inverse.y;

    const ParticleLook* look = item.look;
    int columns = look ? Math::Max(look->columns, 1) : 1;
    int rows = look ? Math::Max(look->rows, 1) : 1;
    int frames = columns*rows;
    float frameRate = look ? look->frameRate : 0.0f;
    bool randomFrame = look && look->randomFrame;
    bool randomFlip = look && look->randomFlip;
    float stretch = look ? look->stretch : 0.0f;
    bool additive = look && look->additive;
    Vec2F imageSize = source->image->GetSize();
    Vec2F frameSize(imageSize.x/(float)columns, imageSize.y/(float)rows);

    const auto& particles = item.emitter->GetParticles();
    mOrder.clear();
    for (int i = 0; i < particles.Count(); i++)
    {
        if (particles[i].alive)
            mOrder.push_back(i);
    }

    if (mOrder.empty())
        return;

    if (!additive && sortParticles && mOrder.size() > 1)
    {
        mDepths.resize((size_t)particles.Count());
        for (int index : mOrder)
            mDepths[(size_t)index] = (particles[index].position - camera).SqrLength();

        std::sort(mOrder.begin(), mOrder.end(), [this](int a, int b) { return mDepths[(size_t)a] > mDepths[(size_t)b]; });
    }

    mVertices.resize(mOrder.size()*4);
    mIndexes.resize(mOrder.size()*6);

    int count = 0;
    for (int index : mOrder)
    {
        const Particle& particle = particles[index];

        int frame = PickFrame(frames, frameRate, randomFrame, particle.lifetime - particle.timeLeft, particle.lifetime,
                              ParticleRandom(particle.index, particle.lifetime, 1));

        int column = frame%columns;
        int row = frame/columns;
        float u0 = Math::Lerp(left, right_, (float)column/(float)columns);
        float u1 = Math::Lerp(left, right_, (float)(column + 1)/(float)columns);
        float v0 = Math::Lerp(top, bottom, (float)row/(float)rows);
        float v1 = Math::Lerp(top, bottom, (float)(row + 1)/(float)rows);
        if (randomFlip && ParticleRandom(particle.index, particle.lifetime, 2) > 0.5f)
            std::swap(u0, u1);

        Vec2F half = frameSize*particle.size*0.5f;
        Vec3F xAxis, yAxis;
        Vec3F flight = particle.velocity - forward*particle.velocity.Dot(forward);
        float speed = flight.Length();
        if (stretch > 0.0f && speed > 1.0f)
        {
            yAxis = flight/speed;
            xAxis = forward.Cross(yAxis).Normalized();
            half.y += speed*stretch*0.5f;
        }
        else
        {
            float sn = Math::Sin(particle.angle), cs = Math::Cos(particle.angle);
            xAxis = right*cs + up*sn;
            yAxis = right*-sn + up*cs;
        }

        Vec3F xv = xAxis*half.x;
        Vec3F yv = yAxis*half.y;
        const Vec3F& o = particle.position;
        Color32Bit color = (Color32Bit)particle.color.ABGR();

        Vertex* vertices = &mVertices[(size_t)count*4];
        SetVertex(vertices[0], o - xv + yv, color, u0, v0);
        SetVertex(vertices[1], o + xv + yv, color, u1, v0);
        SetVertex(vertices[2], o + xv - yv, color, u1, v1);
        SetVertex(vertices[3], o - xv - yv, color, u0, v1);

        VertexIndex* indexes = &mIndexes[(size_t)count*6];
        VertexIndex first = (VertexIndex)(count*4);
        indexes[0] = first;
        indexes[1] = first + 1;
        indexes[2] = first + 2;
        indexes[3] = first;
        indexes[4] = first + 2;
        indexes[5] = first + 3;

        count++;
    }

    o2Render.DrawBuffer(PrimitiveType::Polygon, mVertices.data(), (UInt)(count*4), mIndexes.data(), (UInt)(count*2),
                        material, texture.texture, RectI(), true);
}
// --- META ---

DECLARE_CLASS(SoftParticlesPass, SoftParticlesPass);
// --- END META ---
