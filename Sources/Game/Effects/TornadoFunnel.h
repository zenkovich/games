#pragma once

#include "o2/Assets/Types/BinaryAsset.h"
#include "o2/Render/Meshes/Mesh.h"
#include "o2/Render/Resources/Material.h"
#include "o2/Scene/Component.h"
#include "o2/Utils/Math/Color.h"

using namespace o2;

// The funnel of a tornado as a mesh, the way the stylized games draw it: nested shells around a swaying, bending
// axis, each cut by the shader out of a noise running around and up into wind bands with crisp edges - the narrow
// core turns fastest, the outer wisps slowest and against it, a dust skirt rolls at the ground, a crown of ribbons
// flares out at the top under the wall cloud. The bands are eaten away where a shell fades, and its outline wobbles
class TornadoFunnel: public Component
{
public:
    AssetRef<BinaryAsset> vertexShader;   // Tornado.vsh @SERIALIZABLE @EDITOR_PROPERTY
    AssetRef<BinaryAsset> fragmentShader; // Tornado.fsh @SERIALIZABLE @EDITOR_PROPERTY

    float height = 1500.0f;    // @SERIALIZABLE @EDITOR_PROPERTY
    float baseRadius = 90.0f;  // Radius of the body at the ground @SERIALIZABLE @EDITOR_PROPERTY
    float topRadius = 520.0f;  // ... and at the top @SERIALIZABLE @EDITOR_PROPERTY
    float spin = 4.4f;         // Radians a second the body turns @SERIALIZABLE @EDITOR_PROPERTY
    float rise = 2.2f;         // How fast the bands run up, noise cells a second @SERIALIZABLE @EDITOR_PROPERTY
    float sway = 120.0f;       // How far the axis sways at the top @SERIALIZABLE @EDITOR_PROPERTY
    float lean = 0.35f;        // How far the top lags behind as it moves, seconds of its way @SERIALIZABLE @EDITOR_PROPERTY
    float wobble = 0.12f;      // How much the outline wobbles, share of the radius @SERIALIZABLE @EDITOR_PROPERTY
    float density = 1.0f;      // Times how much of the noise the shells keep: lower - thinner bands @SERIALIZABLE @EDITOR_PROPERTY
    float softness = 0.035f;   // Softness of their edges @SERIALIZABLE @EDITOR_PROPERTY
    int   segments = 40;       // Columns around a shell @SERIALIZABLE @EDITOR_PROPERTY

public:
    // Sets how strong it is now: 0 - gone, 1 - in full; it grows and dies down with it
    void SetStrength(float strength);

    // Lights it up from inside for a moment, as a lightning does
    void Flash(float power);

    // Returns the point of its axis at the share of its height, in the world
    Vec3F GetAxisPoint(float share) const;

    // Returns the radius of its body at the share of its height
    float GetRadius(float share) const;

    SceneDrawableCategory GetSceneDrawableCategory() const override;
    bool Get3DDrawableBounds(AABB& bounds) override;
    bool Is3DDrawableTransparent() const override;

    SERIALIZABLE(TornadoFunnel);
    CLONEABLE_REF(TornadoFunnel);

private:
    struct Shell
    {
        float  bottom = 0.0f;       // Its height range, shares of the funnel's
        float  top = 1.0f;
        float  bottomRadius = 1.0f; // Times the body's radius
        float  topRadius = 1.0f;
        float  flare = 1.0f;        // How the radius grows up: under 1 - fast at the bottom
        Color4 tint;
        float  light = 0.5f;        // How light its bands go toward white
        float  opacity = 1.0f;
        float  keep = 1.0f;         // How much of the noise is kept: less - thinner, broken wisps
        float  spin = 1.0f;         // Times the funnel's spin
        float  twist = 0.0f;        // Radians the bands turn over its height
        float  around = 1.0f;       // Noise cells around ...
        float  along = 6.0f;        // ... and over its height
        float  rise = 1.0f;         // Times the funnel's rise
        float  fadeBottom = 0.1f;   // Shares of its height it is eaten away over at the ends
        float  fadeTop = 0.2f;
        int    rings = 20;

