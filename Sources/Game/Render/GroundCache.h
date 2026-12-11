#pragma once

#include "o2/Render/Meshes/Mesh.h"
#include "o2/Render/Resources/Material.h"
#include "o2/Render/Resources/TextureRef.h"
#include "o2/Utils/Math/Rect.h"
#include "o2/Utils/Math/Vector2.h"
#include "o2/Utils/Math/Vector3.h"
#include "o2/Utils/Types/Containers/Vector.h"

using namespace o2;

// The colors of the ground baked from above into squares around the view, each one's texel twice the size of the one
// inside it: the ground shader reads them in place of painting the ground in every pixel of every frame. The textures
// wrap around, so a square follows the view by baking only the strips it moves onto, a few a frame
class GroundCache
{
public:
    static constexpr int rings = 6;     // The squares, the finest first
    static constexpr int side = 1024;   // Texels of a square's side
    static constexpr int step = 16;     // A square moves by whole steps of texels
    static constexpr int band = 128;    // Texels across a strip baked at once at most
    static constexpr int budget = band*side; // Texels baked in a frame at most

    // A square in the texels of its ring: texel (x, y) holds the ground at ((x + 0.5)*texel, (y + 0.5)*texel)
    struct Square
    {
        Vec2I origin;            // Its corner
        bool  baked = false;     // Every texel holds the ground of the square
        bool  rebuilding = false;
        int   rows = 0;          // Rows baked anew from the corner while rebuilding
    };

    // Texels [x0, x1) by [y0, y1) of a ring
    struct Strip
    {
        int x0 = 0, y0 = 0, x1 = 0, y1 = 0;

        int Texels() const { return (x1 - x0)*(y1 - y0); }
        bool operator==(const Strip& other) const { return x0 == other.x0 && y0 == other.y0 && x1 == other.x1 && y1 == other.y1; }
    };

    // Moves the square toward the wanted corner and adds the strips that make it hold the ground there: the whole square
    // again in rows when it is not baked or jumps away, the new columns and rows of a move otherwise; no more texels
    // than the budget. Returns the texels of the strips added
    static int Plan(Square& square, const Vec2I& wanted, int budget, Vector<Strip>& strips);

    // The corner a ring's square takes to hold the point in its middle, in its texels, by whole steps
    static Vec2I CornerFor(const Vec2F& middle, float texel);

public:
    // Forgets everything baked: the ground changed
    void Reset();

    // Follows the view: the squares are laid ahead of the eye along the look, the coarsest one over the middle of the
    // whole ground; the strips they move onto are baked by drawing the ground from above with the bake material and
    // copied into place, no more texels a frame than texels. finest is the world size of the finest texel
    void Update(const Vec3F& eye, const Vec3F& look, const Vec2F& groundMiddle, float finest, const Ref<Material>& bake,
                int texels = budget);

    // Whether the shader may read the squares: all of them were baked since the last reset, and the coarsest still is
    bool IsReady() const;

    // The textures of the squares, the finest first
    const TextureRef& GetTexture(int ring) const;

    // The values of the shader's u_cache: per square its corner in the world, one over its side and 1 when baked; then
    // one over the finest texel, the shift of the square picked by the size of a pixel and the share of its short side
    void FillValues(Vector<float>& values, float shift, float across) const;

private:
    Square     mSquares[rings];
    TextureRef mTextures[rings];
    float      mFinest = 1.0f;
    bool       mReady = false;

    Vector<TextureRef> mStrips; // Targets the strips are baked in, one per size
    Vector<Ref<Mesh>>  mQuads;  // The copies of the strips, one per draw in a frame

private:
    TextureRef StripTarget(const Vec2I& size);
    void BakeStrip(int ring, const Strip& strip, const Ref<Material>& bake);
};
