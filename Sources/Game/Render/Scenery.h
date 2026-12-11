#pragma once

#include "Castle/Castle.h"
#include "o2/Render/Meshes/Mesh.h"
#include "o2/Scene/Component.h"
#include "o2/Scene/ComponentLinkRef.h"

using namespace o2;

// Normals of a model made smooth: the faces meeting at a point share one normal unless they meet at an edge sharper
// than the crease, degrees. Turns the facets of a low poly model into soft rounded shading
Vector<Vec3F> SmoothNormals(const Vector<Vec3F>& points, const Vector<Vec3F>& normals, const Vector<UInt>& indices, float crease);

// An imported model of the scenery, painted with its own tiles of the props atlas: what it is for and its sizes
class SceneryModel: public ISerializable
{
public:
    AssetRef<Mesh3DAsset> model; // One unit high, Z up @SERIALIZABLE
    AssetRef<Mesh3DAsset> lod1;  // Lighter, for the distance ... @SERIALIZABLE
    AssetRef<Mesh3DAsset> lod2;  // ... and the lightest far away @SERIALIZABLE
    String role;                 // tree, pine, bush, rock, pebble, grass, flowers, plant, barrel, crate, farmcrate, cart, stall, bucket, bag, bench, dummy, anvil @SERIALIZABLE
    float  sizeMin = 100.0f;     // Height, world units @SERIALIZABLE
    float  sizeMax = 100.0f;     // @SERIALIZABLE
    float  weight = 1.0f;        // Chance against the other models of its role @SERIALIZABLE

    bool operator==(const SceneryModel& other) const;

    SERIALIZABLE(SceneryModel);
};

// The land around the castle: the far ground that goes on in rolling hills out to the horizon, where the haze takes
// it, and the props that fill the world - groves and lone trees, bushes, rocks, tufts of grass and flowers, farmsteads
// with haystacks, a cart, wood piles, barrels and crates, a well, fenced paddocks and crop fields, fences and a signpost
// along the road. All of it is made of smooth rounded shapes in a few baked meshes; nothing stands on the prepared
// ground of the stages, on the road or in the line of fire. It is made anew whenever the castle builds a new level
class Scenery: public Component
{
public:
    LinkRef<Castle> castle;          // Its ground, its stages and its road @SERIALIZABLE @EDITOR_PROPERTY
    float horizonRadius = 27000.0f;  // How far around the site the land goes @SERIALIZABLE @EDITOR_PROPERTY
    float horizonHills = 750.0f;     // Height of the hills at the far edge of the land @SERIALIZABLE @EDITOR_PROPERTY
    int   horizonSides = 128;        // Points around each ring of the far land @SERIALIZABLE @EDITOR_PROPERTY
    float density = 1.0f;            // Share of the props placed @SERIALIZABLE @EDITOR_PROPERTY
    float fieldMargin = 450.0f;      // The line of fire is kept free this far to the sides of the stages @SERIALIZABLE @EDITOR_PROPERTY
    float fieldBack = 5200.0f;       // ... and this far before the first one, where the battery stands @SERIALIZABLE @EDITOR_PROPERTY
    float lodNear = 1400.0f;         // Farther than this from the field the models are the lighter ones ... @SERIALIZABLE @EDITOR_PROPERTY
    float lodFar = 2800.0f;          // ... and the lightest past this @SERIALIZABLE @EDITOR_PROPERTY
    float looseReach = 1600.0f;      // The small props this close to the field are bodies the shots move @SERIALIZABLE @EDITOR_PROPERTY

    Vector<SceneryModel> models;     // The imported models: trees, bushes, rocks, plants, the things of the farms @SERIALIZABLE @EDITOR_PROPERTY

public:
    // Makes the land and the props anew for the castle as it stands now @SCRIPTABLE
    void Rebuild();

    // Returns the number of the props placed @SCRIPTABLE
    int GetPropsCount() const;

    SceneDrawableCategory GetSceneDrawableCategory() const override;
    bool Get3DDrawableBounds(AABB& bounds) override;

    SERIALIZABLE(Scenery);
    CLONEABLE_REF(Scenery);

private:
    Vector<Ref<Mesh>> mMeshes;      // Casters first
    Vector<AABB>      mMeshBounds;  // Of every mesh: a patch of the land
    Vector<int>       mMeshCut;     // Of every mesh: 1 when its tiles have holes, drawn after the rest
    Scenery*          mLateDrawn = nullptr; // The scene pass is given the way to draw the late part of this one
    int               mDrawnFrame = -1;     // The frame its early part was drawn in: the late one goes with it only
    int         mCasters = 0;
    Ref<Mesh>   mHorizon;
    AABB        mBounds;
    bool        mHasBounds = false;
    int         mProps = 0;
    int         mHouses = 0;
    int         mBridges = 0;
    Vec2F       mHamlet;
    String      mSignature;         // Of the level the land was made for
    String      mLooseLevel;        // Of the level the castle was given its loose props of the land for
    bool        mGiveLoose = false; // Whether this build gives them: once a level, a rebuild for the quality keeps them
    String      mModelVertices;     // The vertices of the imported models by their roles, for the log

private:
    void OnUpdate(float dt) override;
    void OnDraw() override;
    void OnRemoveFromScene() override;

