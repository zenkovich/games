#pragma once

#include "o2/Assets/Types/ActorAsset.h"
#include "o2/Scene/Component.h"
#include "o2/Utils/Math/Quaternion.h"

using namespace o2;

// Removes its actor when the time is over. One-shot effects are prototypes with this component on
// the root: whoever spawns one does not have to track it
class TimedDestroy: public Component
{
public:
    float lifetime = 2.0f; // Seconds the actor lives @SERIALIZABLE @EDITOR_PROPERTY

public:
    // Puts an instance of the effect prototype into the scene at the world position and rotation
    static Ref<Actor> Spawn(const AssetRef<ActorAsset>& effect, const Vec3F& position, const Quat& rotation = Quat());

    // Returns how many effects were spawned since the last call and the seconds it took
    static void TakeSpawnStats(int& count, float& seconds);

    SERIALIZABLE(TimedDestroy);
    CLONEABLE_REF(TimedDestroy);

private:
    float mAge = 0.0f;

private:
    void OnUpdate(float dt) override;

    REF_COUNTERABLE_IMPL(Component);
};
// --- META ---

CLASS_BASES_META(TimedDestroy)
{
    BASE_CLASS(Component);
}
END_META;
CLASS_FIELDS_META(TimedDestroy)
{
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(2.0f).NAME(lifetime);
    FIELD().PRIVATE().DEFAULT_VALUE(0.0f).NAME(mAge);
}
END_META;
CLASS_METHODS_META(TimedDestroy)
{

    FUNCTION().PUBLIC().SIGNATURE_STATIC(Ref<Actor>, Spawn, const AssetRef<ActorAsset>&, const Vec3F&, const Quat&);
    FUNCTION().PUBLIC().SIGNATURE_STATIC(void, TakeSpawnStats, int&, float&);
    FUNCTION().PRIVATE().SIGNATURE(void, OnUpdate, float);
}
END_META;
// --- END META ---
