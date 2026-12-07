#pragma once

#include "o2/Assets/Types/BinaryAsset.h"
#include "o2/Assets/Types/ImageAsset.h"
#include "o2/Render/Meshes/Mesh.h"
#include "o2/Render/Pipeline/DeferredPasses.h"
#include "o2/Render/Pipeline/RenderPass.h"
#include "o2/Render/Resources/Material.h"

using namespace o2;

// Lights the G-buffer for the game: the sun with soft shadows from the StableShadowPass of the same
// pipeline, light of the sky and of the ground for the ambient, a rim on the edges turned from the
// camera, haze in the distance and the aim mark laid over the place the shot is going to. It is the
// engine's deferred lighting pass with the fragment shader of its material swapped; without the shader
// it lights the frame the engine's way
class SoftLightingPass: public DeferredLightingPass
{
public:
    Color4 skyColor = Color4(214, 230, 255, 255);   // Light of the sky on faces looking up @SERIALIZABLE @EDITOR_PROPERTY
    Color4 groundColor = Color4(168, 150, 120, 255); // Light bounced from the ground on faces looking down @SERIALIZABLE @EDITOR_PROPERTY
    float  ambient = 0.6f;          // Strength of both @SERIALIZABLE @EDITOR_PROPERTY
    float  sunWrap = 0.2f;          // How far the sun light wraps around to the faces turned from it @SERIALIZABLE @EDITOR_PROPERTY
    float  shadowStrength = 0.8f;   // Share of the sun light a shadow takes @SERIALIZABLE @EDITOR_PROPERTY
    float  shadowSoftness = 2.4f;   // Radius of the blur of the shadow edges, texels @SERIALIZABLE @EDITOR_PROPERTY
    float  shadowBias = 4.0f;       // World units @SERIALIZABLE @EDITOR_PROPERTY
    float  normalOffset = 2.5f;     // Shift of the looked up point along the normal, texels @SERIALIZABLE @EDITOR_PROPERTY
    float  rimStrength = 0.22f;     // Sky light on the edges turned from the camera @SERIALIZABLE @EDITOR_PROPERTY
    Color4 fogColor = Color4(200, 228, 246, 255); // Haze of the distance, the color of the horizon @SERIALIZABLE @EDITOR_PROPERTY
    float  fogStart = 5000.0f;      // @SERIALIZABLE @EDITOR_PROPERTY
    float  fogEnd = 24000.0f;       // @SERIALIZABLE @EDITOR_PROPERTY
    float  fogMax = 0.75f;          // @SERIALIZABLE @EDITOR_PROPERTY
    float  groundNoise = 0.1f;      // Lighter and darker patches on the flat ground @SERIALIZABLE @EDITOR_PROPERTY
    float  groundNoiseScale = 380.0f; // Size of the patches, world units @SERIALIZABLE @EDITOR_PROPERTY
    Color4 aimColor = Color4(255, 96, 40, 255); // @SERIALIZABLE @EDITOR_PROPERTY
    float  aimOpacity = 0.9f;       // @SERIALIZABLE @EDITOR_PROPERTY
    float  aimSpin = 1.6f;          // Turns of the ticks of the mark, radians a second @SERIALIZABLE @EDITOR_PROPERTY
    float  aimPulse = 1.2f;         // Waves running out of the middle of the mark a second @SERIALIZABLE @EDITOR_PROPERTY
    Color4 waterColor = Color4(42, 108, 150, 255); // Deep water; the shallow and the sky's reflection mix in @SERIALIZABLE @EDITOR_PROPERTY
    float  waveSize = 160.0f;       // Size of the ripples, world units @SERIALIZABLE @EDITOR_PROPERTY
    float  occlusionRadius = 70.0f; // Reach of the shading of the corners, world units @SERIALIZABLE @EDITOR_PROPERTY
    float  occlusionStrength = 0.55f; // @SERIALIZABLE @EDITOR_PROPERTY
    bool   ownMaterial = false;     // Draws the frame with a material and a quad of its own instead of the engine's ones @SERIALIZABLE @EDITOR_PROPERTY
    bool   flipY = false;           // Reads the G-buffer upside down; the own quad only @SERIALIZABLE @EDITOR_PROPERTY
    bool   shadowFlipY = false;     // Reads the shadow map upside down @SERIALIZABLE @EDITOR_PROPERTY
    int    debugView = 0;           // 0 lit, 1 albedo, 2 normals, 3 shadows, 4 positions, 5 shadow map @SERIALIZABLE @EDITOR_PROPERTY

    AssetRef<BinaryAsset> vertexShader;   // GLSL text @SERIALIZABLE @EDITOR_PROPERTY
    AssetRef<BinaryAsset> fragmentShader; // @SERIALIZABLE @EDITOR_PROPERTY

