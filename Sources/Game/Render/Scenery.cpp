#include "o2/stdafx.h"
#include "Scenery.h"

#include "Debug/PerfMeter.h"
#include "Render/ModelBake.h"
#include "Render/SceneLighting.h"
#include "Render/SceneryShapes.h"
#include "Render/TwoSided.h"
#include "Render/WorldLook.h"
#include "o2/Utils/Debug/Debug.h"
#include "o2/Utils/System/Time/Time.h"

#include <cstring>
#include <cmath>
#include <map>
#include <vector>

using namespace SceneryShapes;

bool SceneryModel::operator==(const SceneryModel& other) const
{
    return model == other.model && role == other.role;
}

void Scenery::OnUpdate(float dt)
{
    PerfMeter::Scope perfScope("sceneryUpd");
    auto ground = castle.Get();
    if (ground && ground->IsBuilding())
        return;

    String signature = MakeSignature();
    if (signature != mSignature)
        Rebuild();
}

String Scenery::MakeSignature() const
{
    auto ground = castle.Get();
    Vec2F min, max;
    if (!ground || !ground->GetTerrainRect(min, max))
        return String();

    // A new level, the quality, the look of the leaves or the age of the houses change the land
    float first = ground->GetStagesCount() > 0 ? ground->GetStageFront(0) + ground->GetStageCenterX(0)*3.0f : 0.0f;
    const LookPreset& look = WorldLook::GetCurrent();
    return String(ground->seed) + ":" + String((int)min.x) + ":" + String((int)max.y) + ":" + String((int)first) + ":" +
        String(SceneLighting::GetQuality()) + ":" + look.name + ":" + String(WorldLook::GetEra());
}

String Scenery::MakeLevelKey() const
{
    auto ground = castle.Get();
    if (!ground)
        return String();

    float first = ground->GetStagesCount() > 0 ? ground->GetStageFront(0) + ground->GetStageCenterX(0)*3.0f : 0.0f;
    return String(ground->seed) + ":" + String((int)first);
}

int Scenery::GetPropsCount() const
{
    return mProps;
}

void Scenery::Rebuild()
{
    Timer timer;
    mSignature = MakeSignature();
    mMeshes.Clear();
    mMeshBounds.Clear();
    mMeshCut.Clear();
    mHorizon = nullptr;
    mCasters = 0;
    mProps = 0;
    mHouses = 0;
    mHasBounds = false;

    auto ground = castle.Get();
    Vec2F min, max;
    if (!ground || !ground->GetTerrainRect(min, max))
        return;

    String level = MakeLevelKey();
    mGiveLoose = level != mLooseLevel;
    if (mGiveLoose)
        ground->ClearSceneryProps();

    BuildHorizon(ground, min, max);
    BuildProps(ground, min, max);
    mLooseLevel = level;

    Vec2F center = (min + max)*0.5f;
    mBounds = AABB(Vec3F(center.x - horizonRadius - 2000.0f, center.y - horizonRadius - 2000.0f, -2000.0f),
                   Vec3F(center.x + horizonRadius + 2000.0f, center.y + horizonRadius + 2000.0f,
                         horizonHills*2.0f + 3000.0f));
    mHasBounds = true;
    SceneLighting::MarkShadowsDirty();
    SceneLighting::MarkStillShadowsDirty();

    UInt vertices = mHorizon ? mHorizon->vertexCount : 0, triangles = mHorizon ? mHorizon->polyCount : 0;
    for (auto& mesh : mMeshes)
    {
        vertices += mesh->vertexCount;
        triangles += mesh->polyCount;
    }

    o2Debug.LogStr(String("Scenery: props ") + String(mProps) + ", bridges " + String(mBridges) + ", houses " +
                   String(mHouses) + " at " + String((int)mHamlet.x) + "," +
                   String((int)mHamlet.y) + ", meshes " + String(mMeshes.Count()) + " (casting " +
                   String(mCasters) + "), vertices " + String((int)vertices) + ", triangles " + String((int)triangles) +
                   ", of the models " + mModelVertices + ", built in " +
                   String((int)(timer.GetDeltaTime()*1000.0f)) + " ms");
}

