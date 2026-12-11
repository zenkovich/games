#include "o2/stdafx.h"
#include "CastleArchitect.h"

#include "Castle/CastleArchitectDetail.h"
#include "o2/Utils/Math/Math.h"

#include <algorithm>
#include <cmath>

using namespace CastleArchitectDetail;

// Industrial and modern buildings: steel frames on plastic joints, concrete, glass curtain walls, corrugated sheets

namespace
{
    const float kColumn = 0.5f;  // Section of a steel column
    const float kGirder = 0.5f;  // Depth of a girder
    const float kSlab = 0.4f;    // Thickness of a floor slab
    const float kPane = 0.12f;   // Thickness of a pane of glass
    const float kStorey = 3.0f;  // Height of a storey of an office

    int MajorAxis(const Vec3F& v)
    {
        if (Math::Abs(v.x) > 0.999f)
            return 0;

        if (Math::Abs(v.y) > 0.999f)
            return 1;

        if (Math::Abs(v.z) > 0.999f)
            return 2;

        return -1;
    }
}

void CastleArchitect::LayoutModern()
{
    switch (mPlan.layout)
    {
        case Layout::Office: EmitOffice(false); break;
        case Layout::Skyscraper: EmitOffice(true); break;
        case Layout::Factory: EmitFactory(); break;
        case Layout::WaterTower: EmitWaterTower(); break;
        case Layout::Hangar: EmitHangar(); break;
        case Layout::Jenga: EmitJenga(); break;
        case Layout::Cards: EmitCards(); break;
        case Layout::Dominoes: EmitDominoes(); break;
        case Layout::Henge: EmitHenge(); break;
        case Layout::Rocket: EmitRocket(); break;
        case Layout::Stack: EmitStack(); break;
        case Layout::Village: EmitVillage(); break;
        case Layout::Stilts: EmitStilts(); break;
        case Layout::Word: EmitWord(); break;
        case Layout::Darts: EmitDarts(); break;
        case Layout::Boulders: EmitBoulders(); break;
        case Layout::Mystery: EmitMystery(); break;
        case Layout::Launch: EmitLaunch(); break;
        case Layout::Eiffel: EmitEiffel(); break;
        case Layout::Greenhouse: EmitGreenhouse(); break;
        case Layout::Gallery: EmitGallery(); break;
        case Layout::Bowling: EmitBowling(); break;
        case Layout::Topple: EmitTopple(); break;
        default: EmitBridge(); break;
    }
}

CastleArchitect::Member CastleArchitect::AddMember(int material, const Vec3F& from, const Vec3F& to, float width,
                                                   float height, float strength, float segment, int tint, int style,
                                                   const Vec3F& up)
{
    Member member;
    member.from = from;
    member.to = to;

    Vec3F delta = to - from;
    float length = Length(delta);
    if (length < 0.05f)
        return member;

    Vec3F axis = delta*(1.0f/length);
    int count = Math::Max(1, (int)std::round(length/Math::Max(segment, 0.3f)));
    float pieceLength = length/(float)count - (count > 1 ? 0.01f : 0.0f);

    // The height of the section lies along up; axis-aligned members stay unturned
    Vec3F upAxis = Normalize(up - axis*Dot(up, axis));
    if (Length(up - axis*Dot(up, axis)) < 1e-3f)
        upAxis = Normalize(Cross(axis, Math::Abs(axis.z) < 0.9f ? Vec3F(0.0f, 0.0f, 1.0f) : Vec3F(1.0f, 0.0f, 0.0f)));

    int major = MajorAxis(axis);
    int upMajor = MajorAxis(upAxis);
    Quat rotation;
    Vec3F size;
    int along = 0;
    if (major >= 0 && upMajor >= 0 && upMajor != major)
    {
        along = major;
        size.Get(major) = pieceLength;
        size.Get(upMajor) = height;
        size.Get(3 - major - upMajor) = width;
    }
    else
    {
        Vec3F y = Cross(upAxis, axis);
        rotation = QuatFromBasis(axis, y, upAxis);
        size = Vec3F(pieceLength, width, height);
    }

    int previous = -1;
    for (int i = 0; i < count; i++)
    {
        Vec3F center = from + delta*(((float)i + 0.5f)/(float)count);
        int piece = AddPiece(Kind::Metal, material, center, size, tint, strength);
        CastlePieceDef& def = mOut->pieces[piece];
        def.rotation = rotation;
        def.style = style;
        def.along = along;

        if (previous >= 0)
            AddJoint(previous, piece, from + delta*((float)i/(float)count), strength, JointKind::Plastic);

        member.parts.Add(piece);
        previous = piece;
    }

    return member;
}

