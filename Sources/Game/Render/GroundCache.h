#pragma once

#include "o2/Render/Meshes/Mesh.h"
#include "o2/Render/Resources/Material.h"
#include "o2/Render/Resources/TextureRef.h"
#include "o2/Utils/Math/Rect.h"
#include "o2/Utils/Math/Vector2.h"
#include "o2/Utils/Math/Vector3.h"
#include "o2/Utils/Types/Containers/Vector.h"

using namespace o2;

// Ground colors baked from above into nested squares (texel doubles per ring); a move bakes only its new strips
class GroundCache
{
public:
    static constexpr int rings = 6;     // The squares, the finest first
    static constexpr int side = 1024;   // Texels of a square's side
    static constexpr int step = 16;     // A square moves by whole steps of texels
    static constexpr int band = 128;    // Texels across a strip baked at once at most
    static constexpr int budget = band*side; // Max texels baked in a frame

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
        bool operator==(const Strip& other) const
        {
            return x0 == other.x0 && y0 == other.y0 && x1 == other.x1 && y1 == other.y1;
        }
    };

    // Moves the square toward the wanted corner, adding strips to bake within the budget; returns their texels
    static int Plan(Square& square, const Vec2I& wanted, int budget, Vector<Strip>& strips);

    // The corner a ring's square takes to hold the point in its middle, in its texels, by whole steps
    static Vec2I CornerFor(const Vec2F& middle, float texel);

public:
    // Forgets everything baked: the ground changed
    void Reset();

    // Follows the view: squares lie ahead of the eye, the coarsest over the ground; finest is the finest texel's size
    void Update(const Vec3F& eye, const Vec3F& look, const Vec2F& groundMiddle, float finest, const Ref<Material>& bake,
                int texels = budget);

    // Whether the shader may read the squares: all of them were baked since the last reset, and the coarsest still is
    bool IsReady() const;

    // The textures of the squares, the finest first
    const TextureRef& GetTexture(int ring) const;

    // The shader's u_cache: per square corner, 1/side, baked flag; then 1/finest texel, pick shift, short-side share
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
