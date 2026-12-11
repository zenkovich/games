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

// What the game tells the render passes of the 3D camera: the parts of the world the shadows must be
// sharp in, when the shadows have to be drawn again, and the aim mark the lighting pass lays over
// whatever is under it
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

    // Which casters the shadow pass draws: all, those staying put through a level (the land's kit and props) into
    // a map of their own, or the rest over its copy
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

    // Flares a light up for a moment: an explosion, a shot; a big one sends a shockwave over the frame too, unless it
    // is a light without a blast (a lightning)
    void AddFlash(const Vec3F& position, float radius, const Color4& color, float intensity, float duration,
                  bool wave = true);

    // How much a storm darkens the world: 0 - none, 1 - the darkest; the sky closes up and dims, the sun weakens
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

    // The road the ground shader paints: from the far field to the gate, and on through the castle to its heart;
    // a width of zero takes it away
    void SetRoad(const Vec2F& start, const Vec2F& gate, const Vec2F& end, float width);
    float GetRoad(Vec2F& start, Vec2F& gate, Vec2F& end);

    // The road is paved with dressed stones, not cobbles
    void SetRoadPaved(bool paved);
    bool IsRoadPaved();

    // The fields a level baked for its ground over the world rectangle from corner by size (Castle::BakeGroundFields):
    // the kind of grass, the broad brightness, the distance to the water's edge, the bare soil; an empty texture - none
    void SetGroundFields(const TextureRef& texture, const Vec2F& corner, const Vec2F& size);
    const TextureRef& GetGroundFields(Vec2F& corner, Vec2F& size);

    // The ground painted over the site and the way to it (Castle::BakeGroundPaint): the road, the paths, the worn and
    // bare ground, the lush grass; an empty texture - none
    void SetGroundPaint(const TextureRef& texture, const Vec2F& corner, const Vec2F& size);
    const TextureRef& GetGroundPaint(Vec2F& corner, Vec2F& size);

    // 0 low, 1 medium, 2 high: the size of the frame and of the shadow map, the softness of the shadows and how often
    // moving casters redraw them, the glow, the shading of the corners and the details of the ground
    void SetQuality(int quality);
    int  GetQuality();

    // The smallest share of the target's side the 3D frame is drawn at: below it the picture turns to blocks
    constexpr float minRenderScale = 0.5f;

    // The share of the target's side the 3D frame is drawn at: the quality's share, and no more pixels than the
    // quality allows - a phone's big screen gets a smaller share, a small window all of it; never below minRenderScale
    float GetRenderScale(const Vec2I& target);

    // Forces the share of the target's side the 3D frame is drawn at, 0 gives it back to the quality: for measuring
    void SetRenderScaleOverride(float scale);

    // Forces the samples of the shadow's edge; 0 gives them back to the quality: for measuring
    void SetShadowSamplesOverride(int samples);

    // Forces the side of the shadow map; 0 gives it back to the quality: for measuring
    void SetShadowMapSizeOverride(int size);

    // A hot device keeps its frame rate drawing less: 1 - the 3D view at a smaller share of the screen and the shadow's
    // edge of fewer samples, 0 - as the quality says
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

    // Whether any of the box can be seen by the camera the render draws with now: the parts of the land out of the
    // view are not sent to draw
    bool IsVisible(const AABB& box);

    // Orders the indices of the boxes by their nearest point to the camera, the nearest first: drawn so, what they hide
    // is not shaded
    void SortNearFirst(Vector<int>& indices, const Vector<AABB>& boxes);

    // The lit material of the castle pieces placed by the vertex data (their vertices in the space of their bodies):
    // the char and the glowing coal of the burning wood. Null while the scene pass has not made it
    void SetPieceMaterial(const Ref<Material>& material);
    const Ref<Material>& GetPieceMaterial();

    // The same for pieces whose vertices are in the world: the debris, the bending members of steel
    void SetPiecePlainMaterial(const Ref<Material>& material);
    const Ref<Material>& GetPiecePlainMaterial();

    // The splinters on the broken ends of wood: the pieces' light, cut out by their texture
    void SetSplinterMaterial(const Ref<Material>& material);
    const Ref<Material>& GetSplinterMaterial();

    // The castle's pieces drawn with models of the props - the powder barrels: placed by the palette, painted with the
    // props atlas
    void SetPiecePropsMaterial(const Ref<Material>& material);
    const Ref<Material>& GetPiecePropsMaterial();

    // The see-through glass of the castle pieces: drawn by the scene pass after the sky, over a copy of the frame it
    // bends. The castle gives the way to draw it while it has glass, an empty function when it has none
    void SetGlassDraw(const Function<void()>& draw);
    bool HasGlass();
    void DrawGlass();

    // The ground: drawn by the scene pass after the rest of the opaque world, so what stands on it hides its pixels from
    // the costly ground shader. The castle gives the way to draw it, an empty function when it is gone
    void SetGroundDraw(const Function<void()>& draw);
    void DrawGround();

    // The ground of the world rectangle drawn from above with the material, for its colors to be baked (GroundCache):
    // returns the patches drawn, -1 while there is no ground. The castle gives the way to draw it, an empty function
    // when it is gone
    void SetGroundBake(const Function<int(const Ref<Material>&, const Vec2F&, const Vec2F&)>& bake);
    int BakeGround(const Ref<Material>& material, const Vec2F& low, const Vec2F& high);

    // Grows every time the ground a level baked changes: its fields or its paint
    int GetGroundVersion();

    // The props with cut-out leaves: drawn by the scene pass after the rest of the opaque world and before the ground,
    // so the solid ones hide pixels from them first. An owner gives its way to draw them, an empty function takes it off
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

    // The lit material of the props painted with the tiles of the props atlas; null when it is not there. A vertex
    // picks its tile by u: PropsU(tile, across) and v = along, in repeats of the tile
    void SetPropsMaterial(const Ref<Material>& material);
    const Ref<Material>& GetPropsMaterial();

    // The same props material without the cut-out, for the props of the tiles that have no holes; null when it is not
    // there. A fragment that may be discarded keeps the GPU from hiding the surfaces behind it before they are shaded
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

    // Compiles a shader from the text of the asset; null and a line in the log when it fails. A line
    // `#include "Name.fsh"` takes in the text of Shaders/Name.fsh (its Metal twin on Metal). Each of the defines is a
    // `#define` at the top
    Ref<Shader> CompileShader(const AssetRef<BinaryAsset>& source, Shader::Type type, const Vector<String>& defines = {});

    // Returns the part of its texture the image takes, in texture coordinates: the whole of it for a
    // picture of its own, a piece of the page for a picture packed into an atlas
    RectF GetTextureRect(const AssetRef<ImageAsset>& image);
}
// --- META ---

PRE_ENUM_META(SceneLighting::ShadowLayer);

PRE_ENUM_META(SceneLighting::PropsTile);
// --- END META ---
