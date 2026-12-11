#include "o2/stdafx.h"
#include "CastleArchitect.h"

#include "Castle/CastleArchitectDetail.h"
#include "o2/Utils/Math/Math.h"

#include <algorithm>
#include <cmath>

using namespace CastleArchitectDetail;

namespace
{
    // Moves every edge of a convex counter-clockwise polygon in by the distance
    Vector<Vec2F> InsetPolygon(const Vector<Vec2F>& polygon, float distance)
    {
        int count = polygon.Count();
        Vector<Vec2F> result;
        for (int i = 0; i < count; i++)
        {
            Vec2F prev = polygon[(i + count - 1)%count];
            Vec2F point = polygon[i];
            Vec2F next = polygon[(i + 1)%count];
            Vec2F edgeA = (point - prev).Normalized();
            Vec2F edgeB = (next - point).Normalized();
            Vec2F outA(edgeA.y, -edgeA.x);
            Vec2F outB(edgeB.y, -edgeB.x);
            float cosine = outA.x*outB.x + outA.y*outB.y;
            result.Add(point - (outA + outB)*(distance/Math::Max(1.0f + cosine, 0.05f)));
        }

        return result;
    }

    Vec2F Centroid(const Vector<Vec2F>& polygon)
    {
        Vec2F center;
        for (auto& point : polygon)
            center += point*(1.0f/(float)polygon.Count());

        return center;
    }
}

float CastleArchitect::Ring::Slope() const
{
    return std::tan(Math::PI()/(float)sides);
}

Vec2F CastleArchitect::Ring::Normal(int side) const
{
    float angle = -Math::PI()*0.5f + Math::PI()*2.0f*(float)(((side%sides) + sides)%sides)/(float)sides;
    return Vec2F(std::cos(angle), std::sin(angle));
}

Vec2F CastleArchitect::Ring::Tangent(int side) const
{
    Vec2F normal = Normal(side);
    return Vec2F(-normal.y, normal.x);
}

Vec2F CastleArchitect::Ring::Corner(int corner, float at) const
{
    float angle = -Math::PI()*0.5f + Math::PI()*2.0f*((float)(((corner%sides) + sides)%sides) + 0.5f)/(float)sides;
    float radius = at/std::cos(Math::PI()/(float)sides);
    return center + Vec2F(std::cos(angle), std::sin(angle))*radius;
}

Vec2F CastleArchitect::Ring::At(int side, float along, float at) const
{
    return center + Normal(side)*at + Tangent(side)*along;
}

Vector<Vec2F> CastleArchitect::Ring::Outline(float at) const
{
    Vector<Vec2F> result;
    for (int i = 0; i < sides; i++)
        result.Add(Corner(i, at));

    return result;
}

bool CastleArchitect::Ring::Contains(const Vec2F& point, float at) const
{
    for (int i = 0; i < sides; i++)
    {
        Vec2F normal = Normal(i);
        if (normal.x*(point.x - center.x) + normal.y*(point.y - center.y) > at)
            return false;
    }

    return true;
}

CastleArchitect::Ring CastleArchitect::MakeRing(const TowerPlan& plan) const
{
    Ring ring;
    ring.center = Vec2F((float)plan.x0 + (float)plan.sx*0.5f, (float)plan.y0 + (float)plan.sy*0.5f);
    ring.sides = Math::Max(3, plan.sides);
    ring.apothem = (float)plan.sx*0.5f;
    return ring;
}

