#pragma once

#include "o2/Assets/Types/BinaryAsset.h"
#include "o2/Assets/Types/ImageAsset.h"
#include "o2/Render/Meshes/Mesh.h"
#include "o2/Render/Pipeline/RenderPass.h"
#include "o2/Render/Resources/Material.h"
#include "Render/GroundCache.h"

using namespace o2;

// ---------------------------------------------------------------------------------------------------------------------
// The scene of the castle drawn forward in one go: every surface is lit by its own shader (Shaders/ForwardLight.fsh -
// the sun and its shadow map, the light of the sky and the ground, the fires, the scorches, the clouds, the fog, the aim
// mark) and graded like a film; the dome of the sky is drawn where nothing stands. The frame is the screen itself, or
// a smaller target when the quality asks for fewer pixels, laid over the screen by FrameScalePass at the end
// ---------------------------------------------------------------------------------------------------------------------
class ForwardScenePass: public RenderPass
{
public:
    Color4 fillColor = Color4(120, 190, 240, 255);   // Fill under everything @SERIALIZABLE @EDITOR_PROPERTY

    Color4 skyColor = Color4(214, 230, 255, 255);    // Light of the sky on faces looking up @SERIALIZABLE @EDITOR_PROPERTY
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
    float  horizonFogStart = 6500.0f;  // From here the far land sinks fully into the haze of the horizon ... @SERIALIZABLE @EDITOR_PROPERTY
    float  horizonFogEnd = 13500.0f;   // ... and is gone in it here @SERIALIZABLE @EDITOR_PROPERTY
    float  groundNoise = 0.1f;      // Lighter and darker patches on the grass @SERIALIZABLE @EDITOR_PROPERTY
    float  groundNoiseScale = 380.0f; // Size of the patches, world units @SERIALIZABLE @EDITOR_PROPERTY
    float  cloudShadows = 0.22f;    // Darkening of the sun light by the shadows of the clouds running over the field @SERIALIZABLE @EDITOR_PROPERTY
    float  cloudSize = 2400.0f;     // World units @SERIALIZABLE @EDITOR_PROPERTY
    Vec2F  cloudSpeed = Vec2F(70.0f, 24.0f); // World units a second @SERIALIZABLE @EDITOR_PROPERTY
    float  specular = 0.14f;        // Soft shine of the sun on everything but the grass @SERIALIZABLE @EDITOR_PROPERTY
    float  scorchDarkness = 0.8f;   // How black the scorches of the explosions are on the ground @SERIALIZABLE @EDITOR_PROPERTY
    Color4 aimColor = Color4(255, 255, 255, 255); // The color of the dashed line of the flight @SERIALIZABLE @EDITOR_PROPERTY
    float  aimOpacity = 1.0f;       // Of the ring of the mark @SERIALIZABLE @EDITOR_PROPERTY
    float  aimFill = 0.2f;          // Opacity of the inside of the mark @SERIALIZABLE @EDITOR_PROPERTY
    Color4 waterColor = Color4(42, 108, 150, 255); // Deep water; the shallow and the sky's reflection mix in @SERIALIZABLE @EDITOR_PROPERTY
    float  waveSize = 160.0f;       // Size of the ripples, world units @SERIALIZABLE @EDITOR_PROPERTY
    float  shoreFoam = 0.8f;        // Foam along the banks of the water @SERIALIZABLE @EDITOR_PROPERTY
    bool   shadowFlipY = false;     // Reads the shadow map upside down @SERIALIZABLE @EDITOR_PROPERTY

