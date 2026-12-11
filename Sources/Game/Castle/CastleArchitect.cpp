#include "o2/stdafx.h"
#include "CastleArchitect.h"

#include "Castle/CastleArchitectDetail.h"
#include "o2/Utils/Math/Math.h"

#include <cmath>

using namespace CastleArchitectDetail;

namespace
{
    const float kPlankFenceGoal = 0.6f; // A board fence is down at this share of the goal of the others
    const float kHengeGoal = 0.7f;      // A stone circle is down once a few of its stones lie
    const float kDominoGoal = 0.8f;     // A domino spiral is down at half of its dominoes, wherever the chain stopped
}

CastleBlueprint CastleArchitect::Build(int seed, const Vector<StagePlan>& stages, const Settings& settings)
{
    mSettings = settings;

    CastleBlueprint result;
    mOut = &result;

    mRandomState = (UInt)seed*2654435761u + 0x9E3779B9u;
    if (mRandomState == 0)
        mRandomState = 1;

    for (int i = 0; i < 8; i++)
        Next();

    result.theme = Range(0, Math::Max(1, settings.themes) - 1);

    Vector<StagePlan> plans = stages;
    if (plans.IsEmpty())
        plans.Add(StagePlan());

    result.parts.Resize(plans.Count());

    bool site = false;
    for (auto& plan : plans)
        site = site || plan.role != Role::Free;

    if (site)
        BuildSite(seed, plans);
    else
    {
        // Built from the castle itself towards the player: every barrier stands its gap before the next one
        float backY = 0.0f;
        for (int index = plans.Count() - 1; index >= 0; index--)
        {
            mPlan = plans[index];

            int firstPiece = result.pieces.Count();
            int firstJoint = result.joints.Count();
            int firstFlag = result.flags.Count();

            BuildStage(seed, index);
            PlaceStage(index, firstPiece, firstJoint, firstFlag, backY);

            backY = result.parts[index].boundsMin.y - (float)Math::Max(mPlan.gap, 3);
        }
    }

    AssignStages(plans);
    Finish();
    mOut = nullptr;

    return result;
}

CastleArchitect::Role CastleArchitect::RoleByName(const String& name)
{
    const char* names[] = { "free", "front", "outer", "gate", "flank", "watch", "row", "aside", "inner", "innerflank",
                            "main", "enclosure", "innerenclosure" };
    for (int i = 0; i < rolesCount; i++)
    {
        if (name == names[i])
            return (Role)i;
    }

    return Role::Free;
}

