#pragma once

#include "o2/Utils/Math/AABB.h"

#include "o2/Assets/Types/BinaryAsset.h"
#include "o2/Assets/Types/ImageAsset.h"
#include "o2/Render/Resources/Material.h"
#include "o2/Render/Resources/Shader.h"
#include "o2/Utils/Math/Color.h"
#include "o2/Utils/Math/Rect.h"
#include "o2/Utils/Math/Vector3.h"
#include "o2/Utils/Function/Function.h"
#include "o2/Utils/Types/Containers/Vector.h"

using namespace o2;

// What the game tells the 3D camera's render passes: shadow focus, aim mark, lights, materials
namespace SceneLighting
{
    const int castlePart = 0;
    const int batteryPart = 1;

    // The mark of the aimed point, drawn by the lighting shader over the lit scene
    struct AimMark
    {
        bool   visible = false;
        Vec3F  point;                               // The aimed point
        Vec3F  direction = Vec3F(0.0f, 1.0f, 0.0f); // Where the shot comes down along, unit vector
        float  radius = 80.0f;
        float  depth = 140.0f;                      // How far along the direction the mark soaks into the scene
    };

    // Sets one of the boxes the shadow map is fitted around
    void SetFocusPart(int part, const Vec3F& min, const Vec3F& max);

    // Returns the box around all the parts; false when no part was set
    bool GetFocus(Vec3F& min, Vec3F& max);

    // Tells that something casting shadows has moved
    void MarkShadowsDirty();

    // Returns true when something has moved since the last call
    bool TakeShadowsDirty();

    // Set by the shadow pass while it draws the casters, so drawables may leave out what casts nothing
    void SetDrawingShadows(bool drawing);

    bool IsDrawingShadows();

    // Which casters the shadow pass draws: all, the static ones into their own map, or the rest over its copy
    enum class ShadowLayer { All, Still, Moving };

    void SetShadowLayer(ShadowLayer layer);

    ShadowLayer GetShadowLayer();

    // Tells that a caster staying put has changed: their map is drawn again
    void MarkStillShadowsDirty();

    // Returns true when a caster staying put has changed since the last call
    bool TakeStillShadowsDirty();

    void SetAimMark(const AimMark& mark);

    const AimMark& GetAimMark();

    // A light of a moment or of a fire lighting what is around it; the shader fades a timed one by itself
    struct Glow
    {
        Vec3F  position;
        float  radius = 300.0f;
        Color4 color = Color4(255, 180, 90, 255);
        float  intensity = 1.0f;
        float  start = -1.0f;    // Application time it flared up at; below zero for a steady flickering one
        float  duration = 0.5f;
    };

    const int maxGlows = 4;

    // Flares a light up for a moment (explosion, shot); a big one sends a shockwave too unless wave is false
    void AddFlash(const Vec3F& position, float radius, const Color4& color, float intensity, float duration,
                  bool wave = true);

    // How much a storm darkens the world: 0 none, 1 darkest (sky dims, sun weakens)
    void SetStorm(float amount);
    float GetStorm();

    // A lightning lights the whole sky and the land for a moment
    void AddSkyFlash(float power);

    // Returns how bright the sky is lit by the lightnings now, 0..1
    float GetSkyFlash();

    // A ring of the air pushed out by an explosion, bending the picture as it runs out
    struct Shockwave
    {
        Vec3F position;
        float radius = 300.0f;  // World radius the ring reaches at the end
        float start = -1.0f;    // Application time it started
        float duration = 0.4f;
    };

    const int maxShockwaves = 2;

    void AddShockwave(const Vec3F& position, float radius, float duration);

    // Fills the shockwaves running now; returns their number
    int CollectShockwaves(Shockwave* out, int max);

    // Sets the steady flickering lights of the fires, the brightest first
    void SetFireLights(const Vector<Vec3F>& points, float radius, const Color4& color, float intensity);

    // Fills the lights to draw now, the fires after the flashes; returns their number
    int CollectGlows(Glow* out, int max);

