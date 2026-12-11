#include "o2/stdafx.h"
#include "CastleArchitect.h"

#include "Castle/CastleArchitectDetail.h"
#include "o2/Utils/Math/Math.h"

#include <cmath>

using namespace CastleArchitectDetail;

namespace
{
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

    // Eaves and crowns need two units between the towers: a keep too wide for the gap goes behind them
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