int CastleArchitect::MemberPiece(const Member& member, const Vec3F& point) const
{
    if (member.parts.IsEmpty())
        return -1;

    Vec3F delta = member.to - member.from;
    float share = Dot(point - member.from, delta)/Math::Max(Dot(delta, delta), 1e-6f);
    int index = Math::Clamp((int)(share*(float)member.parts.Count()), 0, member.parts.Count() - 1);
    return member.parts[index];
}

void CastleArchitect::JoinMembers(const Member& a, const Member& b, const Vec3F& point, float strength)
{
    int pieceA = MemberPiece(a, point);
    int pieceB = MemberPiece(b, point);
    if (pieceA >= 0 && pieceB >= 0)
        AddJoint(pieceA, pieceB, point, strength, JointKind::Plastic);
}

int CastleArchitect::AddPane(const Vec3F& center, const Vec3F& size, int style, float strength)
{
    int pane = AddPiece(Kind::Glass, M::Glass, center, size, 0, strength);
    mOut->pieces[pane].style = style;
    return pane;
}

int CastleArchitect::AddSheet(const Vector<Vec3F>& corners, int segments, float thickness, int tint, Member* member)
{
    Vec3F bottom = (corners[0] + corners[1])*0.5f;
    Vec3F top = (corners[3] + corners[2])*0.5f;
    float width = Length(corners[1] - corners[0]);
    Vec3F normal = Normalize(Cross(corners[1] - corners[0], corners[3] - corners[0]));

    Member sheet = AddMember(M::Sheet, bottom, top, width, thickness, 1.0f,
                             Length(top - bottom)/(float)Math::Max(1, segments), tint, 0, normal);
    if (member)
        *member = sheet;

    return sheet.parts.IsEmpty() ? -1 : sheet.parts[0];
}

void CastleArchitect::EmitOffice(bool tall)
{
    const float bay = 4.0f;
    int bays = Math::Clamp((int)std::round((float)mWidth/bay), 2, tall ? 3 : 5);
    float depth = tall ? 5.0f : 6.0f;
    int floors = mPlan.floors > 0 ? mPlan.floors : (tall ? 9 : 4);
    floors = Math::Max(2, (int)std::round((float)floors*mHeightScale));

    int upper = 0;
    if (tall && floors >= 6)
        upper = Math::Max(2, floors/3);

    int lower = floors - upper;
    const int tints[] = { 1, 2, 4 };
    int tint = tints[Range(0, 2)];

    float x0 = 0.0f, x1 = (float)bays*bay, y0 = 0.0f, y1 = depth;
    Vector<int> below, slabs;
    mTallFrame = floors > 6;
    mColumnTops.Clear();
    mColumnTopPieces.Clear();
    float z = 0.0f;
    for (int f = 0; f < lower; f++)
    {
        EmitStoreyFrame(x0, x1, y0, y1, z, kStorey, bays, below, slabs, tall, false, tint);
        below = slabs;
        z += kStorey;
    }

    if (upper > 0)
    {
        x0 += bay*0.5f;
        x1 -= bay*0.5f;
        y0 += 0.5f;
        y1 -= 0.5f;
        for (int f = 0; f < upper; f++)
        {
            EmitStoreyFrame(x0, x1, y0, y1, z, kStorey, bays - 1, below, slabs, true, false, tint);
            below = slabs;
            z += kStorey;
        }
    }

    EmitRoofTop(x0, x1, y0, y1, z, below, tall);
}

