#include "o2/stdafx.h"
#include "Castle.h"

#include "Castle/CastleDetail.h"
#include "Debug/PerfMeter.h"
#include "Physics/PhysicsUtils.h"
#include "Render/SceneLighting.h"
#include "Render/Scenery.h"
#include "o2/Integration.h"
#include "o2/Render/Render.h"
#include "o2/Utils/Debug/Debug.h"

#include <cmath>

using namespace CastleDetail;

namespace
{
    int MaterialByName(const String& name)
    {
        const char* names[] = { "stone", "sandstone", "adobe", "granite", "timber", "planks", "glass", "iron", "tiles",
                                "barrel", "powder", "boards", "steel", "concrete", "sheet", "brick", "dynamite", "gas",
                                "chest" };
        for (int i = 0; i < M::Count; i++)
        {
            if (name == names[i])
                return i;
        }

        return -1;
    }

    CastleMaterialInfo MakeMaterial(const char* name, int tile, const Color4& light, const Color4& dark, float density,
                                    float strength, Fracture fracture, float splitSize, int chips, float chipScale)
    {
        CastleMaterialInfo info;
        info.name = name;
        info.tile = tile;
        info.light = light;
        info.dark = dark;
        info.density = density;
        info.strength = strength;
        info.fracture = fracture;
        info.splitSize = splitSize;
        info.chips = chips;
        info.chipScale = chipScale;
        return info;
    }
}

Castle::Castle()
{
    CastleTheme gray;

    CastleTheme sand;
    sand.stoneLight = Color4(228, 206, 168, 255);
    sand.stoneDark = Color4(192, 168, 130, 255);
    sand.roof = Color4(62, 112, 196, 255);
    sand.flag = Color4(60, 120, 226, 255);

    CastleTheme brick;
    brick.stoneLight = Color4(204, 128, 104, 255);
    brick.stoneDark = Color4(158, 94, 78, 255);
    brick.roof = Color4(74, 86, 98, 255);
    brick.flag = Color4(242, 200, 60, 255);

    CastleTheme white;
    white.stoneLight = Color4(238, 236, 228, 255);
    white.stoneDark = Color4(198, 200, 198, 255);
    white.roof = Color4(120, 76, 160, 255);
    white.flag = Color4(156, 84, 206, 255);

    themes.Add(gray);
    themes.Add(sand);
    themes.Add(brick);
    themes.Add(white);

    const Color4 palette[] = { Color4(112, 80, 54, 255), Color4(48, 112, 66, 255), Color4(72, 142, 74, 255),
                               Color4(112, 172, 72, 255), Color4(170, 162, 152, 255), Color4(124, 118, 112, 255),
                               Color4(116, 170, 80, 255), Color4(198, 178, 130, 255) };
    for (auto& color : palette)
        decorPalette.Add(color);

    SetDefaultMaterials();
}