void CastleArchitect::EmitRingTower(const TowerPlan& tower)
{
    Ring base = MakeRing(tower);
    int tiersCount = 0;
    for (int i = 0; i < tower.tiers.Count() && base.apothem - (float)i >= 2.0f; i++)
        tiersCount++;

    mBands = mPlan.iron > 0.0f && Chance(mPlan.iron);

    float z = 0.0f;
    int support = -1;
    for (int i = 0; i < tiersCount; i++)
    {
        Ring ring = base;
        ring.apothem -= (float)i;
        int courses = tower.tiers[i];
        bool door = tower.door && i == 0;
        Vector<RingOpening> openings = MakeRingOpenings(tower, ring, courses, door);

        Vector<RingStone> stones;
        EmitRing(ring, z, courses, openings, i == 0, true, stones);
        EmitRingGlass(ring, openings, z);
        if (door && !openings.IsEmpty() && openings[0].side == 0 && openings[0].k0 == 0)
            EmitRingDoor(ring, openings[0], Chance(mPlan.iron) ? M::Iron : M::Planks);

        if (support >= 0)
        {
            std::vector<bool> tied((size_t)stones.Count(), false);
            TieStones(stones, tied, support, z - kPlate, z + 0.5f, nullptr, mSettings.tieSpacing);
        }

        int plate = EmitRingFrame(ring, z, courses, tower.storey, support, stones);
        z += (float)courses;

        if (i + 1 < tiersCount)
        {
            // The cap lies on the walls of this tier and carries the narrower tier above
            int cap = AddFloor(ring.Outline(ring.apothem - kMortar*0.5f), z, kPlate, 1, 3.0f);
            AddJoint(cap, plate, Vec3F(ring.center.x, ring.center.y, z), 1.5f);

            std::vector<bool> tied((size_t)stones.Count(), false);
            TieStones(stones, tied, cap, z - 0.5f, z + kPlate, nullptr, mSettings.tieSpacing);
            support = cap;
            z += kPlate;
        }
        else
            EmitRingTop(tower, ring, z, plate, stones);
    }

    mBands = false;
}

void CastleArchitect::EmitRingHouse(const TowerPlan& house)
{
    Ring ring = MakeRing(house);
    int courses = house.tiers[0];
    Vector<RingOpening> openings = MakeRingOpenings(house, ring, courses, true);

    Vector<RingStone> stones;
    EmitRing(ring, 0.0f, courses, openings, true, true, stones);
    EmitRingGlass(ring, openings, 0.0f);
    if (!openings.IsEmpty() && openings[0].side == 0 && openings[0].k0 == 0)
        EmitRingDoor(ring, openings[0], M::Planks);

    int plate = EmitRingFrame(ring, 0.0f, courses, house.storey, -1, stones);
    EmitRingRoof(ring, (float)courses, plate, house.flag, true);
}

