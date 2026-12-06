#pragma once

#include "Weapons/ArcLines.h"
#include "Weapons/Weapon.h"

using namespace o2;

// A tesla coil: its shot is a discharge that strikes the aimed point at once and runs on through the castle
// from piece to piece, further along iron, hurting every piece it passes and jolting it. Between the shots
// small sparks crackle around its head
class TeslaCoil: public Weapon
{
public:
    float reach = 4200.0f;      // Farthest the discharge strikes, world units @SERIALIZABLE @EDITOR_PROPERTY
    int   jumps = 12;           // Pieces it runs on to after the struck one @SERIALIZABLE @EDITOR_PROPERTY
    int   fork = 2;             // Pieces it runs on to from one piece @SERIALIZABLE @EDITOR_PROPERTY
    float jumpRange = 190.0f;   // How far it jumps from a piece @SERIALIZABLE @EDITOR_PROPERTY
    float metalRange = 430.0f;  // ... and from iron @SERIALIZABLE @EDITOR_PROPERTY
    float damage = 9.0f;        // Damage to the struck piece @SERIALIZABLE @EDITOR_PROPERTY
    float jumpKeep = 0.85f;     // Share of the damage every jump keeps; iron keeps it whole @SERIALIZABLE @EDITOR_PROPERTY
    float jolt = 0.7f;          // Push of the struck pieces, per square meter @SERIALIZABLE @EDITOR_PROPERTY
    float joltRadius = 70.0f;   // @SERIALIZABLE @EDITOR_PROPERTY
    float strikeLife = 0.6f;    // Seconds the bolts are seen @SERIALIZABLE @EDITOR_PROPERTY
    float crackleTime = 0.35f;  // Seconds between the sparks around the head @SERIALIZABLE @EDITOR_PROPERTY
    float crackleReach = 55.0f; // @SERIALIZABLE @EDITOR_PROPERTY
    int   maxSparks = 4;        // Spark effects of one discharge @SERIALIZABLE @EDITOR_PROPERTY

    LinkRef<ArcLines>    arcs;        // Draws the bolts @SERIALIZABLE @EDITOR_PROPERTY
    AssetRef<ActorAsset> sparkEffect; // Played on the struck pieces @SERIALIZABLE @EDITOR_PROPERTY

public:
    // Strikes the aimed point and runs the discharge on
    bool Discharge(const WeaponAim& aim) override;

    // The sparks around the head
    void UpdateWeapon(float dt, const Vec3F& eye) override;

    // Returns the number of pieces the last discharge struck
    int GetLastStruck() const;

    SERIALIZABLE(TeslaCoil);
    CLONEABLE_REF(TeslaCoil);

private:
    float mCrackle = 0.0f;
    int   mLastStruck = 0;

private:
    REF_COUNTERABLE_IMPL(Weapon);
};
// --- META ---

CLASS_BASES_META(TeslaCoil)
{
    BASE_CLASS(Weapon);
}
END_META;
CLASS_FIELDS_META(TeslaCoil)
{
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(4200.0f).NAME(reach);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(12).NAME(jumps);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(2).NAME(fork);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(190.0f).NAME(jumpRange);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(430.0f).NAME(metalRange);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(9.0f).NAME(damage);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.85f).NAME(jumpKeep);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.7f).NAME(jolt);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(70.0f).NAME(joltRadius);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.6f).NAME(strikeLife);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.35f).NAME(crackleTime);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(55.0f).NAME(crackleReach);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(4).NAME(maxSparks);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().NAME(arcs);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().NAME(sparkEffect);
    FIELD().PRIVATE().DEFAULT_VALUE(0.0f).NAME(mCrackle);
    FIELD().PRIVATE().DEFAULT_VALUE(0).NAME(mLastStruck);
}
END_META;
CLASS_METHODS_META(TeslaCoil)
{

    FUNCTION().PUBLIC().SIGNATURE(bool, Discharge, const WeaponAim&);
    FUNCTION().PUBLIC().SIGNATURE(void, UpdateWeapon, float, const Vec3F&);
    FUNCTION().PUBLIC().SIGNATURE(int, GetLastStruck);
}
END_META;
// --- END META ---
