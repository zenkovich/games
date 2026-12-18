#include "o2/stdafx.h"
#include "Castle.h"

#include "Castle/CastleDetail.h"
#include "Castle/TerrainShape.h"
#include "Physics/PhysicsUtils.h"
#include "Render/SceneLighting.h"

#include <cmath>

using namespace CastleDetail;

float Castle::GetGroundHeight(float x, float y) const
{
    if (mHeights.IsEmpty() || mTerrainColumns < 2 || mTerrainRows < 2)
        return 0.0f;

    float gx = (x - mTerrainCorner.x)/terrainCell;
    float gy = (y - mTerrainCorner.y)/terrainCell;
    if (gx < 0.0f || gy < 0.0f || gx > (float)(mTerrainColumns - 1) || gy > (float)(mTerrainRows - 1))
        return 0.0f;

    int ix = Math::Min((int)gx, mTerrainColumns - 2);
    int iy = Math::Min((int)gy, mTerrainRows - 2);
    float fx = gx - (float)ix;
    float fy = gy - (float)iy;

    const float* row = mHeights.Data() + iy*mTerrainColumns;
    const float* next = row + mTerrainColumns;
    return Math::Lerp(Math::Lerp(row[ix], row[ix + 1], fx), Math::Lerp(next[ix], next[ix + 1], fx), fy);
}

bool Castle::GetTerrainRect(Vec2F& min, Vec2F& max) const
{
    if (mHeights.IsEmpty() || mTerrainColumns < 2 || mTerrainRows < 2)
        return false;

    min = mTerrainCorner;
    max = mTerrainCorner + Vec2F(terrainCell*(float)(mTerrainColumns - 1), terrainCell*(float)(mTerrainRows - 1));
    return true;
}

bool Castle::IsOnGroundWay(const Vec2F& at, float margin) const
{
    for (size_t w = 0; w < mGroundWays.size(); w++)
    {
        float reach = mGroundWayWidths[w]*0.5f + margin;
        for (auto& point : mGroundWays[w])
        {
            if ((point - at).SqrLength() < reach*reach)
                return true;
        }
    }

    return false;
}

void Castle::GetRoadGaps(std::vector<Vec3F>& banks) const
{
    banks.clear();
    if (mGroundWays.empty() || mGroundWays[0].size() < 8)
        return;

    const std::vector<Vec2F>& road = mGroundWays[0];
    std::vector<float> heights(road.size());
    for (size_t i = 0; i < road.size(); i++)
        heights[i] = GetGroundHeight(road[i].x, road[i].y);

    std::vector<std::pair<int, int>> gaps;
    FindRoadGaps(heights, gaps);
    for (auto& gap : gaps)
    {
        banks.push_back(Vec3F(road[(size_t)gap.first].x, road[(size_t)gap.first].y, heights[(size_t)gap.first]));
        banks.push_back(Vec3F(road[(size_t)gap.second].x, road[(size_t)gap.second].y, heights[(size_t)gap.second]));
    }
}

void Castle::FindRoadGaps(const std::vector<float>& heights, std::vector<std::pair<int, int>>& gaps) const
{
    gaps.clear();
    const std::vector<Vec2F>& road = mGroundWays[0];
    int count = (int)road.size();

    // Under the water or a man's height below the ground on both sides; a wide valley is no ditch
    const float wetTop = waterLevel + mOrigin.z + 15.0f;
    const float deep = 90.0f;
    const int reach = 12;
    std::vector<bool> low((size_t)count, false);
    for (int i = 0; i < count; i++)
    {
        float before = -FLT_MAX, after = -FLT_MAX;
        for (int k = 1; k <= reach; k++)
        {
            if (i - k >= 0)
                before = Math::Max(before, heights[(size_t)(i - k)]);

            if (i + k < count)
                after = Math::Max(after, heights[(size_t)(i + k)]);
        }

        float depth = Math::Min(before, after) - heights[(size_t)i];
        low[(size_t)i] = (mWater != 0 && heights[(size_t)i] < wetTop) || depth > deep;
    }

    for (int i = 0; i < count;)
    {
        if (!low[(size_t)i])
        {
            i++;
            continue;
        }

        int start = i;
        while (i < count && low[(size_t)i])
            i++;

        int end = i - 1;
        if (start == 0 || i >= count)
            continue;

        // The banks: up the slopes to their tops
        int from = start - 1, to = end + 1;
        for (int k = 0; k < 4 && from > 0 && heights[(size_t)(from - 1)] > heights[(size_t)from] + 2.0f; k++)
            from--;

        for (int k = 0; k < 4 && to + 1 < count && heights[(size_t)(to + 1)] > heights[(size_t)to] + 2.0f; k++)
            to++;

        float length = (road[(size_t)to] - road[(size_t)from]).Length();
        if (length < 120.0f || length > 1100.0f)
            continue;

        gaps.push_back({ from, to });
    }
}

int Castle::GetGroundWaysCount() const
{
    return (int)mGroundWays.size();
}

const std::vector<Vec2F>& Castle::GetGroundWay(int index) const
{
    static const std::vector<Vec2F> none;
    return index >= 0 && index < (int)mGroundWays.size() ? mGroundWays[(size_t)index] : none;
}

