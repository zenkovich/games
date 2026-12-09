#pragma once

#include "o2/Assets/Types/ImageAsset.h"
#include "o2/Render/Meshes/Mesh.h"
#include "o2/Scene/Component.h"
#include "o2/Utils/Math/Color.h"

using namespace o2;

// Electric arcs: jagged bolts between points that flicker into new shapes many times a second and fade
// out. Each bolt is a bright core in a wide faint glow, both turned to face the eye, drawn with the
// transparent 3D content; their light comes from the bloom
class ArcLines: public Component
{
public:
    AssetRef<ImageAsset> glow; // Picture across a bolt: bright in the middle, clear at the sides @SERIALIZABLE @EDITOR_PROPERTY

    Color4 coreColor = Color4(255, 255, 255, 255); // @SERIALIZABLE @EDITOR_PROPERTY
    Color4 glowColor = Color4(150, 120, 255, 200); // @SERIALIZABLE @EDITOR_PROPERTY
    float  width = 26.0f;      // Width of the core, world units @SERIALIZABLE @EDITOR_PROPERTY
    float  glowWidth = 3.2f;   // Width of the glow, times the core @SERIALIZABLE @EDITOR_PROPERTY
    float  stray = 0.16f;      // How far a bolt strays from the straight line, share of its length @SERIALIZABLE @EDITOR_PROPERTY
    int    bends = 9;          // Bends of one bolt @SERIALIZABLE @EDITOR_PROPERTY
    float  flicker = 22.0f;    // New shapes a second @SERIALIZABLE @EDITOR_PROPERTY
    float  forkChance = 0.5f;  // Chance of a bolt to throw a short fork @SERIALIZABLE @EDITOR_PROPERTY
    int    maxArcs = 32;       // @SERIALIZABLE @EDITOR_PROPERTY
    bool   natural = false;    // Bolts of a storm: one jagged shape branching on its way, struck twice and gone; no flicker of the shape @SERIALIZABLE @EDITOR_PROPERTY
    int    branches = 3;       // Branches of a natural bolt @SERIALIZABLE @EDITOR_PROPERTY

public:
    // Shows a bolt between the points for the time; scale makes it wider
    void AddArc(const Vec3F& from, const Vec3F& to, float life, float scale = 1.0f);

    // Sets the point the bolts are turned to
    void SetEye(const Vec3F& eye);

    // Removes all the bolts
    void Clear();

    // Returns the number of bolts shown
    int GetArcsCount() const;

    SceneDrawableCategory GetSceneDrawableCategory() const override;
    bool Get3DDrawableBounds(AABB& bounds) override;
    bool Is3DDrawableTransparent() const override;

    SERIALIZABLE(ArcLines);
    CLONEABLE_REF(ArcLines);

private:
    struct Arc
    {
        Vec3F from;
        Vec3F to;
        float life = 0.0f;
        float age = 0.0f;
        float scale = 1.0f;
        float reshape = 0.0f;

        std::vector<Vec3F> points;
        std::vector<Vec3F> fork;
        std::vector<std::vector<Vec3F>> limbs; // The branches of a natural bolt, the thinner ones last

        bool operator==(const Arc& other) const { return false; }
    };

private:
    Vector<Arc> mArcs;
    Ref<Mesh>   mMesh;
    Vec3F       mEye;
    AABB        mBounds;

private:
    void OnUpdate(float dt) override;
    void OnDraw() override;

    void Reshape(Arc& arc);
    void ShapeNatural(Arc& arc);
    void Rebuild();
    void AddStrip(const std::vector<Vec3F>& points, float halfWidth, const Color4& color, const RectF& tile,
                  UInt& vertex, UInt& index, Vec3F& low, Vec3F& high);

    REF_COUNTERABLE_IMPL(Component);
};
// --- META ---

CLASS_BASES_META(ArcLines)
{
    BASE_CLASS(Component);
}
END_META;
CLASS_FIELDS_META(ArcLines)
{
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().NAME(glow);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(Color4(255, 255, 255, 255)).NAME(coreColor);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(Color4(150, 120, 255, 200)).NAME(glowColor);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(26.0f).NAME(width);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(3.2f).NAME(glowWidth);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.16f).NAME(stray);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(9).NAME(bends);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(22.0f).NAME(flicker);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.5f).NAME(forkChance);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(32).NAME(maxArcs);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(false).NAME(natural);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(3).NAME(branches);
    FIELD().PRIVATE().NAME(mArcs);
    FIELD().PRIVATE().NAME(mMesh);
    FIELD().PRIVATE().NAME(mEye);
    FIELD().PRIVATE().NAME(mBounds);
}
END_META;
CLASS_METHODS_META(ArcLines)
{

    FUNCTION().PUBLIC().SIGNATURE(void, AddArc, const Vec3F&, const Vec3F&, float, float);
    FUNCTION().PUBLIC().SIGNATURE(void, SetEye, const Vec3F&);
    FUNCTION().PUBLIC().SIGNATURE(void, Clear);
    FUNCTION().PUBLIC().SIGNATURE(int, GetArcsCount);
    FUNCTION().PUBLIC().SIGNATURE(SceneDrawableCategory, GetSceneDrawableCategory);
    FUNCTION().PUBLIC().SIGNATURE(bool, Get3DDrawableBounds, AABB&);
    FUNCTION().PUBLIC().SIGNATURE(bool, Is3DDrawableTransparent);
    FUNCTION().PRIVATE().SIGNATURE(void, OnUpdate, float);
    FUNCTION().PRIVATE().SIGNATURE(void, OnDraw);
    FUNCTION().PRIVATE().SIGNATURE(void, Reshape, Arc&);
    FUNCTION().PRIVATE().SIGNATURE(void, ShapeNatural, Arc&);
    FUNCTION().PRIVATE().SIGNATURE(void, Rebuild);
    FUNCTION().PRIVATE().SIGNATURE(void, AddStrip, const std::vector<Vec3F>&, float, const Color4&, const RectF&, UInt&, UInt&, Vec3F&, Vec3F&);
}
END_META;
// --- END META ---
