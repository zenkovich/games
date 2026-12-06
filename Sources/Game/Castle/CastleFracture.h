#pragma once

#include "o2/Utils/Math/Vector2.h"
#include "o2/Utils/Types/CommonTypes.h"
#include "o2/Utils/Types/Containers/Vector.h"

using namespace o2;

// How a pane of glass cracks from the point it was hit at: rays run out of the point and rings go around it,
// so the shards are small near the point and grow towards the edges. All of it in the plane of the pane;
// polygons are convex and counter-clockwise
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

    // Cracks the convex outline from the impact: rays out of it and rings around it, the first ring at
    // firstRing of the farthest corner and every next one growth times farther. Cells thinner than
    // minArea of the outline are dropped. Deterministic for a seed
    Vector<Cell> Radial(const Vector<Vec2F>& outline, const Vec2F& impact, int rays, int rings, UInt seed,
                        float firstRing = 0.14f, float growth = 2.1f, float minArea = 0.004f);

    // Rectangle of the half extents around zero, counter-clockwise
    Vector<Vec2F> Rectangle(const Vec2F& half);
}
