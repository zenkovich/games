#pragma once

#include "Weapons/FlameStream.h"
#include "Weapons/Weapon.h"

using namespace o2;

// A flamethrower: while the finger is down the nozzle throws burning fuel (FlameStream) at the aim
class FlameThrower: public Weapon
{
public:
    float range = 1500.0f;      // Farthest the flame reaches, world units @SERIALIZABLE @EDITOR_PROPERTY
    float flameSpeed = 2000.0f; // Speed the fuel leaves the nozzle at @SERIALIZABLE @EDITOR_PROPERTY
    float glowTime = 0.3f;      // Seconds between the flashes of its light @SERIALIZABLE @EDITOR_PROPERTY

    LinkRef<Actor>       stream;       // Muzzle child holding the fire (3D layer) @SERIALIZABLE @EDITOR_PROPERTY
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
    bool             mPouring = false;
    float            mGlow = 0.0f;
    float            mLength = 0.0f;
    Ref<FlameStream> mFlame;

private:
    void EnsureFlame();
    // The fuel is thrown up a little to land at the aim: the low arc, or the farthest one when out of reach
    Vec3F AimFuel(const Vec3F& from, const Vec3F& to, float gravity) const;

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
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(2000.0f).NAME(flameSpeed);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.3f).NAME(glowTime);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().NAME(stream);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().NAME(splashEffect);
    FIELD().PRIVATE().DEFAULT_VALUE(false).NAME(mPouring);
    FIELD().PRIVATE().DEFAULT_VALUE(0.0f).NAME(mGlow);
    FIELD().PRIVATE().DEFAULT_VALUE(0.0f).NAME(mLength);
    FIELD().PRIVATE().NAME(mFlame);
}
END_META;
CLASS_METHODS_META(FlameThrower)
{

    FUNCTION().PUBLIC().SIGNATURE(void, Stream, const WeaponAim&, float);
    FUNCTION().PUBLIC().SIGNATURE(void, EndStream);
    FUNCTION().PUBLIC().SIGNATURE(bool, IsPouring);
    FUNCTION().PUBLIC().SIGNATURE(float, GetFlameLength);
    FUNCTION().PRIVATE().SIGNATURE(void, EnsureFlame);
    FUNCTION().PRIVATE().SIGNATURE(Vec3F, AimFuel, const Vec3F&, const Vec3F&, float);
}
END_META;
// --- END META ---