void CastleArchitect::EmitStoreyFrame(float x0, float x1, float y0, float y1, float z, float height, int bays,
                                      const Vector<int>& below, Vector<int>& slabs, bool glassSides, bool glassBack,
                                      int tint)
{
    float bay = (x1 - x0)/(float)bays;
    float columnHeight = height - kGirder - kSlab;
    float rows[2] = { y0 + kColumn*0.5f, y1 - kColumn*0.5f };

    // The slab of the storey below a point stands on, the ground for the first storey
    auto support = [&](float x)
    {
        int best = -1;
        float bestDistance = 1e9f;
        for (int slab : below)
        {
            const CastlePieceDef& piece = mOut->pieces[slab];
            float distance = Math::Max(0.0f, Math::Abs(x - piece.position.x) - piece.size.x*0.5f);
            if (distance < bestDistance)
            {
                bestDistance = distance;
                best = slab;
            }
        }

        return best;
    };

    Vector<float> xs;
    for (int i = 0; i <= bays; i++)
        xs.Add(i == 0 ? x0 + kColumn*0.5f : (i == bays ? x1 - kColumn*0.5f : x0 + bay*(float)i));

    Vector<Member> columns[2];
    Vector<Member> girders[2];
    float girderZ = z + columnHeight + kGirder*0.5f;
    Vector<Vec3F> tops;
    Vector<int> topPieces;

    for (int r = 0; r < 2; r++)
    {
        for (int i = 0; i <= bays; i++)
        {
            Vec3F base(xs[i], rows[r], z);
            // A tall tower's columns are one piece a storey: a long chain of segments would sag
            Member column = AddMember(M::Steel, base, base + Vec3F(0.0f, 0.0f, columnHeight), kColumn, kColumn, 1.4f,
                                      mTallFrame ? columnHeight : columnHeight*0.5f, tint, 1, Vec3F(1.0f, 0.0f, 0.0f));
            AddJoint(column.parts[0], support(xs[i]), base, 2.0f, JointKind::Plastic);
            columns[r].Add(column);

            // A column goes on through the floor: it holds on the one below it, not only on the slab
            for (int k = 0; k < mColumnTops.Count(); k++)
            {
                Vec3F under = mColumnTops[k];
                if (Math::Abs(under.x - base.x) < 0.6f && Math::Abs(under.y - base.y) < 0.6f)
                {
                    AddJoint(column.parts[0], mColumnTopPieces[k], Vec3F(base.x, base.y, (base.z + under.z)*0.5f), 2.0f,
                             JointKind::Plastic);
                    break;
                }
            }

            tops.Add(base + Vec3F(0.0f, 0.0f, columnHeight));
            topPieces.Add(column.parts.Last());
        }

        for (int j = 0; j < bays; j++)
        {
            Member girder = AddMember(M::Steel, Vec3F(xs[j] + 0.01f, rows[r], girderZ),
                                      Vec3F(xs[j + 1] - 0.01f, rows[r], girderZ), kColumn, kGirder, 1.4f, bay*0.5f,
                                      tint, 1, Vec3F(0.0f, 0.0f, 1.0f));
            JoinMembers(girder, columns[r][j], Vec3F(xs[j], rows[r], z + columnHeight), 1.6f);
            JoinMembers(girder, columns[r][j + 1], Vec3F(xs[j + 1], rows[r], z + columnHeight), 1.6f);
            if (j > 0)
                JoinMembers(girder, girders[r][j - 1], Vec3F(xs[j], rows[r], girderZ), 1.2f);

            girders[r].Add(girder);
        }
    }

    // Slabs on the girders, one a bay
    float slabZ = z + columnHeight + kGirder;
    slabs.Clear();
    for (int j = 0; j < bays; j++)
    {
        float sx0 = x0 + bay*(float)j;
        float sx1 = sx0 + bay;
        float middle = (sx0 + sx1)*0.5f;
        int slab = AddPiece(Kind::Brick, M::Concrete, Vec3F(middle, (y0 + y1)*0.5f, slabZ + kSlab*0.5f),
                            Vec3F(bay - 0.02f, y1 - y0, kSlab), Range(0, 3), 2.2f);
        mOut->pieces[slab].mass = mTallFrame ? 0.35f : 0.5f;

        for (int r = 0; r < 2; r++)
            AddJoint(slab, MemberPiece(girders[r][j], Vec3F(middle, rows[r], girderZ)),
                     Vec3F(middle, rows[r], slabZ), 1.5f, JointKind::Plastic);

        if (j > 0)
            AddJoint(slab, slabs.Last(), Vec3F(sx0, (y0 + y1)*0.5f, slabZ + kSlab*0.5f), 3.0f);

        slabs.Add(slab);

        if (z > 0.0f)
            mFloors.Add(Vec3F(middle, (y0 + y1)*0.5f + 0.4f, z));
    }

    mColumnTops = tops;
    mColumnTopPieces = topPieces;

    // Curtain wall of the front: two panes a bay with a mullion between them
    const float mullion = 0.16f;
    float paneBottom = z + 0.04f;
    float paneTop = z + columnHeight - 0.04f;
    for (int j = 0; j < bays; j++)
    {
        float a = xs[j] + kColumn*0.5f + 0.03f;
        float b = xs[j + 1] - kColumn*0.5f - 0.03f;
        float middle = (a + b)*0.5f;

        Member bar = AddMember(M::Steel, Vec3F(middle, rows[0], z), Vec3F(middle, rows[0], z + columnHeight),
                               mullion, mullion, 1.0f, columnHeight, tint, 0, Vec3F(1.0f, 0.0f, 0.0f));
        AddJoint(bar.parts[0], support(middle), Vec3F(middle, rows[0], z), 0.8f, JointKind::Plastic);
        JoinMembers(bar, girders[0][j], Vec3F(middle, rows[0], z + columnHeight), 0.8f);

        for (int side = 0; side < 2; side++)
        {
            float p0 = side == 0 ? a : middle + mullion*0.5f + 0.03f;
            float p1 = side == 0 ? middle - mullion*0.5f - 0.03f : b;
            int pane = AddPane(Vec3F((p0 + p1)*0.5f, rows[0], (paneBottom + paneTop)*0.5f),
                               Vec3F(p1 - p0, kPane, paneTop - paneBottom), 1);
            TieToNeighbours(pane, 3, 0.7f);
        }

        // The back: concrete panels, or glass
        float back0 = xs[j] + kColumn*0.5f + 0.03f;
        float back1 = xs[j + 1] - kColumn*0.5f - 0.03f;
        if (glassBack)
        {
            int pane = AddPane(Vec3F((back0 + back1)*0.5f, rows[1], (paneBottom + paneTop)*0.5f),
                               Vec3F(back1 - back0, kPane, paneTop - paneBottom), 1);
            TieToNeighbours(pane, 2, 0.7f);
        }
        else
        {
            int panel = AddPiece(Kind::Brick, M::Concrete,
                                 Vec3F((back0 + back1)*0.5f, rows[1], (paneBottom + paneTop)*0.5f),
                                 Vec3F(back1 - back0, 0.3f, paneTop - paneBottom), Range(0, 3), 1.2f);
            TieToNeighbours(panel, 2, 1.0f);
        }
    }

    // The sides
    for (int side = 0; side < 2; side++)
    {
        float x = side == 0 ? xs[0] : xs[bays];
        float a = rows[0] + kColumn*0.5f + 0.03f;
        float b = rows[1] - kColumn*0.5f - 0.03f;
        int piece = glassSides ?
            AddPane(Vec3F(x, (a + b)*0.5f, (paneBottom + paneTop)*0.5f), Vec3F(kPane, b - a, paneTop - paneBottom), 1) :
            AddPiece(Kind::Brick, M::Concrete, Vec3F(x, (a + b)*0.5f, (paneBottom + paneTop)*0.5f),
                     Vec3F(0.3f, b - a, paneTop - paneBottom), Range(0, 3), 1.2f);
        TieToNeighbours(piece, 2, glassSides ? 0.7f : 1.0f);
    }
}