void Castle::SetDefaultMaterials()
{
    materials.Clear();

    materials.Add(MakeMaterial("stone", 0, Color4(205, 200, 190, 255), Color4(160, 156, 150, 255), 2.0f, 6.5f,
                               Fracture::Split, 1.8f, 2, 1.0f));
    materials.Add(MakeMaterial("sandstone", 0, Color4(234, 208, 162, 255), Color4(204, 174, 128, 255), 1.8f, 4.5f,
                               Fracture::Split, 1.8f, 3, 1.0f));
    materials.Add(MakeMaterial("adobe", 7, Color4(200, 154, 106, 255), Color4(164, 120, 80, 255), 1.6f, 2.5f,
                               Fracture::Crumble, 9.0f, 5, 0.8f));
    materials.Add(MakeMaterial("granite", 0, Color4(132, 138, 152, 255), Color4(98, 102, 116, 255), 2.6f, 12.0f,
                               Fracture::Split, 1.8f, 2, 1.0f));
    materials.Add(MakeMaterial("timber", 1, Color4(140, 96, 58, 255), Color4(112, 74, 44, 255), 0.7f, 6.0f,
                               Fracture::Split, 1.2f, 3, 0.7f));
    materials.Add(MakeMaterial("planks", 4, Color4(204, 156, 100, 255), Color4(172, 124, 76, 255), 0.6f, 3.0f,
                               Fracture::Split, 1.0f, 3, 0.6f));
    materials.Add(MakeMaterial("glass", 5, Color4(206, 238, 252, 255), Color4(156, 208, 236, 255), 2.5f, 0.5f,
                               Fracture::Shatter, 99.0f, 8, 0.35f));
    materials.Add(MakeMaterial("iron", 6, Color4(104, 108, 120, 255), Color4(76, 80, 90, 255), 7.8f, 40.0f,
                               Fracture::Split, 3.0f, 2, 0.5f));
    materials.Add(MakeMaterial("tiles", 2, Color4(204, 62, 52, 255), Color4(170, 50, 44, 255), 1.0f, 2.5f,
                               Fracture::Split, 1.4f, 3, 0.6f));
    materials.Add(MakeMaterial("barrel", 8, Color4(226, 160, 120, 255), Color4(196, 130, 96, 255), 0.8f, 1.2f,
                               Fracture::Explode, 99.0f, 4, 0.7f));
    materials.Add(MakeMaterial("powder", 9, Color4(255, 255, 255, 255), Color4(236, 236, 236, 255), 1.0f, 1.0f,
                               Fracture::Explode, 99.0f, 4, 0.7f));
    materials.Add(MakeMaterial("boards", 11, Color4(214, 176, 126, 255), Color4(176, 138, 96, 255), 0.55f, 2.2f,
                               Fracture::Split, 1.1f, 3, 0.5f));
    materials.Add(MakeMaterial("steel", 16, Color4(255, 255, 255, 255), Color4(236, 236, 236, 255), 3.2f, 60.0f,
                               Fracture::Split, 99.0f, 2, 0.45f));
    materials.Add(MakeMaterial("concrete", 19, Color4(226, 222, 212, 255), Color4(190, 186, 178, 255), 1.6f, 8.0f,
                               Fracture::Split, 1.6f, 3, 0.9f));
    materials.Add(MakeMaterial("sheet", 18, Color4(255, 255, 255, 255), Color4(236, 236, 236, 255), 2.2f, 30.0f,
                               Fracture::Split, 99.0f, 2, 0.4f));
    materials.Add(MakeMaterial("brick", 21, Color4(255, 250, 244, 255), Color4(222, 210, 200, 255), 1.9f, 5.5f,
                               Fracture::Split, 1.8f, 3, 0.9f));
    materials.Add(MakeMaterial("dynamite", 22, Color4(255, 255, 255, 255), Color4(244, 244, 244, 255), 0.9f, 1.0f,
                               Fracture::Explode, 99.0f, 3, 0.5f));
    materials.Add(MakeMaterial("gas", 22, Color4(255, 255, 255, 255), Color4(244, 244, 244, 255), 1.2f, 2.5f,
                               Fracture::Explode, 99.0f, 3, 0.6f));
    materials.Add(MakeMaterial("chest", 23, Color4(255, 255, 255, 255), Color4(244, 244, 244, 255), 0.9f, 2.0f,
                               Fracture::Crumble, 99.0f, 5, 0.6f));

    materials[M::Timber].charTile = 10;
    materials[M::Planks].charTile = 10;
    materials[M::Boards].charTile = 10;
    materials[M::Boards].tileVariants = 3;
    materials[M::Boards].flammable = true;
    materials[M::Boards].burnTime = 5.0f;

    materials[M::Adobe].crack = 0.35f;
    materials[M::Glass].crack = 1.0f;
    materials[M::Glass].friction = 0.4f;
    materials[M::Iron].friction = 0.6f;
    materials[M::Iron].crack = 0.6f;

    materials[M::Timber].flammable = true;
    materials[M::Timber].burnTime = 9.0f;
    materials[M::Timber].bend = 1.0f;
    materials[M::Iron].bend = 4.0f;
    materials[M::Planks].flammable = true;
    materials[M::Planks].burnTime = 6.0f;

    for (int i = M::Barrel; i <= M::Powder; i++)
    {
        materials[i].flammable = true;
        materials[i].burnTime = 3.0f;
    }

    materials[M::Barrel].explosionRadius = 170.0f;
    materials[M::Barrel].explosionDamage = 7.0f;
    materials[M::Barrel].explosionImpulse = 1.3f;
    materials[M::Powder].explosionRadius = 240.0f;
    materials[M::Powder].explosionDamage = 9.0f;
    materials[M::Powder].explosionImpulse = 1.8f;

    materials[M::Steel].plastic = 1.0f;
    materials[M::Steel].maxBend = 85.0f;
    materials[M::Steel].crack = 0.3f;
    materials[M::Steel].friction = 0.5f;
    materials[M::Sheet].plastic = 0.3f;
    materials[M::Sheet].maxBend = 110.0f;
    materials[M::Sheet].crack = 0.25f;
    materials[M::Sheet].friction = 0.5f;
    materials[M::Concrete].crack = 0.4f;
    materials[M::Brick].crack = 0.45f;

    // A short sharp blast that hardly lights anything; a cylinder vents and flies before it bursts in a fireball
    materials[M::Dynamite].flammable = true;
    materials[M::Dynamite].burnTime = 2.0f;
    materials[M::Dynamite].fuseScale = 0.5f;
    materials[M::Dynamite].explosionRadius = 150.0f;
    materials[M::Dynamite].explosionDamage = 16.0f;
    materials[M::Dynamite].explosionImpulse = 2.4f;
    materials[M::Dynamite].igniteShare = 0.15f;
    materials[M::Gas].flammable = true;
    materials[M::Gas].burnTime = 4.0f;
    materials[M::Gas].fuseScale = 1.3f;
    materials[M::Gas].crack = 0.3f;
    materials[M::Gas].thrust = 2600.0f;
    materials[M::Gas].explosionRadius = 220.0f;
    materials[M::Gas].explosionDamage = 8.0f;
    materials[M::Gas].explosionImpulse = 1.6f;
    materials[M::Gas].igniteShare = 1.0f;

    materials[M::Chest].flammable = true;
    materials[M::Chest].burnTime = 6.0f;
    materials[M::Chest].crack = 0.5f;
    materials[M::Chest].charTile = 10;
}

