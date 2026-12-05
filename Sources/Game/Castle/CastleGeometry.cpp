#include "o2/stdafx.h"
#include "CastleGeometry.h"

#include "o2/Utils/Math/Math.h"

namespace
{
    Vec3F Axis(int index)
    {
        return Vec3F(index == 0 ? 1.0f : 0.0f, index == 1 ? 1.0f : 0.0f, index == 2 ? 1.0f : 0.0f);
    }

    Vec2F TilePoint(const RectF& tile, float u, float v)
    {
        return Vec2F(Math::Lerp(tile.left, tile.right, Math::Clamp01(u)), Math::Lerp(tile.bottom, tile.top, Math::Clamp01(v)));
    }

    void AddVertex(std::vector<PieceVertex>& vertices, const Vec3F& position, const Vec3F& normal, const Vec2F& uv,
                   const Color4& color)
    {
        PieceVertex vertex;
        vertex.position = position;
        vertex.normal = normal;
        vertex.uv = uv;
        vertex.color = color.ABGR();
        vertices.push_back(vertex);
    }

    // A flat polygon as a fan; all of it painted with one point of the tile
    void AddCap(std::vector<PieceVertex>& vertices, std::vector<UInt>& indexes, const Vector<Vec3F>& points, int first,
                int count, bool up, const Color4& color, const RectF& tile)
    {
        UInt base = (UInt)vertices.size();
        Vec3F normal(0.0f, 0.0f, up ? 1.0f : -1.0f);

        for (int i = 0; i < count; i++)
            AddVertex(vertices, points[first + i], normal, TilePoint(tile, 0.5f, 0.5f), color);

        for (int i = 1; i + 1 < count; i++)
        {
            indexes.push_back(base);
            indexes.push_back(base + (UInt)(up ? i : i + 1));
            indexes.push_back(base + (UInt)(up ? i + 1 : i));
        }
    }
}

RectF CastleGeometry::TileRect(int tile, int tilesCount, float margin)
{
    float width = 1.0f/(float)Math::Max(1, tilesCount);

    RectF result;
    result.left = width*((float)tile + margin);
    result.right = width*((float)tile + 1.0f - margin);
    result.bottom = margin;
    result.top = 1.0f - margin;
    return result;
}

Color4 CastleGeometry::Shade(const Color4& color, float brightness)
{
    return Color4(Math::Clamp((int)((float)color.r*brightness), 0, 255), Math::Clamp((int)((float)color.g*brightness), 0, 255),
                  Math::Clamp((int)((float)color.b*brightness), 0, 255), color.a);
}

void CastleGeometry::AddBox(std::vector<PieceVertex>& vertices, std::vector<UInt>& indexes, const Vec3F& min,
                            const Vec3F& max, const Color4& color, const Look& look)
{
    Color4 rimColor = Shade(color, look.rimShade);
    Vec3F low = min;
    Vec3F high = max;
    Vec3F size = max - min;

    for (int axis = 0; axis < 3; axis++)
    {
        for (int side = 0; side < 2; side++)
        {
            // Tangents ordered so that their cross product looks out of the face
            int first = side == 1 ? (axis + 1)%3 : (axis + 2)%3;
            int second = side == 1 ? (axis + 2)%3 : (axis + 1)%3;

            Vec3F normal = Axis(axis)*(side == 1 ? 1.0f : -1.0f);
            Vec3F origin = low;
            origin.Get(axis) = side == 1 ? high.Get(axis) : low.Get(axis);

            float width = size.Get(first);
            float height = size.Get(second);
            float rim = Math::Min(look.rim, Math::Min(width, height)*0.3f);

            // The texture runs along the longer side of the face
            bool turned = height > width;

            const float cornersX[4] = { 0.0f, 1.0f, 1.0f, 0.0f };
            const float cornersY[4] = { 0.0f, 0.0f, 1.0f, 1.0f };

            UInt base = (UInt)vertices.size();
            for (int ring = 0; ring < 2; ring++)
            {
                for (int i = 0; i < 4; i++)
                {
                    float x = ring == 0 ? cornersX[i]*width : Math::Lerp(rim, width - rim, cornersX[i]);
                    float y = ring == 0 ? cornersY[i]*height : Math::Lerp(rim, height - rim, cornersY[i]);

                    Vec3F position = origin + Axis(first)*x + Axis(second)*y;
                    Vec3F lean = normal;
                    if (ring == 0)
                    {
                        lean = (normal + (Axis(first)*(cornersX[i]*2.0f - 1.0f) + Axis(second)*(cornersY[i]*2.0f - 1.0f))*
                                look.rimLean).Normalized();
                    }

                    float u = width > 0.0f ? x/width : 0.0f;
                    float v = height > 0.0f ? y/height : 0.0f;
                    AddVertex(vertices, position, lean, turned ? TilePoint(look.tile, v, u) : TilePoint(look.tile, u, v),
                              ring == 0 ? rimColor : color);
                }
            }

            const UInt middle[6] = { 4, 5, 6, 4, 6, 7 };
            for (UInt index : middle)
                indexes.push_back(base + index);

            for (UInt i = 0; i < 4; i++)
            {
                UInt next = (i + 1)%4;
                indexes.push_back(base + i);
                indexes.push_back(base + next);
                indexes.push_back(base + 4 + next);
                indexes.push_back(base + i);
                indexes.push_back(base + 4 + next);
                indexes.push_back(base + 4 + i);
            }
        }
    }
}

