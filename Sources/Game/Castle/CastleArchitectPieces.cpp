#include "o2/stdafx.h"
#include "CastleArchitect.h"

#include "Castle/CastleArchitectDetail.h"
#include "o2/Utils/Math/Math.h"

#include <cmath>

using namespace CastleArchitectDetail;

namespace
{
    Vec3F FaceNormal(int face)
    {
        switch (face)
        {
            case 0: return Vec3F(0.0f, -1.0f, 0.0f);
            case 1: return Vec3F(0.0f, 1.0f, 0.0f);
            case 2: return Vec3F(-1.0f, 0.0f, 0.0f);
            default: return Vec3F(1.0f, 0.0f, 0.0f);
        }
    }

    bool BoxesOverlap(const Vec3F& minA, const Vec3F& maxA, const Vec3F& minB, const Vec3F& maxB)
    {
        return minA.x < maxB.x && maxA.x > minB.x && minA.y < maxB.y && maxA.y > minB.y &&
            minA.z < maxB.z && maxA.z > minB.z;
    }

    // Rotation turning the axes x, y, z onto the given orthonormal ones
    Vec3F Rotate(const Quat& q, const Vec3F& v)
    {
        Vec3F u(q.x, q.y, q.z);
        Vec3F t = Cross(u, v)*2.0f;
        return v + t*q.w + Cross(u, t);
    }

    // Do a box across the axes and a convex polygon, both seen from above, overlap
    bool RectOverlapsPolygon(const Vec2F& min, const Vec2F& max, const Vector<Vec2F>& polygon)
    {
        float lowX = 1e9f, highX = -1e9f, lowY = 1e9f, highY = -1e9f;
        for (auto& point : polygon)
        {
            lowX = Math::Min(lowX, point.x);
            highX = Math::Max(highX, point.x);
            lowY = Math::Min(lowY, point.y);
            highY = Math::Max(highY, point.y);
        }

        if (highX <= min.x || lowX >= max.x || highY <= min.y || lowY >= max.y)
            return false;

        Vec2F corners[4] = { min, Vec2F(max.x, min.y), max, Vec2F(min.x, max.y) };
        for (int i = 0; i < polygon.Count(); i++)
        {
            Vec2F edge = polygon[(i + 1)%polygon.Count()] - polygon[i];
            Vec2F axis(edge.y, -edge.x);
            float limit = axis.x*polygon[i].x + axis.y*polygon[i].y;
            bool outside = true;
            for (auto& corner : corners)
                outside = outside && axis.x*corner.x + axis.y*corner.y >= limit;

            if (outside)
                return false;
        }

        return true;
    }
}