    float  groundDetail = 1.0f;     // Strength of the painted details of the ground @SERIALIZABLE @EDITOR_PROPERTY
    float  groundFlowers = 1.0f;    // Share of the flowers in the grass @SERIALIZABLE @EDITOR_PROPERTY
    AssetRef<ImageAsset> groundTexture; // Painted tiles of the ground side by side - grass, dirt, rock, cobbles - each with its smaller levels below it @SERIALIZABLE @EDITOR_PROPERTY
    float  groundTile = 520.0f;     // World units a tile of the grass covers; the others are scaled to it @SERIALIZABLE @EDITOR_PROPERTY
    bool   groundCache = true;      // Bakes the colors of the ground around the view and only lights them (phones) @SERIALIZABLE @EDITOR_PROPERTY
    float  groundCacheShift = -0.8f; // Shift of the baked square read by the size of a pixel: below zero sharper (phones) @SERIALIZABLE @EDITOR_PROPERTY
    float  groundCacheAcross = 0.3f; // Share of a pixel's short side in that size: 0 - by its long side, softer and steady; 1 - by the short one, crisp and shimmering @SERIALIZABLE @EDITOR_PROPERTY
    float  groundSand = 170.0f;     // Width of the strip of sand along the water, world units @SERIALIZABLE @EDITOR_PROPERTY
    Color4 grassTint = Color4(255, 255, 255, 255); // Multiplies the grass: the season and the light of the level @SERIALIZABLE @EDITOR_PROPERTY
    AssetRef<ImageAsset> propsTexture; // Grey tiles of the props' grain - bark, leaves, rock, planks, roof tiles... - each with its smaller levels below it @SERIALIZABLE @EDITOR_PROPERTY

    AssetRef<ImageAsset> skyTexture;   // Panorama of the sky, the horizon at its bottom @SERIALIZABLE @EDITOR_PROPERTY
    AssetRef<ImageAsset> hillsTexture; // Panorama of the distant hills, transparent above them @SERIALIZABLE @EDITOR_PROPERTY
    float  skyHeight = 62.0f;       // Degrees over the horizon the sky panorama reaches @SERIALIZABLE @EDITOR_PROPERTY
    float  skyWraps = 3.0f;         // Times the sky panorama goes around the horizon @SERIALIZABLE @EDITOR_PROPERTY
    float  hillsWraps = 4.0f;       // ... the hills one @SERIALIZABLE @EDITOR_PROPERTY
    float  hillsRise = 9.0f;        // Degrees the tops of the hills rise to @SERIALIZABLE @EDITOR_PROPERTY
    float  hillsSink = 2.5f;        // Degrees their feet sink below the horizon @SERIALIZABLE @EDITOR_PROPERTY
    float  hillsHaze = 0.3f;        // Share of the haze over the near hills @SERIALIZABLE @EDITOR_PROPERTY
    float  sunGlow = 1.0f;          // @SERIALIZABLE @EDITOR_PROPERTY
    Color4 zenith = Color4(70, 140, 230, 255); // The sky above the panorama @SERIALIZABLE @EDITOR_PROPERTY
    Color4 skyTint = Color4(255, 255, 255, 255); // Multiplies the painted sky and, half as much, the hills: the light of the hour @SERIALIZABLE @EDITOR_PROPERTY
    float  overcast = 0.0f;         // Share of the sky the grey cloud deck covers @SERIALIZABLE @EDITOR_PROPERTY
    Color4 overcastColor = Color4(196, 202, 210, 255); // @SERIALIZABLE @EDITOR_PROPERTY
    float  skyRadius = 40000.0f;    // Distance from the camera the dome of the sky is drawn at, inside the far clip @SERIALIZABLE @EDITOR_PROPERTY

    float  saturation = 1.12f;      // @SERIALIZABLE @EDITOR_PROPERTY
    float  contrast = 1.06f;        // @SERIALIZABLE @EDITOR_PROPERTY
    float  brightness = 0.0f;       // @SERIALIZABLE @EDITOR_PROPERTY
    Color4 shadowTint = Color4(236, 242, 255, 255);    // Shades of the dark colors @SERIALIZABLE @EDITOR_PROPERTY
    Color4 highlightTint = Color4(255, 250, 238, 255); // Shades of the light ones @SERIALIZABLE @EDITOR_PROPERTY
    float  exposure = 1.0f;         // @SERIALIZABLE @EDITOR_PROPERTY
    float  filmic = 0.6f;           // The film's curve of the tones: a deep toe, a soft shoulder; 0 keeps them as they are @SERIALIZABLE @EDITOR_PROPERTY
    float  vibrance = 0.0f;         // The dull colors gain this much more saturation than the vivid ones @SERIALIZABLE @EDITOR_PROPERTY
    float  vignette = 0.0f;         // How much the corners of the frame darken @SERIALIZABLE @EDITOR_PROPERTY
    float  lift = 0.03f;            // How much the blacks are lifted to the color below @SERIALIZABLE @EDITOR_PROPERTY
    Color4 liftColor = Color4(46, 42, 52, 255); // @SERIALIZABLE @EDITOR_PROPERTY
    Color4 midTint = Color4(255, 255, 255, 255); // Tint of the middle tones ... @SERIALIZABLE @EDITOR_PROPERTY
    float  midTintStrength = 0.0f;  // ... and its share @SERIALIZABLE @EDITOR_PROPERTY
    bool   flipFrame = true;        // Lays a smaller frame over the screen upside down @SERIALIZABLE @EDITOR_PROPERTY