void CastleArchitect::EmitRoofTop(float x0, float x1, float y0, float y1, float z, const Vector<int>& slabs, bool tall)
{
    auto slabAt = [&](float x)
    {
        int best = slabs.IsEmpty() ? -1 : slabs[0];
        for (int slab : slabs)
        {
            const CastlePieceDef& piece = mOut->pieces[slab];
            if (Math::Abs(x - piece.position.x) <= piece.size.x*0.5f + 0.01f)
                best = slab;
        }

        return best;
    };

    const float height = 0.7f;
    int blocks = Math::Max(1, (int)std::round((x1 - x0)/2.0f));
    for (int i = 0; i < blocks; i++)
    {
        float a = x0 + (x1 - x0)*(float)i/(float)blocks;
        float b = x0 + (x1 - x0)*(float)(i + 1)/(float)blocks;
        int block = AddPiece(Kind::Brick, M::Concrete, Vec3F((a + b)*0.5f, y0 + 0.15f, z + height*0.5f),
                             Vec3F(b - a - 0.02f, 0.3f, height), Range(0, 3), 1.0f);
        mOut->pieces[block].style = 1;
        AddJoint(block, slabAt((a + b)*0.5f), Vec3F((a + b)*0.5f, y0 + 0.15f, z), 0.8f);
    }

    for (int side = 0; side < 2; side++)
    {
        float x = side == 0 ? x0 + 0.15f : x1 - 0.15f;
        int block = AddPiece(Kind::Brick, M::Concrete, Vec3F(x, (y0 + 0.32f + y1)*0.5f, z + height*0.5f),
                             Vec3F(0.3f, y1 - y0 - 0.34f, height), Range(0, 3), 1.0f);
        mOut->pieces[block].style = 1;
        AddJoint(block, slabAt(x), Vec3F(x, (y0 + y1)*0.5f, z), 0.8f);
    }

    float cx = (x0 + x1)*0.5f;
    float cy = (y0 + y1)*0.5f;
    if (tall)
    {
        Member mast = AddMember(M::Steel, Vec3F(cx, cy + 0.6f, z), Vec3F(cx, cy + 0.6f, z + 4.0f), 0.3f, 0.3f, 2.0f,
                                2.0f, 0, 0, Vec3F(1.0f, 0.0f, 0.0f));
        AddJoint(mast.parts[0], slabAt(cx), Vec3F(cx, cy + 0.6f, z), 3.0f, JointKind::Plastic);
    }
    else
    {
        float x = x1 - 1.4f;
        int unit = AddPiece(Kind::Metal, M::Steel, Vec3F(x, y1 - 1.3f, z + 0.45f), Vec3F(1.6f, 1.1f, 0.9f), 4, 1.0f);
        mOut->pieces[unit].mass = 0.4f;
        AddJoint(unit, slabAt(x), Vec3F(x, y1 - 1.3f, z), 0.8f);
    }

    mTops.Add(Vec3F(x0 + 1.4f, y0 + 1.6f, z));
    mTops.Add(Vec3F(cx - 1.0f, y1 - 1.4f, z));
    if (x1 - x0 > 7.0f)
        mTops.Add(Vec3F(x1 - 1.4f, y0 + 1.6f, z));
}