void CastleArchitect::EmitExplosives()
{
    int crates = mPlan.crates;
    if (crates > 0 && !mOut->pieces.IsEmpty())
    {
        int firstOfStage = (int)mOut->pieces.Count();
        for (int i = (int)mOut->pieces.Count() - 1; i >= 0 && mOut->pieces[i].stage == mStage; i--)
            firstOfStage = i;

        crates -= StorePowder(firstOfStage, crates);
    }

    int total = mPlan.barrels + crates + mPlan.dynamite + mPlan.gas;
    if (total <= 0)
        return;

    Vec3F min(1e9f, 1e9f, 1e9f);
    Vec3F max(-1e9f, -1e9f, -1e9f);
    int first = 0;
    for (int i = (int)mOut->pieces.Count() - 1; i >= 0 && mOut->pieces[i].stage == mStage; i--)
        first = i;

    for (int i = first; i < mOut->pieces.Count(); i++)
    {
        Vec3F low, high;
        PieceBounds(mOut->pieces[i], low, high);
        min = Vec3F(Math::Min(min.x, low.x), Math::Min(min.y, low.y), Math::Min(min.z, low.z));
        max = Vec3F(Math::Max(max.x, high.x), Math::Max(max.y, high.y), Math::Max(max.z, high.z));
    }

    if (first >= mOut->pieces.Count())
        return;

    min.x = Math::Max(min.x, mZone0);
    max.x = Math::Min(max.x, mZone1);

    for (int i = 0; i < total; i++)
    {
        int kind = i < mPlan.barrels ? 0 :
            (i < mPlan.barrels + crates ? 1 : (i < mPlan.barrels + crates + mPlan.dynamite ? 2 : 3));
        bool crate = kind == 1;
        Vec3F base;
        bool placed = false;

        // Every other one on a top when there is a free spot
        if (i%2 == 1 && !mTops.IsEmpty())
        {
            int spot = Range(0, mTops.Count() - 1);
            base = mTops[spot];
            mTops.RemoveAt(spot);
            placed = base.x > mZone0 + 0.8f && base.x < mZone1 - 0.8f &&
                !Overlaps(base + Vec3F(0.0f, 0.0f, 0.65f), Vec3F(1.1f, 1.1f, 1.2f), first);
        }

        for (int attempt = 0; attempt < 8 && !placed; attempt++)
        {
            base = Vec3F(Math::Lerp(min.x + 1.0f, max.x - 1.0f, Unit()), min.y - 0.9f - Unit()*0.8f, 0.0f);
            placed = !Overlaps(base + Vec3F(0.0f, 0.0f, 0.65f), Vec3F(1.2f, 1.2f, 1.3f), first);
        }

        if (!placed)
            continue;

        if (kind == 2)
            AddPiece(Kind::Explosive, M::Dynamite, base + Vec3F(0.0f, 0.0f, 0.4f), Vec3F(0.9f, 0.36f, 0.8f), 0, 1.0f);
        else if (kind == 3)
        {
            const int sides = 10;
            Vector<Vec3F> points;
            for (int ring = 0; ring < 2; ring++)
            {
                for (int k = 0; k < sides; k++)
                {
                    float angle = Math::PI()*2.0f*((float)k + 0.5f)/(float)sides;
                    points.Add(Vec3F(std::cos(angle)*0.36f, std::sin(angle)*0.36f, ring == 0 ? 0.0f : 1.5f));
                }
            }

            AddPrism(Kind::Explosive, M::Gas, base, points, 0, 1.0f);
        }
        else
            AddBarrel(base, crate);
    }
}

int CastleArchitect::StorePowder(int firstPiece, int count)
{
    const float crate = 1.05f;
    const float step = 1.12f;
    const float wall = 1.15f;

    Vector<Vec3F> spots;
    for (const Vector<TowerPlan>* list : { &mHouses, &mTowers })
    {
        for (auto& room : *list)
        {
            if (room.sides > 0)
            {
                Ring ring = MakeRing(room);
                float half = crate*0.5f;
                for (int j = -4; j <= 4; j++)
                {
                    for (int i = -4; i <= 4; i++)
                    {
                        Vec2F at = ring.center + Vec2F((float)i, (float)j)*step;
                        bool inside = true;
                        for (int corner = 0; corner < 4; corner++)
                        {
                            Vec2F point = at + Vec2F(corner%2 == 0 ? -half : half, corner < 2 ? -half : half);
                            inside = inside && ring.Contains(point, ring.apothem - wall);
                        }

                        if (inside)
                            spots.Add(Vec3F(at.x, at.y, 0.0f));
                    }
                }

                continue;
            }

            float x0 = (float)room.x0 + wall, x1 = (float)(room.x0 + room.sx) - wall;
            float y0 = (float)room.y0 + wall, y1 = (float)(room.y0 + room.sy) - wall;
            for (float y = y0 + crate*0.5f; y <= y1 - crate*0.5f + 0.01f; y += step)
            {
                for (float x = x0 + crate*0.5f; x <= x1 - crate*0.5f + 0.01f; x += step)
                    spots.Add(Vec3F(x, y, 0.0f));
            }
        }
    }

    for (auto& floor : mFloors)
        spots.Add(floor);

    int stored = 0;
    for (auto& spot : spots)
    {
        if (stored >= count)
            break;

        if (spot.x < mZone0 + 0.6f || spot.x > mZone1 - 0.6f ||
            Overlaps(spot + Vec3F(0.0f, 0.0f, crate*0.5f + 0.02f), Vec3F(crate, crate, crate), firstPiece))
            continue;

        AddPiece(Kind::Explosive, M::Powder, spot + Vec3F(0.0f, 0.0f, crate*0.5f + 0.02f),
                 Vec3F(crate, crate, crate), 0, 1.0f);
        stored++;
    }

    return stored;
}