void Castle::OnStart()
{
    // A component cloned from a running one holds the bodies of the original: it starts with nothing
    if (mSelf != this)
        Forget();

    mProjectSubsteps = o2Config.physics3D.subStepCount;

    if (sweepCastles > 0)
    {
        mSweepIndex = Math::Max(0, sweepFrom);
        mSweepUnstable = 0;
        StartSweepCastle();
    }
    else if (generateOnStart)
        Generate(seed, level);
}

void Castle::Forget()
{
    mSelf = this;
#if IS_EDITOR
    // The objects of the editor's tree belong to the component this one was cloned from
    mEditables.Clear();
    mEditableGroups.Clear();
    mEditablesAsked = false;
    mEditablesShown = false;
#endif
    mPieces.Clear();
    mJoints.Clear();
    mChunks.Clear();
    mHasGlass = false;
    mGlassShown = false;
    mGroundShown = false;
    mStages.Clear();
    mDebris.Clear();
    mFlags.Clear();
    mBlasts.Clear();
    mCollapsing.Clear();
    mVanishing.Clear();
    mParts.Clear();
    mBurning.Clear();
    mLit.Clear();
    mFires.Clear();
    mFlowing.Clear();
    mShards.Clear();
    mVenting.Clear();
    mOutlines.Clear();
    mLoot.Clear();
    mSkin.clear();
    mShardBodies.clear();
    mVertices.clear();
    mBodyToPiece.clear();
    mFreeSlots.clear();
    mDebrisMesh = nullptr;
    mPropMesh = nullptr;
    mPropVertices.clear();
    mPropIndexes.clear();
    mPropMeshDirty = false;
    mLooseProps = 0;
    mClothMesh = nullptr;
    mFragmentChunk = -1;
    mRubbleChunk = -1;
    mHasAnchor = false;
    mActiveDebris = 0;
    mSweepIndex = -1;
    mTerrainMesh = nullptr;
    mTerrainData = nullptr;
    mTerrainBody = {};
    mHeights.Clear();
    mDecorBodies.clear();
    mDecorMeshes.Clear();
    mDecorBounds.Clear();
    mDecorCut.Clear();
    SceneLighting::MarkStillShadowsDirty();
    mWaterMesh = nullptr;
    mBlueprint = CastleBlueprint();

    while (materials.Count() < M::Count)
    {
        Vector<CastleMaterialInfo> loaded = materials;
        SetDefaultMaterials();
        for (int i = 0; i < loaded.Count() && i < materials.Count(); i++)
            materials[i] = loaded[i];
    }
}