void Scenery::BuildHorizon(Castle* ground, const Vec2F& min, const Vec2F& max)
{
    const float steps[] = { -450.0f, 160.0f, 700.0f, 1500.0f, 2700.0f, 4400.0f, 6800.0f, 9800.0f, 13500.0f, 18000.0f,
                            23000.0f, 27000.0f };
    const int rings = (int)(sizeof(steps)/sizeof(steps[0]));
    int sides = Math::Clamp(horizonSides, 16, 400);

    Vec2F center = (min + max)*0.5f;
    Vec2F half = (max - min)*0.5f;
    float reach = Math::Max(horizonRadius, 6000.0f)/steps[rings - 1];
    float seed = (float)(ground->seed % 1000);

    // The level of the far land: the edge of the ground on the average
    float level = 0.0f;
    for (int k = 0; k < 64; k++)
    {
        float t = (float)k/64.0f;
        Vec2F p = k < 16 ? Vec2F(Math::Lerp(min.x, max.x, t*4.0f), min.y + 1.0f) :
                  k < 32 ? Vec2F(Math::Lerp(min.x, max.x, t*4.0f - 1.0f), max.y - 1.0f) :
                  k < 48 ? Vec2F(min.x + 1.0f, Math::Lerp(min.y, max.y, t*4.0f - 2.0f)) :
                           Vec2F(max.x - 1.0f, Math::Lerp(min.y, max.y, t*4.0f - 3.0f));
        level += ground->GetGroundHeight(p.x, p.y)/64.0f;
    }

    std::vector<Vec3F> points((size_t)(rings*sides));
    for (int r = 0; r < rings; r++)
    {
        float out = r < 3 ? steps[r] : steps[r]*reach;
        for (int k = 0; k < sides; k++)
        {
            float angle = 2.0f*Math::PI()*(float)k/(float)sides;
            Vec2F direction(std::cos(angle), std::sin(angle));

            // Where the ray from the middle leaves the rectangle grown by the step
            float tx = Math::Abs(direction.x) > 0.0001f ? (half.x + out)/Math::Abs(direction.x) : 1e9f;
            float ty = Math::Abs(direction.y) > 0.0001f ? (half.y + out)/Math::Abs(direction.y) : 1e9f;
            Vec2F onRect = center + direction*Math::Min(tx, ty);
            Vec2F onCircle = center + direction*(Math::Max(half.x, half.y) + out);
            Vec2F p = Math::Lerp(onRect, onCircle, RoundBlend(out));

            Vec2F edge(Math::Clamp(p.x, min.x + 1.0f, max.x - 1.0f), Math::Clamp(p.y, min.y + 1.0f, max.y - 1.0f));
            float edgeHeight = ground->GetGroundHeight(edge.x, edge.y);
            float height;
            if (r == 0)
                height = ground->GetGroundHeight(p.x, p.y) - 30.0f;
            else
            {
                float hills = Noise(p.x/5200.0f, p.y/5200.0f, seed)*0.65f +
                              Noise(p.x/2100.0f, p.y/2100.0f, seed + 9.0f)*0.35f;
                float rise = std::pow(Math::Clamp01((out - 600.0f)/(steps[rings - 1]*reach)), 0.8f);
                float far = level + (hills - 0.3f)*horizonHills*rise + rise*horizonHills*0.35f;
                height = Math::Lerp(edgeHeight - 8.0f, far, Math::Clamp01((out - 160.0f)/2600.0f));
            }

            points[(size_t)(r*sides + k)] = Vec3F(p.x, p.y, height);
        }
    }

    Builder b;
    Color4 grass(124, 190, 92, 255);
    Color4 rock(150, 142, 132, 255);
    for (int r = 0; r < rings; r++)
    {
        for (int k = 0; k < sides; k++)
        {
            const Vec3F& p = points[(size_t)(r*sides + k)];
            const Vec3F& left = points[(size_t)(r*sides + (k + sides - 1) % sides)];
            const Vec3F& right = points[(size_t)(r*sides + (k + 1) % sides)];
            const Vec3F& inner = points[(size_t)(Math::Max(r - 1, 0)*sides + k)];
            const Vec3F& outer = points[(size_t)(Math::Min(r + 1, rings - 1)*sides + k)];
            Vec3F normal = (right - left).Cross(outer - inner).Normalized();
            if (normal.z < 0.0f)
                normal = normal*-1.0f;

            float patches = Noise(p.x/1700.0f, p.y/1700.0f, 5.0f);
            Color4 color = Shade(grass, 0.9f + 0.2f*patches);
            color = Mix(color, rock, (0.86f - normal.z)*4.0f);
            b.Add(p, normal, color);
        }
    }

    for (int r = 0; r + 1 < rings; r++)
    {
        for (int k = 0; k < sides; k++)
        {
            UInt a = (UInt)(r*sides + k);
            UInt c = (UInt)(r*sides + (k + 1) % sides);
            b.Triangle(a, c, c + (UInt)sides);
            b.Triangle(a, c + (UInt)sides, a + (UInt)sides);
        }
    }

    if (!b.vertices.empty())
        mHorizon = b.MakeOne();
}

