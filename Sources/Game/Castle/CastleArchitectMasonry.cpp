#include "o2/stdafx.h"
#include "CastleArchitect.h"

#include "Castle/CastleArchitectDetail.h"
#include "o2/Utils/Math/Math.h"

#include <algorithm>

using namespace CastleArchitectDetail;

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
            int leaf = AddPiece(Kind::Door, material,
                                Vec3F((float)opening.a0 + doorWidth*0.5f, (float)y0 + 0.5f, doorHeight*0.5f),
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
        int leaf = AddPiece(Kind::Door, M::Planks,
                            Vec3F((float)opening.a0 + doorWidth*0.5f, (float)house.y0 + 0.5f, doorHeight*0.5f),
                            Vec3F(doorWidth - 0.06f, 0.3f, doorHeight), 0);
        AddJoint(leaf, -1, Vec3F((float)opening.a0 + doorWidth*0.5f, (float)house.y0 + 0.5f, 0.0f), 0.5f);
    }

    int plate = EmitFrame(house.x0, house.y0, house.sx, house.sy, 0.0f, courses, house.storey, -1);
    float top = (float)courses;

    if (house.top == Top::Gable)
        EmitGableRoof((float)house.x0, (float)house.y0, (float)(house.x0 + house.sx), (float)(house.y0 + house.sy), top,
                      plate, house.flag);
    else
        EmitRoof(false, (float)house.x0 + (float)house.sx*0.5f, (float)house.y0 + (float)house.sy*0.5f,
                 ((float)house.sx + 1.2f)*0.5f, ((float)house.sy + 1.2f)*0.5f, top, plate, house.flag, false);
}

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
        float c = face == 0 ? y0 + depth*0.5f :
            (face == 1 ? y1 - depth*0.5f : (face == 2 ? x0 + depth*0.5f : x1 - depth*0.5f));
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
                            AddJoint(piece, BeamPiece(posts[p], postPoint),
                                     Along(alongX, Math::Abs(along - from) < 0.5f ? from : to, c, z),
                                     0.9f, JointKind::Tie);
                    }
                }
            }
        }

        // A pane in the window, a leaf in the door
        if (face >= 2 && a1 - a0 > 3.0f)
        {
            int glass = AddPiece(Kind::Glass, M::Glass,
                                 Along(false, middle, c, ((float)windowFrom + (float)windowTo)*board*0.5f),
                                 Along(false, 1.36f, 0.1f, (float)(windowTo - windowFrom)*board - 0.06f), 0);
            TieToNeighbours(glass, 2, 0.6f);
        }
    }

    int door = AddPiece(Kind::Door, M::Planks, Vec3F((doorFrom + doorTo)*0.5f, y0 + 0.3f, (float)doorRows*board*0.5f),
                        Vec3F(1.44f, 0.25f, (float)doorRows*board - 0.06f), 0);
    AddJoint(door, -1, Vec3F((doorFrom + doorTo)*0.5f, y0 + 0.3f, 0.0f), 0.5f);

    // Beams on the posts and a floor of boards on the beams
    float top = height;
    Beam front = AddBeam(M::Timber, Vec3F(x0 + post, y0 + post*0.5f, top + kTimber*0.5f),
                         Vec3F(x1 - post, y0 + post*0.5f, top + kTimber*0.5f), kTimber, kTimber, 1.2f, true);
    Beam back = AddBeam(M::Timber, Vec3F(x0 + post, y1 - post*0.5f, top + kTimber*0.5f),
                        Vec3F(x1 - post, y1 - post*0.5f, top + kTimber*0.5f), kTimber, kTimber, 1.2f, true);

    AddJoint(BeamPiece(front, Vec3F(x0, y0, top)), BeamPiece(posts[0], Vec3F(px[0], py[0], top)),
             Vec3F(px[0], py[0], top), 1.2f);
    AddJoint(BeamPiece(front, Vec3F(x1, y0, top)), BeamPiece(posts[1], Vec3F(px[1], py[1], top)),
             Vec3F(px[1], py[1], top), 1.2f);
    AddJoint(BeamPiece(back, Vec3F(x1, y1, top)), BeamPiece(posts[2], Vec3F(px[2], py[2], top)),
             Vec3F(px[2], py[2], top), 1.2f);
    AddJoint(BeamPiece(back, Vec3F(x0, y1, top)), BeamPiece(posts[3], Vec3F(px[3], py[3], top)),
             Vec3F(px[3], py[3], top), 1.2f);

    top += kTimber;
    int plate = AddPiece(Kind::Wood, M::Planks, Vec3F((x0 + x1)*0.5f, (y0 + y1)*0.5f, top + kPlate*0.5f),
                         Vec3F(x1 - x0 - kMortar, y1 - y0 - kMortar, kPlate), 1, 2.0f);
    AddJoint(plate, BeamPiece(front, Vec3F((x0 + x1)*0.5f, y0, top)), Vec3F((x0 + x1)*0.5f, y0 + post*0.5f, top), 1.0f);
    AddJoint(plate, BeamPiece(back, Vec3F((x0 + x1)*0.5f, y1, top)), Vec3F((x0 + x1)*0.5f, y1 - post*0.5f, top), 1.0f);
    top += kPlate;

    if (house.top == Top::Gable)
        EmitGableRoof(x0, y0, x1, y1, top, plate, house.flag);
    else
        EmitRoof(house.top == Top::Cone, (x0 + x1)*0.5f, (y0 + y1)*0.5f, (x1 - x0 + 1.2f)*0.5f, (y1 - y0 + 1.2f)*0.5f,
                 top, plate, house.flag, false);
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