void Castle::MeasureLand()
{
    using Role = CastleArchitect::Role;
    mPlateaus.clear();
    mSiteX0 = mSiteY0 = mLineX0 = mLineY = 1e9f;
    mSiteX1 = mSiteY1 = mLineX1 = mLineBack = -1e9f;
    mSiteTop = 0.0f;
    for (int i = 0; i < mParts.Count(); i++)
    {
        const Stage& part = mParts[i];
        Role role = i < mBlueprint.parts.Count() ? (Role)mBlueprint.parts[i].role : Role::Free;
        mSiteX0 = Math::Min(mSiteX0, part.min.x);
        mSiteX1 = Math::Max(mSiteX1, part.max.x);
        mSiteY0 = Math::Min(mSiteY0, part.min.y);
        mSiteY1 = Math::Max(mSiteY1, part.max.y);
        mSiteTop = Math::Max(mSiteTop, part.base);
        if (role == Role::Outer || role == Role::Gate || role == Role::Flank)
        {
            mLineX0 = Math::Min(mLineX0, part.zoneMin.x);
            mLineX1 = Math::Max(mLineX1, part.zoneMax.x);
            mLineY = Math::Min(mLineY, part.min.y);
            mLineBack = Math::Max(mLineBack, part.max.y);
        }

        if (part.base < 1.0f)
            continue;

        // A terrace of a mountain spans the whole site across; elsewhere a raised ground spans its structures
        Plateau* plateau = nullptr;
        for (auto& p : mPlateaus)
        {
            if (Math::Abs(p.base - part.base) < 1.0f)
                plateau = &p;
        }

        if (!plateau)
        {
            mPlateaus.push_back(Plateau{ part.min.x, part.max.x, part.min.y, part.max.y, part.base });
            plateau = &mPlateaus.back();
        }

        plateau->line = plateau->line || role == Role::Outer || role == Role::Gate || role == Role::Flank;
        plateau->x0 = Math::Min(plateau->x0, part.min.x);
        plateau->x1 = Math::Max(plateau->x1, part.max.x);
        plateau->y0 = Math::Min(plateau->y0, part.min.y);
        plateau->y1 = Math::Max(plateau->y1, part.max.y);
    }

    if (mLineX0 > mLineX1)
    {
        mLineX0 = mSiteX0;
        mLineX1 = mSiteX1;
        mLineY = mSiteY0;
        mLineBack = mSiteY0;
    }

    // The yard round a raised ground is raised with it; its edge keeps near the structures before the battery
    const float yard = 150.0f;
    for (auto& p : mPlateaus)
    {
        p.x0 -= yard;
        p.x1 += yard;
        p.y0 -= yard;
        p.y1 += yard;
        if (mTerrain == 9)
        {
            p.x0 = Math::Min(p.x0, mSiteX0 - yard);
            p.x1 = Math::Max(p.x1, mSiteX1 + yard);
        }
    }
}

float Castle::LandPlateaus(float x, float y) const
{
    float height = 0.0f;
    for (auto& p : mPlateaus)
    {
        float b = p.base;
        float side = 0.0f, front = 0.0f, back = 0.0f;
        switch (mTerrain)
        {
            case 6: side = back = Math::Max(700.0f, b*2.6f); front = Math::Max(1900.0f, b*5.0f); break;
            case 7: side = Math::Max(200.0f, b*0.5f); front = Math::Max(1700.0f, b*4.2f);
                    back = Math::Max(600.0f, b*2.0f); break;
            case 8: side = front = back = Math::Max(150.0f, b*0.35f); break;
            case 9: side = 600.0f; front = Math::Max(420.0f, b*0.9f); back = 420.0f; break;
            case 11: side = back = Math::Max(700.0f, b*2.5f); front = Math::Max(250.0f, b*0.7f); break;
            default: side = front = back = Math::Max(500.0f, b*1.6f); break;
        }

        // A rounded top whose edge bends and wanders out in lobes, slopes steep and gentle by turns: a hill, not a box
        TerrainShape::Rise rise;
        rise.min = Vec2F(p.x0, p.y0);
        rise.max = Vec2F(p.x1, p.y1);
        rise.height = b;
        rise.side = side;
        rise.front = front;
        rise.back = back;
        rise.roundness = mTerrain == 12 && !p.line ? 0.9f
            : (mTerrain == 6 || mTerrain == 7 ? 0.65f : (mTerrain == 9 ? 0.6f : 0.5f));
        rise.terraces = mTerrain == 9 ? 0.5f : (mTerrain == 12 ? 0.35f : 0.0f);
        rise.frontReach = 0.15f;
        rise.seed = seed + (int)b;
        height = Math::Max(height, TerrainShape::RiseHeight(rise, x, y));

        // The road climbs to a crag up a ramp, wide enough for the battery to stand on it before every structure
        if (mTerrain == 8 && y < p.y0)
        {
            float ramp = Math::Max(1200.0f, b*3.6f);
            float road = 520.0f;
            Vec2F bent = TerrainShape::Warp(x, y, 1400.0f, 150.0f, seed + 61);
            float across = 1.0f - Smooth((Math::Abs(bent.x - (mLineX0 + mLineX1)*0.5f) - road)/240.0f);
            // Steepest at the top, never bulging: the line of fire from anywhere on it clears its top
            height = Math::Max(height, b*std::pow(1.0f - Math::Clamp01((p.y0 - y)/ramp), 1.35f)*across);
        }
    }

    return height;
}