void CastleArchitect::EmitRingPlankHouse(const TowerPlan& house)
{
    const float depth = 0.36f; // Thickness of a board
    const float post = 0.6f;   // How deep a corner post reaches in

    // With many sides the posts are whole, a board is nailed at one end by turns, and a drum has wider boards
    Ring ring = MakeRing(house);
    int sides = ring.sides;
    bool many = sides >= 8;
    float board = sides >= 10 ? 0.6f : 0.5f;
    float outer = ring.apothem;
    float height = (float)house.tiers[0]*0.8f;
    int rows = Math::Max(4, (int)(height/board));
    height = (float)rows*board;
    bool halves = height >= kBendLength && !many;

    Vector<int> lower, upper;
    Vector<Vec2F> middles;
    for (int corner = 0; corner < sides; corner++)
    {
        Vec2F inner = ring.Corner(corner, outer - post);
        Vector<Vec2F> kite;
        kite.Add(inner);
        kite.Add(inner + ring.Normal(corner)*post);
        kite.Add(ring.Corner(corner, outer));
        kite.Add(inner + ring.Normal(corner + 1)*post);

        int a = AddUpright(kite, halves ? kMortar*0.25f : 0.0f, halves ? height*0.5f - kMortar*0.5f : height,
                           Kind::Wood, M::Timber, 0, 1.2f);
        int b = halves ? AddUpright(kite, height*0.5f + kMortar*0.25f, height*0.5f - kMortar*0.5f, Kind::Wood,
                                    M::Timber, 0, 1.2f) : a;
        Vec2F middle = Centroid(kite);
        if (halves)
            AddJoint(a, b, Vec3F(middle.x, middle.y, height*0.5f), 1.2f, JointKind::Bend);

        AddJoint(a, -1, Vec3F(middle.x, middle.y, 0.0f), 1.5f);
        lower.Add(a);
        upper.Add(b);
        middles.Add(middle);
    }

    // The front gets a door in the middle, the sides looking ahead a window each
    float span = (outer - post)*ring.Slope();
    float doorHalf = Math::Min(0.75f, span - 0.3f);
    bool door = doorHalf >= 0.45f;
    int doorRows = Math::Min(rows - 2, 6);
    int windowFrom = Math::Max(2, rows/2 - 1);
    int windowTo = Math::Min(rows - 2, windowFrom + 3);
    float windowHalf = Math::Min(0.7f, span - 0.5f);

    for (int side = 0; side < sides; side++)
    {
        bool window = side != 0 && ring.Normal(side).y < 0.3f && windowHalf >= 0.4f && windowTo > windowFrom;
        for (int row = 0; row < rows; row++)
        {
            float z = (float)row*board;
            Vector<Vec2F> spans;
            if (side == 0 && door && row < doorRows)
            {
                spans.Add(Vec2F(-span, -doorHalf));
                spans.Add(Vec2F(doorHalf, span));
            }
            else if (window && row >= windowFrom && row < windowTo)
            {
                spans.Add(Vec2F(-span, -windowHalf));
                spans.Add(Vec2F(windowHalf, span));
            }
            else
                spans.Add(Vec2F(-span, span));

            for (auto& run : spans)
            {
                float length = run.y - run.x;
                if (length < 0.3f)
                    continue;

                // Long rows are made of two boards meeting at a random place
                Vector<float> cuts;
                cuts.Add(run.x);
                if (length > 4.5f)
                    cuts.Add(run.x + length*(0.35f + 0.3f*Unit()));

                cuts.Add(run.y);

                for (int k = 0; k + 1 < cuts.Count(); k++)
                {
                    float from = cuts[k];
                    float to = cuts[k + 1];
                    int piece = AddRingBlock(ring, side, from, to, false, false, outer - depth - kMortar, outer,
                                             z + kMortar*0.5f, board - kMortar, kMortar, Kind::Wood, M::Planks,
                                             row%2 == 0 ? 1 : 3, 0.6f + 0.1f*(to - from - kMortar));
                    mOut->pieces[piece].outward = Vec3F();
                    mStageBricks++;

                    // Nailed to the posts it touches
                    for (int end = 0; end < 2; end++)
                    {
                        float along = end == 0 ? from : to;
                        if (Math::Abs(along - (end == 0 ? -span : span)) > 1e-3f ||
                            (many && run.y - run.x > 2.0f*span - 1e-3f && (row + side + end)%2 == 1))
                            continue;

                        int corner = ((end == 0 ? side - 1 : side) + sides)%sides;
                        Vec2F at = ring.At(side, along, outer - depth*0.5f);
                        Vec3F anchor(at.x, at.y, z + board*0.5f);
                        AddJoint(piece, halves && anchor.z > height*0.5f ? upper[corner] : lower[corner], anchor, 0.9f,
                                 JointKind::Tie);
                    }
                }
            }
        }

        if (window)
        {
            float middle = outer - (depth + kMortar)*0.5f;
            int glass = AddRingBlock(ring, side, -windowHalf + 0.02f, windowHalf - 0.02f, false, false, middle - 0.05f,
                                     middle + 0.05f, (float)windowFrom*board + 0.03f,
                                     (float)(windowTo - windowFrom)*board - 0.06f, 0.0f, Kind::Glass, M::Glass, 0,
                                     1.0f);
            mOut->pieces[glass].outward = Vec3F();
            TieToNeighbours(glass, 2, 0.6f);
        }
    }

    if (door)
    {
        Vec2F at = ring.At(0, 0.0f, outer - 0.3f);
        int leaf = AddPiece(Kind::Door, M::Planks, Vec3F(at.x, at.y, (float)doorRows*board*0.5f),
                            Vec3F(doorHalf*2.0f - 0.06f, 0.25f, (float)doorRows*board - 0.06f), 0);
        AddJoint(leaf, -1, Vec3F(at.x, at.y, 0.0f), 0.5f);
    }

    // A floor of planks over the walls, nailed to the posts
    float top = height;
    int plate = AddFloor(ring.Outline(outer - kMortar*0.5f), top, kPlate, 1, 2.0f);
    for (int corner = 0; corner < sides; corner++)
        AddJoint(plate, upper[corner], Vec3F(middles[corner].x, middles[corner].y, top), 1.0f);

    top += kPlate;
    // A tall cabin is a tower of boards: its roof is a tower's, not a house's low one
    EmitRingRoof(ring, top, plate, house.flag, mPlan.height < 1.4f);
}