void CastleArchitect::BuildStage(int seed, int index)
{
    mStage = index;

    int firstPiece = mOut->pieces.Count();
    int firstJoint = mOut->joints.Count();
    int firstFlag = mOut->flags.Count();
    int bricks = mOut->bricks;

    for (int attempt = 0; attempt < 7; attempt++)
    {
        mOut->pieces.Resize(firstPiece);
        mOut->joints.Resize(firstJoint);
        mOut->flags.Resize(firstFlag);
        mOut->bricks = bricks;

        mTowers.Clear();
        mWalls.Clear();
        mHouses.Clear();
        mTops.Clear();
        mFloors.Clear();
        mJointMemory.clear();
        mNextFaceKey = 0;
        mStageBricks = 0;
        mOwnExplosives = false;
        mOwnChests = false;

        int key = mTwinOf >= 0 ? mTwinOf : index;
        mRandomState = ((UInt)seed*2654435761u) ^ ((UInt)(key + 1)*2246822519u) ^ 0x85EBCA6Bu;
        if (mRandomState == 0)
            mRandomState = 1;

        for (int i = 0; i < 8; i++)
            Next();

        mHeightScale = Math::Max(0.3f, mPlan.height*(1.0f - 0.11f*(float)attempt));
        mWidth = Math::Max(4, mPlan.width);
        mBrickMaterial = mPlan.wall;
        mZone0 = -1e9f;
        mZone1 = 1e9f;
        mModern = (int)mPlan.layout >= (int)Layout::Office;

        String name;
        switch (mPlan.layout)
        {
            case Layout::Office: name = "Office"; break;
            case Layout::Skyscraper: name = "Skyscraper"; break;
            case Layout::Factory: name = "Factory"; break;
            case Layout::WaterTower: name = "WaterTower"; break;
            case Layout::Hangar: name = "Hangar"; break;
            case Layout::Bridge: name = "Bridge"; break;
            case Layout::Jenga: name = "Jenga"; break;
            case Layout::Cards: name = "Cards"; break;
            case Layout::Dominoes: name = "Dominoes"; break;
            case Layout::Henge: name = "Henge"; break;
            case Layout::Rocket: name = "Rocket"; break;
            case Layout::Stack: name = "Stack"; break;
            case Layout::Village: name = "Village"; break;
            case Layout::Stilts: name = "Stilts"; break;
            case Layout::Word: name = "Word"; break;
            case Layout::Darts: name = "Darts"; break;
            case Layout::Boulders: name = "Boulders"; break;
            case Layout::Mystery: name = "Mystery"; break;
            case Layout::Launch: name = "Launch"; break;
            case Layout::Eiffel: name = "Eiffel"; break;
            case Layout::Greenhouse: name = "Greenhouse"; break;
            case Layout::Gallery: name = "Gallery"; break;
            case Layout::Bowling: name = "Bowling"; break;
            case Layout::Topple: name = "Topple"; break;
            case Layout::House: LayoutHouse(); name = "House"; break;
            case Layout::Tower: LayoutTower(); name = "Tower"; break;
            case Layout::Palisade: name = "Palisade"; break;
            case Layout::Wall: LayoutWall(false); name = "Wall"; break;
            case Layout::Fort: LayoutWall(true); name = "Fort"; break;
            default:
            {
                int archetype = Range(0, archetypesCount - 1);
                if (mPlan.archetype >= 0)
                    archetype = mPlan.archetype%archetypesCount;

                LayoutKeep(archetype);
                const char* names[] = { "Fortress", "Citadel", "Spires", "Row", "Ziggurat" };
                name = names[archetype];
                break;
            }
        }

        mOut->parts[index].name = name;
        mOut->parts[index].topples = (int)mPlan.layout >= (int)Layout::Jenga;
        if (mPlan.layout == Layout::Henge)
            mOut->parts[index].goalScale = kHengeGoal;
        else if (mPlan.layout == Layout::Dominoes)
            mOut->parts[index].goalScale = kDominoGoal;
        else if (mPlan.layout == Layout::Boulders || mPlan.layout == Layout::Mystery || mPlan.layout == Layout::Word ||
                 mPlan.layout == Layout::Eiffel || mPlan.layout == Layout::Greenhouse || mPlan.layout == Layout::Topple)
            mOut->parts[index].goalScale = 0.0f;
        if (index == mOut->parts.Count() - 1 || mPlan.role == Role::Main)
            mOut->archetype = name;

        if (mPlan.layout == Layout::Palisade)
        {
            EmitPalisade();
            if (mPlan.wall == M::Planks)
                mOut->parts[index].goalScale = kPlankFenceGoal;
        }

        if (mModern)
            LayoutModern();

        for (auto& wall : mWalls)
            EmitWall(wall);

        for (auto& tower : mTowers)
            EmitTower(tower);

        for (auto& house : mHouses)
            EmitHouse(house);

        // After all the masonry: the frames of the walls keep clear of what stands next to them
        for (auto& wall : mWalls)
            EmitWallFrame(wall);

        if (!mOwnExplosives)
            EmitExplosives();

        if (!mOwnChests)
            EmitChests(firstPiece);

        if (MarkFixed(firstPiece) <= mPlan.budget)
            break;
    }

    EmitTies(firstPiece);
}

