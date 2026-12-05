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

    // Returns the part of the texture strip one of its tiles takes, with a margin against bleeding
    RectF TileRect(int tile, int tilesCount, float margin);

    Color4 Shade(const Color4& color, float brightness);

    // Adds a box between two corners
    void AddBox(std::vector<PieceVertex>& vertices, std::vector<UInt>& indexes, const Vec3F& min, const Vec3F& max,
                const Color4& color, const Look& look);

    // Adds a prism: points are its bottom ring, then the top ring of the same count, counter-clockwise from above;
    // a top ring gathered in one point makes a spike. tileSize is the world size the tile covers on the slopes
    void AddPrism(std::vector<PieceVertex>& vertices, std::vector<UInt>& indexes, const Vector<Vec3F>& points,
                  const Color4& color, const Look& look, float tileSize, bool wrap = false);

    // Adds a thin plate: points are the corners of its outer face, counter-clockwise seen from outside;
    // the plate goes thickness deep under them. The outer face carries the tile at its world size
    void AddSlab(std::vector<PieceVertex>& vertices, std::vector<UInt>& indexes, const Vector<Vec3F>& points,
                 float thickness, const Color4& color, const Look& look, float tileSize);

    // Adds a pointed top over a box between two corners: a ridge across its thin side, tip high over its top
    void AddPointedTop(std::vector<PieceVertex>& vertices, std::vector<UInt>& indexes, const Vec3F& min, const Vec3F& max,
                       float tip, const Color4& color, const Look& look);

    // Adds splinters sticking out of the end of a box of the half extents at the side of the axis: the place
    // wood broke at. Up to teeth of them, four triangles each
    void AddSplinters(std::vector<PieceVertex>& vertices, std::vector<UInt>& indexes, const Vec3F& half, int axis,
                      float side, int teeth, const Color4& color, const Look& look);
}