void Castle::OnRemoveFromScene()
{
    if (mSelf == this)
    {
        Clear();
        if (mGlassShown)
            SceneLighting::SetGlassDraw(Function<void()>());

        if (mGroundShown)
        {
            SceneLighting::SetGroundDraw(Function<void()>());
            SceneLighting::SetGroundBake(Function<int(const Ref<Material>&, const Vec2F&, const Vec2F&)>());
            SceneLighting::SetCutPropsDraw(this, Function<void()>());
        }

        mGlassShown = false;
        mGroundShown = false;

        for (auto& debris : mDebris)
        {
            if (b3Body_IsValid(debris.body))
                b3DestroyBody(debris.body);
        }

        if (mHasAnchor && b3Body_IsValid(mAnchor))
            b3DestroyBody(mAnchor);

        mDebris.Clear();
        mHasAnchor = false;

        if (mProjectSubsteps > 0)
            o2Config.physics3D.subStepCount = mProjectSubsteps;
    }

    Component::OnRemoveFromScene();
}

void Castle::OnUpdate(float dt)
{
    PerfMeter::Scope perfScope("castle");
    if (mSelf != this)
        return;

    float frameTime = mFrameTimer.GetDeltaTime();
    Timer timer;
    timer.Reset();

    // Sub-steps are counted here, not by the whole frame: that doubled them and slowed slow frames further
    if (substepRate > 0.0f && dt > 0.0f)
    {
        float step = Math::Min(dt, 1.0f/(float)Math::Max(o2Integration.fixedFPS, 1));
        o2Config.physics3D.subStepCount = Math::Clamp(Math::RoundToInt(step*substepRate), 2, 8);
    }

    mTime += dt;
    mDebrisThisFrame = 0;
    mEffectsThisFrame = 0;
    mShardsThisFrame = 0;

    if (IsSweeping())
        UpdateSweep();

    ProcessHits();
    ProcessJoints();
    UpdatePlastic(dt);
    UpdateBlasts(dt);
    UpdateFuses(dt);
    UpdateTornado(dt);
    UpdateDebrisNoise(dt);
    UpdateCollapse();
    UpdateVanishing();
    UpdateStanding();
    UpdateFires(dt);
    UpdateVents(dt);
    UpdateBoulders();
    UpdateShards();
    UpdateHardFlash();
    UpdateStageFlash();
    SyncPieces();
    UpdateDebris(dt);
    UpdateFlags(dt);

    if (logStats)
        UpdateStats(frameTime, timer.GetTime());

#if IS_EDITOR
    UpdateEditables(dt);
#endif

    mDrawTime = 0.0f;
}

void Castle::OnFixedUpdate(float dt)
{
    if (mSelf != this || IsSweeping())
        return;

    ProcessHits();
    ProcessJoints();
}

void Castle::Generate(int newSeed, int newLevel)
{
    level = Math::Max(1, newLevel);
    mTerrain = 0;
    mWater = 0;
    mTrees = 1.0f;
    mRocks = 1.0f;
    Build(newSeed, CastleArchitect::DefaultPlan(level, newSeed));
}

void Castle::BuildLevel(int newSeed, const String& plan)
{
    mBuildStep = -1;
    Vector<CastleArchitect::StagePlan> plans;
    ReadPlan(newSeed, plan, plans);
    Build(newSeed, plans);
}

void Castle::ReadPlan(int newSeed, const String& plan, Vector<CastleArchitect::StagePlan>& plans)
{
    int terrain = 0, water = 0;
    float trees = 1.0f, rocks = 1.0f;
    if (!ParsePlan(plan, plans, terrain, water, trees, rocks))
    {
        o2Debug.LogWarning(String("Castle: a bad plan, the default one is built: ") + plan);
        plans = CastleArchitect::DefaultPlan(level, newSeed);
    }

    mTerrain = terrain;
    mWater = water;
    mTrees = trees;
    mRocks = rocks;
}

