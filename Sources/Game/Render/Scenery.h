#pragma once

#include "Castle/Castle.h"
#include "o2/Render/Meshes/Mesh.h"
#include "o2/Scene/Component.h"
#include "o2/Scene/ComponentLinkRef.h"

using namespace o2;

// Normals of a model made smooth: the faces meeting at a point share one normal unless they meet at an edge sharper
// than the crease, degrees. Turns the facets of a low poly model into soft rounded shading
Vector<Vec3F> SmoothNormals(const Vector<Vec3F>& points, const Vector<Vec3F>& normals, const Vector<UInt>& indices, float crease);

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
    int         mCasters = 0;
    Ref<Mesh>   mHorizon;
    AABB        mBounds;
    bool        mHasBounds = false;
    int         mProps = 0;
    int         mHouses = 0;
    Vec2F       mHamlet;
    String      mSignature;         // Of the level the land was made for

private:
    void OnUpdate(float dt) override;
    void OnDraw() override;

    String MakeSignature() const;
    void BuildHorizon(Castle* ground, const Vec2F& min, const Vec2F& max);
    void BuildProps(Castle* ground, const Vec2F& min, const Vec2F& max);

    REF_COUNTERABLE_IMPL(Component);
};
// --- META ---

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
    FIELD().PRIVATE().NAME(mMeshes);
    FIELD().PRIVATE().NAME(mMeshBounds);
    FIELD().PRIVATE().DEFAULT_VALUE(0).NAME(mCasters);
    FIELD().PRIVATE().NAME(mHorizon);
    FIELD().PRIVATE().NAME(mBounds);
    FIELD().PRIVATE().DEFAULT_VALUE(false).NAME(mHasBounds);
    FIELD().PRIVATE().DEFAULT_VALUE(0).NAME(mProps);
    FIELD().PRIVATE().DEFAULT_VALUE(0).NAME(mHouses);
    FIELD().PRIVATE().NAME(mHamlet);
    FIELD().PRIVATE().NAME(mSignature);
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
    FUNCTION().PRIVATE().SIGNATURE(String, MakeSignature);
    FUNCTION().PRIVATE().SIGNATURE(void, BuildHorizon, Castle*, const Vec2F&, const Vec2F&);
    FUNCTION().PRIVATE().SIGNATURE(void, BuildProps, Castle*, const Vec2F&, const Vec2F&);
}
END_META;
// --- END META ---