Vector<CastleArchitect::RingOpening> CastleArchitect::MakeRingOpenings(const TowerPlan& tower, const Ring& ring,
                                                                       int courses, bool door)
{
    const float jamb = 0.45f;
    Vector<RingOpening> result;
    float core = (ring.apothem - 1.0f)*ring.Slope()*2.0f;

    bool hasDoor = false;
    if (door && courses >= 5)
    {
        float width = core >= 2.0f + 2.0f*jamb && ring.apothem >= 3.5f ? 2.0f : Math::Min(1.0f, core - 2.0f*jamb);
        if (width >= 0.7f)
        {
            RingOpening opening;
            opening.a0 = -width*0.5f;
            opening.a1 = width*0.5f;
            opening.k0 = 0;
            opening.k1 = 3;
            result.Add(opening);
            hasDoor = true;
        }
    }

    int base = 0;
    int remaining = courses;
    int storeyIndex = 0;
    while (remaining > 0)
    {
        int height = tower.storey;
        if (remaining - height < 3)
            height = remaining;

        for (int side = 0; side < ring.sides; side++)
        {
            float chance = (ring.Normal(side).y > 0.5f ? tower.windows*0.5f : tower.windows)*4.0f/(float)ring.sides;
            bool wanted = Chance(chance);
            bool wide = Chance(0.5f);
            if (!wanted || height < 4 || (side == 0 && storeyIndex == 0 && hasDoor))
                continue;

            // Narrow enough for the lintel to bear on masonry at both ends
            float width = wide && core - 1.4f >= 1.8f ? 1.4f : Math::Min(1.0f, core - 2.0f*jamb);
            if (width < 0.6f)
                continue;

            RingOpening opening;
            opening.side = side;
            opening.a0 = -width*0.5f;
            opening.a1 = width*0.5f;
            opening.k0 = base + (height >= 5 ? 2 : 1);
            opening.k1 = opening.k0 + 2;
            if (opening.k1 > courses - 1)
                continue;

            result.Add(opening);
        }

        base += height;
        remaining -= height;
        storeyIndex++;
    }

    return result;
}