    float  glassBend = 0.0015f;     // How far the ripples of the glass bend the view behind it, in parts of the frame @SERIALIZABLE @EDITOR_PROPERTY
    float  glassRipple = 22.0f;     // Size of the ripples in the world @SERIALIZABLE @EDITOR_PROPERTY
    float  glassTint = 0.35f;       // How much the glass tints the view with its own color @SERIALIZABLE @EDITOR_PROPERTY
    float  glassMirror = 0.9f;      // How much it mirrors the sky at a grazing angle @SERIALIZABLE @EDITOR_PROPERTY
    float  glassGlint = 3.0f;       // Strength of the sun's glint in it @SERIALIZABLE @EDITOR_PROPERTY
    float  glassCopyScale = 0.5f;   // Size of the copy of the frame the glass bends, of the frame's @SERIALIZABLE @EDITOR_PROPERTY

    AssetRef<BinaryAsset> surfaceVertexShader;   // The surfaces whose vertices are in the world @SERIALIZABLE @EDITOR_PROPERTY
    AssetRef<BinaryAsset> surfaceFragmentShader; // The plain surfaces: scenery, houses, weapons, flags @SERIALIZABLE @EDITOR_PROPERTY
    AssetRef<BinaryAsset> pieceVertexShader;     // The castle pieces placed by the vertex data @SERIALIZABLE @EDITOR_PROPERTY
    AssetRef<BinaryAsset> pieceFragmentShader;   // The castle pieces: char and glowing coal of the burning wood @SERIALIZABLE @EDITOR_PROPERTY
    AssetRef<BinaryAsset> splinterFragmentShader; // The splinters of broken wood cut out by their texture @SERIALIZABLE @EDITOR_PROPERTY
    AssetRef<BinaryAsset> terrainFragmentShader; // The ground with its painted details @SERIALIZABLE @EDITOR_PROPERTY
    AssetRef<BinaryAsset> waterFragmentShader;   // The water @SERIALIZABLE @EDITOR_PROPERTY
    AssetRef<BinaryAsset> propsFragmentShader;   // The props painted with the tiles of the props atlas @SERIALIZABLE @EDITOR_PROPERTY
    AssetRef<BinaryAsset> skyVertexShader;       // The dome of the sky @SERIALIZABLE @EDITOR_PROPERTY
    AssetRef<BinaryAsset> skyFragmentShader;     // @SERIALIZABLE @EDITOR_PROPERTY
    AssetRef<BinaryAsset> glassVertexShader;     // Only the glass of the castle pieces, placed by the vertex data @SERIALIZABLE @EDITOR_PROPERTY
    AssetRef<BinaryAsset> glassFragmentShader;   // The see-through glass over the copy of the frame @SERIALIZABLE @EDITOR_PROPERTY

public:
    // Default constructor
    ForwardScenePass();

    // Copy-constructor
    ForwardScenePass(const ForwardScenePass& other);

    // Destructor: gives the castle's materials back
    ~ForwardScenePass() override;

    // Draws the scene into the frame
    void Execute(RenderPassContext& context) override;

    // Lays the frame over the screen when it was drawn smaller; nothing when it was drawn on the screen
    void PresentFrame(RenderPassContext& context);