bool Castle::ParsePlan(const String& plan, Vector<CastleArchitect::StagePlan>& plans, int& terrain, int& water,
                       float& trees, float& rocks)
{
    typedef CastleArchitect::Layout Layout;
    typedef CastleArchitect::Top Top;

    for (auto& stageText : plan.Split("|"))
    {
        CastleArchitect::StagePlan stage;
        for (auto& pair : stageText.Split(","))
        {
            int equals = pair.Find('=');
            if (equals < 0)
                continue;

            String key = pair.SubStr(0, equals);
            String value = pair.SubStr(equals + 1);
            key.ReplaceAll(" ", "");
            value.ReplaceAll(" ", "");
            value = value.ToLowerCase();

            if (key == "layout")
            {
                const char* layouts[] = { "house", "tower", "palisade", "wall", "fort", "keep", "office", "skyscraper",
                                          "factory", "watertower", "hangar", "bridge", "jenga", "cards", "dominoes",
                                          "henge", "rocket", "stack", "village", "stilts", "word", "darts", "boulders",
                                          "mystery", "launch", "eiffel", "greenhouse", "gallery", "bowling", "topple" };
                for (int i = 0; i < (int)(sizeof(layouts)/sizeof(layouts[0])); i++)
                {
                    if (value == layouts[i])
                        stage.layout = (Layout)i;
                }
            }
            else if (key == "archetype")
            {
                const char* archetypes[] = { "fortress", "citadel", "spires", "row", "ziggurat" };
                stage.archetype = -1;
                for (int i = 0; i < 5; i++)
                {
                    if (value == archetypes[i])
                        stage.archetype = i;
                }
            }
            else if (key == "roof")
            {
                const char* roofs[] = { "battlements", "overhang", "cone", "pyramid", "gable", "flat", "sawtooth" };
                stage.roof = -1;
                for (int i = 0; i < 7; i++)
                {
                    if (value == roofs[i])
                        stage.roof = i;
                }
            }
            else if (key == "shape")
            {
                const char* shapes[] = { "rect", "hex", "oct", "round" };
                for (int i = 0; i < 4; i++)
                {
                    if (value == shapes[i])
                        stage.shape = (CastleArchitect::Footprint)i;
                }
            }
            else if (key == "wall")
            {
                int material = MaterialByName(value);
                if (material >= 0)
                    stage.wall = material;
            }
            else if (key == "width")
                stage.width = (int)value;
            else if (key == "height")
                stage.height = (float)value;
            else if (key == "glass")
                stage.glass = (float)value;
            else if (key == "iron")
                stage.iron = (float)value;
            else if (key == "barrels")
                stage.barrels = (int)value;
            else if (key == "crates")
                stage.crates = (int)value;
            else if (key == "dynamite")
                stage.dynamite = (int)value;
            else if (key == "gas")
                stage.gas = (int)value;
            else if (key == "chests")
                stage.chests = (int)value;
            else if (key == "loot")
                stage.loot = (int)value;
            else if (key == "floors")
                stage.floors = (int)value;
            else if (key == "count")
                stage.count = (int)value;
            else if (key == "word")
                stage.word = value;
            else if (key == "gap")
                stage.gap = (int)value;
            else if (key == "budget")
                stage.budget = (int)value;
            else if (key == "span")
                stage.span = (int)value;
            else if (key == "rise")
                stage.rise = (float)value;
            else if (key == "shift")
                stage.shift = (float)value;
            else if (key == "stage")
                stage.stage = (int)value;
            else if (key == "role")
                stage.role = CastleArchitect::RoleByName(value);
            else if (key == "y")
            {
                stage.front = (float)value;
                stage.placed = true;
            }
            else if (key == "terrain")
            {
                const char* terrains[] = { "field", "terraces", "cliff", "hills", "mounds", "valley", "hilltop",
                                           "ridge", "crag", "mountain", "pass", "banks", "hillfort" };
                for (int i = 0; i < 13; i++)
                {
                    if (value == terrains[i])
                        terrain = i;
                }
            }
            else if (key == "water")
            {
                const char* waters[] = { "none", "moat", "river", "lakes" };
                for (int i = 0; i < 4; i++)
                {
                    if (value == waters[i])
                        water = i;
                }
            }
            else if (key == "trees")
                trees = (float)value;
            else if (key == "rocks")
                rocks = (float)value;
        }

        plans.Add(stage);
    }

    return !plans.IsEmpty();
}

void Castle::Build(int newSeed, const Vector<CastleArchitect::StagePlan>& plans)
{
    if (!BuildGround(newSeed, plans))
        return;

    BuildDecorPart();
    BuildStructures();
}

void Castle::BeginBuildLevel(int newSeed, const String& plan)
{
    Vector<CastleArchitect::StagePlan> plans;
    ReadPlan(newSeed, plan, plans);
    mBuildPlans.assign(plans.begin(), plans.end());
    mBuildSeed = newSeed;
    mBuildStep = 0;
}

