#pragma once

#include "o2/Utils/Math/Color.h"
#include "o2/Utils/Math/Rect.h"
#include "o2/Utils/Math/Vector2.h"
#include "o2/Utils/Math/Vector3.h"
#include "o2/Utils/Types/CommonTypes.h"
#include "o2/Utils/Types/Containers/Vector.h"

#include <vector>

using namespace o2;

// A vertex of a castle piece in the space of its body
struct PieceVertex
{
    Vec3F position;
    Vec3F normal;
    Vec2F uv;
    UInt  color = 0;

    bool operator==(const PieceVertex& other) const { return false; }
};

// Hand-built triangles of the castle pieces; bricks get a darker rim with outward-leaning normals (reads as relief)
namespace CastleGeometry
{
    struct Look
    {
        RectF tile;              // Part of the texture the piece is painted with, in texture coordinates
        float rim = 4.0f;        // Width of the rim of a box face
        float rimShade = 0.75f;  // Brightness of the rim against the middle of the face
        float rimLean = 0.4f;    // How far the normals of the rim lean out of the face
    };

    // Part of the texture a tile takes, with a margin against bleeding; tiles go in rows from the top left
    RectF TileRect(int tile, int columns, int rows, float margin);

    Color4 Shade(const Color4& color, float brightness);

    // Adds a box between two corners
    void AddBox(std::vector<PieceVertex>& vertices, std::vector<UInt>& indexes, const Vec3F& min, const Vec3F& max,
                const Color4& color, const Look& look);

    // Adds a prism: bottom ring then top ring of one count, counter-clockwise from above; tileSize - tile's size
    void AddPrism(std::vector<PieceVertex>& vertices, std::vector<UInt>& indexes, const Vector<Vec3F>& points,
                  const Color4& color, const Look& look, float tileSize, bool wrap = false);

    // Adds a block: an upright prism drawn with box faces; faces looking along outward stand out by relief
    void AddBlock(std::vector<PieceVertex>& vertices, std::vector<UInt>& indexes, const Vector<Vec3F>& points,
                  const Vec3F& outward, float relief, const Color4& color, const Look& look);

    // Adds a thin plate: points are its outer face corners, counter-clockwise from outside; thickness goes under them
    void AddSlab(std::vector<PieceVertex>& vertices, std::vector<UInt>& indexes, const Vector<Vec3F>& points,
                 float thickness, const Color4& color, const Look& look, float tileSize);

    // Adds a pointed top over a box between two corners: a ridge across its thin side, tip high over its top
    void AddPointedTop(std::vector<PieceVertex>& vertices, std::vector<UInt>& indexes, const Vec3F& min,
                       const Vec3F& max, float tip, const Color4& color, const Look& look);

    // Adds an I-profile between two corners: flanges lie across the height axis, the web in the long/height plane
    void AddProfile(std::vector<PieceVertex>& vertices, std::vector<UInt>& indexes, const Vec3F& min, const Vec3F& max,
                    int heightAxis, int longAxis, const Color4& color, const Look& look);

    // Adds a flat shard: a convex polygon in the u/v plane; faces take the tile by position on the pane (paneHalf)
    void AddShard(std::vector<PieceVertex>& vertices, std::vector<UInt>& indexes, const Vector<Vec2F>& polygon,
                  const Vec2F& offset, const Vec3F& u, const Vec3F& v, float halfThickness, const Vec2F& paneHalf,
                  const Color4& color, const Look& look);

    // Adds an upright cylinder of the radius and height standing on the base point, the tile wrapped once around
    void AddCylinder(std::vector<PieceVertex>& vertices, std::vector<UInt>& indexes, const Vec3F& base, float radius,
                     float height, int sides, const Color4& color, const Look& look,
                     const Vec2F& capUV = Vec2F(0.5f, 0.97f));

    // Adds a ball round the center, the tile wrapped once; lumps above zero dent it like a boulder (seed-deterministic)
    void AddBall(std::vector<PieceVertex>& vertices, std::vector<UInt>& indexes, const Vec3F& center, float radius,
                 int sides, float lumps, UInt seed, const Color4& color, const Look& look);

    // Adds up to teeth splinters (four triangles each) sticking out of a box end at the side of the axis
    void AddSplinters(std::vector<PieceVertex>& vertices, std::vector<UInt>& indexes, const Vec3F& half, int axis,
                      float side, int teeth, const Color4& color, const Look& look);

    // Adds crossed two-sided fiber cards at a box end; drawn with the splinter texture cut by alpha, uv 0..1, fibers up
    void AddSplinterCards(std::vector<PieceVertex>& vertices, std::vector<UInt>& indexes, const Vec3F& half, int axis,
                          float side, int cards, const Color4& color);
}