void Scenery::BuildProps(Castle* ground, const Vec2F& min, const Vec2F& max)
{
    Random random;
    random.state = (UInt)ground->seed*2246822519u + 3266489917u;
    const LookPreset& look = WorldLook::GetCurrent();
    int quality = SceneLighting::GetQuality();
    float share = Math::Clamp(density, 0.0f, 2.0f)*(quality == 0 ? 0.5f : 1.0f);

    // The stages with their prepared ground and the line of fire before them
    struct Area
    {
        float x0, y0, x1, y1;

        bool Has(float x, float y, float margin = 0.0f) const
        {
            return x > x0 - margin && x < x1 + margin && y > y0 - margin && y < y1 + margin;
        }

        float Distance(float x, float y) const
        {
            float dx = Math::Max(Math::Max(x0 - x, x - x1), 0.0f);
            float dy = Math::Max(Math::Max(y0 - y, y - y1), 0.0f);
            return std::sqrt(dx*dx + dy*dy);
        }
    };

    std::vector<Area> yards;
    Area zone = { 1e9f, 1e9f, -1e9f, -1e9f };
    for (int i = 0; i < ground->GetStagesCount(); i++)
    {
        float x = ground->GetStageCenterX(i);
        float half = ground->GetStageWidth(i)*0.5f;
        float front = ground->GetStageFront(i);
        float back = ground->GetStageBack(i);
        yards.push_back({ x - half - 420.0f, front - 420.0f, x + half + 420.0f, back + 420.0f });
        zone.x0 = Math::Min(zone.x0, x - half);
        zone.x1 = Math::Max(zone.x1, x + half);
        zone.y0 = Math::Min(zone.y0, front);
        zone.y1 = Math::Max(zone.y1, back);
    }

    if (yards.empty())
        return;

    float back = zone.y1;
    float front = zone.y0;
    zone = { zone.x0 - fieldMargin, front - fieldBack, zone.x1 + fieldMargin, back + 350.0f };

    Vec2F roadStart, roadGate, roadEnd;
    float roadWidth = SceneLighting::GetRoad(roadStart, roadGate, roadEnd);
    auto roadDistance = [&](float x, float y)
    {
        if (roadWidth <= 0.0f)
            return 1e9f;

        auto segment = [&](const Vec2F& a, const Vec2F& c)
        {
            Vec2F ab = c - a;
            float t = Math::Clamp01(((Vec2F(x, y) - a).Dot(ab))/Math::Max(ab.Dot(ab), 1.0f));
            return (Vec2F(x, y) - a - ab*t).Length();
        };

        return Math::Min(segment(roadStart, roadGate), segment(roadGate, roadEnd));
    };

    float waterLevel = -1e9f;
    if (!SceneLighting::GetWater(waterLevel))
        waterLevel = -1e9f;

    auto slope = [&](float x, float y)
    {
        float dx = ground->GetGroundHeight(x + 60.0f, y) - ground->GetGroundHeight(x - 60.0f, y);
        float dy = ground->GetGroundHeight(x, y + 60.0f) - ground->GetGroundHeight(x, y - 60.0f);
        return std::sqrt(dx*dx + dy*dy)/120.0f;
    };

    // The plots of the houses built: x, y and the radius
    std::vector<Vec3F> taken;

    // Free ground for a prop: on the grid, dry, not too steep, off the road, the yards, the line of fire and the houses
    auto isFree = [&](float x, float y, float keep, float steepest, bool inField)
    {
        if (x < min.x + 200.0f || x > max.x - 200.0f || y < min.y + 200.0f || y > max.y - 200.0f)
            return false;

        for (auto& plot : taken)
        {
            float dx = x - plot.x, dy = y - plot.y, reach = plot.z + Math::Max(keep, 0.0f);
            if (dx*dx + dy*dy < reach*reach)
                return false;
        }

        if (!inField && zone.Has(x, y, keep))
            return false;

        for (auto& yard : yards)
        {
            if (yard.Has(x, y, keep))
                return false;
        }

        if (roadDistance(x, y) < roadWidth*0.5f + 60.0f + keep)
            return false;

        if (ground->GetGroundHeight(x, y) < waterLevel + 30.0f)
            return false;

        return slope(x, y) <= steepest;
    };

    auto groundAt = [&](float x, float y, float sink) { return Vec3F(x, y, ground->GetGroundHeight(x, y) - sink); };

    Builder casters, props, small;
    Color4 leaves = look.foliage;
    Color4 leavesAlt = look.foliageAlt;
    Color4 needles = Mix(Color4(66, 118, 78, 255), look.foliage, 0.15f);

    // The imported models by their roles; a role without them keeps the props made here
    int modelEra = WorldLook::GetEra();
    auto pickModel = [&](const char* role) -> const SceneryModel*
    {
        float total = 0.0f;
        for (auto& item : models)
        {
            if (item.role == role && item.era <= modelEra && item.model)
                total += Math::Max(item.weight, 0.01f);
        }

        if (total <= 0.0f)
            return nullptr;

        float roll = random.Next()*total;
        const SceneryModel* last = nullptr;
        for (auto& item : models)
        {
            if (item.role != role || item.era > modelEra || !item.model)
                continue;

            last = &item;
            roll -= Math::Max(item.weight, 0.01f);
            if (roll <= 0.0f)
                return &item;
        }

        return last;
    };

    std::map<std::string, int> roleVertices;
    auto countModel = [&](const char* role, const Mesh3DAsset* asset)
    {
        roleVertices[role] += asset->vertices.Count();
    };

    // Stands the model of the role on the ground, any yaw, varied thickness; the lighter one far from the field
    auto placeModel = [&](Builder& b, const char* role, float x, float y, float sink, float sizeScale,
                          float yaw = -1.0f)
    {
        const SceneryModel* item = pickModel(role);
        if (!item)
            return false;

        float size = Math::Lerp(item->sizeMin, item->sizeMax, random.Next())*sizeScale;
        float wide = size*random.Range(0.9f, 1.1f);
        float distance = zone.Distance(x, y);
        const Mesh3DAsset* asset = distance > lodFar && item->lod2 ? item->lod2.Get() :
            distance > lodNear && item->lod1 ? item->lod1.Get() : item->model.Get();
        Vec3F at = groundAt(x, y, sink*size);
        float turn = yaw < 0.0f ? random.Range(0.0f, 2.0f*Math::PI()) : yaw;
        Vec3F scale(wide, wide*random.Range(0.92f, 1.08f), size);
        float shade = random.Range(0.9f, 1.08f);

        // Small farm things by the field are castle bodies kept for the level, so a quality rebuild leaves them out
        static const char* loose[] = { "crate", "farmcrate", "bag", "bucket", "bench", "dummy", "cart" };
        bool movable = distance < looseReach && std::any_of(std::begin(loose), std::end(loose),
                                                            [&](const char* name) { return strcmp(name, role) == 0; });
        if (movable)
        {
            if (!mGiveLoose || !ground->IsPropSpotFree(item->model.Get(), at, turn, scale))
                return true;

            if (ground->AddSceneryProp(item->model.Get(), at, turn, scale))
            {
                countModel(role, item->model.Get());
                return true;
            }
        }

        countModel(role, asset);
        b.Model(*asset, at, turn, scale, shade);
        return true;
    };

    // A model of the role placed at the point as it is given: turned, of the scale of the world along each axis
    auto placeScaled = [&](Builder& b, const char* role, const Vec3F& at, float yaw, float height, float length)
    {
        const SceneryModel* item = pickModel(role);
        if (!item)
            return false;

        float size = height > 0.0f ? height : Math::Lerp(item->sizeMin, item->sizeMax, random.Next());
        countModel(role, item->model.Get());
        b.Model(*item->model.Get(), at, yaw, Vec3F(length > 0.0f ? length : size, size, size),
                random.Range(0.92f, 1.06f));
        return true;
    };

    // A span of the imported fence along the yaw, its middle at the point; the model is 2.43 times as long as high
    auto fence = [&](const Vec3F& middle, float yaw, float length)
    {
        const SceneryModel* item = pickModel("fence");
        if (!item)
            return false;

        float height = Math::Lerp(item->sizeMin, item->sizeMax, random.Next());
        countModel("fence", item->model.Get());
        props.Model(*item->model.Get(), middle, yaw, Vec3F(length/2.43f, height, height), random.Range(0.92f, 1.06f));
        return true;
    };

    auto bush = [&](Builder& b, float x, float y, float size, const Color4& tone)
    {
        if (!placeModel(b, "bush", x, y, 0.04f, size/110.0f))
            Bush(b, Frame(groundAt(x, y, 8.0f), random.Range(0.0f, 2.0f*Math::PI()), size), random, tone);
    };

    auto rock = [&](Builder& b, float x, float y, float size)
    {
        if (!placeModel(b, "rock", x, y, 0.12f, size/120.0f))
            Rock(b, Frame(groundAt(x, y, 20.0f), random.Range(0.0f, 2.0f*Math::PI()), size), random);
    };

    auto tree = [&](Builder& b, float x, float y, float sizeScale)
    {
        if (placeModel(b, random.Next() < 0.5f ? "tree" : "pine", x, y, 0.01f, sizeScale))
        {
            b.Close(false);
            mProps++;
            return;
        }

        float roll = random.Next();
        float size = random.Range(380.0f, 560.0f)*sizeScale;
        Frame frame(groundAt(x, y, 6.0f), random.Range(0.0f, 2.0f*Math::PI()), size);
        Color4 tone = random.Next() < 0.5f ? leaves : leavesAlt;
        if (roll < 0.45f)
            RoundTree(b, frame, random, tone);
        else if (roll < 0.8f)
            Pine(b, Frame(frame.at, random.Range(0.0f, 2.0f*Math::PI()), size*1.15f), random, needles);
        else
            Poplar(b, Frame(frame.at, 0.0f, size*1.1f), random, Mix(tone, Color4(140, 170, 80, 255), 0.25f));

        b.Close(false);
        mProps++;
    };

    auto nearField = [&](float x, float y) { return zone.Distance(x, y) < 2600.0f; };

    // A hamlet of the chapter's age behind and beside the castle, off the line of fire; houses face its middle
    const float meter = 70.0f;
    int era = WorldLook::GetEra();
    HouseLook looks[4];
    EraHouses(era, random, looks);
    float middleX = (zone.x0 + zone.x1)*0.5f;
    Vec2F hamlet;
    bool hamletFound = false;
    for (int attempt = 0; attempt < 60 && !hamletFound; attempt++)
    {
        float side = random.Next() < 0.5f ? -1.0f : 1.0f;
        hamlet = Vec2F(middleX + side*random.Range(700.0f, 2300.0f), back + random.Range(1100.0f, 3200.0f));
        hamletFound = isFree(hamlet.x, hamlet.y, 750.0f, 0.15f, false);
    }

    if (hamletFound)
    {
        mHamlet = hamlet;
        struct Plan { int look; float halfX, halfY; };
        Plan plans[4] = { { 0, 4.2f, 3.0f }, { 1, 3.4f, 2.6f }, { 2, 5.2f, 3.6f }, { 3, 2.6f, 2.2f } };
        int houses = quality == 0 ? 2 : 3 + (random.Next() < 0.4f ? 1 : 0);
        float turn = random.Range(0.0f, 2.0f*Math::PI());
        Vec2F barn;
        bool barnBuilt = false;
        for (int k = 0; k < houses; k++)
        {
            const Plan& plan = plans[k];
            float radius = Vec2F(plan.halfX, plan.halfY).Length()*meter + 40.0f;
            for (int attempt = 0; attempt < 8; attempt++)
            {
                float angle = turn + (float)k*2.0f*Math::PI()/(float)houses + random.Range(-0.35f, 0.35f);
                Vec2F p = hamlet + Vec2F(std::cos(angle), std::sin(angle))*random.Range(480.0f, 680.0f);
                if (!isFree(p.x, p.y, radius, 0.22f, false))
                    continue;

                Vec2F toMiddle = (hamlet - p)/Math::Max((hamlet - p).Length(), 1.0f);
                float yaw = std::atan2(-toMiddle.x, toMiddle.y) + random.Range(-0.25f, 0.25f);
                Frame flat(Vec3F(p.x, p.y, 0.0f), yaw, meter);
                float high = -1e9f, low = 1e9f;
                for (int corner = 0; corner < 4; corner++)
                {
                    Vec3F at = flat.Point(Vec3F((corner & 1) ? plan.halfX : -plan.halfX,
                                                (corner & 2) ? plan.halfY : -plan.halfY, 0.0f));
                    float z = ground->GetGroundHeight(at.x, at.y);
                    high = Math::Max(high, z);
                    low = Math::Min(low, z);
                }

                Builder& b = nearField(p.x, p.y) ? casters : props;
                const char* roles[4] = { "house", "cottage", "barn", "shed" };
                if (era > 1 || !placeScaled(b, roles[plan.look], Vec3F(p.x, p.y, low - 8.0f), yaw, 0.0f, 0.0f))
                {
                    House(b, Frame(Vec3F(p.x, p.y, high - 3.0f), yaw, meter), random, plan.halfX, plan.halfY,
                          (high - low)/meter + 0.4f, looks[plan.look]);
                }

                // A tree in the garden behind it, a wood pile or barrels by its side
                Vec2F behind = p - toMiddle*(radius + 160.0f);
                if (random.Next() < 0.7f && isFree(behind.x, behind.y, 0.0f, 0.5f, false))
                    tree(b, behind.x, behind.y, 0.85f);

                Vec2F aside = p + Vec2F(toMiddle.y, -toMiddle.x)*(radius + 40.0f);
                if (plan.look != 2 && isFree(aside.x, aside.y, 0.0f, 0.4f, false))
                {
                    if (era == 0 || random.Next() < 0.5f)
                        WoodPile(b, Frame(groundAt(aside.x, aside.y, 4.0f), yaw, 110.0f));
                    // No barrels in the land: a barrel is the castle's powder keg, what to shoot at
                    else if (!placeModel(b, "bag", aside.x, aside.y, 0.0f, 1.0f, yaw))
                        placeModel(b, "crate", aside.x, aside.y, 0.0f, 1.0f, yaw);
                }

                b.Close(false);
                taken.push_back(Vec3F(p.x, p.y, radius));
                mProps++;
                mHouses++;
                if (plan.look == 2)
                {
                    barn = p + Vec2F(toMiddle.y, -toMiddle.x)*(radius + 170.0f);
                    barnBuilt = true;
                }
                break;
            }
        }

        // A market stall in the middle of the hamlet
        if (isFree(hamlet.x, hamlet.y, 140.0f, 0.3f, false))
        {
            Builder& b = nearField(hamlet.x, hamlet.y) ? casters : props;
            if (placeModel(b, "stall", hamlet.x, hamlet.y, 0.02f, 1.0f, turn))
                taken.push_back(Vec3F(hamlet.x, hamlet.y, 140.0f));
        }

        // The mill of the middle ages stands on its own a little way off, later a silo stands by the barn
        if (quality > 0)
        {
            Vec2F spot = barn;
            bool found = era > 0 && barnBuilt && isFree(spot.x, spot.y, 140.0f, 0.3f, false);
            for (int attempt = 0; attempt < 12 && !found && era == 0; attempt++)
            {
                float angle = random.Range(0.0f, 2.0f*Math::PI());
                spot = hamlet + Vec2F(std::cos(angle), std::sin(angle))*random.Range(1100.0f, 1500.0f);
                found = isFree(spot.x, spot.y, 260.0f, 0.2f, false);
            }

            if (found)
            {
                Vec2F toZone = Vec2F((zone.x0 + zone.x1)*0.5f, zone.y0) - spot;
                float yaw = std::atan2(-toZone.x, toZone.y);
                Builder& b = nearField(spot.x, spot.y) ? casters : props;
                if (era == 0)
                {
                    if (!placeScaled(b, "mill", groundAt(spot.x, spot.y, 8.0f), yaw, 0.0f, 0.0f))
                        Windmill(b, Frame(groundAt(spot.x, spot.y, 3.0f), yaw, meter), random);
                }
                else
                    Silo(b, Frame(groundAt(spot.x, spot.y, 3.0f), yaw, meter),
                         era == 1 ? Color4(198, 186, 166, 255) : Color4(206, 212, 218, 255));

                b.Close(false);
                taken.push_back(Vec3F(spot.x, spot.y, (era == 0 ? 2.6f : 1.8f)*meter + 40.0f));
                mProps++;
            }
        }
    }

    // Groves at the sides of the field and behind the castle
    int groves = (int)(7.0f*share + 0.5f);
    for (int g = 0; g < groves; g++)
    {
        Vec2F center;
        bool found = false;
        for (int attempt = 0; attempt < 40 && !found; attempt++)
        {
            float side = random.Next() < 0.5f ? -1.0f : 1.0f;
            float x = side < 0.0f ? zone.x0 - random.Range(500.0f, 4200.0f) : zone.x1 + random.Range(500.0f, 4200.0f);
            float y = random.Range(front - 2500.0f, back + 4200.0f);

            // Some stand behind the castle, where the battery sees them over it
            if (g % 3 == 0)
            {
                x = random.Range(zone.x0 - 1500.0f, zone.x1 + 1500.0f);
                y = back + random.Range(1300.0f, 3800.0f);
            }
            found = isFree(x, y, 300.0f, 0.7f, false);
            center = Vec2F(x, y);
        }

        if (!found)
            continue;

        int count = 5 + (int)(random.Next()*8.0f);
        for (int k = 0; k < count; k++)
        {
            float angle = random.Range(0.0f, 2.0f*Math::PI());
            float out = random.Range(0.0f, 850.0f);
            float x = center.x + std::cos(angle)*out;
            float y = center.y + std::sin(angle)*out;
            if (!isFree(x, y, 120.0f, 0.75f, false))
                continue;

            tree(nearField(x, y) ? casters : props, x, y, 1.0f);
        }

        for (int k = 0; k < 4; k++)
        {
            float angle = random.Range(0.0f, 2.0f*Math::PI());
            float x = center.x + std::cos(angle)*random.Range(600.0f, 1100.0f);
            float y = center.y + std::sin(angle)*random.Range(600.0f, 1100.0f);
            if (!isFree(x, y, 60.0f, 0.75f, false))
                continue;

            bush(props, x, y, random.Range(90.0f, 150.0f), random.Next() < 0.5f ? leaves : leavesAlt);
            props.Close(false);
            mProps++;
        }
    }

    // Lone trees with a bush or a rock at their foot, nearer to the field
    int lone = (int)(12.0f*share + 0.5f);
    for (int k = 0; k < lone; k++)
    {
        for (int attempt = 0; attempt < 20; attempt++)
        {
            float x = random.Next() < 0.5f ? zone.x0 - random.Range(250.0f, 2200.0f)
                                           : zone.x1 + random.Range(250.0f, 2200.0f);
            float y = random.Range(front - 3000.0f, back + 2500.0f);
            if (!isFree(x, y, 150.0f, 0.6f, false))
                continue;

            tree(casters, x, y, random.Range(0.9f, 1.15f));
            float angle = random.Range(0.0f, 2.0f*Math::PI());
            float footX = x + std::cos(angle)*160.0f, footY = y + std::sin(angle)*160.0f;
            if (random.Next() < 0.5f)
                bush(casters, footX, footY, random.Range(80.0f, 120.0f), leavesAlt);
            else
                rock(casters, footX, footY, random.Range(70.0f, 120.0f));

            casters.Close(false);
            break;
        }
    }

    // Boulders and bushes scattered over the slopes and the edges of the field
    int scattered = (int)(34.0f*share + 0.5f);
    for (int k = 0; k < scattered; k++)
    {
        for (int attempt = 0; attempt < 12; attempt++)
        {
            float x = random.Range(zone.x0 - 4500.0f, zone.x1 + 4500.0f);
            float y = random.Range(front - 4000.0f, back + 5000.0f);
            if (!isFree(x, y, 80.0f, 0.9f, false))
                continue;

            Builder& b = nearField(x, y) ? casters : props;
            if (random.Next() < 0.65f)
                rock(b, x, y, random.Range(70.0f, 200.0f));
            else
                bush(b, x, y, random.Range(80.0f, 150.0f), random.Next() < 0.5f ? leaves : leavesAlt);

            b.Close(false);
            mProps++;
            break;
        }
    }

    // Farmsteads at the sides of the field with yard, paddock and crop field, turned to face the field
    int farms = quality == 0 ? 1 : 2;
    for (int farm = 0; farm < farms; farm++)
    {
        float side = farm == 0 ? (random.Next() < 0.5f ? -1.0f : 1.0f) : 0.0f;
        Vec2F center;
        bool found = false;
        for (int attempt = 0; attempt < 40 && !found; attempt++)
        {
            float useSide = side != 0.0f ? side : (random.Next() < 0.5f ? -1.0f : 1.0f);
            float x = useSide < 0.0f ? zone.x0 - random.Range(700.0f, 2200.0f)
                                     : zone.x1 + random.Range(700.0f, 2200.0f);
            float y = random.Range(front - 2200.0f, back + 1500.0f);
            found = isFree(x, y, 700.0f, 0.18f, false);
            center = Vec2F(x, y);
        }

        if (!found)
            continue;

        float yaw = std::atan2((zone.y0 + zone.y1)*0.5f - center.y, (zone.x0 + zone.x1)*0.5f - center.x);
        Vec2F along(std::cos(yaw), std::sin(yaw));
        Vec2F across(-along.y, along.x);
        auto at = [&](float a, float c) { return center + along*a + across*c; };
        auto placeAt = [&](float a, float c, float sink) { Vec2F p = at(a, c); return groundAt(p.x, p.y, sink); };

        for (int k = 0; k < 3; k++)
        {
            Vec2F p = at(random.Range(-250.0f, 150.0f), -350.0f + (float)k*230.0f);
            if (isFree(p.x, p.y, 0.0f, 0.3f, false))
                Haystack(casters, Frame(groundAt(p.x, p.y, 12.0f), random.Range(0.0f, 2.0f*Math::PI()),
                                        random.Range(170.0f, 230.0f)), random);
        }

        Vec2F cartAt = at(250.0f, 120.0f);
        if (!placeModel(casters, "cart", cartAt.x, cartAt.y, 0.0f, 1.0f, yaw + random.Range(-0.8f, 0.8f)))
            Cart(casters, Frame(placeAt(250.0f, 120.0f, 2.0f), yaw + random.Range(-0.8f, 0.8f), 150.0f), random);
        WoodPile(casters, Frame(placeAt(-120.0f, 380.0f, 4.0f), yaw + Math::PI()*0.5f, 120.0f));
        if (!placeScaled(casters, "well", placeAt(380.0f, -260.0f, 6.0f), yaw, 0.0f, 0.0f))
            Well(casters, Frame(placeAt(380.0f, -260.0f, 4.0f), yaw, 130.0f));
        for (int k = 0; k < 3; k++)
        {
            Vec2F p = at(40.0f + (float)k*48.0f, 470.0f + (float)(k % 2)*50.0f);
            if (!placeModel(casters, k == 1 ? "bucket" : "bag", p.x, p.y, 0.0f, 1.0f))
                placeModel(casters, "crate", p.x, p.y, 0.0f, 1.0f);
        }

        Vec2F crateAt = at(-40.0f, 520.0f);
        if (!placeModel(casters, "crate", crateAt.x, crateAt.y, 0.0f, 1.0f, yaw + 0.3f))
        {
            Crate(casters, Frame(placeAt(-40.0f, 520.0f, 2.0f), yaw + 0.3f, 100.0f), 0.55f);
            Crate(casters, Frame(placeAt(-40.0f, 520.0f, -52.0f), yaw + 0.8f, 100.0f), 0.42f);
        }

        // The rest of the yard: crates of the harvest, a bucket, sacks, a bench, a scarecrow of a dummy
        const char* yard[] = { "farmcrate", "farmcrate", "bucket", "bag", "bag", "bench", "dummy" };
        Vec2F spots[] = { Vec2F(-130.0f, 500.0f), Vec2F(-150.0f, 420.0f), Vec2F(330.0f, -200.0f), Vec2F(110.0f, 560.0f),
                          Vec2F(150.0f, 540.0f), Vec2F(250.0f, 330.0f), Vec2F(-420.0f, 0.0f) };
        for (int k = 0; k < 7; k++)
        {
            Vec2F p = at(spots[k].x, spots[k].y);
            if (isFree(p.x, p.y, 0.0f, 0.4f, false))
                placeModel(casters, yard[k], p.x, p.y, 0.0f, 1.0f, yaw + random.Range(-0.6f, 0.6f));
        }
        casters.Close(false);
        mProps += 9;

        // The paddock: a fence around a rectangle behind the farm, open towards it
        float fenceA0 = -900.0f, fenceA1 = -400.0f, fenceC0 = -500.0f, fenceC1 = 500.0f;
        Vec2F corners[4] = { at(fenceA0, fenceC0), at(fenceA1, fenceC0), at(fenceA1, fenceC1), at(fenceA0, fenceC1) };
        for (int edge = 0; edge < 4; edge++)
        {
            Vec2F from = corners[edge];
            Vec2F to = corners[(edge + 1) % 4];
            float length = (to - from).Length();
            int spans = Math::Max(1, (int)(length/170.0f));
            Vec2F step = (to - from)/(float)spans;
            float direction = std::atan2(step.y, step.x);
            for (int s = 0; s < spans; s++)
            {
                if (edge == 1 && s == spans/2)
                    continue;

                Vec2F p = from + step*(float)s;
                if (!isFree(p.x, p.y, -100.0f, 0.4f, false))
                    continue;

                if (!fence(groundAt(p.x + step.x*0.5f, p.y + step.y*0.5f, 4.0f), direction, step.Length()))
                    Fence(props, Frame(groundAt(p.x, p.y, 4.0f), direction, 100.0f), step.Length()/100.0f);
            }
        }

        // A crop field: rows of the imported wheat; made rows of wheat or of greens on dark soil without it
        bool planted = pickModel("wheat") != nullptr;
        bool wheat = planted || random.Next() < 0.6f;
        for (int row = 0; row < 12 && planted; row++)
        {
            float c = -480.0f + (float)row*85.0f;
            for (float a = 500.0f; a <= 1350.0f; a += 48.0f)
            {
                Vec2F p = at(a + random.Range(-10.0f, 10.0f), c + random.Range(-10.0f, 10.0f));
                if (isFree(p.x, p.y, -150.0f, 0.2f, false))
                    placeModel(props, "wheat", p.x, p.y, 0.02f, 1.0f);
            }

            props.Close(false);
        }

        Color4 crop = wheat ? Color4(214, 182, 92, 255) : Color4(92, 140, 70, 255);
        Color4 soil(104, 82, 62, 255);
        for (int row = 0; row < 12 && !planted; row++)
        {
            float c = -480.0f + (float)row*85.0f;
            Vec2F a = at(500.0f, c);
            Vec2F d = at(1350.0f, c);
            if (!isFree(a.x, a.y, -150.0f, 0.2f, false) || !isFree(d.x, d.y, -150.0f, 0.2f, false))
                continue;

            int pieces = 6;
            for (int k = 0; k < pieces; k++)
            {
                Vec2F p0 = Math::Lerp(a, d, (float)k/(float)pieces);
                Vec2F p1 = Math::Lerp(a, d, (float)(k + 1)/(float)pieces);
                Vec3F from = groundAt(p0.x, p0.y, -14.0f);
                Vec3F to = groundAt(p1.x, p1.y, -14.0f);
                Frame frame(Vec3F(), 0.0f, 1.0f);
                props.Paint(Tile::Soil, 120.0f);
                Cylinder(props, frame, from - Vec3F(0.0f, 0.0f, 4.0f), to - Vec3F(0.0f, 0.0f, 4.0f), 34.0f, 6, soil,
                         soil, false);
                props.Paint(Tile::Crops, 90.0f);
                Cylinder(props, frame, from + Vec3F(0.0f, 0.0f, wheat ? 14.0f : 6.0f),
                         to + Vec3F(0.0f, 0.0f, wheat ? 14.0f : 6.0f),
                         wheat ? 22.0f : 26.0f, 6, Shade(crop, 0.85f + 0.1f*(float)(row % 2)), crop, false);
            }

            props.Close(false);
        }

        mProps++;
    }

    // Fences along the road on its way to the field, and a signpost where it comes into it
    if (roadWidth > 0.0f)
    {
        Vec2F way = roadGate - roadStart;
        float length = way.Length();
        Vec2F direction = way/Math::Max(length, 1.0f);
        Vec2F normal(-direction.y, direction.x);
        float yaw = std::atan2(direction.y, direction.x);
        for (float t = 0.0f; t < length; t += 175.0f)
        {
            for (int side = -1; side <= 1; side += 2)
            {
                Vec2F p = roadStart + direction*t + normal*((roadWidth*0.5f + 90.0f)*(float)side);
                if ((int)(t/175.0f + (float)side) % 9 == 0 || !isFree(p.x, p.y, -roadWidth, 0.3f, false))
                    continue;

                Vec2F middle = p + direction*87.5f;
                if (!fence(groundAt(middle.x, middle.y, 4.0f), yaw, 175.0f))
                    Fence(props, Frame(groundAt(p.x, p.y, 4.0f), yaw, 100.0f), 1.75f);
            }

            props.Close(false);
        }

        float t = Math::Clamp((zone.y0 - 250.0f - roadStart.y)/Math::Max(way.y, 1.0f), 0.0f, 1.0f);
        Vec2F post = roadStart + way*t + normal*(roadWidth*0.5f + 120.0f);
        if (isFree(post.x, post.y, -roadWidth, 0.5f, true))
        {
            Signpost(casters, Frame(groundAt(post.x, post.y, 4.0f), yaw + Math::PI()*0.5f, 130.0f));
            casters.Close(false);
            mProps++;
        }
    }

    // Grass, flowers, plants and pebbles in clumps, thick near the battery; tufts made here without imported models
    bool planted = pickModel("grass") != nullptr;
    int clumps = quality == 0 ? 0 : (int)((quality == 1 ? 130.0f : 220.0f)*share);
    for (int k = 0; k < clumps && planted; k++)
    {
        float near = random.Next();
        float cx = random.Range(zone.x0 - 1800.0f, zone.x1 + 1800.0f);
        float cy = Math::Lerp(front - fieldBack - 800.0f, back + 1500.0f, near*near*near);
        float roll = random.Next();
        const char* role = roll < 0.66f ? "grass" : roll < 0.8f ? "flowers" : roll < 0.93f ? "plant" : "pebble";
        int count = 1 + (int)(random.Next()*(role[0] == 'g' ? 3.0f : 1.6f));
        for (int i = 0; i < count; i++)
        {
            float angle = random.Next()*Math::PI()*2.0f;
            float out = i == 0 ? 0.0f : random.Range(35.0f, 95.0f);
            float x = cx + std::cos(angle)*out, y = cy + std::sin(angle)*out;
            if (!isFree(x, y, 30.0f, 0.8f, true))
                continue;

            placeModel(small, role, x, y, 0.02f, 1.0f);
            small.Close(false);
        }
    }

    int tufts = planted || quality == 0 ? 0 : (int)((quality == 1 ? 450.0f : 900.0f)*share);
    Color4 grassBase = Mix(Color4(70, 112, 50, 255), look.foliage, 0.2f);
    Color4 grassTip = Mix(Color4(150, 176, 84, 255), look.foliageAlt, 0.25f);
    Color4 petalsColors[4] = { Color4(250, 248, 236, 255), Color4(250, 214, 96, 255), Color4(236, 140, 170, 255),
                               Color4(150, 170, 240, 255) };
    for (int k = 0; k < tufts; k++)
    {
        float near = random.Next();
        float x = random.Range(zone.x0 - 1800.0f, zone.x1 + 1800.0f);
        float y = Math::Lerp(front - fieldBack - 800.0f, back + 1500.0f, near*near*near);
        if (!isFree(x, y, 30.0f, 0.8f, true))
            continue;

        Frame frame(groundAt(x, y, 2.0f), random.Range(0.0f, 2.0f*Math::PI()), random.Range(55.0f, 95.0f));
        small.Paint(Tile::Grass, 1.0f);
        Tuft(small, frame, random, grassBase, grassTip, 7);
        small.Paint(Tile::Plain, 1.0f);
        if (random.Next() < 0.4f)
            Flowers(small, frame, random, petalsColors[(int)(random.Next()*3.99f)], grassBase);

        small.Close(false);
    }

    // Rope bridges over the moat and the ditches the road crosses
    std::vector<Vec3F> banks;
    ground->GetRoadGaps(banks);
    for (size_t i = 0; i + 1 < banks.size(); i += 2)
        RopeBridge(casters, random, banks[i], banks[i + 1], 200.0f);
    mBridges = (int)banks.size()/2;

    casters.Close(true);
    props.Close(true);
    small.Close(true);

    mModelVertices = "";
    for (auto& item : roleVertices)
        mModelVertices += String(item.first.c_str()) + " " + String(item.second) + " ";

    for (auto* builder : { &casters, &props, &small })
    {
        for (int i = 0; i < builder->meshes.Count(); i++)
        {
            mMeshes.Add(builder->meshes[i]);
            mMeshBounds.Add(builder->bounds[i]);
            mMeshCut.Add(builder->cuts[i]);
        }

        if (builder == &casters)
            mCasters = mMeshes.Count();
    }
}

