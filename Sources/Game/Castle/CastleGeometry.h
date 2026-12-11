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

// Triangles of the castle pieces. The pieces are drawn by the castle in a few big meshes, so their
// geometry is built here by hand: bricks get a darker rim with normals leaning out, which shades every
// face as a pillow and reads as relief, roofs are prisms between two rings
namespace CastleGeometry
{
    struct Look
    {
        RectF tile;              // Part of the texture the piece is painted with, in texture coordinates
        float rim = 4.0f;        // Width of the rim of a box face
        float rimShade = 0.75f;  // Brightness of the rim against the middle of the face
        float rimLean = 0.4f;    // How far the normals of the rim lean out of the face
    };

    // Returns the part of the texture one of its tiles takes, with a margin against bleeding; the tiles go in rows
    // of columns from the top left
    RectF TileRect(int tile, int columns, int rows, float margin);

    Color4 Shade(const Color4& color, float brightness);

    // Adds a box between two corners
    void AddBox(std::vector<PieceVertex>& vertices, std::vector<UInt>& indexes, const Vec3F& min, const Vec3F& max,
                const Color4& color, const Look& look);

    // Adds a prism: points are its bottom ring, then the top ring of the same count, counter-clockwise from above;
    // a top ring gathered in one point makes a spike. tileSize is the world size the tile covers on the slopes
    void AddPrism(std::vector<PieceVertex>& vertices, std::vector<UInt>& indexes, const Vector<Vec3F>& points,
                  const Color4& color, const Look& look, float tileSize, bool wrap = false);

    // Adds a block: an upright prism of points as AddPrism takes them, its every face drawn as a face of a box. The
    // faces looking along outward stand out by the relief
    void AddBlock(std::vector<PieceVertex>& vertices, std::vector<UInt>& indexes, const Vector<Vec3F>& points,
                  const Vec3F& outward, float relief, const Color4& color, const Look& look);

    // Adds a thin plate: points are the corners of its outer face, counter-clockwise seen from outside;
    // the plate goes thickness deep under them. The outer face carries the tile at its world size
    void AddSlab(std::vector<PieceVertex>& vertices, std::vector<UInt>& indexes, const Vector<Vec3F>& points,
                 float thickness, const Color4& color, const Look& look, float tileSize);

    // Adds a pointed top over a box between two corners: a ridge across its thin side, tip high over its top
    void AddPointedTop(std::vector<PieceVertex>& vertices, std::vector<UInt>& indexes, const Vec3F& min, const Vec3F& max,
                       float tip, const Color4& color, const Look& look);

    // Adds an I-profile between two corners: the long axis runs along its biggest side, the flanges lie across
    // the height axis, the web between them stands in the plane of the long and the height axes
    void AddProfile(std::vector<PieceVertex>& vertices, std::vector<UInt>& indexes, const Vec3F& min, const Vec3F& max,
                    int heightAxis, int longAxis, const Color4& color, const Look& look);

    // Adds a flat shard of a pane: a convex polygon in the plane of the axes u and v, thickness deep along their
    // normal both ways by halfThickness. The faces take the tile by where the polygon lies on the pane of the
    // given half extents, so the shards of one pane keep its picture
    void AddShard(std::vector<PieceVertex>& vertices, std::vector<UInt>& indexes, const Vector<Vec2F>& polygon,
                  const Vec2F& offset, const Vec3F& u, const Vec3F& v, float halfThickness, const Vec2F& paneHalf,
                  const Color4& color, const Look& look);

    // Adds an upright cylinder of the radius and height standing on the base point, the tile wrapped once around
    void AddCylinder(std::vector<PieceVertex>& vertices, std::vector<UInt>& indexes, const Vec3F& base, float radius,
                     float height, int sides, const Color4& color, const Look& look, const Vec2F& capUV = Vec2F(0.5f, 0.97f));

    // Adds a ball round the center: rings of latitude, the tile wrapped once around; lumps above zero dent and swell
    // its surface as a boulder's, the same on every build of the same seed
    void AddBall(std::vector<PieceVertex>& vertices, std::vector<UInt>& indexes, const Vec3F& center, float radius,
                 int sides, float lumps, UInt seed, const Color4& color, const Look& look);

    // Adds splinters sticking out of the end of a box of the half extents at the side of the axis: the place
    // wood broke at. Up to teeth of them, four triangles each
    void AddSplinters(std::vector<PieceVertex>& vertices, std::vector<UInt>& indexes, const Vec3F& half, int axis,
                      float side, int teeth, const Color4& color, const Look& look);

    // Adds crossed cards of torn fibers standing out of the end of a box at the side of the axis, both faces of each:
    // the texture of the splinters, cut out by its alpha, draws them. uv 0..1 of that texture, its fibers up
    void AddSplinterCards(std::vector<PieceVertex>& vertices, std::vector<UInt>& indexes, const Vec3F& half, int axis,
                          float side, int cards, const Color4& color);
}