int CastleArchitect::AddBarrel(const Vec3F& base, bool crate)
{
    if (crate)
        return AddPiece(Kind::Explosive, M::Powder, base + Vec3F(0.0f, 0.0f, 0.55f), Vec3F(1.05f, 1.05f, 1.05f), 0,
                        1.0f);

    const int sides = 8;
    const float radius = 0.55f;
    const float height = 1.25f;

    Vector<Vec3F> points;
    for (int ring = 0; ring < 2; ring++)
    {
        for (int i = 0; i < sides; i++)
        {
            float angle = Math::PI()*2.0f*((float)i + 0.5f)/(float)sides;
            points.Add(Vec3F(std::cos(angle)*radius, std::sin(angle)*radius, ring == 0 ? 0.0f : height));
        }
    }

    return AddPrism(Kind::Explosive, M::Barrel, base, points, 0, 1.0f);
}

void CastleArchitect::EmitTies(int firstPiece)
{
    if (mSettings.tieSpacing <= 0.0f)
        return;

    const float reach = kGap + 0.05f;
    auto& pieces = mOut->pieces;
    int count = pieces.Count();

    Vector<int> tied;
    for (int i = 0; i < count; i++)
        tied.Add(0);

    for (int w = firstPiece; w < count; w++)
    {
        const CastlePieceDef& wood = pieces[w];
        bool upright = wood.rotation.x == 0.0f && wood.rotation.y == 0.0f && wood.rotation.z == 0.0f;
        if (wood.kind != Kind::Wood || wood.shape != Shape::Box || !upright)
            continue;

        Vec3F woodMin = wood.position - wood.size*0.5f - Vec3F(reach, reach, reach);
        Vec3F woodMax = wood.position + wood.size*0.5f + Vec3F(reach, reach, reach);
        float spacing = wood.tint == 2 ? mSettings.tieSpacing*0.5f : mSettings.tieSpacing;

        Vector<Vec3F> anchors;
        for (int b = firstPiece; b < count; b++)
        {
            if (pieces[b].kind != Kind::Brick || tied[b] || pieces[b].style == CastlePieceDef::blockStyle)
                continue;

            Vec3F brickMin = pieces[b].position - pieces[b].size*0.5f;
            Vec3F brickMax = pieces[b].position + pieces[b].size*0.5f;
            if (!BoxesOverlap(woodMin, woodMax, brickMin, brickMax))
                continue;

            Vec3F low(Math::Max(woodMin.x, brickMin.x), Math::Max(woodMin.y, brickMin.y),
                      Math::Max(woodMin.z, brickMin.z));
            Vec3F high(Math::Min(woodMax.x, brickMax.x), Math::Min(woodMax.y, brickMax.y),
                       Math::Min(woodMax.z, brickMax.z));

            // Touching by an edge is no bearing
            int wide = (high.x - low.x > 0.2f ? 1 : 0) + (high.y - low.y > 0.2f ? 1 : 0) +
                (high.z - low.z > 0.2f ? 1 : 0);
            if (wide < 2)
                continue;

            Vec3F anchor = (low + high)*0.5f;
            bool crowded = false;
            for (auto& other : anchors)
            {
                if (Length(other - anchor) < spacing)
                {
                    crowded = true;
                    break;
                }
            }

            if (crowded)
                continue;

            anchors.Add(anchor);
            tied[b] = 1;
            AddJoint(b, w, anchor, 1.0f, JointKind::Tie);
            mOut->ties++;
        }
    }
}

