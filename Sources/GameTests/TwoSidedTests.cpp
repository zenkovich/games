#include "o2/stdafx.h"
#include <gtest/gtest.h>

#include "Castle/CastleGeometry.h"
#include "Render/TwoSided.h"

#include <cmath>
#include <functional>
#include <tuple>

using namespace o2;

namespace
{
    struct Point
    {
        float p[3];
    };

    const float* PointPosition(const Point& point)
    {
        return point.p;
    }

    void AddCube(std::vector<Point>& points, std::vector<UInt>& indexes, float x)
    {
        UInt base = (UInt)points.size();
        for (int i = 0; i < 8; i++)
            points.push_back({ { x + (float)(i & 1), (float)((i >> 1) & 1), (float)((i >> 2) & 1) } });

        const UInt faces[6][4] = { { 0, 2, 3, 1 }, { 4, 5, 7, 6 }, { 0, 1, 5, 4 }, { 2, 6, 7, 3 }, { 0, 4, 6, 2 },
                                   { 1, 3, 7, 5 } };
        for (auto& face : faces)
        {
            for (UInt k : { 0u, 1u, 2u, 0u, 2u, 3u })
                indexes.push_back(base + face[k]);
        }
    }

    int CountOpen(const std::vector<bool>& open)
    {
        int count = 0;
        for (bool value : open)
            count += value ? 1 : 0;

        return count;
    }
}

TEST(TwoSided, ClosedCubeStaysOneSided)
{
    std::vector<Point> points;
    std::vector<UInt> indexes;
    AddCube(points, indexes, 0.0f);

    EXPECT_EQ(TwoSided::AddBackFaces(points, indexes, 0, PointPosition), 0u);
    EXPECT_EQ(indexes.size(), 36u);
}

TEST(TwoSided, CardGetsBackFaces)
{
    std::vector<Point> points = { { { 0, 0, 0 } }, { { 1, 0, 0 } }, { { 1, 1, 0 } }, { { 0, 1, 0 } } };
    std::vector<UInt> indexes = { 0, 1, 2, 0, 2, 3 };

    EXPECT_EQ(TwoSided::AddBackFaces(points, indexes, 0, PointPosition), 2u);
    std::vector<UInt> expected = { 0, 1, 2, 0, 2, 1, 0, 2, 3, 0, 3, 2 };
    EXPECT_EQ(indexes, expected);
}

TEST(TwoSided, OnlyTheOpenPartGetsBackFaces)
{
    std::vector<Point> points;
    std::vector<UInt> indexes;
    AddCube(points, indexes, 0.0f);
    UInt base = (UInt)points.size();
    points.push_back({ { 5, 0, 0 } });
    points.push_back({ { 6, 0, 0 } });
    points.push_back({ { 6, 1, 0 } });
    indexes.insert(indexes.end(), { base, base + 1, base + 2 });
    AddCube(points, indexes, 10.0f);

    std::vector<bool> open = TwoSided::FindOpen(points, indexes, 0, PointPosition);
    EXPECT_EQ(CountOpen(open), 1);
    EXPECT_TRUE(open[12]);
}

TEST(TwoSided, SplitCornersStillMeet)
{
    // Every face with its own four corners, as the flat shaded models have them
    std::vector<Point> shared;
    std::vector<UInt> sharedIndexes;
    AddCube(shared, sharedIndexes, 0.0f);

    std::vector<Point> points;
    std::vector<UInt> indexes;
    for (UInt index : sharedIndexes)
    {
        indexes.push_back((UInt)points.size());
        points.push_back(shared[index]);
    }

    EXPECT_EQ(CountOpen(TwoSided::FindOpen(points, indexes, 0, PointPosition)), 0);
}

TEST(TwoSided, TurnedTriangleOpensThePart)
{
    std::vector<Point> points;
    std::vector<UInt> indexes;
    AddCube(points, indexes, 0.0f);
    std::swap(indexes[1], indexes[2]);

    EXPECT_EQ(CountOpen(TwoSided::FindOpen(points, indexes, 0, PointPosition)), 12);
}

TEST(TwoSided, StartsFromTheFirstIndex)
{
    std::vector<Point> points = { { { 0, 0, 0 } }, { { 1, 0, 0 } }, { { 1, 1, 0 } } };
    std::vector<UInt> indexes = { 0, 1, 2 };
    AddCube(points, indexes, 3.0f);

    EXPECT_EQ(TwoSided::AddBackFaces(points, indexes, 3, PointPosition), 0u);
    EXPECT_EQ(indexes.size(), 39u);
}