float Castle::LandEdge(float y, float side) const
{
    float middle = (mLineX0 + mLineX1)*0.5f;
    float site = Math::Max(mSiteX1 - middle, middle - mSiteX0) + (mTerrain == 9 ? 150.0f : 40.0f);

    // Each slope wanders out its own way, but where the outer line closes the way from slope to slope
    float wander = ((0.5f + 0.5f*TerrainShape::Fbm(y/1300.0f, side*7.3f, seed + 51, 2))*450.0f +
                    (0.5f + 0.5f*TerrainShape::Fbm(y/550.0f, side*7.3f, seed + 53, 2))*260.0f)*
                   Smooth(Math::Abs(y - mLineY)/700.0f);
    if (y < mLineY)
        return site + wander + Smooth((mLineY - y)/3000.0f)*1600.0f;

    // Behind the line the feet of the slopes keep off the walls along the site: their flat ground would straighten them
    return site + wander + 320.0f*Smooth((y - mLineY)/600.0f);
}

float Castle::LandformHeight(float x, float y) const
{
    if (mPlateaus.empty() && mTerrain != 10)
        return 0.0f;

    float height = LandPlateaus(x, y);
    float middle = (mLineX0 + mLineX1)*0.5f;
    float rugged = 0.5f + 0.85f*TerrainShape::Ridged(x/2600.0f, y/2600.0f, seed + 11, 3);

    // A pass and a mountain's hollow: steep slopes with ledges, a bending foot line, spurs and ravines
    if (mTerrain == 9 || mTerrain == 10)
    {
        Vec2F bent = TerrainShape::Warp(x, y, 2400.0f, 520.0f, seed + 71);
        float side = bent.x > middle ? 1.0f : -1.0f;
        float edge = LandEdge(bent.y, side);
        float off = Math::Abs(bent.x - middle) - edge;
        if (off > 0.0f)
        {
            float foot = LandPlateaus(middle + side*edge, y);
            float rise = mTerrain == 10 ? 1300.0f*Smooth(off/380.0f) + off*0.15f : 1300.0f*Smooth(off/2000.0f);
            float ledges = 60.0f*Smooth(TerrainShape::Fbm(x/400.0f, y/700.0f, seed + 17, 2) + 0.3f)*Smooth(off/300.0f);
            height = Math::Max(height, foot + rise*rugged + ledges);
        }
    }

    // The mountain the site stands against rises behind it, from a foot that winds along, in spurs and saddles
    if (mTerrain == 8 || mTerrain == 9 || mTerrain == 10)
    {
        Vec2F bent = TerrainShape::Warp(x, y, 1800.0f, 350.0f, seed + 75);
        float behind = bent.y - mSiteY1 - 400.0f -
                       (0.5f + 0.5f*TerrainShape::Fbm(bent.x/1100.0f, 3.7f, seed + 57, 3))*900.0f;
        float spurs = 0.55f + 0.9f*TerrainShape::Ridged(x/2200.0f, y/2200.0f, seed + 59, 2);
        if (behind > 0.0f)
            height = Math::Max(height, mSiteTop + Math::Min(behind*0.55f*spurs, 3200.0f)*Smooth(behind/600.0f)*rugged);
    }

    return height;
}