    // A scorch an explosion leaves on the ground: it fades away over the seconds
    struct Scorch
    {
        Vec3F position;
        float radius = 100.0f;
        float strength = 0.0f; // 1 fresh, 0 gone
        float seed = 0.0f;     // Turns the ragged edge of the mark differently for every one
    };

    const int maxScorches = 6;

    // Leaves a scorch of the radius under the blast; the oldest one gives its place to it when all are taken
    void AddScorch(const Vec3F& position, float radius, float seconds = 24.0f);

    // Fills the scorches still seen; returns their number
    int CollectScorches(Scorch* out, int max);

    // Takes all the scorches away: a new level
    void ClearScorches();

    // Water lies over everything lower than its level
    void SetWater(bool enabled, float level);
    bool GetWater(float& level);

    // The road the ground shader paints: far field to gate to the castle's heart; width 0 removes it
    void SetRoad(const Vec2F& start, const Vec2F& gate, const Vec2F& end, float width);
    float GetRoad(Vec2F& start, Vec2F& gate, Vec2F& end);

    // The road is paved with dressed stones, not cobbles
    void SetRoadPaved(bool paved);
    bool IsRoadPaved();

    // Baked ground fields over the rectangle (Castle::BakeGroundFields): grass kind, brightness, water edge, soil
    void SetGroundFields(const TextureRef& texture, const Vec2F& corner, const Vec2F& size);
    const TextureRef& GetGroundFields(Vec2F& corner, Vec2F& size);

    // Baked ground paint over the site (Castle::BakeGroundPaint): road, paths, worn and bare ground, lush grass
    void SetGroundPaint(const TextureRef& texture, const Vec2F& corner, const Vec2F& size);
    const TextureRef& GetGroundPaint(Vec2F& corner, Vec2F& size);

    // 0 low, 1 medium, 2 high: frame and shadow map size, shadow softness and rate, glow, vignette, ground detail
    void SetQuality(int quality);
    int  GetQuality();

    // The smallest share of the target's side the 3D frame is drawn at: below it the picture turns to blocks
    constexpr float minRenderScale = 0.5f;

    // The share of the target's side the 3D frame is drawn at: by quality and its pixel cap, not below minRenderScale
    float GetRenderScale(const Vec2I& target);

    // Forces the share of the target's side the 3D frame is drawn at, 0 gives it back to the quality: for measuring
    void SetRenderScaleOverride(float scale);

    // Forces the samples of the shadow's edge; 0 gives them back to the quality: for measuring
    void SetShadowSamplesOverride(int samples);

    // Forces the side of the shadow map; 0 gives it back to the quality: for measuring
    void SetShadowMapSizeOverride(int size);

    // A hot device draws less: 1 = smaller 3D view and fewer shadow samples, 0 = by quality
    void SetHeatRelief(int level);
    float GetRenderScale();
    float GetShadowInterval();
    float GetParticleShare();
    bool IsGroundDetailed();
    int  GetShadowMapSize();
    int  GetShadowSamples();

    // Where the 3D camera looked from in the last frame
    void SetViewPoint(const Vec3F& point);
    const Vec3F& GetViewPoint();

    // Whether any of the box can be seen by the camera drawing now, so unseen land parts are not drawn
    bool IsVisible(const AABB& box);

    // Orders box indices nearest first, so what they hide is not shaded
    void SortNearFirst(Vector<int>& indices, const Vector<AABB>& boxes);

    // Lit material of castle pieces placed by vertex data (body-space vertices), with char and coal; null until made
    void SetPieceMaterial(const Ref<Material>& material);
    const Ref<Material>& GetPieceMaterial();

    // The same for pieces whose vertices are in the world: the debris, the bending members of steel
    void SetPiecePlainMaterial(const Ref<Material>& material);
    const Ref<Material>& GetPiecePlainMaterial();

    // The splinters on the broken ends of wood: the pieces' light, cut out by their texture
    void SetSplinterMaterial(const Ref<Material>& material);
    const Ref<Material>& GetSplinterMaterial();

    // Material of castle pieces drawn with prop models (powder barrels): palette-placed, props atlas
    void SetPiecePropsMaterial(const Ref<Material>& material);
    const Ref<Material>& GetPiecePropsMaterial();