void CastleArchitect::PlaceStage(int index, int firstPiece, int firstJoint, int firstFlag, float backY)
{
    Vec3F min(1e9f, 1e9f, 1e9f);
    Vec3F max(-1e9f, -1e9f, -1e9f);
    for (int i = firstPiece; i < mOut->pieces.Count(); i++)
    {
        Vec3F low, high;
        PieceBounds(mOut->pieces[i], low, high);
        min = Vec3F(Math::Min(min.x, low.x), Math::Min(min.y, low.y), Math::Min(min.z, low.z));
        max = Vec3F(Math::Max(max.x, high.x), Math::Max(max.y, high.y), Math::Max(max.z, high.z));
    }

    if (firstPiece == mOut->pieces.Count())
    {
        min = Vec3F();
        max = Vec3F();
    }

    Vec3F zoneMin(1e9f, 1e9f, 1e9f);
    Vec3F zoneMax(-1e9f, -1e9f, -1e9f);
    bool across = false;
    for (int i = firstPiece; i < mOut->pieces.Count(); i++)
    {
        if (mOut->pieces[i].fixed)
        {
            across = true;
            continue;
        }

        Vec3F low, high;
        PieceBounds(mOut->pieces[i], low, high);
        zoneMin = Vec3F(Math::Min(zoneMin.x, low.x), Math::Min(zoneMin.y, low.y), Math::Min(zoneMin.z, low.z));
        zoneMax = Vec3F(Math::Max(zoneMax.x, high.x), Math::Max(zoneMax.y, high.y), Math::Max(zoneMax.z, high.z));
    }

    if (zoneMin.x > zoneMax.x)
    {
        zoneMin = min;
        zoneMax = max;
    }

    // A barrier with its own front stands there, the rest one before another
    bool last = index == mOut->parts.Count() - 1;
    float y = mPlan.placed ? mPlan.front - min.y : (last ? -min.y : backY - max.y);
    Vec3F offset(-(zoneMin.x + zoneMax.x)*0.5f + mPlan.shift, y, mPlan.rise);

    for (int i = firstPiece; i < mOut->pieces.Count(); i++)
    {
        mOut->pieces[i].position = mOut->pieces[i].position + offset;
        mOut->pieces[i].part = index;
    }

    for (int i = firstJoint; i < mOut->joints.Count(); i++)
        mOut->joints[i].anchor = mOut->joints[i].anchor + offset;

    for (int i = firstFlag; i < mOut->flags.Count(); i++)
        mOut->flags[i].top = mOut->flags[i].top + offset;

    CastlePartDef& part = mOut->parts[index];
    part.boundsMin = min + offset;
    part.boundsMax = max + offset;
    part.zoneMin = zoneMin + offset;
    part.zoneMax = zoneMax + offset;
    part.base = mPlan.rise;
    part.across = across;
    part.role = (int)mPlan.role;
}

int CastleArchitect::MarkFixed(int firstPiece)
{
    int count = 0;
    for (int i = firstPiece; i < mOut->pieces.Count(); i++)
    {
        CastlePieceDef& piece = mOut->pieces[i];
        Vec3F min, max;
        PieceBounds(piece, min, max);
        piece.fixed = piece.fixed || max.x < mZone0 - 0.3f || min.x > mZone1 + 0.3f;

        if (!piece.fixed && (mModern || piece.kind == Kind::Brick || piece.material == M::Boards))
            count++;
    }

    return count;
}

CastleArchitect::Built CastleArchitect::BuildPart(int seed, int index, const StagePlan& plan, int twinOf)
{
    Built built;
    built.firstPiece = mOut->pieces.Count();
    built.firstJoint = mOut->joints.Count();
    built.firstFlag = mOut->flags.Count();

    mPlan = plan;
    mTwinOf = twinOf;
    BuildStage(seed, index);
    mTwinOf = -1;

    built.lastPiece = mOut->pieces.Count();
    built.lastJoint = mOut->joints.Count();
    built.lastFlag = mOut->flags.Count();

    bool decor = plan.role == Role::Enclosure || plan.role == Role::InnerEnclosure;
    for (int i = built.firstPiece; i < built.lastPiece; i++)
    {
        CastlePieceDef& piece = mOut->pieces[i];
        piece.part = index;
        if (decor)
        {
            piece.fixed = true;
            piece.decor = true;
        }
    }

    Measure(built);
    return built;
}

