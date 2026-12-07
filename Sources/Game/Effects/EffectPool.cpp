#include "o2/stdafx.h"
#include "EffectPool.h"

#include "Render/SceneLighting.h"
#include "o2/Scene/Scene.h"

#include <cmath>

namespace
{
    EffectPool* instance = nullptr; // The pool of the running scene
}

EffectPool::~EffectPool()
{
    if (instance == this)
        instance = nullptr;
}

void EffectPool::OnStart()
{
    // A clone of a running pool starts empty: the copies belong to the original
    mCopies.Clear();
    mPlays = 0;
    mStarted = true;
    instance = this;

    for (auto& effect : warmUp)
    {
        if (!effect)
            continue;

        for (int i = 0; i < copies; i++)
        {
            int index = Make(effect);
            if (index >= 0)
                Start(mCopies[index], parking, Quat());
        }
    }
}

void EffectPool::OnRemoveFromScene()
{
    if (instance == this)
        instance = nullptr;

    Component::OnRemoveFromScene();
}

void EffectPool::PlayCollapse(float x, float y, float z, float width, float depth)
{
    if (!collapseDust)
        return;

    int count = Math::Clamp((int)(width/Math::Max(collapseSpacing, 50.0f)) + 1, 1, 3);
    for (int i = 0; i < count; i++)
    {
        float share = count > 1 ? (float)i/(float)(count - 1) - 0.5f : 0.0f;
        float across = share*width*0.7f;
        float along = (i % 2 == 0 ? -0.15f : 0.15f)*depth;
        Play(collapseDust, Vec3F(x + across, y + along, z + 40.0f));
    }
}

void EffectPool::Play(const AssetRef<ActorAsset>& effect, const Vec3F& position, const Quat& rotation)
{
    if (!instance || !instance->mStarted || !effect)
        return;

    int index = instance->Take(effect);
    if (index >= 0)
        instance->Start(instance->mCopies[index], position, rotation);
}

int EffectPool::Take(const AssetRef<ActorAsset>& effect)
{
    const ActorAsset* source = effect.Get();

    int count = 0;
    int oldest = -1;
    for (int i = 0; i < mCopies.Count(); i++)
    {
        if (mCopies[i].source != source)
            continue;

        count++;
        if (oldest < 0 || mCopies[i].played < mCopies[oldest].played)
            oldest = i;
    }

    if (count < copies)
        return Make(effect);

    return oldest;
}

int EffectPool::Make(const AssetRef<ActorAsset>& effect)
{
    auto prevMode = Actor::GetDefaultCreationMode();
    Actor::SetDefaultCreationMode(ActorCreateMode::InScene);

    auto actor = effect->Instantiate();

    Actor::SetDefaultCreationMode(prevMode);

    if (!actor)
        return -1;

    GetActor()->AddChild(actor);

    Copy copy;
    copy.source = effect.Get();
    copy.actor = actor;
    copy.emitters = actor->GetComponentsInChildren<ParticlesEmitterComponent>();
    for (auto& emitter : copy.emitters)
        copy.rates.Add(Vec2F(emitter->GetParticlesPerSecond(), (float)emitter->GetMaxParticles()));

    mCopies.Add(copy);

    return mCopies.Count() - 1;
}

void EffectPool::Start(Copy& copy, const Vec3F& position, const Quat& rotation)
{
    copy.played = ++mPlays;
    copy.actor->transform->SetWorldPosition(position);
    copy.actor->transform->SetRotation(rotation);

    // The lower qualities make fewer particles: a big smoke covers the screen many times over, and the phones pay
    // for every layer of it
    float share = SceneLighting::GetParticleShare();
    for (int i = 0; i < copy.emitters.Count(); i++)
    {
        auto& emitter = copy.emitters[i];
        if (i < copy.rates.Count())
        {
            emitter->SetParticlesPerSecond(copy.rates[i].x*share);
            emitter->SetMaxParticles(Math::Max(1, (int)std::ceil(copy.rates[i].y*share)));
        }

        emitter->RewindAndPlay();
    }
}
// --- META ---

DECLARE_CLASS(EffectPool, EffectPool);
// --- END META ---