void CastleArchitect::EmitRing(const Ring& ring, float z0, int courses, const Vector<RingOpening>& openings,
                               bool plinth, bool cornice, Vector<RingStone>& stones)
{
    struct Span
    {
        float from = 0.0f;
        float to = 0.0f;
        bool  lintel = false;
        bool  jambStart = false;
        bool  jambEnd = false;
    };

    int sides = ring.sides;
    float inner = ring.apothem - 1.0f;
    float slope = ring.Slope();
    float core = inner*slope;
    int firstStone = stones.Count();

    Vector<Vector<float>> joints;
    joints.Resize(sides);

    for (int k = 0; k < courses; k++)
    {
        float z = z0 + (float)k;
        int look = (plinth && k == 0 ? kPlinth : 0) | (cornice && k == courses - 1 ? kCornice : 0);
        auto owner = [&](int corner)
        {
            corner = (corner + sides)%sides;
            return (k + corner)%2 == 0 ? corner : (corner + 1)%sides;
        };

        for (int side = 0; side < sides; side++)
        {
            bool wedgeStart = owner(side - 1) == side;
            bool wedgeEnd = owner(side) == side;

            Vector<Span> spans;
            Span whole;
            whole.from = -core;
            whole.to = core;
            spans.Add(whole);

            auto carve = [&](float c0, float c1, bool lintel)
            {
                Vector<Span> next;
                for (auto& span : spans)
                {
                    if (span.lintel || span.to <= c0 + 1e-4f || span.from >= c1 - 1e-4f)
                    {
                        next.Add(span);
                        continue;
                    }

                    if (c0 - span.from > 1e-4f)
                    {
                        Span part = span;
                        part.to = c0;
                        part.jambEnd = !lintel;
                        next.Add(part);
                    }

                    if (span.to - c1 > 1e-4f)
                    {
                        Span part = span;
                        part.from = c1;
                        part.jambStart = !lintel;
                        next.Add(part);
                    }
                }

                if (lintel)
                {
                    Span part;
                    part.from = c0;
                    part.to = c1;
                    part.lintel = true;
                    next.Add(part);
                }

                std::sort(next.begin(), next.end(), [](const Span& a, const Span& b) { return a.from < b.from; });
                spans = next;
            };

            for (auto& opening : openings)
            {
                if (opening.side != side)
                    continue;

                if (k >= opening.k0 && k < opening.k1)
                    carve(opening.a0, opening.a1, false);
                else if (k == opening.k1)
                {
                    // A timber lintel bridges the opening and bears half a unit on each jamb, all of a short one
                    float before = opening.a0 + core;
                    float after = core - opening.a1;
                    float bearStart = before - 0.5f >= 0.4f ? 0.5f : before;
                    float bearEnd = after - 0.5f >= 0.4f ? 0.5f : after;
                    carve(opening.a0 - bearStart, opening.a1 + bearEnd, true);
                }
            }

            Vector<float> cuts;
            for (auto& span : spans)
            {
                bool atStart = wedgeStart && span.from <= -core + 1e-4f;
                bool atEnd = wedgeEnd && span.to >= core - 1e-4f;

                RingStone stone;
                stone.side = side;
                stone.course = k;
                stone.z0 = z;
                stone.z1 = z + 1.0f;

                if (span.lintel)
                {
                    stone.piece = AddRingBlock(ring, side, span.from, span.to, atStart, atEnd, inner, ring.apothem, z,
                                               1.0f, kMortar, Kind::Wood, M::Timber, 2, 1.5f);
                    mOut->pieces[stone.piece].outward = Vec3F();
                    stone.from = span.from;
                    stone.to = span.to;
                    stone.innerA = ring.At(side, span.from, inner);
                    stone.innerB = ring.At(side, span.to, inner);
                    stone.lintel = true;
                    stones.Add(stone);
                    continue;
                }

                // Of a few random splits the one whose joints fall least on the joints of the course below
                float length = span.to - span.from;
                float reach = length + (atStart ? slope*2.0f : 0.0f) + (atEnd ? slope*2.0f : 0.0f);
                int count = Math::Min(Math::Max(1, Math::RoundToInt(reach/2.6f)), Math::Max(1, (int)(length/0.8f)));
                Vector<float> edges;
                edges.Add(span.from);
                if (count > 1)
                {
                    Vector<float> best;
                    int bestCost = 1000000;
                    for (int attempt = 0; attempt < 4; attempt++)
                    {
                        Vector<float> trial;
                        int cost = 0;
                        for (int j = 1; j < count; j++)
                        {
                            float at = span.from + length*((float)j + (Unit() - 0.5f)*0.5f)/(float)count;
                            trial.Add(at);
                            for (float below : joints[side])
                                cost += Math::Abs(at - below) < 0.35f ? 1 : 0;
                        }

                        if (cost < bestCost)
                        {
                            bestCost = cost;
                            best = trial;
                        }
                    }

                    for (float at : best)
                        edges.Add(at);
                }

                edges.Add(span.to);

                for (int b = 0; b + 1 < edges.Count(); b++)
                {
                    bool first = b == 0;
                    bool last = b + 2 == edges.Count();
                    bool start = first && atStart;
                    bool end = last && atEnd;
                    int brickLook = look | (start || end ? kQuoin : 0) |
                                    ((first && span.jambStart) || (last && span.jambEnd) ? kJamb : 0);

                    stone.piece = AddRingBrick(ring, side, edges[b], edges[b + 1], start, end, z, brickLook);
                    stone.from = edges[b];
                    stone.to = edges[b + 1];
                    stone.innerA = ring.At(side, edges[b], inner);
                    stone.innerB = ring.At(side, edges[b + 1], inner);
                    stones.Add(stone);

                    if (!last)
                        cuts.Add(edges[b + 1]);
                }
            }

            joints[side] = cuts;
        }
    }

    // The lintels are tied to the masonry they bear on and that bears on them
    if (mSettings.tieSpacing <= 0.0f)
        return;

    for (int i = firstStone; i < stones.Count(); i++)
    {
        if (!stones[i].lintel)
            continue;

        const RingStone& lintel = stones[i];
        Vector<Vec3F> anchors;
        for (int j = firstStone; j < stones.Count(); j++)
        {
            const RingStone& stone = stones[j];
            if (stone.lintel || stone.side != lintel.side || Math::Abs(stone.course - lintel.course) != 1)
                continue;

            float from = Math::Max(stone.from, lintel.from);
            float to = Math::Min(stone.to, lintel.to);
            if (to - from < 0.2f)
                continue;

            Vec2F at = ring.At(lintel.side, (from + to)*0.5f, inner + 0.5f);
            Vec3F anchor(at.x, at.y, stone.course > lintel.course ? lintel.z1 : lintel.z0);
            bool crowded = false;
            for (auto& other : anchors)
                crowded = crowded || Length(other - anchor) < mSettings.tieSpacing*0.5f;

            if (crowded)
                continue;

            anchors.Add(anchor);
            AddJoint(stone.piece, lintel.piece, anchor, 1.0f, JointKind::Tie);
            mOut->ties++;
        }
    }
}