void CastleArchitect::Measure(Built& built) const
{
    built.min = Vec3F(1e9f, 1e9f, 1e9f);
    built.max = Vec3F(-1e9f, -1e9f, -1e9f);
    built.zoneMin = built.min;
    built.zoneMax = built.max;
    built.across = false;

    for (int i = built.firstPiece; i < built.lastPiece; i++)
    {
        const CastlePieceDef& piece = mOut->pieces[i];
        Vec3F low, high;
        PieceBounds(piece, low, high);
        built.min = Vec3F(Math::Min(built.min.x, low.x), Math::Min(built.min.y, low.y),
                          Math::Min(built.min.z, low.z));
        built.max = Vec3F(Math::Max(built.max.x, high.x), Math::Max(built.max.y, high.y),
                          Math::Max(built.max.z, high.z));
        if (piece.fixed && !piece.decor)
        {
            built.across = true;
            continue;
        }

        built.zoneMin = Vec3F(Math::Min(built.zoneMin.x, low.x), Math::Min(built.zoneMin.y, low.y),
                              Math::Min(built.zoneMin.z, low.z));
        built.zoneMax = Vec3F(Math::Max(built.zoneMax.x, high.x), Math::Max(built.zoneMax.y, high.y),
                              Math::Max(built.zoneMax.z, high.z));
    }

    if (built.firstPiece == built.lastPiece)
    {
        built.min = built.max = Vec3F();
        built.zoneMin = built.zoneMax = Vec3F();
    }
    else if (built.zoneMin.x > built.zoneMax.x)
    {
        built.zoneMin = built.min;
        built.zoneMax = built.max;
    }
}

void CastleArchitect::Turn(Built& built, int quarters)
{
    quarters = ((quarters%4) + 4)%4;
    if (quarters == 0)
        return;

    Vec3F pivot((built.zoneMin.x + built.zoneMax.x)*0.5f, (built.zoneMin.y + built.zoneMax.y)*0.5f, 0.0f);
    auto turn = [&](const Vec3F& v)
    {
        Vec3F result = v;
        for (int i = 0; i < quarters; i++)
            result = Vec3F(-result.y, result.x, result.z);

        return result;
    };

    float angle = (float)quarters*Math::PI()*0.5f;
    Quat spin(0.0f, 0.0f, std::sin(angle*0.5f), std::cos(angle*0.5f));

    for (int i = built.firstPiece; i < built.lastPiece; i++)
    {
        CastlePieceDef& piece = mOut->pieces[i];
        piece.position = pivot + turn(piece.position - pivot);
        if (piece.shape == Shape::Box)
            piece.rotation = spin*piece.rotation;
        else
        {
            for (auto& point : piece.points)
                point = turn(point);

            if (piece.outward.SqrLength() > 0.0f)
                piece.outward = turn(piece.outward);
        }
    }

    for (int i = built.firstJoint; i < built.lastJoint; i++)
        mOut->joints[i].anchor = pivot + turn(mOut->joints[i].anchor - pivot);

    for (int i = built.firstFlag; i < built.lastFlag; i++)
        mOut->flags[i].top = pivot + turn(mOut->flags[i].top - pivot);

    Measure(built);
}

void CastleArchitect::Move(Built& built, const Vec3F& offset)
{
    for (int i = built.firstPiece; i < built.lastPiece; i++)
        mOut->pieces[i].position = mOut->pieces[i].position + offset;

    for (int i = built.firstJoint; i < built.lastJoint; i++)
        mOut->joints[i].anchor = mOut->joints[i].anchor + offset;

    for (int i = built.firstFlag; i < built.lastFlag; i++)
        mOut->flags[i].top = mOut->flags[i].top + offset;

    built.min = built.min + offset;
    built.max = built.max + offset;
    built.zoneMin = built.zoneMin + offset;
    built.zoneMax = built.zoneMax + offset;
}