float Castle::TerrainProfile(float x, float y, float& yard, float& clear) const
{
    float height = 0.0f;
    clear = 0.0f;
    yard = 0.0f;

    // The ground of a structure is flat at its own height a little around it, whatever the slopes of the others do
    const float padMargin = 80.0f;
    const int maxPads = 48;
    float footprint[maxPads];
    float fieldX0 = 1e9f, fieldX1 = -1e9f, fieldY0 = 1e9f, fieldY1 = -1e9f;
    for (int i = 0; i < mParts.Count(); i++)
    {
        const Stage& stage = mParts[i];
        bool steep = mTerrain == 2 && stage.base >= cliffRise;
        float slope = terrainSlope*(steep ? 0.22f : (mTerrain == 4 ? 0.75f : 1.0f));

        float x0 = stage.across ? -1e9f : stage.min.x - padMargin;
        float x1 = stage.across ? 1e9f : stage.max.x + padMargin;
        float y0 = stage.min.y - padMargin;
        float y1 = stage.max.y + padMargin;
        float dx = Math::Max(Math::Max(x0 - x, x - x1), 0.0f);
        float dy = Math::Max(Math::Max(y0 - y, y - y1), 0.0f);
        float distance = std::sqrt(dx*dx + dy*dy);

        // On a landform raised grounds carry the structures with their own slopes; elsewhere they reach out in lobes
        if (mTerrain < 6 && stage.base > 1.0f)
        {
            TerrainShape::Rise rise;
            rise.min = Vec2F(x0, y0);
            rise.max = Vec2F(x1, y1);
            rise.height = stage.base;
            rise.side = rise.front = rise.back = slope;
            rise.roundness = mTerrain == 4 ? 0.95f : (steep ? 0.4f : 0.7f);
            rise.frontReach = 0.15f;
            rise.terraces = mTerrain == 1 ? 0.7f : 0.0f;
            rise.seed = seed + i*7;
            height = Math::Max(height, TerrainShape::RiseHeight(rise, x, y));
        }
        // The trodden ground round a structure ends raggedly, not along a rectangle
        float ragged = (ValueNoise(x/420.0f, y/420.0f, seed + 87) - 0.5f)*220.0f +
            (ValueNoise(x/150.0f, y/150.0f, seed + 89) - 0.5f)*70.0f;
        yard = Math::Max(yard, 1.0f - Math::Clamp01((distance + ragged - yardMargin + padMargin)/220.0f));
        if (i < maxPads)
            footprint[i] = 1.0f - Smooth(distance/120.0f);

        if (stage.across)
            clear = Math::Max(clear, 1.0f - Smooth((dy - slope)/900.0f));

        fieldX0 = Math::Min(fieldX0, stage.zoneMin.x);
        fieldX1 = Math::Max(fieldX1, stage.zoneMax.x);
        fieldY0 = Math::Min(fieldY0, stage.min.y);
        fieldY1 = Math::Max(fieldY1, stage.max.y);
    }

    if (mTerrain >= 6)
        height = Math::Max(height, LandformHeight(x, y));

    // The plain is never quite flat: a gentle swell, never below its level; calmer on the battery's way to the site
    float corridor = 0.0f;
    if (fieldX0 <= fieldX1)
    {
        float aside = Math::Max(Math::Max(fieldX0 - 400.0f - x, x - fieldX1 - 400.0f), 0.0f);
        if (y < fieldY0 + 60.0f)
            corridor = (1.0f - Smooth(aside/500.0f))*Smooth((fieldY0 + 60.0f - y)/200.0f);
    }

    height += 70.0f*(0.5f + 0.5f*TerrainShape::Fbm(x/2600.0f, y/2600.0f, seed + 79, 2))*
        (0.5f + 0.5f*TerrainShape::Fbm(x/1100.0f, y/1100.0f, seed + 83, 2))*(1.0f - 0.8f*corridor);

    for (int i = 0; i < mParts.Count() && i < maxPads; i++)
        height = Math::Lerp(height, mParts[i].base, footprint[i]);

    // Soft bumps everywhere, low in the site's yards (shots at deeper stages fly low) but structures stand level
    float yards = 0.0f;
    {
        float ox = Math::Max(Math::Max(fieldX0 - 200.0f - x, x - fieldX1 - 200.0f), 0.0f);
        float oy = Math::Max(Math::Max(fieldY0 - y, y - fieldY1 - 200.0f), 0.0f);
        yards = fieldX0 <= fieldX1 ? 1.0f - Smooth(std::sqrt(ox*ox + oy*oy)/400.0f) : 0.0f;
    }

    float bumps = (26.0f*TerrainShape::Fbm(x/430.0f, y/430.0f, seed + 301, 2) +
                   16.0f*TerrainShape::Fbm(x/980.0f, y/980.0f, seed + 307, 2))*(1.0f - 0.85f*corridor)*
                  (1.0f - 0.7f*yards);
    height += bumps;
    for (auto& stage : mStages)
    {
        float dx = stage.across ? 0.0f
                                : Math::Max(Math::Max(stage.min.x - padMargin - x, x - stage.max.x - padMargin), 0.0f);
        float dy = Math::Max(Math::Max(stage.min.y - padMargin - y, y - stage.max.y - padMargin), 0.0f);
        float near = 1.0f - Smooth((Math::Abs(height - stage.base) - 40.0f)/90.0f);
        height = Math::Lerp(height, stage.base + bumps*0.55f, (1.0f - Smooth(std::sqrt(dx*dx + dy*dy)/160.0f))*near);
    }

    for (int i = 0; i < mParts.Count() && i < maxPads; i++)
        height = Math::Lerp(height, mParts[i].base, footprint[i]);

    // The way of the battery to the castle and around the barriers stays free of hills
    if (fieldX0 <= fieldX1)
    {
        Vec2F bent = TerrainShape::Warp(x, y, 2200.0f, 450.0f, seed + 81);
        float dx = Math::Max(Math::Max(fieldX0 - 900.0f - bent.x, bent.x - fieldX1 - 900.0f), 0.0f);
        float dy = Math::Max(Math::Max(fieldY0 - 4200.0f - bent.y, bent.y - fieldY1 - 900.0f), 0.0f);
        clear = Math::Max(clear, 1.0f - Smooth(std::sqrt(dx*dx + dy*dy)/1400.0f));
    }

    // A valley runs between steep hills close to the field
    float scale = mTerrain == 3 ? 1.0f : (mTerrain == 5 ? 1.8f : 0.45f);
    float amount = hillHeight*scale*(1.0f - clear);
    if (amount > 1.0f)
    {
        // Rolling hills of bent noise with rounded tops, crests along them in a valley
        float size = Math::Max(hillSize, 100.0f)*(mTerrain == 5 ? 0.7f : 1.0f);
        Vec2F bent = TerrainShape::Warp(x, y, size*1.2f, size*0.35f, seed + 5);
        float hills = 0.5f + 0.5f*TerrainShape::Fbm(bent.x/size, bent.y/size, seed, 4);
        float threshold = mTerrain == 5 ? 0.15f : 0.3f;
        float rise = Smooth((hills - threshold)/(0.95f - threshold));
        if (mTerrain == 5 || mTerrain == 3)
            rise *= 0.7f + 0.5f*TerrainShape::Ridged(bent.x/(size*0.6f), bent.y/(size*0.6f), seed + 9, 3);

        height += amount*rise;
    }

    // A moat runs round the whole site; a river crosses the field before it
    float wet = 0.0f;
    float ford = 0.0f;
    if (mWater == 1 && fieldX0 <= fieldX1)
    {
        float sx0 = 1e9f, sx1 = -1e9f;
        for (auto& part : mParts)
        {
            sx0 = Math::Min(sx0, part.min.x);
            sx1 = Math::Max(sx1, part.max.x);
        }

        float dx = Math::Max(Math::Max(sx0 - yardMargin - x, x - sx1 - yardMargin), 0.0f);
        float dy = Math::Max(Math::Max(fieldY0 - yardMargin - y, y - fieldY1 - yardMargin), 0.0f);
        float distance = std::sqrt(dx*dx + dy*dy);
        float middle = 90.0f + moatWidth*0.5f + (ValueNoise(x/700.0f, y/700.0f, seed + 71) - 0.5f)*moatWidth*0.4f;
        wet = 1.0f - Smooth((Math::Abs(distance - middle) - moatWidth*0.3f)/(moatWidth*0.25f));
    }
    else if (mWater == 2 && !mParts.IsEmpty())
    {
        // Under the bridge when there is one, straight along it; the road crosses by a ford, beside the bridge then
        float middle = fieldY0 - yardMargin - moatWidth*0.7f;
        float fordX = 0.0f;
        float crossing = 0.0f;
        for (auto& part : mParts)
        {
            if (part.name == "Bridge")
            {
                middle = (part.min.y + part.max.y)*0.5f;
                fordX = part.max.x + moatWidth*1.2f;
                crossing = (part.min.x + part.max.x)*0.5f;
            }
        }

        // It meanders away from the crossing, wider and narrower by turns
        float bends = std::sin(x/1700.0f + (float)seed)*170.0f + std::sin(x/730.0f + (float)seed*1.7f)*70.0f +
            (ValueNoise(x/1200.0f, 5.3f, seed + 61) - 0.5f)*240.0f;
        middle += bends*Smooth(Math::Abs(x - crossing)/1100.0f);
        float width = moatWidth*(0.85f + 0.35f*ValueNoise(x/1300.0f, 9.1f, seed + 67));
        wet = 1.0f - Smooth((Math::Abs(y - middle) - width*0.35f)/(width*0.3f));
        ford = (1.0f - Smooth((Math::Abs(x - fordX) - moatWidth*0.4f)/(moatWidth*0.35f)))*wet;
    }
    else if (mWater == 3 && fieldX0 <= fieldX1)
    {
        // One behind the castle where the camera sees it, one aside
        Vec2F lakes[2] = { Vec2F(fieldX0 - 300.0f, fieldY1 + 2100.0f),
                           Vec2F(fieldX1 + 2200.0f, (fieldY0 + fieldY1)*0.5f + 400.0f) };
        float radii[2] = { 1500.0f, 1100.0f };
        for (int i = 0; i < 2; i++)
        {
            // Bays and points along the shore
            float shore = 0.82f + 0.36f*ValueNoise(x/650.0f, y/650.0f, seed + 73 + i);
            float distance = (Vec2F(x, y) - lakes[i]).Length()/radii[i]*shore;
            wet = Math::Max(wet, 1.0f - Smooth((distance - 0.75f)/0.35f));
        }
    }

    // Water is never dug under a structure but a bridge: a moat round the castle used to undermine the barrier in front
    for (int i = 0; i < mParts.Count() && i < maxPads && wet > 0.0f; i++)
    {
        if (mParts[i].name != "Bridge")
            wet = Math::Min(wet, 1.0f - footprint[i]);
    }

    if (wet > 0.0f)
    {
        height = Math::Lerp(height, waterLevel - waterDepth, wet);
        clear = Math::Max(clear, wet);
    }

    // The riverbed of a ford rises just over the water: wheels cross it
    if (ford > 0.0f)
        height = Math::Lerp(height, waterLevel + 30.0f, ford);

    return height;
}

