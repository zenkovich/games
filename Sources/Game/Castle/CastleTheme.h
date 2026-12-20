#pragma once

#include "o2/Assets/Types/ActorAsset.h"
#include "o2/Assets/Types/Mesh3DAsset.h"
#include "o2/Utils/Math/Color.h"
#include "o2/Utils/Serialization/Serializable.h"

using namespace o2;

// Colors of one castle look; the generator picks a theme by seed
class CastleTheme: public ISerializable
{
public:
    Color4 stoneLight = Color4(196, 190, 178, 255); // Lightest shade of ordinary bricks @SERIALIZABLE
    Color4 stoneDark = Color4(150, 146, 142, 255);  // Darkest shade of ordinary bricks @SERIALIZABLE
    Color4 roof = Color4(204, 62, 52, 255);         // Roof tiles @SERIALIZABLE
    Color4 flag = Color4(226, 52, 52, 255);         // Flag cloth @SERIALIZABLE

    bool operator==(const CastleTheme& other) const;

    SERIALIZABLE(CastleTheme);
};

// A model of the landscape kit and where the castle places it around the barriers
class CastleDecor: public ISerializable
{
public:
    enum class Place { Forest, Rock, Cliff, Bush, Dressing, Plant };

public:
    AssetRef<Mesh3DAsset> model; // Low-poly model, Z up, one unit high; face u picks its palette color @SERIALIZABLE
    Place place = Place::Rock;   // Scattered at: forests, boulders, cliffs, bushes, yards, plants @SERIALIZABLE
    float sizeMin = 150.0f;      // Height of the smallest, world units; a cliff takes its ground height @SERIALIZABLE
    float sizeMax = 300.0f;      // @SERIALIZABLE
    float weight = 1.0f;         // Chance against the other models of its place @SERIALIZABLE
    bool  collide = false;       // Stands in the way of the shots and the pieces @SERIALIZABLE
    bool  needles = false;       // Greens painted with needles, not leaves @SERIALIZABLE
    bool  textured = false;      // Imported model painted with props atlas tiles by its u and v @SERIALIZABLE
    AssetRef<Mesh3DAsset> lod1;  // Lighter model of it farther from the field ... @SERIALIZABLE
    AssetRef<Mesh3DAsset> lod2;  // ... and the lightest far away @SERIALIZABLE
    int   era = 0;               // The first land era (chapter) it stands in: a later one's model may come in a pack @SERIALIZABLE

    bool operator==(const CastleDecor& other) const;

    SERIALIZABLE(CastleDecor);
};

// How a material of the castle behaves and looks; the table of the castle is indexed by CastleMaterials
class CastleMaterialInfo: public ISerializable
{
public:
    enum class Fracture { Split, Crumble, Shatter, Explode };

public:
    String   name;                    // @SERIALIZABLE
    int      tile = 0;                // Tile of the texture strip, one row of 24 (0 stone ... 23 chest) @SERIALIZABLE
    int      tileVariants = 1;        // Tiles from the tile on the pieces pick from by their shade @SERIALIZABLE
    int      charTile = -1;           // Tile a burnt piece turns to; -1 keeps its own @SERIALIZABLE
    Color4   light = Color4(200, 196, 188, 255); // Lightest shade @SERIALIZABLE
    Color4   dark = Color4(160, 156, 150, 255);  // Darkest shade @SERIALIZABLE
    float    density = 2.0f;          // @SERIALIZABLE
    float    friction = 0.8f;         // @SERIALIZABLE
    float    restitution = 0.0f;      // @SERIALIZABLE
    float    strength = 6.0f;         // Impact a piece of the size of a brick takes before it breaks @SERIALIZABLE
    float    crack = 0.45f;           // Share of the strength lost before a piece cracks @SERIALIZABLE
    Fracture fracture = Fracture::Split; // What a broken piece turns into @SERIALIZABLE
    float    splitSize = 1.8f;        // Longer pieces (grid units) split in two; shorter crumble @SERIALIZABLE
    int      chips = 2;               // Chips flying off a break @SERIALIZABLE
    float    chipScale = 1.0f;        // Size of the chips @SERIALIZABLE
    bool     flammable = false;       // Catches fire and burns away @SERIALIZABLE
    float    burnTime = 7.0f;         // Seconds a burning piece lasts @SERIALIZABLE
    float    bend = 0.0f;             // Bend strength of a two-half beam; zero for a stiff one @SERIALIZABLE
    float    explosionRadius = 0.0f;  // A broken piece explodes when above zero, world units @SERIALIZABLE
    float    explosionDamage = 0.0f;  // @SERIALIZABLE
    float    explosionImpulse = 0.0f; // @SERIALIZABLE
    float    igniteShare = 0.6f;      // Share of the blast radius set on fire @SERIALIZABLE
    float    fuseScale = 1.0f;        // Scale of the fuse a burning explosive holds @SERIALIZABLE
    float    thrust = 0.0f;           // Push of a venting cylinder, world units per second squared @SERIALIZABLE
    float    plastic = 0.0f;          // Scale of yield and tear loads of plastic joints @SERIALIZABLE
    float    maxBend = 80.0f;         // Degrees a plastic joint bends before it tears @SERIALIZABLE
    AssetRef<ActorAsset> breakEffect; // Played where a piece breaks @SERIALIZABLE

