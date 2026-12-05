#include "o2/stdafx.h"
#include "CastleArchitect.h"

#include "o2/Utils/Math/Math.h"

namespace
{
    const float kTimber = 0.36f; // Section of posts and beams, units
    const float kPlate = 0.3f;   // Thickness of floors and caps, units
    const float kGap = 0.04f;    // Clearance between the frame and the masonry, units
    const float kMortar = 0.02f; // Horizontal gap between bricks, units

    const float kPoleHeight = 5.2f;   // Flag pole, units
    const float kPoleSection = 0.2f;
    const float kRoofHole = 0.25f;    // Half of the square hole a roof leaves for its king post, units
    const float kRoofInner = 0.47f;   // Radius of that hole in a round roof

    // What a brick is in the look of its wall
    const int kPlinth = 1;
    const int kCornice = 2;
    const int kQuoin = 4;
    const int kJamb = 8;

    typedef CastlePieceDef::Kind Kind;
    typedef CastlePieceDef::Shape Shape;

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

    Vec3F Along(bool alongX, float along, float across, float z)
    {
        return alongX ? Vec3F(along, across, z) : Vec3F(across, along, z);
    }

    // Merlons stand on even distances from the nearest end, which keeps any row symmetric
    bool IsMerlon(int index, int count)
    {
        return Math::Min(index, count - 1 - index) % 2 == 0;
    }
}

