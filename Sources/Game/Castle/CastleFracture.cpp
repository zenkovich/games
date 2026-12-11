#include "o2/stdafx.h"
#include "CastleFracture.h"

#include "o2/Utils/Math/Math.h"

#include <algorithm>
#include <cmath>

namespace
{
    float Cross(const Vec2F& o, const Vec2F& a, const Vec2F& b)
    {
        return (a.x - o.x)*(b.y - o.y) - (a.y - o.y)*(b.x - o.x);
    }

    struct Random
    {
        UInt state;

        explicit Random(UInt seed): state(seed*2654435761u + 0x9E3779B9u) { if (state == 0) state = 1; }

        float Next()
        {
            state ^= state << 13;
            state ^= state >> 17;
            state ^= state << 5;
            return (float)(state & 0xFFFFFF)/(float)0x1000000;
        }
    };
}

float CastleFracture::DoubleArea(const Vector<Vec2F>& polygon)
{
    float sum = 0.0f;
    int count = polygon.Count();
    for (int i = 0; i < count; i++)
    {
        const Vec2F& a = polygon[i];
        const Vec2F& b = polygon[(i + 1)%count];
        sum += a.x*b.y - b.x*a.y;
    }

    return sum;
}

float CastleFracture::Area(const Vector<Vec2F>& polygon)
{
    return Math::Abs(DoubleArea(polygon))*0.5f;
}

Vec2F CastleFracture::Centroid(const Vector<Vec2F>& polygon)
{
    int count = polygon.Count();
    if (count == 0)
        return Vec2F();

    float doubled = DoubleArea(polygon);
    if (Math::Abs(doubled) < 1e-9f)
    {
        Vec2F mean;
        for (auto& point : polygon)
            mean += point;

        return mean/(float)count;
    }

    Vec2F sum;
    for (int i = 0; i < count; i++)
    {
        const Vec2F& a = polygon[i];
        const Vec2F& b = polygon[(i + 1)%count];
        float cross = a.x*b.y - b.x*a.y;
        sum += (a + b)*cross;
    }

    return sum/(3.0f*doubled);
}

Vector<Vec2F> CastleFracture::ConvexHull(const Vector<Vec2F>& source)
{
    Vector<Vec2F> points = source;
    std::sort(points.begin(), points.end(),
              [](const Vec2F& a, const Vec2F& b) { return a.x < b.x || (a.x == b.x && a.y < b.y); });

    Vector<Vec2F> unique;
    for (auto& point : points)
    {
        if (unique.IsEmpty() || (point - unique.Last()).SqrLength() > 1e-8f)
            unique.Add(point);
    }

    if (unique.Count() < 3)
        return unique;

    Vector<Vec2F> hull;
    hull.Resize(unique.Count()*2);
    int k = 0;
    for (int i = 0; i < unique.Count(); i++)
    {
        while (k >= 2 && Cross(hull[k - 2], hull[k - 1], unique[i]) <= 1e-9f)
            k--;

        hull[k++] = unique[i];
    }

    for (int i = unique.Count() - 2, lower = k + 1; i >= 0; i--)
    {
        while (k >= lower && Cross(hull[k - 2], hull[k - 1], unique[i]) <= 1e-9f)
            k--;

        hull[k++] = unique[i];
    }

    hull.Resize(Math::Max(0, k - 1));
    return hull;
}

Vector<Vec2F> CastleFracture::Clip(const Vector<Vec2F>& subject, const Vector<Vec2F>& convex)
{
    Vector<Vec2F> output = subject;
    int edges = convex.Count();
    for (int e = 0; e < edges && !output.IsEmpty(); e++)
    {
        const Vec2F& a = convex[e];
        const Vec2F& b = convex[(e + 1)%edges];

        Vector<Vec2F> input = output;
        output.Clear();

        int count = input.Count();
        for (int i = 0; i < count; i++)
        {
            const Vec2F& current = input[i];
            const Vec2F& previous = input[(i + count - 1)%count];
            float sideCurrent = Cross(a, b, current);
            float sidePrevious = Cross(a, b, previous);

            if (sideCurrent >= 0.0f)
            {
                if (sidePrevious < 0.0f)
                    output.Add(previous + (current - previous)*(sidePrevious/(sidePrevious - sideCurrent)));

                output.Add(current);
            }
            else if (sidePrevious >= 0.0f)
                output.Add(previous + (current - previous)*(sidePrevious/(sidePrevious - sideCurrent)));
        }
    }

    return output;
}

Vector<CastleFracture::Cell> CastleFracture::Radial(const Vector<Vec2F>& outline, const Vec2F& impact, int rays,
                                                    int rings, UInt seed, float firstRing, float growth, float minArea)
{
    Vector<Cell> cells;
    if (outline.Count() < 3)
        return cells;

    rays = Math::Clamp(rays, 3, 24);
    rings = Math::Clamp(rings, 0, 8);
    Random random(seed);

    float reach = 0.0f;
    for (auto& point : outline)
        reach = Math::Max(reach, (point - impact).Length());

    reach = Math::Max(reach, 1e-3f);

    // Ray directions with a jitter that keeps them less than half a turn apart
    Vector<Vec2F> directions;
    float start = random.Next()*Math::PI()*2.0f;
    for (int k = 0; k < rays; k++)
    {
        float angle = start + Math::PI()*2.0f*((float)k + (random.Next() - 0.5f)*0.5f)/(float)rays;
        directions.Add(Vec2F(std::cos(angle), std::sin(angle)));
    }

    // Radii of the rings along every ray: the first one at the impact itself, the last one past the outline
    int levels = rings + 2;
    Vector<float> radii;
    radii.Resize(levels*rays);
    for (int k = 0; k < rays; k++)
    {
        radii[k] = 0.0f;
        float radius = reach*firstRing;
        for (int j = 1; j <= rings; j++)
        {
            radii[j*rays + k] = radius*(0.82f + 0.36f*random.Next());
            radius *= growth;
        }

        radii[(levels - 1)*rays + k] = reach*4.0f;
    }

    auto point = [&](int level, int ray)
    {
        int k = ray%rays;
        return impact + directions[k]*radii[level*rays + k];
    };

    float outlineArea = Area(outline);
    for (int j = 0; j + 1 < levels; j++)
    {
        for (int k = 0; k < rays; k++)
        {
            Vector<Vec2F> cell;
            if (j == 0)
            {
                cell.Add(impact);
                cell.Add(point(1, k));
                cell.Add(point(1, k + 1));
            }
            else
            {
                cell.Add(point(j, k));
                cell.Add(point(j + 1, k));
                cell.Add(point(j + 1, k + 1));
                cell.Add(point(j, k + 1));
            }

            Vector<Vec2F> clipped = ConvexHull(Clip(cell, outline));
            if (clipped.Count() < 3 || Area(clipped) < outlineArea*minArea)
                continue;

            Cell result;
            result.points = clipped;
            result.ring = j;
            cells.Add(result);
        }
    }

    return cells;
}

Vector<Vec2F> CastleFracture::Rectangle(const Vec2F& half)
{
    Vector<Vec2F> result;
    result.Add(Vec2F(-half.x, -half.y));
    result.Add(Vec2F(half.x, -half.y));
    result.Add(Vec2F(half.x, half.y));
    result.Add(Vec2F(-half.x, half.y));
    return result;
}