SceneDrawableCategory Scenery::GetSceneDrawableCategory() const
{
    return SceneDrawableCategory::Scene3D;
}

bool Scenery::Get3DDrawableBounds(AABB& bounds)
{
    if (!mHasBounds)
        return false;

    bounds = mBounds;
    return true;
}

void Scenery::OnDraw()
{
    PerfMeter::Scope perfScope("scenery");
    // Only static props by the field cast shadows (far land and small ones would keep the map redrawn)
    if (SceneLighting::IsDrawingShadows())
    {
        if (SceneLighting::GetShadowLayer() != SceneLighting::ShadowLayer::Moving)
            DrawMeshes(SceneLighting::GetPropsShadowMaterial(), mCasters, -1);

        return;
    }

    // The ones with holes and the far land are drawn after the rest of the opaque world, hidden by it
    const Ref<Material>& solid = SceneLighting::GetPropsSolidMaterial();
    DrawMeshes(solid ? solid : SceneLighting::GetPropsMaterial(), mMeshes.Count(), solid ? 0 : -1);
    mDrawnFrame = o2Time.GetCurrentFrame();
    if (mLateDrawn != this)
    {
        mLateDrawn = this;
        SceneLighting::SetCutPropsDraw(this, [this]() { DrawLate(); });
    }
}

