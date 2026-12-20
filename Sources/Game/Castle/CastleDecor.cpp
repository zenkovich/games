#include "o2/stdafx.h"
#include "Castle.h"

#include "Castle/CastleDetail.h"
#include "Castle/TerrainShape.h"
#include "Physics/PhysicsUtils.h"
#include "Render/ModelBake.h"
#include "Render/SceneLighting.h"
#include "Render/Scenery.h"
#include "Render/TwoSided.h"
#include "Render/WorldLook.h"
#include "o2/Utils/Debug/Debug.h"

#include <algorithm>
#include <cmath>
#include <map>

using namespace CastleDetail;

namespace
{
    SceneLighting::PropsTile DecorTile(const CastleDecor& kind, int color)
    {
        using Tile = SceneLighting::PropsTile;
        bool stony = kind.place == CastleDecor::Place::Rock || kind.place == CastleDecor::Place::Cliff;
        switch (color)
        {
            case 0: return Tile::Bark;
            case 1: case 2: case 3: case 6: return kind.needles && !stony ? Tile::Needles : Tile::Leaves;
            case 4: case 5: return kind.place == CastleDecor::Place::Cliff ? Tile::Cliff : Tile::Rock;
            default: return Tile::Soil;
        }
    }
}

void Castle::BuildDecor()
{
    if (decor.IsEmpty() || mParts.IsEmpty() || decorPalette.IsEmpty())
        return;

    UInt state = (UInt)seed*2654435761u + 977u;
    auto random = [&]()
    {
        state = state*1664525u + 1013904223u;
        return (float)((state >> 8) & 0xFFFF)/65535.0f;
    };

    const int places = 6;
    Vector<int> kinds[places];
    float weights[places] = { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f };
    for (int i = 0; i < decor.Count(); i++)
    {
        if (!decor[i].model || decor[i].era > WorldLook::GetEra())
            continue;

        int place = (int)decor[i].place;
        kinds[place].Add(i);
        weights[place] += Math::Max(decor[i].weight, 0.01f);
    }

    auto pick = [&](CastleDecor::Place place)
    {
        int index = (int)place;
        float roll = random()*weights[index];
        for (int kind : kinds[index])
        {
            roll -= Math::Max(decor[kind].weight, 0.01f);
            if (roll <= 0.0f)
                return kind;
        }

        return kinds[index].IsEmpty() ? -1 : kinds[index].Last();
    };

    struct Instance
    {
        int   kind;
        Vec3F position;
        float yaw;
        Vec3F scale;
        bool  caster;
    };

    std::vector<Instance> instances;

    float fieldX0 = 1e9f, fieldX1 = -1e9f, fieldY0 = 1e9f, fieldY1 = -1e9f;
    for (auto& stage : mParts)
    {
        fieldX0 = Math::Min(fieldX0, stage.zoneMin.x);
        fieldX1 = Math::Max(fieldX1, stage.zoneMax.x);
        fieldY0 = Math::Min(fieldY0, stage.min.y);
        fieldY1 = Math::Max(fieldY1, stage.max.y);
    }

    float centerX = (fieldX0 + fieldX1)*0.5f;

    // The shots fly over the width of the site and the field before it, up to its back: nothing there that stops them
    auto inFire = [&](float x, float y)
    {
        float lx = x - mOrigin.x, ly = y - mOrigin.y;
        return lx > mSiteX0 - 350.0f && lx < mSiteX1 + 350.0f && ly < mSiteY1 - 150.0f && ly > mSiteY0 - 7000.0f;
    };

    // A rock jutting out of a slope, from below its foot up past its brow, a little wider or taller, turned downhill
    auto outcrop = [&](const Vec2F& at, const Vec2F& down, float bottom, float top, bool caster)
    {
        float height = (top - bottom)*(1.0f + 0.25f*random());
        if (inFire(at.x, at.y))
            return;

        Instance instance;
        instance.kind = pick(CastleDecor::Place::Cliff);
        instance.position = Vec3F(at.x, at.y, bottom);
        instance.yaw = std::atan2(down.x, -down.y) + (random() - 0.5f)*1.2f;
        instance.scale = Vec3F(height*(0.9f + 0.5f*random()), height*(0.9f + 0.4f*random()), height);
        instance.caster = caster;
        instances.push_back(instance);
    };

    // Rocks on really steep slopes of the raised ground, in groups; not before the battery, where shots fly over
    int outcrops = 0;
    const int maxOutcrops = 150;
    for (int s = 0; s < mParts.Count() && !kinds[(int)CastleDecor::Place::Cliff].IsEmpty() &&
                    outcrops < maxOutcrops; s++)
    {
        const Stage& stage = mParts[s];
        if (stage.base < cliffRise || stage.across)
            continue;

        float reach = TerrainShape::RiseReach() + terrainSlope*2.0f;
        float step = Math::Clamp(stage.base*1.3f, 320.0f, 520.0f);
        for (float y = stage.min.y - reach; y <= stage.max.y + reach; y += step)
        {
            for (float x = stage.min.x - reach; x <= stage.max.x + reach; x += step)
            {
                float px = mOrigin.x + x + (random() - 0.5f)*step*0.8f;
                float py = mOrigin.y + y + (random() - 0.5f)*step*0.8f;
                bool ahead = py - mOrigin.y < stage.min.y && px - mOrigin.x > stage.min.x - 300.0f &&
                             px - mOrigin.x < stage.max.x + 300.0f;
                if (ahead || TerrainShape::Fbm(px/1400.0f, py/1400.0f, seed + 93, 2) < -0.15f ||
                    outcrops >= maxOutcrops)
                    continue;

                float yard = 0.0f, clear = 0.0f;
                TerrainProfile(px - mOrigin.x, py - mOrigin.y, yard, clear);
                if (yard > 0.2f)
                    continue;

                float gx = GetGroundHeight(px + 80.0f, py) - GetGroundHeight(px - 80.0f, py);
                float gy = GetGroundHeight(px, py + 80.0f) - GetGroundHeight(px, py - 80.0f);
                if (std::sqrt(gx*gx + gy*gy)/160.0f < 0.75f)
                    continue;

                Vec2F down = Vec2F(-gx, -gy).Normalized();
                float bottom = GetGroundHeight(px + down.x*120.0f, py + down.y*120.0f) - 20.0f;
                float top = GetGroundHeight(px - down.x*90.0f, py - down.y*90.0f) + 10.0f + 30.0f*random();
                if (top - bottom < 50.0f)
                    continue;

                outcrop(Vec2F(px, py), down, bottom, top, true);
                outcrops++;
            }
        }
    }

    // Life of the site: dressing at the walls, plants along walls and fences, grass along the ways; none stops a shot
    {
        using Role = CastleArchitect::Role;
        bool canDress = !kinds[(int)CastleDecor::Place::Dressing].IsEmpty();
        bool canPlant = !kinds[(int)CastleDecor::Place::Plant].IsEmpty();
        int dressed = 0, planted = 0;
        const int maxDressed = 80, maxPlanted = 200;
        float dry = waterLevel + mOrigin.z + 10.0f;

        auto put = [&](CastleDecor::Place place, const Vec2F& at, float sizeScale, float yaw = -1.0f)
        {
            int kindIndex = pick(place);
            if (kindIndex < 0)
                return;

            const CastleDecor& kind = decor[kindIndex];
            float size = Math::Lerp(kind.sizeMin, kind.sizeMax, random())*sizeScale;
            Instance instance;
            instance.kind = kindIndex;
            instance.position = Vec3F(at.x, at.y, GetGroundHeight(at.x, at.y) - size*0.03f);
            instance.yaw = yaw >= 0.0f ? yaw : random()*Math::PI()*2.0f;
            instance.scale = Vec3F(size, size, size);
            instance.caster = place == CastleDecor::Place::Dressing;
            instances.push_back(instance);
        };

        auto onWay = [&](const Vec2F& at, float margin)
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
        };

        Vec2F siteCenter(mOrigin.x + (mSiteX0 + mSiteX1)*0.5f, mOrigin.y + (mSiteY0 + mSiteY1)*0.5f);
        for (int i = 0; i < mParts.Count() && (canDress || canPlant); i++)
        {
            const Stage& part = mParts[i];
            if (part.across)
                continue;

            Role role = i < mBlueprint.parts.Count() ? (Role)mBlueprint.parts[i].role : Role::Free;
            bool framing = role == Role::Enclosure || role == Role::InnerEnclosure;
            bool line = role == Role::Outer || role == Role::Gate || role == Role::Flank || role == Role::Inner ||
                        role == Role::InnerFlank;
            bool building = !framing && !line;

            Vec2F lo(mOrigin.x + part.min.x, mOrigin.y + part.min.y);
            Vec2F hi(mOrigin.x + part.max.x, mOrigin.y + part.max.y);
            Vec2F size = hi - lo;
            float perimeter = 2.0f*(size.x + size.y);
            int count = Math::Max(1, (int)(perimeter/(building ? 130.0f : 210.0f)));
            for (int k = 0; k < count; k++)
            {
                // A point along the edge of its footprint and the way out of it there
                float along = ((float)k + random()*0.8f)/(float)count*perimeter;
                Vec2F at, out;
                if (along < size.x) { at = Vec2F(lo.x + along, lo.y); out = Vec2F(0.0f, -1.0f); }
                else if (along < size.x + size.y) { at = Vec2F(hi.x, lo.y + along - size.x); out = Vec2F(1.0f, 0.0f); }
                else if (along < size.x*2.0f + size.y)
                {
                    at = Vec2F(hi.x - (along - size.x - size.y), hi.y); out = Vec2F(0.0f, 1.0f);
                }
                else { at = Vec2F(lo.x, hi.y - (along - size.x*2.0f - size.y)); out = Vec2F(-1.0f, 0.0f); }

                // A thin wall has two sides to grow along
                if (!building && random() < 0.5f)
                {
                    at -= out*(out.x != 0.0f ? size.x : size.y);
                    out = out*-1.0f;
                }

                Vec2F p = at + out*((building ? 30.0f : 25.0f) + random()*65.0f);
                if (onWay(p, 25.0f) || GetGroundHeight(p.x, p.y) < dry)
                    continue;

                bool inward = (siteCenter - at).Dot(out) > 0.0f;
                bool dress = canDress && dressed < maxDressed &&
                             (building ? random() < 0.5f : inward && random() < 0.2f);
                if (dress)
                {
                    // Things stand square to the wall they are put by, a little off
                    auto squareToWall = [&]()
                    {
                        float yaw = std::atan2(out.y, out.x) + Math::PI()*0.5f*(float)(int)(random()*4.0f) +
                            (random() - 0.5f)*0.3f;
                        return std::fmod(yaw + Math::PI()*4.0f, Math::PI()*2.0f);
                    };

                    put(CastleDecor::Place::Dressing, p, 1.0f, squareToWall());
                    dressed++;
                    if (random() < 0.45f)
                    {
                        Vec2F next = p + Vec2F(-out.y, out.x)*
                                         ((random() < 0.5f ? -1.0f : 1.0f)*(70.0f + 40.0f*random()));
                        if (!onWay(next, 25.0f))
                        {
                            put(CastleDecor::Place::Dressing, next, 0.85f, squareToWall());
                            dressed++;
                        }
                    }
                }
                else if (canPlant && planted < maxPlanted && random() < 0.85f)
                {
                    put(CastleDecor::Place::Plant, p, 1.0f);
                    planted++;
                    if (random() < 0.5f)
                    {
                        put(CastleDecor::Place::Plant, p + Vec2F(random() - 0.5f, random() - 0.5f)*80.0f, 0.75f);
                        planted++;
                    }
                }
            }
        }

        // Grass and flowers along the edges of the road and the paths, thicker near the site
        for (size_t w = 0; w < mGroundWays.size() && canPlant; w++)
        {
            const auto& way = mGroundWays[w];
            float wayWidth = mGroundWayWidths[w];
            float walked = 0.0f, next = 60.0f;
            for (size_t k = 1; k < way.size() && planted < maxPlanted; k++)
            {
                Vec2F step = way[k] - way[k - 1];
                walked += step.Length();
                if (walked < next)
                    continue;

                float far = Math::Max(0.0f, mOrigin.y + mSiteY0 - way[k].y);
                next = walked + 90.0f + far*0.08f + random()*60.0f;
                Vec2F side = Vec2F(-step.y, step.x).Normalized();
                for (float sign : { -1.0f, 1.0f })
                {
                    if (random() < 0.45f)
                        continue;

                    Vec2F p = way[k] + side*sign*(wayWidth*0.5f + 10.0f + random()*55.0f);
                    if (onWay(p, 5.0f) || GetGroundHeight(p.x, p.y) < dry)
                        continue;

                    put(CastleDecor::Place::Plant, p, 0.8f + 0.4f*random());
                    planted++;
                }
            }
        }
    }

    // Woods, boulders and bushes on a jittered grid; the field and the water are left free
    auto scatter = [&](CastleDecor::Place place, float spacing, float density, float clearFrom, float clearTo,
                       float clump)
    {
        if (kinds[(int)place].IsEmpty() || density <= 0.01f)
            return;

        float step = spacing/std::sqrt(Math::Clamp(density, 0.05f, 4.0f));
        for (float y = fieldY0 - 4500.0f; y <= fieldY1 + decorReach; y += step)
        {
            for (float x = centerX - decorReach; x <= centerX + decorReach; x += step)
            {
                float px = x + (random() - 0.5f)*step*0.9f;
                float py = y + (random() - 0.5f)*step*0.9f;
                float yard = 0.0f, clear = 0.0f;
                float height = mOrigin.z + TerrainProfile(px - mOrigin.x, py - mOrigin.y, yard, clear);
                if (clear < clearFrom || clear > clearTo || yard > 0.3f || height < waterLevel + mOrigin.z + 25.0f)
                    continue;

                if (place != CastleDecor::Place::Bush && inFire(px, py))
                    continue;

                if (clump > 0.0f && ValueNoise(px/1800.0f, py/1800.0f, seed + 11 + (int)place) < clump)
                    continue;

                const CastleDecor& kind = decor[pick(place)];
                int kindIndex = (int)(&kind - decor.Data());
                float size = Math::Lerp(kind.sizeMin, kind.sizeMax, random());

                Instance instance;
                instance.kind = kindIndex;
                instance.position = Vec3F(px, py, GetGroundHeight(px, py) - size*0.04f);
                instance.yaw = random()*Math::PI()*2.0f;
                instance.scale = Vec3F(size*(0.85f + 0.3f*random()), size*(0.85f + 0.3f*random()),
                                       size*(0.9f + 0.25f*random()));
                instance.caster = place == CastleDecor::Place::Rock && clear < 0.6f;
                instances.push_back(instance);
            }
        }
    };

    float density = Math::Clamp(decorDensity, 0.0f, 2.0f);
    scatter(CastleDecor::Place::Forest, treeSpacing, density*mTrees, 0.0f, 0.12f, 0.42f);
    scatter(CastleDecor::Place::Bush, treeSpacing*1.6f, density*mTrees, 0.12f, 0.55f, 0.35f);
    scatter(CastleDecor::Place::Rock, rockSpacing, density*mRocks, 0.0f, 0.75f, 0.0f);

    auto fieldDistance = [&](float x, float y)
    {
        float dx = Math::Max(Math::Max(fieldX0 - x, x - fieldX1), 0.0f);
        float dy = Math::Max(Math::Max(fieldY0 - y, y - fieldY1), 0.0f);
        return std::sqrt(dx*dx + dy*dy);
    };

    float waterTop = waterLevel + mOrigin.z + 25.0f;
    float rocky = Math::Clamp(density*mRocks, 0.2f, 4.0f);

    // Outcrops where the land is steep away from the field: a block from slope foot to brow, in a few clusters
    if (!kinds[(int)CastleDecor::Place::Cliff].IsEmpty())
    {
        float step = 520.0f/std::sqrt(rocky);
        for (float y = fieldY0 - 4500.0f; y <= fieldY1 + decorReach; y += step)
        {
            for (float x = centerX - decorReach; x <= centerX + decorReach; x += step)
            {
                float px = x + (random() - 0.5f)*step*0.8f;
                float py = y + (random() - 0.5f)*step*0.8f;
                if (ValueNoise(px/1600.0f, py/1600.0f, seed + 91) < 0.4f || outcrops >= maxOutcrops + 20)
                    continue;

                float yard = 0.0f, clear = 0.0f;
                TerrainProfile(px - mOrigin.x, py - mOrigin.y, yard, clear);
                if (clear > 0.5f || yard > 0.1f)
                    continue;

                float gx = GetGroundHeight(px + 80.0f, py) - GetGroundHeight(px - 80.0f, py);
                float gy = GetGroundHeight(px, py + 80.0f) - GetGroundHeight(px, py - 80.0f);
                if (std::sqrt(gx*gx + gy*gy)/160.0f < 0.55f)
                    continue;

                Vec2F down = Vec2F(-gx, -gy).Normalized();
                float bottom = GetGroundHeight(px + down.x*140.0f, py + down.y*140.0f) - 25.0f;
                float top = GetGroundHeight(px - down.x*60.0f, py - down.y*60.0f) + 15.0f + 45.0f*random();
                if (top - bottom < 60.0f || bottom < waterTop)
                    continue;

                outcrop(Vec2F(px, py), down, bottom, Math::Min(top, bottom + 420.0f), fieldDistance(px, py) < 1500.0f);
                outcrops++;
            }
        }
    }

    // Boulders lie in groups: a big one with a few smaller round it, on the slopes and at the edges of the field
    if (!kinds[(int)CastleDecor::Place::Rock].IsEmpty())
    {
        float step = 2000.0f/std::sqrt(rocky);
        for (float y = fieldY0 - 4500.0f; y <= fieldY1 + decorReach; y += step)
        {
            for (float x = centerX - decorReach; x <= centerX + decorReach; x += step)
            {
                float cx = x + (random() - 0.5f)*step*0.8f;
                float cy = y + (random() - 0.5f)*step*0.8f;
                if (ValueNoise(cx/2000.0f, cy/2000.0f, seed + 97) < 0.35f)
                    continue;

                int count = 2 + (int)(random()*4.0f);
                for (int k = 0; k < count; k++)
                {
                    float angle = random()*Math::PI()*2.0f;
                    float out = k == 0 ? 0.0f : 120.0f + random()*300.0f;
                    float px = cx + std::cos(angle)*out;
                    float py = cy + std::sin(angle)*out;
                    float yard = 0.0f, clear = 0.0f;
                    TerrainProfile(px - mOrigin.x, py - mOrigin.y, yard, clear);
                    float ground = GetGroundHeight(px, py);
                    if (clear > 0.75f || yard > 0.3f || ground < waterTop || inFire(px, py))
                        continue;

                    const CastleDecor& kind = decor[pick(CastleDecor::Place::Rock)];
                    float size = k == 0 ? Math::Lerp(kind.sizeMin, kind.sizeMax, 0.7f + 0.3f*random()) :
                        Math::Lerp(kind.sizeMin, kind.sizeMax, 0.6f*random())*0.8f;

                    Instance instance;
                    instance.kind = (int)(&kind - decor.Data());
                    instance.position = Vec3F(px, py, ground - size*0.12f);
                    instance.yaw = random()*Math::PI()*2.0f;
                    instance.scale = Vec3F(size*(0.85f + 0.3f*random()), size*(0.85f + 0.3f*random()),
                                           size*(0.75f + 0.3f*random()));
                    instance.caster = clear < 0.6f;
                    instances.push_back(instance);
                }
            }
        }
    }

    // A budget of vertices: past it the plants go first, then the farthest rocks, bushes and woods
    {
        auto estimate = [&](const Instance& instance)
        {
            const CastleDecor& kind = decor[instance.kind];
            float distance = fieldDistance(instance.position.x, instance.position.y);
            const Mesh3DAsset* model = kind.model.Get();
            if (distance > decorLodFar && kind.lod2)
                model = kind.lod2.Get();
            else if (distance > decorLodNear && kind.lod1)
                model = kind.lod1.Get();

            return model ? (kind.textured ? model->vertices.Count() : model->indices.Count()) : 0;
        };

        // The dressing of the yards is not baked: it becomes loose props the shots move and break
        mPendingProps.clear();
        instances.erase(std::remove_if(instances.begin(), instances.end(), [&](const Instance& instance)
        {
            const CastleDecor& kind = decor[instance.kind];
            if (kind.place != CastleDecor::Place::Dressing || !kind.model)
                return false;

            PendingProp prop;
            prop.model = kind.model.Get();
            prop.position = instance.position;
            prop.yaw = instance.yaw;
            prop.scale = instance.scale;
            mPendingProps.push_back(prop);
            return true;
        }), instances.end());

        auto rank = [&](const Instance& instance)
        {
            switch (decor[instance.kind].place)
            {
                case CastleDecor::Place::Plant: return 0;
                case CastleDecor::Place::Rock: return 1;
                case CastleDecor::Place::Bush: return 2;
                case CastleDecor::Place::Forest: return 3;
                default: return 9;
            }
        };

        long total = 0;
        for (auto& instance : instances)
            total += estimate(instance);

        if (total > decorVertexBudget)
        {
            std::vector<size_t> order(instances.size());
            for (size_t i = 0; i < order.size(); i++)
                order[i] = i;

            std::stable_sort(order.begin(), order.end(), [&](size_t a, size_t b)
            {
                if (rank(instances[a]) != rank(instances[b]))
                    return rank(instances[a]) < rank(instances[b]);

                return fieldDistance(instances[a].position.x, instances[a].position.y) >
                       fieldDistance(instances[b].position.x, instances[b].position.y);
            });

            std::vector<bool> dropped(instances.size(), false);
            for (size_t i : order)
            {
                if (total <= decorVertexBudget || rank(instances[i]) > 3)
                    break;

                dropped[i] = true;
                total -= estimate(instances[i]);
            }

            std::vector<Instance> kept;
            for (size_t i = 0; i < instances.size(); i++)
            {
                if (!dropped[i])
                    kept.push_back(instances[i]);
            }

            instances.swap(kept);
        }
    }

    // Baked by patches of the land, the casters first: a patch out of the camera's view is not drawn
    const float patch = 3000.0f;
    auto patchOf = [&](const Instance& instance)
    {
        return (int)std::floor(instance.position.x/patch)*4096 + (int)std::floor(instance.position.y/patch);
    };

    // In a patch the nearer to the camera first (it looks along the road, to +y): what they hide is not shaded
    std::stable_sort(instances.begin(), instances.end(), [&](const Instance& a, const Instance& b)
    {
        if (a.caster != b.caster)
            return a.caster;

        if (patchOf(a) != patchOf(b))
            return patchOf(a) < patchOf(b);

        return a.position.y < b.position.y;
    });

    // Baking: the vertices of the models moved into the world, colored by the palette or painted by their own tiles
    const UInt meshVertices = 60000;
    std::vector<Vertex> vertices;
    std::vector<VertexIndex> bakedIndexes;
    float toPhysics = 1.0f/PhysicsUtils::Scale();
    mDecorCasters = 0;
    SceneLighting::MarkStillShadowsDirty();

    // The triangles of the leaves with holes go into meshes of their own: the rest is drawn without the cut-out
    auto flush = [&](bool casters)
    {
        if (vertices.empty())
            return;

        TwoSided::AddBackFaces(vertices, bakedIndexes, 0, [](const Vertex& vertex) { return &vertex.x; });

        std::vector<int> remap(vertices.size(), -1);
        for (bool cut : { false, true })
        {
            std::vector<VertexIndex> picked;
            for (size_t i = 0; i + 2 < bakedIndexes.size(); i += 3)
            {
                if (SceneLighting::IsCutPropsU(vertices[bakedIndexes[i]].tu) == cut)
                    picked.insert(picked.end(), bakedIndexes.begin() + i, bakedIndexes.begin() + i + 3);
            }

            if (picked.empty())
                continue;

            std::fill(remap.begin(), remap.end(), -1);
            std::vector<Vertex> used;
            for (auto& index : picked)
            {
                if (remap[index] < 0)
                {
                    remap[index] = (int)used.size();
                    used.push_back(vertices[index]);
                }

                index = (VertexIndex)remap[index];
            }

            AABB bounds(Vec3F(used[0].x, used[0].y, used[0].z), Vec3F(used[0].x, used[0].y, used[0].z));
            for (auto& vertex : used)
            {
                bounds.min = Vec3F(Math::Min(bounds.min.x, vertex.x), Math::Min(bounds.min.y, vertex.y),
                                   Math::Min(bounds.min.z, vertex.z));
                bounds.max = Vec3F(Math::Max(bounds.max.x, vertex.x), Math::Max(bounds.max.y, vertex.y),
                                   Math::Max(bounds.max.z, vertex.z));
            }

            auto mesh = mmake<Mesh>(TextureRef(), (UInt)used.size(), (UInt)(picked.size()/3));
            std::copy(used.begin(), used.end(), mesh->GetVertices<Vertex>());
            std::copy(picked.begin(), picked.end(), mesh->GetIndexes());
            mesh->vertexCount = (UInt)used.size();
            mesh->polyCount = (UInt)(picked.size()/3);
            mesh->SetPersistent(true);
            mDecorMeshes.Add(mesh);
            mDecorBounds.Add(bounds);
            mDecorCut.Add(cut ? 1 : 0);
        }

        if (casters)
            mDecorCasters = mDecorMeshes.Count();

        vertices.clear();
        bakedIndexes.clear();
    };

    // The facets of the low poly models are shaded smooth and soft
    std::map<int, Vector<Vec3F>> smoothNormals;

    bool castersOpen = true;
    int openPatch = instances.empty() ? 0 : patchOf(instances[0]);
    for (auto& instance : instances)
    {
        if (castersOpen && !instance.caster)
        {
            flush(true);
            castersOpen = false;
            openPatch = patchOf(instance);
        }

        if (!castersOpen && patchOf(instance) != openPatch)
        {
            flush(false);
            openPatch = patchOf(instance);
        }

        const CastleDecor& kind = decor[instance.kind];

        // An imported model has lighter ones for the distance
        const Mesh3DAsset* model = kind.model.Get();
        float distance = fieldDistance(instance.position.x, instance.position.y);
        if (distance > decorLodFar && kind.lod2)
            model = kind.lod2.Get();
        else if (distance > decorLodNear && kind.lod1)
            model = kind.lod1.Get();

        const auto& points = model->vertices;
        if (kind.textured)
        {
            BakeTextured(*model, instance.position, instance.yaw, instance.scale, 0.9f + 0.2f*random(), vertices,
                         bakedIndexes, meshVertices, [&]() { flush(castersOpen); });
            continue;
        }

        auto smoothed = smoothNormals.find(instance.kind);
        if (smoothed == smoothNormals.end())
            smoothed = smoothNormals.emplace(instance.kind, SmoothNormals(points, model->normals, model->indices,
                                                                          kind.place == CastleDecor::Place::Forest ||
                                                                          kind.place == CastleDecor::Place::Bush ?
                                                                          80.0f : 42.0f)).first;

        const auto& normals = smoothed->second;
        const auto& uvs = model->uvs;
        const auto& indices = model->indices;
        if (points.IsEmpty() || indices.IsEmpty())
            continue;

        if (vertices.size() + (size_t)indices.Count() > meshVertices)
            flush(castersOpen);

        float tint = 0.86f + 0.24f*random();
        float c = std::cos(instance.yaw);
        float sn = std::sin(instance.yaw);
        Vec3F scale = instance.scale;

        auto place = [&](const Vec3F& local)
        {
            Vec3F scaled(local.x*scale.x, local.y*scale.y, local.z*scale.z);
            return instance.position + Vec3F(scaled.x*c - scaled.y*sn, scaled.x*sn + scaled.y*c, scaled.z);
        };

        // Painted with the props atlas: tile by palette color, laid flat per triangle along its main axis
        float reach = Math::Max(Math::Max(scale.x, scale.y), scale.z);
        for (int k = 0; k + 2 < indices.Count(); k += 3)
        {
            int triangle[3] = { (int)indices[k], (int)indices[k + 1], (int)indices[k + 2] };
            if (triangle[0] < 0 || triangle[0] >= points.Count() || triangle[1] < 0 || triangle[1] >= points.Count() ||
                triangle[2] < 0 || triangle[2] >= points.Count())
            {
                continue;
            }

            Vec3F corners[3] = { place(points[triangle[0]]), place(points[triangle[1]]), place(points[triangle[2]]) };
            Vec3F face = (corners[1] - corners[0]).Cross(corners[2] - corners[0]);
            int axis = Math::Abs(face.z) >= Math::Max(Math::Abs(face.x), Math::Abs(face.y)) ? 2 :
                (Math::Abs(face.x) >= Math::Abs(face.y) ? 0 : 1);

            float u = triangle[0] < uvs.Count() ? uvs[triangle[0]].x : 0.5f;
            int color = Math::Clamp((int)(u*(float)decorPalette.Count()), 0, decorPalette.Count() - 1);
            SceneLighting::PropsTile tile = DecorTile(kind, color);
            using Tile = SceneLighting::PropsTile;
            float tileSize = tile == Tile::Cliff ? 260.0f : tile == Tile::Rock ? 150.0f : tile == Tile::Bark ? 70.0f :
                tile == Tile::Needles ? 170.0f : 150.0f;

            for (int corner = 0; corner < 3; corner++)
            {
                int index = triangle[corner];
                Vec3F normal = index < normals.Count() ? normals[index] : Vec3F(0.0f, 0.0f, 1.0f);
                normal = Vec3F(normal.x/scale.x, normal.y/scale.y, normal.z/scale.z).Normalized();
                normal = Vec3F(normal.x*c - normal.y*sn, normal.x*sn + normal.y*c, normal.z);

                Vec3F local = corners[corner] - instance.position + Vec3F(reach, reach, 0.0f);
                float across = axis == 0 ? local.y : local.x;
                float along = axis == 2 ? local.y : reach*2.0f - local.z;

                Vertex vertex(corners[corner].x, corners[corner].y, corners[corner].z,
                              CastleGeometry::Shade(decorPalette[color], tint).ABGR(),
                              SceneLighting::PropsU(tile, across/tileSize), along/tileSize);
                vertex.nx = normal.x;
                vertex.ny = normal.y;
                vertex.nz = normal.z;

                bakedIndexes.push_back((VertexIndex)vertices.size());
                vertices.push_back(vertex);
            }
        }

        // What stands by the field stops the shots and the pieces: a hull around the model
        Vec3F distanceToField(Math::Max(Math::Max(fieldX0 - instance.position.x, instance.position.x - fieldX1), 0.0f),
                              Math::Max(Math::Max(fieldY0 - instance.position.y, instance.position.y - fieldY1), 0.0f),
                              0.0f);
        if (kind.collide && distanceToField.Length() < 2500.0f)
        {
            std::vector<b3Vec3> hullPoints;
            int stride = Math::Max(1, points.Count()/48);
            for (int k = 0; k < points.Count(); k += stride)
            {
                Vec3F point = place(points[k]);
                hullPoints.push_back(b3Vec3{ point.x*toPhysics, point.y*toPhysics, point.z*toPhysics });
            }

            if (b3HullData* hull = b3CreateHull(hullPoints.data(), (int)hullPoints.size(), (int)hullPoints.size()))
            {
                b3BodyDef bodyDef = b3DefaultBodyDef();
                bodyDef.type = b3_staticBody;
                b3BodyId body = b3CreateBody(o2Physics3D.GetWorldId(), &bodyDef);
                b3ShapeDef shapeDef = b3DefaultShapeDef();
                shapeDef.baseMaterial.friction = 0.8f;
                b3CreateHullShape(body, &shapeDef, hull);
                b3DestroyHull(hull);
                mDecorBodies.push_back(body);
            }
        }
    }

    flush(castersOpen);

    int counts[places] = { 0, 0, 0, 0, 0, 0 };
    for (auto& instance : instances)
        counts[(int)decor[instance.kind].place]++;

    int vertexCount = 0;
    for (auto& mesh : mDecorMeshes)
        vertexCount += (int)mesh->vertexCount;

    o2Debug.Log(String("Castle: decor ") + String((int)instances.size()) + " - trees " + String(counts[0]) +
                ", rocks " +
                String(counts[1]) + ", cliffs " + String(counts[2]) + ", bushes " + String(counts[3]) +
                ", dressing " + String(counts[4]) + ", plants " + String(counts[5]) + "; vertices " +
                String(vertexCount) + ", meshes " + String(mDecorMeshes.Count()) + " (casting " +
                String(mDecorCasters) + ")");
}