void CastleArchitect::EmitRingDoor(const Ring& ring, const RingOpening& door, int material)
{
    float width = door.a1 - door.a0;
    float height = (float)door.k1 - 0.06f;
    Vec2F at = ring.At(door.side, (door.a0 + door.a1)*0.5f, ring.apothem - 0.5f);
    int leaf = AddRingBlock(ring, door.side, door.a0 + 0.03f, door.a1 - 0.03f, false, false, ring.apothem - 0.65f,
                            ring.apothem - 0.35f, 0.0f, height, 0.0f, Kind::Door, material, 0, 1.0f);
    mOut->pieces[leaf].outward = Vec3F();
    AddJoint(leaf, -1, Vec3F(at.x, at.y, 0.0f), 0.5f);
}

void CastleArchitect::EmitRingGlass(const Ring& ring, const Vector<RingOpening>& openings, float z0)
{
    for (auto& opening : openings)
    {
        if (opening.k0 == 0 || !Chance(mPlan.glass))
            continue;

        float middle = ring.apothem - 0.5f;
        float height = (float)(opening.k1 - opening.k0) - 0.04f;
        int pane = AddRingBlock(ring, opening.side, opening.a0 + 0.03f, opening.a1 - 0.03f, false, false,
                                middle - 0.06f, middle + 0.06f, z0 + (float)opening.k0 + 0.02f, height, kMortar,
                                Kind::Glass, M::Glass, 0, 1.0f);
        mOut->pieces[pane].outward = Vec3F();
        TieToNeighbours(pane, 2, 0.6f);
    }
}

int CastleArchitect::EmitRingFrame(const Ring& ring, float z0, int courses, int storey, int support,
                                   const Vector<RingStone>& stones)
{
    float inner = ring.apothem - 1.0f;
    float half = 1e9f;
    for (int side = 0; side < ring.sides; side++)
    {
        Vec2F normal = ring.Normal(side);
        if (normal.x + normal.y > 0.01f)
            half = Math::Min(half, (inner - kGap)/(normal.x + normal.y));
    }

    Vector<Vec2F> floor = ring.Outline(inner - kGap);
    int first = mOut->pieces.Count();
    float z = z0;
    int remaining = courses;
    while (remaining > 0)
    {
        int height = storey;
        if (remaining - height < 3)
            height = remaining;

        support = EmitStorey(ring.center.x - half, ring.center.y - half, ring.center.x + half, ring.center.y + half, z,
                             (float)height, support, &floor);
        z += (float)height;
        remaining -= height;
    }

    std::vector<bool> tied((size_t)stones.Count(), false);
    for (int w = first; w < mOut->pieces.Count(); w++)
    {
        const CastlePieceDef& wood = mOut->pieces[w];
        if (wood.kind != Kind::Wood)
            continue;

        if (wood.shape == Shape::Prism)
            TieStones(stones, tied, w, wood.position.z, wood.position.z + wood.size.z, nullptr, mSettings.tieSpacing);
        else if (wood.size.z > wood.size.x*2.0f)
        {
            Vec2F post(wood.position.x, wood.position.y);
            TieStones(stones, tied, w, wood.position.z - wood.size.z*0.5f, wood.position.z + wood.size.z*0.5f, &post,
                      mSettings.tieSpacing);
        }
    }

    return support;
}