void Castle::BuildTerrain()
{
    if (!ShapeTerrain())
        return;

    StartErosion(false);
    FinishErosion();
    FinishTerrain();
}

bool Castle::ShapeTerrain()
{
    ClearTerrain();
    if (mParts.IsEmpty() || terrainCell < 10.0f)
        return false;

    float front = 1e9f, back = -1e9f;
    for (auto& part : mParts)
    {
        front = Math::Min(front, part.min.y);
        back = Math::Max(back, part.max.y);
    }

    float extent = Math::Max(terrainExtent, 2000.0f);

    mTerrainColumns = Math::Clamp((int)(extent*2.0f/terrainCell) + 1, 2, 400);
    float depth = back - front + 6000.0f + extent*0.6f;
    mTerrainRows = Math::Clamp((int)(depth/terrainCell) + 1, 2, 400);
    mTerrainCorner = Vec2F(mOrigin.x - terrainCell*(float)(mTerrainColumns - 1)*0.5f, front - 6000.0f);

    int count = mTerrainColumns*mTerrainRows;
    mHeights.Resize(count);
    mTerrainYards.Resize(count);

    for (int row = 0; row < mTerrainRows; row++)
    {
        for (int column = 0; column < mTerrainColumns; column++)
        {
            float x = mTerrainCorner.x + terrainCell*(float)column;
            float y = mTerrainCorner.y + terrainCell*(float)row;
            float yard = 0.0f, clear = 0.0f;
            mHeights[row*mTerrainColumns + column] = mOrigin.z +
                TerrainProfile(x - mOrigin.x, y - mOrigin.y, yard, clear);
            mTerrainYards[row*mTerrainColumns + column] = yard;
        }
    }

    return true;
}