    AssetRef<BinaryAsset> pieceVertexShader;   // G-buffer shaders of the castle pieces: char and glowing coal of the burning wood @SERIALIZABLE @EDITOR_PROPERTY
    AssetRef<BinaryAsset> pieceFragmentShader; // @SERIALIZABLE @EDITOR_PROPERTY
    AssetRef<BinaryAsset> terrainFragmentShader; // G-buffer shader of the ground, with the pieces' vertex one @SERIALIZABLE @EDITOR_PROPERTY
    AssetRef<BinaryAsset> waterFragmentShader;   // G-buffer shader of the water, with the pieces' vertex one @SERIALIZABLE @EDITOR_PROPERTY
    float groundDetail = 1.0f;   // Strength of the painted details of the ground @SERIALIZABLE @EDITOR_PROPERTY
    float groundFlowers = 1.0f;  // Share of the flowers in the grass @SERIALIZABLE @EDITOR_PROPERTY
    AssetRef<ImageAsset> groundTexture; // Painted tiles of the ground side by side - grass, dirt, rock, cobbles - each with its smaller levels below it @SERIALIZABLE @EDITOR_PROPERTY
    float groundTile = 520.0f;   // World units a tile of the grass covers; the others are scaled to it @SERIALIZABLE @EDITOR_PROPERTY
    Color4 grassTint = Color4(255, 255, 255, 255); // Multiplies the grass: the season and the light of the level @SERIALIZABLE @EDITOR_PROPERTY
    float horizonFogStart = 14000.0f; // From here the far land sinks fully into the haze of the horizon ... @SERIALIZABLE @EDITOR_PROPERTY
    float horizonFogEnd = 26000.0f;   // ... and is gone in it here @SERIALIZABLE @EDITOR_PROPERTY
    float cloudShadows = 0.22f;  // Darkening of the sun light by the shadows of the clouds running over the field @SERIALIZABLE @EDITOR_PROPERTY
    float cloudSize = 2400.0f;   // World units @SERIALIZABLE @EDITOR_PROPERTY
    Vec2F cloudSpeed = Vec2F(70.0f, 24.0f); // World units a second @SERIALIZABLE @EDITOR_PROPERTY
    float specular = 0.14f;      // Soft shine of the sun on everything but the grass @SERIALIZABLE @EDITOR_PROPERTY
    float shoreFoam = 0.8f;      // Foam along the banks of the water @SERIALIZABLE @EDITOR_PROPERTY
    float scorchDarkness = 0.8f; // How black the scorches of the explosions are on the ground @SERIALIZABLE @EDITOR_PROPERTY

public:
    SoftLightingPass();

    // Copies settings only, the clone makes its own material
    SoftLightingPass(const SoftLightingPass& other);

    // Takes its pieces' material back from the castle
    ~SoftLightingPass();

    void Execute(RenderPassContext& context) override;

    SERIALIZABLE(SoftLightingPass);
    CLONEABLE_REF(SoftLightingPass);

protected:
    Ref<Material> mOwnMaterial;
    Ref<Mesh>     mOwnQuad;
    Vec2I         mQuadSize;
    bool          mQuadFlipped = false;
    bool          mMaterialFailed = false;
    bool          mPatched = false;
    float         mStateLogTime = 0.0f;
    TextureRef    mBlank; // Bound in place of the shadow map when there is none
    Ref<Material> mPieceMaterial;
    Ref<Material> mTerrainMaterial;
    Ref<Material> mWaterMaterial;
    bool          mPieceFailed = false;
    Ref<ShaderParamFloatVector> mGroundParam;
    bool          mGroundTextureBound = false;
    Ref<ShaderParamFloatVector> mLookParam;

    Ref<ShaderParamFloatVector> mSunParam;
    Ref<ShaderParamFloatVector> mAmbientParam;
    Ref<ShaderParamFloatVector> mShadowMatrixParam;
    Ref<ShaderParamFloatVector> mShadowParam;
    Ref<ShaderParamFloatVector> mViewParam;
    Ref<ShaderParamFloatVector> mAimParam;
    Ref<ShaderParamFloatVector> mMiscParam;
    Ref<ShaderParamFloatVector> mGlowParam;
    Ref<ShaderParamFloatVector> mExtraParam;
    Ref<ShaderParamFloatVector> mScorchParam;

protected:
    void ExecuteOwn(RenderPassContext& context);
    void EnsurePieceMaterial();
    Ref<Material> MakeSurfaceMaterial(const Ref<Shader>& vertex, const AssetRef<BinaryAsset>& fragmentShader,
                                      const String& param, int vectors, Ref<ShaderParamFloatVector>* made,
                                      const String& sampler = String());
    bool EnsureOwnResources();
    bool PatchEngineMaterial();
    void AddParams(const Ref<Material>& material);
    void UpdateQuad(const Vec2I& size);
    void UpdateParams(RenderPassContext& context, const Ref<Material>& material, bool bindShadows);
    void LogState(const Ref<Material>& material);
};
// --- META ---

