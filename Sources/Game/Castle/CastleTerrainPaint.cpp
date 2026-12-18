#include "o2/stdafx.h"
#include "Castle.h"

#include "Castle/CastleDetail.h"
#include "Castle/TerrainShape.h"
#include "Render/SceneLighting.h"
#include "o2/Integration.h"
#include "o2/Utils/Debug/Debug.h"
#include "o2/Utils/Jobs/JobSystem.h"

#include <algorithm>
#include <cmath>

using namespace CastleDetail;

void Castle::StartErosion(bool background)
{
    int count = mTerrainColumns*mTerrainRows;
    float erosion = terrainErosion;
    if (erosion <= 0.0f || count < 36)
        return;

    DropErosion();
    mErosion = new TerrainErosion();
    std::vector<float>& heights = mErosion->heights;
    std::vector<float>& keep = mErosion->keep;
    heights.assign(mHeights.Data(), mHeights.Data() + count);
    keep.assign((size_t)count, 0.0f);
    for (int row = 0; row < mTerrainRows; row++)
    {
        for (int column = 0; column < mTerrainColumns; column++)
        {
            int index = row*mTerrainColumns + column;
            float x = mTerrainCorner.x + terrainCell*(float)column - mOrigin.x;
            float y = mTerrainCorner.y + terrainCell*(float)row - mOrigin.y;
            float nearest = 1e9f;
            for (auto& part : mParts)
            {
                float dx = part.across ? 0.0f : Math::Max(Math::Max(part.min.x - x, x - part.max.x), 0.0f);
                float dy = Math::Max(Math::Max(part.min.y - y, y - part.max.y), 0.0f);
                nearest = Math::Min(nearest, std::sqrt(dx*dx + dy*dy));
            }

            float kept = 1.0f - Smooth((nearest - 300.0f)/450.0f);

            // ... and the field the battery crosses towards the site
            float fx = Math::Max(Math::Max(mSiteX0 - 700.0f - x, x - mSiteX1 - 700.0f), 0.0f);
            float fy = Math::Max(Math::Max(mSiteY0 - 7000.0f - y, y - mSiteY1), 0.0f);
            kept = Math::Max(kept, 1.0f - Smooth((std::sqrt(fx*fx + fy*fy) - 100.0f)/600.0f));
            if (mWater > 0)
                kept = Math::Max(kept, 1.0f - Smooth((heights[(size_t)index] - mOrigin.z - waterLevel - 30.0f)/120.0f));

            keep[(size_t)index] = kept;
        }
    }

    TerrainErosion* work = mErosion;
    auto rain = [work, columns = mTerrainColumns, rows = mTerrainRows, cell = terrainCell,
                 drops = (int)((float)count*erosion), rainSeed = seed + 977]()
    {
        TerrainShape::Erode(work->heights, columns, rows, cell, work->keep, drops, rainSeed);
    };

    if (background)
        mErosion->job = o2Jobs.Schedule(rain, JobPriority::High);
    else
        rain();
}

bool Castle::IsErosionDone() const
{
    return !mErosion || !mErosion->job || mErosion->job->IsDone();
}

void Castle::FinishErosion()
{
    if (!mErosion)
        return;

    if (mErosion->job)
        mErosion->job->Wait();

    if ((int)mErosion->heights.size() == mHeights.Count())
    {
        for (int i = 0; i < mHeights.Count(); i++)
            mHeights[i] = mErosion->heights[(size_t)i];
    }

    DropErosion();
}

void Castle::DropErosion()
{
    if (!mErosion)
        return;

    if (mErosion->job)
        mErosion->job->Wait();

    delete mErosion;
    mErosion = nullptr;
}

