#include "o2/stdafx.h"
#include "CastleArchitect.h"

#include "o2/Utils/Math/Math.h"

#include <algorithm>
#include <cmath>

// The buildings of the industrial and the modern levels: steel frames of members on plastic joints, slabs and
// panels of concrete, curtain walls of glass, corrugated sheets, brick halls with stepped gables

namespace
{
    const float kColumn = 0.5f;  // Section of a steel column
    const float kGirder = 0.5f;  // Depth of a girder
    const float kSlab = 0.4f;    // Thickness of a floor slab
    const float kPane = 0.12f;   // Thickness of a pane of glass
    const float kStorey = 3.0f;  // Height of a storey of an office
    const int   kCornice = 2;    // The top course of a gable stands out like the cornice of a wall

    typedef CastlePieceDef::Kind Kind;
    typedef CastleJointDef::Kind JointKind;
    namespace M = CastleMaterials;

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

    int MajorAxis(const Vec3F& v)
    {
        if (Math::Abs(v.x) > 0.999f) return 0;
        if (Math::Abs(v.y) > 0.999f) return 1;
        if (Math::Abs(v.z) > 0.999f) return 2;
        return -1;
    }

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

CastleArchitect::Member CastleArchitect::AddMember(int material, const Vec3F& from, const Vec3F& to, float width, float height,
                                                   float strength, float segment, int tint, int style, const Vec3F& up)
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

// A corrugated sheet over the four corners of its middle plane, counter-clockwise seen from outside: segments
// from its lower edge to its upper one, so it folds across
int CastleArchitect::AddSheet(const Vector<Vec3F>& corners, int segments, float thickness, int tint, Member* member)
{
    Vec3F bottom = (corners[0] + corners[1])*0.5f;
    Vec3F top = (corners[3] + corners[2])*0.5f;
    float width = Length(corners[1] - corners[0]);
    Vec3F normal = Normalize(Cross(corners[1] - corners[0], corners[3] - corners[0]));

    Member sheet = AddMember(M::Sheet, bottom, top, width, thickness, 1.0f, Length(top - bottom)/(float)Math::Max(1, segments),
                             tint, 0, normal);
    if (member)
        *member = sheet;

    return sheet.parts.IsEmpty() ? -1 : sheet.parts[0];
}

// An office or a skyscraper: storeys of a steel frame - columns, girders and slabs of concrete - glass between
// the columns of the front, concrete panels on the back and the sides; a skyscraper is glass all round, steps
// back near its top and wears a mast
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
                                      const Vector<int>& below, Vector<int>& slabs, bool glassSides, bool glassBack, int tint)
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
            // The columns of a tall tower are one piece a storey: a long chain of segments would sag under it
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
            Member girder = AddMember(M::Steel, Vec3F(xs[j] + 0.01f, rows[r], girderZ), Vec3F(xs[j + 1] - 0.01f, rows[r], girderZ),
                                      kColumn, kGirder, 1.4f, bay*0.5f, tint, 1, Vec3F(0.0f, 0.0f, 1.0f));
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
            AddJoint(slab, MemberPiece(girders[r][j], Vec3F(middle, rows[r], girderZ)), Vec3F(middle, rows[r], slabZ), 1.5f,
                     JointKind::Plastic);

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

        Member bar = AddMember(M::Steel, Vec3F(middle, rows[0], z), Vec3F(middle, rows[0], z + columnHeight), mullion, mullion,
                               1.0f, columnHeight, tint, 0, Vec3F(1.0f, 0.0f, 0.0f));
        AddJoint(bar.parts[0], support(middle), Vec3F(middle, rows[0], z), 0.8f, JointKind::Plastic);
        JoinMembers(bar, girders[0][j], Vec3F(middle, rows[0], z + columnHeight), 0.8f);

        for (int side = 0; side < 2; side++)
        {
            float p0 = side == 0 ? a : middle + mullion*0.5f + 0.03f;
            float p1 = side == 0 ? middle - mullion*0.5f - 0.03f : b;
            int pane = AddPane(Vec3F((p0 + p1)*0.5f, rows[0], (paneBottom + paneTop)*0.5f), Vec3F(p1 - p0, kPane, paneTop - paneBottom), 1);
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
            int panel = AddPiece(Kind::Brick, M::Concrete, Vec3F((back0 + back1)*0.5f, rows[1], (paneBottom + paneTop)*0.5f),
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

// A parapet of concrete blocks round the roof; air conditioners on an office, a mast on a skyscraper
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
        Member mast = AddMember(M::Steel, Vec3F(cx, cy + 0.6f, z), Vec3F(cx, cy + 0.6f, z + 4.0f), 0.3f, 0.3f, 2.0f, 2.0f, 0, 0,
                                Vec3F(1.0f, 0.0f, 0.0f));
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

// A brick hall with tall windows of small panes, a gate of sheet, stepped gables over a row of roofs of
// corrugated sheets and a tall chimney with iron bands behind
void CastleArchitect::EmitFactory()
{
    if (mBrickMaterial == M::Stone)
        mBrickMaterial = M::Brick;

    int teeth = Math::Clamp(mWidth/6, 1, 3);
    int toothWidth = Math::Max(5, (mWidth + teeth - 1)/teeth);
    if (toothWidth%2 == 0)
        toothWidth++;

    int sx = teeth*toothWidth;
    int sy = 7;
    int courses = Height(Range(7, 8));

    Vector<Opening> openings;
    int gateWidth = 3;
    int gate0 = (sx - gateWidth)/2;
    Opening gate;
    gate.face = 0;
    gate.a0 = gate0;
    gate.a1 = gate0 + gateWidth;
    gate.k0 = 0;
    gate.k1 = Math::Min(4, courses - 3);
    openings.Add(gate);

    int windowTop = Math::Min(courses - 2, 6);
    for (int a = 2; a + 2 <= sx - 2; a += 4)
    {
        if (a + 2 > gate0 - 1 && a < gate.a1 + 1)
            continue;

        Opening window;
        window.face = 0;
        window.a0 = a;
        window.a1 = a + 2;
        window.k0 = 2;
        window.k1 = windowTop;
        openings.Add(window);
    }

    for (int face = 2; face < 4; face++)
    {
        Opening window;
        window.face = face;
        window.a0 = (sy - 2)/2;
        window.a1 = window.a0 + 2;
        window.k0 = 2;
        window.k1 = Math::Min(courses - 2, 5);
        openings.Add(window);
    }

    mBands = mPlan.iron > 0.0f && Chance(mPlan.iron);
    EmitTube(0, 0, sx, sy, 0.0f, courses, openings, true, true);
    mBands = false;

    // Windows of small framed panes: a grid of them in every opening
    for (auto& opening : openings)
    {
        if (opening.k0 == 0)
            continue;

        bool alongX = opening.face < 2;
        float c = opening.face == 0 ? 0.5f : (opening.face == 1 ? (float)sy - 0.5f : (opening.face == 2 ? 0.5f : (float)sx - 0.5f));
        float width = (float)(opening.a1 - opening.a0) - 0.04f;
        float total = (float)(opening.k1 - opening.k0) - 0.04f;
        int columns = opening.a1 - opening.a0;
        int rows = Math::Max(2, (opening.k1 - opening.k0 + 1)*2/3);
        for (int column = 0; column < columns; column++)
        {
            for (int row = 0; row < rows; row++)
            {
                float along = (float)opening.a0 + 0.02f + width*((float)column + 0.5f)/(float)columns;
                float z = (float)opening.k0 + 0.02f + total*((float)row + 0.5f)/(float)rows;
                float paneWidth = width/(float)columns - 0.03f;
                float paneHeight = total/(float)rows - 0.03f;
                Vec3F center = alongX ? Vec3F(along, c, z) : Vec3F(c, along, z);
                Vec3F size = alongX ? Vec3F(paneWidth, 0.1f, paneHeight) : Vec3F(0.1f, paneWidth, paneHeight);
                int pane = AddPane(center, size, 1, 1.0f);
                TieToNeighbours(pane, 2, 0.6f);
            }
        }
    }

    // A shutter of sheet in the gate
    {
        float middle = (float)(gate.a0 + gate.a1)*0.5f;
        float half = (float)gateWidth*0.5f - 0.04f;
        float top = (float)gate.k1 - 0.06f;
        Vector<Vec3F> corners;
        corners.Add(Vec3F(middle - half, 0.5f, 0.02f));
        corners.Add(Vec3F(middle + half, 0.5f, 0.02f));
        corners.Add(Vec3F(middle + half, 0.5f, top));
        corners.Add(Vec3F(middle - half, 0.5f, top));
        Member shutter;
        AddSheet(corners, 3, 0.12f, Range(0, 1) == 0 ? 1 : 4, &shutter);
        if (!shutter.parts.IsEmpty())
            AddJoint(shutter.parts[0], -1, Vec3F(middle, 0.5f, 0.0f), 0.8f, JointKind::Plastic);
    }

    // The frame inside carries the roofs
    int plate = EmitFrame(0, 0, sx, sy, 0.0f, courses, courses, -1);
    float top = (float)courses;
    int steps = (toothWidth - 1)/2;
    for (int t = 0; t < teeth; t++)
    {
        int a0 = t*toothWidth;
        int a1 = a0 + toothWidth;
        EmitSteppedGable(a0, a1, 0, top, 0, steps);
        EmitSteppedGable(a0, a1, sy - 1, top, 1, steps);
        EmitSheetRoof((float)a0, (float)a1, 1.0f, (float)sy - 1.0f, top, (float)steps, plate, true);
    }

    int chimneyCourses = Math::Max(courses + 6, (int)((float)courses*1.9f));
    EmitChimney(sx - 5, sy + 1, 4, chimneyCourses);
}

void CastleArchitect::EmitChimney(int x0, int y0, int size, int courses)
{
    mBands = true;
    EmitTube(x0, y0, size, size, 0.0f, courses, Vector<Opening>(), true, true);
    mBands = false;
}

// A gable of masonry over the end of a roof: every course one unit shorter at both ends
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

// A roof of corrugated sheets over a ridge running along y: two slopes from the eaves at x0 and x1, the ridge
// beam on two posts standing on the plate
void CastleArchitect::EmitSheetRoof(float x0, float x1, float y0, float y1, float z, float rise, int plate, bool alongY)
{
    float middle = (x0 + x1)*0.5f;
    float ridgeZ = z + rise;
    int tint = Range(0, 3) == 0 ? 3 : (Range(0, 1) == 0 ? 0 : 1);

    Member ridge = AddMember(M::Steel, Vec3F(middle, y0 + 0.02f, ridgeZ - 0.25f), Vec3F(middle, y1 - 0.02f, ridgeZ - 0.25f), 0.3f, 0.4f,
                             1.2f, 2.5f, 2, 1, Vec3F(0.0f, 0.0f, 1.0f));
    for (int end = 0; end < 2; end++)
    {
        float y = end == 0 ? y0 + 0.3f : y1 - 0.3f;
        Member post = AddMember(M::Steel, Vec3F(middle, y, z), Vec3F(middle, y, ridgeZ - 0.46f), 0.3f, 0.3f, 1.2f, 2.0f, 2, 1,
                                Vec3F(1.0f, 0.0f, 0.0f));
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

// Four steel legs braced by rings of struts and diagonal rods, a deck on them and a tank of riveted plates
// under a cone roof
void CastleArchitect::EmitWaterTower()
{
    float side = Math::Clamp((float)mWidth, 4.0f, 7.0f);
    float height = (float)Height(Range(12, 14));
    int tint = Range(0, 1) == 0 ? 0 : 3;
    int tankTint = Range(0, 2) == 0 ? 3 : (Range(0, 1) == 0 ? 4 : 1);
    float cx = side*0.5f;
    float cy = side*0.5f;

    Vec3F corners[4] = { Vec3F(0.3f, 0.3f, 0.0f), Vec3F(side - 0.3f, 0.3f, 0.0f), Vec3F(side - 0.3f, side - 0.3f, 0.0f),
                         Vec3F(0.3f, side - 0.3f, 0.0f) };
    Member legs[4];
    for (int i = 0; i < 4; i++)
    {
        legs[i] = AddMember(M::Steel, corners[i], corners[i] + Vec3F(0.0f, 0.0f, height), 0.5f, 0.5f, 1.4f, 1.7f, tint, 1,
                            Vec3F(1.0f, 0.0f, 0.0f));
        AddJoint(legs[i].parts[0], -1, corners[i], 2.2f, JointKind::Plastic);
    }

    float levels[4] = { 0.0f, height/3.0f, height*2.0f/3.0f, height - 0.3f };
    for (int l = 1; l < 4; l++)
    {
        float z = levels[l];
        for (int f = 0; f < 4; f++)
        {
            Vec3F a = corners[f];
            Vec3F b = corners[(f + 1)%4];
            Vec3F direction = Normalize(b - a);
            Vec3F out = Normalize(Vec3F(direction.y, -direction.x, 0.0f));

            Member strut = AddMember(M::Steel, a + direction*0.27f + Vec3F(0.0f, 0.0f, z), b - direction*0.27f + Vec3F(0.0f, 0.0f, z),
                                     0.3f, 0.36f, 1.0f, 1.8f, tint, 1, Vec3F(0.0f, 0.0f, 1.0f));
            JoinMembers(strut, legs[f], a + Vec3F(0.0f, 0.0f, z), 1.2f);
            JoinMembers(strut, legs[(f + 1)%4], b + Vec3F(0.0f, 0.0f, z), 1.2f);

            // A rod across the face, outside the legs
            bool rising = (l + f)%2 == 0;
            Vec3F from = (rising ? a : b) + out*0.42f + Vec3F(0.0f, 0.0f, levels[l - 1] + 0.45f);
            Vec3F to = (rising ? b : a) + out*0.42f + Vec3F(0.0f, 0.0f, z - 0.45f);
            Member rod = AddMember(M::Steel, from, to, 0.14f, 0.14f, 0.7f, 1.8f, tint, 0, out);
            JoinMembers(rod, legs[rising ? f : (f + 1)%4], from - out*0.42f, 0.8f);
            JoinMembers(rod, legs[rising ? (f + 1)%4 : f], to - out*0.42f, 0.8f);
        }
    }

    float deckZ = height;
    int deck = AddPiece(Kind::Metal, M::Sheet, Vec3F(cx, cy, deckZ + 0.1f), Vec3F(side + 0.8f, side + 0.8f, 0.2f), 2, 1.5f);
    mOut->pieces[deck].mass = 0.5f;
    for (int i = 0; i < 4; i++)
        AddJoint(legs[i].parts.Last(), deck, corners[i] + Vec3F(0.0f, 0.0f, deckZ), 2.0f, JointKind::Plastic);

    // Eight plates round the tank, welded to the deck and to each other
    float radius = side*0.5f - 0.15f;
    float tankHeight = Math::Max(3.0f, side*0.75f);
    float tankZ = deckZ + 0.2f;
    const int plates = 8;
    float plateWidth = 2.0f*radius*std::tan(Math::PI()/(float)plates);
    Member previous;
    Member first;
    for (int k = 0; k <= plates; k++)
    {
        Member plate;
        if (k < plates)
        {
            float angle = Math::PI()*2.0f*(float)k/(float)plates;
            Vec3F outward(std::cos(angle), std::sin(angle), 0.0f);
            Vec3F base = Vec3F(cx, cy, tankZ) + outward*(radius*std::cos(Math::PI()/(float)plates));
            plate = AddMember(M::Steel, base, base + Vec3F(0.0f, 0.0f, tankHeight), plateWidth - 0.04f, 0.16f, 1.2f, tankHeight*0.5f,
                              tankTint, 0, outward);
            for (int part : plate.parts)
                mOut->pieces[part].mass = 0.35f;

            AddJoint(plate.parts[0], deck, base, 1.6f, JointKind::Plastic);
            if (k == 0)
                first = plate;
        }
        else
            plate = first;

        if (k > 0 && !previous.parts.IsEmpty() && !plate.parts.IsEmpty())
        {
            float edge = Math::PI()*2.0f*((float)k - 0.5f)/(float)plates;
            Vec3F corner = Vec3F(cx + std::cos(edge)*radius, cy + std::sin(edge)*radius, tankZ);
            for (int s = 0; s < Math::Min(previous.parts.Count(), plate.parts.Count()); s++)
            {
                float z = tankHeight*((float)s + 0.5f)/(float)plate.parts.Count();
                AddJoint(previous.parts[s], plate.parts[s], corner + Vec3F(0.0f, 0.0f, z), 1.0f, JointKind::Plastic);
            }
        }

        previous = plate;
    }

    Vector<Vec3F> points;
    for (int k = 0; k < plates; k++)
    {
        float angle = Math::PI()*2.0f*((float)k + 0.5f)/(float)plates;
        points.Add(Vec3F(std::cos(angle)*(radius + 0.25f), std::sin(angle)*(radius + 0.25f), 0.0f));
    }

    for (int k = 0; k < plates; k++)
        points.Add(Vec3F(0.0f, 0.0f, tankHeight*0.45f));

    int roof = AddPrism(Kind::Metal, M::Sheet, Vec3F(cx, cy, tankZ + tankHeight + 0.02f), points, tankTint, 1.0f);
    mOut->pieces[roof].style = 2;
    mOut->pieces[roof].mass = 0.3f;
    int count = mOut->pieces.Count();
    for (int k = 0; k < 4; k++)
    {
        int part = -1;
        for (int i = count - 1; i >= 0 && part < 0; i--)
        {
            const CastlePieceDef& piece = mOut->pieces[i];
            if (piece.material == M::Steel && piece.kind == Kind::Metal && piece.stage == mStage &&
                Math::Abs(piece.position.z - (tankZ + tankHeight*0.75f)) < 0.3f)
            {
                float angle = std::atan2(piece.position.y - cy, piece.position.x - cx);
                float wanted = Math::PI()*0.5f*(float)k;
                float difference = std::fmod(Math::Abs(angle - wanted) + Math::PI(), Math::PI()*2.0f) - Math::PI();
                if (Math::Abs(difference) < 0.3f)
                    part = i;
            }
        }

        if (part >= 0)
            AddJoint(roof, part, mOut->pieces[part].position + Vec3F(0.0f, 0.0f, tankHeight*0.25f), 1.2f, JointKind::Plastic);
    }

    // The deck corners outside the tank, high and hard to reach
    float corner = side*0.5f + 0.1f;
    mTops.Add(Vec3F(cx - corner*0.86f, cy - corner*0.86f, deckZ + 0.2f));
    mTops.Add(Vec3F(cx + corner*0.86f, cy - corner*0.86f, deckZ + 0.2f));
}

// A hangar: portal frames of steel every bay, walls and a roof of corrugated sheets, a shutter in the middle
void CastleArchitect::EmitHangar()
{
    const float bay = 4.0f;
    int bays = Math::Clamp((int)std::round((float)mWidth/bay), 2, 5);
    float width = (float)bays*bay;
    float depth = 7.0f;
    float wall = Math::Max(3.0f, (float)Height(Range(5, 6))*0.85f);
    float rise = depth*0.3f;
    const int tints[] = { 0, 1, 5 };
    int tint = tints[Range(0, 2)];
    const int sheetTints[] = { 0, 1, 2, 3, 4 };
    int sheetTint = sheetTints[Range(0, 4)];
    float rows[2] = { 0.25f, depth - 0.25f };
    float ridgeY = depth*0.5f;
    float ridgeZ = wall + rise;

    Vector<float> xs;
    for (int i = 0; i <= bays; i++)
        xs.Add(Math::Clamp((float)i*bay, 0.25f, width - 0.25f));

    Vector<Member> columns[2], rafters[2], eaves[2];
    Vector<Member> ridges;
    for (int i = 0; i <= bays; i++)
    {
        for (int r = 0; r < 2; r++)
        {
            Vec3F base(xs[i], rows[r], 0.0f);
            Member column = AddMember(M::Steel, base, base + Vec3F(0.0f, 0.0f, wall), 0.5f, 0.5f, 1.0f, 1.6f, tint, 1, Vec3F(1.0f, 0.0f, 0.0f));
            AddJoint(column.parts[0], -1, base, 1.2f, JointKind::Plastic);
            columns[r].Add(column);

            Vec3F eave(xs[i], rows[r], wall + 0.25f);
            Vec3F apex(xs[i], ridgeY + (r == 0 ? -0.22f : 0.22f), ridgeZ);
            Member rafter = AddMember(M::Steel, eave, apex, 0.4f, 0.45f, 1.2f, 1.6f, tint, 1, Vec3F(0.0f, 0.0f, 1.0f));
            JoinMembers(rafter, column, Vec3F(xs[i], rows[r], wall), 1.4f);
            rafters[r].Add(rafter);
        }

        JoinMembers(rafters[0][i], rafters[1][i], Vec3F(xs[i], ridgeY, ridgeZ), 1.2f);
    }

    for (int j = 0; j < bays; j++)
    {
        for (int r = 0; r < 2; r++)
        {
            Member eave = AddMember(M::Steel, Vec3F(xs[j] + 0.27f, rows[r], wall - 0.3f), Vec3F(xs[j + 1] - 0.27f, rows[r], wall - 0.3f),
                                    0.3f, 0.4f, 1.0f, 2.0f, tint, 1, Vec3F(0.0f, 0.0f, 1.0f));
            JoinMembers(eave, columns[r][j], Vec3F(xs[j], rows[r], wall - 0.3f), 1.2f);
            JoinMembers(eave, columns[r][j + 1], Vec3F(xs[j + 1], rows[r], wall - 0.3f), 1.2f);
            eaves[r].Add(eave);
        }

        Member ridge = AddMember(M::Steel, Vec3F(xs[j] + 0.22f, ridgeY, ridgeZ + 0.1f), Vec3F(xs[j + 1] - 0.22f, ridgeY, ridgeZ + 0.1f),
                                 0.3f, 0.35f, 1.0f, 2.0f, tint, 1, Vec3F(0.0f, 0.0f, 1.0f));
        JoinMembers(ridge, rafters[0][j], Vec3F(xs[j], ridgeY, ridgeZ), 1.0f);
        JoinMembers(ridge, rafters[0][j + 1], Vec3F(xs[j + 1], ridgeY, ridgeZ), 1.0f);
        ridges.Add(ridge);
    }

    // The front: two sheets a bay on the columns, a red shutter in the middle bay
    int door = bays/2;
    for (int j = 0; j < bays; j++)
    {
        float a = xs[j] + 0.02f;
        float b = xs[j + 1] - 0.02f;
        float middle = (a + b)*0.5f;
        for (int part = 0; part < 2; part++)
        {
            float p0 = part == 0 ? a : middle + 0.01f;
            float p1 = part == 0 ? middle - 0.01f : b;
            Vector<Vec3F> corners;
            corners.Add(Vec3F(p0, -0.08f, 0.02f));
            corners.Add(Vec3F(p1, -0.08f, 0.02f));
            corners.Add(Vec3F(p1, -0.08f, wall - 0.05f));
            corners.Add(Vec3F(p0, -0.08f, wall - 0.05f));
            Member sheet;
            AddSheet(corners, 3, 0.1f, j == door ? 1 : sheetTint, &sheet);
            if (sheet.parts.IsEmpty())
                continue;

            // Bolted at the foot and to the eave: a hit dents and folds it before it tears off
            AddJoint(sheet.parts[0], -1, Vec3F((p0 + p1)*0.5f, -0.08f, 0.0f), 1.6f, JointKind::Plastic);
            AddJoint(sheet.parts.Last(), MemberPiece(eaves[0][j], Vec3F((p0 + p1)*0.5f, rows[0], wall - 0.3f)),
                     Vec3F((p0 + p1)*0.5f, -0.04f, wall - 0.3f), 1.2f, JointKind::Plastic);
        }
    }

    // The sides
    for (int s = 0; s < 2; s++)
    {
        float x = s == 0 ? -0.08f : width + 0.08f;
        for (int part = 0; part < 2; part++)
        {
            float p0 = part == 0 ? 0.52f : depth*0.5f + 0.01f;
            float p1 = part == 0 ? depth*0.5f - 0.01f : depth - 0.52f;
            Vector<Vec3F> corners;
            if (s == 0)
            {
                corners.Add(Vec3F(x, p1, 0.02f));
                corners.Add(Vec3F(x, p0, 0.02f));
                corners.Add(Vec3F(x, p0, wall - 0.05f));
                corners.Add(Vec3F(x, p1, wall - 0.05f));
            }
            else
            {
                corners.Add(Vec3F(x, p0, 0.02f));
                corners.Add(Vec3F(x, p1, 0.02f));
                corners.Add(Vec3F(x, p1, wall - 0.05f));
                corners.Add(Vec3F(x, p0, wall - 0.05f));
            }

            Member sheet;
            AddSheet(corners, 3, 0.1f, sheetTint, &sheet);
            if (!sheet.parts.IsEmpty())
            {
                AddJoint(sheet.parts[0], -1, Vec3F(x, (p0 + p1)*0.5f, 0.0f), 1.6f, JointKind::Plastic);
                AddJoint(sheet.parts.Last(), MemberPiece(columns[part][s == 0 ? 0 : bays], Vec3F(xs[s == 0 ? 0 : bays], rows[part], wall - 0.6f)),
                         Vec3F(x, rows[part], wall - 0.6f), 0.8f, JointKind::Tie);
            }
        }
    }

    // The roof: a sheet a bay on each slope, lying on the rafters
    for (int j = 0; j < bays; j++)
    {
        for (int r = 0; r < 2; r++)
        {
            Vec3F eave(0.0f, rows[r], wall + 0.25f);
            Vec3F apex(0.0f, ridgeY, ridgeZ);
            Vec3F axis = Normalize(apex - eave);
            Vec3F up = Normalize(Vec3F(0.0f, 0.0f, 1.0f) - axis*axis.z);
            Vec3F low = eave - axis*0.35f + up*0.3f;
            Vec3F high = apex + up*0.3f;
            float a = xs[j] - (j == 0 ? 0.3f : -0.02f);
            float b = xs[j + 1] + (j + 1 == bays ? 0.3f : -0.02f);

            Vector<Vec3F> corners;
            if (r == 0)
            {
                corners.Add(Vec3F(a, low.y, low.z));
                corners.Add(Vec3F(b, low.y, low.z));
                corners.Add(Vec3F(b, high.y, high.z));
                corners.Add(Vec3F(a, high.y, high.z));
            }
            else
            {
                corners.Add(Vec3F(b, low.y, low.z));
                corners.Add(Vec3F(a, low.y, low.z));
                corners.Add(Vec3F(a, high.y, high.z));
                corners.Add(Vec3F(b, high.y, high.z));
            }

            Member sheet;
            AddSheet(corners, 2, 0.1f, sheetTint, &sheet);
            if (sheet.parts.IsEmpty())
                continue;

            for (int end = 0; end < 2; end++)
            {
                const Member& rafter = rafters[r][j + end];
                Vec3F point(xs[j + end], (low.y + high.y)*0.5f, (low.z + high.z)*0.5f);
                AddJoint(MemberPiece(sheet, point), MemberPiece(rafter, point), point, 0.8f, JointKind::Plastic);
            }
        }

        mFloors.Add(Vec3F((xs[j] + xs[j + 1])*0.5f, depth*0.5f, 0.0f));
    }
}

// A truss bridge of steel between two brick piers, a deck of planks on cross beams
void CastleArchitect::EmitBridge()
{
    if (mBrickMaterial == M::Stone)
        mBrickMaterial = M::Brick;

    const int pier = 3;
    const int depth = 4;
    int span = Math::Clamp(mWidth - 2*pier, 8, 16);
    span -= span%2;
    int pierCourses = Height(Range(5, 7));
    const float truss = 3.0f;
    int tint = Range(0, 2) == 0 ? 3 : (Range(0, 1) == 0 ? 0 : 1);

    for (int p = 0; p < 2; p++)
    {
        int x0 = p == 0 ? 0 : pier + span;
        EmitTube(x0, 0, pier, depth, 0.0f, pierCourses, Vector<Opening>(), true, true);
    }

    float z = (float)pierCourses;
    int caps[2];
    for (int p = 0; p < 2; p++)
    {
        float cx = p == 0 ? (float)pier*0.5f : (float)(pier + span) + (float)pier*0.5f;
        caps[p] = AddPiece(Kind::Brick, M::Concrete, Vec3F(cx, (float)depth*0.5f, z + 0.2f), Vec3F((float)pier, (float)depth, 0.4f), 1, 2.0f);
    }

    float deckZ = z + 0.4f;
    float start = (float)pier - 1.0f;
    float end = (float)(pier + span) + 1.0f;
    float rows[2] = { 0.3f, (float)depth - 0.3f };
    int panels = span/2;

    Member bottom[2], top[2];
    for (int r = 0; r < 2; r++)
    {
        bottom[r] = AddMember(M::Steel, Vec3F(start, rows[r], deckZ + 0.2f), Vec3F(end, rows[r], deckZ + 0.2f), 0.4f, 0.4f, 0.9f, 2.0f,
                              tint, 1, Vec3F(0.0f, 0.0f, 1.0f));
        top[r] = AddMember(M::Steel, Vec3F((float)pier, rows[r], deckZ + truss), Vec3F((float)(pier + span), rows[r], deckZ + truss),
                           0.4f, 0.4f, 0.9f, 2.0f, tint, 1, Vec3F(0.0f, 0.0f, 1.0f));
        for (int p = 0; p < 2; p++)
        {
            float x = p == 0 ? start + 0.5f : end - 0.5f;
            AddJoint(MemberPiece(bottom[r], Vec3F(x, rows[r], deckZ)), caps[p], Vec3F(x, rows[r], deckZ), 0.8f);
        }

        // Posts at every panel and diagonals falling towards the middle
        for (int k = 0; k <= panels; k++)
        {
            float x = (float)pier + 2.0f*(float)k;
            Member post = AddMember(M::Steel, Vec3F(x, rows[r], deckZ + 0.42f), Vec3F(x, rows[r], deckZ + truss - 0.22f), 0.3f, 0.3f,
                                    1.0f, 1.3f, tint, 1, Vec3F(1.0f, 0.0f, 0.0f));
            JoinMembers(post, bottom[r], Vec3F(x, rows[r], deckZ + 0.4f), 1.2f);
            JoinMembers(post, top[r], Vec3F(x, rows[r], deckZ + truss - 0.2f), 1.2f);

            if (k == panels)
                continue;

            bool left = k < panels/2;
            float xa = left ? x + 0.2f : x + 1.8f;
            float xb = left ? x + 1.8f : x + 0.2f;
            Vec3F from(xa, rows[r] + (r == 0 ? -0.24f : 0.24f), deckZ + 0.5f);
            Vec3F to(xb, rows[r] + (r == 0 ? -0.24f : 0.24f), deckZ + truss - 0.3f);
            Member diagonal = AddMember(M::Steel, from, to, 0.16f, 0.22f, 0.8f, 1.8f, tint, 0, Vec3F(0.0f, r == 0 ? -1.0f : 1.0f, 0.0f));
            JoinMembers(diagonal, bottom[r], Vec3F(xa, rows[r], deckZ + 0.4f), 0.9f);
            JoinMembers(diagonal, top[r], Vec3F(xb, rows[r], deckZ + truss - 0.2f), 0.9f);
        }
    }

    // Cross beams under the deck and over the top, a plank between every two
    Vector<Member> beams;
    for (int k = 0; k <= panels; k++)
    {
        float x = (float)pier + 2.0f*(float)k + (k == 0 ? 0.35f : (k == panels ? -0.35f : 0.0f));
        Member beam = AddMember(M::Steel, Vec3F(x, rows[0] + 0.22f, deckZ + 0.2f), Vec3F(x, rows[1] - 0.22f, deckZ + 0.2f), 0.3f, 0.36f,
                                1.0f, 1.8f, 2, 1, Vec3F(0.0f, 0.0f, 1.0f));
        for (int r = 0; r < 2; r++)
            JoinMembers(beam, bottom[r], Vec3F(x, rows[r], deckZ + 0.2f), 1.2f);

        beams.Add(beam);

        Member brace = AddMember(M::Steel, Vec3F(x, rows[0] + 0.22f, deckZ + truss), Vec3F(x, rows[1] - 0.22f, deckZ + truss), 0.24f, 0.3f,
                                 0.8f, 2.0f, 2, 0, Vec3F(0.0f, 0.0f, 1.0f));
        for (int r = 0; r < 2; r++)
            JoinMembers(brace, top[r], Vec3F(x, rows[r], deckZ + truss), 1.0f);
    }

    for (int k = 0; k < panels; k++)
    {
        float x0 = (float)pier + 2.0f*(float)k + 0.05f;
        float x1 = x0 + 1.9f;
        int plank = AddPiece(Kind::Wood, M::Planks, Vec3F((x0 + x1)*0.5f, (float)depth*0.5f, deckZ + 0.48f),
                             Vec3F(x1 - x0, (float)depth - 1.1f, 0.2f), 1, 1.4f);
        AddJoint(plank, MemberPiece(beams[k], Vec3F(x0, 2.0f, deckZ)), Vec3F(x0 + 0.1f, (float)depth*0.5f, deckZ + 0.38f), 0.8f);
        AddJoint(plank, MemberPiece(beams[k + 1], Vec3F(x1, 2.0f, deckZ)), Vec3F(x1 - 0.1f, (float)depth*0.5f, deckZ + 0.38f), 0.8f);
    }

    float middle = (float)pier + (float)span*0.5f;
    mTops.Add(Vec3F(middle - 2.0f, (float)depth*0.5f, deckZ + 0.58f));
    mTops.Add(Vec3F(middle + 2.0f, (float)depth*0.5f, deckZ + 0.58f));
}

// Chests of gold: high up on the tops, the roofs and the floors inside first, behind the barrier when nothing is free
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