    // The meshes with holes and the far land, by the scene pass after the rest of the opaque world
    void DrawLate();
    void DrawMeshes(const Ref<Material>& material, int count, int cut);

    String MakeSignature() const;
    String MakeLevelKey() const;
    void BuildHorizon(Castle* ground, const Vec2F& min, const Vec2F& max);
    void BuildProps(Castle* ground, const Vec2F& min, const Vec2F& max);

    REF_COUNTERABLE_IMPL(Component);
};
// --- META ---

CLASS_BASES_META(SceneryModel)
{
    BASE_CLASS(ISerializable);
}
END_META;
CLASS_FIELDS_META(SceneryModel)
{
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().NAME(model);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().NAME(lod1);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().NAME(lod2);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().NAME(role);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(100.0f).NAME(sizeMin);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(100.0f).NAME(sizeMax);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(1.0f).NAME(weight);
}
END_META;
CLASS_METHODS_META(SceneryModel)
{
}
END_META;

CLASS_BASES_META(Scenery)
{
    BASE_CLASS(Component);
}
END_META;
CLASS_FIELDS_META(Scenery)
{
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().NAME(castle);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(27000.0f).NAME(horizonRadius);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(750.0f).NAME(horizonHills);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(128).NAME(horizonSides);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(1.0f).NAME(density);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(450.0f).NAME(fieldMargin);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(5200.0f).NAME(fieldBack);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(1400.0f).NAME(lodNear);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(2800.0f).NAME(lodFar);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(1600.0f).NAME(looseReach);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().NAME(models);
    FIELD().PRIVATE().NAME(mMeshes);
    FIELD().PRIVATE().NAME(mMeshBounds);
    FIELD().PRIVATE().NAME(mMeshCut);
    FIELD().PRIVATE().DEFAULT_VALUE(nullptr).NAME(mLateDrawn);
    FIELD().PRIVATE().DEFAULT_VALUE(-1).NAME(mDrawnFrame);
    FIELD().PRIVATE().DEFAULT_VALUE(0).NAME(mCasters);
    FIELD().PRIVATE().NAME(mHorizon);
    FIELD().PRIVATE().NAME(mBounds);
    FIELD().PRIVATE().DEFAULT_VALUE(false).NAME(mHasBounds);
    FIELD().PRIVATE().DEFAULT_VALUE(0).NAME(mProps);
    FIELD().PRIVATE().DEFAULT_VALUE(0).NAME(mHouses);
    FIELD().PRIVATE().DEFAULT_VALUE(0).NAME(mBridges);
    FIELD().PRIVATE().NAME(mHamlet);
    FIELD().PRIVATE().NAME(mSignature);
    FIELD().PRIVATE().NAME(mLooseLevel);
    FIELD().PRIVATE().DEFAULT_VALUE(false).NAME(mGiveLoose);
    FIELD().PRIVATE().NAME(mModelVertices);
}
END_META;
CLASS_METHODS_META(Scenery)
{

    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(void, Rebuild);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(int, GetPropsCount);
    FUNCTION().PUBLIC().SIGNATURE(SceneDrawableCategory, GetSceneDrawableCategory);
    FUNCTION().PUBLIC().SIGNATURE(bool, Get3DDrawableBounds, AABB&);
    FUNCTION().PRIVATE().SIGNATURE(void, OnUpdate, float);
    FUNCTION().PRIVATE().SIGNATURE(void, OnDraw);
    FUNCTION().PRIVATE().SIGNATURE(void, OnRemoveFromScene);
    FUNCTION().PRIVATE().SIGNATURE(void, DrawLate);
    FUNCTION().PRIVATE().SIGNATURE(void, DrawMeshes, const Ref<Material>&, int, int);
    FUNCTION().PRIVATE().SIGNATURE(String, MakeSignature);
    FUNCTION().PRIVATE().SIGNATURE(String, MakeLevelKey);
    FUNCTION().PRIVATE().SIGNATURE(void, BuildHorizon, Castle*, const Vec2F&, const Vec2F&);
    FUNCTION().PRIVATE().SIGNATURE(void, BuildProps, Castle*, const Vec2F&, const Vec2F&);
}
END_META;
// --- END META ---