    bool operator==(const CastleMaterialInfo& other) const;

    SERIALIZABLE(CastleMaterialInfo);
};
// --- META ---

PRE_ENUM_META(CastleDecor::Place);

PRE_ENUM_META(CastleMaterialInfo::Fracture);

CLASS_BASES_META(CastleTheme)
{
    BASE_CLASS(ISerializable);
}
END_META;
CLASS_FIELDS_META(CastleTheme)
{
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(Color4(196, 190, 178, 255)).NAME(stoneLight);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(Color4(150, 146, 142, 255)).NAME(stoneDark);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(Color4(204, 62, 52, 255)).NAME(roof);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(Color4(226, 52, 52, 255)).NAME(flag);
}
END_META;
CLASS_METHODS_META(CastleTheme)
{
}
END_META;

CLASS_BASES_META(CastleDecor)
{
    BASE_CLASS(ISerializable);
}
END_META;
CLASS_FIELDS_META(CastleDecor)
{
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().NAME(model);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(Place::Rock).NAME(place);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(150.0f).NAME(sizeMin);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(300.0f).NAME(sizeMax);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(1.0f).NAME(weight);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(false).NAME(collide);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(false).NAME(needles);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(false).NAME(textured);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().NAME(lod1);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().NAME(lod2);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0).NAME(era);
}
END_META;
CLASS_METHODS_META(CastleDecor)
{
}
END_META;

CLASS_BASES_META(CastleMaterialInfo)
{
    BASE_CLASS(ISerializable);
}
END_META;
CLASS_FIELDS_META(CastleMaterialInfo)
{
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().NAME(name);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0).NAME(tile);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(1).NAME(tileVariants);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(-1).NAME(charTile);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(Color4(200, 196, 188, 255)).NAME(light);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(Color4(160, 156, 150, 255)).NAME(dark);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(2.0f).NAME(density);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.8f).NAME(friction);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.0f).NAME(restitution);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(6.0f).NAME(strength);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.45f).NAME(crack);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(Fracture::Split).NAME(fracture);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(1.8f).NAME(splitSize);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(2).NAME(chips);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(1.0f).NAME(chipScale);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(false).NAME(flammable);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(7.0f).NAME(burnTime);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.0f).NAME(bend);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.0f).NAME(explosionRadius);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.0f).NAME(explosionDamage);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.0f).NAME(explosionImpulse);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.6f).NAME(igniteShare);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(1.0f).NAME(fuseScale);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.0f).NAME(thrust);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.0f).NAME(plastic);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(80.0f).NAME(maxBend);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().NAME(breakEffect);
}
END_META;
CLASS_METHODS_META(CastleMaterialInfo)
{
}
END_META;
// --- END META ---
