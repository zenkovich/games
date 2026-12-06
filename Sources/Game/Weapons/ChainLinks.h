#pragma once

#include "box3d/box3d.h"
#include "o2/Render/Meshes/Mesh.h"
#include "o2/Scene/Component.h"
#include "o2/Utils/Math/Color.h"

using namespace o2;

// The chain between the two balls of a chain shot: oval iron links strung from one body to the other,
// sagging when slack. The links are made where the bodies are at the moment of drawing, after the physics
// has moved them, so the chain never lags behind the balls
class ChainLinks: public Component
{
public:
    int    links = 9;          // @SERIALIZABLE @EDITOR_PROPERTY
    float  linkWidth = 16.0f;  // Outer width of a link, world units @SERIALIZABLE @EDITOR_PROPERTY
    float  wire = 5.0f;        // Thickness of the wire @SERIALIZABLE @EDITOR_PROPERTY
    Color4 color = Color4(92, 96, 108, 255); // @SERIALIZABLE @EDITOR_PROPERTY

public:
    // Strings the chain between the bodies; length is the chain when tight
    void Track(b3BodyId from, b3BodyId to, float length);

    // Hides the chain
    void Hide();

    // Returns true while the chain is shown
    bool IsShown() const;

    SceneDrawableCategory GetSceneDrawableCategory() const override;
    bool Get3DDrawableBounds(AABB& bounds) override;

    SERIALIZABLE(ChainLinks);
    CLONEABLE_REF(ChainLinks);

private:
    b3BodyId  mFrom = {};
    b3BodyId  mTo = {};
    float     mLength = 0.0f;
    bool      mShown = false;
    Ref<Mesh> mMesh;
    int       mBuiltFrame = -1;

private:
    void OnDraw() override;

    bool GetEnds(Vec3F& from, Vec3F& to) const;
    void Rebuild();

    REF_COUNTERABLE_IMPL(Component);
};
// --- META ---

CLASS_BASES_META(ChainLinks)
{
    BASE_CLASS(Component);
}
END_META;
CLASS_FIELDS_META(ChainLinks)
{
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(9).NAME(links);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(16.0f).NAME(linkWidth);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(5.0f).NAME(wire);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(Color4(92, 96, 108, 255)).NAME(color);
    FIELD().PRIVATE().NAME(mFrom);
    FIELD().PRIVATE().NAME(mTo);
    FIELD().PRIVATE().DEFAULT_VALUE(0.0f).NAME(mLength);
    FIELD().PRIVATE().DEFAULT_VALUE(false).NAME(mShown);
    FIELD().PRIVATE().NAME(mMesh);
    FIELD().PRIVATE().DEFAULT_VALUE(-1).NAME(mBuiltFrame);
}
END_META;
CLASS_METHODS_META(ChainLinks)
{

    FUNCTION().PUBLIC().SIGNATURE(void, Track, b3BodyId, b3BodyId, float);
    FUNCTION().PUBLIC().SIGNATURE(void, Hide);
    FUNCTION().PUBLIC().SIGNATURE(bool, IsShown);
    FUNCTION().PUBLIC().SIGNATURE(SceneDrawableCategory, GetSceneDrawableCategory);
    FUNCTION().PUBLIC().SIGNATURE(bool, Get3DDrawableBounds, AABB&);
    FUNCTION().PRIVATE().SIGNATURE(void, OnDraw);
    FUNCTION().PRIVATE().SIGNATURE(bool, GetEnds, Vec3F&, Vec3F&);
    FUNCTION().PRIVATE().SIGNATURE(void, Rebuild);
}
END_META;
// --- END META ---
