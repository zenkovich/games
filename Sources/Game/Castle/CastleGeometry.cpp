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

    // Normal of a polygon counter-clockwise seen from where it points to
    Vec3F PolygonNormal(const Vector<Vec3F>& points, int first, int count)
    {
        Vec3F normal;
        for (int i = 0; i < count; i++)
        {
            const Vec3F& a = points[first + i];
            const Vec3F& b = points[first + (i + 1)%count];
            normal.x += (a.y - b.y)*(a.z + b.z);
            normal.y += (a.z - b.z)*(a.x + b.x);
            normal.z += (a.x - b.x)*(a.y + b.y);
        }

        return normal.SqrLength() > 1e-12f ? normal.Normalized() : Vec3F(0.0f, 0.0f, 1.0f);
    }

    // A flat polygon as a fan; all of it painted with one point of the tile
    void AddCap(std::vector<PieceVertex>& vertices, std::vector<UInt>& indexes, const Vector<Vec3F>& points, int first,
                int count, bool up, const Color4& color, const RectF& tile)
    {
        UInt base = (UInt)vertices.size();
        Vec3F normal = PolygonNormal(points, first, count)*(up ? 1.0f : -1.0f);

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

RectF CastleGeometry::TileRect(int tile, int columns, int rows, float margin)
{
    columns = Math::Max(1, columns);
    rows = Math::Max(1, rows);
    float width = 1.0f/(float)columns;
    float height = 1.0f/(float)rows;
    int column = tile%columns;
    int row = Math::Min(tile/columns, rows - 1);

    // Texture coordinates go up: the first row is at the top of the picture
    RectF result;
    result.left = width*((float)column + margin);
    result.right = width*((float)column + 1.0f - margin);
    result.top = 1.0f - height*((float)row + margin);
    result.bottom = 1.0f - height*((float)row + 1.0f - margin);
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
                              const Color4& color, const Look& look, float tileSize, bool wrap)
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

        // A barrel: the tile goes once around it, every side lit alike
        if (wrap)
        {
            float u0 = (float)i/(float)count;
            float u1 = (float)(i + 1)/(float)count;
            Vec3F outward = ((low + lowNext)*0.5f - Vec3F(0.0f, 0.0f, low.z)).Normalized();

            UInt base = (UInt)vertices.size();
            AddVertex(vertices, low, outward, TilePoint(look.tile, u0, 0.0f), color);
            AddVertex(vertices, lowNext, outward, TilePoint(look.tile, u1, 0.0f), color);
            AddVertex(vertices, highNext, outward, TilePoint(look.tile, u1, 1.0f), color);
            AddVertex(vertices, high, outward, TilePoint(look.tile, u0, 1.0f), color);

            const UInt quad[6] = { 0, 1, 2, 0, 2, 3 };
            for (UInt index : quad)
                indexes.push_back(base + index);

            continue;
        }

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

namespace
{
    // A flat convex face as AddBox draws one: a rim with its normals leaning out round a middle inset by it, the tile
    // over all of it along the longer side. Corners counter-clockwise seen from outside
    void AddBlockFace(std::vector<PieceVertex>& vertices, std::vector<UInt>& indexes, const Vector<Vec3F>& corners,
                      const Color4& color, const CastleGeometry::Look& look)
    {
        int count = corners.Count();
        Vec3F normal = PolygonNormal(corners, 0, count);

        int longest = 0;
        float longestLength = -1.0f;
        for (int i = 0; i < count; i++)
        {
            float length = (corners[(i + 1)%count] - corners[i]).Length();
            if (length > longestLength)
            {
                longestLength = length;
                longest = i;
            }
        }

        Vec3F first = (corners[(longest + 1)%count] - corners[longest]).Normalized();
        Vec3F second = normal.Cross(first);
        float minU = 1e9f, maxU = -1e9f, minV = 1e9f, maxV = -1e9f;
        for (auto& corner : corners)
        {
            minU = Math::Min(minU, corner.Dot(first));
            maxU = Math::Max(maxU, corner.Dot(first));
            minV = Math::Min(minV, corner.Dot(second));
            maxV = Math::Max(maxV, corner.Dot(second));
        }

        float width = Math::Max(maxU - minU, 1e-4f);
        float height = Math::Max(maxV - minV, 1e-4f);
        bool turned = height > width;

        // The rim is no wider than a third of the face across its narrowest
        Vector<Vec3F> outs;
        float narrowest = 1e9f;
        for (int i = 0; i < count; i++)
        {
            Vec3F out = (corners[(i + 1)%count] - corners[i]).Cross(normal).Normalized();
            outs.Add(out);
            float across = 0.0f;
            for (auto& corner : corners)
                across = Math::Max(across, (corners[i] - corner).Dot(out));

            narrowest = Math::Min(narrowest, across);
        }

        float rim = Math::Min(look.rim, narrowest*0.3f);
        Color4 rimColor = CastleGeometry::Shade(color, look.rimShade);
        auto uv = [&](const Vec3F& point)
        {
            float u = (point.Dot(first) - minU)/width;
            float v = (point.Dot(second) - minV)/height;
            return turned ? TilePoint(look.tile, v, u) : TilePoint(look.tile, u, v);
        };

        UInt base = (UInt)vertices.size();
        for (int i = 0; i < count; i++)
        {
            const Vec3F& corner = corners[i];
            Vec3F lean = (corner - corners[(i + count - 1)%count]).Normalized() + (corner - corners[(i + 1)%count]).Normalized();
            AddVertex(vertices, corner, (normal + lean*look.rimLean).Normalized(), uv(corner), rimColor);
        }

        for (int i = 0; i < count; i++)
        {
            const Vec3F& outA = outs[(i + count - 1)%count];
            const Vec3F& outB = outs[i];
            Vec3F inner = corners[i] - (outA + outB)*(rim/Math::Max(1.0f + outA.Dot(outB), 0.05f));
            AddVertex(vertices, inner, normal, uv(inner), color);
        }

        for (int i = 1; i + 1 < count; i++)
        {
            indexes.push_back(base + (UInt)count);
            indexes.push_back(base + (UInt)(count + i));
            indexes.push_back(base + (UInt)(count + i + 1));
        }

        for (int i = 0; i < count; i++)
        {
            UInt next = (UInt)((i + 1)%count);
            indexes.push_back(base + (UInt)i);
            indexes.push_back(base + next);
            indexes.push_back(base + (UInt)count + next);
            indexes.push_back(base + (UInt)i);
            indexes.push_back(base + (UInt)count + next);
            indexes.push_back(base + (UInt)(count + i));
        }
    }
}

void CastleGeometry::AddBlock(std::vector<PieceVertex>& vertices, std::vector<UInt>& indexes, const Vector<Vec3F>& points,
                              const Vec3F& outward, float relief, const Color4& color, const Look& look)
{
    int count = points.Count()/2;
    if (count < 3)
        return;

    // The faces looking out stand out, their corners pushed along both faces they join
    Vector<Vec3F> moved = points;
    if (relief > 0.0f && outward.SqrLength() > 0.25f)
    {
        Vector<Vec3F> normals;
        std::vector<bool> out;
        for (int i = 0; i < count; i++)
        {
            Vec3F edge = points[(i + 1)%count] - points[i];
            Vec3F normal = Vec3F(edge.y, -edge.x, 0.0f).Normalized();
            normals.Add(normal);
            out.push_back(normal.Dot(outward) > 0.3f);
        }

        for (int i = 0; i < count; i++)
        {
            int before = (i + count - 1)%count;
            Vec3F shift;
            if (out[before] && out[i])
                shift = (normals[before] + normals[i])*(1.0f/Math::Max(1.0f + normals[before].Dot(normals[i]), 0.05f));
            else if (out[before])
                shift = normals[before];
            else if (out[i])
                shift = normals[i];

            moved[i] = moved[i] + shift*relief;
            moved[count + i] = moved[count + i] + shift*relief;
        }
    }

    Vector<Vec3F> face;
    for (int i = 0; i < count; i++)
    {
        int next = (i + 1)%count;
        face.Clear();
        face.Add(moved[i]);
        face.Add(moved[next]);
        face.Add(moved[count + next]);
        face.Add(moved[count + i]);
        AddBlockFace(vertices, indexes, face, color, look);
    }

    face.Clear();
    for (int i = 0; i < count; i++)
        face.Add(moved[count + i]);

    AddBlockFace(vertices, indexes, face, color, look);

    face.Clear();
    for (int i = count - 1; i >= 0; i--)
        face.Add(moved[i]);

    AddBlockFace(vertices, indexes, face, color, look);
}

void CastleGeometry::AddSlab(std::vector<PieceVertex>& vertices, std::vector<UInt>& indexes, const Vector<Vec3F>& points,
                             float thickness, const Color4& color, const Look& look, float tileSize)
{
    int count = points.Count();
    if (count < 3)
        return;

    Vec3F normal = PolygonNormal(points, 0, count);
    Vec3F along = (points[1] - points[0]).Normalized();
    Vec3F rise = normal.Cross(along);

    // The outer face carries the tile at its world size, at most once; the rest is the dark underside
    float minU = 1e9f, maxU = -1e9f, minV = 1e9f, maxV = -1e9f;
    for (auto& point : points)
    {
        minU = Math::Min(minU, point.Dot(along));
        maxU = Math::Max(maxU, point.Dot(along));
        minV = Math::Min(minV, point.Dot(rise));
        maxV = Math::Max(maxV, point.Dot(rise));
    }

    float spanU = Math::Max(maxU - minU, 0.01f);
    float spanV = Math::Max(maxV - minV, 0.01f);
    float shareU = Math::Min(1.0f, spanU/tileSize);
    float shareV = Math::Min(1.0f, spanV/tileSize);

    Color4 rimColor = Shade(color, look.rimShade);
    Color4 inside = Shade(color, 0.55f);

    UInt base = (UInt)vertices.size();
    for (auto& point : points)
    {
        float u = 0.5f + ((point.Dot(along) - minU)/spanU - 0.5f)*shareU;
        float v = (point.Dot(rise) - minV)/spanV*shareV;
        AddVertex(vertices, point, (normal + rise*0.15f).Normalized(), TilePoint(look.tile, u, v), color);
    }

    for (int i = 1; i + 1 < count; i++)
    {
        indexes.push_back(base);
        indexes.push_back(base + (UInt)i);
        indexes.push_back(base + (UInt)(i + 1));
    }

    Vector<Vec3F> under;
    for (auto& point : points)
        under.Add(point - normal*thickness);

    UInt bottom = (UInt)vertices.size();
    for (auto& point : under)
        AddVertex(vertices, point, normal*-1.0f, TilePoint(look.tile, 0.5f, 0.5f), inside);

    for (int i = 1; i + 1 < count; i++)
    {
        indexes.push_back(bottom);
        indexes.push_back(bottom + (UInt)(i + 1));
        indexes.push_back(bottom + (UInt)i);
    }

    for (int i = 0; i < count; i++)
    {
        int next = (i + 1)%count;
        Vec3F edge = points[next] - points[i];
        Vec3F side = edge.Cross(normal).Normalized();

        UInt first = (UInt)vertices.size();
        AddVertex(vertices, points[i], side, TilePoint(look.tile, 0.5f, 0.1f), rimColor);
        AddVertex(vertices, under[i], side, TilePoint(look.tile, 0.5f, 0.1f), rimColor);
        AddVertex(vertices, under[next], side, TilePoint(look.tile, 0.5f, 0.1f), rimColor);
        AddVertex(vertices, points[next], side, TilePoint(look.tile, 0.5f, 0.1f), rimColor);

        const UInt quad[6] = { 0, 1, 2, 0, 2, 3 };
        for (UInt index : quad)
            indexes.push_back(first + index);
    }
}

namespace
{
    // A triangle with its own flat normal
    void AddFlatTriangle(std::vector<PieceVertex>& vertices, std::vector<UInt>& indexes, const Vec3F& a, const Vec3F& b,
                         const Vec3F& c, const Vec2F& uvA, const Vec2F& uvB, const Vec2F& uvC, const Color4& color)
    {
        Vec3F normal = (b - a).Cross(c - a);
        normal = normal.SqrLength() > 1e-12f ? normal.Normalized() : Vec3F(0.0f, 0.0f, 1.0f);

        UInt base = (UInt)vertices.size();
        AddVertex(vertices, a, normal, uvA, color);
        AddVertex(vertices, b, normal, uvB, color);
        AddVertex(vertices, c, normal, uvC, color);
        indexes.push_back(base);
        indexes.push_back(base + 1);
        indexes.push_back(base + 2);
    }
}

void CastleGeometry::AddPointedTop(std::vector<PieceVertex>& vertices, std::vector<UInt>& indexes, const Vec3F& min,
                                   const Vec3F& max, float tip, const Color4& color, const Look& look)
{
    // The ridge runs across the thin side, the slopes go down to the wide sides
    bool alongY = max.x - min.x >= max.y - min.y;
    float top = max.z;
    Vec3F middle = (min + max)*0.5f;

    Vec3F a0, a1, b0, b1, r0, r1;
    if (alongY)
    {
        a0 = Vec3F(min.x, min.y, top); a1 = Vec3F(min.x, max.y, top);
        b0 = Vec3F(max.x, min.y, top); b1 = Vec3F(max.x, max.y, top);
        r0 = Vec3F(middle.x, min.y, top + tip); r1 = Vec3F(middle.x, max.y, top + tip);
    }
    else
    {
        a0 = Vec3F(max.x, min.y, top); a1 = Vec3F(min.x, min.y, top);
        b0 = Vec3F(max.x, max.y, top); b1 = Vec3F(min.x, max.y, top);
        r0 = Vec3F(max.x, middle.y, top + tip); r1 = Vec3F(min.x, middle.y, top + tip);
    }

    Vec2F low = TilePoint(look.tile, 0.1f, 0.85f);
    Vec2F high = TilePoint(look.tile, 0.5f, 1.0f);
    Vec2F side = TilePoint(look.tile, 0.9f, 0.85f);
    Color4 slope = Shade(color, 0.92f);

    // Slopes, each looking out and up
    AddFlatTriangle(vertices, indexes, a0, r0, r1, low, high, high, slope);
    AddFlatTriangle(vertices, indexes, a0, r1, a1, low, high, side, slope);
    AddFlatTriangle(vertices, indexes, b0, b1, r1, low, side, high, slope);
    AddFlatTriangle(vertices, indexes, b0, r1, r0, low, high, high, slope);

    // The ends of the point
    AddFlatTriangle(vertices, indexes, a0, b0, r0, low, side, high, color);
    AddFlatTriangle(vertices, indexes, a1, r1, b1, low, high, side, color);
}

void CastleGeometry::AddSplinters(std::vector<PieceVertex>& vertices, std::vector<UInt>& indexes, const Vec3F& extents,
                                  int axis, float side, int teeth, const Color4& color, const Look& look)
{
    Vec3F half = extents;
    int first = (axis + 1)%3;
    int second = (axis + 2)%3;
    Vec3F out = Axis(axis)*(side >= 0.0f ? 1.0f : -1.0f);
    Vec3F face = out*half.Get(axis);

    // The end is cut into cells, one to three rows of them; each cell ends with a splinter of its own: thinner than
    // the cell, its foot sunk to its own depth, so the break is ragged and its end grain shows between them
    bool wide = half.Get(first) >= half.Get(second);
    int along = wide ? first : second;
    int across = wide ? second : first;
    float spanAlong = half.Get(along);
    float spanAcross = half.Get(across);
    int rows = teeth >= 9 && spanAcross > spanAlong*0.6f ? 3 : (teeth >= 4 && spanAcross > spanAlong*0.35f ? 2 : 1);
    int columns = Math::Max(1, teeth/rows);
    float reach = Math::Min(Math::Max(spanAcross, spanAlong*0.6f)*1.5f + 4.0f, 46.0f);

    // Fresh broken wood is paler than the weathered faces: the splinters lighten to their tips
    Color4 dark = Shade(color, 1.05f);
    Color4 light = Shade(color, 1.32f);
    for (int row = 0; row < rows; row++)
    {
        for (int column = 0; column < columns; column++)
        {
            float a0 = -spanAlong + 2.0f*spanAlong*(float)column/(float)columns;
            float a1 = -spanAlong + 2.0f*spanAlong*(float)(column + 1)/(float)columns;
            float c0 = -spanAcross + 2.0f*spanAcross*(float)row/(float)rows;
            float c1 = -spanAcross + 2.0f*spanAcross*(float)(row + 1)/(float)rows;
            float am = (a0 + a1)*0.5f, cm = (c0 + c1)*0.5f;

            // A fiber now and then: a long needle off a narrow foot; the rest stubbier, wider
            bool fiber = Math::Random(0.0f, 1.0f) < 0.35f;
            float thin = fiber ? Math::Random(0.3f, 0.5f) : Math::Random(0.65f, 0.95f);
            float sunk = Math::Random(0.0f, Math::Min(4.0f, half.Get(axis)*0.3f));
            float length = reach*(fiber ? Math::Random(0.8f, 1.25f) : Math::Random(0.3f, 0.8f));

            Vec3F corners[4];
            float as[4] = { a0, a1, a1, a0 };
            float cs[4] = { c0, c0, c1, c1 };
            for (int i = 0; i < 4; i++)
            {
                float a = am + (as[i] - am)*thin*Math::Random(0.85f, 1.1f);
                float c = cm + (cs[i] - cm)*thin*Math::Random(0.85f, 1.1f);
                corners[i] = face - out*sunk + Axis(along)*a + Axis(across)*c;
            }

            // The torn fibers run on along the beam: the tip straight out of its cell, barely off its middle
            Vec3F apex = face + out*length +
                Axis(along)*(am + (a1 - a0)*Math::Random(-0.12f, 0.12f)) +
                Axis(across)*(cm + (c1 - c0)*Math::Random(-0.12f, 0.12f));

            // Seen from outside the faces go counter-clockwise: the order flips with the side of the end
            bool flip = (side >= 0.0f) != ((along == (axis + 1)%3));
            float u = Math::Random(0.1f, 0.9f);
            Vec2F tipUV = TilePoint(look.tile, u, 0.98f);
            for (int i = 0; i < 4; i++)
            {
                const Vec3F& p = corners[i];
                const Vec3F& q = corners[(i + 1)%4];
                // The grain of the wood runs along the splinter: its foot spans a narrow strip of the tile
                Vec2F uvP = TilePoint(look.tile, u + 0.04f*(float)(i - 2), 0.05f);
                Vec2F uvQ = TilePoint(look.tile, u + 0.04f*(float)(i - 1), 0.05f);
                const Color4& shade = i%2 == 0 ? light : dark;
                if (flip)
                    AddFlatTriangle(vertices, indexes, q, p, apex, uvQ, uvP, tipUV, shade);
                else
                    AddFlatTriangle(vertices, indexes, p, q, apex, uvP, uvQ, tipUV, shade);
            }
        }
    }
}

void CastleGeometry::AddSplinterCards(std::vector<PieceVertex>& vertices, std::vector<UInt>& indexes, const Vec3F& extents,
                                      int axis, float side, int cards, const Color4& color)
{
    Vec3F half = extents;
    int first = (axis + 1)%3;
    int second = (axis + 2)%3;
    Vec3F out = Axis(axis)*(side >= 0.0f ? 1.0f : -1.0f);
    Vec3F face = out*(half.Get(axis) - 1.5f);
    float spanA = half.Get(first), spanB = half.Get(second);
    float reach = Math::Min(Math::Max(spanA, spanB)*1.7f + 6.0f, 56.0f);
    for (int c = 0; c < cards; c++)
    {
        // The cards cross at the middle of the end, turned evenly, each across the whole end at its angle
        float angle = ((float)c + Math::Random(-0.2f, 0.2f))/(float)Math::Max(cards, 1)*3.14159265f;
        Vec3F along = Axis(first)*(std::cos(angle)*spanA) + Axis(second)*(std::sin(angle)*spanB);
        float length = reach*Math::Random(0.75f, 1.1f);
        Vec3F lean = (Axis(first)*Math::Random(-0.03f, 0.03f) + Axis(second)*Math::Random(-0.03f, 0.03f))*length;
        Vec3F p0 = face - along*1.05f, p1 = face + along*1.05f;
        Vec3F p2 = p1 + out*length + lean, p3 = p0 + out*length + lean;
        float u0 = Math::Random(0.0f, 0.3f), u1 = u0 + 0.7f;
        Vec2F uvs[4] = { Vec2F(u0, 0.0f), Vec2F(u1, 0.0f), Vec2F(u1, 1.0f), Vec2F(u0, 1.0f) };
        Vec3F points[4] = { p0, p1, p2, p3 };

        // Both faces carry the normal of the end: the fibers are lit as the broken face is
        for (int face2 = 0; face2 < 2; face2++)
        {
            UInt base = (UInt)vertices.size();
            for (int i = 0; i < 4; i++)
                AddVertex(vertices, points[i], out, uvs[i], color);

            UInt order[2][6] = { { 0, 1, 2, 0, 2, 3 }, { 0, 2, 1, 0, 3, 2 } };
            for (int i = 0; i < 6; i++)
                indexes.push_back(base + order[face2][i]);
        }
    }
}

void CastleGeometry::AddProfile(std::vector<PieceVertex>& vertices, std::vector<UInt>& indexes, const Vec3F& from,
                                const Vec3F& to, int heightAxis, int longAxis, const Color4& color, const Look& look)
{
    Vec3F min = from;
    Vec3F max = to;
    Vec3F size = max - min;
    if (heightAxis == longAxis)
        heightAxis = (longAxis + 2)%3;

    int webAxis = 3 - longAxis - heightAxis;
    float flange = size.Get(heightAxis)*0.2f;
    float web = size.Get(webAxis)*0.34f;

    Look flangeLook = look;
    flangeLook.rim = Math::Min(look.rim, flange*0.4f);

    for (int side = 0; side < 2; side++)
    {
        Vec3F low = min;
        Vec3F high = max;
        if (side == 0)
            high.Get(heightAxis) = min.Get(heightAxis) + flange;
        else
            low.Get(heightAxis) = max.Get(heightAxis) - flange;

        AddBox(vertices, indexes, low, high, color, flangeLook);
    }

    // The web stands back in the shade between the flanges
    Vec3F low = min;
    Vec3F high = max;
    float middle = (min.Get(webAxis) + max.Get(webAxis))*0.5f;
    low.Get(heightAxis) = min.Get(heightAxis) + flange;
    high.Get(heightAxis) = max.Get(heightAxis) - flange;
    low.Get(webAxis) = middle - web*0.5f;
    high.Get(webAxis) = middle + web*0.5f;
    AddBox(vertices, indexes, low, high, Shade(color, 0.72f), look);
}

void CastleGeometry::AddShard(std::vector<PieceVertex>& vertices, std::vector<UInt>& indexes, const Vector<Vec2F>& polygon,
                              const Vec2F& offset, const Vec3F& u, const Vec3F& v, float halfThickness, const Vec2F& paneHalf,
                              const Color4& color, const Look& look)
{
    int count = polygon.Count();
    if (count < 3)
        return;

    Vec3F normal = u.Cross(v);
    Color4 edge = Shade(color, 1.12f);
    Color4 back = Shade(color, 0.82f);

    auto uv = [&](const Vec2F& point)
    {
        Vec2F onPane = point + offset;
        float s = paneHalf.x > 0.0f ? (onPane.x + paneHalf.x)/(paneHalf.x*2.0f) : 0.5f;
        float t = paneHalf.y > 0.0f ? (onPane.y + paneHalf.y)/(paneHalf.y*2.0f) : 0.5f;
        bool turned = paneHalf.y > paneHalf.x;
        return turned ? TilePoint(look.tile, t, s) : TilePoint(look.tile, s, t);
    };

    for (int face = 0; face < 2; face++)
    {
        float side = face == 0 ? 1.0f : -1.0f;
        UInt base = (UInt)vertices.size();
        for (auto& point : polygon)
            AddVertex(vertices, u*point.x + v*point.y + normal*(halfThickness*side), normal*side, uv(point), face == 0 ? color : back);

        for (int i = 1; i + 1 < count; i++)
        {
            indexes.push_back(base);
            indexes.push_back(base + (UInt)(face == 0 ? i : i + 1));
            indexes.push_back(base + (UInt)(face == 0 ? i + 1 : i));
        }
    }

    // The broken edges catch the light
    for (int i = 0; i < count; i++)
    {
        const Vec2F& a = polygon[i];
        const Vec2F& b = polygon[(i + 1)%count];
        Vec2F direction = b - a;
        Vec2F out2(direction.y, -direction.x);
        float length = out2.Length();
        if (length < 1e-4f)
            continue;

        out2 /= length;
        Vec3F out = u*out2.x + v*out2.y;
        Vec3F pa = u*a.x + v*a.y;
        Vec3F pb = u*b.x + v*b.y;

        UInt base = (UInt)vertices.size();
        AddVertex(vertices, pa - normal*halfThickness, out, uv(a), edge);
        AddVertex(vertices, pb - normal*halfThickness, out, uv(b), edge);
        AddVertex(vertices, pb + normal*halfThickness, out, uv(b), edge);
        AddVertex(vertices, pa + normal*halfThickness, out, uv(a), edge);

        const UInt quad[6] = { 0, 1, 2, 0, 2, 3 };
        for (UInt index : quad)
            indexes.push_back(base + index);
    }
}

void CastleGeometry::AddCylinder(std::vector<PieceVertex>& vertices, std::vector<UInt>& indexes, const Vec3F& base, float radius,
                                 float height, int sides, const Color4& color, const Look& look, const Vec2F& capUV)
{
    sides = Math::Max(3, sides);

    UInt first = (UInt)vertices.size();
    for (int i = 0; i <= sides; i++)
    {
        float t = (float)i/(float)sides;
        float angle = Math::PI()*2.0f*t;
        Vec3F out(std::cos(angle), std::sin(angle), 0.0f);
        AddVertex(vertices, base + out*radius, out, TilePoint(look.tile, t, 0.0f), color);
        AddVertex(vertices, base + out*radius + Vec3F(0.0f, 0.0f, height), out, TilePoint(look.tile, t, 1.0f), color);
    }

    for (int i = 0; i < sides; i++)
    {
        UInt a = first + (UInt)(i*2);
        const UInt quad[6] = { a, a + 2, a + 3, a, a + 3, a + 1 };
        for (UInt index : quad)
            indexes.push_back(index);
    }

    for (int cap = 0; cap < 2; cap++)
    {
        UInt center = (UInt)vertices.size();
        Vec3F up(0.0f, 0.0f, cap == 0 ? -1.0f : 1.0f);
        Vec3F middle = base + Vec3F(0.0f, 0.0f, cap == 0 ? 0.0f : height);
        Color4 capColor = cap == 0 ? Shade(color, 0.6f) : color;
        AddVertex(vertices, middle, up, TilePoint(look.tile, capUV.x, capUV.y), capColor);
        for (int i = 0; i < sides; i++)
        {
            float angle = Math::PI()*2.0f*(float)i/(float)sides;
            Vec3F out(std::cos(angle), std::sin(angle), 0.0f);
            AddVertex(vertices, middle + out*radius, up, TilePoint(look.tile, capUV.x + 0.02f*out.x, capUV.y), Shade(capColor, 0.9f));
        }

        for (int i = 0; i < sides; i++)
        {
            UInt a = center + 1 + (UInt)i;
            UInt b = center + 1 + (UInt)((i + 1)%sides);
            indexes.push_back(center);
            indexes.push_back(cap == 0 ? b : a);
            indexes.push_back(cap == 0 ? a : b);
        }
    }
}

void CastleGeometry::AddBall(std::vector<PieceVertex>& vertices, std::vector<UInt>& indexes, const Vec3F& center, float radius,
                             int sides, float lumps, UInt seed, const Color4& color, const Look& look)
{
    sides = Math::Max(6, sides);
    int rings = Math::Max(3, sides/2);

    // A few smooth bumps over the sphere: sums of waves along fixed directions
    float phase[6];
    for (int i = 0; i < 6; i++)
        phase[i] = (float)((seed*(2654435761u + (UInt)i*40503u)) >> 8 & 1023)/1023.0f*Math::PI()*2.0f;

    auto surface = [&](const Vec3F& dir)
    {
        float bump = std::sin(dir.x*2.3f + phase[0])*std::cos(dir.y*1.9f + phase[1]) +
            0.6f*std::sin(dir.z*3.1f + phase[2] + dir.x*1.3f) + 0.4f*std::cos(dir.y*3.7f + phase[3] + dir.z*2.1f);
        return radius*(1.0f + lumps*bump*0.33f);
    };

    UInt first = (UInt)vertices.size();
    for (int r = 0; r <= rings; r++)
    {
        float v = (float)r/(float)rings;
        float polar = Math::PI()*v;
        for (int i = 0; i <= sides; i++)
        {
            float u = (float)i/(float)sides;
            float angle = Math::PI()*2.0f*u;
            Vec3F dir(std::sin(polar)*std::cos(angle), std::sin(polar)*std::sin(angle), -std::cos(polar));
            float shade = 0.78f + 0.22f*v;
            AddVertex(vertices, center + dir*surface(dir), dir, TilePoint(look.tile, u, v), Shade(color, shade));
        }
    }

    for (int r = 0; r < rings; r++)
    {
        for (int i = 0; i < sides; i++)
        {
            UInt a = first + (UInt)(r*(sides + 1) + i);
            UInt b = a + (UInt)(sides + 1);
            const UInt quad[6] = { a, a + 1, b + 1, a, b + 1, b };
            for (UInt index : quad)
                indexes.push_back(index);
        }
    }
}