void CastleArchitect::TieToNeighbours(int piece, int ties, float strength)
{
    const float reach = 0.06f;
    Vec3F min, max;
    PieceBounds(mOut->pieces[piece], min, max);
    min = min - Vec3F(reach, reach, reach);
    max = max + Vec3F(reach, reach, reach);

    for (int i = mOut->pieces.Count() - 1; i >= 0 && ties > 0; i--)
    {
        if (i == piece || mOut->pieces[i].stage != mStage)
            continue;

        Vec3F low, high;
        PieceBounds(mOut->pieces[i], low, high);
        if (!BoxesOverlap(min, max, low, high))
            continue;

        Vec3F a(Math::Max(min.x, low.x), Math::Max(min.y, low.y), Math::Max(min.z, low.z));
        Vec3F b(Math::Min(max.x, high.x), Math::Min(max.y, high.y), Math::Min(max.z, high.z));
        AddJoint(piece, i, (a + b)*0.5f, strength, JointKind::Tie);
        ties--;
    }
}

int CastleArchitect::AddPiece(Kind kind, int material, const Vec3F& center, const Vec3F& size, int tint, float strength)
{
    CastlePieceDef piece;
    piece.kind = kind;
    piece.material = material;
    piece.stage = mStage;
    piece.position = center;
    piece.size = size;
    piece.tint = tint;
    piece.strength = strength;

    mOut->pieces.Add(piece);
    return mOut->pieces.Count() - 1;
}

int CastleArchitect::AddPrism(Kind kind, int material, const Vec3F& origin, const Vector<Vec3F>& points, int tint,
                              float strength)
{
    Vec3F min(1e9f, 1e9f, 1e9f);
    Vec3F max(-1e9f, -1e9f, -1e9f);
    for (Vec3F point : points)
    {
        for (int axis = 0; axis < 3; axis++)
        {
            min.Get(axis) = Math::Min(min.Get(axis), point.Get(axis));
            max.Get(axis) = Math::Max(max.Get(axis), point.Get(axis));
        }
    }

    int index = AddPiece(kind, material, origin, max - min, tint, strength);
    mOut->pieces[index].shape = Shape::Prism;
    mOut->pieces[index].points = points;
    return index;
}

int CastleArchitect::AddSlab(Kind kind, int material, const Vector<Vec3F>& lying, float thickness, int tint,
                             float strength)
{
    Vec3F normal = Normalize(Cross(lying[1] - lying[0], lying[2] - lying[0]));
    Vector<Vec3F> corners;
    for (auto& corner : lying)
        corners.Add(corner + normal*(thickness + 0.01f));

    Vec3F center;
    for (auto& corner : corners)
        center = center + corner*(1.0f/(float)corners.Count());

    Vector<Vec3F> points;
    Vec3F min(1e9f, 1e9f, 1e9f);
    Vec3F max(-1e9f, -1e9f, -1e9f);
    for (Vec3F corner : corners)
    {
        Vec3F point = corner - center;
        points.Add(point);
        for (int axis = 0; axis < 3; axis++)
        {
            min.Get(axis) = Math::Min(min.Get(axis), point.Get(axis));
            max.Get(axis) = Math::Max(max.Get(axis), point.Get(axis));
        }
    }

    int index = AddPiece(kind, material, center, Vec3F(max.x - min.x, max.y - min.y, thickness), tint, strength);
    mOut->pieces[index].shape = Shape::Slab;
    mOut->pieces[index].points = points;
    return index;
}

