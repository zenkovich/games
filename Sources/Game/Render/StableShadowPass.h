#pragma once

#include "o2/Assets/Types/BinaryAsset.h"
#include "o2/Render/Camera.h"
#include "o2/Render/Meshes/Mesh.h"
#include "o2/Render/Pipeline/DeferredPasses.h"
#include "o2/Render/Resources/Material.h"
#include "o2/Render/Resources/TextureRef.h"
#include "o2/Scene/Components/LightComponent.h"

using namespace o2;

// Sun shadow map over the parts the game names, stepped in size and texel-snapped; redrawn only when casters move
class StableShadowPass: public ShadowMapPass
{
public:
    float sizeStep = 250.0f;        // Square size step, world units @SERIALIZABLE @EDITOR_PROPERTY
    float casterReach = 2500.0f;    // Reach towards the sun past the parts, world units @SERIALIZABLE @EDITOR_PROPERTY
    bool  redrawEveryFrame = false; // Draws the map every frame, moved or not @SERIALIZABLE @EDITOR_PROPERTY
    float dirtyInterval = 0.0f;     // Redraw gap for moving casters, s; 0 = each frame @SERIALIZABLE @EDITOR_PROPERTY
    bool  ownMaterial = false;      // Own depth material instead of the engine's @SERIALIZABLE @EDITOR_PROPERTY
    bool  stillLayer = true;        // Static casters in own map; needs ownMaterial @SERIALIZABLE @EDITOR_PROPERTY

    AssetRef<BinaryAsset> vertexShader;   // Writes the depth along the light, GLSL text @SERIALIZABLE @EDITOR_PROPERTY
    AssetRef<BinaryAsset> fragmentShader; // @SERIALIZABLE @EDITOR_PROPERTY

    AssetRef<BinaryAsset> pieceVertexShader;   // Castle pieces placed by vertex data @SERIALIZABLE @EDITOR_PROPERTY
    AssetRef<BinaryAsset> pieceFragmentShader; // @SERIALIZABLE @EDITOR_PROPERTY

    AssetRef<BinaryAsset> propsVertexShader;   // Props, leaves cut out by the atlas @SERIALIZABLE @EDITOR_PROPERTY
    AssetRef<BinaryAsset> propsFragmentShader; // @SERIALIZABLE @EDITOR_PROPERTY

    AssetRef<BinaryAsset> copyVertexShader;   // Copies the still map into the shadow map @SERIALIZABLE @EDITOR_PROPERTY
    AssetRef<BinaryAsset> copyFragmentShader; // @SERIALIZABLE @EDITOR_PROPERTY

public:
    StableShadowPass();

    // Copies settings only, the clone makes its own map and material
    StableShadowPass(const StableShadowPass& other);

    void Execute(RenderPassContext& context) override;

    // Returns true when the map holds the shadows of this frame
    bool IsReady() const;

    // Returns the texels on a side
    int GetMapSize() const;

    // Returns the direction the light goes
    const Vec3F& GetDirection() const;

    // Returns the depth along the light the map starts from
    float GetDepthNear() const;

    // Returns one over the depth the map covers
    float GetDepthScale() const;

    // Returns the world size of a texel
    float GetTexelSize() const;

    // Returns the first directional light of the scene
    static Ref<LightComponent> FindSun();

    SERIALIZABLE(StableShadowPass);
    CLONEABLE_REF(StableShadowPass);

protected:
    Ref<ShaderParamFloatVector> mAxisParam;
    Ref<ShaderParamFloat>       mScaleParam;
    Ref<Material>               mPieceMaterial;   // The castle pieces placed by the vertex data
    Ref<ShaderParamFloatVector> mPieceAxisParam;
    Ref<ShaderParamFloat>       mPieceScaleParam;
    bool                        mPieceFailed = false;
    Ref<Material>               mPropsMaterial;   // The props, their leaves cut out
    Ref<ShaderParamFloatVector> mPropsAxisParam;
    Ref<ShaderParamFloat>       mPropsScaleParam;
    Ref<ShaderParamFloatVector> mPropsAtlasParam;
    bool                        mPropsFailed = false;
    TextureRef                  mStillMap;        // The casters staying put
    bool                        mStillDrawn = false;
    Ref<Material>               mCopyMaterial;    // Lays the map of the casters staying put into the shadow map
    Ref<ShaderParamFloat>       mCopyShareParam;
    Ref<Mesh>                   mCopyQuad;
    bool                        mCopyFailed = false;
    bool          mMaterialFailed = false;
    bool          mPatched = false;
    float         mStateLogTime = 0.0f;

    Vec3F mDirection;
    bool  mPendingDirty = false; // Casters moved since the map was drawn
    float mLastDrawTime = -1.0f;
    float mDepthNear = 0.0f;
    float mDepthScale = 1.0f;
    float mTexelSize = 1.0f;
    bool  mReady = false;
    bool  mDrawn = false;

protected:
    bool EnsureMaterial();
    bool PatchEngineMaterial();
    void EnsurePieceMaterial();
    // Props into the map with leaves cut out of their cards; made once the lighting pass has given the atlas
    void EnsurePropsMaterial();
    bool EnsureStillLayer();
    void DrawCasters(RenderPassContext& context, const Camera& camera, bool stillDue);
    void DrawStillCasters(const RenderPassContext& context);
    void CopyStillMap();
};
// --- META ---