        bool operator==(const Shell& other) const { return false; }
    };

private:
    Vector<Shell> mShells;
    Vector<float> mAngles;
    Vector<float> mFacing;
    Ref<Mesh>     mMesh;
    AABB          mBounds;
    float         mTime = 0.0f;
    float         mStrength = 1.0f;
    float         mShown = 0.0f;
    float         mFlash = 0.0f;
    Vec3F         mBase;
    Vec3F         mDrift;
    Vec3F         mLastBase;
    bool          mPlaced = false;

    Ref<Material>               mMaterial;
    Ref<ShaderParamFloatVector> mParams;
    bool                        mMaterialFailed = false;

private:
    void OnUpdate(float dt) override;
    void OnDraw() override;

    void MakeShells();
    bool EnsureMaterial();
    void Rebuild();
    Vec3F AxisOffset(float share) const;

    REF_COUNTERABLE_IMPL(Component);
};
// --- META ---

CLASS_BASES_META(TornadoFunnel)
{
    BASE_CLASS(Component);
}
END_META;
CLASS_FIELDS_META(TornadoFunnel)
{
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().NAME(vertexShader);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().NAME(fragmentShader);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(1500.0f).NAME(height);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(90.0f).NAME(baseRadius);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(520.0f).NAME(topRadius);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(4.4f).NAME(spin);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(2.2f).NAME(rise);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(120.0f).NAME(sway);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.35f).NAME(lean);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.12f).NAME(wobble);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(1.0f).NAME(density);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.035f).NAME(softness);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(40).NAME(segments);
    FIELD().PRIVATE().NAME(mShells);
    FIELD().PRIVATE().NAME(mAngles);
    FIELD().PRIVATE().NAME(mFacing);
    FIELD().PRIVATE().NAME(mMesh);
    FIELD().PRIVATE().NAME(mBounds);
    FIELD().PRIVATE().DEFAULT_VALUE(0.0f).NAME(mTime);
    FIELD().PRIVATE().DEFAULT_VALUE(1.0f).NAME(mStrength);
    FIELD().PRIVATE().DEFAULT_VALUE(0.0f).NAME(mShown);
    FIELD().PRIVATE().DEFAULT_VALUE(0.0f).NAME(mFlash);
    FIELD().PRIVATE().NAME(mBase);
    FIELD().PRIVATE().NAME(mDrift);
    FIELD().PRIVATE().NAME(mLastBase);
    FIELD().PRIVATE().DEFAULT_VALUE(false).NAME(mPlaced);
    FIELD().PRIVATE().NAME(mMaterial);
    FIELD().PRIVATE().NAME(mParams);
    FIELD().PRIVATE().DEFAULT_VALUE(false).NAME(mMaterialFailed);
}
END_META;
CLASS_METHODS_META(TornadoFunnel)
{

    FUNCTION().PUBLIC().SIGNATURE(void, SetStrength, float);
    FUNCTION().PUBLIC().SIGNATURE(void, Flash, float);
    FUNCTION().PUBLIC().SIGNATURE(Vec3F, GetAxisPoint, float);
    FUNCTION().PUBLIC().SIGNATURE(float, GetRadius, float);
    FUNCTION().PUBLIC().SIGNATURE(SceneDrawableCategory, GetSceneDrawableCategory);
    FUNCTION().PUBLIC().SIGNATURE(bool, Get3DDrawableBounds, AABB&);
    FUNCTION().PUBLIC().SIGNATURE(bool, Is3DDrawableTransparent);
    FUNCTION().PRIVATE().SIGNATURE(void, OnUpdate, float);
    FUNCTION().PRIVATE().SIGNATURE(void, OnDraw);
    FUNCTION().PRIVATE().SIGNATURE(void, MakeShells);
    FUNCTION().PRIVATE().SIGNATURE(bool, EnsureMaterial);
    FUNCTION().PRIVATE().SIGNATURE(void, Rebuild);
    FUNCTION().PRIVATE().SIGNATURE(Vec3F, AxisOffset, float);
}
END_META;
// --- END META ---
