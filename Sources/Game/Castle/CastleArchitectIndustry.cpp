#include "o2/stdafx.h"
#include "CastleArchitect.h"

#include "Castle/CastleArchitectDetail.h"
#include "o2/Utils/Math/Math.h"

#include <cmath>

using namespace CastleArchitectDetail;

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
        float c = opening.face == 0 ? 0.5f :
            (opening.face == 1 ? (float)sy - 0.5f : (opening.face == 2 ? 0.5f : (float)sx - 0.5f));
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
        legs[i] = AddMember(M::Steel, corners[i], corners[i] + Vec3F(0.0f, 0.0f, height), 0.5f, 0.5f, 1.4f, 1.7f,
                            tint, 1, Vec3F(1.0f, 0.0f, 0.0f));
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

            Member strut = AddMember(M::Steel, a + direction*0.27f + Vec3F(0.0f, 0.0f, z),
                                     b - direction*0.27f + Vec3F(0.0f, 0.0f, z), 0.3f, 0.36f, 1.0f, 1.8f,
                                     tint, 1, Vec3F(0.0f, 0.0f, 1.0f));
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
    int deck = AddPiece(Kind::Metal, M::Sheet, Vec3F(cx, cy, deckZ + 0.1f), Vec3F(side + 0.8f, side + 0.8f, 0.2f), 2,
                        1.5f);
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
            plate = AddMember(M::Steel, base, base + Vec3F(0.0f, 0.0f, tankHeight), plateWidth - 0.04f, 0.16f, 1.2f,
                              tankHeight*0.5f, tankTint, 0, outward);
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
            AddJoint(roof, part, mOut->pieces[part].position + Vec3F(0.0f, 0.0f, tankHeight*0.25f), 1.2f,
                     JointKind::Plastic);
    }

    // The deck corners outside the tank, high and hard to reach
    float corner = side*0.5f + 0.1f;
    mTops.Add(Vec3F(cx - corner*0.86f, cy - corner*0.86f, deckZ + 0.2f));
    mTops.Add(Vec3F(cx + corner*0.86f, cy - corner*0.86f, deckZ + 0.2f));
}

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
            Member column = AddMember(M::Steel, base, base + Vec3F(0.0f, 0.0f, wall), 0.5f, 0.5f, 1.0f, 1.6f, tint, 1,
                                      Vec3F(1.0f, 0.0f, 0.0f));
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
            Member eave = AddMember(M::Steel, Vec3F(xs[j] + 0.27f, rows[r], wall - 0.3f),
                                    Vec3F(xs[j + 1] - 0.27f, rows[r], wall - 0.3f), 0.3f, 0.4f, 1.0f, 2.0f,
                                    tint, 1, Vec3F(0.0f, 0.0f, 1.0f));
            JoinMembers(eave, columns[r][j], Vec3F(xs[j], rows[r], wall - 0.3f), 1.2f);
            JoinMembers(eave, columns[r][j + 1], Vec3F(xs[j + 1], rows[r], wall - 0.3f), 1.2f);
            eaves[r].Add(eave);
        }

        Member ridge = AddMember(M::Steel, Vec3F(xs[j] + 0.22f, ridgeY, ridgeZ + 0.1f),
                                 Vec3F(xs[j + 1] - 0.22f, ridgeY, ridgeZ + 0.1f), 0.3f, 0.35f, 1.0f, 2.0f,
                                 tint, 1, Vec3F(0.0f, 0.0f, 1.0f));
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
                AddJoint(sheet.parts.Last(),
                         MemberPiece(columns[part][s == 0 ? 0 : bays],
                                     Vec3F(xs[s == 0 ? 0 : bays], rows[part], wall - 0.6f)),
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
        caps[p] = AddPiece(Kind::Brick, M::Concrete, Vec3F(cx, (float)depth*0.5f, z + 0.2f),
                           Vec3F((float)pier, (float)depth, 0.4f), 1, 2.0f);
    }

    float deckZ = z + 0.4f;
    float start = (float)pier - 1.0f;
    float end = (float)(pier + span) + 1.0f;
    float rows[2] = { 0.3f, (float)depth - 0.3f };
    int panels = span/2;

    Member bottom[2], top[2];
    for (int r = 0; r < 2; r++)
    {
        bottom[r] = AddMember(M::Steel, Vec3F(start, rows[r], deckZ + 0.2f), Vec3F(end, rows[r], deckZ + 0.2f),
                              0.4f, 0.4f, 0.9f, 2.0f, tint, 1, Vec3F(0.0f, 0.0f, 1.0f));
        top[r] = AddMember(M::Steel, Vec3F((float)pier, rows[r], deckZ + truss),
                           Vec3F((float)(pier + span), rows[r], deckZ + truss),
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
            Member post = AddMember(M::Steel, Vec3F(x, rows[r], deckZ + 0.42f),
                                    Vec3F(x, rows[r], deckZ + truss - 0.22f), 0.3f, 0.3f, 1.0f, 1.3f,
                                    tint, 1, Vec3F(1.0f, 0.0f, 0.0f));
            JoinMembers(post, bottom[r], Vec3F(x, rows[r], deckZ + 0.4f), 1.2f);
            JoinMembers(post, top[r], Vec3F(x, rows[r], deckZ + truss - 0.2f), 1.2f);

            if (k == panels)
                continue;

            bool left = k < panels/2;
            float xa = left ? x + 0.2f : x + 1.8f;
            float xb = left ? x + 1.8f : x + 0.2f;
            Vec3F from(xa, rows[r] + (r == 0 ? -0.24f : 0.24f), deckZ + 0.5f);
            Vec3F to(xb, rows[r] + (r == 0 ? -0.24f : 0.24f), deckZ + truss - 0.3f);
            Member diagonal = AddMember(M::Steel, from, to, 0.16f, 0.22f, 0.8f, 1.8f, tint, 0,
                                        Vec3F(0.0f, r == 0 ? -1.0f : 1.0f, 0.0f));
            JoinMembers(diagonal, bottom[r], Vec3F(xa, rows[r], deckZ + 0.4f), 0.9f);
            JoinMembers(diagonal, top[r], Vec3F(xb, rows[r], deckZ + truss - 0.2f), 0.9f);
        }
    }

    // Cross beams under the deck and over the top, a plank between every two
    Vector<Member> beams;
    for (int k = 0; k <= panels; k++)
    {
        float x = (float)pier + 2.0f*(float)k + (k == 0 ? 0.35f : (k == panels ? -0.35f : 0.0f));
        Member beam = AddMember(M::Steel, Vec3F(x, rows[0] + 0.22f, deckZ + 0.2f),
                                Vec3F(x, rows[1] - 0.22f, deckZ + 0.2f), 0.3f, 0.36f, 1.0f, 1.8f,
                                2, 1, Vec3F(0.0f, 0.0f, 1.0f));
        for (int r = 0; r < 2; r++)
            JoinMembers(beam, bottom[r], Vec3F(x, rows[r], deckZ + 0.2f), 1.2f);

        beams.Add(beam);

        Member brace = AddMember(M::Steel, Vec3F(x, rows[0] + 0.22f, deckZ + truss),
                                 Vec3F(x, rows[1] - 0.22f, deckZ + truss), 0.24f, 0.3f, 0.8f, 2.0f,
                                 2, 0, Vec3F(0.0f, 0.0f, 1.0f));
        for (int r = 0; r < 2; r++)
            JoinMembers(brace, top[r], Vec3F(x, rows[r], deckZ + truss), 1.0f);
    }

    for (int k = 0; k < panels; k++)
    {
        float x0 = (float)pier + 2.0f*(float)k + 0.05f;
        float x1 = x0 + 1.9f;
        int plank = AddPiece(Kind::Wood, M::Planks, Vec3F((x0 + x1)*0.5f, (float)depth*0.5f, deckZ + 0.48f),
                             Vec3F(x1 - x0, (float)depth - 1.1f, 0.2f), 1, 1.4f);
        AddJoint(plank, MemberPiece(beams[k], Vec3F(x0, 2.0f, deckZ)),
                 Vec3F(x0 + 0.1f, (float)depth*0.5f, deckZ + 0.38f), 0.8f);
        AddJoint(plank, MemberPiece(beams[k + 1], Vec3F(x1, 2.0f, deckZ)),
                 Vec3F(x1 - 0.1f, (float)depth*0.5f, deckZ + 0.38f), 0.8f);
    }

    float middle = (float)pier + (float)span*0.5f;
    mTops.Add(Vec3F(middle - 2.0f, (float)depth*0.5f, deckZ + 0.58f));
    mTops.Add(Vec3F(middle + 2.0f, (float)depth*0.5f, deckZ + 0.58f));
}