void CastleArchitect::EmitRingTop(const TowerPlan& tower, const Ring& ring, float z, int plate,
                                  const Vector<RingStone>& stones)
{
    float cx = ring.center.x;
    float cy = ring.center.y;
    Vec3F spot(cx + (ring.apothem - 1.0f)*0.5f, cy, z);

    if (tower.top == Top::Battlements || tower.top == Top::Gable || (tower.top == Top::Overhang && tower.tight))
    {
        EmitRingMerlons(ring, z);
        if (tower.flag)
            EmitFlag(cx, cy, z, plate);

        mTops.Add(spot);
    }
    else if (tower.top == Top::Overhang)
    {
        // A wider crown stands on the rim of a cap that overhangs the walls
        Ring crown = ring;
        crown.apothem += 1.0f;
        int cap = AddFloor(crown.Outline(crown.apothem - kMortar*0.5f), z, kPlate, 1, 3.0f);
        AddJoint(cap, plate, Vec3F(cx, cy, z), 1.5f);

        std::vector<bool> tied((size_t)stones.Count(), false);
        TieStones(stones, tied, cap, z - 0.5f, z + kPlate, nullptr, mSettings.tieSpacing);

        float top = z + kPlate;
        Vector<RingStone> crownStones;
        EmitRing(crown, top, 2, Vector<RingOpening>(), false, true, crownStones);
        std::vector<bool> crownTied((size_t)crownStones.Count(), false);
        TieStones(crownStones, crownTied, cap, z, top + 0.5f, nullptr, mSettings.tieSpacing);
        EmitRingMerlons(crown, top + 2.0f);

        if (tower.flag)
            EmitFlag(cx, cy, top, cap);

        spot.z = top;
        mTops.Add(spot);
    }
    else
        EmitRingRoof(ring, z, plate, tower.flag, false);
}

void CastleArchitect::EmitRingRoof(const Ring& ring, float z, int plate, bool flag, bool low)
{
    float height = (ring.apothem + 0.6f)*2.0f*(0.82f + 0.32f*Unit())*(low ? 0.55f : 1.0f);
    float capApothem = Math::Max(0.7f, ring.apothem*0.18f);

    Vector<Vec3F> rims;
    Vector<float> eaves;
    Vector<Vec3F> cap;
    for (int i = 0; i < ring.sides; i++)
    {
        Vec2F corner = ring.Corner(i, ring.apothem);
        rims.Add(Vec3F(corner.x, corner.y, z));
        eaves.Add(0.55f);

        Vec2F tip = ring.Corner(i, capApothem) - ring.center;
        cap.Add(Vec3F(tip.x, tip.y, 0.0f));
    }

    EmitHipRoof(ring.center.x, ring.center.y, z, z + height, rims, eaves, cap, plate, flag);
}

void CastleArchitect::EmitRingMerlons(const Ring& ring, float z)
{
    float core = (ring.apothem - 1.0f)*ring.Slope();
    for (int side = 0; side < ring.sides; side++)
    {
        if (core*2.0f >= 3.4f)
        {
            float length = Math::Min(1.1f, core*0.6f);
            for (int k = -1; k <= 1; k += 2)
                AddRingBrick(ring, side, (float)k*core*0.5f - length*0.5f, (float)k*core*0.5f + length*0.5f, false,
                             false, z, 0);
        }
        else
        {
            float length = Math::Min(1.2f, core*2.0f*0.55f);
            AddRingBrick(ring, side, -length*0.5f, length*0.5f, false, false, z, 0);
        }
    }
}

int CastleArchitect::AddRingBlock(const Ring& ring, int side, float from, float to, bool wedgeStart, bool wedgeEnd,
                                  float inner, float outer, float z, float height, float gap, Kind kind, int material,
                                  int tint, float strength)
{
    Vec2F normal = ring.Normal(side);
    if (!wedgeStart && !wedgeEnd)
    {
        Vec2F middle = ring.At(side, (from + to)*0.5f, (inner + outer)*0.5f);
        Vec2F tangent = ring.Tangent(side);
        float length = to - from - gap;
        float depth = outer - inner - gap;

        // Its local x runs along the side and -y looks out; a side across the axes takes no turn
        Vec3F size(length, depth, height);
        Vec3F outward(0.0f, -1.0f, 0.0f);
        Quat rotation;
        if (Math::Abs(tangent.x) > 0.999f)
            outward = Vec3F(0.0f, normal.y > 0.0f ? 1.0f : -1.0f, 0.0f);
        else if (Math::Abs(tangent.y) > 0.999f)
        {
            size = Vec3F(depth, length, height);
            outward = Vec3F(normal.x > 0.0f ? 1.0f : -1.0f, 0.0f, 0.0f);
        }
        else
        {
            float angle = std::atan2(tangent.y, tangent.x);
            rotation = Quat(0.0f, 0.0f, std::sin(angle*0.5f), std::cos(angle*0.5f));
        }

        int piece = AddPiece(kind, material, Vec3F(middle.x, middle.y, z + height*0.5f), size, tint, strength);
        mOut->pieces[piece].rotation = rotation;
        mOut->pieces[piece].outward = outward;
        mOut->pieces[piece].style = CastlePieceDef::blockStyle;
        return piece;
    }

    Vector<Vec2F> outline;
    if (wedgeStart)
    {
        Vec2F corner = ring.Corner(side - 1, inner);
        outline.Add(corner);
        outline.Add(corner + ring.Normal(side - 1)*(outer - inner));
        outline.Add(ring.Corner(side - 1, outer));
    }
    else
    {
        outline.Add(ring.At(side, from, inner));
        outline.Add(ring.At(side, from, outer));
    }

    if (wedgeEnd)
    {
        Vec2F corner = ring.Corner(side, inner);
        outline.Add(ring.Corner(side, outer));
        outline.Add(corner + ring.Normal(side + 1)*(outer - inner));
        outline.Add(corner);
    }
    else
    {
        outline.Add(ring.At(side, to, outer));
        outline.Add(ring.At(side, to, inner));
    }

    int piece = AddUpright(InsetPolygon(CleanPolygon(outline), gap*0.5f), z, height, kind, material, tint, strength);
    mOut->pieces[piece].outward = Vec3F(normal.x, normal.y, 0.0f);
    return piece;
}

