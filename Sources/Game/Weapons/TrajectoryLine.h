#pragma once

#include "o2/Assets/Types/ImageAsset.h"
#include "o2/Render/Meshes/Mesh.h"
#include "o2/Scene/Component.h"
#include "o2/Utils/Math/Color.h"

using namespace o2;

// Dashed line of the flight of the aimed shot: dashes along the path running towards the target, turned
// to face the camera, fading in at the muzzle and out at the end. Drawn over the scene with the
// transparent 3D content
class TrajectoryLine: public Component
{
public:
    AssetRef<ImageAsset> dash; // Picture of one dash, lying along its height @SERIALIZABLE @EDITOR_PROPERTY

    float  width = 18.0f;      // World units @SERIALIZABLE @EDITOR_PROPERTY
    float  dashLength = 52.0f; // @SERIALIZABLE @EDITOR_PROPERTY
    float  gapLength = 34.0f;  // @SERIALIZABLE @EDITOR_PROPERTY
    float  speed = 150.0f;     // How fast the dashes run, world units a second @SERIALIZABLE @EDITOR_PROPERTY
    float  fadeIn = 120.0f;    // Length at the muzzle the dashes appear over @SERIALIZABLE @EDITOR_PROPERTY
    float  fadeOut = 0.25f;    // Share of the line at its end the dashes fade over @SERIALIZABLE @EDITOR_PROPERTY
    Color4 color = Color4(255, 255, 255, 235);  // @SERIALIZABLE @EDITOR_PROPERTY
    Color4 endColor = Color4(255, 170, 90, 0);  // Color at the end of the line @SERIALIZABLE @EDITOR_PROPERTY

public:
    // Shows the line along the points, its dashes turned to face the eye
    void Show(const Vector<Vec3F>& points, const Vec3F& eye);

    void Hide();

    bool IsShown() const;

    SceneDrawableCategory GetSceneDrawableCategory() const override;
    bool Get3DDrawableBounds(AABB& bounds) override;
    bool Is3DDrawableTransparent() const override;

    SERIALIZABLE(TrajectoryLine);
    CLONEABLE_REF(TrajectoryLine);

private:
    Ref<Mesh>      mMesh;
    Vector<Vec3F>  mPoints;
    Vector<float>  mDistances; // Length of the path up to each point
    Vec3F          mEye;
    AABB           mBounds;
    float          mTime = 0.0f;
    bool           mShown = false;

private:
    void OnUpdate(float dt) override;
    void OnDraw() override;

    void Rebuild();
    Vec3F PointAt(float distance, Vec3F& tangent) const;

    REF_COUNTERABLE_IMPL(Component);
};
// --- META ---

CLASS_BASES_META(TrajectoryLine)
{
    BASE_CLASS(Component);
}
END_META;
CLASS_FIELDS_META(TrajectoryLine)
{
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().NAME(dash);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(18.0f).NAME(width);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(52.0f).NAME(dashLength);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(34.0f).NAME(gapLength);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(150.0f).NAME(speed);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(120.0f).NAME(fadeIn);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.25f).NAME(fadeOut);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(Color4(255, 255, 255, 235)).NAME(color);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(Color4(255, 170, 90, 0)).NAME(endColor);
    FIELD().PRIVATE().NAME(mMesh);
    FIELD().PRIVATE().NAME(mPoints);
    FIELD().PRIVATE().NAME(mDistances);
    FIELD().PRIVATE().NAME(mEye);
    FIELD().PRIVATE().NAME(mBounds);
    FIELD().PRIVATE().DEFAULT_VALUE(0.0f).NAME(mTime);
    FIELD().PRIVATE().DEFAULT_VALUE(false).NAME(mShown);
}
END_META;
CLASS_METHODS_META(TrajectoryLine)
{

    FUNCTION().PUBLIC().SIGNATURE(void, Show, const Vector<Vec3F>&, const Vec3F&);
    FUNCTION().PUBLIC().SIGNATURE(void, Hide);
    FUNCTION().PUBLIC().SIGNATURE(bool, IsShown);
    FUNCTION().PUBLIC().SIGNATURE(SceneDrawableCategory, GetSceneDrawableCategory);
    FUNCTION().PUBLIC().SIGNATURE(bool, Get3DDrawableBounds, AABB&);
    FUNCTION().PUBLIC().SIGNATURE(bool, Is3DDrawableTransparent);
    FUNCTION().PRIVATE().SIGNATURE(void, OnUpdate, float);
    FUNCTION().PRIVATE().SIGNATURE(void, OnDraw);
    FUNCTION().PRIVATE().SIGNATURE(void, Rebuild);
    FUNCTION().PRIVATE().SIGNATURE(Vec3F, PointAt, float, Vec3F&);
}
END_META;
// --- END META ---