void Castle::BuildWater()
{
    SceneLighting::SetWater(mWater > 0, waterLevel + mOrigin.z);
    if (mWater <= 0 || mTerrainColumns < 2)
        return;

    // Water covers only ground cells: uv0 depth hits zero at the shore, uv1 is the deep one
    float z = waterLevel + mOrigin.z;
    float deepness = Math::Max(waterDepth*0.75f, 1.0f);
    Vec3F normal = Vec3F(mWater == 2 ? 0.35f : 0.0f, 0.0f, 1.0f).Normalized();

    std::vector<int> used((size_t)(mTerrainColumns*mTerrainRows), -1);
    std::vector<Vertex> vertices;
    std::vector<VertexIndex> indexes;
    auto vertexAt = [&](int column, int row)
    {
        int index = row*mTerrainColumns + column;
        if (used[(size_t)index] >= 0)
            return (VertexIndex)used[(size_t)index];

        Vertex vertex(mTerrainCorner.x + terrainCell*(float)column, mTerrainCorner.y + terrainCell*(float)row, z,
                      waterColor.ABGR(), z - mHeights[index], deepness);
        vertex.nx = normal.x;
        vertex.ny = normal.y;
        vertex.nz = normal.z;
        used[(size_t)index] = (int)vertices.size();
        vertices.push_back(vertex);
        return (VertexIndex)used[(size_t)index];
    };

    for (int row = 0; row + 1 < mTerrainRows; row++)
    {
        for (int column = 0; column + 1 < mTerrainColumns; column++)
        {
            const float* heights = mHeights.Data() + row*mTerrainColumns + column;
            float lowest = Math::Min(Math::Min(heights[0], heights[1]),
                                     Math::Min(heights[mTerrainColumns], heights[mTerrainColumns + 1]));
            if (lowest > z + 5.0f)
                continue;

            VertexIndex a = vertexAt(column, row), b = vertexAt(column + 1, row);
            VertexIndex c = vertexAt(column + 1, row + 1), d = vertexAt(column, row + 1);
            VertexIndex quad[6] = { a, b, c, a, c, d };
            indexes.insert(indexes.end(), quad, quad + 6);
        }
    }

    if (indexes.empty())
        return;

    mWaterMesh = mmake<Mesh>(TextureRef(), (UInt)vertices.size(), (UInt)(indexes.size()/3));
    Vertex* out = mWaterMesh->GetVertices<Vertex>();
    for (size_t i = 0; i < vertices.size(); i++)
        out[i] = vertices[i];

    VertexIndex* outIndexes = mWaterMesh->GetIndexes();
    for (size_t i = 0; i < indexes.size(); i++)
        outIndexes[i] = indexes[i];

    mWaterMesh->vertexCount = (UInt)vertices.size();
    mWaterMesh->polyCount = (UInt)(indexes.size()/3);
    mWaterMesh->SetPersistent(true);
}
