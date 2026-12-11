#pragma once

#include "o2/Utils/Math/Vector2.h"
#include "o2/Utils/Types/CommonTypes.h"
#include "o2/Utils/Types/Containers/Vector.h"

using namespace o2;

// Glass cracking from the hit point: rays and rings, shards grow towards the edges; polygons convex, counter-clockwise
namespace CastleFracture
{
    struct Cell
    {
        Vector<Vec2F> points;
        int           ring = 0; // 0 holds the point of the hit
    };

    // Returns the doubled signed area: positive for a counter-clockwise polygon
    float DoubleArea(const Vector<Vec2F>& polygon);

    float Area(const Vector<Vec2F>& polygon);

    Vec2F Centroid(const Vector<Vec2F>& polygon);

    // Returns the convex hull of the points, counter-clockwise, without repeated points
    Vector<Vec2F> ConvexHull(const Vector<Vec2F>& points);

    // Clips a polygon by a convex counter-clockwise one
    Vector<Vec2F> Clip(const Vector<Vec2F>& subject, const Vector<Vec2F>& convex);

    // Cracks the outline from the impact: ring k at firstRing*growth^k of the farthest corner; no cells under minArea
    Vector<Cell> Radial(const Vector<Vec2F>& outline, const Vec2F& impact, int rays, int rings, UInt seed,
                        float firstRing = 0.14f, float growth = 2.1f, float minArea = 0.004f);

    // Rectangle of the half extents around zero, counter-clockwise
    Vector<Vec2F> Rectangle(const Vec2F& half);
}