bool Castle::ContinueBuild()
{
    if (mBuildStep < 0)
        return true;

    // One part a frame: layout, ground shape, erosion on a worker thread, ground mesh and body, decor, structures
    int step = mBuildStep++;
    if (step == 0)
    {
        Vector<CastleArchitect::StagePlan> plans;
        for (auto& plan : mBuildPlans)
            plans.Add(plan);

        if (!LayLevel(mBuildSeed, plans))
            mBuildStep = -1;
        else if (ShapeTerrain())
            StartErosion(true);
    }
    else if (step == 1)
    {
        if (!IsErosionDone())
        {
            mBuildStep = step;
            return false;
        }

        FinishErosion();
        if (mTerrainColumns > 0)
            FinishTerrain();

        NoteBuildTime("ground", mBuildCleared);
    }
    else if (step == 2)
        BuildDecorPart();
    else if (step == 3)
    {
        BuildStructures();
        mBuildStep = -1;
        mBuildPlans.clear();
    }

    return mBuildStep < 0;
}

bool Castle::IsBuilding() const
{
    return mBuildStep >= 0;
}

bool Castle::BuildGround(int newSeed, const Vector<CastleArchitect::StagePlan>& plans)
{
    if (!LayLevel(newSeed, plans))
        return false;

    BuildTerrain();
    NoteBuildTime("ground", mBuildCleared);
    return true;
}

bool Castle::LayLevel(int newSeed, const Vector<CastleArchitect::StagePlan>& plans)
{
    if (IsSweeping() && !mSweepBuilding)
        return false;

    if (mSelf != this)
        Forget();

    // The props of the land belong to the level: a retry puts them again, another level gets its own from the scenery
    if (newSeed != seed)
        mSceneryProps.clear();

    mBuildTimer.Reset();
    Clear();
    mBuildCleared = mBuildTimer.GetTime();
    mBuildTimes = String();

    seed = newSeed;

    CastleArchitect::Settings settings;
    settings.unit = unit;
    settings.themes = Math::Max(1, themes.Count());
    settings.tieSpacing = tieSpacing;
    settings.relief = reliefScale;

    CastleArchitect architect;
    mBlueprint = architect.Build(seed, plans, settings);
    mOrigin = GetActor()->transform->GetWorldPosition();

    mStages.Clear();
    for (auto& def : mBlueprint.stages)
    {
        Stage stage;
        stage.min = mOrigin + def.boundsMin;
        stage.max = mOrigin + def.boundsMax;
        stage.zoneMin = mOrigin + def.zoneMin;
        stage.zoneMax = mOrigin + def.zoneMax;
        stage.base = def.base;
        stage.across = def.across;
        stage.name = def.name;
        stage.stage = mStages.Count();
        mStages.Add(stage);
    }

    mParts.Clear();
    for (auto& def : mBlueprint.parts)
    {
        Stage part;
        part.min = mOrigin + def.boundsMin;
        part.max = mOrigin + def.boundsMax;
        part.zoneMin = mOrigin + def.zoneMin;
        part.zoneMax = mOrigin + def.zoneMax;
        part.base = def.base;
        part.across = def.across;
        part.name = def.name;
        part.stage = def.stage;
        part.goalScale = def.goalScale;
        part.topples = def.topples;
        mParts.Add(part);
    }

    MeasureLand();
    return true;
}

void Castle::BuildDecorPart()
{
    float start = mBuildTimer.GetTime();
    if (mTerrainWhole)
    {
        BuildDecor();
        BuildWater();
    }

    NoteBuildTime("decor", start);
}