    // Returns the grading of the frame, the values of u_grade[5]
    const Vector<float>& GetGrade() const;

    // Bakes the ground cache that many times faster: behind a loading screen nobody sees the frames it costs
    void SetGroundCacheHurry(int times);

    // Whether the ground is drawn as it will stay: the cache holds the ground of the level, or it is not used
    bool IsGroundSettled() const;

    SERIALIZABLE(ForwardScenePass);
    CLONEABLE_REF(ForwardScenePass);

private:
    // A lit material and the parameters every lit one gets each frame
    struct LitMaterial
    {
        Ref<Material>                       material;
        Vector<Ref<ShaderParamFloatVector>> params;
    };

    LitMaterial mPiece;      // The castle pieces placed by the vertex data
    LitMaterial mPiecePlain; // The castle pieces in the world: debris, bending steel
    LitMaterial mSplinter;   // The splinter cards, placed by the palette as the pieces are
    LitMaterial mPieceProps; // The pieces drawn with models of the props, placed by the palette
    LitMaterial mTerrain;    // The ground
    LitMaterial mWater;      // The water
    LitMaterial mProps;      // The scenery and the landscape kit
    LitMaterial mPropsSolid; // ... of the tiles without holes, nothing cut out
    LitMaterial mSurface;    // Everything else, the override of the scene's drawing
    LitMaterial mGlass;      // The see-through glass of the castle pieces
    LitMaterial mGroundBake; // The colors of the ground alone, from above: baked into the cache (Android)
    LitMaterial mGroundCached; // The ground lit with its colors read from the cache (Android)

    Ref<ShaderParamFloatVector> mGroundParam;    // u_ground of the ground
    Ref<ShaderParamFloatVector> mGroundBakeParam; // ... and of the bake
    Ref<ShaderParamFloatVector> mCacheParam;     // u_cache of the cached ground
    Ref<ShaderParamFloatVector> mPropsParam;     // u_props of the props
    Ref<ShaderParamFloatVector> mPropsSolidParam; // ... and of the solid ones
    Ref<ShaderParamFloatVector> mPiecePropsParam; // ... and of the pieces drawn with models of the props
    Ref<ShaderParamFloatVector> mGlassParam;     // u_glass of the glass
    TextureRef                  mBlank;          // Bound as the shadow map when there are no shadows
    TextureRef                  mNoise;          // Random values for the noise of the GL shaders, a different one in each channel
    TextureRef                  mGradeTable;      // The tone of the grading by the color for the GL shaders (gradeByTable)
    Ref<Material>               mGradeTableMaker; // Draws it
    Ref<ShaderParamFloatVector> mGradeTableParam; // u_grade of the maker
    Ref<Mesh>                   mGradeTableQuad;  // The quad it is drawn with
    Vector<float>               mGradeTableOf;    // The grading it holds

    GroundCache   mGroundCache;       // The colors of the ground baked around the view
    Vector<float> mGroundValues;      // u_ground of this frame
    Vector<float> mGroundCacheOf;     // The u_ground the cache holds the ground of
    int           mGroundCacheVersion = -1; // ... and the version of the level's ground
    bool          mCacheBound = false; // The squares are given to the cached ground
    bool          mCacheWanted = false; // The ground is drawn from the cache when it is ready
    int           mCacheHurry = 1;      // Times the texels a frame bakes
    Vector<float> mCacheValues;       // u_cache of this frame

    Ref<Material>               mSky;          // The dome of the sky
    Ref<ShaderParamFloatVector> mSkyParam;     // u_sky
    Ref<ShaderParamFloatVector> mSkyGradeParam; // u_grade of the sky
    Ref<RenderGeometry>         mDome;         // Directions of the dome, kept on the GPU

    bool mFailed = false;       // The materials are not made: the shaders are not there
    bool mGroundBound = false;  // The ground atlas is given to the ground material
    TextureRef mFieldsBound;    // The fields of the ground given to it
    TextureRef mPaintBound;     // The painted ground of the site given to it
    bool mSkyBound = false;     // The panoramas are given to the sky