void Castle::FinishTerrain()
{
    MakeRoads();
    GradeRoads();
    BakeGroundFields();
    BakeGroundPaint();
    DumpTerrain(mTerrainYards);

    int count = mTerrainColumns*mTerrainRows;
    int triangles = (mTerrainColumns - 1)*(mTerrainRows - 1)*2;
    mTerrainMesh = mmake<Mesh>(TextureRef(), (UInt)count, (UInt)triangles);
    Vertex* vertices = mTerrainMesh->GetVertices<Vertex>();
    VertexIndex* indexes = mTerrainMesh->GetIndexes();

    std::vector<b3Vec3> points((size_t)count);
    float toPhysics = 1.0f/PhysicsUtils::Scale();

    for (int row = 0; row < mTerrainRows; row++)
    {
        for (int column = 0; column < mTerrainColumns; column++)
        {
            int index = row*mTerrainColumns + column;
            float x = mTerrainCorner.x + terrainCell*(float)column;
            float y = mTerrainCorner.y + terrainCell*(float)row;
            float z = mHeights[index];

            float left = mHeights[row*mTerrainColumns + Math::Max(column - 1, 0)];
            float right = mHeights[row*mTerrainColumns + Math::Min(column + 1, mTerrainColumns - 1)];
            float down = mHeights[Math::Max(row - 1, 0)*mTerrainColumns + column];
            float up = mHeights[Math::Min(row + 1, mTerrainRows - 1)*mTerrainColumns + column];
            Vec3F normal = Vec3F(left - right, down - up, terrainCell*2.0f).Normalized();

            // Grass in patches, trodden ground around the barriers, rock on the steep slopes
            float patches = ValueNoise(x/900.0f, y/900.0f, seed + 3);
            Color4 color = CastleGeometry::Shade(grassColor, 0.9f + 0.2f*patches);
            color = MixColors(color, dirtColor, Smooth(mTerrainYards[index])*0.85f);
            color = MixColors(color, rockColor, Smooth((0.9f - normal.z)*4.0f));
            if (mWater > 0)
                color = MixColors(color, decorPalette.Count() > 7 ? decorPalette[7] : dirtColor,
                                  1.0f - Smooth((z - waterLevel - mOrigin.z)/60.0f));

            Vertex& vertex = vertices[index];
            vertex = Vertex(x, y, z, color.ABGR(), 0.5f, 0.5f);
            vertex.nx = normal.x;
            vertex.ny = normal.y;
            vertex.nz = normal.z;

            points[(size_t)index] = b3Vec3{ x*toPhysics, y*toPhysics, z*toPhysics };
        }
    }

    std::vector<int32_t> triangleIndexes;
    triangleIndexes.reserve((size_t)triangles*3);
    for (int row = 0; row + 1 < mTerrainRows; row++)
    {
        for (int column = 0; column + 1 < mTerrainColumns; column++)
        {
            int a = row*mTerrainColumns + column;
            int b = a + 1;
            int c = a + mTerrainColumns + 1;
            int d = a + mTerrainColumns;
            int quad[6] = { a, b, c, a, c, d };
            for (int k = 0; k < 6; k++)
                triangleIndexes.push_back(quad[k]);
        }
    }

    for (size_t i = 0; i < triangleIndexes.size(); i++)
        indexes[i] = (VertexIndex)triangleIndexes[i];

    mTerrainMesh->vertexCount = (UInt)count;
    mTerrainMesh->polyCount = (UInt)triangles;

    // The same ground in patches of cells for the drawing: most of it is out of the narrow view of a phone
    const int patchCells = 24;
    for (int row0 = 0; row0 + 1 < mTerrainRows; row0 += patchCells)
    {
        for (int column0 = 0; column0 + 1 < mTerrainColumns; column0 += patchCells)
        {
            int row1 = Math::Min(row0 + patchCells, mTerrainRows - 1);
            int column1 = Math::Min(column0 + patchCells, mTerrainColumns - 1);
            int width = column1 - column0 + 1;
            int height = row1 - row0 + 1;
            auto patch = mmake<Mesh>(TextureRef(), (UInt)(width*height), (UInt)((width - 1)*(height - 1)*2));
            Vertex* patchVertices = patch->GetVertices<Vertex>();
            VertexIndex* patchIndexes = patch->GetIndexes();
            AABB bounds(Vec3F(1e9f, 1e9f, 1e9f), Vec3F(-1e9f, -1e9f, -1e9f));
            for (int r = 0; r < height; r++)
            {
                for (int c = 0; c < width; c++)
                {
                    const Vertex& source = vertices[(row0 + r)*mTerrainColumns + column0 + c];
                    patchVertices[r*width + c] = source;
                    bounds.min = Vec3F(Math::Min(bounds.min.x, source.x), Math::Min(bounds.min.y, source.y),
                                       Math::Min(bounds.min.z, source.z));
                    bounds.max = Vec3F(Math::Max(bounds.max.x, source.x), Math::Max(bounds.max.y, source.y),
                                       Math::Max(bounds.max.z, source.z));
                }
            }

            int k = 0;
            for (int r = 0; r + 1 < height; r++)
            {
                for (int c = 0; c + 1 < width; c++)
                {
                    VertexIndex a = (VertexIndex)(r*width + c), b = a + 1, d = a + (VertexIndex)width, e = d + 1;
                    patchIndexes[k++] = a; patchIndexes[k++] = b; patchIndexes[k++] = e;
                    patchIndexes[k++] = a; patchIndexes[k++] = e; patchIndexes[k++] = d;
                }
            }

            patch->vertexCount = (UInt)(width*height);
            patch->polyCount = (UInt)((width - 1)*(height - 1)*2);
            patch->SetPersistent(true);
            mTerrainPatches.Add(patch);
            mTerrainPatchBounds.Add(bounds);
        }
    }

    std::vector<uint8_t> materialIndexes((size_t)triangles, 0);
    b3MeshDef meshDef = {};
    meshDef.vertices = points.data();
    meshDef.indices = triangleIndexes.data();
    meshDef.materialIndices = materialIndexes.data();
    meshDef.vertexCount = count;
    meshDef.triangleCount = triangles;
    meshDef.useMedianSplit = true;
    meshDef.identifyEdges = true;
    mTerrainData = b3CreateMesh(&meshDef, nullptr, 0);
    if (!mTerrainData)
        return;

    b3BodyDef bodyDef = b3DefaultBodyDef();
    bodyDef.type = b3_staticBody;
    mTerrainBody = b3CreateBody(o2Physics3D.GetWorldId(), &bodyDef);

    b3ShapeDef shapeDef = b3DefaultShapeDef();
    shapeDef.baseMaterial.friction = 0.8f;
    b3CreateMeshShape(mTerrainBody, &shapeDef, mTerrainData, b3Vec3{ 1.0f, 1.0f, 1.0f });

    // The road comes from the battery's side to the gate of the first barrier and goes on to the last one
    const Stage& gate = mStages[0];
    const Stage& heart = mStages.Last();
    Vec2F gatePoint(mOrigin.x + (gate.min.x + gate.max.x)*0.5f, mOrigin.y + gate.min.y);
    Vec2F heartPoint(mOrigin.x + (heart.min.x + heart.max.x)*0.5f, mOrigin.y + heart.min.y);
    SceneLighting::SetRoad(gatePoint - Vec2F(0.0f, 9000.0f), gatePoint, heartPoint, 190.0f);

    // A castle walled with wood has a cobbled road, one walled with stone or brick a paved one
    int wood = 0, built = 0;
    for (auto& piece : mBlueprint.pieces)
    {
        if (!piece.decor && piece.stage == 0)
        {
            built++;
            wood += IsWood(piece.material) ? 1 : 0;
        }
    }

    SceneLighting::SetRoadPaved(built > 0 && wood*10 < built*4);
    SceneLighting::ClearScorches();
    mTerrainYards.Clear();
    mTerrainWhole = true;
}