void CastleGeometry::AddPrism(std::vector<PieceVertex>& vertices, std::vector<UInt>& indexes, const Vector<Vec3F>& points,
                              const Color4& color, const Look& look, float tileSize)
{
    int count = points.Count()/2;
    if (count < 3)
        return;

    bool spike = (points[count] - points[count + 1]).Length() < 0.01f;
    Color4 inside = Shade(color, 0.6f);

    AddCap(vertices, indexes, points, 0, count, false, inside, look.tile);
    if (!spike)
        AddCap(vertices, indexes, points, count, count, true, Shade(color, 0.9f), look.tile);

    for (int i = 0; i < count; i++)
    {
        int next = (i + 1)%count;
        Vec3F low = points[i];
        Vec3F lowNext = points[next];
        Vec3F high = points[count + i];
        Vec3F highNext = points[count + next];

        Vec3F edge = lowNext - low;
        float edgeLength = edge.Length();
        if (edgeLength < 0.01f)
            continue;

        Vec3F along = edge*(1.0f/edgeLength);
        Vec3F normal = along.Cross(high - low).Normalized();
        Vec3F rise = normal.Cross(along);

        // A slope takes as much of the tile as its size in tiles, all of it when it is bigger: the tiles of a
        // strip do not repeat. What looks down or stands upright is the dark inside of the slab
        bool slope = normal.z > 0.15f;
        Color4 lowColor = slope ? Shade(color, 0.78f) : inside;
        Color4 highColor = slope ? color : inside;

        float faceWidth = Math::Max(edgeLength, (highNext - high).Length());
        float faceHeight = Math::Max((high - low).Dot(rise), 0.01f);
        float spanU = Math::Min(1.0f, faceWidth/tileSize);
        float spanV = Math::Min(1.0f, faceHeight/tileSize);

        auto uv = [&](const Vec3F& point)
        {
            Vec3F offset = point - (low + lowNext)*0.5f;
            return TilePoint(look.tile, 0.5f + offset.Dot(along)/faceWidth*spanU, offset.Dot(rise)/faceHeight*spanV);
        };

        UInt base = (UInt)vertices.size();
        AddVertex(vertices, low, normal, uv(low), lowColor);
        AddVertex(vertices, lowNext, normal, uv(lowNext), lowColor);
        AddVertex(vertices, highNext, normal, uv(highNext), highColor);

        indexes.push_back(base);
        indexes.push_back(base + 1);
        indexes.push_back(base + 2);

        if (!spike)
        {
            AddVertex(vertices, high, normal, uv(high), highColor);
            indexes.push_back(base);
            indexes.push_back(base + 2);
            indexes.push_back(base + 3);
        }
    }
}