void CastleArchitect::EmitGlass(const Vector<Opening>& openings, int x0, int y0, int sx, int sy, float z0)
{
    for (auto& opening : openings)
    {
        if (opening.k0 == 0 || !Chance(mPlan.glass))
            continue;

        bool alongX = opening.face < 2;
        float c = opening.face == 0 ? (float)y0 + 0.5f :
            (opening.face == 1 ? (float)(y0 + sy) - 0.5f :
             (opening.face == 2 ? (float)x0 + 0.5f : (float)(x0 + sx) - 0.5f));
        float length = (float)(opening.a1 - opening.a0) - 0.08f;
        float height = (float)(opening.k1 - opening.k0) - 0.04f;
        float along = (float)(opening.a0 + opening.a1)*0.5f;

        int pane = AddPiece(Kind::Glass, M::Glass,
                            Along(alongX, along, c, z0 + (float)opening.k0 + 0.02f + height*0.5f),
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
                            Along(alongX, (float)wall.a1 - 0.05f, postsAcross, top - kTimber*0.5f), kTimber, kTimber,
                            1.5f, true);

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
            Beam column = AddBeam(M::Iron, Along(alongX, along, across + 0.12f, 0.0f),
                                  Along(alongX, along, across + 0.12f, barHeight),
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
                           Along(alongX, (float)wall.a1 - trim*0.5f, across, top - kTimber*0.5f), kTimber, kTimber,
                           1.5f, true);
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

        Beam post = AddBeam(M::Timber, Along(alongX, along, across, 0.0f), Along(alongX, along, across, postHeight),
                            kTimber, kTimber, 1.0f, true);
        AddJoint(post.a, -1, Along(alongX, along, across, 0.0f), 1.5f);

        if (rail.a >= 0)
        {
            Vec3F head = Along(alongX, along, across, postHeight);
            AddJoint(BeamPiece(post, head), BeamPiece(rail, head), head, 1.0f);
        }
    }
}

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

        int piece = AddPiece(sheets ? Kind::Metal : Kind::Wood, sheets ? M::Steel : M::Timber,
                             Vec3F(x, 0.0f, postHeight*0.5f),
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
            int rail = AddPiece(sheets ? Kind::Metal : Kind::Wood, sheets ? M::Steel : M::Timber,
                                Vec3F((from + to)*0.5f, railY, railZ[r]),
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
                AddJoint(MemberPiece(sheet, Vec3F(x, y, railZ[r])), rails[span][r],
                         Vec3F(x, boardY + 0.05f, railZ[r]), 1.0f, JointKind::Tie);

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
        int leaf = AddPiece(sheets ? Kind::Metal : Kind::Door, sheets ? M::Sheet : M::Planks,
                            Vec3F((from + to)*0.5f, 0.0f, lift + leafHeight*0.5f),
                            Vec3F(to - from, sheets ? 0.16f : 0.3f, leafHeight), sheets ? 1 : 0, 1.2f);
        float hinge = i == 0 ? gate0 : gate1;
        for (int k = 0; k < 2; k++)
            AddJoint(leaf, gatePosts[i], Vec3F(hinge, 0.0f, lift + leafHeight*(k == 0 ? 0.25f : 0.75f)),
                     sheets ? 1.4f : 0.7f);
    }
}

void CastleArchitect::EmitTube(int x0, int y0, int sx, int sy, float z0, int courses, const Vector<Opening>& openings,
                               bool plinth, bool cornice)
{
    int faceKey = mNextFaceKey;
    mNextFaceKey += 4;

    // Courses alternate which pair of faces runs the full length, so the corners interlock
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
            EmitSegment(alongX, position, Math::Min(cuts[i].x, a1), c, z, prevJoints, joints, face, base, startLook,
                        cutLook);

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
        Beam beam = AddBeam(M::Timber, Vec3F(ix0, postsY[j], beamZ), Vec3F(ix1, postsY[j], beamZ), kTimber, kTimber,
                            1.5f, true);
        Vec3F rest(cx, postsY[j], z + height - kPlate);
        AddJoint(plate, BeamPiece(beam, rest), rest, 1.0f);

        for (int i = 0; i < 2; i++)
        {
            Beam post = AddBeam(M::Timber, Vec3F(postsX[i], postsY[j], z), Vec3F(postsX[i], postsY[j], z + postHeight),
                                kTimber, kTimber, 1.0f, true);
            AddJoint(post.a, support, Vec3F(postsX[i], postsY[j], z), 1.5f);

            Vec3F head(postsX[i], postsY[j], z + postHeight);
            AddJoint(BeamPiece(post, head), BeamPiece(beam, head), head, 1.0f);
        }
    }

    return plate;
}
