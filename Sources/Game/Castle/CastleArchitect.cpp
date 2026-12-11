#include "o2/stdafx.h"
#include "CastleArchitect.h"

#include "o2/Utils/Math/Math.h"

#include <algorithm>
#include <cmath>

namespace
{
    const float kTimber = 0.36f; // Section of posts and beams, units
    const float kPlate = 0.3f;   // Thickness of floors and caps, units
    const float kGap = 0.04f;    // Clearance between the frame and the masonry, units
    const float kMortar = 0.02f; // Horizontal gap between bricks, units
    const float kPlankFenceGoal = 0.6f; // A board fence is down at this share of the goal of the others
    const float kHengeGoal = 0.7f;      // A stone circle is down once a few of its stones lie
    const float kDominoGoal = 0.8f;     // A domino spiral is down at half of its dominoes, wherever the chain stopped

    const float kPoleHeight = 5.2f;   // Flag pole, units
    const float kPoleSection = 0.2f;
    const float kRafterWidth = 0.22f;
    const float kRafterHeight = 0.26f;
    const float kSheet = 0.14f;       // Thickness of a roof sheet
    const float kBendLength = 2.4f;   // Beams longer than this are made of two halves that bend

    // What a brick is in the look of its wall
    const int kPlinth = 1;
    const int kCornice = 2;
    const int kQuoin = 4;
    const int kJamb = 8;

    typedef CastlePieceDef::Kind Kind;
    typedef CastlePieceDef::Shape Shape;
    typedef CastleJointDef::Kind JointKind;
    namespace M = CastleMaterials;

    Vec3F Along(bool alongX, float along, float across, float z)
    {
        return alongX ? Vec3F(along, across, z) : Vec3F(across, along, z);
    }

