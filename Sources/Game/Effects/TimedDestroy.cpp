#include "o2/stdafx.h"
#include "TimedDestroy.h"

#include "o2/Scene/Scene.h"
#include "o2/Utils/System/Time/Timer.h"

namespace
{
    int   spawnedCount = 0;
    float spawnedSeconds = 0.0f;
}

Ref<Actor> TimedDestroy::Spawn(const AssetRef<ActorAsset>& effect, const Vec3F& position, const Quat& rotation)
{
    if (!effect)
        return nullptr;

    Timer timer;

    timer.Reset();

    auto prevMode = Actor::GetDefaultCreationMode();
    Actor::SetDefaultCreationMode(ActorCreateMode::InScene);

    auto instance = effect.Get()->Instantiate();
    if (instance)
    {
        instance->transform->SetWorldPosition(position);
        instance->transform->SetRotation(rotation);
    }

    Actor::SetDefaultCreationMode(prevMode);

    spawnedCount++;
    spawnedSeconds += timer.GetTime();

    return instance;
}

void TimedDestroy::TakeSpawnStats(int& count, float& seconds)
{
    count = spawnedCount;
    seconds = spawnedSeconds;
    spawnedCount = 0;
    spawnedSeconds = 0.0f;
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