// Pieces are drawn back-face culled: every shape faces its normals and is closed (round seams, splinter bases excepted)
TEST(TwoSided, CastleShapesFaceOut)
{
    CastleGeometry::Look look;
    look.tile = RectF(0.0f, 0.0f, 1.0f, 1.0f);
    Color4 color(200, 180, 160, 255);
    Vector<Vec3F> square = { Vec3F(0, 0, 0), Vec3F(100, 0, 0), Vec3F(100, 100, 0), Vec3F(0, 100, 0),
                             Vec3F(0, 0, 80), Vec3F(100, 0, 80), Vec3F(100, 100, 80), Vec3F(0, 100, 80) };
    Vector<Vec3F> spike = { Vec3F(0, 0, 0), Vec3F(100, 0, 0), Vec3F(100, 100, 0), Vec3F(0, 100, 0),
                            Vec3F(50, 50, 90), Vec3F(50, 50, 90), Vec3F(50, 50, 90), Vec3F(50, 50, 90) };
    Vector<Vec3F> slab = { Vec3F(0, 0, 0), Vec3F(100, 0, 0), Vec3F(100, 0, 100), Vec3F(0, 0, 100) };
    Vector<Vec2F> shard = { Vec2F(0, 0), Vec2F(40, 0), Vec2F(30, 30), Vec2F(0, 20) };

    typedef std::function<void(std::vector<PieceVertex>&, std::vector<UInt>&)> Make;
    std::vector<std::tuple<String, Make, bool>> shapes = {
        { "box", [&](auto& v, auto& i)
                 { CastleGeometry::AddBox(v, i, Vec3F(0, 0, 0), Vec3F(100, 30, 50), color, look); }, true },
        { "prism", [&](auto& v, auto& i) { CastleGeometry::AddPrism(v, i, square, color, look, 100.0f); }, true },
        { "spike", [&](auto& v, auto& i) { CastleGeometry::AddPrism(v, i, spike, color, look, 100.0f); }, true },
        { "block", [&](auto& v, auto& i)
                   { CastleGeometry::AddBlock(v, i, square, Vec3F(0, -1, 0), 3.0f, color, look); }, true },
        { "slab", [&](auto& v, auto& i) { CastleGeometry::AddSlab(v, i, slab, 8.0f, color, look, 100.0f); }, true },
        { "profile", [&](auto& v, auto& i)
                     { CastleGeometry::AddProfile(v, i, Vec3F(0, 0, 0), Vec3F(200, 20, 30), 2, 0, color,
                                                  look); }, true },
        { "shard", [&](auto& v, auto& i)
                   { CastleGeometry::AddShard(v, i, shard, Vec2F(), Vec3F(1, 0, 0), Vec3F(0, 0, 1), 2.0f,
                                              Vec2F(50, 50), color, look); }, true },
        { "cylinder", [&](auto& v, auto& i)
                      { CastleGeometry::AddCylinder(v, i, Vec3F(0, 0, 0), 30.0f, 80.0f, 12, color, look); }, true },
        { "ball", [&](auto& v, auto& i)
                  { CastleGeometry::AddBall(v, i, Vec3F(0, 0, 0), 30.0f, 10, 0.3f, 7, color, look); }, true },
        { "pointed", [&](auto& v, auto& i)
                     { CastleGeometry::AddPointedTop(v, i, Vec3F(0, 0, 0), Vec3F(100, 30, 50), 40.0f, color,
                                                     look); }, false },
        { "splinters", [&](auto& v, auto& i)
                       { CastleGeometry::AddSplinters(v, i, Vec3F(50, 10, 10), 0, 1.0f, 6, color, look); }, false },
    };

    for (auto& shape : shapes)
    {
        std::vector<PieceVertex> vertices;
        std::vector<UInt> indexes;
        std::get<1>(shape)(vertices, indexes);
        const String& name = std::get<0>(shape);
        ASSERT_FALSE(indexes.empty()) << name;

        int inward = 0;
        for (size_t t = 0; t + 2 < indexes.size(); t += 3)
        {
            const PieceVertex& a = vertices[indexes[t]];
            const PieceVertex& b = vertices[indexes[t + 1]];
            const PieceVertex& c = vertices[indexes[t + 2]];
            Vec3F face = (b.position - a.position).Cross(c.position - a.position);
            if (face.SqrLength() < 1e-6f)
                continue;

            for (const PieceVertex* corner : { &a, &b, &c })
                inward += face.Dot(corner->normal) <= 0.0f ? 1 : 0;
        }

        EXPECT_EQ(inward, 0) << name;
        if (!std::get<2>(shape))
            continue;

        std::vector<Point> points;
        for (auto& vertex : vertices)
        {
            points.push_back({ { std::round(vertex.position.x*100.0f), std::round(vertex.position.y*100.0f),
                                 std::round(vertex.position.z*100.0f) } });
        }

        EXPECT_EQ(CountOpen(TwoSided::FindOpen(points, indexes, 0, PointPosition)), 0) << name;
    }
}
