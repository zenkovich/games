#include "o2/stdafx.h"
#include "CastleArchitect.h"

#include "Castle/CastleArchitectDetail.h"
#include "o2/Utils/Math/Math.h"

#include <cmath>

using namespace CastleArchitectDetail;

namespace
{
    const float kPoleHeight = 5.2f;   // Flag pole, units
    const float kPoleSection = 0.2f;
    const float kRafterWidth = 0.22f;
    const float kRafterHeight = 0.26f;
    const float kSheet = 0.14f;       // Thickness of a roof sheet

    // Merlons stand on even distances from the nearest end, which keeps any row symmetric
    bool IsMerlon(int index, int count)
    {
        return Math::Min(index, count - 1 - index) % 2 == 0;
    }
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
        EmitRoof(tower.top == Top::Cone, cx, cy, ((float)sx + eaves)*0.5f, ((float)sy + eaves)*0.5f, z, plate,
                 tower.flag, tight);
    }
}

void CastleArchitect::EmitRoof(bool cone, float cx, float cy, float halfX, float halfY, float z, int plate, bool flag,
                               bool tight)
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

        // A cone's rafters are partly inside the footprint, its eaves would cut the masonry: only a pyramid overhangs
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

    // The top face of a rafter halves the angle between the slopes on its sides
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

            // The rafters under a sheet are skew: it lies parallel to its sector's slope, over the higher rafter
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

void CastleArchitect::EmitGableRoof(float x0, float y0, float x1, float y1, float z, int plate, bool flag)
{
    const float gap = 0.02f;
    const float ridgeSection = 0.32f;

    float cy = (y0 + y1)*0.5f;
    float height = (y1 - y0)*(0.42f + 0.12f*Unit());
    float ridgeZ = z + height;

    // The ridge stands on two posts at the gable ends
    Beam ridge = AddBeam(M::Timber, Vec3F(x0 + 0.3f, cy, ridgeZ - ridgeSection*0.5f),
                         Vec3F(x1 - 0.3f, cy, ridgeZ - ridgeSection*0.5f), ridgeSection, ridgeSection, 1.4f, true);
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
                float xb = Math::Lerp(x0 + 0.35f, x1 - 0.35f, (float)last/(float)(pairs - 1)) +
                    (last == pairs - 1 ? 0.45f : -gap);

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
                AddJoint(sheet, rafters[side][i],
                         Vec3F(Math::Lerp(x0 + 0.35f, x1 - 0.35f, (float)i/(float)(pairs - 1)), middle.y, middle.z),
                         0.8f, JointKind::Tie);
                AddJoint(sheet, rafters[side][last],
                         Vec3F(Math::Lerp(x0 + 0.35f, x1 - 0.35f, (float)last/(float)(pairs - 1)), middle.y,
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
    int pole = AddPiece(Kind::Pole, M::Timber, Vec3F(x, y, z + kPoleHeight*0.5f),
                        Vec3F(kPoleSection, kPoleSection, kPoleHeight), 0, 0.6f);
    AddJoint(pole, support, Vec3F(x, y, z), 0.8f);

    CastleFlagDef flag;
    flag.pole = pole;
    flag.top = Vec3F(x, y, z + kPoleHeight - 0.15f);
    flag.width = 3.0f + 0.8f*Unit();
    flag.height = 1.9f + 0.3f*Unit();
    flag.style = Range(0, 2);
    mOut->flags.Add(flag);
}