void Scenery::DrawLate()
{
    if (mDrawnFrame != o2Time.GetCurrentFrame())
        return;

    if (SceneLighting::GetPropsSolidMaterial())
        DrawMeshes(SceneLighting::GetPropsMaterial(), mMeshes.Count(), 1);

    if (mHorizon)
    {
        if (mHorizon->GetMaterial() != SceneLighting::GetTerrainMaterial())
            mHorizon->SetMaterial(SceneLighting::GetTerrainMaterial());

        mHorizon->Draw();
    }
}

void Scenery::DrawMeshes(const Ref<Material>& material, int count, int cut)
{
    if (!material)
        return;

    static Vector<int> order;
    order.Clear();
    for (int i = 0; i < count && i < mMeshes.Count(); i++)
    {
        if (cut >= 0 && i < mMeshCut.Count() && mMeshCut[i] != cut)
            continue;

        if (SceneLighting::IsVisible(mMeshBounds[i]))
            order.Add(i);
    }

    SceneLighting::SortNearFirst(order, mMeshBounds);
    for (int i : order)
    {
        if (mMeshes[i]->GetMaterial() != material)
            mMeshes[i]->SetMaterial(material);

        mMeshes[i]->Draw();
    }
}

void Scenery::OnRemoveFromScene()
{
    if (mLateDrawn == this)
        SceneLighting::SetCutPropsDraw(this, Function<void()>());

    mLateDrawn = nullptr;
}
// --- META ---

DECLARE_CLASS(SceneryModel, SceneryModel);

DECLARE_CLASS(Scenery, Scenery);
// --- END META ---