void Castle::BuildStructures()
{
    float start = mBuildTimer.GetTime();
    BuildPieces();
    BuildFragmentChunk();
    BuildJoints();
    BuildSkinMesh();
    BuildFlags();

    mTornJoints = 0;
    mTornTies = 0;
    mProtectedHits = 0;
    mHardHits = 0;
    mHardHitters.clear();
    mTriggerShots.clear();
    mHardPart = -1;
    mHardGlow = 0.0f;
    mRubbleCount = 0;
    mFocusStage = 0;
    ProtectStages();
    UpdateFocus();
    UpdateStanding();
    SceneLighting::MarkShadowsDirty();

    if (settleSteps > 0)
        Settle();

    if (startAsleep)
    {
        for (auto& piece : mPieces)
            b3Body_SetAwake(piece.body, false);
    }

    NoteBuildTime("structures", start);

    String stages;
    for (auto& stage : mStages)
        stages += String(stages.IsEmpty() ? "" : " + ") + stage.name;

    o2Debug.LogStr(String("Castle: seed ") + String(seed) + " " + stages + ", pieces " + String(mPieces.Count()) +
                   ", bricks " + String(mBlueprint.bricks) + ", joints " + String(mBlueprint.joints.Count()) +
                   " of them ties " + String(mBlueprint.ties) + ", flags " + String(mFlags.Count()) + ", vertices " +
                   String((int)mVertices.size()) + ", meshes " + String(mChunks.Count()) + ", cleared in " +
                   Milliseconds(mBuildCleared) + ", built in" + mBuildTimes + " ms");
}

void Castle::NoteBuildTime(const char* part, float start)
{
    mBuildTimes += String(" ") + part + " " + Milliseconds(mBuildTimer.GetTime() - start);
}

void Castle::Settle()
{
    b3WorldId world = o2Physics3D.GetWorldId();
    for (int i = 0; i < settleSteps; i++)
        b3World_Step(world, sweepStep, sweepSubsteps);

    for (auto& piece : mPieces)
    {
        b3Body_SetLinearVelocity(piece.body, b3Vec3{ 0.0f, 0.0f, 0.0f });
        b3Body_SetAngularVelocity(piece.body, b3Vec3{ 0.0f, 0.0f, 0.0f });
        piece.home = PhysicsUtils::PointToWorld(b3Body_GetPosition(piece.body));
        b3Vec3 upLocal = b3InvRotateVector(b3Body_GetRotation(piece.body), b3Vec3{ 0.0f, 0.0f, 1.0f });
        piece.upLocal = Vec3F(upLocal.x, upLocal.y, upLocal.z);
        WritePiece(piece, b3Body_GetTransform(piece.body));
    }
}

void Castle::Clear()
{
    if (mSelf != this)
        return;

#if IS_EDITOR
    ForgetEditables();
#endif

    ClearTornado();

    for (auto& piece : mPieces)
    {
        if (piece.alive && b3Body_IsValid(piece.body))
            b3DestroyBody(piece.body);
    }

    for (auto& body : mShardBodies)
    {
        if (b3Body_IsValid(body))
            b3DestroyBody(body);
    }

    mShardBodies.clear();

    for (auto& debris : mDebris)
    {
        if (debris.active && b3Body_IsValid(debris.body))
            b3Body_Disable(debris.body);

        debris.active = false;
    }

    for (auto& fire : mFires)
    {
        fire.actor->SetEnabled(false);
        fire.piece = -1;
        fire.fading = false;
    }

    ClearTerrain();

    // The props of the last level: their models are tied to the numbers of its pieces
    mPropMesh = nullptr;
    mPropVertices.clear();
    mPropIndexes.clear();
    mPropMeshDirty = false;
    mLooseProps = 0;
    mPendingProps.clear();

    mPieces.Clear();
    mJoints.Clear();
    mChunks.Clear();
    mHasGlass = false;
    mSkinMesh = nullptr;
    mStages.Clear();
    mParts.Clear();
    mFlags.Clear();
    mBlasts.Clear();
    mCollapsing.Clear();
    mVanishing.Clear();
    mBurning.Clear();
    mLit.Clear();
    mFlowing.Clear();
    mShards.Clear();
    mVenting.Clear();
    mOutlines.Clear();
    mLoot.Clear();
    mSkin.clear();
    mLootLeft = 0;
    mChestsLeft = 0;
    mStageChests.Clear();
    mStageChestsLeft.Clear();
    mBentJoints = 0;
    mVertices.clear();
    mFreeSlots.clear();
    mBodyToPiece.assign(mBodyToPiece.size(), 0);
    mBlueprint = CastleBlueprint();
    mFragmentChunk = -1;
    mRubbleChunk = -1;
    mRubbleVertices = 0;
    mRubbleTriangles = 0;
    mRubbleCount = 0;
    mFragmentSlotsUsed = 0;
    mActiveDebris = 0;
}