int CastleArchitect::AddRingBrick(const Ring& ring, int side, float from, float to, bool wedgeStart, bool wedgeEnd,
                                  float z, int look)
{
    float length = to - from + (wedgeStart ? ring.Slope() : 0.0f) + (wedgeEnd ? ring.Slope() : 0.0f);
    mOut->bricks++;
    mStageBricks++;

    int material = mBrickMaterial;
    if (mBands && ((int)z)%4 == 2 && !(look & (kPlinth | kCornice)))
        material = M::Iron;

    int brick = AddRingBlock(ring, side, from, to, wedgeStart, wedgeEnd, ring.apothem - 1.0f, ring.apothem, z, 1.0f,
                             kMortar, Kind::Brick, material, Range(0, 3), 0.7f + 0.15f*length);
    SetRelief(brick, look);
    return brick;
}

int CastleArchitect::AddFloor(const Vector<Vec2F>& outline, float z, float thickness, int tint, float strength)
{
    return AddUpright(outline, z, thickness, Kind::Wood, M::Planks, tint, strength);
}

int CastleArchitect::AddUpright(const Vector<Vec2F>& outline, float z, float height, Kind kind, int material, int tint,
                                float strength)
{
    Vector<Vec2F> polygon = CleanPolygon(outline);
    Vec2F center = Centroid(polygon);
    Vector<Vec3F> points;
    for (int ring = 0; ring < 2; ring++)
    {
        for (auto& point : polygon)
            points.Add(Vec3F(point.x - center.x, point.y - center.y, ring == 0 ? 0.0f : height));
    }

    int piece = AddPrism(kind, material, Vec3F(center.x, center.y, z), points, tint, strength);
    mOut->pieces[piece].style = CastlePieceDef::blockStyle;
    return piece;
}

void CastleArchitect::TieStones(const Vector<RingStone>& stones, std::vector<bool>& tied, int wood, float z0, float z1,
                                const Vec2F* post, float spacing)
{
    if (mSettings.tieSpacing <= 0.0f)
        return;

    Vector<Vec3F> anchors;
    for (int i = 0; i < stones.Count(); i++)
    {
        const RingStone& stone = stones[i];
        if (tied[i] || stone.lintel)
            continue;

        float low = Math::Max(z0, stone.z0);
        float high = Math::Min(z1, stone.z1);
        if (high - low < 0.2f)
            continue;

        Vec2F at = (stone.innerA + stone.innerB)*0.5f;
        if (post)
        {
            Vec2F edge = stone.innerB - stone.innerA;
            float share = Math::Clamp01((*post - stone.innerA).Dot(edge)/Math::Max(edge.SqrLength(), 1e-6f));
            at = stone.innerA + edge*share;
            if ((at - *post).Length() > kTimber*0.75f + kGap + 0.06f)
                continue;
        }

        Vec3F anchor(at.x, at.y, (low + high)*0.5f);
        bool crowded = false;
        for (auto& other : anchors)
            crowded = crowded || Length(other - anchor) < spacing;

        if (crowded)
            continue;

        anchors.Add(anchor);
        tied[i] = true;
        AddJoint(stone.piece, wood, anchor, 1.0f, JointKind::Tie);
        mOut->ties++;
    }
}
