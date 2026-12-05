#include "o2/stdafx.h"
#include "TimedDestroy.h"

#include "o2/Scene/Scene.h"

Ref<Actor> TimedDestroy::Spawn(const AssetRef<ActorAsset>& effect, const Vec3F& position, const Quat& rotation)
{
    if (!effect)
        return nullptr;

    auto prevMode = Actor::GetDefaultCreationMode();
    Actor::SetDefaultCreationMode(ActorCreateMode::InScene);

    auto instance = effect.Get()->Instantiate();
    if (instance)
    {
        instance->transform->SetWorldPosition(position);
        instance->transform->SetRotation(rotation);
    }

    Actor::SetDefaultCreationMode(prevMode);
    return instance;
}

void TimedDestroy::OnUpdate(float dt)
{
    mAge += dt;
    if (mAge >= lifetime)
        o2Scene.DestroyActor(GetActor());
}
// --- META ---

DECLARE_CLASS(TimedDestroy, TimedDestroy);
// --- END META ---