    TextureRef mFrame;          // The smaller frame, when the quality asks for one
    bool       mFrameOpen = false; // The smaller frame is drawn into now
    Ref<Mesh>  mFrameQuad;      // The quad laying it over the screen
    bool       mGlassFrame = false; // The frame is drawn for the glass: its depth is kept for the glass after the copy
    TextureRef mCopy;           // The copy of the frame the glass bends
    Ref<Mesh>  mCopyQuad;       // The quad copying the frame into it

    Vector<String> mParamNames;   // Names of the lighting parameters, in the order of mValues
    Vector<int>    mParamSizes;   // Their float4 counts
    Vector<Vector<float>> mValues; // Their values of this frame
    Vector<float>  mGrade;        // u_grade of this frame

private:
    // Makes the materials once
    bool EnsureMaterials();

    // Makes a lit material of the shaders with the lighting parameters, the shadow map sampler, the extra samplers and
    // an extra parameter of the vectors' count; the fragment shader compiled with the defines
    LitMaterial MakeLit(const Ref<Shader>& vertex, const AssetRef<BinaryAsset>& fragmentShader,
                        const Vector<String>& samplers, const String& extraParam, int extraVectors,
                        Ref<ShaderParamFloatVector>* extra, const Vector<String>& defines = {});

    // Fills mValues and mGrade for this frame
    void UpdateValues(RenderPassContext& context);

    // Draws the table of the grading's tone again when the grading changed: the exposure and the vignette are not in it
    void UpdateGradeTable();

    // Gives this frame's lighting to a lit material
    void Apply(const LitMaterial& lit, const TextureRef& shadowMap);

    // Updates the parameters of the castle's own materials: the ground and the burning pieces
    void UpdateCastleParams();

    // Bakes the ground's colors around the view and gives the ground the cached material once they are all there
    void UpdateGroundCache(RenderPassContext& context, const TextureRef& shadowMap);

    // Makes the dome of the sky
    void BuildDome();

    // Draws the dome where nothing stands
    void DrawSky(RenderPassContext& context);

    // Copies the frame drawn so far and draws the castle's glass over it, bending the copy
    void DrawGlass(RenderPassContext& context);

    // Opens the frame of the size the quality asks for, or of the screen's for the glass
    void OpenFrame();
    Vec2I DrawnSize(bool& scaled) const;
};

// Lays the frame the scene pass drew smaller over the screen; nothing when it was drawn on the screen
class FrameScalePass: public RenderPass
{
public:
    // Lays the frame over the screen
    void Execute(RenderPassContext& context) override;

    SERIALIZABLE(FrameScalePass);
    CLONEABLE_REF(FrameScalePass);
};
// --- META ---