void CastleArchitect::EmitChimney(int x0, int y0, int size, int courses)
{
    mBands = true;
    EmitTube(x0, y0, size, size, 0.0f, courses, Vector<Opening>(), true, true);
    mBands = false;
}

void CastleArchitect::EmitSteppedGable(int a0, int a1, int c, float z, int face, int steps)
{
    int faceKey = mNextFaceKey++;
    for (int k = 0; k < steps; k++)
    {
        int from = a0 + k + 1;
        int to = a1 - k - 1;
        if (to <= from)
            break;

        EmitCourse(true, from, to, c, z + (float)k, k, Vector<Opening>(), face, faceKey, k == steps - 1 ? kCornice : 0);
    }
}

void CastleArchitect::EmitSheetRoof(float x0, float x1, float y0, float y1, float z, float rise, int plate, bool alongY)
{
    float middle = (x0 + x1)*0.5f;
    float ridgeZ = z + rise;
    int tint = Range(0, 3) == 0 ? 3 : (Range(0, 1) == 0 ? 0 : 1);

    Member ridge = AddMember(M::Steel, Vec3F(middle, y0 + 0.02f, ridgeZ - 0.25f),
                             Vec3F(middle, y1 - 0.02f, ridgeZ - 0.25f),
                             0.3f, 0.4f, 1.2f, 2.5f, 2, 1, Vec3F(0.0f, 0.0f, 1.0f));
    for (int end = 0; end < 2; end++)
    {
        float y = end == 0 ? y0 + 0.3f : y1 - 0.3f;
        Member post = AddMember(M::Steel, Vec3F(middle, y, z), Vec3F(middle, y, ridgeZ - 0.46f), 0.3f, 0.3f, 1.2f, 2.0f,
                                2, 1, Vec3F(1.0f, 0.0f, 0.0f));
        if (post.parts.IsEmpty())
            continue;

        AddJoint(post.parts[0], plate, Vec3F(middle, y, z), 1.5f, JointKind::Plastic);
        JoinMembers(post, ridge, Vec3F(middle, y, ridgeZ - 0.46f), 1.5f);
    }

    int panels = Math::Max(1, (int)std::round((y1 - y0)/3.2f));
    for (int side = 0; side < 2; side++)
    {
        float eave = side == 0 ? x0 + 0.05f : x1 - 0.05f;
        for (int p = 0; p < panels; p++)
        {
            float ya = y0 + (y1 - y0)*(float)p/(float)panels + 0.02f;
            float yb = y0 + (y1 - y0)*(float)(p + 1)/(float)panels - 0.02f;
            float low = z + 0.08f;
            float high = ridgeZ + 0.03f;

            Vector<Vec3F> corners;
            if (side == 0)
            {
                corners.Add(Vec3F(eave, yb, low));
                corners.Add(Vec3F(eave, ya, low));
                corners.Add(Vec3F(middle - 0.02f, ya, high));
                corners.Add(Vec3F(middle - 0.02f, yb, high));
            }
            else
            {
                corners.Add(Vec3F(eave, ya, low));
                corners.Add(Vec3F(eave, yb, low));
                corners.Add(Vec3F(middle + 0.02f, yb, high));
                corners.Add(Vec3F(middle + 0.02f, ya, high));
            }

            Member sheet;
            AddSheet(corners, 2, 0.12f, tint, &sheet);
            if (sheet.parts.IsEmpty())
                continue;

            Vec3F top((corners[2] + corners[3])*0.5f);
            Vec3F bottom((corners[0] + corners[1])*0.5f);
            AddJoint(sheet.parts.Last(), MemberPiece(ridge, top), top, 1.0f, JointKind::Plastic);
            AddJoint(sheet.parts[0], plate, bottom, 1.0f, JointKind::Plastic);
        }
    }
}

