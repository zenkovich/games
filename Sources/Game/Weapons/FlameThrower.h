#pragma once

#include "o2/Scene/Components/ParticlesEmitterComponent.h"

#include "Weapons/Weapon.h"

using namespace o2;

// A flamethrower: while the finger is down a stream of fire pours from the nozzle towards the aim, as far as
// its short reach. A few looks along the cone find what the flame licks: wood catches fire, everything there
// is scorched a little and barely pushed. The stream is drawn by the emitters of its child, their particles
// living as long as they take to reach what the flame hits
class FlameThrower: public Weapon
{
public:
    float range = 1500.0f;      // Farthest the flame reaches, world units @SERIALIZABLE @EDITOR_PROPERTY
    float streamReach = 1500.0f; // How far the stream's particles fly at their own lifetimes: longer flames live longer @SERIALIZABLE @EDITOR_PROPERTY
    float cone = 6.0f;          // Half angle of the flame, degrees @SERIALIZABLE @EDITOR_PROPERTY
    float lookTime = 0.08f;     // Seconds between the looks at what the flame licks @SERIALIZABLE @EDITOR_PROPERTY
    int   looks = 3;            // Rays of one look @SERIALIZABLE @EDITOR_PROPERTY
    float burnRadius = 70.0f;   // Flammable pieces this close to where the flame licks catch fire @SERIALIZABLE @EDITOR_PROPERTY
    float heatRadius = 60.0f;   // Pieces this close are scorched @SERIALIZABLE @EDITOR_PROPERTY
    float heatDamage = 0.22f;   // Damage of one look at its point @SERIALIZABLE @EDITOR_PROPERTY
    float heatPush = 0.03f;     // Push of one look, per square meter @SERIALIZABLE @EDITOR_PROPERTY
    float flameSpeed = 1500.0f; // Speed of the particles of the stream @SERIALIZABLE @EDITOR_PROPERTY
    float splashTime = 0.16f;   // Seconds between the splashes of fire where the flame hits @SERIALIZABLE @EDITOR_PROPERTY
    float glowTime = 0.3f;      // Seconds between the flashes of its light @SERIALIZABLE @EDITOR_PROPERTY

    LinkRef<Actor>       stream;       // Child of the muzzle with the emitters of the stream, along the barrel @SERIALIZABLE @EDITOR_PROPERTY
    AssetRef<ActorAsset> splashEffect; // Played where the flame hits @SERIALIZABLE @EDITOR_PROPERTY

public:
    void Stream(const WeaponAim& aim, float dt) override;
    void EndStream() override;

    // Returns true while the fire pours
    bool IsPouring() const;

    // Returns the length of the flame now, world units
    float GetFlameLength() const;

    SERIALIZABLE(FlameThrower);
    CLONEABLE_REF(FlameThrower);

private:
    bool  mPouring = false;
    float mLook = 0.0f;
    float mSplash = 0.0f;
    float mGlow = 0.0f;
    float mLength = 0.0f;
    Vec3F mHitPoint;
    bool  mHits = false;

    Vector<Ref<ParticlesEmitterComponent>> mEmitters;
    Vector<float> mLifetimes; // Lifetime of each emitter's particles for the full reach

private:
    void CollectEmitters();
    void Look(const WeaponAim& aim, const Vec3F& direction, float length);

    REF_COUNTERABLE_IMPL(Weapon);
};
// --- META ---

CLASS_BASES_META(FlameThrower)
{
    BASE_CLASS(Weapon);
}
END_META;
CLASS_FIELDS_META(FlameThrower)
{
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(1500.0f).NAME(range);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(1500.0f).NAME(streamReach);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(6.0f).NAME(cone);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.08f).NAME(lookTime);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(3).NAME(looks);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(70.0f).NAME(burnRadius);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(60.0f).NAME(heatRadius);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.22f).NAME(heatDamage);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.03f).NAME(heatPush);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(1500.0f).NAME(flameSpeed);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.16f).NAME(splashTime);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.3f).NAME(glowTime);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().NAME(stream);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().NAME(splashEffect);
    FIELD().PRIVATE().DEFAULT_VALUE(false).NAME(mPouring);
    FIELD().PRIVATE().DEFAULT_VALUE(0.0f).NAME(mLook);
    FIELD().PRIVATE().DEFAULT_VALUE(0.0f).NAME(mSplash);
    FIELD().PRIVATE().DEFAULT_VALUE(0.0f).NAME(mGlow);
    FIELD().PRIVATE().DEFAULT_VALUE(0.0f).NAME(mLength);
    FIELD().PRIVATE().NAME(mHitPoint);
    FIELD().PRIVATE().DEFAULT_VALUE(false).NAME(mHits);
    FIELD().PRIVATE().NAME(mEmitters);
    FIELD().PRIVATE().NAME(mLifetimes);
}
END_META;
CLASS_METHODS_META(FlameThrower)
{

    FUNCTION().PUBLIC().SIGNATURE(void, Stream, const WeaponAim&, float);
    FUNCTION().PUBLIC().SIGNATURE(void, EndStream);
    FUNCTION().PUBLIC().SIGNATURE(bool, IsPouring);
    FUNCTION().PUBLIC().SIGNATURE(float, GetFlameLength);
    FUNCTION().PRIVATE().SIGNATURE(void, CollectEmitters);
    FUNCTION().PRIVATE().SIGNATURE(void, Look, const WeaponAim&, const Vec3F&, float);
}
END_META;
// --- END META ---