CLASS_BASES_META(ForwardScenePass)
{
    BASE_CLASS(RenderPass);
}
END_META;
CLASS_FIELDS_META(ForwardScenePass)
{
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(Color4(120, 190, 240, 255)).NAME(fillColor);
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
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(6500.0f).NAME(horizonFogStart);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(13500.0f).NAME(horizonFogEnd);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.1f).NAME(groundNoise);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(380.0f).NAME(groundNoiseScale);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.22f).NAME(cloudShadows);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(2400.0f).NAME(cloudSize);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(Vec2F(70.0f, 24.0f)).NAME(cloudSpeed);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.14f).NAME(specular);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.8f).NAME(scorchDarkness);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(Color4(255, 255, 255, 255)).NAME(aimColor);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(1.0f).NAME(aimOpacity);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.2f).NAME(aimFill);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(Color4(42, 108, 150, 255)).NAME(waterColor);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(160.0f).NAME(waveSize);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.8f).NAME(shoreFoam);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(false).NAME(shadowFlipY);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(1.0f).NAME(groundDetail);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(1.0f).NAME(groundFlowers);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().NAME(groundTexture);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(520.0f).NAME(groundTile);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(true).NAME(groundCache);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(-0.8f).NAME(groundCacheShift);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.3f).NAME(groundCacheAcross);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(170.0f).NAME(groundSand);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(Color4(255, 255, 255, 255)).NAME(grassTint);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().NAME(propsTexture);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().NAME(skyTexture);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().NAME(hillsTexture);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(62.0f).NAME(skyHeight);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(3.0f).NAME(skyWraps);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(4.0f).NAME(hillsWraps);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(9.0f).NAME(hillsRise);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(2.5f).NAME(hillsSink);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.3f).NAME(hillsHaze);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(1.0f).NAME(sunGlow);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(Color4(70, 140, 230, 255)).NAME(zenith);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(Color4(255, 255, 255, 255)).NAME(skyTint);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.0f).NAME(overcast);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(Color4(196, 202, 210, 255)).NAME(overcastColor);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(40000.0f).NAME(skyRadius);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(1.12f).NAME(saturation);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(1.06f).NAME(contrast);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.0f).NAME(brightness);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(Color4(236, 242, 255, 255)).NAME(shadowTint);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(Color4(255, 250, 238, 255)).NAME(highlightTint);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(1.0f).NAME(exposure);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.6f).NAME(filmic);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.0f).NAME(vibrance);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.0f).NAME(vignette);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.03f).NAME(lift);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(Color4(46, 42, 52, 255)).NAME(liftColor);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(Color4(255, 255, 255, 255)).NAME(midTint);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.0f).NAME(midTintStrength);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(true).NAME(flipFrame);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.0015f).NAME(glassBend);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(22.0f).NAME(glassRipple);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.35f).NAME(glassTint);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.9f).NAME(glassMirror);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(3.0f).NAME(glassGlint);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.5f).NAME(glassCopyScale);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().NAME(surfaceVertexShader);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().NAME(surfaceFragmentShader);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().NAME(pieceVertexShader);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().NAME(pieceFragmentShader);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().NAME(splinterFragmentShader);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().NAME(terrainFragmentShader);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().NAME(waterFragmentShader);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().NAME(propsFragmentShader);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().NAME(skyVertexShader);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().NAME(skyFragmentShader);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().NAME(glassVertexShader);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().NAME(glassFragmentShader);
    FIELD().PRIVATE().NAME(mPiece);
    FIELD().PRIVATE().NAME(mPiecePlain);
    FIELD().PRIVATE().NAME(mSplinter);
    FIELD().PRIVATE().NAME(mPieceProps);
    FIELD().PRIVATE().NAME(mTerrain);
    FIELD().PRIVATE().NAME(mWater);
    FIELD().PRIVATE().NAME(mProps);
    FIELD().PRIVATE().NAME(mPropsSolid);
    FIELD().PRIVATE().NAME(mSurface);
    FIELD().PRIVATE().NAME(mGlass);
    FIELD().PRIVATE().NAME(mGroundBake);
    FIELD().PRIVATE().NAME(mGroundCached);
    FIELD().PRIVATE().NAME(mGroundParam);
    FIELD().PRIVATE().NAME(mGroundBakeParam);
    FIELD().PRIVATE().NAME(mCacheParam);
    FIELD().PRIVATE().NAME(mPropsParam);
    FIELD().PRIVATE().NAME(mPropsSolidParam);
    FIELD().PRIVATE().NAME(mPiecePropsParam);
    FIELD().PRIVATE().NAME(mGlassParam);
    FIELD().PRIVATE().NAME(mBlank);
    FIELD().PRIVATE().NAME(mNoise);
    FIELD().PRIVATE().NAME(mGradeTable);
    FIELD().PRIVATE().NAME(mGradeTableMaker);
    FIELD().PRIVATE().NAME(mGradeTableParam);
    FIELD().PRIVATE().NAME(mGradeTableQuad);
    FIELD().PRIVATE().NAME(mGradeTableOf);
    FIELD().PRIVATE().NAME(mGroundCache);
    FIELD().PRIVATE().NAME(mGroundValues);
    FIELD().PRIVATE().NAME(mGroundCacheOf);
    FIELD().PRIVATE().DEFAULT_VALUE(-1).NAME(mGroundCacheVersion);
    FIELD().PRIVATE().DEFAULT_VALUE(false).NAME(mCacheBound);
    FIELD().PRIVATE().DEFAULT_VALUE(false).NAME(mCacheWanted);
    FIELD().PRIVATE().DEFAULT_VALUE(1).NAME(mCacheHurry);
    FIELD().PRIVATE().NAME(mCacheValues);
    FIELD().PRIVATE().NAME(mSky);
    FIELD().PRIVATE().NAME(mSkyParam);
    FIELD().PRIVATE().NAME(mSkyGradeParam);
    FIELD().PRIVATE().NAME(mDome);
    FIELD().PRIVATE().DEFAULT_VALUE(false).NAME(mFailed);
    FIELD().PRIVATE().DEFAULT_VALUE(false).NAME(mGroundBound);
    FIELD().PRIVATE().NAME(mFieldsBound);
    FIELD().PRIVATE().NAME(mPaintBound);
    FIELD().PRIVATE().DEFAULT_VALUE(false).NAME(mSkyBound);
    FIELD().PRIVATE().NAME(mFrame);
    FIELD().PRIVATE().DEFAULT_VALUE(false).NAME(mFrameOpen);
    FIELD().PRIVATE().NAME(mFrameQuad);
    FIELD().PRIVATE().DEFAULT_VALUE(false).NAME(mGlassFrame);
    FIELD().PRIVATE().NAME(mCopy);
    FIELD().PRIVATE().NAME(mCopyQuad);
    FIELD().PRIVATE().NAME(mParamNames);
    FIELD().PRIVATE().NAME(mParamSizes);
    FIELD().PRIVATE().NAME(mValues);
    FIELD().PRIVATE().NAME(mGrade);
}
END_META;
CLASS_METHODS_META(ForwardScenePass)
{

    FUNCTION().PUBLIC().CONSTRUCTOR();
    FUNCTION().PUBLIC().CONSTRUCTOR(const ForwardScenePass&);
    FUNCTION().PUBLIC().SIGNATURE(void, Execute, RenderPassContext&);
    FUNCTION().PUBLIC().SIGNATURE(void, PresentFrame, RenderPassContext&);
    FUNCTION().PUBLIC().SIGNATURE(const Vector<float>&, GetGrade);
    FUNCTION().PUBLIC().SIGNATURE(void, SetGroundCacheHurry, int);
    FUNCTION().PUBLIC().SIGNATURE(bool, IsGroundSettled);
    FUNCTION().PRIVATE().SIGNATURE(bool, EnsureMaterials);
    FUNCTION().PRIVATE().SIGNATURE(LitMaterial, MakeLit, const Ref<Shader>&, const AssetRef<BinaryAsset>&, const Vector<String>&, const String&, int, Ref<ShaderParamFloatVector>*, const Vector<String>&);
    FUNCTION().PRIVATE().SIGNATURE(void, UpdateValues, RenderPassContext&);
    FUNCTION().PRIVATE().SIGNATURE(void, UpdateGradeTable);
    FUNCTION().PRIVATE().SIGNATURE(void, Apply, const LitMaterial&, const TextureRef&);
    FUNCTION().PRIVATE().SIGNATURE(void, UpdateCastleParams);
    FUNCTION().PRIVATE().SIGNATURE(void, UpdateGroundCache, RenderPassContext&, const TextureRef&);
    FUNCTION().PRIVATE().SIGNATURE(void, BuildDome);
    FUNCTION().PRIVATE().SIGNATURE(void, DrawSky, RenderPassContext&);
    FUNCTION().PRIVATE().SIGNATURE(void, DrawGlass, RenderPassContext&);
    FUNCTION().PRIVATE().SIGNATURE(void, OpenFrame);
    FUNCTION().PRIVATE().SIGNATURE(Vec2I, DrawnSize, bool&);
}
END_META;

CLASS_BASES_META(FrameScalePass)
{
    BASE_CLASS(RenderPass);
}
END_META;
CLASS_FIELDS_META(FrameScalePass)
{
}
END_META;
CLASS_METHODS_META(FrameScalePass)
{

    FUNCTION().PUBLIC().SIGNATURE(void, Execute, RenderPassContext&);
}
END_META;
// --- END META ---