void Castle::BakeGroundFields()
{
    int columns = mTerrainColumns, rows = mTerrainRows, count = columns*rows;
    if (count < 4 || mHeights.Count() != count || Integration::IsHeadless() || !Render::IsSingletonInitialzed())
    {
        SceneLighting::SetGroundFields(TextureRef(), Vec2F(), Vec2F());
        return;
    }

    // The distance to the water's edge by a chamfer pass over the grid, in cells: from the land to the water and back
    float water = mOrigin.z + waterLevel;
    std::vector<float> away((size_t)count, 1e6f), under((size_t)count, 1e6f);
    bool anyWater = false;
    for (int i = 0; i < count; i++)
    {
        bool wet = mWater > 0 && mHeights[i] < water;
        (wet ? away : under)[(size_t)i] = 0.0f;
        anyWater = anyWater || wet;
    }

    auto chamfer = [&](std::vector<float>& d)
    {
        const float diagonal = 1.4142f;
        for (int r = 0; r < rows; r++)
        {
            for (int c = 0; c < columns; c++)
            {
                float& v = d[(size_t)(r*columns + c)];
                if (c > 0) v = Math::Min(v, d[(size_t)(r*columns + c - 1)] + 1.0f);
                if (r > 0) v = Math::Min(v, d[(size_t)((r - 1)*columns + c)] + 1.0f);
                if (r > 0 && c > 0) v = Math::Min(v, d[(size_t)((r - 1)*columns + c - 1)] + diagonal);
                if (r > 0 && c + 1 < columns) v = Math::Min(v, d[(size_t)((r - 1)*columns + c + 1)] + diagonal);
            }
        }

        for (int r = rows - 1; r >= 0; r--)
        {
            for (int c = columns - 1; c >= 0; c--)
            {
                float& v = d[(size_t)(r*columns + c)];
                if (c + 1 < columns) v = Math::Min(v, d[(size_t)(r*columns + c + 1)] + 1.0f);
                if (r + 1 < rows) v = Math::Min(v, d[(size_t)((r + 1)*columns + c)] + 1.0f);
                if (r + 1 < rows && c + 1 < columns) v = Math::Min(v, d[(size_t)((r + 1)*columns + c + 1)] + diagonal);
                if (r + 1 < rows && c > 0) v = Math::Min(v, d[(size_t)((r + 1)*columns + c - 1)] + diagonal);
            }
        }
    };

    if (anyWater)
    {
        chamfer(away);
        chamfer(under);
    }

    float bias = (Hash(seed, 7, 501) - 0.5f)*0.3f;
    std::vector<uint8_t> data((size_t)count*4);
    for (int r = 0; r < rows; r++)
    {
        for (int c = 0; c < columns; c++)
        {
            int i = r*columns + c;
            float x = mTerrainCorner.x + terrainCell*(float)c;
            float y = mTerrainCorner.y + terrainCell*(float)r;
            float height = mHeights[i] - mOrigin.z;
            float dx = mHeights[r*columns + Math::Min(c + 1, columns - 1)] - mHeights[r*columns + Math::Max(c - 1, 0)];
            float dy = mHeights[Math::Min(r + 1, rows - 1)*columns + c] - mHeights[Math::Max(r - 1, 0)*columns + c];
            float steep = 1.0f - Vec3F(dx, dy, terrainCell*2.0f).Normalized().z;
            float edge = anyWater ? (away[(size_t)i] > 0.0f ? away[(size_t)i] : -under[(size_t)i])*terrainCell : 1e4f;

            Vec2F bent = TerrainShape::Warp(x, y, 2200.0f, 500.0f, seed + 205);
            float kind = 0.5f + 0.8f*TerrainShape::Fbm(bent.x/2600.0f, bent.y/2600.0f, seed + 201, 3) +
                         0.15f*TerrainShape::Fbm(x/800.0f, y/800.0f, seed + 203, 2) + bias;
            kind += 0.25f*Smooth(height/900.0f) + 0.8f*steep - 0.45f*(1.0f - Smooth(edge/900.0f));
            float broad = 0.5f + 0.4f*TerrainShape::Fbm(x/2600.0f, y/2600.0f, seed + 211, 2);
            float bare = Smooth((TerrainShape::Fbm(x/650.0f, y/650.0f, seed + 221, 2) - 0.35f)/0.3f)*
                         (0.3f + 0.7f*Math::Clamp01(kind))*0.8f;

            uint8_t* texel = data.data() + (size_t)i*4;
            texel[0] = (uint8_t)(Math::Clamp01(kind)*255.0f + 0.5f);
            texel[1] = (uint8_t)(Math::Clamp01(broad)*255.0f + 0.5f);
            texel[2] = (uint8_t)(Math::Clamp01(0.5f + edge/1200.0f)*255.0f + 0.5f);
            texel[3] = (uint8_t)(Math::Clamp01(bare)*255.0f + 0.5f);
        }
    }

    auto texture = mmake<Texture>();
    texture->Create(Vec2I(columns, rows), (Byte*)data.data(), TextureFormat::R8G8B8A8);

    // Texel centers on the points of the grid
    SceneLighting::SetGroundFields(TextureRef(texture), mTerrainCorner - Vec2F(terrainCell, terrainCell)*0.5f,
                                   Vec2F(terrainCell*(float)columns, terrainCell*(float)rows));
}