void CastleArchitect::EmitChests(int firstPiece)
{
    int count = mPlan.chests;
    if (count <= 0 || firstPiece >= mOut->pieces.Count())
        return;

    const Vec3F size(1.0f, 0.7f, 0.72f);

    Vec3F min(1e9f, 1e9f, 1e9f);
    Vec3F max(-1e9f, -1e9f, -1e9f);
    for (int i = firstPiece; i < mOut->pieces.Count(); i++)
    {
        Vec3F low, high;
        PieceBounds(mOut->pieces[i], low, high);
        min = Vec3F(Math::Min(min.x, low.x), Math::Min(min.y, low.y), Math::Min(min.z, low.z));
        max = Vec3F(Math::Max(max.x, high.x), Math::Max(max.y, high.y), Math::Max(max.z, high.z));
    }

    min.x = Math::Max(min.x, mZone0);
    max.x = Math::Min(max.x, mZone1);

    Vector<Vec3F> spots = mFloors;
    for (auto& top : mTops)
        spots.Add(top);

    std::stable_sort(spots.begin(), spots.end(), [](const Vec3F& a, const Vec3F& b) { return a.z > b.z; });

    for (int i = 0; i < count; i++)
    {
        Vec3F center;
        bool placed = false;
        for (int attempt = 0; attempt < 12 && !placed && !spots.IsEmpty(); attempt++)
        {
            int pick = Range(0, Math::Max(0, (int)((float)spots.Count()*0.6f) - 1));
            Vec3F spot = spots[pick];
            spots.RemoveAt(pick);
            if (spot.x < mZone0 + 0.8f || spot.x > mZone1 - 0.8f)
                continue;

            center = spot + Vec3F(0.0f, 0.0f, size.z*0.5f + 0.01f);
            placed = !Overlaps(center, size, firstPiece);
        }

        for (int attempt = 0; attempt < 8 && !placed; attempt++)
        {
            center = Vec3F(Math::Lerp(min.x + 1.0f, max.x - 1.0f, Unit()), max.y + 0.9f + Unit()*0.6f, size.z*0.5f);
            placed = !Overlaps(center, size, firstPiece);
        }

        if (!placed)
            continue;

        int chest = AddPiece(Kind::Chest, M::Chest, center, size, 0, 1.0f);
        mOut->pieces[chest].loot = Math::Max(1, mPlan.loot);
    }
}