Vector<CastleArchitect::StagePlan> CastleArchitect::DefaultPlan(int level, int seed)
{
    Vector<StagePlan> plans;
    StagePlan plan;

    UInt hash = (UInt)seed*747796405u + 2891336453u;
    auto roll = [&](int count) { hash = hash*1664525u + 1013904223u; return (int)((hash >> 8)%(UInt)count); };

    if (level <= 1)
    {
        plan.layout = Layout::House;
        plan.width = 7;
        plan.wall = M::Planks;
        plan.barrels = 1;
        plans.Add(plan);
    }
    else if (level <= 3)
    {
        plan.layout = level == 2 ? Layout::Tower : Layout::House;
        plan.width = level == 2 ? 6 : 10;
        plan.wall = level == 2 ? M::Sandstone : M::Adobe;
        plan.barrels = 1;
        plans.Add(plan);
    }
    else if (level <= 6)
    {
        StagePlan front;
        front.layout = level%2 == 0 ? Layout::Palisade : Layout::Wall;
        front.width = 16;
        front.wall = M::Sandstone;
        front.barrels = 2;
        plans.Add(front);

        plan.layout = Layout::Keep;
        plan.width = 14 + level/2;
        plan.wall = M::Stone;
        plan.budget = 340;
        plan.barrels = 1;
        plans.Add(plan);
    }
    else
    {
        StagePlan outer;
        outer.layout = roll(2) == 0 ? Layout::Palisade : Layout::Wall;
        outer.width = 18;
        outer.wall = M::Sandstone;
        outer.barrels = 2;
        outer.budget = 200;
        plans.Add(outer);

        StagePlan fort;
        fort.layout = Layout::Fort;
        fort.width = 20;
        fort.wall = level >= 10 ? M::Granite : M::Stone;
        fort.iron = level >= 10 ? 0.5f : 0.2f;
        fort.barrels = 2;
        fort.crates = 1;
        fort.budget = 300;
        plans.Add(fort);

        plan.layout = Layout::Keep;
        plan.width = Math::Min(16 + level/3, 22);
        plan.wall = level >= 12 ? M::Granite : M::Stone;
        plan.iron = level >= 12 ? 0.6f : 0.25f;
        plan.barrels = 2;
        plan.budget = 380;
        plans.Add(plan);
    }

    return plans;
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
    if (mPlan.roof >= 0 && mPlan.roof <= (int)Top::Pyramid)
        return (Top)mPlan.roof;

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

void CastleArchitect::Finish()
{
    if (mOut->pieces.IsEmpty())
        return;

    float unit = mSettings.unit;

    Vec3F min(1e9f, 1e9f, 1e9f);
    Vec3F max(-1e9f, -1e9f, -1e9f);
    for (auto& part : mOut->parts)
    {
        min = Vec3F(Math::Min(min.x, part.boundsMin.x), Math::Min(min.y, part.boundsMin.y),
                    Math::Min(min.z, part.boundsMin.z));
        max = Vec3F(Math::Max(max.x, part.boundsMax.x), Math::Max(max.y, part.boundsMax.y),
                    Math::Max(max.z, part.boundsMax.z));
        part.boundsMin = part.boundsMin*unit;
        part.boundsMax = part.boundsMax*unit;
        part.zoneMin = part.zoneMin*unit;
        part.zoneMax = part.zoneMax*unit;
        part.base *= unit;
    }

    for (auto& stage : mOut->stages)
    {
        stage.boundsMin = stage.boundsMin*unit;
        stage.boundsMax = stage.boundsMax*unit;
        stage.zoneMin = stage.zoneMin*unit;
        stage.zoneMax = stage.zoneMax*unit;
        stage.base *= unit;
    }

    for (auto& piece : mOut->pieces)
    {
        piece.position = piece.position*unit;
        piece.size = piece.size*unit;
        piece.relief *= unit;
        piece.tip *= unit;

        for (auto& point : piece.points)
            point = point*unit;
    }

    // Fixed pieces hold by themselves
    Vector<CastleJointDef> joints;
    for (auto& joint : mOut->joints)
    {
        bool fixedA = mOut->pieces[joint.pieceA].fixed;
        bool fixedB = joint.pieceB < 0 || mOut->pieces[joint.pieceB].fixed;
        if (fixedA && fixedB)
            continue;

        joint.anchor = joint.anchor*unit;
        joints.Add(joint);
    }

    mOut->joints = joints;

    for (auto& flag : mOut->flags)
    {
        flag.top = flag.top*unit;
        flag.width *= unit;
        flag.height *= unit;
    }

    mOut->boundsMin = min*unit;
    mOut->boundsMax = max*unit;
}
// --- META ---

ENUM_META(CastleArchitect::Layout, CastleArchitect__Layout)
{
    ENUM_ENTRY(Boulders);
    ENUM_ENTRY(Bowling);
    ENUM_ENTRY(Bridge);
    ENUM_ENTRY(Cards);
    ENUM_ENTRY(Darts);
    ENUM_ENTRY(Dominoes);
    ENUM_ENTRY(Eiffel);
    ENUM_ENTRY(Factory);
    ENUM_ENTRY(Fort);
    ENUM_ENTRY(Gallery);
    ENUM_ENTRY(Greenhouse);
    ENUM_ENTRY(Hangar);
    ENUM_ENTRY(Henge);
    ENUM_ENTRY(House);
    ENUM_ENTRY(Jenga);
    ENUM_ENTRY(Keep);
    ENUM_ENTRY(Launch);
    ENUM_ENTRY(Mystery);
    ENUM_ENTRY(Office);
    ENUM_ENTRY(Palisade);
    ENUM_ENTRY(Rocket);
    ENUM_ENTRY(Skyscraper);
    ENUM_ENTRY(Stack);
    ENUM_ENTRY(Stilts);
    ENUM_ENTRY(Topple);
    ENUM_ENTRY(Tower);
    ENUM_ENTRY(Village);
    ENUM_ENTRY(Wall);
    ENUM_ENTRY(WaterTower);
    ENUM_ENTRY(Word);
}
END_ENUM_META;

ENUM_META(CastleArchitect::Role, CastleArchitect__Role)
{
    ENUM_ENTRY(Aside);
    ENUM_ENTRY(Enclosure);
    ENUM_ENTRY(Flank);
    ENUM_ENTRY(Free);
    ENUM_ENTRY(Front);
    ENUM_ENTRY(Gate);
    ENUM_ENTRY(Inner);
    ENUM_ENTRY(InnerEnclosure);
    ENUM_ENTRY(InnerFlank);
    ENUM_ENTRY(Main);
    ENUM_ENTRY(Outer);
    ENUM_ENTRY(Row);
    ENUM_ENTRY(Watch);
}
END_ENUM_META;

ENUM_META(CastleArchitect::Top, CastleArchitect__Top)
{
    ENUM_ENTRY(Battlements);
    ENUM_ENTRY(Cone);
    ENUM_ENTRY(Flat);
    ENUM_ENTRY(Gable);
    ENUM_ENTRY(Overhang);
    ENUM_ENTRY(Pyramid);
    ENUM_ENTRY(Sawtooth);
}
END_ENUM_META;

ENUM_META(CastleArchitect::Footprint, CastleArchitect__Footprint)
{
    ENUM_ENTRY(Hex);
    ENUM_ENTRY(Oct);
    ENUM_ENTRY(Rect);
    ENUM_ENTRY(Round);
}
END_ENUM_META;
// --- END META ---