namespace
{
    // A smooth curve through the points, each span cut into pieces of about the step
    std::vector<Vec2F> SmoothCurve(const std::vector<Vec2F>& keys, float step)
    {
        std::vector<Vec2F> points;
        for (size_t i = 0; i + 1 < keys.size(); i++)
        {
            Vec2F p0 = keys[i > 0 ? i - 1 : 0], p1 = keys[i], p2 = keys[i + 1],
                  p3 = keys[Math::Min(i + 2, keys.size() - 1)];
            int pieces = Math::Max(2, (int)((p2 - p1).Length()/step));
            for (int k = 0; k < pieces; k++)
            {
                float t = (float)k/(float)pieces, t2 = t*t, t3 = t2*t;
                points.push_back((p1*2.0f + (p2 - p0)*t + (p0*2.0f - p1*5.0f + p2*4.0f - p3)*t2 +
                                  (p3 - p0 + p1*3.0f - p2*3.0f)*t3)*0.5f);
            }
        }

        points.push_back(keys.back());
        return points;
    }
}

void Castle::MakeRoads()
{
    mGroundWays.clear();
    mGroundWayWidths.clear();
    if (mStages.IsEmpty() || mParts.IsEmpty())
        return;

    const Stage& first = mStages[0];
    const Stage& heart = mStages.Last();
    Vec2F gate(mOrigin.x + (first.min.x + first.max.x)*0.5f, mOrigin.y + first.min.y);
    Vec2F heartDoor(mOrigin.x + (heart.min.x + heart.max.x)*0.5f, mOrigin.y + heart.min.y);

    // The road bends over the field and comes straight into the gate for its last stretch
    std::vector<Vec2F> keys;
    float meander = 220.0f + 200.0f*Hash(seed, 3, 77);
    for (float back = kRoadApproach; back > 600.0f; back -= 650.0f)
    {
        float fade = Smooth((back - 550.0f)/2000.0f);
        keys.push_back(gate + Vec2F(TerrainShape::Fbm(back/2400.0f, 1.7f, seed + 401, 2)*meander*2.0f*fade, -back));
    }

    keys.push_back(gate - Vec2F(0.0f, 320.0f));
    keys.push_back(gate);
    std::vector<Vec2F> road = SmoothCurve(keys, 40.0f);

    // Past the ground's edge there is nothing to lie on
    Vec2F min, max;
    if (GetTerrainRect(min, max))
    {
        float edge = min.y + terrainCell*2.0f;
        road.erase(road.begin(), std::find_if(road.begin(), road.end(), [edge](const Vec2F& p) { return p.y >= edge; }));
    }

    mGroundWays.push_back(road);
    mGroundWayWidths.push_back(180.0f);

    // ... and on through the yards to the heart, wandering a little between the structures the architect keeps it from
    std::vector<Vec2F> inner = { gate - Vec2F(0.0f, 120.0f), gate };
    int spans = Math::Max(2, (int)((heartDoor.y - gate.y)/550.0f));
    for (int k = 1; k <= spans; k++)
    {
        float t = (float)k/(float)spans;
        Vec2F at = Math::Lerp(gate, heartDoor, t);
        at.x += TerrainShape::Fbm(t*2.7f, 5.3f, seed + 405, 2)*60.0f*std::sin(t*Math::PI());
        inner.push_back(at);
    }

    mGroundWays.push_back(SmoothCurve(inner, 30.0f));
    mGroundWayWidths.push_back(140.0f);
}