CastleBlueprint CastleArchitect::Build(int seed, int level, const Settings& settings)
{
    mSettings = settings;
    mLevel = Math::Max(1, level);

    CastleBlueprint result;

    // Heights shrink attempt by attempt until the masonry fits the budget; the layout stays the same
    // because the layout random calls do not depend on the heights
    for (int attempt = 0; attempt < 7; attempt++)
    {
        result = CastleBlueprint();
        mOut = &result;
        mTowers.Clear();
        mWalls.Clear();
        mJointMemory.clear();
        mNextFaceKey = 0;

        mRandomState = (UInt)seed*2654435761u + 0x9E3779B9u;
        if (mRandomState == 0)
            mRandomState = 1;

        for (int i = 0; i < 8; i++)
            Next();

        float growth = 1.0f + 0.05f*(float)Math::Min(mLevel - 1, 8);
        mHeightScale = growth*(1.0f - 0.11f*(float)attempt);
        mWidth = Math::Min(settings.baseWidth + (mLevel - 1)/2, settings.maxWidth);

        int archetype = Range(0, archetypesCount - 1);
        if (settings.archetype >= 0)
            archetype = settings.archetype%archetypesCount;

        result.theme = Range(0, Math::Max(1, settings.themes) - 1);

        switch (archetype)
        {
            case 0: LayoutFortress(); result.archetype = "Fortress"; break;
            case 1: LayoutCitadel(); result.archetype = "Citadel"; break;
            case 2: LayoutSpires(); result.archetype = "Spires"; break;
            case 3: LayoutRow(); result.archetype = "Row"; break;
            default: LayoutZiggurat(); result.archetype = "Ziggurat"; break;
        }

        for (auto& wall : mWalls)
            EmitWall(wall);

        for (auto& tower : mTowers)
            EmitTower(tower);

        // After all the masonry: the frames of the walls keep clear of what stands next to them
        for (auto& wall : mWalls)
            EmitWallFrame(wall);

        if (result.bricks <= settings.brickBudget)
            break;
    }

    EmitTies();
    Finish();
    mOut = nullptr;

    return result;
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

// Two corner towers, a gate wall with a walkway between them and a keep behind
void CastleArchitect::LayoutFortress()
{
    int width = mWidth;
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

void CastleArchitect::EmitTower(const TowerPlan& tower)
{
    int tiersCount = 0;
    for (int i = 0; i < tower.tiers.Count(); i++)
    {
        if (tower.sx - 2*i < 4 || tower.sy - 2*i < 4)
            break;

        tiersCount++;
    }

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

        if (door && !openings.IsEmpty() && openings[0].face == 0 && openings[0].k0 == 0)
        {
            const Opening& opening = openings[0];
            float doorWidth = (float)(opening.a1 - opening.a0);
            float doorHeight = (float)opening.k1 - 0.06f;
            int leaf = AddPiece(Kind::Door, Vec3F((float)opening.a0 + doorWidth*0.5f, (float)y0 + 0.5f, doorHeight*0.5f),
                                Vec3F(doorWidth - 0.06f, 0.3f, doorHeight), 0);
            AddJoint(leaf, -1, Vec3F((float)opening.a0 + doorWidth*0.5f, (float)y0 + 0.5f, 0.0f), 0.5f);
        }

        int plate = EmitFrame(x0, y0, sx, sy, z, courses, tower.storey, support);
        z += (float)courses;

        if (i + 1 < tiersCount)
        {
            // The cap lies on the walls of this tier and carries the narrower tier above
            int cap = AddPiece(Kind::Wood, Vec3F(cx, cy, z + kPlate*0.5f),
                               Vec3F((float)sx - kMortar, (float)sy - kMortar, kPlate), 1, 3.0f);
            AddJoint(cap, plate, Vec3F(cx, cy, z), 1.5f);
            support = cap;
            z += kPlate;
        }
        else
            EmitTop(tower, x0, y0, sx, sy, z, plate, tower.tight && tiersCount == 1);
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

void CastleArchitect::EmitWall(WallPlan& wall)
{
    bool alongX = wall.alongX;
    int length = wall.a1 - wall.a0;
    if (length <= 0)
        return;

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
        {
            float leafWidth = (float)wall.gateWidth*0.5f;
            float leafHeight = (float)wall.gateHeight - 0.06f;
            for (int i = 0; i < 2; i++)
            {
                float along = (float)gate.a0 + leafWidth*((float)i + 0.5f);
                int leaf = AddPiece(Kind::Door, Along(alongX, along, (float)wall.c + 0.5f, leafHeight*0.5f),
                                    Along(alongX, leafWidth - 0.04f, 0.3f, leafHeight), 0);
                AddJoint(leaf, -1, Along(alongX, along, (float)wall.c + 0.5f, 0.0f), 0.5f);
            }
        }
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

        int beam = AddPiece(Kind::Wood, Along(alongX, middle, postsAcross, top - kTimber*0.5f),
                            Along(alongX, (float)length - 0.1f, kTimber, kTimber), 0, 1.5f);

        int postsCount = Math::Max(2, (length + 2)/3);
        for (int i = 0; i < postsCount; i++)
        {
            float along = (float)wall.a0 + 0.5f + (float)i*((float)length - 1.0f)/(float)(postsCount - 1);
            int post = AddPiece(Kind::Wood, Along(alongX, along, postsAcross, postHeight*0.5f),
                                Along(alongX, kTimber, kTimber, postHeight), 0);
            AddJoint(post, -1, Along(alongX, along, postsAcross, 0.0f), 1.5f);
            AddJoint(post, beam, Along(alongX, along, postsAcross, postHeight), 1.0f);
        }

        wall.deck = AddPiece(Kind::Wood, Along(alongX, middle, deckAcross, top + kPlate*0.5f),
                             Along(alongX, (float)length - kMortar, 3.0f - kMortar, kPlate), 1, 2.5f);
        AddJoint(wall.deck, beam, Along(alongX, middle, postsAcross, top), 1.0f);

        top += kPlate;
    }

    EmitMerlonRow(alongX, wall.a0, wall.a1, wall.c, top, face);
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
    int rail = -1;
    for (float trim = 0.1f; trim < 2.5f && rail < 0; trim += 1.1f)
    {
        Vec3F railSize = Along(alongX, (float)length - trim, kTimber, kTimber);
        if (!Overlaps(railCenter, railSize))
            rail = AddPiece(Kind::Wood, railCenter, railSize, 0, 1.5f);
    }

    if (rail >= 0 && wall.deck >= 0)
        AddJoint(wall.deck, rail, Along(alongX, middle, across, top), 1.0f);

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

        int post = AddPiece(Kind::Wood, center, size, 0);
        AddJoint(post, -1, Along(alongX, along, across, 0.0f), 1.5f);

        if (rail >= 0)
            AddJoint(post, rail, Along(alongX, along, across, postHeight), 1.0f);
    }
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
                AddPiece(Kind::Wood, Along(alongX, (float)(from + to)*0.5f, (float)c + 0.5f, z + 0.5f),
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

// Four posts standing on the support, two beams on the posts and a floor plate on the beams
int CastleArchitect::EmitStorey(float ix0, float iy0, float ix1, float iy1, float z, float height, int support)
{
    float postHeight = height - kTimber - kPlate;
    float postsX[2] = { ix0 + kTimber*0.5f, ix1 - kTimber*0.5f };
    float postsY[2] = { iy0 + kTimber*0.5f, iy1 - kTimber*0.5f };
    float cx = (ix0 + ix1)*0.5f;
    float cy = (iy0 + iy1)*0.5f;

    int plate = AddPiece(Kind::Wood, Vec3F(cx, cy, z + height - kPlate*0.5f),
                         Vec3F(ix1 - ix0, iy1 - iy0, kPlate), 1, 2.5f);

    for (int j = 0; j < 2; j++)
    {
        int beam = AddPiece(Kind::Wood, Vec3F(cx, postsY[j], z + postHeight + kTimber*0.5f),
                            Vec3F(ix1 - ix0, kTimber, kTimber), 0, 1.5f);
        AddJoint(plate, beam, Vec3F(cx, postsY[j], z + height - kPlate), 1.0f);

        for (int i = 0; i < 2; i++)
        {
            int post = AddPiece(Kind::Wood, Vec3F(postsX[i], postsY[j], z + postHeight*0.5f),
                                Vec3F(kTimber, kTimber, postHeight), 0);
            AddJoint(post, support, Vec3F(postsX[i], postsY[j], z), 1.5f);
            AddJoint(post, beam, Vec3F(postsX[i], postsY[j], z + postHeight), 1.0f);
        }
    }

    return plate;
}

void CastleArchitect::EmitTop(const TowerPlan& tower, int x0, int y0, int sx, int sy, float z, int plate, bool tight)
{
    float cx = (float)x0 + (float)sx*0.5f;
    float cy = (float)y0 + (float)sy*0.5f;

    if (tower.top == Top::Battlements || (tower.top == Top::Overhang && tight))
    {
        EmitMerlons(x0, y0, sx, sy, z);

        if (tower.flag)
            EmitFlag(cx, cy, z, plate);
    }
    else if (tower.top == Top::Overhang)
    {
        // A wider crown stands on the rim of a cap that overhangs the walls
        int cap = AddPiece(Kind::Wood, Vec3F(cx, cy, z + kPlate*0.5f),
                           Vec3F((float)sx + 2.0f - kMortar, (float)sy + 2.0f - kMortar, kPlate), 1, 3.0f);
        AddJoint(cap, plate, Vec3F(cx, cy, z), 1.5f);

        float top = z + kPlate;
        EmitTube(x0 - 1, y0 - 1, sx + 2, sy + 2, top, 2, Vector<Opening>(), false, true);
        EmitMerlons(x0 - 1, y0 - 1, sx + 2, sy + 2, top + 2.0f);

        if (tower.flag)
            EmitFlag(cx, cy, top, cap);
    }
    else
    {
        float eaves = tight ? -0.1f : 1.2f;
        EmitRoof(tower.top == Top::Cone, cx, cy, ((float)sx + eaves)*0.5f, ((float)sy + eaves)*0.5f, z, plate, tower.flag);
    }
}

// A roof is built to fall apart: rings of slabs, four to a ring, lie on each other around a king post
// they are tied to, and a solid tip sits on the post
void CastleArchitect::EmitRoof(bool cone, float cx, float cy, float halfX, float halfY, float z, int plate, bool flag)
{
    const float gap = 0.02f;

    float height = Math::Max(halfX, halfY)*2.0f*(0.82f + 0.36f*Unit());
    int layers = height > 6.4f ? 4 : 3;
    float layerHeight = height/(float)layers;
    float tipBase = layerHeight*(float)(layers - 1);

    int post = AddPiece(Kind::Wood, Vec3F(cx, cy, z + tipBase*0.5f), Vec3F(kTimber, kTimber, tipBase - gap), 0, 1.2f);
    AddJoint(post, plate, Vec3F(cx, cy, z), 1.5f);

    for (int layer = 0; layer + 1 < layers; layer++)
    {
        float low = 1.0f - (float)layer/(float)layers;
        float high = 1.0f - (float)(layer + 1)/(float)layers;
        float base = z + layerHeight*(float)layer;
        float slabHeight = layerHeight - gap;

        for (int quarter = 0; quarter < 4; quarter++)
        {
            Vector<Vec3F> bottom, top;
            Vec3F hold;

            if (cone)
            {
                // The seams of a ring fall on the middles of the slabs under it
                const int arc = 3;
                float turn = Math::PI()*0.5f;
                float from = turn*((float)quarter + (layer%2 == 0 ? 0.0f : 0.5f)) + 0.012f;
                float to = from + turn - 0.024f;

                for (int i = 0; i <= arc; i++)
                {
                    float angle = from + (to - from)*(float)i/(float)arc;
                    Vec3F dir(Math::Cos(angle), Math::Sin(angle), 0.0f);
                    bottom.Add(Vec3F(dir.x*halfX*low, dir.y*halfY*low, 0.0f));
                    top.Add(Vec3F(dir.x*halfX*high, dir.y*halfY*high, slabHeight));
                }

                Vec3F innerTo(Math::Cos(to)*kRoofInner, Math::Sin(to)*kRoofInner, 0.0f);
                Vec3F innerFrom(Math::Cos(from)*kRoofInner, Math::Sin(from)*kRoofInner, 0.0f);
                bottom.Add(innerTo);
                bottom.Add(innerFrom);
                top.Add(innerTo + Vec3F(0.0f, 0.0f, slabHeight));
                top.Add(innerFrom + Vec3F(0.0f, 0.0f, slabHeight));

                float middle = (from + to)*0.5f;
                hold = Vec3F(Math::Cos(middle), Math::Sin(middle), 0.0f)*kRoofInner;
            }
            else
            {
                // A slab is the part of the ring under one slope, cut along the hips
                const float signsX[4] = { 1.0f, 1.0f, -1.0f, -1.0f };
                const float signsY[4] = { -1.0f, 1.0f, 1.0f, -1.0f };
                int next = (quarter + 1)%4;
                float inset = gap*0.5f;

                Vec3F holeA(signsX[quarter]*kRoofHole, signsY[quarter]*kRoofHole, 0.0f);
                Vec3F holeB(signsX[next]*kRoofHole, signsY[next]*kRoofHole, 0.0f);
                Vec3F lift(0.0f, 0.0f, slabHeight);

                bottom.Add(holeA);
                bottom.Add(Vec3F(signsX[quarter]*(halfX*low - inset), signsY[quarter]*(halfY*low - inset), 0.0f));
                bottom.Add(Vec3F(signsX[next]*(halfX*low - inset), signsY[next]*(halfY*low - inset), 0.0f));
                bottom.Add(holeB);

                top.Add(holeA + lift);
                top.Add(Vec3F(signsX[quarter]*(halfX*high - inset), signsY[quarter]*(halfY*high - inset), slabHeight));
                top.Add(Vec3F(signsX[next]*(halfX*high - inset), signsY[next]*(halfY*high - inset), slabHeight));
                top.Add(holeB + lift);

                hold = (holeA + holeB)*0.5f;
            }

            Vector<Vec3F> points = bottom;
            points.Add(top);

            int slab = AddPrism(Kind::Roof, Vec3F(cx, cy, base), points, layer%2, 1.0f);
            AddJoint(slab, post, Vec3F(cx + hold.x, cy + hold.y, base + slabHeight*0.5f), 0.6f, true);
        }
    }

    float tipLow = 1.0f/(float)layers;
    Vector<Vec3F> bottom, top;
    int corners = cone ? 8 : 4;
    for (int i = 0; i < corners; i++)
    {
        float angle = Math::PI()*2.0f*((float)i + 0.5f)/(float)corners;
        float reach = cone ? 1.0f : 1.41421356f;
        bottom.Add(Vec3F(Math::Cos(angle)*halfX*tipLow*reach, Math::Sin(angle)*halfY*tipLow*reach, 0.0f));
        top.Add(Vec3F(0.0f, 0.0f, layerHeight));
    }

    Vector<Vec3F> points = bottom;
    points.Add(top);

    int tip = AddPrism(Kind::Roof, Vec3F(cx, cy, z + tipBase), points, (layers - 1)%2, 1.2f);
    AddJoint(tip, post, Vec3F(cx, cy, z + tipBase), 1.0f);

    if (flag)
        EmitFlag(cx, cy, z + height - 0.35f, tip);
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
    int pole = AddPiece(Kind::Pole, Vec3F(x, y, z + kPoleHeight*0.5f), Vec3F(kPoleSection, kPoleSection, kPoleHeight), 0, 0.6f);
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
void CastleArchitect::EmitTies()
{
    if (mSettings.tieSpacing <= 0.0f)
        return;

    const float reach = kGap + 0.05f;
    auto& pieces = mOut->pieces;
    int count = pieces.Count();

    Vector<int> tied;
    for (int i = 0; i < count; i++)
        tied.Add(0);

    for (int w = 0; w < count; w++)
    {
        if (pieces[w].kind != Kind::Wood || pieces[w].shape != Shape::Box)
            continue;

        Vec3F woodMin = pieces[w].position - pieces[w].size*0.5f - Vec3F(reach, reach, reach);
        Vec3F woodMax = pieces[w].position + pieces[w].size*0.5f + Vec3F(reach, reach, reach);
        float spacing = pieces[w].tint == 2 ? mSettings.tieSpacing*0.5f : mSettings.tieSpacing;

        Vector<Vec3F> anchors;
        for (int b = 0; b < count; b++)
        {
            if (pieces[b].kind != Kind::Brick || tied[b])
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
                if ((other - anchor).Length() < spacing)
                {
                    crowded = true;
                    break;
                }
            }

            if (crowded)
                continue;

            anchors.Add(anchor);
            tied[b] = 1;
            AddJoint(b, w, anchor, 1.0f, true);
            mOut->ties++;
        }
    }
}

int CastleArchitect::AddPiece(Kind kind, const Vec3F& center, const Vec3F& size, int tint, float strength)
{
    CastlePieceDef piece;
    piece.kind = kind;
    piece.position = center;
    piece.size = size;
    piece.tint = tint;
    piece.strength = strength;

    mOut->pieces.Add(piece);
    return mOut->pieces.Count() - 1;
}

int CastleArchitect::AddPrism(Kind kind, const Vec3F& origin, const Vector<Vec3F>& points, int tint, float strength)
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

    CastlePieceDef piece;
    piece.kind = kind;
    piece.shape = Shape::Prism;
    piece.position = origin;
    piece.size = max - min;
    piece.points = points;
    piece.tint = tint;
    piece.strength = strength;

    mOut->pieces.Add(piece);
    return mOut->pieces.Count() - 1;
}

int CastleArchitect::AddBrick(bool alongX, float from, float to, float c, float z, int face, int look)
{
    float length = to - from;
    mOut->bricks++;

    int brick = AddPiece(Kind::Brick, Along(alongX, (from + to)*0.5f, c + 0.5f, z + 0.5f),
                         Along(alongX, length - kMortar, 1.0f - kMortar, 1.0f), Range(0, 3), 0.7f + 0.15f*length);

    // Rough masonry: every brick stands out of the wall by its own bit, some by a lot; the base, the
    // top band, the corners and the frames of the openings stand out together and are lighter or darker
    float relief = 0.02f + 0.07f*Unit();
    if (Chance(0.14f))
        relief = 0.11f + 0.05f*Unit();

    CastlePieceDef& def = mOut->pieces[brick];
    if (look & kPlinth)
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

    def.outward = FaceNormal(face);
    def.relief = relief*mSettings.relief;

    return brick;
}

void CastleArchitect::AddJoint(int pieceA, int pieceB, const Vec3F& anchor, float strength, bool tie)
{
    CastleJointDef joint;
    joint.pieceA = pieceA;
    joint.pieceB = pieceB;
    joint.anchor = anchor;
    joint.strength = strength;
    joint.tie = tie;

    mOut->joints.Add(joint);
}

bool CastleArchitect::Overlaps(const Vec3F& center, const Vec3F& size) const
{
    const float slack = 0.01f;
    Vec3F min = center - size*0.5f + Vec3F(slack, slack, slack);
    Vec3F max = center + size*0.5f - Vec3F(slack, slack, slack);

    for (auto& piece : mOut->pieces)
    {
        Vec3F pieceMin = piece.position - piece.size*0.5f;
        Vec3F pieceMax = piece.position + piece.size*0.5f;
        if (piece.shape == Shape::Prism)
        {
            pieceMin = piece.position - Vec3F(piece.size.x*0.5f, piece.size.y*0.5f, 0.0f);
            pieceMax = piece.position + Vec3F(piece.size.x*0.5f, piece.size.y*0.5f, piece.size.z);
        }

        if (BoxesOverlap(min, max, pieceMin, pieceMax))
            return true;
    }

    return false;
}

// Centers the castle on the origin and converts units to world size
void CastleArchitect::Finish()
{
    if (mOut->pieces.IsEmpty())
        return;

    Vec3F min(1e9f, 1e9f, 1e9f);
    Vec3F max(-1e9f, -1e9f, -1e9f);
    for (auto& piece : mOut->pieces)
    {
        Vec3F low = piece.position - piece.size*0.5f;
        Vec3F high = piece.position + piece.size*0.5f;
        if (piece.shape == Shape::Prism)
        {
            low = piece.position - Vec3F(piece.size.x*0.5f, piece.size.y*0.5f, 0.0f);
            high = piece.position + Vec3F(piece.size.x*0.5f, piece.size.y*0.5f, piece.size.z);
        }

        for (int axis = 0; axis < 3; axis++)
        {
            min.Get(axis) = Math::Min(min.Get(axis), low.Get(axis));
            max.Get(axis) = Math::Max(max.Get(axis), high.Get(axis));
        }
    }

    float unit = mSettings.unit;
    Vec3F offset(-(min.x + max.x)*0.5f, -(min.y + max.y)*0.5f, 0.0f);

    for (auto& piece : mOut->pieces)
    {
        piece.position = (piece.position + offset)*unit;
        piece.size = piece.size*unit;
        piece.relief *= unit;

        for (auto& point : piece.points)
            point = point*unit;
    }

    for (auto& joint : mOut->joints)
        joint.anchor = (joint.anchor + offset)*unit;

    for (auto& flag : mOut->flags)
    {
        flag.top = (flag.top + offset)*unit;
        flag.width *= unit;
        flag.height *= unit;
    }

    mOut->boundsMin = (min + offset)*unit;
    mOut->boundsMax = (max + offset)*unit;
}
// --- META ---

ENUM_META(CastleArchitect::Top, CastleArchitect__Top)
{
    ENUM_ENTRY(Battlements);
    ENUM_ENTRY(Cone);
    ENUM_ENTRY(Overhang);
    ENUM_ENTRY(Pyramid);
}
END_ENUM_META;
// --- END META ---
