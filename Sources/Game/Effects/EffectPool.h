#pragma once

#include "o2/Assets/Types/ActorAsset.h"
#include "o2/Scene/Component.h"
#include "o2/Scene/Components/ParticlesEmitterComponent.h"
#include "o2/Utils/Math/Quaternion.h"

using namespace o2;

// Plays one-shot effect prototypes without making and destroying actors in the middle of the game.
// A few copies of every effect are made once and played again and again: the copy that has been
// silent the longest is moved to the new place and its emitters are started over
class EffectPool: public Component
{
public:
    int copies = 4; // Copies kept of every effect; with all of them busy the oldest is taken over @SERIALIZABLE @EDITOR_PROPERTY

    Vector<AssetRef<ActorAsset>> warmUp; // Effects made ready when the scene starts, so their first play costs nothing @SERIALIZABLE @EDITOR_PROPERTY

    Vec3F parking = Vec3F(0.0f, 0.0f, -20000.0f); // Where fresh copies play their first run unseen @SERIALIZABLE @EDITOR_PROPERTY

    AssetRef<ActorAsset> collapseDust; // Billow of dust and smoke over a stage that comes down @SERIALIZABLE @EDITOR_PROPERTY
    float collapseSpacing = 420.0f;    // One billow per this much of the width of the stage, three at most @SERIALIZABLE @EDITOR_PROPERTY

public:
    ~EffectPool();

    // Plays the effect at the place through the pool of the scene; without a pool nothing is played
    static void Play(const AssetRef<ActorAsset>& effect, const Vec3F& position, const Quat& rotation = Quat());

    // Raises the dust of a stage coming down over its ground: the middle of its foot, its width along X and depth
    // along Y @SCRIPTABLE
    void PlayCollapse(float x, float y, float z, float width, float depth);

    SERIALIZABLE(EffectPool);
    CLONEABLE_REF(EffectPool);

private:
    struct Copy
    {
        const ActorAsset* source = nullptr;
        Ref<Actor>        actor;
        UInt64            played = 0; // Number of the play it was last taken for

        Vector<Ref<ParticlesEmitterComponent>> emitters;
        Vector<Vec2F> rates; // Of every emitter as made: particles a second and at most

        bool operator==(const Copy& other) const { return false; }
    };

private:
    Vector<Copy> mCopies;
    UInt64       mPlays = 0;
    bool         mStarted = false;

private:
    void OnStart() override;
    void OnRemoveFromScene() override;

    int  Take(const AssetRef<ActorAsset>& effect);
    int  Make(const AssetRef<ActorAsset>& effect);
    void Start(Copy& copy, const Vec3F& position, const Quat& rotation);

    REF_COUNTERABLE_IMPL(Component);
};
// --- META ---

CLASS_BASES_META(EffectPool)
{
    BASE_CLASS(Component);
}
END_META;
CLASS_FIELDS_META(EffectPool)
{
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(4).NAME(copies);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().NAME(warmUp);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(Vec3F(0.0f, 0.0f, -20000.0f)).NAME(parking);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().NAME(collapseDust);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(420.0f).NAME(collapseSpacing);
    FIELD().PRIVATE().NAME(mCopies);
    FIELD().PRIVATE().DEFAULT_VALUE(0).NAME(mPlays);
    FIELD().PRIVATE().DEFAULT_VALUE(false).NAME(mStarted);
}
END_META;
CLASS_METHODS_META(EffectPool)
{

    FUNCTION().PUBLIC().SIGNATURE_STATIC(void, Play, const AssetRef<ActorAsset>&, const Vec3F&, const Quat&);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(void, PlayCollapse, float, float, float, float, float);
    FUNCTION().PRIVATE().SIGNATURE(void, OnStart);
    FUNCTION().PRIVATE().SIGNATURE(void, OnRemoveFromScene);
    FUNCTION().PRIVATE().SIGNATURE(int, Take, const AssetRef<ActorAsset>&);
    FUNCTION().PRIVATE().SIGNATURE(int, Make, const AssetRef<ActorAsset>&);
    FUNCTION().PRIVATE().SIGNATURE(void, Start, Copy&, const Vec3F&, const Quat&);
}
END_META;
// --- END META ---