    // Merlons stand on even distances from the nearest end, which keeps any row symmetric
    bool IsMerlon(int index, int count)
    {
        return Math::Min(index, count - 1 - index) % 2 == 0;
    }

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
        return minA.x < maxB.x && maxA.x > minB.x && minA.y < maxB.y && maxA.y > minB.y && minA.z < maxB.z && maxA.z > minB.z;
    }

    float Dot(const Vec3F& a, const Vec3F& b)
    {
        return a.x*b.x + a.y*b.y + a.z*b.z;
    }

    Vec3F Cross(const Vec3F& a, const Vec3F& b)
    {
        return Vec3F(a.y*b.z - a.z*b.y, a.z*b.x - a.x*b.z, a.x*b.y - a.y*b.x);
    }

    float Length(const Vec3F& v)
    {
        return std::sqrt(Dot(v, v));
    }

    Vec3F Normalize(const Vec3F& v)
    {
        float length = Length(v);
        return length > 1e-6f ? v*(1.0f/length) : Vec3F(0.0f, 0.0f, 1.0f);
    }

    // Rotation turning the axes x, y, z onto the given orthonormal ones
    Quat QuatFromBasis(const Vec3F& x, const Vec3F& y, const Vec3F& z)
    {
        float trace = x.x + y.y + z.z;
        if (trace > 0.0f)
        {
            float s = std::sqrt(trace + 1.0f)*2.0f;
            return Quat((y.z - z.y)/s, (z.x - x.z)/s, (x.y - y.x)/s, 0.25f*s);
        }

        if (x.x > y.y && x.x > z.z)
        {
            float s = std::sqrt(1.0f + x.x - y.y - z.z)*2.0f;
            return Quat(0.25f*s, (y.x + x.y)/s, (z.x + x.z)/s, (y.z - z.y)/s);
        }

        if (y.y > z.z)
        {
            float s = std::sqrt(1.0f + y.y - x.x - z.z)*2.0f;
            return Quat((y.x + x.y)/s, 0.25f*s, (z.y + y.z)/s, (z.x - x.z)/s);
        }

        float s = std::sqrt(1.0f + z.z - x.x - y.y)*2.0f;
        return Quat((z.x + x.z)/s, (z.y + y.z)/s, 0.25f*s, (x.y - y.x)/s);
    }

    Vec3F Rotate(const Quat& q, const Vec3F& v)
    {
        Vec3F u(q.x, q.y, q.z);
        Vec3F t = Cross(u, v)*2.0f;
        return v + t*q.w + Cross(u, t);
    }

    float Cross2(const Vec2F& a, const Vec2F& b)
    {
        return a.x*b.y - a.y*b.x;
    }

    float SignedArea(const Vector<Vec2F>& polygon)
    {
        float area = 0.0f;
        for (int i = 0; i < polygon.Count(); i++)
            area += Cross2(polygon[i], polygon[(i + 1)%polygon.Count()]);

        return area*0.5f;
    }

    // Counter-clockwise from above, without repeated corners
    Vector<Vec2F> CleanPolygon(const Vector<Vec2F>& polygon)
    {
        Vector<Vec2F> result;
        for (auto& point : polygon)
        {
            if (result.IsEmpty() || (point - result.Last()).Length() > 1e-4f)
                result.Add(point);
        }

        while (result.Count() > 1 && (result[0] - result.Last()).Length() <= 1e-4f)
            result.PopBack();

        if (SignedArea(result) < 0.0f)
        {
            for (int i = 0, j = result.Count() - 1; i < j; i++, j--)
            {
                Vec2F tmp = result[i];
                result[i] = result[j];
                result[j] = tmp;
            }
        }

        return result;
    }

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

    // Sides of a polygonal footprint so many units across
    int SidesOf(CastleArchitect::Footprint shape, int size)
    {
        switch (shape)
        {
            case CastleArchitect::Footprint::Hex: return 6;
            case CastleArchitect::Footprint::Oct: return 8;
            case CastleArchitect::Footprint::Round: return size >= 8 ? 12 : 10;
            default: return 0;
        }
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

CastleBlueprint CastleArchitect::Build(int seed, const Vector<StagePlan>& stages, const Settings& settings)
{
    mSettings = settings;

    CastleBlueprint result;
    mOut = &result;

    mRandomState = (UInt)seed*2654435761u + 0x9E3779B9u;
    if (mRandomState == 0)
        mRandomState = 1;

    for (int i = 0; i < 8; i++)
        Next();

    result.theme = Range(0, Math::Max(1, settings.themes) - 1);

    Vector<StagePlan> plans = stages;
    if (plans.IsEmpty())
        plans.Add(StagePlan());

    result.parts.Resize(plans.Count());

    bool site = false;
    for (auto& plan : plans)
        site = site || plan.role != Role::Free;

    if (site)
        BuildSite(seed, plans);
    else
    {
        // Built from the castle itself towards the player: every barrier stands its gap before the next one
        float backY = 0.0f;
        for (int index = plans.Count() - 1; index >= 0; index--)
        {
            mPlan = plans[index];

            int firstPiece = result.pieces.Count();
            int firstJoint = result.joints.Count();
            int firstFlag = result.flags.Count();

            BuildStage(seed, index);
            PlaceStage(index, firstPiece, firstJoint, firstFlag, backY);

            backY = result.parts[index].boundsMin.y - (float)Math::Max(mPlan.gap, 3);
        }
    }

    AssignStages(plans);
    Finish();
    mOut = nullptr;

    return result;
}

CastleArchitect::Role CastleArchitect::RoleByName(const String& name)
{
    const char* names[] = { "free", "front", "outer", "gate", "flank", "watch", "row", "aside", "inner", "innerflank",
                            "main", "enclosure", "innerenclosure" };
    for (int i = 0; i < rolesCount; i++)
    {
        if (name == names[i])
            return (Role)i;
    }

    return Role::Free;
}

// Layouts and sizes come from the random calls before the heights, so a castle that shrinks to fit its
// budget keeps its layout
void CastleArchitect::BuildStage(int seed, int index)
{
    mStage = index;

    int firstPiece = mOut->pieces.Count();
    int firstJoint = mOut->joints.Count();
    int firstFlag = mOut->flags.Count();
    int bricks = mOut->bricks;

    for (int attempt = 0; attempt < 7; attempt++)
    {
        mOut->pieces.Resize(firstPiece);
        mOut->joints.Resize(firstJoint);
        mOut->flags.Resize(firstFlag);
        mOut->bricks = bricks;

        mTowers.Clear();
        mWalls.Clear();
        mHouses.Clear();
        mTops.Clear();
        mFloors.Clear();
        mJointMemory.clear();
        mNextFaceKey = 0;
        mStageBricks = 0;
        mOwnExplosives = false;
        mOwnChests = false;

        int key = mTwinOf >= 0 ? mTwinOf : index;
        mRandomState = ((UInt)seed*2654435761u) ^ ((UInt)(key + 1)*2246822519u) ^ 0x85EBCA6Bu;
        if (mRandomState == 0)
            mRandomState = 1;

        for (int i = 0; i < 8; i++)
            Next();

        mHeightScale = Math::Max(0.3f, mPlan.height*(1.0f - 0.11f*(float)attempt));
        mWidth = Math::Max(4, mPlan.width);
        mBrickMaterial = mPlan.wall;
        mZone0 = -1e9f;
        mZone1 = 1e9f;
        mModern = (int)mPlan.layout >= (int)Layout::Office;

        String name;
        switch (mPlan.layout)
        {
            case Layout::Office: name = "Office"; break;
            case Layout::Skyscraper: name = "Skyscraper"; break;
            case Layout::Factory: name = "Factory"; break;
            case Layout::WaterTower: name = "WaterTower"; break;
            case Layout::Hangar: name = "Hangar"; break;
            case Layout::Bridge: name = "Bridge"; break;
            case Layout::Jenga: name = "Jenga"; break;
            case Layout::Cards: name = "Cards"; break;
            case Layout::Dominoes: name = "Dominoes"; break;
            case Layout::Henge: name = "Henge"; break;
            case Layout::Rocket: name = "Rocket"; break;
            case Layout::Stack: name = "Stack"; break;
            case Layout::Village: name = "Village"; break;
            case Layout::Stilts: name = "Stilts"; break;
            case Layout::Word: name = "Word"; break;
            case Layout::Darts: name = "Darts"; break;
            case Layout::Boulders: name = "Boulders"; break;
            case Layout::Mystery: name = "Mystery"; break;
            case Layout::Launch: name = "Launch"; break;
            case Layout::Eiffel: name = "Eiffel"; break;
            case Layout::Greenhouse: name = "Greenhouse"; break;
            case Layout::Gallery: name = "Gallery"; break;
            case Layout::Bowling: name = "Bowling"; break;
            case Layout::Topple: name = "Topple"; break;
            case Layout::House: LayoutHouse(); name = "House"; break;
            case Layout::Tower: LayoutTower(); name = "Tower"; break;
            case Layout::Palisade: name = "Palisade"; break;
            case Layout::Wall: LayoutWall(false); name = "Wall"; break;
            case Layout::Fort: LayoutWall(true); name = "Fort"; break;
            default:
            {
                int archetype = Range(0, archetypesCount - 1);
                if (mPlan.archetype >= 0)
                    archetype = mPlan.archetype%archetypesCount;

                LayoutKeep(archetype);
                const char* names[] = { "Fortress", "Citadel", "Spires", "Row", "Ziggurat" };
                name = names[archetype];
                break;
            }
        }

        mOut->parts[index].name = name;
        mOut->parts[index].topples = (int)mPlan.layout >= (int)Layout::Jenga;
        if (mPlan.layout == Layout::Henge)
            mOut->parts[index].goalScale = kHengeGoal;
        else if (mPlan.layout == Layout::Dominoes)
            mOut->parts[index].goalScale = kDominoGoal;
        else if (mPlan.layout == Layout::Boulders || mPlan.layout == Layout::Mystery || mPlan.layout == Layout::Word ||
                 mPlan.layout == Layout::Eiffel || mPlan.layout == Layout::Greenhouse || mPlan.layout == Layout::Topple)
            mOut->parts[index].goalScale = 0.0f;
        if (index == mOut->parts.Count() - 1 || mPlan.role == Role::Main)
            mOut->archetype = name;

        if (mPlan.layout == Layout::Palisade)
        {
            EmitPalisade();
            if (mPlan.wall == M::Planks)
                mOut->parts[index].goalScale = kPlankFenceGoal;
        }

        if (mModern)
            LayoutModern();

        for (auto& wall : mWalls)
            EmitWall(wall);

        for (auto& tower : mTowers)
            EmitTower(tower);

        for (auto& house : mHouses)
            EmitHouse(house);

        // After all the masonry: the frames of the walls keep clear of what stands next to them
        for (auto& wall : mWalls)
            EmitWallFrame(wall);

        if (!mOwnExplosives)
            EmitExplosives();

        if (!mOwnChests)
            EmitChests(firstPiece);

        if (MarkFixed(firstPiece) <= mPlan.budget)
            break;
    }

    EmitTies(firstPiece);
}

// Centers the barrier across and puts its back at backY; the castle itself stands with its front at zero
void CastleArchitect::PlaceStage(int index, int firstPiece, int firstJoint, int firstFlag, float backY)
{
    Vec3F min(1e9f, 1e9f, 1e9f);
    Vec3F max(-1e9f, -1e9f, -1e9f);
    for (int i = firstPiece; i < mOut->pieces.Count(); i++)
    {
        Vec3F low, high;
        PieceBounds(mOut->pieces[i], low, high);
        min = Vec3F(Math::Min(min.x, low.x), Math::Min(min.y, low.y), Math::Min(min.z, low.z));
        max = Vec3F(Math::Max(max.x, high.x), Math::Max(max.y, high.y), Math::Max(max.z, high.z));
    }

    if (firstPiece == mOut->pieces.Count())
    {
        min = Vec3F();
        max = Vec3F();
    }

    Vec3F zoneMin(1e9f, 1e9f, 1e9f);
    Vec3F zoneMax(-1e9f, -1e9f, -1e9f);
    bool across = false;
    for (int i = firstPiece; i < mOut->pieces.Count(); i++)
    {
        if (mOut->pieces[i].fixed)
        {
            across = true;
            continue;
        }

        Vec3F low, high;
        PieceBounds(mOut->pieces[i], low, high);
        zoneMin = Vec3F(Math::Min(zoneMin.x, low.x), Math::Min(zoneMin.y, low.y), Math::Min(zoneMin.z, low.z));
        zoneMax = Vec3F(Math::Max(zoneMax.x, high.x), Math::Max(zoneMax.y, high.y), Math::Max(zoneMax.z, high.z));
    }

    if (zoneMin.x > zoneMax.x)
    {
        zoneMin = min;
        zoneMax = max;
    }

    // The part to break stands in the line of fire, or aside of it by the shift; its ground rises by the rise.
    // A barrier with its own front stands there, the rest one before another
    bool last = index == mOut->parts.Count() - 1;
    float y = mPlan.placed ? mPlan.front - min.y : (last ? -min.y : backY - max.y);
    Vec3F offset(-(zoneMin.x + zoneMax.x)*0.5f + mPlan.shift, y, mPlan.rise);

    for (int i = firstPiece; i < mOut->pieces.Count(); i++)
    {
        mOut->pieces[i].position = mOut->pieces[i].position + offset;
        mOut->pieces[i].part = index;
    }

    for (int i = firstJoint; i < mOut->joints.Count(); i++)
        mOut->joints[i].anchor = mOut->joints[i].anchor + offset;

    for (int i = firstFlag; i < mOut->flags.Count(); i++)
        mOut->flags[i].top = mOut->flags[i].top + offset;

    CastlePartDef& part = mOut->parts[index];
    part.boundsMin = min + offset;
    part.boundsMax = max + offset;
    part.zoneMin = zoneMin + offset;
    part.zoneMax = zoneMax + offset;
    part.base = mPlan.rise;
    part.across = across;
    part.role = (int)mPlan.role;
}

// Pieces of a long barrier out of the part to break stand fixed; returns the masonry and boards left to break
int CastleArchitect::MarkFixed(int firstPiece)
{
    int count = 0;
    for (int i = firstPiece; i < mOut->pieces.Count(); i++)
    {
        CastlePieceDef& piece = mOut->pieces[i];
        Vec3F min, max;
        PieceBounds(piece, min, max);
        piece.fixed = piece.fixed || max.x < mZone0 - 0.3f || min.x > mZone1 + 0.3f;

        if (!piece.fixed && (mModern || piece.kind == Kind::Brick || piece.material == M::Boards))
            count++;
    }

    return count;
}

CastleArchitect::Built CastleArchitect::BuildPart(int seed, int index, const StagePlan& plan, int twinOf)
{
    Built built;
    built.firstPiece = mOut->pieces.Count();
    built.firstJoint = mOut->joints.Count();
    built.firstFlag = mOut->flags.Count();

    mPlan = plan;
    mTwinOf = twinOf;
    BuildStage(seed, index);
    mTwinOf = -1;

    built.lastPiece = mOut->pieces.Count();
    built.lastJoint = mOut->joints.Count();
    built.lastFlag = mOut->flags.Count();

    bool decor = plan.role == Role::Enclosure || plan.role == Role::InnerEnclosure;
    for (int i = built.firstPiece; i < built.lastPiece; i++)
    {
        CastlePieceDef& piece = mOut->pieces[i];
        piece.part = index;
        if (decor)
        {
            piece.fixed = true;
            piece.decor = true;
        }
    }

    Measure(built);
    return built;
}

void CastleArchitect::Measure(Built& built) const
{
    built.min = Vec3F(1e9f, 1e9f, 1e9f);
    built.max = Vec3F(-1e9f, -1e9f, -1e9f);
    built.zoneMin = built.min;
    built.zoneMax = built.max;
    built.across = false;

    for (int i = built.firstPiece; i < built.lastPiece; i++)
    {
        const CastlePieceDef& piece = mOut->pieces[i];
        Vec3F low, high;
        PieceBounds(piece, low, high);
        built.min = Vec3F(Math::Min(built.min.x, low.x), Math::Min(built.min.y, low.y), Math::Min(built.min.z, low.z));
        built.max = Vec3F(Math::Max(built.max.x, high.x), Math::Max(built.max.y, high.y), Math::Max(built.max.z, high.z));
        if (piece.fixed && !piece.decor)
        {
            built.across = true;
            continue;
        }

        built.zoneMin = Vec3F(Math::Min(built.zoneMin.x, low.x), Math::Min(built.zoneMin.y, low.y), Math::Min(built.zoneMin.z, low.z));
        built.zoneMax = Vec3F(Math::Max(built.zoneMax.x, high.x), Math::Max(built.zoneMax.y, high.y), Math::Max(built.zoneMax.z, high.z));
    }

    if (built.firstPiece == built.lastPiece)
    {
        built.min = built.max = Vec3F();
        built.zoneMin = built.zoneMax = Vec3F();
    }
    else if (built.zoneMin.x > built.zoneMax.x)
    {
        built.zoneMin = built.min;
        built.zoneMax = built.max;
    }
}

// Quarter turns counter-clockwise seen from above, about the middle of its part to break
void CastleArchitect::Turn(Built& built, int quarters)
{
    quarters = ((quarters%4) + 4)%4;
    if (quarters == 0)
        return;

    Vec3F pivot((built.zoneMin.x + built.zoneMax.x)*0.5f, (built.zoneMin.y + built.zoneMax.y)*0.5f, 0.0f);
    auto turn = [&](const Vec3F& v)
    {
        Vec3F result = v;
        for (int i = 0; i < quarters; i++)
            result = Vec3F(-result.y, result.x, result.z);

        return result;
    };

    float angle = (float)quarters*Math::PI()*0.5f;
    Quat spin(0.0f, 0.0f, std::sin(angle*0.5f), std::cos(angle*0.5f));

    for (int i = built.firstPiece; i < built.lastPiece; i++)
    {
        CastlePieceDef& piece = mOut->pieces[i];
        piece.position = pivot + turn(piece.position - pivot);
        if (piece.shape == Shape::Box)
            piece.rotation = spin*piece.rotation;
        else
        {
            for (auto& point : piece.points)
                point = turn(point);

            if (piece.outward.SqrLength() > 0.0f)
                piece.outward = turn(piece.outward);
        }
    }

    for (int i = built.firstJoint; i < built.lastJoint; i++)
        mOut->joints[i].anchor = pivot + turn(mOut->joints[i].anchor - pivot);

    for (int i = built.firstFlag; i < built.lastFlag; i++)
        mOut->flags[i].top = pivot + turn(mOut->flags[i].top - pivot);

    Measure(built);
}

void CastleArchitect::Move(Built& built, const Vec3F& offset)
{
    for (int i = built.firstPiece; i < built.lastPiece; i++)
        mOut->pieces[i].position = mOut->pieces[i].position + offset;

    for (int i = built.firstJoint; i < built.lastJoint; i++)
        mOut->joints[i].anchor = mOut->joints[i].anchor + offset;

    for (int i = built.firstFlag; i < built.lastFlag; i++)
        mOut->flags[i].top = mOut->flags[i].top + offset;

    built.min = built.min + offset;
    built.max = built.max + offset;
    built.zoneMin = built.zoneMin + offset;
    built.zoneMax = built.zoneMax + offset;
}

// Puts the middle of the part to break at centerX, the front at frontY and the ground under it at the rise
void CastleArchitect::PlaceAt(Built& built, float centerX, float frontY, float rise)
{
    Move(built, Vec3F(centerX - (built.zoneMin.x + built.zoneMax.x)*0.5f, frontY - built.min.y, rise));
}

// The structures are built where they are and placed by their roles from the outer line back to the main
// building. What stands inside is built first: the outer line is made as wide as the yard behind it needs, and the
// walls round the sides are built last, as long as the site is deep
void CastleArchitect::BuildSite(int seed, Vector<StagePlan>& plans)
{
    const float lineGap = 15.0f; // Between the lines of the site
    const float yardGap = 12.0f; // Added before the main building: it stands at the back of a yard
    const float houseGap = 9.0f; // Between the buildings of a row
    const float joint = 0.05f;   // Between the structures standing side by side
    const float inset = 2.0f;    // Between the side walls and what stands along them
    const float ringGap = 3.0f;  // Between the walls round the main building and what stands in their ring
    const float maxLine = 33.0f; // The outer line with its towers is never wider: the view of its stage is narrow
    const float minRoad = 4.0f;
    const float climbGap = 1.6f; // Room for the slope up to a line standing higher than the one before, per unit
    const float climbMin = 12.0f;
    float road = 6.0f;           // Half width of the road from the gate to the main building

    int count = plans.Count();
    Vector<Built> built;
    built.Resize(count);
    std::vector<int> roles[rolesCount];
    for (int i = 0; i < count; i++)
        roles[(int)plans[i].role].push_back(i);

    // The second of a pair standing mirrored to the first is its twin when their plans are the same
    auto samePlan = [&](const StagePlan& a, const StagePlan& b)
    {
        return a.layout == b.layout && a.width == b.width && a.wall == b.wall && a.roof == b.roof && a.height == b.height &&
            a.archetype == b.archetype && a.floors == b.floors && a.rise == b.rise && a.shape == b.shape &&
            a.count == b.count && a.word == b.word;
    };

    auto build = [&](int i)
    {
        int twin = -1;
        const std::vector<int>& same = roles[(int)plans[i].role];
        int at = (int)(std::find(same.begin(), same.end(), i) - same.begin());
        bool paired = plans[i].role != Role::Gate && plans[i].role != Role::Main && plans[i].role != Role::Inner &&
            plans[i].role != Role::Free;
        if (paired && at%2 == 1 && samePlan(plans[same[at - 1]], plans[i]))
            twin = same[at - 1];

        built[i] = BuildPart(seed, i, plans[i], twin);
        if (plans[i].role == Role::Aside)
            Turn(built[i], at%2 == 0 ? 1 : 3);
    };

    for (int i = 0; i < count; i++)
    {
        Role role = plans[i].role;
        if (role != Role::Enclosure && role != Role::InnerEnclosure && role != Role::Outer && role != Role::Gate &&
            role != Role::Inner)
            build(i);
    }

    // The inner line reaches out to its towers, as wide as the ring round the main building has to be
    float ringNeed = 0.0f;
    for (int i : roles[(int)Role::Main])
        ringNeed = Math::Max(ringNeed, built[i].Width()*0.5f + ringGap + 0.5f);

    float innerFlankWidth = roles[(int)Role::InnerFlank].size() >= 2 ? built[roles[(int)Role::InnerFlank][0]].Width() : 0.0f;
    for (int i : roles[(int)Role::Inner])
    {
        int want = (int)std::ceil((ringNeed - innerFlankWidth*0.5f)*2.0f/(float)roles[(int)Role::Inner].size());
        if (!roles[(int)Role::InnerEnclosure].empty())
            plans[i].width = Math::Max(plans[i].width, want);

        build(i);
    }

    // How wide the yard has to be: half of it from the road
    float need = 6.0f;
    const std::vector<int>& rows = roles[(int)Role::Row];
    for (int k = 0; k + 1 < (int)rows.size(); k += 2)
        need = Math::Max(need, minRoad + Math::Max(built[rows[k]].Width(), built[rows[k + 1]].Width()) + inset);

    const std::vector<int>& watches = roles[(int)Role::Watch];
    if (!watches.empty())
        need = Math::Max(need, built[watches[0]].Width() + 3.0f + inset);

    float asideWidth = 0.0f;
    for (int i : roles[(int)Role::Aside])
        asideWidth = Math::Max(asideWidth, built[i].Width());

    if (asideWidth > 0.0f)
        need = Math::Max(need, asideWidth + inset + 3.0f);

    float innerHalf = 0.0f;
    for (int i : roles[(int)Role::Inner])
        innerHalf += built[i].Width()*0.5f;

    for (int i : roles[(int)Role::InnerFlank])
        innerHalf += built[i].Width()*0.5f + joint;

    need = Math::Max(need, innerHalf + inset);
    for (int i : roles[(int)Role::Main])
        need = Math::Max(need, built[i].Width()*0.5f + inset);

    // The outer line reaches out to the towers of its ends; the side walls stand along their middles
    float flankWidth = 0.0f;
    const std::vector<int>& flankList = roles[(int)Role::Flank];
    if (flankList.size() >= 2)
        flankWidth = built[flankList[0]].Width();

    const std::vector<int>& outerList = roles[(int)Role::Outer];
    const std::vector<int>& gateList = roles[(int)Role::Gate];
    float lineHalf = need + 0.5f - flankWidth*0.5f;
    lineHalf = Math::Min(lineHalf, maxLine*0.5f - flankWidth);
    if (!gateList.empty())
    {
        int gate = gateList[0];
        StagePlan plan = plans[gate];
        if (outerList.empty())
            plan.width = Math::Max(plan.width, (int)std::ceil(lineHalf*2.0f));

        plans[gate] = plan;
        build(gate);

        float rest = Math::Max(0.0f, lineHalf - built[gate].Width()*0.5f);
        for (int i : outerList)
        {
            plans[i].width = Math::Max(plans[i].width, (int)std::ceil(rest));
            build(i);
        }
    }
    else
    {
        for (int i : outerList)
        {
            int want = (int)std::ceil(lineHalf*2.0f/(float)outerList.size());
            if (plans[i].span <= 0)
                plans[i].width = Math::Max(plans[i].width, want);

            build(i);
        }
    }

    auto rise = [&](int i) { return plans[i].rise; };

    // A line standing higher than the ones before it steps back by the slope up to it
    float climbed = 0.0f;
    auto climb = [&](const std::vector<int>& list)
    {
        float top = climbed;
        for (int i : list)
            top = Math::Max(top, rise(i));

        // A raised ground takes its apron and a slope at least
        float extra = top > climbed + 0.5f ? Math::Max((top - climbed)*climbGap, climbMin) : 0.0f;
        climbed = top;
        return extra;
    };
    auto faceOffset = [&](int i) { return plans[i].layout == Layout::Fort ? 1.0f : 0.0f; };
    float siteBack = -1e9f;
    float siteFront = 1e9f;
    auto put = [&](int i, float centerX, float frontY)
    {
        PlaceAt(built[i], centerX, frontY, rise(i));
        siteBack = Math::Max(siteBack, built[i].max.y);
        siteFront = Math::Min(siteFront, built[i].min.y);
    };

    // The outer line: the gate in the middle, the walls on both sides of it; without a gate the walls side by side
    const std::vector<int>& outer = roles[(int)Role::Outer];
    const std::vector<int>& gates = roles[(int)Role::Gate];
    bool line = !outer.empty() || !gates.empty();
    float left = 0.0f, right = 0.0f;
    if (!gates.empty())
    {
        int gate = gates[0];
        put(gate, 0.0f, -faceOffset(gate));
        left = built[gate].zoneMin.x;
        right = built[gate].zoneMax.x;
        for (int k = 0; k < (int)outer.size(); k++)
        {
            int i = outer[k];
            float width = built[i].Width();
            if (k%2 == 0)
            {
                put(i, left - joint - width*0.5f, -faceOffset(i));
                left -= width + joint;
            }
            else
            {
                put(i, right + joint + width*0.5f, -faceOffset(i));
                right += width + joint;
            }
        }
    }
    else if (!outer.empty())
    {
        float total = 0.0f;
        for (int i : outer)
            total += built[i].Width() + joint;

        float x = -total*0.5f;
        for (int i : outer)
        {
            put(i, x + built[i].Width()*0.5f, -faceOffset(i));
            x += built[i].Width() + joint;
        }

        left = -total*0.5f;
        right = total*0.5f;
    }
    else
    {
        left = -road;
        right = road;
    }

    float innerLeft = left, innerRight = right;
    float lineBack = line ? siteBack : 0.0f;
    climb(outer);
    climb(gates);
    float lineRise = climbed;

    // Towers at the ends of the line, standing across it
    float lineMiddle = 0.6f;
    const std::vector<int>& flanks = roles[(int)Role::Flank];
    float flankBack = lineBack;
    for (int k = 0; k < (int)flanks.size(); k++)
    {
        int i = flanks[k];
        float width = built[i].Width();
        float front = line ? lineMiddle - built[i].Depth()*0.5f : 0.0f;
        if (k%2 == 0)
        {
            put(i, left - joint - width*0.5f, front);
            left -= width + joint;
        }
        else
        {
            put(i, right + joint + width*0.5f, front);
            right += width + joint;
        }

        flankBack = Math::Max(flankBack, built[i].max.y);
    }

    // The yard reaches to the side walls, which stand along the middles of the end towers, or at the ends of the line
    float sideHalf = flanks.size() >= 2 ? Math::Min(-(built[flanks[0]].zoneMin.x + built[flanks[0]].zoneMax.x)*0.5f,
                                                     (built[flanks[1]].zoneMin.x + built[flanks[1]].zoneMax.x)*0.5f) :
                                          Math::Min(-innerLeft, innerRight);
    float half = Math::Max(sideHalf - 0.5f, 6.0f);
    bool anyFront = line || !flanks.empty();
    float cursor = anyFront ? Math::Max(lineBack, flankBack) + lineGap : 0.0f;

    // Watchtowers inside the corners of the line, in pairs never closer than a gap; a lonely one in the right corner
    cursor += climb(watches);
    float watchBack = cursor - lineGap;
    for (int k = 0; k < (int)watches.size(); k++)
    {
        int i = watches[k];
        float width = built[i].Width();
        float front = cursor + (float)(k/2)*(built[i].Depth() + lineGap);
        bool leftSide = k%2 == 0 && k + 1 < (int)watches.size();

        float x = Math::Max(half - inset - width*0.5f, width*0.5f + 3.0f);
        put(i, leftSide ? -x : x, front);
        watchBack = Math::Max(watchBack, built[i].max.y);
    }

    if (!watches.empty())
        cursor = watchBack + lineGap;

    // Rows of buildings on both sides of the road, their fronts to the gate; the last odd one in the middle
    for (int k = 0; k + 1 < (int)rows.size(); k += 2)
    {
        float widest = Math::Max(built[rows[k]].Width(), built[rows[k + 1]].Width());
        road = Math::Clamp(half - inset - widest, 1.5f, road);
    }

    cursor += climb(rows);
    float rowFront = cursor, rowBack = cursor - lineGap;
    float usedLeft = road, usedRight = road;
    int pairs = (int)rows.size()/2*2;
    for (int k = 0; k < (int)rows.size(); k++)
    {
        int i = rows[k];
        float width = built[i].Width();
        if (k >= pairs)
        {
            float front = usedLeft > road || usedRight > road ? rowBack + lineGap : rowFront;
            put(i, 0.0f, front);
            rowBack = Math::Max(rowBack, built[i].max.y);
            break;
        }

        bool leftSide = k%2 == 0;
        float& used = leftSide ? usedLeft : usedRight;
        if (used > road && used + width > half - inset + 0.01f)
        {
            rowFront = rowBack + lineGap;
            usedLeft = usedRight = road;
        }

        put(i, leftSide ? -(used + width*0.5f) : used + width*0.5f, rowFront);
        used += width + houseGap;
        rowBack = Math::Max(rowBack, built[i].max.y);
    }

    if (!rows.empty())
        cursor = rowBack + lineGap;

    // Buildings along the inner sides, facing the yard
    const std::vector<int>& asides = roles[(int)Role::Aside];
    cursor += climb(asides);
    float bandFront = cursor, bandBack = cursor - lineGap;
    float sideLeft = bandFront, sideRight = bandFront;
    for (int k = 0; k < (int)asides.size(); k++)
    {
        int i = asides[k];
        bool leftSide = k%2 == 0;
        float width = built[i].Width();
        float& at = leftSide ? sideLeft : sideRight;
        put(i, leftSide ? -half + inset + width*0.5f : half - inset - width*0.5f, at);
        at = built[i].max.y + houseGap;
        bandBack = Math::Max(bandBack, built[i].max.y);
    }

    // The inner line before the main building, its towers at the ends
    float ringLeft = 0.0f, ringRight = 0.0f, ringStart = 0.0f;
    const std::vector<int>& inner = roles[(int)Role::Inner];
    const std::vector<int>& innerFlanks = roles[(int)Role::InnerFlank];
    if (!inner.empty() || !innerFlanks.empty())
    {
        if (!asides.empty())
            cursor = bandBack + lineGap;

        cursor += Math::Max(climb(inner), climb(innerFlanks));
        float total = 0.0f;
        for (int i : inner)
            total += built[i].Width() + joint;

        float x = -total*0.5f;
        float back = cursor;
        for (int i : inner)
        {
            put(i, x + built[i].Width()*0.5f, cursor - faceOffset(i));
            x += built[i].Width() + joint;
            back = Math::Max(back, built[i].max.y);
        }

        float innerL = inner.empty() ? -road : -total*0.5f;
        float innerR = inner.empty() ? road : total*0.5f;
        ringLeft = innerL;
        ringRight = innerR;
        ringStart = back;
        for (int k = 0; k < (int)innerFlanks.size(); k++)
        {
            int i = innerFlanks[k];
            float width = built[i].Width();
            float front = cursor + lineMiddle - built[i].Depth()*0.5f;
            if (k%2 == 0)
            {
                put(i, innerL - joint - width*0.5f, front);
                innerL -= width + joint;
            }
            else
            {
                put(i, innerR + joint + width*0.5f, front);
                innerR += width + joint;
            }

            back = Math::Max(back, built[i].max.y);
            if (k%2 == 0)
                ringLeft = (built[i].zoneMin.x + built[i].zoneMax.x)*0.5f;
            else
                ringRight = (built[i].zoneMin.x + built[i].zoneMax.x)*0.5f;
        }

        ringStart = back;
        cursor = back + lineGap;
    }

    // The main building at the back in the middle: between the buildings of the sides when it fits there
    for (int i : roles[(int)Role::Main])
    {
        float front = cursor;
        bool between = inner.empty() && innerFlanks.empty() && !asides.empty() &&
                       built[i].Width() <= 2.0f*(half - inset - asideWidth - houseGap);
        if (!asides.empty() && !between && inner.empty() && innerFlanks.empty())
            front = bandBack + lineGap;
        else if (between)
            front = bandFront;

        // A yard before it, and a raised one needs room for the slope up to it
        if (front > 0.0f)
            front += yardGap;

        front += climb({ i });
        put(i, 0.0f, front);
        cursor = built[i].max.y + lineGap;
    }

    // Outposts before the line: one in the middle, a pair on both sides. A bridge carries the road over the river before
    // the line, its deck along the road; the other outposts guard its far end on both sides of the road
    const std::vector<int>& fronts = roles[(int)Role::Front];
    float lineFront = siteFront < 1e8f ? siteFront : 0.0f;
    int bridge = -1;
    for (int i : fronts)
    {
        if (plans[i].layout == Layout::Bridge && bridge < 0)
            bridge = i;
    }

    if (bridge >= 0)
    {
        Turn(built[bridge], 1);
        float gap = (float)Math::Max(plans[bridge].gap, 3);
        put(bridge, 0.0f, lineFront - gap - built[bridge].Depth());
    }

    int guard = 0;
    for (int k = 0; k < (int)fronts.size(); k++)
    {
        int i = fronts[k];
        if (i == bridge)
            continue;

        if (bridge >= 0)
        {
            float x = Math::Max(built[bridge].Width()*0.5f, road) + 1.0f + built[i].Width()*0.5f;
            put(i, guard%2 == 0 ? -x : x, built[bridge].max.y + 0.5f);
            guard++;
            continue;
        }

        float gap = (float)Math::Max(plans[i].gap, 3);
        float front = lineFront - gap - built[i].Depth();
        bool pair = fronts.size() >= 2;
        float x = !pair ? plans[i].shift : (k%2 == 0 ? -1.0f : 1.0f)*Math::Max(half*0.55f, built[i].Width()*0.5f + road);
        put(i, x, front);
    }

    // Plain free structures stand where their plans say
    for (int i : roles[(int)Role::Free])
        put(i, plans[i].shift, plans[i].placed ? plans[i].front : cursor);

    // The walls round the main building from the towers of the inner line, and across behind it
    const std::vector<int>& ring = roles[(int)Role::InnerEnclosure];
    float ringEnd = siteBack + ringGap;
    for (int k = 0; k < (int)ring.size() && k < 3 && ringRight > ringLeft; k++)
    {
        int i = ring[k];
        StagePlan plan = plans[i];
        plan.span = 0;
        plan.width = k < 2 ? Math::Max(6, (int)std::ceil(ringEnd - ringStart) + 1) : Math::Max(6, (int)(ringRight - ringLeft) - 2);
        built[i] = BuildPart(seed, i, plan, k == 1 ? ring[0] : -1);
        Turn(built[i], k == 0 ? 3 : (k == 1 ? 1 : 2));
        if (k < 2)
            put(i, k == 0 ? ringLeft : ringRight, ringStart);
        else
            put(i, (ringLeft + ringRight)*0.5f, ringEnd - 0.5f);
    }

    // The walls round the site stand well out of the line's ends: a wide yard round what is to break. From the ends of
    // the line out to the corners, along the sides to behind the main building, and across the back
    const std::vector<int>& enclosure = roles[(int)Role::Enclosure];
    if (!enclosure.empty())
    {
        float lineLeft = left, lineRight = right;
        float siteHalf = Math::Max(half + Math::Clamp(half*0.6f, 6.0f, 11.0f), Math::Max(-lineLeft, lineRight) + 3.0f);
        float sideX = -siteHalf - 0.5f;
        float sideXRight = siteHalf + 0.5f;
        bool fronts = enclosure.size() >= 5;
        float start = fronts ? -faceOffset(enclosure[0]) :
                      flanks.size() >= 2 ? Math::Max(built[flanks[0]].max.y, built[flanks[1]].max.y) : lineBack;
        float back = siteBack + (ring.empty() ? 1.5f : lineGap*0.6f);
        float end = back;

        // Where the ground rises behind the line - a hill fort, the terraces of a mountain - the walls close the low
        // ground and end at the foot of the slope. The wall across the back stands behind what stands highest, on its
        // ground: never between the battery and the last structures
        int raised = -1;
        float raisedLeft = 1e9f, raisedRight = -1e9f;
        for (int i = 0; i < count; i++)
        {
            Role role = plans[i].role;
            if (role == Role::Enclosure || role == Role::Front || rise(i) <= lineRise + 4.5f)
                continue;

            raisedLeft = Math::Min(raisedLeft, built[i].min.x);
            raisedRight = Math::Max(raisedRight, built[i].max.x);
            if (role == Role::InnerEnclosure)
                continue;

            if (raised < 0 || rise(i) > rise(raised))
                raised = i;

            // Its yard, the apron before it and the slope down (Castle::LandPlateaus), in units
            float foot = built[i].min.y - 3.0f - 5.0f - Math::Max(10.0f, (rise(i) - lineRise)*climbGap) - 1.0f;
            end = Math::Min(end, Math::Max(foot, start + 6.0f));
        }

        if (raised >= 0 && enclosure.size() >= 3)
            plans[enclosure[2]].rise = rise(raised);

        for (int k = 0; k < (int)enclosure.size() && k < 5; k++)
        {
            int i = enclosure[k];
            StagePlan plan = plans[i];
            plan.span = 0;
            float outward = k == 3 ? lineLeft - joint - (sideX - 0.5f) : (sideXRight + 0.5f) - lineRight - joint;
            float across = raised >= 0 ? Math::Min(raisedRight - raisedLeft + 8.0f, sideXRight - sideX) : sideXRight - sideX;
            plan.width = k < 2 ? Math::Max(6, (int)std::ceil(end - start) + 1) :
                         k == 2 ? Math::Max(6, (int)across - 2) : Math::Max(2, (int)std::ceil(outward) + 1);
            built[i] = BuildPart(seed, i, plan, k == 1 ? enclosure[0] : (k == 4 ? enclosure[3] : -1));
            if (k == 0)
            {
                Turn(built[i], 3);
                put(i, sideX, start);
            }
            else if (k == 1)
            {
                Turn(built[i], 1);
                put(i, sideXRight, start);
            }
            else if (k == 2)
            {
                Turn(built[i], 2);
                if (raised >= 0)
                    put(i, (raisedLeft + raisedRight)*0.5f, back - 0.5f);
                else
                    put(i, (sideX + sideXRight)*0.5f, end - 0.5f);
            }
            else if (k == 3)
                put(i, lineLeft - joint - built[i].Width()*0.5f, -faceOffset(i));
            else
                put(i, lineRight + joint + built[i].Width()*0.5f, -faceOffset(i));
        }
    }

    for (int i = 0; i < count; i++)
    {
        CastlePartDef& part = mOut->parts[i];
        part.boundsMin = built[i].min;
        part.boundsMax = built[i].max;
        part.zoneMin = built[i].zoneMin;
        part.zoneMax = built[i].zoneMax;
        part.base = plans[i].rise;
        part.across = built[i].across;
        part.role = (int)plans[i].role;
    }
}

// Stages by the numbers the plans give, in their order; a structure without one is a stage of its own. A stage
// spans its structures, the walls that only frame the site aside
void CastleArchitect::AssignStages(const Vector<StagePlan>& plans)
{
    std::vector<int> keys;
    for (int i = 0; i < plans.Count(); i++)
        keys.push_back(plans[i].stage >= 0 ? plans[i].stage : 100000 + i);

    std::vector<int> sorted = keys;
    std::sort(sorted.begin(), sorted.end());
    sorted.erase(std::unique(sorted.begin(), sorted.end()), sorted.end());

    mOut->stages.Clear();
    mOut->stages.Resize((int)sorted.size());
    Vector<bool> started;
    started.Resize((int)sorted.size());
    for (int i = 0; i < (int)sorted.size(); i++)
        started[i] = false;

    for (int pass = 0; pass < 2; pass++)
    {
        for (int i = 0; i < plans.Count(); i++)
        {
            int stage = (int)(std::lower_bound(sorted.begin(), sorted.end(), keys[i]) - sorted.begin());
            CastlePartDef& part = mOut->parts[i];
            part.stage = stage;

            // The framing walls count only for a stage of nothing else
            bool decor = plans[i].role == Role::Enclosure || plans[i].role == Role::InnerEnclosure;
            if (decor != (pass == 1) || (pass == 1 && started[stage]))
                continue;

            CastleStageDef& def = mOut->stages[stage];
            if (!started[stage])
            {
                def.boundsMin = part.boundsMin;
                def.boundsMax = part.boundsMax;
                def.zoneMin = part.zoneMin;
                def.zoneMax = part.zoneMax;
                def.base = part.base;
                def.name = part.name;
                started[stage] = true;
            }
            else
            {
                def.boundsMin = Vec3F(Math::Min(def.boundsMin.x, part.boundsMin.x), Math::Min(def.boundsMin.y, part.boundsMin.y),
                                      Math::Min(def.boundsMin.z, part.boundsMin.z));
                def.boundsMax = Vec3F(Math::Max(def.boundsMax.x, part.boundsMax.x), Math::Max(def.boundsMax.y, part.boundsMax.y),
                                      Math::Max(def.boundsMax.z, part.boundsMax.z));
                def.zoneMin = Vec3F(Math::Min(def.zoneMin.x, part.zoneMin.x), Math::Min(def.zoneMin.y, part.zoneMin.y),
                                    Math::Min(def.zoneMin.z, part.zoneMin.z));
                def.zoneMax = Vec3F(Math::Max(def.zoneMax.x, part.zoneMax.x), Math::Max(def.zoneMax.y, part.zoneMax.y),
                                    Math::Max(def.zoneMax.z, part.zoneMax.z));
                def.base = Math::Min(def.base, part.base);
                def.name += String("+") + part.name;
            }

            def.across = def.across || part.across;
        }
    }

    for (auto& piece : mOut->pieces)
        piece.stage = piece.part >= 0 && piece.part < mOut->parts.Count() ? mOut->parts[piece.part].stage : 0;
}

Vector<CastleArchitect::StagePlan> CastleArchitect::DefaultPlan(int level, int seed)
{
    Vector<StagePlan> plans;
    StagePlan plan;

    UInt hash = (UInt)seed*747796405u + 2891336453u;
    auto roll = [&](int count) { hash = hash*1664525u + 1013904223u; return (int)((hash >> 8)%(UInt)count); };

    if (level <= 1)
    {
        plan.layout = Layout::House;
        plan.width = 7;
        plan.wall = M::Planks;
        plan.barrels = 1;
        plans.Add(plan);
    }
    else if (level <= 3)
    {
        plan.layout = level == 2 ? Layout::Tower : Layout::House;
        plan.width = level == 2 ? 6 : 10;
        plan.wall = level == 2 ? M::Sandstone : M::Adobe;
        plan.barrels = 1;
        plans.Add(plan);
    }
    else if (level <= 6)
    {
        StagePlan front;
        front.layout = level%2 == 0 ? Layout::Palisade : Layout::Wall;
        front.width = 16;
        front.wall = M::Sandstone;
        front.barrels = 2;
        plans.Add(front);

        plan.layout = Layout::Keep;
        plan.width = 14 + level/2;
        plan.wall = M::Stone;
        plan.budget = 340;
        plan.barrels = 1;
        plans.Add(plan);
    }
    else
    {
        StagePlan outer;
        outer.layout = roll(2) == 0 ? Layout::Palisade : Layout::Wall;
        outer.width = 18;
        outer.wall = M::Sandstone;
        outer.barrels = 2;
        outer.budget = 200;
        plans.Add(outer);

        StagePlan fort;
        fort.layout = Layout::Fort;
        fort.width = 20;
        fort.wall = level >= 10 ? M::Granite : M::Stone;
        fort.iron = level >= 10 ? 0.5f : 0.2f;
        fort.barrels = 2;
        fort.crates = 1;
        fort.budget = 300;
        plans.Add(fort);

        plan.layout = Layout::Keep;
        plan.width = Math::Min(16 + level/3, 22);
        plan.wall = level >= 12 ? M::Granite : M::Stone;
        plan.iron = level >= 12 ? 0.6f : 0.25f;
        plan.barrels = 2;
        plan.budget = 380;
        plans.Add(plan);
    }

    return plans;
}

UInt CastleArchitect::Next()
{
    mRandomState ^= mRandomState << 13;
    mRandomState ^= mRandomState >> 17;
    mRandomState ^= mRandomState << 5;
    return mRandomState;
}

int CastleArchitect::Range(int from, int to)
{
    if (to <= from)
        return from;

    return from + (int)(Next()%(UInt)(to - from + 1));
}

float CastleArchitect::Unit()
{
    return (float)(Next() & 0xFFFFFF)/(float)0x1000000;
}

bool CastleArchitect::Chance(float probability)
{
    return Unit() < probability;
}

int CastleArchitect::Height(int courses) const
{
    return Math::Max(4, Math::RoundToInt((float)courses*mHeightScale));
}

CastleArchitect::Top CastleArchitect::PickTop(bool keep)
{
    float roll = Unit();
    if (mPlan.roof >= 0 && mPlan.roof <= (int)Top::Pyramid)
        return (Top)mPlan.roof;

    if (keep)
    {
        if (roll < 0.3f) return Top::Cone;
        if (roll < 0.6f) return Top::Pyramid;
        if (roll < 0.8f) return Top::Battlements;
        return Top::Overhang;
    }

    if (roll < 0.4f) return Top::Cone;
    if (roll < 0.65f) return Top::Battlements;
    if (roll < 0.9f) return Top::Overhang;
    return Top::Pyramid;
}

void CastleArchitect::LayoutKeep(int archetype)
{
    switch (archetype)
    {
        case 0: LayoutFortress(); break;
        case 1: LayoutCitadel(); break;
        case 2: LayoutSpires(); break;
        case 3: LayoutRow(); break;
        default: LayoutZiggurat(); break;
    }
}

// Two corner towers, a gate wall with a walkway between them and a keep behind
void CastleArchitect::LayoutFortress()
{
    int width = Math::Max(mWidth, 14);
    int towerSize = Range(5, 6);
    int towerHeight = Height(Range(10, 13));

    TowerPlan left;
    left.sx = left.sy = towerSize;
    left.tiers.Add(towerHeight);
    left.top = PickTop(false);
    left.flag = Chance(0.6f);
    left.storey = Range(4, 5);

    TowerPlan right = left;
    right.x0 = width - towerSize;

    WallPlan wall;
    wall.a0 = towerSize;
    wall.a1 = width - towerSize;
    wall.c = Range(1, 2);
    wall.courses = Math::Max(4, Math::Min(Height(Range(6, 8)), towerHeight - 3));
    wall.walkway = wall.a1 - wall.a0 >= 4;
    wall.gateWidth = wall.a1 - wall.a0 >= 8 ? 3 : 2;
    wall.gateHeight = Math::Min(Range(3, 4), wall.courses - 2);

    TowerPlan keep;
    keep.sx = Range(6, 8);
    if ((width - keep.sx)%2 != 0)
        keep.sx++;

    keep.sy = Range(5, 6);
    keep.x0 = (width - keep.sx)/2;
    keep.y0 = wall.c + 4;

    // Eaves and crowns of neighbours need two units between the towers: a keep too wide to stand
    // between the corner towers goes behind them
    if (keep.sx + 4 > width - 2*towerSize)
        keep.y0 = Math::Max(keep.y0, towerSize + 2);

    int keepHeight = Height(Range(9, 12));
    bool tiered = Chance(0.6f);
    int upperHeight = Height(Range(5, 7));
    keep.tiers.Add(tiered ? keepHeight : keepHeight + upperHeight - 2);
    if (tiered)
        keep.tiers.Add(upperHeight);

    keep.top = PickTop(true);
    keep.flag = true;
    keep.door = true;
    keep.windows = 0.7f;
    keep.storey = Range(4, 5);

    mTowers.Add(left);
    mTowers.Add(right);
    mTowers.Add(keep);
    mWalls.Add(wall);
}

// A stepped keep flanked by two turrets, with a low bailey wall in front
void CastleArchitect::LayoutCitadel()
{
    int turretSize = 5;
    int keepWidth = Math::Clamp(mWidth - 2*turretSize, 6, 10);
    int total = keepWidth + 2*turretSize;

    TowerPlan keep;
    keep.x0 = turretSize;
    keep.y0 = 1;
    keep.sx = keepWidth;
    keep.sy = Range(6, 7);
    keep.tiers.Add(Height(Range(8, 10)));
    keep.tiers.Add(Height(Range(5, 7)));

    bool thirdTier = Chance(0.5f);
    int thirdHeight = Height(Range(4, 5));
    if (thirdTier && keepWidth >= 8)
        keep.tiers.Add(thirdHeight);

    keep.top = PickTop(true);
    keep.flag = true;
    keep.door = true;
    keep.tight = true;
    keep.windows = 0.7f;

    TowerPlan left;
    left.tight = true;
    left.sx = left.sy = turretSize;
    left.tiers.Add(Height(Range(11, 15)));
    left.top = Chance(0.6f) ? Top::Cone : Top::Overhang;
    left.flag = Chance(0.7f);
    left.storey = Range(4, 5);

    TowerPlan right = left;
    right.x0 = turretSize + keepWidth;

    WallPlan bailey;
    bailey.a0 = 0;
    bailey.a1 = total;
    bailey.c = -5;
    bailey.courses = Height(Range(4, 5));
    bailey.gateWidth = total >= 18 ? 4 : 3;
    bailey.gateHeight = Math::Min(3, bailey.courses - 1);
    if (bailey.gateHeight > bailey.courses - 2)
        bailey.courses = bailey.gateHeight + 2;

    WallPlan leftReturn;
    leftReturn.alongX = false;
    leftReturn.a0 = -4;
    leftReturn.a1 = 0;
    leftReturn.c = 0;
    leftReturn.courses = bailey.courses;

    WallPlan rightReturn = leftReturn;
    rightReturn.c = total - 1;
    rightReturn.side = -1;

    mTowers.Add(keep);
    mTowers.Add(left);
    mTowers.Add(right);
    mWalls.Add(bailey);
    mWalls.Add(leftReturn);
    mWalls.Add(rightReturn);
}

// Two tall slim towers joined by a bridge wall over a wide arch, a small keep behind
void CastleArchitect::LayoutSpires()
{
    int towerSize = 5;
    int gap = Math::Clamp(mWidth - 2*towerSize, 4, 8);

    TowerPlan left;
    left.sx = left.sy = towerSize;
    left.tiers.Add(Height(Range(15, 19)));
    left.top = Chance(0.7f) ? Top::Cone : Top::Overhang;
    left.flag = true;
    left.windows = 0.8f;
    left.storey = Range(4, 5);

    TowerPlan right = left;
    right.x0 = towerSize + gap;

    WallPlan bridge;
    bridge.a0 = towerSize;
    bridge.a1 = towerSize + gap;
    bridge.c = 2;
    bridge.courses = Height(Range(9, 11));
    bridge.gateWidth = gap - 2;
    bridge.gateHeight = bridge.courses - 3;
    bridge.gateDoors = false;

    TowerPlan keep;
    keep.sx = gap + 2;
    keep.sy = 5;
    keep.x0 = towerSize - 1;
    keep.y0 = towerSize + 2;
    keep.tiers.Add(Height(Range(8, 11)));
    keep.top = PickTop(true);
    keep.flag = Chance(0.5f);
    keep.windows = 0.6f;

    mTowers.Add(left);
    mTowers.Add(right);
    mTowers.Add(keep);
    mWalls.Add(bridge);
}

// Three towers in a row joined by walls, the middle one tiered and the tallest
void CastleArchitect::LayoutRow()
{
    int sideSize = Range(5, 6);
    int centerSize = Range(6, 7);
    int gap = Math::Max(3, (mWidth - 2*sideSize - centerSize)/2);

    TowerPlan left;
    left.sx = left.sy = sideSize;
    left.tiers.Add(Height(Range(9, 13)));
    left.top = PickTop(false);
    left.flag = Chance(0.5f);
    left.storey = Range(4, 5);

    TowerPlan right = left;
    right.x0 = sideSize + 2*gap + centerSize;

    TowerPlan center;
    center.x0 = sideSize + gap;
    center.y0 = -1;
    center.sx = center.sy = centerSize;
    center.tiers.Add(Height(Range(10, 12)));
    center.tiers.Add(Height(Range(5, 7)));
    center.top = PickTop(true);
    center.flag = true;
    center.door = true;
    center.windows = 0.7f;

    WallPlan leftWall;
    leftWall.a0 = sideSize;
    leftWall.a1 = sideSize + gap;
    leftWall.c = Range(1, 2);
    leftWall.courses = Math::Max(3, Math::Min(Height(Range(5, 7)), left.tiers[0] - 2));
    leftWall.walkway = gap >= 4;

    WallPlan rightWall = leftWall;
    rightWall.a0 = sideSize + gap + centerSize;
    rightWall.a1 = rightWall.a0 + gap;

    mTowers.Add(left);
    mTowers.Add(right);
    mTowers.Add(center);
    mWalls.Add(leftWall);
    mWalls.Add(rightWall);
}

// One massive stepped tower with small turrets at the front corners
void CastleArchitect::LayoutZiggurat()
{
    TowerPlan base;
    base.sx = Math::Clamp(mWidth - 6, 9, 12);
    base.sy = Range(7, 8);
    base.tiers.Add(Height(Range(4, 5)));
    base.tiers.Add(Height(Range(4, 5)));
    base.tiers.Add(Height(Range(4, 6)));
    base.top = PickTop(true);
    base.flag = true;
    base.door = true;
    base.tight = true;
    base.windows = 0.6f;

    TowerPlan left;
    left.tight = true;
    left.x0 = -5;
    left.sx = left.sy = 5;
    left.tiers.Add(Height(Range(8, 11)));
    left.top = Chance(0.7f) ? Top::Cone : Top::Battlements;
    left.flag = Chance(0.6f);

    TowerPlan right = left;
    right.x0 = base.sx;

    mTowers.Add(base);
    mTowers.Add(left);
    mTowers.Add(right);
}

// One or two houses side by side: walls of the stage's material, a gable or a hipped roof
void CastleArchitect::LayoutHouse()
{
    int count = mWidth >= 13 ? 2 : 1;
    int sx = Math::Clamp(count == 2 ? (mWidth - 2)/2 : mWidth, 5, 10);
    int x = 0;

    for (int i = 0; i < count; i++)
    {
        TowerPlan house;
        house.x0 = x;
        house.y0 = i == 1 ? Range(0, 2) : 0;
        house.sx = sx - (i == 1 ? Range(0, 2) : 0);
        house.sy = Range(5, 6);
        house.tiers.Add(Height(Range(5, 6)));
        if (sx >= 8 && Chance(0.5f))
            house.tiers[0] += Height(4);

        house.top = mPlan.roof >= 0 ? (Top)mPlan.roof : (Chance(0.75f) ? Top::Gable : Top::Pyramid);
        house.flag = mPlan.height >= 1.4f || Chance(0.35f);
        house.door = true;
        house.windows = 0.8f;
        house.storey = 5;

        // A polygon is as deep as it is wide, and the next one keeps its eaves off its corners
        int extra = 0;
        if (mPlan.shape != Footprint::Rect)
        {
            house.sx = Math::Min(house.sx, 8);
            house.sy = house.sx;
            house.sides = SidesOf(mPlan.shape, house.sx);
            if (mPlan.wall == M::Planks)
                house.sides = Math::Min(house.sides, 10);

            Ring ring = MakeRing(house);
            float right = -1e9f;
            for (auto& corner : ring.Outline(ring.apothem))
                right = Math::Max(right, corner.x - ring.center.x);

            extra = Math::Max(0, (int)std::ceil(right*2.0f - (float)house.sx - 0.01f)) + 1;
        }

        mHouses.Add(house);

        x += house.sx + 2 + extra;
    }
}

// A lonely tower: a watchtower of one tier or a keep of two
void CastleArchitect::LayoutTower()
{
    TowerPlan tower;
    tower.sx = Math::Clamp(mWidth, 5, 7);
    tower.sy = tower.sx;
    tower.tiers.Add(Height(Range(9, 12)));
    if (tower.sx >= 7 && Chance(0.5f))
        tower.tiers.Add(Height(Range(4, 6)));

    tower.top = PickTop(true);
    tower.flag = true;
    tower.door = true;
    tower.windows = 0.7f;
    tower.storey = Range(4, 5);
    tower.sides = SidesOf(mPlan.shape, tower.sx);
    mTowers.Add(tower);
}

// A curtain wall across the field with a gate, between two towers for a fort
// A curtain wall across the field with a gate, between two towers for a fort. A long one runs on to both
// sides out of sight: only its middle is to break
void CastleArchitect::LayoutWall(bool towers)
{
    int width = Math::Max(mWidth, towers ? 14 : 8);
    int total = Math::Max(width, mPlan.span);
    int left = (total - width)/2;
    int towerSize = towers ? Range(4, 5) : 0;

    if (total > width)
    {
        mZone0 = (float)left;
        mZone1 = (float)(left + width);
    }

    WallPlan wall;
    wall.a0 = left + towerSize;
    wall.a1 = left + width - towerSize;
    wall.c = towers ? 1 : 0;
    wall.courses = Height(Range(8, 10));
    wall.walkway = wall.a1 - wall.a0 >= 5;
    wall.gateWidth = wall.a1 - wall.a0 >= 9 ? 3 : 2;
    wall.gateHeight = Math::Min(Range(4, 5), wall.courses - 3);

    // A wall that only frames the site is plain masonry
    if (mPlan.role == Role::Enclosure)
    {
        wall.walkway = false;
        wall.gateWidth = 0;
        wall.gateHeight = 0;
    }

    mWalls.Add(wall);

    if (total > width)
    {
        WallPlan side = wall;
        side.gateWidth = 0;
        side.gateHeight = 0;
        side.a0 = 0;
        side.a1 = left;
        side.walkway = side.a1 - side.a0 >= 5;
        mWalls.Add(side);

        side.a0 = left + width;
        side.a1 = total;
        mWalls.Add(side);
    }

    if (!towers)
        return;

    TowerPlan leftTower;
    leftTower.x0 = left;
    leftTower.sx = leftTower.sy = towerSize;
    leftTower.tiers.Add(Math::Max(wall.courses + 3, Height(Range(11, 13))));
    leftTower.top = PickTop(false);
    leftTower.flag = Chance(0.6f);
    leftTower.storey = Range(4, 5);
    leftTower.windows = 0.4f;

    TowerPlan rightTower = leftTower;
    rightTower.x0 = left + width - towerSize;

    mTowers.Add(leftTower);
    mTowers.Add(rightTower);
}

void CastleArchitect::EmitTower(const TowerPlan& tower)
{
    if (tower.sides > 0)
    {
        EmitRingTower(tower);
        return;
    }

    int tiersCount = 0;
    for (int i = 0; i < tower.tiers.Count(); i++)
    {
        if (tower.sx - 2*i < 4 || tower.sy - 2*i < 4)
            break;

        tiersCount++;
    }

    mBands = mPlan.iron > 0.0f && Chance(mPlan.iron);

    float z = 0.0f;
    int support = -1;

    for (int i = 0; i < tiersCount; i++)
    {
        int x0 = tower.x0 + i;
        int y0 = tower.y0 + i;
        int sx = tower.sx - 2*i;
        int sy = tower.sy - 2*i;
        int courses = tower.tiers[i];
        float cx = (float)x0 + (float)sx*0.5f;
        float cy = (float)y0 + (float)sy*0.5f;

        bool door = tower.door && i == 0;
        Vector<Opening> openings = MakeOpenings(tower, x0, y0, sx, sy, courses, door);

        EmitTube(x0, y0, sx, sy, z, courses, openings, i == 0, true);
        EmitGlass(openings, x0, y0, sx, sy, z);

        if (door && !openings.IsEmpty() && openings[0].face == 0 && openings[0].k0 == 0)
        {
            const Opening& opening = openings[0];
            float doorWidth = (float)(opening.a1 - opening.a0);
            float doorHeight = (float)opening.k1 - 0.06f;
            int material = Chance(mPlan.iron) ? M::Iron : M::Planks;
            int leaf = AddPiece(Kind::Door, material, Vec3F((float)opening.a0 + doorWidth*0.5f, (float)y0 + 0.5f, doorHeight*0.5f),
                                Vec3F(doorWidth - 0.06f, 0.3f, doorHeight), 0);
            AddJoint(leaf, -1, Vec3F((float)opening.a0 + doorWidth*0.5f, (float)y0 + 0.5f, 0.0f), 0.5f);
        }

        int plate = EmitFrame(x0, y0, sx, sy, z, courses, tower.storey, support);
        z += (float)courses;

        if (i + 1 < tiersCount)
        {
            // The cap lies on the walls of this tier and carries the narrower tier above
            int cap = AddPiece(Kind::Wood, M::Planks, Vec3F(cx, cy, z + kPlate*0.5f),
                               Vec3F((float)sx - kMortar, (float)sy - kMortar, kPlate), 1, 3.0f);
            AddJoint(cap, plate, Vec3F(cx, cy, z), 1.5f);
            support = cap;
            z += kPlate;
        }
        else
            EmitTop(tower, x0, y0, sx, sy, z, plate, tower.tight && tiersCount == 1);
    }

    mBands = false;
}

// A house: walls of masonry around a frame, or of boards nailed to posts, under a roof
void CastleArchitect::EmitHouse(const TowerPlan& house)
{
    if (house.sides > 0)
    {
        if (mPlan.wall == M::Planks)
            EmitRingPlankHouse(house);
        else
            EmitRingHouse(house);

        return;
    }

    if (mPlan.wall == M::Planks)
    {
        EmitPlankHouse(house);
        return;
    }

    int courses = house.tiers[0];
    Vector<Opening> openings = MakeOpenings(house, house.x0, house.y0, house.sx, house.sy, courses, true);

    EmitTube(house.x0, house.y0, house.sx, house.sy, 0.0f, courses, openings, true, true);
    EmitGlass(openings, house.x0, house.y0, house.sx, house.sy, 0.0f);

    if (!openings.IsEmpty() && openings[0].face == 0 && openings[0].k0 == 0)
    {
        const Opening& opening = openings[0];
        float doorWidth = (float)(opening.a1 - opening.a0);
        float doorHeight = (float)opening.k1 - 0.06f;
        int leaf = AddPiece(Kind::Door, M::Planks, Vec3F((float)opening.a0 + doorWidth*0.5f, (float)house.y0 + 0.5f, doorHeight*0.5f),
                            Vec3F(doorWidth - 0.06f, 0.3f, doorHeight), 0);
        AddJoint(leaf, -1, Vec3F((float)opening.a0 + doorWidth*0.5f, (float)house.y0 + 0.5f, 0.0f), 0.5f);
    }

    int plate = EmitFrame(house.x0, house.y0, house.sx, house.sy, 0.0f, courses, house.storey, -1);
    float top = (float)courses;

    if (house.top == Top::Gable)
        EmitGableRoof((float)house.x0, (float)house.y0, (float)(house.x0 + house.sx), (float)(house.y0 + house.sy), top, plate,
                      house.flag);
    else
        EmitRoof(false, (float)house.x0 + (float)house.sx*0.5f, (float)house.y0 + (float)house.sy*0.5f,
                 ((float)house.sx + 1.2f)*0.5f, ((float)house.sy + 1.2f)*0.5f, top, plate, house.flag, false);
}

// Boards stacked between four corner posts, a frame of beams on top of them carrying the roof
void CastleArchitect::EmitPlankHouse(const TowerPlan& house)
{
    const float board = 0.5f;   // Height of a board
    const float depth = 0.36f;  // Thickness of a board
    const float post = 0.5f;    // Section of a corner post

    float x0 = (float)house.x0;
    float y0 = (float)house.y0;
    float x1 = x0 + (float)house.sx;
    float y1 = y0 + (float)house.sy;
    float height = (float)house.tiers[0]*0.8f;
    int rows = Math::Max(4, (int)(height/board));
    height = (float)rows*board;

    Beam posts[4];
    float px[4] = { x0 + post*0.5f, x1 - post*0.5f, x1 - post*0.5f, x0 + post*0.5f };
    float py[4] = { y0 + post*0.5f, y0 + post*0.5f, y1 - post*0.5f, y1 - post*0.5f };
    for (int i = 0; i < 4; i++)
    {
        posts[i] = AddBeam(M::Timber, Vec3F(px[i], py[i], 0.0f), Vec3F(px[i], py[i], height), post, post, 1.2f, true);
        AddJoint(posts[i].a, -1, Vec3F(px[i], py[i], 0.0f), 1.5f);
    }

    // The front gets a door in the middle and the sides a window each
    float doorFrom = (x0 + x1)*0.5f - 0.75f;
    float doorTo = doorFrom + 1.5f;
    int doorRows = Math::Min(rows - 2, 6);
    int windowFrom = Math::Max(2, rows/2 - 1);
    int windowTo = Math::Min(rows - 2, windowFrom + 3);

    for (int face = 0; face < 4; face++)
    {
        bool alongX = face < 2;
        float a0 = (alongX ? x0 : y0) + post;
        float a1 = (alongX ? x1 : y1) - post;
        float c = face == 0 ? y0 + depth*0.5f : (face == 1 ? y1 - depth*0.5f : (face == 2 ? x0 + depth*0.5f : x1 - depth*0.5f));
        float middle = (a0 + a1)*0.5f;

        for (int row = 0; row < rows; row++)
        {
            float z = (float)row*board + board*0.5f;
            Vector<Vec2F> spans;
            if (face == 0 && row < doorRows)
            {
                spans.Add(Vec2F(a0, doorFrom));
                spans.Add(Vec2F(doorTo, a1));
            }
            else if (face >= 2 && row >= windowFrom && row < windowTo && a1 - a0 > 3.0f)
            {
                spans.Add(Vec2F(a0, middle - 0.7f));
                spans.Add(Vec2F(middle + 0.7f, a1));
            }
            else
                spans.Add(Vec2F(a0, a1));

            for (auto& span : spans)
            {
                float length = span.y - span.x;
                if (length < 0.3f)
                    continue;

                // Long rows are made of two boards meeting at a random place
                Vector<float> cuts;
                cuts.Add(span.x);
                if (length > 4.5f)
                    cuts.Add(span.x + length*(0.35f + 0.3f*Unit()));

                cuts.Add(span.y);

                for (int k = 0; k + 1 < cuts.Count(); k++)
                {
                    float from = cuts[k] + kMortar*0.5f;
                    float to = cuts[k + 1] - kMortar*0.5f;
                    int piece = AddPiece(Kind::Wood, M::Planks, Along(alongX, (from + to)*0.5f, c, z),
                                         Along(alongX, to - from, depth, board - kMortar), row%2 == 0 ? 1 : 3,
                                         0.6f + 0.1f*(to - from));
                    mStageBricks++;

                    // Nailed to the posts it touches
                    for (int p = 0; p < 4; p++)
                    {
                        Vec3F postPoint(px[p], py[p], z);
                        float along = alongX ? postPoint.x : postPoint.y;
                        float across = alongX ? postPoint.y : postPoint.x;
                        if (Math::Abs(across - c) > 0.6f)
                            continue;

                        if (Math::Abs(along - from) < 0.5f || Math::Abs(along - to) < 0.5f)
                            AddJoint(piece, BeamPiece(posts[p], postPoint), Along(alongX, Math::Abs(along - from) < 0.5f ? from : to, c, z),
                                     0.9f, JointKind::Tie);
                    }
                }
            }
        }

        // A pane in the window, a leaf in the door
        if (face >= 2 && a1 - a0 > 3.0f)
        {
            int glass = AddPiece(Kind::Glass, M::Glass, Along(false, middle, c, ((float)windowFrom + (float)windowTo)*board*0.5f),
                                 Along(false, 1.36f, 0.1f, (float)(windowTo - windowFrom)*board - 0.06f), 0);
            TieToNeighbours(glass, 2, 0.6f);
        }
    }

    int door = AddPiece(Kind::Door, M::Planks, Vec3F((doorFrom + doorTo)*0.5f, y0 + 0.3f, (float)doorRows*board*0.5f),
                        Vec3F(1.44f, 0.25f, (float)doorRows*board - 0.06f), 0);
    AddJoint(door, -1, Vec3F((doorFrom + doorTo)*0.5f, y0 + 0.3f, 0.0f), 0.5f);

    // Beams on the posts and a floor of boards on the beams
    float top = height;
    Beam front = AddBeam(M::Timber, Vec3F(x0 + post, y0 + post*0.5f, top + kTimber*0.5f), Vec3F(x1 - post, y0 + post*0.5f, top + kTimber*0.5f),
                         kTimber, kTimber, 1.2f, true);
    Beam back = AddBeam(M::Timber, Vec3F(x0 + post, y1 - post*0.5f, top + kTimber*0.5f), Vec3F(x1 - post, y1 - post*0.5f, top + kTimber*0.5f),
                        kTimber, kTimber, 1.2f, true);

    AddJoint(BeamPiece(front, Vec3F(x0, y0, top)), BeamPiece(posts[0], Vec3F(px[0], py[0], top)), Vec3F(px[0], py[0], top), 1.2f);
    AddJoint(BeamPiece(front, Vec3F(x1, y0, top)), BeamPiece(posts[1], Vec3F(px[1], py[1], top)), Vec3F(px[1], py[1], top), 1.2f);
    AddJoint(BeamPiece(back, Vec3F(x1, y1, top)), BeamPiece(posts[2], Vec3F(px[2], py[2], top)), Vec3F(px[2], py[2], top), 1.2f);
    AddJoint(BeamPiece(back, Vec3F(x0, y1, top)), BeamPiece(posts[3], Vec3F(px[3], py[3], top)), Vec3F(px[3], py[3], top), 1.2f);

    top += kTimber;
    int plate = AddPiece(Kind::Wood, M::Planks, Vec3F((x0 + x1)*0.5f, (y0 + y1)*0.5f, top + kPlate*0.5f),
                         Vec3F(x1 - x0 - kMortar, y1 - y0 - kMortar, kPlate), 1, 2.0f);
    AddJoint(plate, BeamPiece(front, Vec3F((x0 + x1)*0.5f, y0, top)), Vec3F((x0 + x1)*0.5f, y0 + post*0.5f, top), 1.0f);
    AddJoint(plate, BeamPiece(back, Vec3F((x0 + x1)*0.5f, y1, top)), Vec3F((x0 + x1)*0.5f, y1 - post*0.5f, top), 1.0f);
    top += kPlate;

    if (house.top == Top::Gable)
        EmitGableRoof(x0, y0, x1, y1, top, plate, house.flag);
    else
        EmitRoof(house.top == Top::Cone, (x0 + x1)*0.5f, (y0 + y1)*0.5f, (x1 - x0 + 1.2f)*0.5f, (y1 - y0 + 1.2f)*0.5f, top, plate,
                 house.flag, false);
}

CastleArchitect::Ring CastleArchitect::MakeRing(const TowerPlan& plan) const
{
    Ring ring;
    ring.center = Vec2F((float)plan.x0 + (float)plan.sx*0.5f, (float)plan.y0 + (float)plan.sy*0.5f);
    ring.sides = Math::Max(3, plan.sides);
    ring.apothem = (float)plan.sx*0.5f;
    return ring;
}

// A polygonal tower: tiers of polygonal masonry, each one unit narrower on every side than the one under it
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

// A polygonal house of masonry round a frame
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

// A polygonal house of boards: a post in every corner, its section the corner itself, boards nailed from post to post,
// a floor of planks on the walls carrying the roof
void CastleArchitect::EmitRingPlankHouse(const TowerPlan& house)
{
    const float depth = 0.36f; // Thickness of a board
    const float post = 0.6f;   // How deep a corner post reaches in

    // Many sides stand by each other: their posts are whole, a board is nailed at one end, by turns, and a drum is of
    // wider boards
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

        int a = AddUpright(kite, halves ? kMortar*0.25f : 0.0f, halves ? height*0.5f - kMortar*0.5f : height, Kind::Wood,
                           M::Timber, 0, 1.2f);
        int b = halves ? AddUpright(kite, height*0.5f + kMortar*0.25f, height*0.5f - kMortar*0.5f, Kind::Wood, M::Timber, 0, 1.2f) : a;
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
                    int piece = AddRingBlock(ring, side, from, to, false, false, outer - depth - kMortar, outer, z + kMortar*0.5f,
                                             board - kMortar, kMortar, Kind::Wood, M::Planks, row%2 == 0 ? 1 : 3,
                                             0.6f + 0.1f*(to - from - kMortar));
                    mOut->pieces[piece].outward = Vec3F();
                    mStageBricks++;

                    // Nailed to the posts it touches
                    for (int end = 0; end < 2; end++)
                    {
                        float along = end == 0 ? from : to;
                        if (Math::Abs(along - (end == 0 ? -span : span)) > 1e-3f || (many && run.y - run.x > 2.0f*span - 1e-3f &&
                                                                                         (row + side + end)%2 == 1))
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
                                     middle + 0.05f, (float)windowFrom*board + 0.03f, (float)(windowTo - windowFrom)*board - 0.06f,
                                     0.0f, Kind::Glass, M::Glass, 0, 1.0f);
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

// A door on the front side, windows on the storeys, as in MakeOpenings: a polygon of more sides gets fewer per side,
// and an opening keeps a jamb of masonry on both ends within its side
Vector<CastleArchitect::RingOpening> CastleArchitect::MakeRingOpenings(const TowerPlan& tower, const Ring& ring, int courses,
                                                                       bool door)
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

// Courses of a polygonal wall one unit thick. At every corner the course of one of its two sides runs on round it,
// taking the wedge of the corner, and the other one ends square against it; the next course the other way round, so
// the corners interlock as those of a rectangular tower do. A side is laid of bricks two to three units long with
// broken joints, cut round the openings, with timber lintels over them
void CastleArchitect::EmitRing(const Ring& ring, float z0, int courses, const Vector<RingOpening>& openings, bool plinth,
                               bool cornice, Vector<RingStone>& stones)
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
                    stone.piece = AddRingBlock(ring, side, span.from, span.to, atStart, atEnd, inner, ring.apothem, z, 1.0f, kMortar,
                                               Kind::Wood, M::Timber, 2, 1.5f);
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

// Panes in the windows, standing on the sill in the middle of the wall
void CastleArchitect::EmitRingGlass(const Ring& ring, const Vector<RingOpening>& openings, float z0)
{
    for (auto& opening : openings)
    {
        if (opening.k0 == 0 || !Chance(mPlan.glass))
            continue;

        float middle = ring.apothem - 0.5f;
        float height = (float)(opening.k1 - opening.k0) - 0.04f;
        int pane = AddRingBlock(ring, opening.side, opening.a0 + 0.03f, opening.a1 - 0.03f, false, false, middle - 0.06f,
                                middle + 0.06f, z0 + (float)opening.k0 + 0.02f, height, kMortar, Kind::Glass, M::Glass, 0, 1.0f);
        mOut->pieces[pane].outward = Vec3F();
        TieToNeighbours(pane, 2, 0.6f);
    }
}

// The frame inside a polygonal wall: the storeys of a square frame as wide as fits, its floors filling the ring. The
// stones the posts and the floors touch are tied to them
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

void CastleArchitect::EmitRingTop(const TowerPlan& tower, const Ring& ring, float z, int plate, const Vector<RingStone>& stones)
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

// A pyramid roof over a polygonal footprint: a hip rafter at every corner of the walls; a house's is half as steep as
// a tower's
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

// Merlons on every side of a polygonal wall, two on a long one; the corners stay open
void CastleArchitect::EmitRingMerlons(const Ring& ring, float z)
{
    float core = (ring.apothem - 1.0f)*ring.Slope();
    for (int side = 0; side < ring.sides; side++)
    {
        if (core*2.0f >= 3.4f)
        {
            float length = Math::Min(1.1f, core*0.6f);
            for (int k = -1; k <= 1; k += 2)
                AddRingBrick(ring, side, (float)k*core*0.5f - length*0.5f, (float)k*core*0.5f + length*0.5f, false, false, z, 0);
        }
        else
        {
            float length = Math::Min(1.2f, core*2.0f*0.55f);
            AddRingBrick(ring, side, -length*0.5f, length*0.5f, false, false, z, 0);
        }
    }
}

// A block on a side of a ring between the inner and the outer apothems, the gap off every face of it: a box along the
// side, or a prism with the wedge of the corner at either end, cut square across the next side at its inner corner
int CastleArchitect::AddRingBlock(const Ring& ring, int side, float from, float to, bool wedgeStart, bool wedgeEnd, float inner,
                                  float outer, float z, float height, float gap, Kind kind, int material, int tint, float strength)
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

int CastleArchitect::AddRingBrick(const Ring& ring, int side, float from, float to, bool wedgeStart, bool wedgeEnd, float z, int look)
{
    float length = to - from + (wedgeStart ? ring.Slope() : 0.0f) + (wedgeEnd ? ring.Slope() : 0.0f);
    mOut->bricks++;
    mStageBricks++;

    int material = mBrickMaterial;
    if (mBands && ((int)z)%4 == 2 && !(look & (kPlinth | kCornice)))
        material = M::Iron;

    int brick = AddRingBlock(ring, side, from, to, wedgeStart, wedgeEnd, ring.apothem - 1.0f, ring.apothem, z, 1.0f, kMortar,
                             Kind::Brick, material, Range(0, 3), 0.7f + 0.15f*length);
    SetRelief(brick, look);
    return brick;
}

int CastleArchitect::AddFloor(const Vector<Vec2F>& outline, float z, float thickness, int tint, float strength)
{
    return AddUpright(outline, z, thickness, Kind::Wood, M::Planks, tint, strength);
}

// An upright prism of the outline from above, standing on z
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

// Ties the stones of a polygonal wall that a timber touches: their courses overlap z0..z1 and, for a post, their inner
// faces pass by it. Every stone once, the ties of one timber no closer than the spacing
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

Vector<CastleArchitect::Opening> CastleArchitect::MakeOpenings(const TowerPlan& tower, int x0, int y0, int sx, int sy,
                                                               int courses, bool door)
{
    Vector<Opening> result;

    bool hasDoor = false;
    if (door && courses >= 5 && sx >= 5)
    {
        int width = sx >= 7 ? 2 : 1;

        Opening opening;
        opening.face = 0;
        opening.a0 = x0 + (sx - width)/2;
        opening.a1 = opening.a0 + width;
        opening.k0 = 0;
        opening.k1 = 3;
        result.Add(opening);

        hasDoor = true;
    }

    int base = 0;
    int remaining = courses;
    int storeyIndex = 0;
    while (remaining > 0)
    {
        int height = tower.storey;
        if (remaining - height < 3)
            height = remaining;

        for (int face = 0; face < 4; face++)
        {
            float chance = face == 1 ? tower.windows*0.5f : tower.windows;
            bool wanted = Chance(chance);
            bool wide = Chance(0.5f);

            int length = face < 2 ? sx : sy;
            int start = face < 2 ? x0 : y0;
            if (!wanted || length < 5 || height < 4)
                continue;

            if (face == 0 && storeyIndex == 0 && hasDoor)
                continue;

            Opening opening;
            opening.face = face;
            opening.k0 = base + (height >= 5 ? 2 : 1);
            opening.k1 = opening.k0 + 2;
            if (opening.k1 > courses - 1)
                continue;

            // Two units of masonry stay at both ends of the face, so the lintel always has a bearing
            int width = length >= 7 && wide ? 2 : 1;
            if (length == 9)
                width = 1;

            if (length >= 9)
            {
                opening.a0 = start + 2;
                opening.a1 = opening.a0 + width;
                result.Add(opening);

                opening.a0 = start + length - 2 - width;
                opening.a1 = opening.a0 + width;
                result.Add(opening);
            }
            else
            {
                opening.a0 = start + (length - width)/2;
                opening.a1 = opening.a0 + width;
                result.Add(opening);
            }
        }

        base += height;
        remaining -= height;
        storeyIndex++;
    }

    return result;
}

// Panes in the windows, standing on the sill in the middle of the wall
void CastleArchitect::EmitGlass(const Vector<Opening>& openings, int x0, int y0, int sx, int sy, float z0)
{
    for (auto& opening : openings)
    {
        if (opening.k0 == 0 || !Chance(mPlan.glass))
            continue;

        bool alongX = opening.face < 2;
        float c = opening.face == 0 ? (float)y0 + 0.5f : (opening.face == 1 ? (float)(y0 + sy) - 0.5f :
                                                         (opening.face == 2 ? (float)x0 + 0.5f : (float)(x0 + sx) - 0.5f));
        float length = (float)(opening.a1 - opening.a0) - 0.08f;
        float height = (float)(opening.k1 - opening.k0) - 0.04f;
        float along = (float)(opening.a0 + opening.a1)*0.5f;

        int pane = AddPiece(Kind::Glass, M::Glass, Along(alongX, along, c, z0 + (float)opening.k0 + 0.02f + height*0.5f),
                            Along(alongX, length, 0.1f, height), 0);
        TieToNeighbours(pane, 2, 0.6f);
    }
}

void CastleArchitect::EmitWall(WallPlan& wall)
{
    bool alongX = wall.alongX;
    int length = wall.a1 - wall.a0;
    if (length <= 0)
        return;

    mBands = mPlan.iron > 0.0f && Chance(mPlan.iron);

    // The frame stands behind, so the wall shows its other face
    int face = alongX ? (wall.side > 0 ? 0 : 1) : (wall.side > 0 ? 2 : 3);

    Vector<Opening> openings;
    if (wall.gateWidth > 0 && wall.gateHeight > 0 && length >= wall.gateWidth + 2)
    {
        Opening gate;
        gate.face = face;
        gate.a0 = wall.a0 + (length - wall.gateWidth)/2;
        gate.a1 = gate.a0 + wall.gateWidth;
        gate.k0 = 0;
        gate.k1 = wall.gateHeight;
        openings.Add(gate);

        if (wall.gateDoors)
            EmitGate(wall, gate.a0, wall.gateWidth, wall.gateHeight);
    }

    int faceKey = mNextFaceKey++;
    for (int k = 0; k < wall.courses; k++)
    {
        int look = (k == 0 ? kPlinth : 0) | (k == wall.courses - 1 ? kCornice : 0);
        EmitCourse(alongX, wall.a0, wall.a1, wall.c, (float)k, k, openings, face, faceKey, look);
    }

    float top = (float)wall.courses;
    float middle = (float)(wall.a0 + wall.a1)*0.5f;

    if (wall.walkway)
    {
        // A plank deck lies on the wall and on a beam carried by posts behind it
        float postsAcross = wall.side > 0 ? (float)wall.c + 2.5f : (float)wall.c - 1.5f;
        float deckAcross = wall.side > 0 ? (float)wall.c + 1.5f : (float)wall.c - 0.5f;
        float postHeight = top - kTimber;

        Beam beam = AddBeam(M::Timber, Along(alongX, (float)wall.a0 + 0.05f, postsAcross, top - kTimber*0.5f),
                            Along(alongX, (float)wall.a1 - 0.05f, postsAcross, top - kTimber*0.5f), kTimber, kTimber, 1.5f, true);

        int postsCount = Math::Max(2, (length + 2)/3);
        for (int i = 0; i < postsCount; i++)
        {
            float along = (float)wall.a0 + 0.5f + (float)i*((float)length - 1.0f)/(float)(postsCount - 1);
            int post = AddPiece(Kind::Wood, M::Timber, Along(alongX, along, postsAcross, postHeight*0.5f),
                                Along(alongX, kTimber, kTimber, postHeight), 0);
            AddJoint(post, -1, Along(alongX, along, postsAcross, 0.0f), 1.5f);

            Vec3F head = Along(alongX, along, postsAcross, postHeight);
            AddJoint(post, BeamPiece(beam, head), head, 1.0f);
        }

        wall.deck = AddPiece(Kind::Wood, M::Planks, Along(alongX, middle, deckAcross, top + kPlate*0.5f),
                             Along(alongX, (float)length - kMortar, 3.0f - kMortar, kPlate), 1, 2.5f);
        Vec3F rest = Along(alongX, middle, postsAcross, top);
        AddJoint(wall.deck, BeamPiece(beam, rest), rest, 1.0f);

        if (length >= 5)
            mTops.Add(Along(alongX, (float)wall.a0 + 1.5f, deckAcross + (wall.side > 0 ? 0.6f : -0.6f), top + kPlate));

        top += kPlate;
    }

    EmitMerlonRow(alongX, wall.a0, wall.a1, wall.c, top, face);
    mBands = false;
}

// Two leaves of planks in the gate, or an iron grating of bars welded where they cross
void CastleArchitect::EmitGate(const WallPlan& wall, int a0, int width, int height)
{
    bool alongX = wall.alongX;
    float across = (float)wall.c + 0.5f;

    if (Chance(mPlan.iron*1.5f))
    {
        float bar = 0.2f;
        int verticals = Math::Max(3, (int)((float)width/0.55f));
        float barHeight = (float)height - 0.06f;
        Vector<int> columns;

        for (int i = 0; i < verticals; i++)
        {
            float along = (float)a0 + ((float)i + 0.5f)*(float)width/(float)verticals;
            Beam column = AddBeam(M::Iron, Along(alongX, along, across + 0.12f, 0.0f), Along(alongX, along, across + 0.12f, barHeight),
                                  bar, bar, 1.0f, true);
            AddJoint(column.a, -1, Along(alongX, along, across + 0.12f, 0.0f), 0.8f);
            columns.Add(column.a);
            columns.Add(column.b >= 0 ? column.b : column.a);
        }

        for (int row = 1; row <= 2; row++)
        {
            float z = barHeight*(float)row/3.0f;
            int rail = AddPiece(Kind::Door, M::Iron, Along(alongX, (float)a0 + (float)width*0.5f, across - 0.08f, z),
                                Along(alongX, (float)width - 0.1f, bar, bar), 0, 1.0f);

            for (int i = 0; i < verticals; i++)
            {
                float along = (float)a0 + ((float)i + 0.5f)*(float)width/(float)verticals;
                int column = z < barHeight*0.5f ? columns[i*2] : columns[i*2 + 1];
                AddJoint(rail, column, Along(alongX, along, across + 0.02f, z), 1.0f);
            }
        }

        return;
    }

    float leafWidth = (float)width*0.5f;
    float leafHeight = (float)height - 0.06f;
    for (int i = 0; i < 2; i++)
    {
        float along = (float)a0 + leafWidth*((float)i + 0.5f);
        int leaf = AddPiece(Kind::Door, M::Planks, Along(alongX, along, across, leafHeight*0.5f),
                            Along(alongX, leafWidth - 0.04f, 0.3f, leafHeight), 0);
        AddJoint(leaf, -1, Along(alongX, along, across, 0.0f), 0.5f);
    }
}

// Timber behind a wall: posts standing against its back and a rail on them under its top course.
// The masonry that touches them gets tied to them, which is what holds a wall with a hole in it
void CastleArchitect::EmitWallFrame(const WallPlan& wall)
{
    bool alongX = wall.alongX;
    int length = wall.a1 - wall.a0;
    if (length < 3 || wall.courses < 3)
        return;

    float across = wall.side > 0 ? (float)wall.c + 1.0f + kGap + kTimber*0.5f : (float)wall.c - kGap - kTimber*0.5f;
    float top = (float)wall.courses;
    float postHeight = top - kTimber;

    int gate0 = 0, gate1 = 0;
    if (wall.gateWidth > 0 && wall.gateHeight > 0 && length >= wall.gateWidth + 2)
    {
        gate0 = wall.a0 + (length - wall.gateWidth)/2;
        gate1 = gate0 + wall.gateWidth;
    }

    Vector<float> spots;
    spots.Add((float)wall.a0 + 0.5f);
    if (gate1 > gate0)
    {
        spots.Add((float)gate0 - 0.5f);
        spots.Add((float)gate1 + 0.5f);
    }
    spots.Add((float)wall.a1 - 0.5f);

    // Long clear spans get a post in the middle
    for (int i = 0; i + 1 < spots.Count(); i++)
    {
        bool overGate = gate1 > gate0 && spots[i] < (float)gate0 && spots[i + 1] > (float)gate1;
        if (!overGate && spots[i + 1] - spots[i] > 4.6f)
        {
            spots.Insert((spots[i] + spots[i + 1])*0.5f, i + 1);
            i--;
        }
    }

    float middle = (float)(wall.a0 + wall.a1)*0.5f;
    Vec3F railCenter = Along(alongX, middle, across, top - kTimber*0.5f);

    // A wall that meets another one at its end has no room for the full rail
    Beam rail;
    for (float trim = 0.1f; trim < 2.5f && rail.a < 0; trim += 1.1f)
    {
        Vec3F railSize = Along(alongX, (float)length - trim, kTimber, kTimber);
        if (!Overlaps(railCenter, railSize))
            rail = AddBeam(M::Timber, Along(alongX, (float)wall.a0 + trim*0.5f, across, top - kTimber*0.5f),
                           Along(alongX, (float)wall.a1 - trim*0.5f, across, top - kTimber*0.5f), kTimber, kTimber, 1.5f, true);
    }

    if (rail.a >= 0 && wall.deck >= 0)
    {
        Vec3F rest = Along(alongX, middle, across, top);
        AddJoint(wall.deck, BeamPiece(rail, rest), rest, 1.0f);
    }

    float last = -100.0f;
    for (float along : spots)
    {
        if (along - last < 1.2f)
            continue;

        Vec3F center = Along(alongX, along, across, postHeight*0.5f);
        Vec3F size = Along(alongX, kTimber, kTimber, postHeight);
        if (Overlaps(center, size))
            continue;

        last = along;

        Beam post = AddBeam(M::Timber, Along(alongX, along, across, 0.0f), Along(alongX, along, across, postHeight), kTimber,
                            kTimber, 1.0f, true);
        AddJoint(post.a, -1, Along(alongX, along, across, 0.0f), 1.5f);

        if (rail.a >= 0)
        {
            Vec3F head = Along(alongX, along, across, postHeight);
            AddJoint(BeamPiece(post, head), BeamPiece(rail, head), head, 1.0f);
        }
    }
}

// A fence of boards with pointed tops nailed to two rails, the rails nailed to posts dug in the ground, a
// gate of two leaves in the middle. A long one runs on to both sides out of sight: only its middle is to break
void CastleArchitect::EmitPalisade()
{
    const float post = 0.44f;     // Section of a post
    const float spacing = 2.3f;   // Between the posts
    const float board = 0.5f;     // Width of a board
    const float thick = 0.14f;    // Thickness of a board
    const float slit = 0.05f;     // Between the boards
    const float tip = 0.4f;       // Pointed top of a board
    const float lift = 0.06f;     // Boards hang above the ground on the rails

    int width = Math::Max(mWidth, 8);
    int total = Math::Max(width, mPlan.span);
    float length = (float)total;
    float middle = length*0.5f;
    if (total > width)
    {
        mZone0 = middle - (float)width*0.5f;
        mZone1 = middle + (float)width*0.5f;
    }

    // A fence of corrugated sheets on steel posts when the wall is sheet
    bool sheets = mPlan.wall == M::Sheet;
    float height = (float)Height(Range(7, 9))*0.9f;
    bool gate = mPlan.role != Role::Enclosure;
    float gate0 = gate ? middle - 1.7f : -100.0f;
    float gate1 = gate ? middle + 1.7f : -100.0f;
    float postHeight = height - 0.5f;
    float railZ[2] = { height*0.24f, height*0.72f };
    float railY = -(post*0.5f + kTimber*0.5f + 0.01f);
    float boardY = railY - kTimber*0.5f - 0.02f - thick*0.5f;

    // Posts on the grid, none in the gate but the two that carry its leaves
    Vector<float> postsX;
    for (float x = post*0.5f; x <= length - post*0.5f + 0.001f; x += spacing)
    {
        if (x > gate0 - post && x < gate1 + post)
            continue;

        postsX.Add(x);
    }

    if (gate)
    {
        postsX.Add(gate0 - post*0.5f);
        postsX.Add(gate1 + post*0.5f);
    }

    std::sort(postsX.begin(), postsX.end());

    Vector<int> posts;
    for (int i = 0; i < postsX.Count(); i++)
    {
        float x = postsX[i];
        if (i > 0 && x - postsX[i - 1] < post + 0.05f)
        {
            posts.Add(posts[posts.Count() - 1]);
            continue;
        }

        int piece = AddPiece(sheets ? Kind::Metal : Kind::Wood, sheets ? M::Steel : M::Timber, Vec3F(x, 0.0f, postHeight*0.5f),
                             Vec3F(post, post, postHeight), sheets ? 2 : 0, 1.4f);
        AddJoint(piece, -1, Vec3F(x, 0.0f, 0.0f), 2.5f, sheets ? JointKind::Plastic : JointKind::Weld);
        posts.Add(piece);
    }

    // Rails from post to post in front of them; none across the gate
    Vector<Vector<int>> rails;
    Vector<Vec2F> railSpans;
    for (int i = 0; i + 1 < postsX.Count(); i++)
    {
        float from = postsX[i] - (i == 0 ? post*0.5f : 0.0f);
        float to = postsX[i + 1] + (i + 2 == postsX.Count() ? post*0.5f : 0.0f);
        if ((from >= gate0 - post && to <= gate1 + post) || to - from < 0.3f || posts[i] == posts[i + 1])
            continue;

        Vector<int> pair;
        for (int r = 0; r < 2; r++)
        {
            int rail = AddPiece(sheets ? Kind::Metal : Kind::Wood, sheets ? M::Steel : M::Timber, Vec3F((from + to)*0.5f, railY, railZ[r]),
                                Vec3F(to - from - 0.02f, kTimber, kTimber), sheets ? 2 : 1, 1.0f);
            JointKind railJoint = sheets ? JointKind::Plastic : JointKind::Weld;
            AddJoint(rail, posts[i], Vec3F(postsX[i], railY, railZ[r]), 1.2f, railJoint);
            AddJoint(rail, posts[i + 1], Vec3F(postsX[i + 1], railY, railZ[r]), 1.2f, railJoint);
            pair.Add(rail);
        }

        rails.Add(pair);
        railSpans.Add(Vec2F(from, to));
    }

    // Boards nailed to the rails they cross; sheets are wider, overlap and fold
    float step = sheets ? 1.2f : board + slit;
    float boardWidth = sheets ? 1.24f : board;
    for (float x = boardWidth*0.5f; x <= length - boardWidth*0.5f + 0.001f; x += step)
    {
        if (x + boardWidth*0.5f > gate0 && x - boardWidth*0.5f < gate1)
            continue;

        int span = -1;
        for (int i = 0; i < railSpans.Count(); i++)
        {
            if (x >= railSpans[i].x - 0.01f && x <= railSpans[i].y + 0.01f)
                span = i;
        }

        if (span < 0)
            continue;

        if (sheets)
        {
            float sheetHeight = height - lift - 0.1f;
            Vector<Vec3F> corners;
            float y = boardY + (((int)(x/step))%2 == 0 ? 0.0f : -0.05f);
            corners.Add(Vec3F(x - boardWidth*0.5f, y, lift));
            corners.Add(Vec3F(x + boardWidth*0.5f, y, lift));
            corners.Add(Vec3F(x + boardWidth*0.5f, y, lift + sheetHeight));
            corners.Add(Vec3F(x - boardWidth*0.5f, y, lift + sheetHeight));
            Member sheet;
            AddSheet(corners, 3, 0.1f, Range(0, 2) == 0 ? 3 : 0, &sheet);
            mStageBricks++;

            for (int r = 0; r < 2; r++)
                AddJoint(MemberPiece(sheet, Vec3F(x, y, railZ[r])), rails[span][r], Vec3F(x, boardY + 0.05f, railZ[r]), 1.0f, JointKind::Tie);

            continue;
        }

        float boardHeight = height - lift - tip + (Unit() - 0.5f)*0.25f;
        int piece = AddPiece(Kind::Wood, M::Boards, Vec3F(x, boardY, lift + boardHeight*0.5f),
                             Vec3F(board, thick, boardHeight), Range(0, 3), 1.0f);
        mOut->pieces[piece].tip = tip;
        mStageBricks++;

        for (int r = 0; r < 2; r++)
            AddJoint(piece, rails[span][r], Vec3F(x, boardY + thick*0.5f, railZ[r]), 0.8f, JointKind::Tie);
    }

    if (!gate)
        return;

    // The leaves of the gate hang on the gate posts
    int gatePosts[2] = { -1, -1 };
    for (int i = 0; i < postsX.Count(); i++)
    {
        if (Math::Abs(postsX[i] - (gate0 - post*0.5f)) < 0.01f)
            gatePosts[0] = posts[i];
        if (Math::Abs(postsX[i] - (gate1 + post*0.5f)) < 0.01f)
            gatePosts[1] = posts[i];
    }

    float leafHeight = height*0.82f;
    for (int i = 0; i < 2; i++)
    {
        float from = i == 0 ? gate0 + 0.02f : middle + 0.03f;
        float to = i == 0 ? middle - 0.03f : gate1 - 0.02f;
        int leaf = AddPiece(sheets ? Kind::Metal : Kind::Door, sheets ? M::Sheet : M::Planks, Vec3F((from + to)*0.5f, 0.0f, lift + leafHeight*0.5f),
                            Vec3F(to - from, sheets ? 0.16f : 0.3f, leafHeight), sheets ? 1 : 0, 1.2f);
        float hinge = i == 0 ? gate0 : gate1;
        for (int k = 0; k < 2; k++)
            AddJoint(leaf, gatePosts[i], Vec3F(hinge, 0.0f, lift + leafHeight*(k == 0 ? 0.25f : 0.75f)), sheets ? 1.4f : 0.7f);
    }
}

// Powder barrels and crates: the crates kept inside - a powder store - and what finds no room inside in front of the
// barrier on the ground and on its tops and walkways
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
        int kind = i < mPlan.barrels ? 0 : (i < mPlan.barrels + crates ? 1 : (i < mPlan.barrels + crates + mPlan.dynamite ? 2 : 3));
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

// Powder crates stored inside the houses and towers of the structure: on their ground floors, packed side by side so
// one going off sets off the next, then on the floors above. Returns how many found room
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

        AddPiece(Kind::Explosive, M::Powder, spot + Vec3F(0.0f, 0.0f, crate*0.5f + 0.02f), Vec3F(crate, crate, crate), 0, 1.0f);
        stored++;
    }

    return stored;
}