void Castle::ClearTerrain()
{
    DropErosion();
    mTerrainYards.Clear();
    if (!B3_IS_NULL(mTerrainBody) && b3Body_IsValid(mTerrainBody))
        b3DestroyBody(mTerrainBody);

    if (mTerrainData)
        b3DestroyMesh(mTerrainData);

    mTerrainBody = {};
    mTerrainData = nullptr;
    mTerrainMesh = nullptr;
    mTerrainWhole = false;
    mTerrainPatches.Clear();
    mTerrainPatchBounds.Clear();
    mHeights.Clear();
    SceneLighting::SetGroundFields(TextureRef(), Vec2F(), Vec2F());
    SceneLighting::SetGroundPaint(TextureRef(), Vec2F(), Vec2F());
    mTerrainColumns = 0;
    mTerrainRows = 0;

    for (auto& body : mDecorBodies)
    {
        if (b3Body_IsValid(body))
            b3DestroyBody(body);
    }

    mDecorBodies.clear();
    mDecorMeshes.Clear();
    mDecorBounds.Clear();
    mDecorCut.Clear();
    mDecorCasters = 0;
    SceneLighting::MarkStillShadowsDirty();
    mWaterMesh = nullptr;
}

void Castle::GradeRoads()
{
    if (mGroundWays.empty() || mGroundWays[0].size() < 8 || mHeights.IsEmpty())
        return;

    const float maxSlope = 0.3f;
    const float halfWidth = mGroundWayWidths[0]*0.5f + 20.0f;
    const float sight = 2600.0f;  // From the gate: farther the road may begin past a ditch or a high bank
    const float farFill = 160.0f;
    std::vector<Vec2F>& road = mGroundWays[0];

    std::vector<float> heights, grade, along;
    std::vector<std::pair<int, int>> gaps;
    std::vector<bool> spanned;
    auto shape = [&]()
    {
        int count = (int)road.size();
        heights.resize((size_t)count);
        along.assign((size_t)count, 0.0f);
        for (int i = 0; i < count; i++)
        {
            heights[(size_t)i] = GetGroundHeight(road[(size_t)i].x, road[(size_t)i].y);
            if (i > 0)
                along[(size_t)i] = along[(size_t)(i - 1)] + (road[(size_t)i] - road[(size_t)(i - 1)]).Length();
        }

        // A bridge spans a ditch: its bed is left as it is and the climb counts from bank to bank
        FindRoadGaps(heights, gaps);
        spanned.assign((size_t)count, false);
        for (auto& gap : gaps)
        {
            for (int i = gap.first + 1; i < gap.second; i++)
                spanned[(size_t)i] = true;
        }

        // From the gate out: a site on a height gets a ramp heaped up to it, not its edge dug away
        grade = heights;
        int next = count - 1;
        for (int i = count - 2; i >= 0; i--)
        {
            if (spanned[(size_t)i])
                continue;

            float rise = maxSlope*(along[(size_t)next] - along[(size_t)i]);
            grade[(size_t)i] = Math::Clamp(grade[(size_t)i], grade[(size_t)next] - rise, grade[(size_t)next] + rise);
            next = i;
        }
    };

    shape();
    int cut = -1;
    for (int i = (int)road.size() - 1; i >= 0; i--)
    {
        if (along.back() - along[(size_t)i] > sight && Math::Abs(grade[(size_t)i] - heights[(size_t)i]) > farFill)
        {
            cut = i;
            break;
        }
    }

    for (auto& gap : gaps)
    {
        if (along.back() - along[(size_t)gap.first] > sight)
            cut = Math::Max(cut, gap.second);
    }

    if (cut >= 0)
    {
        road.erase(road.begin(), road.begin() + cut + 1);
        if (road.size() < 8)
            return;

        shape();
    }

    Vec2F low = road[0], high = road[0];
    for (auto& point : road)
    {
        low = Vec2F(Math::Min(low.x, point.x), Math::Min(low.y, point.y));
        high = Vec2F(Math::Max(high.x, point.x), Math::Max(high.y, point.y));
    }

    const float reach = halfWidth + 900.0f;
    int column0 = Math::Max(0, (int)((low.x - reach - mTerrainCorner.x)/terrainCell));
    int column1 = Math::Min(mTerrainColumns - 1, (int)((high.x + reach - mTerrainCorner.x)/terrainCell) + 1);
    int row0 = Math::Max(0, (int)((low.y - reach - mTerrainCorner.y)/terrainCell));
    int row1 = Math::Min(mTerrainRows - 1, (int)((high.y + reach - mTerrainCorner.y)/terrainCell) + 1);
    for (int row = row0; row <= row1; row++)
    {
        for (int column = column0; column <= column1; column++)
        {
            Vec2F at(mTerrainCorner.x + terrainCell*(float)column, mTerrainCorner.y + terrainCell*(float)row);

            // The nearest place on the road: across it, and the grade there
            float best = 1e18f, target = 0.0f;
            int bestIndex = -1;
            for (size_t i = 0; i + 1 < road.size(); i++)
            {
                Vec2F a = road[i], b = road[i + 1], ab = b - a;
                float t = Math::Clamp01((at - a).Dot(ab)/Math::Max(ab.SqrLength(), 1e-3f));
                float distance = (at - (a + ab*t)).SqrLength();
                if (distance < best)
                {
                    best = distance;
                    target = Math::Lerp(grade[i], grade[i + 1], t);
                    bestIndex = t < 0.5f ? (int)i : (int)i + 1;
                }
            }

            if (bestIndex < 0 || spanned[(size_t)bestIndex])
                continue;

            float& height = mHeights[row*mTerrainColumns + column];
            float shift = target - height;
            float shoulder = Math::Min(120.0f + Math::Abs(shift), 900.0f);
            float weight = 1.0f - Smooth((std::sqrt(best) - halfWidth)/shoulder);

            // The ground under the structures is theirs: a ramp may be heaped up to them but nothing dug away
            Vec2F local = at - Vec2F(mOrigin.x, mOrigin.y);
            for (auto& part : mParts)
            {
                if (shift > 0.0f)
                    break;

                float dx = part.across ? 0.0f : Math::Max(Math::Max(part.min.x - local.x, local.x - part.max.x), 0.0f);
                float dy = Math::Max(Math::Max(part.min.y - local.y, local.y - part.max.y), 0.0f);
                weight *= Smooth((std::sqrt(dx*dx + dy*dy) - 60.0f)/240.0f);
            }

            height += shift*weight;
        }
    }
}