CastleArchitect::Beam CastleArchitect::AddBeam(int material, const Vec3F& from, const Vec3F& to, float width,
                                               float height, float strength, bool bendable, int tint, const Vec3F& up)
{
    Beam beam;
    beam.from = from;
    beam.to = to;

    Vec3F delta = to - from;
    float length = Length(delta);
    Vec3F axis = Normalize(delta);

    // Axis-aligned beams stay unturned
    Quat rotation;
    Vec3F size;
    int major = Math::Abs(axis.x) > 0.999f ? 0 :
        (Math::Abs(axis.y) > 0.999f ? 1 : (Math::Abs(axis.z) > 0.999f ? 2 : -1));
    if (major < 0)
    {
        Vec3F z = Normalize(up - axis*Dot(up, axis));
        Vec3F y = Cross(z, axis);
        rotation = QuatFromBasis(axis, y, z);
    }

    int halves = bendable && length >= kBendLength ? 2 : 1;
    float pieceLength = length/(float)halves - (halves > 1 ? kMortar*0.5f : 0.0f);

    for (int i = 0; i < halves; i++)
    {
        Vec3F center = from + delta*(((float)i + 0.5f)/(float)halves);
        if (major == 0)
            size = Vec3F(pieceLength, width, height);
        else if (major == 1)
            size = Vec3F(width, pieceLength, height);
        else if (major == 2)
            size = Vec3F(width, height, pieceLength);
        else
            size = Vec3F(pieceLength, width, height);

        Kind kind = material == M::Iron ? Kind::Door : Kind::Wood;
        int piece = AddPiece(kind, material, center, size, tint, strength);
        mOut->pieces[piece].rotation = rotation;

        if (i == 0)
            beam.a = piece;
        else
            beam.b = piece;
    }

    if (beam.b >= 0)
        AddJoint(beam.a, beam.b, (from + to)*0.5f, strength, JointKind::Bend);

    return beam;
}

int CastleArchitect::BeamPiece(const Beam& beam, const Vec3F& point) const
{
    if (beam.b < 0)
        return beam.a;

    Vec3F delta = beam.to - beam.from;
    float share = Dot(point - beam.from, delta)/Math::Max(Dot(delta, delta), 1e-6f);
    return share < 0.5f ? beam.a : beam.b;
}

int CastleArchitect::AddBrick(bool alongX, float from, float to, float c, float z, int face, int look)
{
    float length = to - from;
    mOut->bricks++;
    mStageBricks++;

    int material = mBrickMaterial;
    if (mBands && ((int)z)%4 == 2 && !(look & (kPlinth | kCornice)))
        material = M::Iron;

    int brick = AddPiece(Kind::Brick, material, Along(alongX, (from + to)*0.5f, c + 0.5f, z + 0.5f),
                         Along(alongX, length - kMortar, 1.0f - kMortar, 1.0f), Range(0, 3), 0.7f + 0.15f*length);

    mOut->pieces[brick].outward = FaceNormal(face);
    SetRelief(brick, look);
    return brick;
}

void CastleArchitect::SetRelief(int brick, int look)
{
    float relief = 0.02f + 0.07f*Unit();
    if (Chance(0.14f))
        relief = 0.11f + 0.05f*Unit();

    CastlePieceDef& def = mOut->pieces[brick];
    if (def.material == M::Iron)
        relief = 0.05f;
    else if (look & kPlinth)
    {
        relief = 0.15f + 0.03f*Unit();
        def.tint = 5;
    }
    else if (look & kCornice)
    {
        relief = 0.14f;
        def.tint = 4;
    }
    else if (look & kQuoin)
    {
        relief = 0.12f;
        def.tint = 4;
    }
    else if (look & kJamb)
    {
        relief = 0.1f;
        def.tint = 4;
    }

    def.relief = relief*mSettings.relief;
}