int CastleArchitect::AddBarrel(const Vec3F& base, bool crate)
{
    if (crate)
        return AddPiece(Kind::Explosive, M::Powder, base + Vec3F(0.0f, 0.0f, 0.55f), Vec3F(1.05f, 1.05f, 1.05f), 0, 1.0f);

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

void CastleArchitect::EmitTube(int x0, int y0, int sx, int sy, float z0, int courses, const Vector<Opening>& openings,
                               bool plinth, bool cornice)
{
    int faceKey = mNextFaceKey;
    mNextFaceKey += 4;

    // Courses alternate which pair of faces runs the full length, so the corners interlock;
    // the bricks that end a full run are the quoins of the corner
    for (int k = 0; k < courses; k++)
    {
        bool xFull = k%2 == 0;
        float z = z0 + (float)k;
        int look = (plinth && k == 0 ? kPlinth : 0) | (cornice && k == courses - 1 ? kCornice : 0);

        int xa0 = xFull ? x0 : x0 + 1;
        int xa1 = xFull ? x0 + sx : x0 + sx - 1;
        EmitCourse(true, xa0, xa1, y0, z, k, openings, 0, faceKey, look | (xFull ? kQuoin : 0));
        EmitCourse(true, xa0, xa1, y0 + sy - 1, z, k, openings, 1, faceKey + 1, look | (xFull ? kQuoin : 0));

        int ya0 = xFull ? y0 + 1 : y0;
        int ya1 = xFull ? y0 + sy - 1 : y0 + sy;
        EmitCourse(false, ya0, ya1, x0, z, k, openings, 2, faceKey + 2, look | (xFull ? 0 : kQuoin));
        EmitCourse(false, ya0, ya1, x0 + sx - 1, z, k, openings, 3, faceKey + 3, look | (xFull ? 0 : kQuoin));
    }
}

void CastleArchitect::EmitCourse(bool alongX, int a0, int a1, int c, float z, int course,
                                 const Vector<Opening>& openings, int face, int faceKey, int look)
{
    if (a1 <= a0)
        return;

    // x and y of a cut are its ends; a lintel is a cut too, but the bricks next to it are no jambs
    Vector<Vec2I> cuts;
    Vector<int> jambs;
    for (auto& opening : openings)
    {
        if (opening.face != face)
            continue;

        if (course >= opening.k0 && course < opening.k1)
        {
            cuts.Add(Vec2I(opening.a0, opening.a1));
            jambs.Add(1);
        }
        else if (course == opening.k1)
        {
            // A timber lintel bridges the opening and bears one unit on each jamb
            int from = Math::Max(a0, opening.a0 - 1);
            int to = Math::Min(a1, opening.a1 + 1);
            if (to > from)
            {
                cuts.Add(Vec2I(from, to));
                jambs.Add(0);
                AddPiece(Kind::Wood, M::Timber, Along(alongX, (float)(from + to)*0.5f, (float)c + 0.5f, z + 0.5f),
                         Along(alongX, (float)(to - from) - kMortar, 1.0f - kMortar, 1.0f), 2, 1.5f);
            }
        }
    }

    for (int i = 1; i < cuts.Count(); i++)
    {
        for (int j = i; j > 0 && cuts[j].x < cuts[j - 1].x; j--)
        {
            Vec2I tmp = cuts[j];
            cuts[j] = cuts[j - 1];
            cuts[j - 1] = tmp;

            int jamb = jambs[j];
            jambs[j] = jambs[j - 1];
            jambs[j - 1] = jamb;
        }
    }

    Vector<int> prevJoints = mJointMemory[faceKey];
    Vector<int> joints;

    int quoin = look & kQuoin;
    int base = look & ~kQuoin;

    int position = a0;
    int startLook = quoin;
    for (int i = 0; i < cuts.Count(); i++)
    {
        int cutLook = jambs[i] ? kJamb : 0;
        if (cuts[i].x > position)
            EmitSegment(alongX, position, Math::Min(cuts[i].x, a1), c, z, prevJoints, joints, face, base, startLook, cutLook);

        if (cuts[i].y > position)
        {
            position = cuts[i].y;
            startLook = cutLook;
        }
    }

    if (position < a1)
        EmitSegment(alongX, position, a1, c, z, prevJoints, joints, face, base, startLook, quoin);

    mJointMemory[faceKey] = joints;
}

void CastleArchitect::EmitSegment(bool alongX, int from, int to, int c, float z, const Vector<int>& prevJoints,
                                  Vector<int>& joints, int face, int look, int startLook, int endLook)
{
    Vector<int> run = ComposeRun(to - from, from, prevJoints);

    int position = from;
    for (int i = 0; i < run.Count(); i++)
    {
        int brickLook = look | (i == 0 ? startLook : 0) | (i + 1 == run.Count() ? endLook : 0);
        AddBrick(alongX, (float)position, (float)(position + run[i]), (float)c, z, face, brickLook);
        position += run[i];

        if (i + 1 < run.Count())
            joints.Add(position);
    }
}

// Splits a run into bricks of two and three units; of several random splits takes the one whose
// joints fall least on the joints of the course below
Vector<int> CastleArchitect::ComposeRun(int length, int origin, const Vector<int>& prevJoints)
{
    Vector<int> best;
    if (length <= 0)
        return best;

    if (length == 1)
    {
        best.Add(1);
        return best;
    }

    int bestCost = 1000000;
    for (int attempt = 0; attempt < 6; attempt++)
    {
        Vector<int> options;
        for (int threes = length%2; threes*3 <= length; threes += 2)
            options.Add(threes);

        int threes = options[Range(0, options.Count() - 1)];
        int twos = (length - threes*3)/2;

        Vector<int> run;
        for (int i = 0; i < threes; i++)
            run.Add(3);

        for (int i = 0; i < twos; i++)
            run.Add(2);

        for (int i = run.Count() - 1; i > 0; i--)
        {
            int j = Range(0, i);
            int tmp = run[i];
            run[i] = run[j];
            run[j] = tmp;
        }

        int cost = run.Count()*2;
        int position = origin;
        for (int i = 0; i + 1 < run.Count(); i++)
        {
            position += run[i];
            if (prevJoints.Contains(position))
                cost += 10;
        }

        if (cost < bestCost)
        {
            bestCost = cost;
            best = run;
        }
    }

    return best;
}

// Stacks the storeys of the frame inside a tube and returns the top floor plate
int CastleArchitect::EmitFrame(int x0, int y0, int sx, int sy, float z0, int courses, int storey, int support)
{
    float ix0 = (float)x0 + 1.0f + kGap;
    float iy0 = (float)y0 + 1.0f + kGap;
    float ix1 = (float)(x0 + sx) - 1.0f - kGap;
    float iy1 = (float)(y0 + sy) - 1.0f - kGap;

    float z = z0;
    int remaining = courses;
    while (remaining > 0)
    {
        int height = storey;
        if (remaining - height < 3)
            height = remaining;

        support = EmitStorey(ix0, iy0, ix1, iy1, z, (float)height, support);
        z += (float)height;
        remaining -= height;
    }

    return support;
}

// Four posts standing on the support, two beams on the posts and a floor of planks on the beams, the rectangle of the
// posts or the given outline. Posts and beams are two halves each: under a load they bend at the middle before they break
int CastleArchitect::EmitStorey(float ix0, float iy0, float ix1, float iy1, float z, float height, int support,
                                const Vector<Vec2F>* floor)
{
    float postHeight = height - kTimber - kPlate;
    float postsX[2] = { ix0 + kTimber*0.5f, ix1 - kTimber*0.5f };
    float postsY[2] = { iy0 + kTimber*0.5f, iy1 - kTimber*0.5f };
    float cx = (ix0 + ix1)*0.5f;
    float cy = (iy0 + iy1)*0.5f;

    int plate = floor ? AddFloor(*floor, z + height - kPlate, kPlate, 1, 2.5f) :
                        AddPiece(Kind::Wood, M::Planks, Vec3F(cx, cy, z + height - kPlate*0.5f),
                                 Vec3F(ix1 - ix0, iy1 - iy0, kPlate), 1, 2.5f);
    if (support >= 0 && ix1 - ix0 > 2.2f && iy1 - iy0 > 1.6f)
        mFloors.Add(Vec3F(cx, cy, z));

    for (int j = 0; j < 2; j++)
    {
        float beamZ = z + postHeight + kTimber*0.5f;
        Beam beam = AddBeam(M::Timber, Vec3F(ix0, postsY[j], beamZ), Vec3F(ix1, postsY[j], beamZ), kTimber, kTimber, 1.5f, true);
        Vec3F rest(cx, postsY[j], z + height - kPlate);
        AddJoint(plate, BeamPiece(beam, rest), rest, 1.0f);

        for (int i = 0; i < 2; i++)
        {
            Beam post = AddBeam(M::Timber, Vec3F(postsX[i], postsY[j], z), Vec3F(postsX[i], postsY[j], z + postHeight), kTimber,
                                kTimber, 1.0f, true);
            AddJoint(post.a, support, Vec3F(postsX[i], postsY[j], z), 1.5f);

            Vec3F head(postsX[i], postsY[j], z + postHeight);
            AddJoint(BeamPiece(post, head), BeamPiece(beam, head), head, 1.0f);
        }
    }

    return plate;
}

void CastleArchitect::EmitTop(const TowerPlan& tower, int x0, int y0, int sx, int sy, float z, int plate, bool tight)
{
    float cx = (float)x0 + (float)sx*0.5f;
    float cy = (float)y0 + (float)sy*0.5f;

    if (tower.top == Top::Battlements || (tower.top == Top::Overhang && tight) || tower.top == Top::Gable)
    {
        EmitMerlons(x0, y0, sx, sy, z);

        if (tower.flag)
            EmitFlag(cx, cy, z, plate);

        mTops.Add(Vec3F(cx + (float)sx*0.25f, cy, z));
    }
    else if (tower.top == Top::Overhang)
    {
        // A wider crown stands on the rim of a cap that overhangs the walls
        int cap = AddPiece(Kind::Wood, M::Planks, Vec3F(cx, cy, z + kPlate*0.5f),
                           Vec3F((float)sx + 2.0f - kMortar, (float)sy + 2.0f - kMortar, kPlate), 1, 3.0f);
        AddJoint(cap, plate, Vec3F(cx, cy, z), 1.5f);

        float top = z + kPlate;
        EmitTube(x0 - 1, y0 - 1, sx + 2, sy + 2, top, 2, Vector<Opening>(), false, true);
        EmitMerlons(x0 - 1, y0 - 1, sx + 2, sy + 2, top + 2.0f);

        if (tower.flag)
            EmitFlag(cx, cy, top, cap);

        mTops.Add(Vec3F(cx + (float)sx*0.25f, cy, top));
    }
    else
    {
        float eaves = tight ? -0.1f : 1.2f;
        EmitRoof(tower.top == Top::Cone, cx, cy, ((float)sx + eaves)*0.5f, ((float)sy + eaves)*0.5f, z, plate, tower.flag, tight);
    }
}

// A roof is a truss: eight rafters from the rim to a king post standing on the floor, tile sheets lying
// on the rafters in two rows, a cap over the top. Hit, the sheets slide off their rafters, the rafters
// bend and snap, the post falls
void CastleArchitect::EmitRoof(bool cone, float cx, float cy, float halfX, float halfY, float z, int plate, bool flag, bool tight)
{
    const int rafters = 8;

    float rimX = halfX - 0.6f;
    float rimY = halfY - 0.6f;
    float eave = tight ? 0.0f : 0.55f;
    float height = Math::Max(halfX, halfY)*2.0f*(0.82f + 0.32f*Unit());
    float apex = z + height;

    Vector<Vec3F> rims;
    Vector<float> eaves;
    for (int i = 0; i < rafters; i++)
    {
        float angle = Math::PI()*2.0f*(float)i/(float)rafters;
        Vec3F dir(std::cos(angle), std::sin(angle), 0.0f);

        // A pyramid has hips at the corners and common rafters at the middles of the sides
        rims.Add(cone ? Vec3F(cx + dir.x*rimX, cy + dir.y*rimY, z) :
                 Vec3F(cx + (i%2 == 1 ? (dir.x > 0.0f ? rimX : -rimX) : dir.x*rimX),
                       cy + (i%2 == 1 ? (dir.y > 0.0f ? rimY : -rimY) : dir.y*rimY), z));

        // The rafters of a cone partly stand inside the footprint, and a sheet hanging down from them
        // would cut into the masonry: only a pyramid, standing on the edges, overhangs
        eaves.Add(cone ? 0.0f : eave);
    }

    Vector<Vec3F> cap;
    int corners = cone ? 8 : 4;
    float capRadius = Math::Max(0.7f, Math::Min(halfX, halfY)*0.18f);
    for (int i = 0; i < corners; i++)
    {
        float angle = Math::PI()*2.0f*((float)i + 0.5f)/(float)corners;
        float reach = cone ? 1.0f : 1.41421356f;
        cap.Add(Vec3F(std::cos(angle)*capRadius*reach, std::sin(angle)*capRadius*reach, 0.0f));
    }

    EmitHipRoof(cx, cy, z, apex, rims, eaves, cap, plate, flag);
}

// The truss of a roof over the rim points, counter-clockwise from above: the king post in the middle, a rafter from
// every rim point to it, sheets between neighbouring rafters hanging over the rim by the eaves, the cap of the given
// base ring on the top
void CastleArchitect::EmitHipRoof(float cx, float cy, float z, float apex, const Vector<Vec3F>& rims,
                                  const Vector<float>& eaves, const Vector<Vec3F>& cap, int plate, bool flag)
{
    const float gap = 0.02f;
    const float post = 0.36f;
    const int rafters = rims.Count();

    Beam king = AddBeam(M::Timber, Vec3F(cx, cy, z), Vec3F(cx, cy, apex - 0.45f), post, post, 1.4f, true);
    AddJoint(king.a, plate, Vec3F(cx, cy, z), 1.5f);

    Vector<Vec3F> tops, axes, ups;
    Vector<int> pieces;
    for (int i = 0; i < rafters; i++)
    {
        Vec3F flat = Normalize(Vec3F(rims[i].x - cx, rims[i].y - cy, 0.0f));
        tops.Add(Vec3F(cx + flat.x*(post*0.5f + 0.06f), cy + flat.y*(post*0.5f + 0.06f), apex - 0.55f));
        axes.Add(Normalize(tops[i] - rims[i]));
        ups.Add(Vec3F());
        pieces.Add(-1);
    }

    // The top face of a rafter halves the angle between the slopes on its sides, so that both slopes
    // fall away from it
    Vector<Vec3F> slopes;
    for (int i = 0; i < rafters; i++)
    {
        int j = (i + 1)%rafters;
        Vec3F normal = Normalize(Cross(rims[j] - rims[i], tops[i] - rims[i]));
        slopes.Add(normal.z < 0.0f ? normal*-1.0f : normal);
    }

    for (int i = 0; i < rafters; i++)
    {
        Vec3F bisector = slopes[(i + rafters - 1)%rafters] + slopes[i];
        Vec3F up = Normalize(bisector - axes[i]*Dot(bisector, axes[i]));

        // The rafter lies with its bottom face on the rim point
        Vec3F from = rims[i] + up*(kRafterHeight*0.5f);
        Vec3F to = tops[i] + up*(kRafterHeight*0.5f);
        Beam rafter = AddBeam(M::Timber, from, to, kRafterWidth, kRafterHeight, 1.0f, false, 0, up);

        AddJoint(rafter.a, plate, rims[i], 1.0f);
        AddJoint(rafter.a, BeamPiece(king, tops[i]), tops[i], 1.0f);

        ups[i] = up;
        pieces[i] = rafter.a;
    }

    // Sheets between neighbouring rafters: their corners lie on the top lines of the rafters
    float rows[3] = { 0.0f, 0.52f, 0.93f };
    for (int i = 0; i < rafters; i++)
    {
        int j = (i + 1)%rafters;
        float lengthI = Length(tops[i] - rims[i]);
        float lengthJ = Length(tops[j] - rims[j]);
        for (int row = 0; row < 2; row++)
        {
            float s0 = row == 0 ? rows[0] : rows[1];
            float s1 = rows[row + 1];

            // The rafters under a sheet are skew lines: the sheet lies parallel to the slope of its sector,
            // raised over the highest point of both rafters it covers
            Vec3F normal = slopes[i];
            float level = -1e9f;
            int sides[2] = { i, j };
            float lengths[2] = { lengthI, lengthJ };
            float alongs[2][2];
            for (int k = 0; k < 2; k++)
            {
                int rafter = sides[k];
                Vec3F across = Normalize(Cross(ups[rafter], axes[rafter]))*(kRafterWidth*0.5f);
                for (int end = 0; end < 2; end++)
                {
                    float share = end == 0 ? s0 : s1;
                    float along = row == 0 && end == 0 ? -eaves[rafter] : share*lengths[k];
                    alongs[k][end] = along;

                    Vec3F top = rims[rafter] + axes[rafter]*along + ups[rafter]*kRafterHeight;
                    level = Math::Max(level, Math::Max(Dot(normal, top + across), Dot(normal, top - across)));
                }
            }

            level += 0.01f;
            auto onPlane = [&](int k, int end)
            {
                Vec3F base = rims[sides[k]] + axes[sides[k]]*alongs[k][end];
                return base + normal*(level - Dot(normal, base));
            };

            Vec3F a = onPlane(0, 0);
            Vec3F b = onPlane(1, 0);
            Vec3F c = onPlane(1, 1);
            Vec3F d = onPlane(0, 1);

            // Pulled in from the rafter lines and from the next row
            Vec3F sideA = Normalize(b - a);
            Vec3F sideD = Normalize(c - d);
            a = a + sideA*gap;
            b = b - sideA*gap;
            d = d + sideD*gap;
            c = c - sideD*gap;
            if (row == 1)
            {
                a = a + axes[i]*gap;
                b = b + axes[j]*gap;
            }

            Vector<Vec3F> corners;
            corners.Add(a);
            corners.Add(b);
            corners.Add(c);
            corners.Add(d);

            int sheet = AddSlab(Kind::Roof, M::Tiles, corners, kSheet, row, 1.0f);
            Vec3F middleI = (a + d)*0.5f;
            Vec3F middleJ = (b + c)*0.5f;
            AddJoint(sheet, pieces[i], middleI, 0.8f, JointKind::Tie);
            AddJoint(sheet, pieces[j], middleJ, 0.8f, JointKind::Tie);
        }
    }

    // A cap over the ends of the sheets, on the top of the king post
    Vector<Vec3F> points = cap;
    for (int i = 0; i < cap.Count(); i++)
        points.Add(Vec3F(0.0f, 0.0f, 0.9f));

    float capBase = apex - 0.45f + 0.01f;
    int tip = AddPrism(Kind::Roof, M::Tiles, Vec3F(cx, cy, capBase), points, 1, 1.2f);
    AddJoint(tip, BeamPiece(king, Vec3F(cx, cy, apex)), Vec3F(cx, cy, capBase), 1.0f);

    if (flag)
        EmitFlag(cx, cy, capBase + 0.6f, tip);
}

// A gable roof: a ridge on two posts, pairs of rafters from the eaves to the ridge, sheets lying on them
void CastleArchitect::EmitGableRoof(float x0, float y0, float x1, float y1, float z, int plate, bool flag)
{
    const float gap = 0.02f;
    const float ridgeSection = 0.32f;

    float cy = (y0 + y1)*0.5f;
    float height = (y1 - y0)*(0.42f + 0.12f*Unit());
    float ridgeZ = z + height;

    // The ridge stands on two posts at the gable ends
    Beam ridge = AddBeam(M::Timber, Vec3F(x0 + 0.3f, cy, ridgeZ - ridgeSection*0.5f), Vec3F(x1 - 0.3f, cy, ridgeZ - ridgeSection*0.5f),
                         ridgeSection, ridgeSection, 1.4f, true);
    for (int i = 0; i < 2; i++)
    {
        float x = i == 0 ? x0 + 0.6f : x1 - 0.6f;
        int post = AddPiece(Kind::Wood, M::Timber, Vec3F(x, cy, z + (height - ridgeSection)*0.5f),
                            Vec3F(0.3f, 0.3f, height - ridgeSection - 0.02f), 0, 1.2f);
        AddJoint(post, plate, Vec3F(x, cy, z), 1.5f);
        AddJoint(post, BeamPiece(ridge, Vec3F(x, cy, ridgeZ)), Vec3F(x, cy, ridgeZ - ridgeSection), 1.2f);
    }

    int pairs = Math::Max(2, (int)((x1 - x0)/1.6f) + 1);
    Vector<int> rafters[2];
    Vec3F lineFrom[2], lineTo[2];

    for (int side = 0; side < 2; side++)
    {
        float yEdge = side == 0 ? y0 + 0.02f : y1 - 0.02f;
        float yRidge = side == 0 ? cy - ridgeSection*0.5f - 0.02f : cy + ridgeSection*0.5f + 0.02f;
        Vec3F rim(0.0f, yEdge, z);
        Vec3F top(0.0f, yRidge, ridgeZ - ridgeSection*0.6f);
        Vec3F axis = Normalize(top - rim);
        Vec3F tangent(side == 0 ? 1.0f : -1.0f, 0.0f, 0.0f);
        Vec3F up = Normalize(Cross(tangent, axis));

        for (int i = 0; i < pairs; i++)
        {
            float x = Math::Lerp(x0 + 0.35f, x1 - 0.35f, (float)i/(float)(pairs - 1));
            Vec3F from = Vec3F(x, rim.y, rim.z) + up*(kRafterHeight*0.5f);
            Vec3F to = Vec3F(x, top.y, top.z) + up*(kRafterHeight*0.5f);
            Beam rafter = AddBeam(M::Timber, from, to, kRafterWidth, kRafterHeight, 1.0f, false, 0, up);
            AddJoint(rafter.a, plate, Vec3F(x, rim.y, rim.z), 1.0f);
            AddJoint(rafter.a, BeamPiece(ridge, Vec3F(x, cy, ridgeZ)), Vec3F(x, top.y, top.z), 1.0f);
            rafters[side].Add(rafter.a);
        }

        lineFrom[side] = rim + up*kRafterHeight;
        lineTo[side] = top + up*kRafterHeight;
    }

    // Sheets: two rows on each slope, each one over two gaps between the rafters
    for (int side = 0; side < 2; side++)
    {
        Vec3F axis = Normalize(lineTo[side] - lineFrom[side]);
        float length = Length(lineTo[side] - lineFrom[side]);
        float rowCuts[3] = { -0.55f, length*0.5f, length + 0.08f };

        for (int row = 0; row < 2; row++)
        {
            for (int i = 0; i + 1 < pairs; i += 2)
            {
                int last = Math::Min(i + 2, pairs - 1);
                float xa = Math::Lerp(x0 + 0.35f, x1 - 0.35f, (float)i/(float)(pairs - 1)) - (i == 0 ? 0.45f : -gap);
                float xb = Math::Lerp(x0 + 0.35f, x1 - 0.35f, (float)last/(float)(pairs - 1)) + (last == pairs - 1 ? 0.45f : -gap);

                Vec3F low = lineFrom[side] + axis*(rowCuts[row] + (row == 1 ? gap : 0.0f));
                Vec3F high = lineFrom[side] + axis*(rowCuts[row + 1] - (row == 1 ? 0.12f : 0.0f));

                Vector<Vec3F> corners;
                if (side == 0)
                {
                    corners.Add(Vec3F(xa, low.y, low.z));
                    corners.Add(Vec3F(xb, low.y, low.z));
                    corners.Add(Vec3F(xb, high.y, high.z));
                    corners.Add(Vec3F(xa, high.y, high.z));
                }
                else
                {
                    corners.Add(Vec3F(xb, low.y, low.z));
                    corners.Add(Vec3F(xa, low.y, low.z));
                    corners.Add(Vec3F(xa, high.y, high.z));
                    corners.Add(Vec3F(xb, high.y, high.z));
                }

                int sheet = AddSlab(Kind::Roof, M::Tiles, corners, kSheet, row, 1.0f);
                Vec3F middle = (low + high)*0.5f;
                AddJoint(sheet, rafters[side][i], Vec3F(Math::Lerp(x0 + 0.35f, x1 - 0.35f, (float)i/(float)(pairs - 1)), middle.y, middle.z),
                         0.8f, JointKind::Tie);
                AddJoint(sheet, rafters[side][last], Vec3F(Math::Lerp(x0 + 0.35f, x1 - 0.35f, (float)last/(float)(pairs - 1)), middle.y,
                                                             middle.z), 0.8f, JointKind::Tie);
            }
        }
    }

    if (flag)
        EmitFlag(x1 - 0.6f, cy, ridgeZ + 0.02f, BeamPiece(ridge, Vec3F(x1, cy, ridgeZ)));
}

void CastleArchitect::EmitMerlons(int x0, int y0, int sx, int sy, float z)
{
    EmitMerlonRow(true, x0, x0 + sx, y0, z, 0);
    EmitMerlonRow(true, x0, x0 + sx, y0 + sy - 1, z, 1);

    // The corners belong to the front and back rows
    for (int i = 1; i < sy - 1; i++)
    {
        if (!IsMerlon(i, sy))
            continue;

        AddBrick(false, (float)(y0 + i), (float)(y0 + i + 1), (float)x0, z, 2, 0);
        AddBrick(false, (float)(y0 + i), (float)(y0 + i + 1), (float)(x0 + sx - 1), z, 3, 0);
    }
}

void CastleArchitect::EmitMerlonRow(bool alongX, int a0, int a1, int c, float z, int face)
{
    int count = a1 - a0;
    for (int i = 0; i < count; i++)
    {
        if (!IsMerlon(i, count))
            continue;

        int width = i + 1 < count && IsMerlon(i + 1, count) ? 2 : 1;
        AddBrick(alongX, (float)(a0 + i), (float)(a0 + i + width), (float)c, z, face, 0);
        i += width - 1;
    }
}

void CastleArchitect::EmitFlag(float x, float y, float z, int support)
{
    int pole = AddPiece(Kind::Pole, M::Timber, Vec3F(x, y, z + kPoleHeight*0.5f), Vec3F(kPoleSection, kPoleSection, kPoleHeight), 0, 0.6f);
    AddJoint(pole, support, Vec3F(x, y, z), 0.8f);

    CastleFlagDef flag;
    flag.pole = pole;
    flag.top = Vec3F(x, y, z + kPoleHeight - 0.15f);
    flag.width = 3.0f + 0.8f*Unit();
    flag.height = 1.9f + 0.3f*Unit();
    flag.style = Range(0, 2);
    mOut->flags.Add(flag);
}

// Welds softly the masonry that touches a timber to it: the bricks at the posts, under the floors, on
// the caps and around the lintels. The tied bricks hang on the frame when what was under them is gone,
// and the walls between them stay loose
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

            Vec3F low(Math::Max(woodMin.x, brickMin.x), Math::Max(woodMin.y, brickMin.y), Math::Max(woodMin.z, brickMin.z));
            Vec3F high(Math::Min(woodMax.x, brickMax.x), Math::Min(woodMax.y, brickMax.y), Math::Min(woodMax.z, brickMax.z));

            // Touching by an edge is no bearing
            int wide = (high.x - low.x > 0.2f ? 1 : 0) + (high.y - low.y > 0.2f ? 1 : 0) + (high.z - low.z > 0.2f ? 1 : 0);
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

// Ties a piece to the pieces it touches, the most touching first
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

int CastleArchitect::AddPrism(Kind kind, int material, const Vec3F& origin, const Vector<Vec3F>& points, int tint, float strength)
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

// A thin plate lying with its inner face on the corners, counter-clockwise seen from outside: its
// origin is the middle of its outer face, its size.z the thickness
int CastleArchitect::AddSlab(Kind kind, int material, const Vector<Vec3F>& lying, float thickness, int tint, float strength)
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

CastleArchitect::Beam CastleArchitect::AddBeam(int material, const Vec3F& from, const Vec3F& to, float width, float height,
                                               float strength, bool bendable, int tint, const Vec3F& up)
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
    int major = Math::Abs(axis.x) > 0.999f ? 0 : (Math::Abs(axis.y) > 0.999f ? 1 : (Math::Abs(axis.z) > 0.999f ? 2 : -1));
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

// Rough masonry: every brick stands out of the wall by its own bit, some by a lot; the base, the
// top band, the corners and the frames of the openings stand out together and are lighter or darker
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
                    Vec3F local((corner == 1 || corner == 2 ? 0.5f : -0.5f)*piece.size.x, (corner >= 2 ? 0.5f : -0.5f)*piece.size.y, 0.0f);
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

// Converts units to world size
void CastleArchitect::Finish()
{
    if (mOut->pieces.IsEmpty())
        return;

    float unit = mSettings.unit;

    Vec3F min(1e9f, 1e9f, 1e9f);
    Vec3F max(-1e9f, -1e9f, -1e9f);
    for (auto& part : mOut->parts)
    {
        min = Vec3F(Math::Min(min.x, part.boundsMin.x), Math::Min(min.y, part.boundsMin.y), Math::Min(min.z, part.boundsMin.z));
        max = Vec3F(Math::Max(max.x, part.boundsMax.x), Math::Max(max.y, part.boundsMax.y), Math::Max(max.z, part.boundsMax.z));
        part.boundsMin = part.boundsMin*unit;
        part.boundsMax = part.boundsMax*unit;
        part.zoneMin = part.zoneMin*unit;
        part.zoneMax = part.zoneMax*unit;
        part.base *= unit;
    }

    for (auto& stage : mOut->stages)
    {
        stage.boundsMin = stage.boundsMin*unit;
        stage.boundsMax = stage.boundsMax*unit;
        stage.zoneMin = stage.zoneMin*unit;
        stage.zoneMax = stage.zoneMax*unit;
        stage.base *= unit;
    }

    for (auto& piece : mOut->pieces)
    {
        piece.position = piece.position*unit;
        piece.size = piece.size*unit;
        piece.relief *= unit;
        piece.tip *= unit;

        for (auto& point : piece.points)
            point = point*unit;
    }

    // Fixed pieces hold by themselves
    Vector<CastleJointDef> joints;
    for (auto& joint : mOut->joints)
    {
        bool fixedA = mOut->pieces[joint.pieceA].fixed;
        bool fixedB = joint.pieceB < 0 || mOut->pieces[joint.pieceB].fixed;
        if (fixedA && fixedB)
            continue;

        joint.anchor = joint.anchor*unit;
        joints.Add(joint);
    }

    mOut->joints = joints;

    for (auto& flag : mOut->flags)
    {
        flag.top = flag.top*unit;
        flag.width *= unit;
        flag.height *= unit;
    }

    mOut->boundsMin = min*unit;
    mOut->boundsMax = max*unit;
}
// --- META ---

ENUM_META(CastleArchitect::Layout, CastleArchitect__Layout)
{
    ENUM_ENTRY(Boulders);
    ENUM_ENTRY(Bowling);
    ENUM_ENTRY(Bridge);
    ENUM_ENTRY(Cards);
    ENUM_ENTRY(Darts);
    ENUM_ENTRY(Dominoes);
    ENUM_ENTRY(Eiffel);
    ENUM_ENTRY(Factory);
    ENUM_ENTRY(Fort);
    ENUM_ENTRY(Gallery);
    ENUM_ENTRY(Greenhouse);
    ENUM_ENTRY(Hangar);
    ENUM_ENTRY(Henge);
    ENUM_ENTRY(House);
    ENUM_ENTRY(Jenga);
    ENUM_ENTRY(Keep);
    ENUM_ENTRY(Launch);
    ENUM_ENTRY(Mystery);
    ENUM_ENTRY(Office);
    ENUM_ENTRY(Palisade);
    ENUM_ENTRY(Rocket);
    ENUM_ENTRY(Skyscraper);
    ENUM_ENTRY(Stack);
    ENUM_ENTRY(Stilts);
    ENUM_ENTRY(Topple);
    ENUM_ENTRY(Tower);
    ENUM_ENTRY(Village);
    ENUM_ENTRY(Wall);
    ENUM_ENTRY(WaterTower);
    ENUM_ENTRY(Word);
}
END_ENUM_META;

ENUM_META(CastleArchitect::Role, CastleArchitect__Role)
{
    ENUM_ENTRY(Aside);
    ENUM_ENTRY(Enclosure);
    ENUM_ENTRY(Flank);
    ENUM_ENTRY(Free);
    ENUM_ENTRY(Front);
    ENUM_ENTRY(Gate);
    ENUM_ENTRY(Inner);
    ENUM_ENTRY(InnerEnclosure);
    ENUM_ENTRY(InnerFlank);
    ENUM_ENTRY(Main);
    ENUM_ENTRY(Outer);
    ENUM_ENTRY(Row);
    ENUM_ENTRY(Watch);
}
END_ENUM_META;

ENUM_META(CastleArchitect::Top, CastleArchitect__Top)
{
    ENUM_ENTRY(Battlements);
    ENUM_ENTRY(Cone);
    ENUM_ENTRY(Flat);
    ENUM_ENTRY(Gable);
    ENUM_ENTRY(Overhang);
    ENUM_ENTRY(Pyramid);
    ENUM_ENTRY(Sawtooth);
}
END_ENUM_META;

ENUM_META(CastleArchitect::Footprint, CastleArchitect__Footprint)
{
    ENUM_ENTRY(Hex);
    ENUM_ENTRY(Oct);
    ENUM_ENTRY(Rect);
    ENUM_ENTRY(Round);
}
END_ENUM_META;
// --- END META ---