int Castle::GetMeshesCount() const
{
    int count = 0;
    for (auto& chunk : mChunks)
        count += chunk.mesh && chunk.mesh->polyCount > 0 ? 1 : 0;

    return count;
}

int Castle::GetPiecesCount() const
{
    return mPieces.Count();
}

int Castle::GetAwakeBodies() const
{
    return b3World_GetAwakeBodyCount(o2Physics3D.GetWorldId());
}

String Castle::GetArchetype() const
{
    return mBlueprint.archetype;
}

float Castle::GetWidth() const
{
    return mBlueprint.boundsMax.x - mBlueprint.boundsMin.x;
}

float Castle::GetHeight() const
{
    return mBlueprint.boundsMax.z;
}

float Castle::GetDepth() const
{
    return mBlueprint.boundsMax.y - mBlueprint.boundsMin.y;
}

bool Castle::IsSweeping() const
{
    return mSweepIndex >= 0;
}

void Castle::SetQuality(int quality)
{
    int q = Math::Clamp(quality, 0, 2);
    SceneLighting::SetQuality(q);

    const float densities[3] = { 0.25f, 0.45f, 1.0f };
    const int debris[3] = { 14, 26, 64 };
    const int debrisFrame[3] = { 4, 7, 16 };
    const int effects[3] = { 1, 2, 3 };
    const int fires[3] = { 3, 10, 32 };
    const float fireBudgets[3] = { 1.25f, 1.45f, 1.6f };
    const int teeth[3] = { 3, 6, 8 };
    const int fragments[3] = { 90, 140, 240 };

    decorDensity = densities[q];
    maxDebris = debris[q];
    debrisPerFrame = debrisFrame[q];
    breakEffectsPerFrame = effects[q];
    maxFires = fires[q];
    fireBudget = fireBudgets[q];
    splinterTeeth = teeth[q];
    maxFragments = fragments[q];
}

void Castle::SetBlastScale(float scale)
{
    mBlastScale = Math::Clamp(scale, 0.05f, 4.0f);
}

void Castle::SetChainFuse(float seconds)
{
    mLevelFuse = seconds;
}

void Castle::SetFireSpread(float step, float chance, float reach)
{
    mLevelFireStep = step;
    mLevelFireChance = chance;
    mLevelFireReach = reach;
}

void Castle::SetProtectAhead(bool protect)
{
    protectAhead = protect;
    ProtectStages();
}

int Castle::GetLitCount() const
{
    return mLit.Count() + mVenting.Count() + mBlasts.Count();
}

float Castle::TakeRumble()
{
    float rumble = mRumble;
    mRumble = 0.0f;
    return rumble;
}

void Castle::ExplodeAt(float x, float y, float z, float radius, float damage, float impulse)
{
    Explode(Vec3F(x, y, z), radius, damage, impulse);
}

void Castle::WakeAll()
{
    for (auto& piece : mPieces)
    {
        if (piece.alive && !piece.fixed)
            b3Body_SetAwake(piece.body, true);
    }
}

int Castle::GetBentJoints() const
{
    return mBentJoints;
}

int Castle::GetShardsCount() const
{
    return mShards.Count();
}

String Castle::ProjectToView(float x, float y, float z) const
{
    Vec3F view = ViewPoint(Vec3F(x, y, z));
    return String::Format("{\"x\":%.4f,\"y\":%.4f,\"depth\":%.1f}", (double)view.x, (double)view.y, (double)view.z);
}

Vec3F Castle::ViewPoint(const Vec3F& point) const
{
    auto camera = viewCamera.Get();
    if (!camera)
        return Vec3F(0.0f, 0.0f, -1.0f);

    Vec3F local = camera->transform->GetWorldRotation().Inverted()*(point - camera->transform->GetWorldPosition());
    float depth = -local.z;
    if (depth <= 1e-3f)
        return Vec3F(0.0f, 0.0f, depth);

    Vec2I resolution = o2Render.GetResolution();
    float aspect = resolution.y > 0 ? (float)resolution.x/(float)resolution.y : 1.0f;
    float tangent = std::tan(camera->GetFov()*0.5f);
    return Vec3F(local.x/(depth*tangent*aspect), local.y/(depth*tangent), depth);
}
DECLARE_TEMPLATE_CLASS(o2::LinkRef<Castle>);
// --- META ---

DECLARE_CLASS(Castle, Castle);
// --- END META ---