void CastleArchitect::AddJoint(int pieceA, int pieceB, const Vec3F& anchor, float strength, JointKind kind)
{
    if (pieceA < 0 || pieceA == pieceB)
        return;

    CastleJointDef joint;
    joint.pieceA = pieceA;
    joint.pieceB = pieceB;
    joint.anchor = anchor;
    joint.strength = strength;
    joint.kind = kind;

    mOut->joints.Add(joint);

    if (kind == JointKind::Tie)
        mOut->ties++;
}

void CastleArchitect::PieceBounds(const CastlePieceDef& piece, Vec3F& min, Vec3F& max) const
{
    if (piece.shape == Shape::Box || piece.shape == Shape::Ball)
    {
        Vec3F half = piece.size*0.5f;
        Vec3F extent(0.0f, 0.0f, 0.0f);
        for (int axis = 0; axis < 3; axis++)
        {
            Vec3F local(axis == 0 ? half.x : 0.0f, axis == 1 ? half.y : 0.0f, axis == 2 ? half.z : 0.0f);
            Vec3F turned = Rotate(piece.rotation, local);
            extent = extent + Vec3F(Math::Abs(turned.x), Math::Abs(turned.y), Math::Abs(turned.z));
        }

        min = piece.position - extent;
        max = piece.position + extent;
        return;
    }

    min = Vec3F(1e9f, 1e9f, 1e9f);
    max = Vec3F(-1e9f, -1e9f, -1e9f);

    Vec3F normal;
    if (piece.shape == Shape::Slab && piece.points.Count() >= 3)
        normal = Normalize(Cross(piece.points[1] - piece.points[0], piece.points[2] - piece.points[0]));

    for (int side = 0; side < (piece.shape == Shape::Slab ? 2 : 1); side++)
    {
        for (Vec3F point : piece.points)
        {
            Vec3F world = piece.position + point - normal*(side == 1 ? piece.size.z : 0.0f);
            for (int axis = 0; axis < 3; axis++)
            {
                min.Get(axis) = Math::Min(min.Get(axis), world.Get(axis));
                max.Get(axis) = Math::Max(max.Get(axis), world.Get(axis));
            }
        }
    }
}

bool CastleArchitect::Overlaps(const Vec3F& center, const Vec3F& size, int firstPiece) const
{
    const float slack = 0.01f;
    Vec3F min = center - size*0.5f + Vec3F(slack, slack, slack);
    Vec3F max = center + size*0.5f - Vec3F(slack, slack, slack);

    for (int i = firstPiece; i < mOut->pieces.Count(); i++)
    {
        if (mOut->pieces[i].stage != mStage)
            continue;

        Vec3F pieceMin, pieceMax;
        PieceBounds(mOut->pieces[i], pieceMin, pieceMax);
        if (!BoxesOverlap(min, max, pieceMin, pieceMax))
            continue;

        // A piece of a polygonal wall stands upright: its outline from above tells exactly
        const CastlePieceDef& piece = mOut->pieces[i];
        if (piece.style == CastlePieceDef::blockStyle)
        {
            Vector<Vec2F> outline;
            if (piece.shape == Shape::Box)
            {
                for (int corner = 0; corner < 4; corner++)
                {
                    Vec3F local((corner == 1 || corner == 2 ? 0.5f : -0.5f)*piece.size.x,
                                (corner >= 2 ? 0.5f : -0.5f)*piece.size.y, 0.0f);
                    Vec3F world = piece.position + Rotate(piece.rotation, local);
                    outline.Add(Vec2F(world.x, world.y));
                }
            }
            else
            {
                for (int k = 0; k < piece.points.Count()/2; k++)
                    outline.Add(Vec2F(piece.position.x + piece.points[k].x, piece.position.y + piece.points[k].y));
            }

            if (!RectOverlapsPolygon(Vec2F(min.x, min.y), Vec2F(max.x, max.y), CleanPolygon(outline)))
                continue;
        }

        return true;
    }

    return false;
}