CLASS_BASES_META(SoftLightingPass)
{
    BASE_CLASS(DeferredLightingPass);
}
END_META;
CLASS_FIELDS_META(SoftLightingPass)
{
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(Color4(214, 230, 255, 255)).NAME(skyColor);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(Color4(168, 150, 120, 255)).NAME(groundColor);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.6f).NAME(ambient);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.2f).NAME(sunWrap);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.8f).NAME(shadowStrength);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(2.4f).NAME(shadowSoftness);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(4.0f).NAME(shadowBias);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(2.5f).NAME(normalOffset);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.22f).NAME(rimStrength);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(Color4(200, 228, 246, 255)).NAME(fogColor);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(5000.0f).NAME(fogStart);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(24000.0f).NAME(fogEnd);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.75f).NAME(fogMax);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.1f).NAME(groundNoise);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(380.0f).NAME(groundNoiseScale);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(Color4(255, 96, 40, 255)).NAME(aimColor);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.9f).NAME(aimOpacity);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(1.6f).NAME(aimSpin);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(1.2f).NAME(aimPulse);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(Color4(42, 108, 150, 255)).NAME(waterColor);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(160.0f).NAME(waveSize);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(70.0f).NAME(occlusionRadius);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.55f).NAME(occlusionStrength);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(false).NAME(ownMaterial);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(false).NAME(flipY);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(false).NAME(shadowFlipY);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0).NAME(debugView);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().NAME(vertexShader);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().NAME(fragmentShader);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().NAME(pieceVertexShader);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().NAME(pieceFragmentShader);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().NAME(terrainFragmentShader);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().NAME(waterFragmentShader);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(1.0f).NAME(groundDetail);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(1.0f).NAME(groundFlowers);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().NAME(groundTexture);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(520.0f).NAME(groundTile);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(Color4(255, 255, 255, 255)).NAME(grassTint);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(14000.0f).NAME(horizonFogStart);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(26000.0f).NAME(horizonFogEnd);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.22f).NAME(cloudShadows);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(2400.0f).NAME(cloudSize);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(Vec2F(70.0f, 24.0f)).NAME(cloudSpeed);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.14f).NAME(specular);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.8f).NAME(shoreFoam);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.8f).NAME(scorchDarkness);
    FIELD().PROTECTED().NAME(mOwnMaterial);
    FIELD().PROTECTED().NAME(mOwnQuad);
    FIELD().PROTECTED().NAME(mQuadSize);
    FIELD().PROTECTED().DEFAULT_VALUE(false).NAME(mQuadFlipped);
    FIELD().PROTECTED().DEFAULT_VALUE(false).NAME(mMaterialFailed);
    FIELD().PROTECTED().DEFAULT_VALUE(false).NAME(mPatched);
    FIELD().PROTECTED().DEFAULT_VALUE(0.0f).NAME(mStateLogTime);
    FIELD().PROTECTED().NAME(mBlank);
    FIELD().PROTECTED().NAME(mPieceMaterial);
    FIELD().PROTECTED().NAME(mTerrainMaterial);
    FIELD().PROTECTED().NAME(mWaterMaterial);
    FIELD().PROTECTED().DEFAULT_VALUE(false).NAME(mPieceFailed);
    FIELD().PROTECTED().NAME(mGroundParam);
    FIELD().PROTECTED().DEFAULT_VALUE(false).NAME(mGroundTextureBound);
    FIELD().PROTECTED().NAME(mLookParam);
    FIELD().PROTECTED().NAME(mSunParam);
    FIELD().PROTECTED().NAME(mAmbientParam);
    FIELD().PROTECTED().NAME(mShadowMatrixParam);
    FIELD().PROTECTED().NAME(mShadowParam);
    FIELD().PROTECTED().NAME(mViewParam);
    FIELD().PROTECTED().NAME(mAimParam);
    FIELD().PROTECTED().NAME(mMiscParam);
    FIELD().PROTECTED().NAME(mGlowParam);
    FIELD().PROTECTED().NAME(mExtraParam);
    FIELD().PROTECTED().NAME(mScorchParam);
}
END_META;
CLASS_METHODS_META(SoftLightingPass)
{

    FUNCTION().PUBLIC().CONSTRUCTOR();
    FUNCTION().PUBLIC().CONSTRUCTOR(const SoftLightingPass&);
    FUNCTION().PUBLIC().SIGNATURE(void, Execute, RenderPassContext&);
    FUNCTION().PROTECTED().SIGNATURE(void, ExecuteOwn, RenderPassContext&);
    FUNCTION().PROTECTED().SIGNATURE(void, EnsurePieceMaterial);
    FUNCTION().PROTECTED().SIGNATURE(Ref<Material>, MakeSurfaceMaterial, const Ref<Shader>&, const AssetRef<BinaryAsset>&, const String&, int, Ref<ShaderParamFloatVector>*, const String&);
    FUNCTION().PROTECTED().SIGNATURE(bool, EnsureOwnResources);
    FUNCTION().PROTECTED().SIGNATURE(bool, PatchEngineMaterial);
    FUNCTION().PROTECTED().SIGNATURE(void, AddParams, const Ref<Material>&);
    FUNCTION().PROTECTED().SIGNATURE(void, UpdateQuad, const Vec2I&);
    FUNCTION().PROTECTED().SIGNATURE(void, UpdateParams, RenderPassContext&, const Ref<Material>&, bool);
    FUNCTION().PROTECTED().SIGNATURE(void, LogState, const Ref<Material>&);
}
END_META;
// --- END META ---