CLASS_BASES_META(StableShadowPass)
{
    BASE_CLASS(ShadowMapPass);
}
END_META;
CLASS_FIELDS_META(StableShadowPass)
{
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(250.0f).NAME(sizeStep);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(2500.0f).NAME(casterReach);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(false).NAME(redrawEveryFrame);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.0f).NAME(dirtyInterval);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(false).NAME(ownMaterial);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(true).NAME(stillLayer);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().NAME(vertexShader);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().NAME(fragmentShader);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().NAME(pieceVertexShader);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().NAME(pieceFragmentShader);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().NAME(propsVertexShader);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().NAME(propsFragmentShader);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().NAME(copyVertexShader);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().NAME(copyFragmentShader);
    FIELD().PROTECTED().NAME(mAxisParam);
    FIELD().PROTECTED().NAME(mScaleParam);
    FIELD().PROTECTED().NAME(mPieceMaterial);
    FIELD().PROTECTED().NAME(mPieceAxisParam);
    FIELD().PROTECTED().NAME(mPieceScaleParam);
    FIELD().PROTECTED().DEFAULT_VALUE(false).NAME(mPieceFailed);
    FIELD().PROTECTED().NAME(mPropsMaterial);
    FIELD().PROTECTED().NAME(mPropsAxisParam);
    FIELD().PROTECTED().NAME(mPropsScaleParam);
    FIELD().PROTECTED().NAME(mPropsAtlasParam);
    FIELD().PROTECTED().DEFAULT_VALUE(false).NAME(mPropsFailed);
    FIELD().PROTECTED().NAME(mStillMap);
    FIELD().PROTECTED().DEFAULT_VALUE(false).NAME(mStillDrawn);
    FIELD().PROTECTED().NAME(mCopyMaterial);
    FIELD().PROTECTED().NAME(mCopyShareParam);
    FIELD().PROTECTED().NAME(mCopyQuad);
    FIELD().PROTECTED().DEFAULT_VALUE(false).NAME(mCopyFailed);
    FIELD().PROTECTED().DEFAULT_VALUE(false).NAME(mMaterialFailed);
    FIELD().PROTECTED().DEFAULT_VALUE(false).NAME(mPatched);
    FIELD().PROTECTED().DEFAULT_VALUE(0.0f).NAME(mStateLogTime);
    FIELD().PROTECTED().NAME(mDirection);
    FIELD().PROTECTED().DEFAULT_VALUE(false).NAME(mPendingDirty);
    FIELD().PROTECTED().DEFAULT_VALUE(-1.0f).NAME(mLastDrawTime);
    FIELD().PROTECTED().DEFAULT_VALUE(0.0f).NAME(mDepthNear);
    FIELD().PROTECTED().DEFAULT_VALUE(1.0f).NAME(mDepthScale);
    FIELD().PROTECTED().DEFAULT_VALUE(1.0f).NAME(mTexelSize);
    FIELD().PROTECTED().DEFAULT_VALUE(false).NAME(mReady);
    FIELD().PROTECTED().DEFAULT_VALUE(false).NAME(mDrawn);
}
END_META;
CLASS_METHODS_META(StableShadowPass)
{

    FUNCTION().PUBLIC().CONSTRUCTOR();
    FUNCTION().PUBLIC().CONSTRUCTOR(const StableShadowPass&);
    FUNCTION().PUBLIC().SIGNATURE(void, Execute, RenderPassContext&);
    FUNCTION().PUBLIC().SIGNATURE(bool, IsReady);
    FUNCTION().PUBLIC().SIGNATURE(int, GetMapSize);
    FUNCTION().PUBLIC().SIGNATURE(const Vec3F&, GetDirection);
    FUNCTION().PUBLIC().SIGNATURE(float, GetDepthNear);
    FUNCTION().PUBLIC().SIGNATURE(float, GetDepthScale);
    FUNCTION().PUBLIC().SIGNATURE(float, GetTexelSize);
    FUNCTION().PUBLIC().SIGNATURE_STATIC(Ref<LightComponent>, FindSun);
    FUNCTION().PROTECTED().SIGNATURE(bool, EnsureMaterial);
    FUNCTION().PROTECTED().SIGNATURE(bool, PatchEngineMaterial);
    FUNCTION().PROTECTED().SIGNATURE(void, EnsurePieceMaterial);
    FUNCTION().PROTECTED().SIGNATURE(void, EnsurePropsMaterial);
    FUNCTION().PROTECTED().SIGNATURE(bool, EnsureStillLayer);
    FUNCTION().PROTECTED().SIGNATURE(void, DrawCasters, RenderPassContext&, const Camera&, bool);
    FUNCTION().PROTECTED().SIGNATURE(void, DrawStillCasters, const RenderPassContext&);
    FUNCTION().PROTECTED().SIGNATURE(void, CopyStillMap);
}
END_META;
// --- END META ---