    // See-through glass, drawn after the sky over a copy of the frame it bends; the castle sets it, empty when none
    void SetGlassDraw(const Function<void()>& draw);
    bool HasGlass();
    void DrawGlass();

    // The ground, drawn after the rest of the opaque world so it skips hidden pixels; the castle sets it, empty if gone
    void SetGroundDraw(const Function<void()>& draw);
    void DrawGround();

    // Draws the ground rectangle from above with the material to bake (GroundCache); returns patches, -1 w/o ground
    void SetGroundBake(const Function<int(const Ref<Material>&, const Vec2F&, const Vec2F&)>& bake);
    int BakeGround(const Ref<Material>& material, const Vec2F& low, const Vec2F& high);

    // Grows every time the ground a level baked changes: its fields or its paint
    int GetGroundVersion();

    // Props with cut-out leaves, drawn after the opaque world and before the ground; an owner sets it, empty removes it
    void SetCutPropsDraw(const void* owner, const Function<void()>& draw);
    void DrawCutProps();

    // The material of the glass, placed by the palette as the pieces are; null when it is not there
    void SetGlassMaterial(const Ref<Material>& material);
    const Ref<Material>& GetGlassMaterial();

    // The material of the castle pieces placed by the vertex data into the shadow map; null when it is not there
    void SetPieceShadowMaterial(const Ref<Material>& material);
    const Ref<Material>& GetPieceShadowMaterial();

    // The lit material of the ground with its painted details; null when it is not there
    void SetTerrainMaterial(const Ref<Material>& material);
    const Ref<Material>& GetTerrainMaterial();

    // The lit material of the water: ripples, the sky's reflection, the sparkles, the foam; null when it is not there
    void SetWaterMaterial(const Ref<Material>& material);
    const Ref<Material>& GetWaterMaterial();

    // Lit props material over atlas tiles; null when absent; a vertex picks its tile by u = PropsU(...), v = along
    void SetPropsMaterial(const Ref<Material>& material);
    const Ref<Material>& GetPropsMaterial();

    // The props material without cut-out for hole-free tiles (discard blocks early occlusion); null if absent
    void SetPropsSolidMaterial(const Ref<Material>& material);
    const Ref<Material>& GetPropsSolidMaterial();

    // The props atlas and where it lies in its texture, given by the lighting pass for the shadow pass
    void SetPropsAtlas(const TextureRef& texture, const RectF& rect);
    const TextureRef& GetPropsAtlas(RectF& rect);

    // The material of the props into the shadow map, their leaves cut out; null when it is not there
    void SetPropsShadowMaterial(const Ref<Material>& material);
    const Ref<Material>& GetPropsShadowMaterial();

    // The tiles of the props atlas (Work/castle/props/make_props_atlas.py)
    enum class PropsTile { Bark, Leaves, Needles, Rock, Cliff, Planks, Straw, Roof, Plaster, Masonry, Crops, Grass,
                           Cloth, Metal, Soil, Plain };

    // u of a vertex of a prop: the tile and the place across it, 0..14 repeats
    inline float PropsU(PropsTile tile, float across)
    {
        return (float)tile*16.0f + 1.0f + Math::Clamp(across, 0.0f, 14.0f);
    }

    // Whether the tile of the u of a vertex has cut-out texels: only the leaves of the imported models (19..23) do
    inline bool IsCutPropsU(float u)
    {
        int tile = (int)std::floor(u/16.0f);
        return tile >= 19 && tile <= 23;
    }

    // Compiles an asset's shader (null and a log line on failure); `#include "Name.fsh"` takes in Shaders/Name.fsh
    Ref<Shader> CompileShader(const AssetRef<BinaryAsset>& source, Shader::Type type,
                              const Vector<String>& defines = {});

    // Returns the part of its texture the image takes, in texture coordinates (a page piece when atlas-packed)
    RectF GetTextureRect(const AssetRef<ImageAsset>& image);
}
// --- META ---

PRE_ENUM_META(SceneLighting::ShadowLayer);

PRE_ENUM_META(SceneLighting::PropsTile);
// --- END META ---