void Castle::BakeGroundPaint()
{
    SceneLighting::SetGroundPaint(TextureRef(), Vec2F(), Vec2F());
    if (mGroundWays.size() < 2 || Integration::IsHeadless() || !Render::IsSingletonInitialzed())
        return;

    // Only the road and the yard road: the paths to the doors are laid again below
    mGroundWays.resize(2);
    mGroundWayWidths.resize(2);

    using Role = CastleArchitect::Role;
    Vec2F low = Vec2F(mOrigin.x + mSiteX0 - 1600.0f, mOrigin.y + mSiteY0 - kRoadApproach);
    Vec2F high = Vec2F(mOrigin.x + mSiteX1 + 1600.0f, mOrigin.y + mSiteY1 + 900.0f);
    float texel = Math::Max(10.0f, Math::Max((high.x - low.x)/1024.0f, (high.y - low.y)/1536.0f));
    int width = (int)std::ceil((high.x - low.x)/texel) + 1;
    int height = (int)std::ceil((high.y - low.y)/texel) + 1;
    std::vector<float> layers[4];
    for (auto& layer : layers)
        layer.assign((size_t)width*height, 0.0f);

    enum { Road, Path, Worn, Lush };

    // A soft round dab: full inside the core of the radius, fading to its edge
    auto dab = [&](int layer, const Vec2F& at, float radius, float strength)
    {
        float reach = radius/texel;
        int cx = (int)((at.x - low.x)/texel), cy = (int)((at.y - low.y)/texel);
        int r = (int)std::ceil(reach) + 1;
        for (int y = Math::Max(cy - r, 0); y <= Math::Min(cy + r, height - 1); y++)
        {
            for (int x = Math::Max(cx - r, 0); x <= Math::Min(cx + r, width - 1); x++)
            {
                float d = Vec2F((float)(x - cx), (float)(y - cy)).Length()/Math::Max(reach, 0.5f);
                float v = strength*(1.0f - Smooth((d - 0.45f)/0.55f));
                float& cell = layers[layer][(size_t)(y*width + x)];
                cell = Math::Max(cell, v);
            }
        }
    };

    // A stroke along the points: dabs closer than a texel and a half, the width breathing along it
    auto stroke = [&](int layer, const std::vector<Vec2F>& points, float wide, float strength, int noiseSeed)
    {
        float along = 0.0f;
        for (size_t i = 0; i + 1 < points.size(); i++)
        {
            Vec2F a = points[i], b = points[i + 1];
            float length = (b - a).Length();
            int steps = Math::Max(1, (int)(length/(texel*1.5f)));
            for (int k = 0; k < steps; k++)
            {
                Vec2F at = Math::Lerp(a, b, (float)k/(float)steps);
                float breathe = 0.82f + 0.36f*(0.5f + 0.5f*TerrainShape::Fbm(along/700.0f, 3.3f, noiseSeed, 2));
                dab(layer, at, wide*0.5f*breathe, strength);
                along += length/(float)steps;
            }
        }
    };

    const Stage& first = mStages[0];
    Vec2F gate(mOrigin.x + (first.min.x + first.max.x)*0.5f, mOrigin.y + first.min.y);
    // Copies: the paths to the doors are added to the ways below
    const std::vector<Vec2F> outside = mGroundWays[0];
    const std::vector<Vec2F> yardRoad = mGroundWays[1];
    stroke(Road, outside, mGroundWayWidths[0], 1.0f, seed + 411);
    stroke(Road, yardRoad, mGroundWayWidths[1], 0.85f, seed + 413);

    // The road is trodden wider than it is laid
    stroke(Path, outside, 300.0f, 0.55f, seed + 415);
    stroke(Path, yardRoad, 260.0f, 0.6f, seed + 417);

    auto nearestOnRoad = [&](const Vec2F& from)
    {
        Vec2F best = yardRoad.front();
        for (auto& point : yardRoad)
        {
            if ((point - from).SqrLength() < (best - from).SqrLength())
                best = point;
        }

        return best;
    };

    // Paths from the road to the doors of the buildings, in curves; worn ground round them
    float roadX = gate.x;
    for (int i = 0; i < mParts.Count(); i++)
    {
        const Stage& part = mParts[i];
        Role role = i < mBlueprint.parts.Count() ? (Role)mBlueprint.parts[i].role : Role::Free;
        if (role == Role::Enclosure || role == Role::InnerEnclosure || part.across)
            continue;

        Vec2F center(mOrigin.x + (part.min.x + part.max.x)*0.5f, mOrigin.y + (part.min.y + part.max.y)*0.5f);
        Vec2F half((part.max.x - part.min.x)*0.5f, (part.max.y - part.min.y)*0.5f);
        bool building = role == Role::Row || role == Role::Aside || role == Role::Main || role == Role::Watch ||
                        role == Role::Free || role == Role::Inner;

        // The worn ring round it: wider by the doors, broken by the grass
        for (int k = 0; k < 18; k++)
        {
            float angle = (float)k/18.0f*Math::PI()*2.0f + Hash(i, k, seed + 421)*0.3f;
            Vec2F edge = center + Vec2F(std::cos(angle)*(half.x + 30.0f), std::sin(angle)*(half.y + 30.0f));
            dab(Worn, edge, 90.0f + 90.0f*Hash(i, k, seed + 423), 0.55f + 0.35f*Hash(k, i, seed + 425));
        }

        if (!building)
            continue;

        bool beside = Math::Abs(center.x - roadX) > half.x + 40.0f;
        Vec2F door = beside ? Vec2F(center.x + (roadX > center.x ? half.x : -half.x) +
                                    30.0f*(roadX > center.x ? 1.0f : -1.0f), center.y)
                            : Vec2F(center.x, center.y - half.y - 30.0f);
        Vec2F to = nearestOnRoad(door);
        if ((to - door).Length() < 60.0f)
            continue;

        Vec2F middle = (door + to)*0.5f + Vec2F(-(to - door).y, (to - door).x).Normalized()*
                                          ((Hash(i, 5, seed + 427) - 0.5f)*0.5f*(to - door).Length());
        std::vector<Vec2F> path = SmoothCurve({ door, middle, to }, 25.0f);
        float pathWidth = 70.0f + 40.0f*Hash(i, 7, seed + 429);
        stroke(Path, path, pathWidth, 0.9f, seed + 431 + i);
        mGroundWays.push_back(path);
        mGroundWayWidths.push_back(pathWidth);
        dab(Worn, door, 110.0f, 0.8f);
    }

    // The gate is trodden wide on both sides; patches of the yards and the field are worn bare
    dab(Worn, gate, 260.0f, 0.75f);
    dab(Worn, gate + Vec2F(0.0f, 220.0f), 220.0f, 0.6f);
    for (int y = 0; y < height; y++)
    {
        for (int x = 0; x < width; x++)
        {
            float wx = low.x + (float)x*texel, wy = low.y + (float)y*texel;
            float lx = wx - mOrigin.x, ly = wy - mOrigin.y;
            bool inside = lx > mSiteX0 && lx < mSiteX1 && ly > mSiteY0 && ly < mSiteY1;
            size_t index = (size_t)(y*width + x);
            float patches = TerrainShape::Fbm(wx/330.0f, wy/330.0f, seed + 433, 3);
            if (inside)
                layers[Worn][index] = Math::Max(layers[Worn][index], Smooth((patches - 0.25f)/0.35f)*0.7f);

            float lush = TerrainShape::Fbm(wx/520.0f, wy/520.0f, seed + 437, 2);
            layers[Lush][index] = Smooth((lush - 0.1f)/0.5f);
        }
    }

    std::vector<uint8_t> data((size_t)width*height*4);
    for (size_t i = 0; i < (size_t)width*height; i++)
    {
        for (int k = 0; k < 4; k++)
            data[i*4 + k] = (uint8_t)(Math::Clamp01(layers[k][i])*255.0f + 0.5f);
    }

    auto texture = mmake<Texture>();
    texture->Create(Vec2I(width, height), (Byte*)data.data(), TextureFormat::R8G8B8A8);
    SceneLighting::SetGroundPaint(TextureRef(texture), low - Vec2F(texel, texel)*0.5f,
                                  Vec2F(texel*(float)width, texel*(float)height));
}

void Castle::DumpTerrain(const Vector<float>& yards) const
{
    const char* folder = getenv("CC_TERRAIN_DUMP");
    if (!folder || !*folder)
        return;

    static int dumps = 0;
    String path = String(folder) + "/terrain_" + String(++dumps) + ".bin";
    FILE* file = fopen(path.Data(), "wb");
    if (!file)
        return;

    int header[4] = { mTerrainColumns, mTerrainRows, mParts.Count(), mTerrain };
    float place[7] = { terrainCell, mTerrainCorner.x, mTerrainCorner.y, mOrigin.x, mOrigin.y, mOrigin.z, waterLevel };
    fwrite(header, sizeof(header), 1, file);
    fwrite(place, sizeof(place), 1, file);
    fwrite(mHeights.Data(), sizeof(float), (size_t)mHeights.Count(), file);
    fwrite(yards.Data(), sizeof(float), (size_t)yards.Count(), file);
    for (auto& part : mParts)
    {
        float rect[5] = { part.min.x, part.min.y, part.max.x, part.max.y, part.base };
        fwrite(rect, sizeof(rect), 1, file);
    }

    fclose(file);
    o2Debug.Log(String("Castle: the ground dumped to ") + path);
}
