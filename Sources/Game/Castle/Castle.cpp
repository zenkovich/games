#include "o2/stdafx.h"
#include "Debug/PerfMeter.h"
#include "Castle.h"

#include "Effects/EffectPool.h"
#include "Physics/PhysicsUtils.h"
#include "Render/SceneLighting.h"
#include "TerrainShape.h"
#include "Effects/SoundBank.h"
#include "o2/Integration.h"
#include "Render/Scenery.h"
#include "Render/TwoSided.h"
#include "o2/Render/Render.h"
#include "o2/Scene/Scene.h"
#include "o2/Utils/Debug/Debug.h"
#include "o2/Utils/Jobs/JobSystem.h"
#include "o2/Utils/System/Time/Time.h"

#include <algorithm>
#include <cmath>
#include <map>

namespace
{
    typedef CastlePieceDef::Kind Kind;
    typedef CastlePieceDef::Shape Shape;
    typedef CastleJointDef::Kind JointKind;
    typedef CastleMaterialInfo::Fracture Fracture;
    namespace M = CastleMaterials;

    const int kTileColumns = 29;     // Tiles of the texture strip, one row of them
    const int kTileRows = 1;
    const int kTiles = kTileColumns*kTileRows;
    const int kBurnLevels = 200;     // Levels of burning kept in the alpha of the vertices: 255 is fresh wood, 55 burnt out
    const int kChunkVertices = 8000; // Vertices of the pieces drawn by one mesh, about
    const int kBoxVertices = 48;
    const int kBoxTriangles = 60;
    const int kMaxTeeth = 12;
    const int kFragmentVertices = kBoxVertices + kMaxTeeth*12; // A slot of the mesh of fragments: a box and its splinters
    const int kFragmentTriangles = kBoxTriangles + kMaxTeeth*4;
    const int kCardVertices = 4*8;   // A slot of the splinter mesh: up to four cards, both faces
    const int kCardTriangles = 4*4;

    float Smooth(float t)
    {
        t = Math::Clamp01(t);
        return t*t*(3.0f - 2.0f*t);
    }

    float Hash(int x, int y, int seed)
    {
        UInt h = (UInt)x*374761393u + (UInt)y*668265263u + (UInt)seed*2246822519u;
        h = (h ^ (h >> 13))*1274126177u;
        return (float)((h ^ (h >> 16)) & 0xFFFF)/65535.0f;
    }

    float ValueNoise(float x, float y, int seed)
    {
        int ix = (int)std::floor(x);
        int iy = (int)std::floor(y);
        float fx = Smooth(x - (float)ix);
        float fy = Smooth(y - (float)iy);
        float a = Math::Lerp(Hash(ix, iy, seed), Hash(ix + 1, iy, seed), fx);
        float b = Math::Lerp(Hash(ix, iy + 1, seed), Hash(ix + 1, iy + 1, seed), fx);
        return Math::Lerp(a, b, fy);
    }

    Color4 MixColors(const Color4& a, const Color4& b, float coef)
    {
        return Color4((int)Math::Lerp((float)a.r, (float)b.r, coef), (int)Math::Lerp((float)a.g, (float)b.g, coef),
                      (int)Math::Lerp((float)a.b, (float)b.b, coef), 255);
    }

    float RandomSigned()
    {
        return Math::Random(-1.0f, 1.0f);
    }

    String Milliseconds(float seconds)
    {
        return String::Format("%.2f", (double)(seconds*1000.0f));
    }

    // Rotation of a body as the rows of a matrix
    struct Rotation
    {
        float m[9];

        Rotation(): m{ 1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f } {}

        Rotation(const b3Quat& q)
        {
            float x = q.v.x, y = q.v.y, z = q.v.z, w = q.s;
            m[0] = 1.0f - 2.0f*(y*y + z*z); m[1] = 2.0f*(x*y - z*w);        m[2] = 2.0f*(x*z + y*w);
            m[3] = 2.0f*(x*y + z*w);        m[4] = 1.0f - 2.0f*(x*x + z*z); m[5] = 2.0f*(y*z - x*w);
            m[6] = 2.0f*(x*z - y*w);        m[7] = 2.0f*(y*z + x*w);        m[8] = 1.0f - 2.0f*(x*x + y*y);
        }

        Vec3F operator*(const Vec3F& v) const
        {
            return Vec3F(m[0]*v.x + m[1]*v.y + m[2]*v.z, m[3]*v.x + m[4]*v.y + m[5]*v.z, m[6]*v.x + m[7]*v.y + m[8]*v.z);
        }

        Vec3F Inverse(const Vec3F& v) const
        {
            return Vec3F(m[0]*v.x + m[3]*v.y + m[6]*v.z, m[1]*v.x + m[4]*v.y + m[7]*v.z, m[2]*v.x + m[5]*v.y + m[8]*v.z);
        }
    };

    float At(const Vec3F& v, int axis)
    {
        return axis == 0 ? v.x : (axis == 1 ? v.y : v.z);
    }

    // A part of a tile: u from u0 to u1 of its width, all of its height
    RectF SubTile(const RectF& tile, float u0, float u1)
    {
        RectF result = tile;
        result.left = Math::Lerp(tile.left, tile.right, u0);
        result.right = Math::Lerp(tile.left, tile.right, u1);
        return result;
    }

    Vec3F AxisVector(int axis)
    {
        return Vec3F(axis == 0 ? 1.0f : 0.0f, axis == 1 ? 1.0f : 0.0f, axis == 2 ? 1.0f : 0.0f);
    }

    Vec3F RandomVector()
    {
        return Vec3F(Math::Random(-1.0f, 1.0f), Math::Random(-1.0f, 1.0f), Math::Random(-1.0f, 1.0f));
    }

    // A scale below one shrinks the vertices to the pivot, in the space of the body
    void WriteVertices(Vertex* out, const PieceVertex* in, int count, const b3WorldTransform& transform,
                       const Vec3F& pivot = Vec3F(), float scale = 1.0f)
    {
        Rotation r(transform.q);
        Vec3F origin = PhysicsUtils::PointToWorld(transform.p);

        for (int i = 0; i < count; i++)
        {
            const Vec3F p = scale < 1.0f ? pivot + (in[i].position - pivot)*scale : in[i].position;
            const Vec3F& n = in[i].normal;
            Vertex& v = out[i];

            v.x = origin.x + r.m[0]*p.x + r.m[1]*p.y + r.m[2]*p.z;
            v.y = origin.y + r.m[3]*p.x + r.m[4]*p.y + r.m[5]*p.z;
            v.z = origin.z + r.m[6]*p.x + r.m[7]*p.y + r.m[8]*p.z;
            v.nx = r.m[0]*n.x + r.m[1]*n.y + r.m[2]*n.z;
            v.ny = r.m[3]*n.x + r.m[4]*n.y + r.m[5]*n.z;
            v.nz = r.m[6]*n.x + r.m[7]*n.y + r.m[8]*n.z;
        }
    }

    void WriteLooks(Vertex* out, const PieceVertex* in, int count)
    {
        for (int i = 0; i < count; i++)
        {
            out[i].color = in[i].color;
            out[i].tu = in[i].uv.x;
            out[i].tv = in[i].uv.y;
        }
    }

    // An empty slot's triangles fold into its first vertex, and the piece shaders still read the palette by its normal:
    // the length encodes piece 0, a zero normal would read before the palette (a GPU address fault on iPhones)
    void CollapseVertices(Vertex* out, int count)
    {
        for (int i = 0; i < count; i++)
            out[i] = Vertex(0.0f, 0.0f, -100000.0f, Color32Bit(0), 0.0f, 0.0f);
    }

    UInt Darken(UInt abgr, float brightness)
    {
        UInt r = (UInt)((float)(abgr & 0xFF)*brightness);
        UInt g = (UInt)((float)((abgr >> 8) & 0xFF)*brightness);
        UInt b = (UInt)((float)((abgr >> 16) & 0xFF)*brightness);
        return (abgr & 0xFF000000) | (Math::Min(b, 255u) << 16) | (Math::Min(g, 255u) << 8) | Math::Min(r, 255u);
    }

    b3ShapeDef MakeShapeDef(float density, float friction, float restitution, uint64_t category, uint64_t mask, bool hitEvents)
    {
        b3ShapeDef def = b3DefaultShapeDef();
        def.density = density;
        def.baseMaterial.friction = friction;
        def.baseMaterial.restitution = restitution;
        def.filter.categoryBits = category;
        def.filter.maskBits = mask;
        def.enableHitEvents = hitEvents;
        return def;
    }

    b3Quat ToPhysics(const Quat& q)
    {
        return b3Quat{ b3Vec3{ q.x, q.y, q.z }, q.w };
    }

    Vec3F FromPhysics(const b3Vec3& v)
    {
        return Vec3F(v.x, v.y, v.z);
    }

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

bool CastleTheme::operator==(const CastleTheme& other) const
{
    return stoneLight == other.stoneLight && stoneDark == other.stoneDark && roof == other.roof && flag == other.flag;
}

bool CastleMaterialInfo::operator==(const CastleMaterialInfo& other) const
{
    return name == other.name;
}

bool CastleDecor::operator==(const CastleDecor& other) const
{
    return model == other.model && place == other.place;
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

    materials.Add(MakeMaterial("stone", 0, Color4(205, 200, 190, 255), Color4(160, 156, 150, 255), 2.0f, 6.5f, Fracture::Split, 1.8f, 2, 1.0f));
    materials.Add(MakeMaterial("sandstone", 0, Color4(234, 208, 162, 255), Color4(204, 174, 128, 255), 1.8f, 4.5f, Fracture::Split, 1.8f, 3, 1.0f));
    materials.Add(MakeMaterial("adobe", 7, Color4(200, 154, 106, 255), Color4(164, 120, 80, 255), 1.6f, 2.5f, Fracture::Crumble, 9.0f, 5, 0.8f));
    materials.Add(MakeMaterial("granite", 0, Color4(132, 138, 152, 255), Color4(98, 102, 116, 255), 2.6f, 12.0f, Fracture::Split, 1.8f, 2, 1.0f));
    materials.Add(MakeMaterial("timber", 1, Color4(140, 96, 58, 255), Color4(112, 74, 44, 255), 0.7f, 6.0f, Fracture::Split, 1.2f, 3, 0.7f));
    materials.Add(MakeMaterial("planks", 4, Color4(204, 156, 100, 255), Color4(172, 124, 76, 255), 0.6f, 3.0f, Fracture::Split, 1.0f, 3, 0.6f));
    materials.Add(MakeMaterial("glass", 5, Color4(206, 238, 252, 255), Color4(156, 208, 236, 255), 2.5f, 0.5f, Fracture::Shatter, 99.0f, 8, 0.35f));
    materials.Add(MakeMaterial("iron", 6, Color4(104, 108, 120, 255), Color4(76, 80, 90, 255), 7.8f, 40.0f, Fracture::Split, 3.0f, 2, 0.5f));
    materials.Add(MakeMaterial("tiles", 2, Color4(204, 62, 52, 255), Color4(170, 50, 44, 255), 1.0f, 2.5f, Fracture::Split, 1.4f, 3, 0.6f));
    materials.Add(MakeMaterial("barrel", 8, Color4(226, 160, 120, 255), Color4(196, 130, 96, 255), 0.8f, 1.2f, Fracture::Explode, 99.0f, 4, 0.7f));
    materials.Add(MakeMaterial("powder", 9, Color4(255, 255, 255, 255), Color4(236, 236, 236, 255), 1.0f, 1.0f, Fracture::Explode, 99.0f, 4, 0.7f));
    materials.Add(MakeMaterial("boards", 11, Color4(214, 176, 126, 255), Color4(176, 138, 96, 255), 0.55f, 2.2f, Fracture::Split, 1.1f, 3, 0.5f));
    materials.Add(MakeMaterial("steel", 16, Color4(255, 255, 255, 255), Color4(236, 236, 236, 255), 3.2f, 60.0f, Fracture::Split, 99.0f, 2, 0.45f));
    materials.Add(MakeMaterial("concrete", 19, Color4(226, 222, 212, 255), Color4(190, 186, 178, 255), 1.6f, 8.0f, Fracture::Split, 1.6f, 3, 0.9f));
    materials.Add(MakeMaterial("sheet", 18, Color4(255, 255, 255, 255), Color4(236, 236, 236, 255), 2.2f, 30.0f, Fracture::Split, 99.0f, 2, 0.4f));
    materials.Add(MakeMaterial("brick", 21, Color4(255, 250, 244, 255), Color4(222, 210, 200, 255), 1.9f, 5.5f, Fracture::Split, 1.8f, 3, 0.9f));
    materials.Add(MakeMaterial("dynamite", 22, Color4(255, 255, 255, 255), Color4(244, 244, 244, 255), 0.9f, 1.0f, Fracture::Explode, 99.0f, 3, 0.5f));
    materials.Add(MakeMaterial("gas", 22, Color4(255, 255, 255, 255), Color4(244, 244, 244, 255), 1.2f, 2.5f, Fracture::Explode, 99.0f, 3, 0.6f));
    materials.Add(MakeMaterial("chest", 23, Color4(255, 255, 255, 255), Color4(244, 244, 244, 255), 0.9f, 2.0f, Fracture::Crumble, 99.0f, 5, 0.6f));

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

    // The same length of a sub-step at any frame rate. A frame slower than a fixed step runs several of them, each
    // with the sub-steps counted here: counted by the whole frame they doubled and slowed the slow frames further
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

    mDrawTime = 0.0f;
}

// Events of every physics step: a frame may hold several of them
void Castle::OnFixedUpdate(float dt)
{
    if (mSelf != this || IsSweeping())
        return;

    ProcessHits();
    ProcessJoints();
}

void Castle::OnDraw()
{
    PerfMeter::Scope perfScope("castleDraw");
    if (mSelf != this)
        return;

    Timer timer;
    timer.Reset();

    // The ground takes the shadows and casts none: its own would keep the map redrawn over the whole field. Of the kit
    // only the cliffs and the boulders by the field cast shadows, all of them staying put
    bool shadows = SceneLighting::IsDrawingShadows();
    if (shadows)
    {
        if (SceneLighting::GetShadowLayer() != SceneLighting::ShadowLayer::Moving)
            DrawDecor(SceneLighting::GetPropsShadowMaterial(), mDecorCasters, -1);

        // The rest moves: it is in the map of the casters staying put no more than the ground is
        if (SceneLighting::GetShadowLayer() == SceneLighting::ShadowLayer::Still)
        {
            mDrawTime += timer.GetTime();
            return;
        }
    }

    // The pieces stay on the GPU in the space of their bodies, the palette places them; into the shadow map with the
    // material that places them too, the debris and the bending steel with the override of the map
    Ref<Material> pieceMaterial = shadows ? SceneLighting::GetPieceShadowMaterial() : SceneLighting::GetPieceMaterial();
    Ref<Material> plainMaterial = shadows ? Ref<Material>() : SceneLighting::GetPiecePlainMaterial();
    if (!shadows)
        UpdateBurnMaterial();

    if (mPalette && mPaletteDirty)
    {
        mPalette->OnChanged();
        mPaletteDirty = false;
    }

    if (pieceMaterial && mPalette)
    {
        o2Render.SetVertexDataBuffer(mPalette);
        for (auto& chunk : mChunks)
        {
            if (!chunk.mesh || chunk.mesh->polyCount == 0)
                continue;

            if (chunk.mesh->GetMaterial() != pieceMaterial)
                chunk.mesh->SetMaterial(pieceMaterial);

            chunk.mesh->Draw();
        }

        // The splinters with the cut-out material, in the view only: no shadows of the cards
        const Ref<Material>& splinterMaterial = SceneLighting::GetSplinterMaterial();
        if (!shadows && splinterMaterial && mSplinterMesh && mSplinterMesh->polyCount > 0)
        {
            if (mSplinterMesh->GetMaterial() != splinterMaterial)
                mSplinterMesh->SetMaterial(splinterMaterial);

            mSplinterMesh->Draw();
        }

        if (mPropMeshDirty)
            MakePropMesh();

        // The powder barrels and the loose props with their models; into the shadow map with the pieces' material
        const Ref<Material>& propMaterial = shadows ? pieceMaterial : SceneLighting::GetPiecePropsMaterial();
        if (mPropMesh && mPropMesh->polyCount > 0 && propMaterial)
        {
            if (mPropMesh->GetMaterial() != propMaterial)
                mPropMesh->SetMaterial(propMaterial);

            mPropMesh->Draw();
        }

        o2Render.SetVertexDataBuffer(nullptr);
    }

    if (mSkinMesh && mSkinMesh->polyCount > 0)
    {
        if (mSkinMesh->GetMaterial() != plainMaterial)
            mSkinMesh->SetMaterial(plainMaterial);

        mSkinMesh->Draw();
    }

    if (mActiveDebris > 0 && mDebrisMesh)
    {
        if (mDebrisMesh->GetMaterial() != plainMaterial)
            mDebrisMesh->SetMaterial(plainMaterial);

        mDebrisMesh->Draw();
    }

    // The cloth waves all the time; its shadow would keep the shadow map redrawn
    if (!mFlags.IsEmpty() && mClothMesh && !SceneLighting::IsDrawingShadows())
        mClothMesh->Draw();

    // The near pieces first hide the decor behind them; the decor with holes and the ground come after the rest
    if (!shadows)
    {
        const Ref<Material>& solid = SceneLighting::GetPropsSolidMaterial();
        DrawDecor(solid ? solid : SceneLighting::GetPropsMaterial(), mDecorMeshes.Count(), solid ? 0 : -1);

        mDrawnFrame = o2Time.GetCurrentFrame();
        if (!mGroundShown)
        {
            mGroundShown = true;
            SceneLighting::SetGroundDraw([this]() { DrawGround(); });
            SceneLighting::SetGroundBake([this](const Ref<Material>& material, const Vec2F& low, const Vec2F& high)
            {
                return BakeGround(material, low, high);
            });
            SceneLighting::SetCutPropsDraw(this, [this]()
            {
                if (mSelf == this && mDrawnFrame == o2Time.GetCurrentFrame() && SceneLighting::GetPropsSolidMaterial())
                    DrawDecor(SceneLighting::GetPropsMaterial(), mDecorMeshes.Count(), 1);
            });
        }

        if (mGlassShown != mHasGlass)
        {
            mGlassShown = mHasGlass;
            SceneLighting::SetGlassDraw(mHasGlass ? Function<void()>([this]() { DrawGlass(); }) : Function<void()>());
        }
    }

    mDrawTime += timer.GetTime();
}

// The decor meshes of the first count in the view, by the material: all of them (cut -1), the solid (0) or the ones
// with holes (1)
void Castle::DrawDecor(const Ref<Material>& material, int count, int cut)
{
    if (!material)
        return;

    static Vector<int> order;
    order.Clear();
    for (int i = 0; i < count && i < mDecorMeshes.Count(); i++)
    {
        if (cut >= 0 && i < mDecorCut.Count() && mDecorCut[i] != cut)
            continue;

        if (i < mDecorBounds.Count() && !SceneLighting::IsVisible(mDecorBounds[i]))
            continue;

        order.Add(i);
    }

    SceneLighting::SortNearFirst(order, mDecorBounds);
    for (int i : order)
    {
        if (mDecorMeshes[i]->GetMaterial() != material)
            mDecorMeshes[i]->SetMaterial(material);

        mDecorMeshes[i]->Draw();
    }
}

// The ground and the water over it, by the scene pass after the rest of the opaque world: only their pixels in sight
// are shaded
void Castle::DrawGround()
{
    if (mSelf != this || mDrawnFrame != o2Time.GetCurrentFrame())
        return;

    const Ref<Material>& material = SceneLighting::GetTerrainMaterial();
    for (int i = 0; mTerrainMesh && i < mTerrainPatches.Count(); i++)
    {
        if (!SceneLighting::IsVisible(mTerrainPatchBounds[i]))
            continue;

        if (mTerrainPatches[i]->GetMaterial() != material)
            mTerrainPatches[i]->SetMaterial(material);

        mTerrainPatches[i]->Draw();
    }

    if (mWaterMesh)
    {
        const Ref<Material>& water = SceneLighting::GetWaterMaterial();
        if (mWaterMesh->GetMaterial() != water)
            mWaterMesh->SetMaterial(water);

        mWaterMesh->Draw();
    }
}

// The patches of the ground over the world rectangle drawn with the material, for GroundCache to bake their colors
int Castle::BakeGround(const Ref<Material>& material, const Vec2F& low, const Vec2F& high)
{
    if (mSelf != this || !mTerrainMesh)
        return -1;

    int drawn = 0;
    for (int i = 0; i < mTerrainPatches.Count(); i++)
    {
        const AABB& bounds = mTerrainPatchBounds[i];
        if (bounds.max.x < low.x || bounds.min.x > high.x || bounds.max.y < low.y || bounds.min.y > high.y)
            continue;

        Ref<Material> own = mTerrainPatches[i]->GetMaterial();
        mTerrainPatches[i]->SetMaterial(material);
        mTerrainPatches[i]->Draw();
        mTerrainPatches[i]->SetMaterial(own);
        drawn++;
    }

    return drawn;
}

// The glass pieces again, see-through over the frame drawn behind them: called by the scene pass after the sky
void Castle::DrawGlass()
{
    const Ref<Material>& material = SceneLighting::GetGlassMaterial();
    if (mSelf != this || !material || !mPalette || mDrawnFrame != o2Time.GetCurrentFrame())
        return;

    o2Render.SetVertexDataBuffer(mPalette);
    for (auto& chunk : mChunks)
    {
        if (!chunk.glass || !chunk.mesh || chunk.mesh->polyCount == 0)
            continue;

        if (chunk.mesh->GetMaterial() != material)
            chunk.mesh->SetMaterial(material);

        chunk.mesh->Draw();
    }

    o2Render.SetVertexDataBuffer(nullptr);
}

SceneDrawableCategory Castle::GetSceneDrawableCategory() const
{
    return SceneDrawableCategory::Scene3D;
}

bool Castle::Get3DDrawableBounds(AABB& bounds)
{
    if (mSelf != this || mPieces.IsEmpty())
        return false;

    if (mTerrainMesh)
    {
        float width = terrainCell*(float)(mTerrainColumns - 1);
        float depth = terrainCell*(float)(mTerrainRows - 1);
        bounds = AABB(Vec3F(mTerrainCorner.x, mTerrainCorner.y, -100.0f),
                      Vec3F(mTerrainCorner.x + width, mTerrainCorner.y + depth, mBlueprint.boundsMax.z + drawMargin*3.0f));
        return true;
    }

    Vec3F margin(drawMargin, drawMargin, 0.0f);
    bounds = AABB(mOrigin + mBlueprint.boundsMin - margin, mOrigin + mBlueprint.boundsMax + margin + Vec3F(0.0f, 0.0f, drawMargin));
    return true;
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
                const char* terrains[] = { "field", "terraces", "cliff", "hills", "mounds", "valley", "hilltop", "ridge",
                                           "crag", "mountain", "pass", "banks", "hillfort" };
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

    // A part a frame: the level laid out and its ground shaped, the rain wearing the ground on a worker thread until it
    // is done, the ground's mesh and body, its decor, the structures on it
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

// Lets the fresh castle sit down on its contacts before it is shown; the places the pieces come to are their homes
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

float Castle::GetDestruction() const
{
    float total = 0.0f, destroyed = 0.0f;
    for (auto& stage : mStages)
    {
        total += stage.total;
        destroyed += stage.destroyed;
    }

    return total > 0.0f ? Math::Clamp01(destroyed/total) : 0.0f;
}

int Castle::GetStagesCount() const
{
    return mStages.Count();
}

float Castle::GetStageDestruction(int stage) const
{
    if (stage < 0 || stage >= mStages.Count() || mStages[stage].total <= 0.0f)
        return 0.0f;

    return Math::Clamp01(mStages[stage].destroyed/mStages[stage].total);
}

float Castle::GetStageFront(int stage) const
{
    return stage >= 0 && stage < mStages.Count() ? mStages[stage].zoneMin.y : 0.0f;
}

float Castle::GetStageBack(int stage) const
{
    return stage >= 0 && stage < mStages.Count() ? mStages[stage].max.y : 0.0f;
}

float Castle::GetStageWidth(int stage) const
{
    return stage >= 0 && stage < mStages.Count() ? mStages[stage].zoneMax.x - mStages[stage].zoneMin.x : 0.0f;
}

float Castle::GetStageHeight(int stage) const
{
    return stage >= 0 && stage < mStages.Count() ? mStages[stage].zoneMax.z - mStages[stage].base : 0.0f;
}

float Castle::GetStageCenterX(int stage) const
{
    return stage >= 0 && stage < mStages.Count() ? (mStages[stage].zoneMin.x + mStages[stage].zoneMax.x)*0.5f : 0.0f;
}

float Castle::GetStageBase(int stage) const
{
    return stage >= 0 && stage < mStages.Count() ? mStages[stage].base : 0.0f;
}

bool Castle::IsStageAcross(int stage) const
{
    return stage >= 0 && stage < mStages.Count() && mStages[stage].across;
}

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

String Castle::GetStageName(int stage) const
{
    return stage >= 0 && stage < mStages.Count() ? mStages[stage].name : String();
}

void Castle::SetFocusStage(int stage)
{
    mFocusStage = Math::Clamp(stage, 0, Math::Max(0, mStages.Count() - 1));
    ProtectStages();
    UpdateFocus();
}

// The stages after the one in play stand static: nothing moves them until their turn. Their joints were made for the
// bodies as they will be, so a stage turning dynamic again holds as built
void Castle::ProtectStages()
{
    bool released = false;
    for (auto& piece : mPieces)
    {
        if (!piece.alive || piece.rubble || piece.fixed || piece.decor || piece.outline >= 0 || !b3Body_IsValid(piece.body))
            continue;

        bool protect = protectAhead && piece.stage > mFocusStage;
        b3BodyType type = protect ? b3_staticBody : b3_dynamicBody;
        if (b3Body_GetType(piece.body) == type)
            continue;

        b3Body_SetType(piece.body, type);
        released = released || !protect;
    }

    // A body turning dynamic wakes the ones joined to it: they go back to sleep once all of them have turned
    if (!released || !startAsleep)
        return;

    for (auto& piece : mPieces)
    {
        if (piece.alive && !piece.rubble && piece.stage == mFocusStage && piece.collapse < 0.0f && b3Body_IsValid(piece.body) &&
            b3Body_GetType(piece.body) == b3_dynamicBody)
        {
            b3Body_SetAwake(piece.body, false);
            piece.awake = false;
        }
    }
}

// The shadows are kept sharp around the barriers still ahead and where their pieces fall
void Castle::UpdateFocus()
{
    if (mStages.IsEmpty())
        return;

    Vec3F min = mStages[mFocusStage].zoneMin;
    Vec3F max = mStages[mFocusStage].zoneMax;
    for (int i = mFocusStage + 1; i < mStages.Count(); i++)
    {
        min = Vec3F(Math::Min(min.x, mStages[i].zoneMin.x), Math::Min(min.y, mStages[i].zoneMin.y), Math::Min(min.z, mStages[i].base));
        max = Vec3F(Math::Max(max.x, mStages[i].zoneMax.x), Math::Max(max.y, mStages[i].zoneMax.y), Math::Max(max.z, mStages[i].zoneMax.z));
    }

    Vec3F around(shadowMargin, shadowMargin, 0.0f);
    SceneLighting::SetFocusPart(SceneLighting::castlePart, min - around, max + around + Vec3F(0.0f, 0.0f, shadowMargin*0.5f));
}

void Castle::DetonateExplosives()
{
    for (int i = 0; i < mPieces.Count(); i++)
    {
        if (mPieces[i].alive && !IsInert(mPieces[i]) && MaterialOf(mPieces[i].material).explosionRadius > 0.0f)
            StartBurning(i);
    }
}

// The charges at the foot of the stage go off before it comes down: puffs of dust and flashes round every structure
void Castle::BurstStage(int stage)
{
    if (stage < 0 || stage >= mStages.Count() || mStages[stage].taken)
        return;

    if (!impactDust && !Integration::IsHeadless())
        impactDust = AssetRef<ActorAsset>("Effects/GroundDust.proto");

    for (auto& part : mParts)
    {
        if (part.stage != stage || part.total <= 0.0f)
            continue;

        float width = part.zoneMax.x - part.zoneMin.x, depth = part.zoneMax.y - part.zoneMin.y;
        int along = Math::Clamp((int)(width/(unit*4.0f)), 1, 4);
        int across = Math::Clamp((int)(depth/(unit*4.0f)), 0, 2);
        float z = part.min.z + unit*0.5f;
        for (int side = 0; side < 2; side++)
        {
            float y = side == 0 ? part.zoneMin.y : part.zoneMax.y;
            for (int k = 0; k < along; k++)
            {
                Vec3F point(Math::Lerp(part.zoneMin.x, part.zoneMax.x, ((float)k + 0.5f)/(float)along), y, z);
                EffectPool::Play(impactDust, point);
                if (side == 0 && k == along/2)
                    SceneLighting::AddFlash(point + Vec3F(0.0f, 0.0f, unit), unit*5.0f, Color4(255, 190, 120, 255), 0.9f, 0.3f);
            }

            float x = side == 0 ? part.zoneMin.x : part.zoneMax.x;
            for (int k = 0; k < across; k++)
                EffectPool::Play(impactDust, Vec3F(x, Math::Lerp(part.zoneMin.y, part.zoneMax.y, ((float)k + 0.5f)/(float)across), z));
        }
    }

    mRumble += collapseRumble*0.6f;
}

// What stands of the stage loses its foot and slumps into a heap: the lowest courses of every structure crumble to
// dust, the joints let go and the rest falls in on itself. What was knocked down before only joins the heap
float Castle::CollapseStage(int stage)
{
    if (stage < 0 || stage >= mStages.Count() || mStages[stage].taken)
        return 0.0f;

    mStages[stage].taken = true;
    Vec3F middle = mOrigin + (mStages[stage].min + mStages[stage].max)*0.5f;
    SoundBank::PlayAt("collapse", middle, 0.9f);
    SoundBank::PlayAt("rubble", middle, 0.8f);
    SoundBank::Haptic("collapse");
    for (auto& part : mParts)
    {
        if (part.stage == stage)
            part.taken = true;
    }

    // The chests left pay now
    for (int i = 0; i < mPieces.Count(); i++)
    {
        if (mPieces[i].alive && !mPieces[i].rubble && mPieces[i].stage == stage && mPieces[i].loot > 0)
            BreakPiece(i);
    }

    ReleaseJoints(stage);

    for (int i = 0; i < mPieces.Count(); i++)
    {
        if (mPieces[i].alive && mPieces[i].passing && mPieces[i].stage == stage)
            RemoveQuietly(i);
    }

    // Dust along the foot of every structure
    if (!impactDust && !Integration::IsHeadless())
        impactDust = AssetRef<ActorAsset>("Effects/GroundDust.proto");

    for (auto& part : mParts)
    {
        if (part.stage != stage || part.total <= 0.0f || !impactDust)
            continue;

        int puffs = Math::Clamp((int)((part.zoneMax.x - part.zoneMin.x)/(unit*5.0f)), 1, 4);
        for (int k = 0; k < puffs; k++)
        {
            float x = Math::Lerp(part.zoneMin.x, part.zoneMax.x, ((float)k + 0.5f)/(float)puffs);
            EffectPool::Play(impactDust, Vec3F(x, (part.zoneMin.y + part.zoneMax.y)*0.5f, part.min.z + unit));
        }
    }

    // A big stage loses more of its pieces to dust: the ones that fall stay few enough for the physics of a phone
    int falling = 0;
    for (auto& piece : mPieces)
    {
        if (piece.alive && !piece.rubble && !piece.fixed && !piece.decor && piece.stage == stage && piece.outline < 0 &&
            piece.collapse < 0.0f)
            falling++;
    }

    float crumble = Math::Max(collapseCrumble, 1.0f - (float)collapseMaxFalling/Math::Max(1.0f, (float)falling*(1.0f - collapseFoot)));

    for (int i = 0; i < mPieces.Count(); i++)
    {
        Piece& piece = mPieces[i];
        if (!piece.alive || piece.rubble || piece.fixed || piece.decor || piece.stage != stage || piece.collapse >= 0.0f)
            continue;

        // Shards of glass go their own way and expire
        if (piece.outline >= 0)
            continue;

        piece.fuse = -1.0f;
        piece.vent = -1.0f;
        piece.lit = -1.0f;
        piece.burning = false;
        piece.collapse = mTime;

        const Stage& part = mParts[Math::Clamp(piece.part, 0, mParts.Count() - 1)];
        float height = Math::Max(part.max.z - part.min.z, 1.0f);
        float t = Math::Clamp01((piece.position.z - part.min.z)/height);
        bool standing = !piece.counted;

        // The foot and a share of the rest crumble to dust: the heap is lower than the structure was
        // Wide roof sheets would lie as big flat plates over the heap: most of them go
        float share = piece.kind == Kind::Roof || piece.kind == Kind::Glass ? Math::Max(crumble, 0.75f) : crumble;
        if (standing && piece.kind != Kind::Chest && (t < collapseFoot || Math::Random(0.0f, 1.0f) < share))
        {
            RemoveQuietly(i);
            continue;
        }

        if (standing)
        {
            Vec3F middle((part.zoneMin.x + part.zoneMax.x)*0.5f, (part.zoneMin.y + part.zoneMax.y)*0.5f, piece.position.z);
            Vec3F inward = middle - piece.position;
            inward.z = 0.0f;
            inward = inward.Length() > 1.0f ? inward.Normalized() : Vec3F();
            float angle = Math::Random(0.0f, Math::PI()*2.0f);
            Vec3F scatter(std::cos(angle), std::sin(angle), 0.0f);
            Vec3F direction = inward*collapseInward + scatter*(1.0f - collapseInward);
            float speed = collapseSpeed*(0.35f + 0.9f*t)*Math::Random(0.6f, 1.2f);
            Vec3F velocity = direction*speed + Vec3F(0.0f, 0.0f, -collapseSpeed*0.4f*t);

            b3Body_SetLinearVelocity(piece.body, PhysicsUtils::VectorToPhysics(velocity));
            b3Body_SetAngularVelocity(piece.body, b3Vec3{ RandomSigned()*collapseSpin, RandomSigned()*collapseSpin,
                                                          RandomSigned()*collapseSpin });
        }

        b3Body_SetAwake(piece.body, true);
        piece.awake = true;
        mCollapsing.Add(i);
    }

    // A pole that crumbled to dust has no body to wake
    for (auto& flag : mFlags)
    {
        if (flag.pole >= 0 && mPieces[flag.pole].stage == stage && mPieces[flag.pole].alive)
            b3Body_SetAwake(mPieces[flag.pole].body, true);
    }

    mRumble += collapseRumble;
    SceneLighting::MarkShadowsDirty();
    return rubbleSettle*0.6f;
}

// Pieces of the taken stages that came to rest freeze: once still, or once the settling time is over
void Castle::UpdateCollapse()
{
    for (int k = mCollapsing.Count() - 1; k >= 0; k--)
    {
        int index = mCollapsing[k];
        Piece& piece = mPieces[index];
        if (!piece.alive || piece.rubble)
        {
            mCollapsing.RemoveAt(k);
            continue;
        }

        if (b3Body_IsAwake(piece.body) && mTime - piece.collapse < rubbleSettle)
            continue;

        FreezePiece(index);
        mCollapsing.RemoveAt(k);
    }
}

// The piece stays drawn where it lies as a static body nothing but the pieces touch; a fragment moves out of its slot
// to the meshes of the rubble
void Castle::FreezePiece(int index)
{
    Piece& piece = mPieces[index];
    b3WorldTransform transform = b3Body_GetTransform(piece.body);
    WritePiece(piece, transform);

    // What sticks up out of the heap goes a moment later: the heap stays low before the battery
    if (PieceTop(piece, transform) - GetGroundHeight(piece.position.x, piece.position.y) > rubbleTrimHeight)
    {
        piece.vanish = mTime + Math::Random(0.0f, rubbleTrimSpread);
        mVanishing.Add(index);
    }

    b3Body_SetType(piece.body, b3_staticBody);
    uint64_t mask = PhysicsLayers::All & ~(PhysicsLayers::Projectile | PhysicsLayers::Wreck);
    PhysicsUtils::SetupShapes(piece.body, PhysicsLayers::Wreck, mask, false);

    piece.rubble = true;
    piece.awake = false;
    piece.burning = false;
    mRubbleCount++;

    if (piece.slot >= 0)
        MoveToRubbleChunk(piece);
}

// The top of the piece over the world: of its box turned as it lies, or by its reach for the other shapes
float Castle::PieceTop(const Piece& piece, const b3WorldTransform& transform) const
{
    if (piece.half.SqrLength() <= 0.0f)
        return piece.position.z + piece.reach;

    Rotation rotation(transform.q);
    float extent = 0.0f;
    for (int axis = 0; axis < 3; axis++)
        extent += Math::Abs((rotation*AxisVector(axis)).z)*At(piece.half, axis);

    return piece.position.z + extent;
}

// Trimmed rubble shrinks to nothing and is gone with a puff of dust, a couple of puffs a frame at most
void Castle::UpdateVanishing()
{
    int puffs = 0;
    for (int k = mVanishing.Count() - 1; k >= 0; k--)
    {
        int index = mVanishing[k];
        Piece& piece = mPieces[index];
        if (!piece.alive)
        {
            mVanishing.RemoveAt(k);
            continue;
        }

        if (mTime < piece.vanish)
            continue;

        float t = (mTime - piece.vanish)/Math::Max(rubbleVanishTime, 0.01f);
        if (t < 1.0f)
        {
            WritePiece(piece, b3Body_GetTransform(piece.body), 1.0f - t*t);
            continue;
        }

        if (puffs < 2 && piece.reach > unit*0.6f && !piece.ashen)
        {
            puffs++;
            EffectPool::Play(MaterialOf(piece.material).breakEffect, piece.position);
        }

        if (piece.rubble)
            mRubbleCount--;

        piece.rubble = false;
        RemoveQuietly(index);
        mVanishing.RemoveAt(k);
    }

    if (!mVanishing.IsEmpty())
        SceneLighting::MarkShadowsDirty();
}

void Castle::CrumbleToAsh(int index)
{
    Piece& piece = mPieces[index];
    if (!piece.alive)
        return;

    piece.burning = false;
    piece.ashen = true;
    CountDestroyed(piece);
    if (piece.vanish < 0.0f || piece.vanish > mTime)
    {
        piece.vanish = mTime;
        if (!mVanishing.Contains(index))
            mVanishing.Add(index);
    }

    // The ash falls from all of the piece, as its fire burned all over it: a long beam drops it along its length
    if (mEffectsThisFrame < breakEffectsPerFrame)
    {
        mEffectsThisFrame++;
        Vec3F half = piece.half.SqrLength() > 0.0f ? piece.half : Vec3F(piece.reach, piece.reach, piece.reach)*0.6f;
        Rotation turn;
        if (!B3_IS_NULL(piece.body) && b3Body_IsValid(piece.body))
            turn = Rotation(b3Body_GetTransform(piece.body).q);

        float longest = Math::Max(half.x, Math::Max(half.y, half.z))*2.0f;
        int count = Math::Clamp(Math::RoundToInt(longest/50.0f), 1, 4);
        for (int k = 0; k < count; k++)
        {
            float along = count > 1 ? ((float)k + 0.5f)/(float)count*2.0f - 1.0f : 0.0f;
            Vec3F local(Math::Random(-0.7f, 0.7f)*half.x, Math::Random(-0.7f, 0.7f)*half.y, Math::Random(-0.5f, 0.5f)*half.z);
            if (half.x >= half.y && half.x >= half.z)
                local.x = along*half.x*0.85f;
            else if (half.y >= half.z)
                local.y = along*half.y*0.85f;
            else
                local.z = along*half.z*0.85f;

            EffectPool::Play(ashEffect, piece.position + turn*local);
        }
    }
}

void Castle::MoveToRubbleChunk(Piece& piece)
{
    const int capacity = 200; // Fragments one mesh of the rubble holds
    if (mFragmentChunk < 0)
        return;

    // Both the vertices and the triangles of the next fragment have to fit: small fragments fill the triangles first
    if (mRubbleChunk < 0 || mRubbleVertices + kFragmentVertices > capacity*kFragmentVertices ||
        mRubbleTriangles + kFragmentTriangles > capacity*kFragmentTriangles)
    {
        TextureRef textureRef;
        if (texture)
            textureRef = texture->GetTextureSource().texture;

        Chunk chunk;
        chunk.glass = mHasGlass;
        chunk.mesh = mmake<Mesh>(textureRef, (UInt)(capacity*kFragmentVertices), (UInt)(capacity*kFragmentTriangles));
        chunk.mesh->vertexCount = 0;
        chunk.mesh->polyCount = 0;
        chunk.mesh->SetPersistent(true);
        mRubbleChunk = mChunks.Count();
        mChunks.Add(chunk);
        mRubbleVertices = 0;
        mRubbleTriangles = 0;
    }

    Mesh* from = mChunks[mFragmentChunk].mesh.Get();
    Mesh* to = mChunks[mRubbleChunk].mesh.Get();

    int slotBase = piece.slot*kFragmentVertices;
    memcpy(to->GetVertices<Vertex>() + mRubbleVertices, from->GetVertices<Vertex>() + piece.meshOffset, sizeof(Vertex)*(size_t)piece.vertexCount);

    const VertexIndex* slotIndexes = from->GetIndexes() + (size_t)piece.slot*kFragmentTriangles*3;
    VertexIndex* indexes = to->GetIndexes() + (size_t)mRubbleTriangles*3;
    int triangles = 0;
    for (int t = 0; t < kFragmentTriangles; t++)
    {
        const VertexIndex* corner = slotIndexes + t*3;
        if (corner[0] == corner[1] && corner[1] == corner[2])
            continue;

        for (int c = 0; c < 3; c++)
            indexes[triangles*3 + c] = (VertexIndex)((int)corner[c] - slotBase + mRubbleVertices);

        triangles++;
    }

    // The copy in the slot goes: its triangles fold into a point, the palette places the copy in the rubble
    VertexIndex* freed = from->GetIndexes() + (size_t)piece.slot*kFragmentTriangles*3;
    for (int i = 0; i < kFragmentTriangles*3; i++)
        freed[i] = (VertexIndex)slotBase;

    from->OnChanged();
    mFreeSlots.push_back(piece.slot);
    piece.slot = -1;
    piece.chunk = mRubbleChunk;
    piece.meshOffset = mRubbleVertices;

    mRubbleVertices += piece.vertexCount;
    mRubbleTriangles += triangles;
    to->vertexCount = (UInt)mRubbleVertices;
    to->polyCount = (UInt)mRubbleTriangles;
    to->OnChanged();
}

// The welds and ties of the pieces of the stage let go; the far parts of a long barrier hold on
void Castle::ReleaseJoints(int stage)
{
    for (auto& joint : mJoints)
    {
        if (!joint.alive || !b3Joint_IsValid(joint.id))
            continue;

        int a = FindPiece(b3Joint_GetBodyA(joint.id));
        int b = FindPiece(b3Joint_GetBodyB(joint.id));
        bool mineA = a >= 0 && mPieces[a].stage == stage && !mPieces[a].fixed;
        bool mineB = b >= 0 && mPieces[b].stage == stage && !mPieces[b].fixed;
        if (!mineA && !mineB)
            continue;

        b3DestroyJoint(joint.id, true);
        joint.alive = false;
        joint.flowing = false;
    }
}

int Castle::ClearRubbleAround(float x, float y, float radius)
{
    int cleared = 0;
    int puffs = 0;
    for (int i = 0; i < mPieces.Count(); i++)
    {
        Piece& piece = mPieces[i];
        if (!piece.alive || (!piece.rubble && piece.collapse < 0.0f))
            continue;

        float dx = piece.position.x - x, dy = piece.position.y - y;
        float reach = radius + piece.reach;
        if (dx*dx + dy*dy > reach*reach)
            continue;

        if (puffs < 2 && piece.reach > unit*0.7f)
        {
            puffs++;
            EffectPool::Play(MaterialOf(piece.material).breakEffect, piece.position);
        }

        if (piece.rubble)
            mRubbleCount--;

        piece.rubble = false;
        RemoveQuietly(i);
        cleared++;
    }

    if (cleared > 0)
        SceneLighting::MarkShadowsDirty();

    return cleared;
}

String Castle::GetStagePieces(int stage) const
{
    int pieces = 0, knocked = 0;
    for (auto& piece : mPieces)
    {
        if (piece.stage != stage || piece.weight <= 0.0f || piece.generation > 0)
            continue;

        pieces++;
        if (piece.counted)
            knocked++;
    }

    return String("{\"pieces\":") + String(pieces) + ",\"knocked\":" + String(knocked) + "}";
}

String Castle::GetSiteBox() const
{
    if (mParts.IsEmpty())
        return "{}";

    char buffer[192];
    snprintf(buffer, sizeof(buffer), "{\"x0\":%.1f,\"x1\":%.1f,\"y0\":%.1f,\"y1\":%.1f,\"top\":%.1f}", mSiteX0, mSiteX1,
             mSiteY0, mSiteY1, mSiteTop);
    return buffer;
}

float Castle::GetStageProgress(int stage, float goal) const
{
    float sum = 0.0f;
    int count = 0;
    for (auto& part : mParts)
    {
        if (part.stage != stage || part.total <= 0.0f || part.goalScale <= 0.0f)
            continue;

        float gone = 1.0f - part.standing/part.total;
        float height = Math::Max(part.max.z - part.min.z, 1.0f);
        float low = 1.0f - Math::Clamp01((part.top - part.min.z)/height);
        float down = Math::Min(gone/Math::Max(goal*part.goalScale, 0.01f),
                               low/Math::Max((1.0f - doneHeight)*part.goalScale, 0.01f));
        sum += Math::Min(1.0f, down);
        count++;
    }

    // A stage of static pieces only, as a dart board, is taken by its chests
    if (count == 0)
        return stage >= 0 && stage < mStages.Count() && GetStageChestsLeft(stage) == 0 ? 1.0f : 0.0f;

    return Math::Clamp01(sum/(float)count);
}

// What still stands of every structure: the weight of its pieces in their places and the height under which nearly
// all of it stands, so a lone brick left up top does not hold the structure up
void Castle::UpdateStanding()
{
    const int bins = 16;
    const float spare = 0.12f;
    const float toppledCos = 0.77f; // A piece of a toppling structure tilted past 40 degrees
    std::vector<float>& heights = mStandingBins;
    heights.assign(mParts.Count()*bins, 0.0f);

    for (auto& part : mParts)
        part.standing = 0.0f;

    for (auto& piece : mPieces)
    {
        if (!piece.alive || piece.counted || piece.weight <= 0.0f || piece.rubble || piece.collapse >= 0.0f ||
            piece.part < 0 || piece.part >= mParts.Count())
            continue;

        Stage& part = mParts[piece.part];
        if (part.topples && (piece.position - piece.home - piece.center).Length() > Math::Max(piece.reach*0.8f, unit*0.6f))
            continue;

        // A domino or a stone leaning on its neighbour is down too
        if (part.topples && piece.upLocal.SqrLength() > 0.5f && b3Body_IsValid(piece.body))
        {
            b3Vec3 up = b3RotateVector(b3Body_GetRotation(piece.body), b3Vec3{ piece.upLocal.x, piece.upLocal.y, piece.upLocal.z });
            if (up.z < toppledCos)
                continue;
        }

        part.standing += piece.weight;
        float height = Math::Max(part.max.z - part.min.z, 1.0f);
        int bin = Math::Clamp((int)((piece.position.z - part.min.z)/height*bins), 0, bins - 1);
        heights[piece.part*bins + bin] += piece.weight;
    }

    for (int i = 0; i < mParts.Count(); i++)
    {
        Stage& part = mParts[i];
        float above = 0.0f;
        int bin = bins - 1;
        while (bin >= 0 && above + heights[i*bins + bin] <= part.total*spare)
            above += heights[i*bins + bin--];

        part.top = part.min.z + (float)(bin + 1)/bins*Math::Max(part.max.z - part.min.z, 1.0f);
    }
}

int Castle::GetStagePartsCount(int stage) const
{
    int count = 0;
    for (auto& part : mParts)
        count += part.stage == stage && part.total > 0.0f ? 1 : 0;

    return count;
}

float Castle::GetStageWeight(int stage) const
{
    return stage >= 0 && stage < mStages.Count() ? mStages[stage].total : 0.0f;
}

int Castle::TakeHardHits()
{
    int hits = mHardHits;
    mHardHits = 0;
    return hits;
}

bool Castle::IsHard(const Piece& piece) const
{
    return piece.alive && piece.decor && piece.fixed && !piece.rubble;
}

void Castle::FlashHardWall(int part)
{
    if (mHardPart >= 0 && mHardPart != part)
    {
        mHardGlow = 0.0f;
        for (int i = 0; i < mPieces.Count(); i++)
        {
            if (mPieces[i].part == mHardPart && mPieces[i].decor)
                WritePaletteLook(i);
        }
    }

    mHardPart = part;
    mHardFlashEnd = mTime + Math::Max(hardWallFlash, 0.1f);
}

void Castle::FlashStage(int stage)
{
    if (mFlashStage >= 0 && mFlashStage != stage)
    {
        int old = mFlashStage;
        mFlashStage = -1;
        for (int i = 0; i < mPieces.Count(); i++)
        {
            if (mPieces[i].stage == old)
                WritePaletteLook(i);
        }
    }

    mFlashStage = stage;
    mFlashStart = mTime;
}

void Castle::UpdateStageFlash()
{
    if (mFlashStage < 0)
        return;

    // Two soft blinks over 1.3 seconds
    const float length = 1.3f;
    float t = mTime - mFlashStart;
    mStageGlow = t < length ? std::pow(std::abs(std::sin(t/length*2.0f*3.14159265f)), 1.5f) : 0.0f;
    for (int i = 0; i < mPieces.Count(); i++)
    {
        if (mPieces[i].stage == mFlashStage && mPieces[i].alive)
            WritePaletteLook(i);
    }

    if (t >= length)
        mFlashStage = -1;
}

void Castle::UpdateHardFlash()
{
    if (mHardPart < 0)
        return;

    float left = (mHardFlashEnd - mTime)/Math::Max(hardWallFlash, 0.1f);
    mHardGlow = left > 0.0f ? Math::Clamp01(left)*(0.75f + 0.25f*std::sin(mTime*14.0f)) : 0.0f;
    for (int i = 0; i < mPieces.Count(); i++)
    {
        if (mPieces[i].part == mHardPart && mPieces[i].decor)
            WritePaletteLook(i);
    }

    if (left <= 0.0f)
        mHardPart = -1;
}

int Castle::TakeProtectedHits()
{
    int hits = mProtectedHits;
    mProtectedHits = 0;
    return hits;
}

int Castle::GetRubbleCount() const
{
    return mRubbleCount;
}

int Castle::GetMeshesCount() const
{
    int count = 0;
    for (auto& chunk : mChunks)
        count += chunk.mesh && chunk.mesh->polyCount > 0 ? 1 : 0;

    return count;
}

int Castle::GetPartsCount() const
{
    return mParts.Count();
}

int Castle::GetPartStage(int part) const
{
    return part >= 0 && part < mParts.Count() ? mParts[part].stage : -1;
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

void Castle::ForgetShot(b3BodyId body)
{
    auto it = std::find(mTriggerShots.begin(), mTriggerShots.end(), b3StoreBodyId(body));
    if (it != mTriggerShots.end())
        mTriggerShots.erase(it);
}

int Castle::FindPiece(b3BodyId body) const
{
    if (body.index1 < 0 || body.index1 >= (int)mBodyToPiece.size())
        return -1;

    int index = mBodyToPiece[body.index1] - 1;
    if (index < 0 || index >= mPieces.Count())
        return -1;

    // The index may have been reused by a body of another owner
    const Piece& piece = mPieces[index];
    return piece.alive && piece.body.generation == body.generation ? index : -1;
}

bool Castle::IsBoulder(b3BodyId body) const
{
    int index = FindPiece(body);
    return index >= 0 && index < mBlueprint.pieces.Count() && mBlueprint.pieces[index].shape == Shape::Ball;
}

bool Castle::IsBoulderThrough(b3BodyId body) const
{
    return IsBoulder(body) && PhysicsUtils::PointToWorld(b3Body_GetPosition(body)).y < GetSiteFront();
}

float Castle::GetSiteFront() const
{
    float front = 1e9f;
    for (auto& part : mParts)
        front = Math::Min(front, part.min.y);

    return front;
}

const CastleMaterialInfo& Castle::MaterialOf(int material) const
{
    return materials[Math::Clamp(material, 0, materials.Count() - 1)];
}

Color4 Castle::PieceColor(const CastlePieceDef& def) const
{
    CastleTheme theme;
    if (!themes.IsEmpty())
        theme = themes[mBlueprint.theme%themes.Count()];

    const CastleMaterialInfo& material = MaterialOf(def.material);
    Color4 light = material.light;
    Color4 dark = material.dark;

    if (def.paint.a > 0)
        return CastleGeometry::Shade(def.paint, 1.0f + shadeJitter*0.5f*RandomSigned());

    if (def.kind == Kind::Pole)
        return poleColor;

    // Paints of steel and sheets by the tint: girder red, slate, graphite, rust, white, yellow
    if (def.material == M::Steel || def.material == M::Sheet)
    {
        const Color4 steel[] = { Color4(232, 106, 66, 255), Color4(124, 146, 176, 255), Color4(104, 108, 120, 255),
                                 Color4(214, 150, 112, 255), Color4(232, 234, 238, 255), Color4(240, 190, 64, 255) };
        const Color4 sheet[] = { Color4(204, 214, 224, 255), Color4(212, 92, 76, 255), Color4(106, 164, 118, 255),
                                 Color4(214, 150, 112, 255), Color4(96, 140, 204, 255), Color4(238, 238, 232, 255) };
        Color4 color = def.material == M::Steel ? steel[def.tint%6] : sheet[def.tint%6];
        return CastleGeometry::Shade(color, 1.0f + shadeJitter*0.6f*RandomSigned());
    }

    if (def.material == M::Stone)
    {
        light = theme.stoneLight;
        dark = theme.stoneDark;
    }
    else if (def.material == M::Tiles)
    {
        light = theme.roof;
        dark = CastleGeometry::Shade(theme.roof, 0.86f);
    }

    switch (def.kind)
    {
        case Kind::Brick:
        {
            Color4 color = MixColors(light, dark, (float)Math::Min(def.tint, 3)/3.0f);
            if (def.tint == 4)
                color = CastleGeometry::Shade(light, 1.07f);
            else if (def.tint == 5)
                color = CastleGeometry::Shade(dark, 0.86f);

            return CastleGeometry::Shade(color, 1.0f + shadeJitter*RandomSigned());
        }
        case Kind::Door: return def.material == M::Planks ? CastleGeometry::Shade(dark, 0.8f) : light;
        default: return def.tint%2 == 1 ? dark : (def.tint == 2 ? CastleGeometry::Shade(dark, 0.9f) : light);
    }
}

float Castle::PieceWeight(const CastlePieceDef& def) const
{
    if (def.kind == Kind::Explosive || def.kind == Kind::Chest)
        return 0.0f;

    float cube = unit*unit*unit;
    switch (def.shape)
    {
        case Shape::Box: return def.size.x*def.size.y*def.size.z/cube*(def.kind == Kind::Glass ? 0.5f : 1.0f);
        case Shape::Slab: return def.size.x*def.size.y*def.size.z/cube*2.0f;
        default: break;
    }

    // A block of a polygonal wall weighs as much as it is: its outline from above times its height
    if (def.style == CastlePieceDef::blockStyle)
    {
        int count = def.points.Count()/2;
        float area = 0.0f;
        for (int i = 0; i < count; i++)
        {
            const Vec3F& a = def.points[i];
            const Vec3F& b = def.points[(i + 1)%count];
            area += a.x*b.y - a.y*b.x;
        }

        return Math::Abs(area)*0.5f*def.size.z/cube;
    }

    return def.size.x*def.size.y*def.size.z*0.4f/cube;
}

// Part of the texture a tile of the strip takes; the picture itself may be a part of an atlas page
RectF Castle::TileRect(int tile) const
{
    RectF rect = CastleGeometry::TileRect(tile, kTileColumns, kTileRows, tileMargin);
    RectF part = SceneLighting::GetTextureRect(texture);

    RectF result;
    result.left = Math::Lerp(part.left, part.right, rect.left);
    result.right = Math::Lerp(part.left, part.right, rect.right);
    result.bottom = Math::Lerp(part.bottom, part.top, rect.bottom);
    result.top = Math::Lerp(part.bottom, part.top, rect.top);
    return result;
}

CastleGeometry::Look Castle::LookOf(int material) const
{
    return LookOfPiece(material, MaterialOf(material).tile);
}

CastleGeometry::Look Castle::LookOfPiece(int material, int tile) const
{
    CastleGeometry::Look look;
    look.tile = mTiles[Math::Clamp(tile, 0, kTiles - 1)];

    bool masonry = material <= M::Granite || material == M::Brick || material == M::Concrete;
    look.rim = masonry ? brickRim : 3.0f;
    look.rimShade = masonry ? brickRimShade : 0.84f;
    look.rimLean = masonry ? brickRimLean : 0.25f;

    if (material == M::Glass || material == M::Powder || material == M::Chest || material == M::Dynamite)
    {
        look.rim = 2.0f;
        look.rimShade = 0.9f;
    }
    else if (material == M::Steel || material == M::Sheet)
    {
        look.rim = 2.0f;
        look.rimShade = 0.78f;
        look.rimLean = 0.5f;
    }
    else if (material == M::Concrete)
        look.rimShade = 0.86f;

    return look;
}

bool Castle::IsWood(int material) const
{
    return material == M::Timber || material == M::Planks || material == M::Boards;
}

b3BodyId Castle::MakeBody(const Vec3F& position, const Quat& rotation, bool fixed)
{
    b3BodyDef bodyDef = b3DefaultBodyDef();
    bodyDef.type = fixed ? b3_staticBody : b3_dynamicBody;
    bodyDef.position = PhysicsUtils::ToPhysics(position);
    bodyDef.rotation = ToPhysics(rotation);
    bodyDef.angularDamping = 0.05f;
    bodyDef.sleepThreshold = sleepSpeed;
    return b3CreateBody(o2Physics3D.GetWorldId(), &bodyDef);
}

void Castle::BuildPieces()
{
    int count = mBlueprint.pieces.Count();

    std::vector<UInt> indexes;
    std::vector<int> firstIndexes;
    indexes.reserve((size_t)count*kBoxTriangles*3);
    firstIndexes.reserve((size_t)count + 1);
    mVertices.reserve((size_t)count*kBoxVertices);
    mPieces.Reserve(count + maxFragments);

    mTiles.clear();
    for (int i = 0; i < kTiles; i++)
        mTiles.push_back(TileRect(i));

    for (int i = 0; i < count; i++)
    {
        firstIndexes.push_back((int)indexes.size());
        BuildPiece(i, mBlueprint.pieces[i], indexes);
    }

    firstIndexes.push_back((int)indexes.size());
    BuildChunks(firstIndexes, indexes);
    BuildPropMesh();

    // A prop whose place is taken by a wall or another prop moves a little aside, off the paths, or is left out
    const Vec2F nudges[] = { Vec2F(0.0f, 0.0f), Vec2F(40.0f, 0.0f), Vec2F(-40.0f, 0.0f), Vec2F(0.0f, 40.0f),
                             Vec2F(0.0f, -40.0f), Vec2F(70.0f, 45.0f), Vec2F(-70.0f, 45.0f), Vec2F(70.0f, -45.0f),
                             Vec2F(-70.0f, -45.0f) };
    for (auto& prop : mPendingProps)
    {
        float sink = prop.position.z - GetGroundHeight(prop.position.x, prop.position.y);
        for (auto& nudge : nudges)
        {
            Vec3F at(prop.position.x + nudge.x, prop.position.y + nudge.y, 0.0f);
            if (nudge.SqrLength() > 0.0f && IsOnGroundWay(Vec2F(at.x, at.y), 20.0f))
                continue;

            at.z = GetGroundHeight(at.x, at.y) + sink;
            if (IsPropSpotFree(prop.model, at, prop.yaw, prop.scale))
            {
                AddLooseProp(prop.model, at, prop.yaw, prop.scale);
                break;
            }
        }
    }

    mPendingProps.clear();

    // A retry of the level builds the castle anew: the props of the land the scenery gave stand where they stood
    for (auto& prop : mSceneryProps)
    {
        if (AddLooseProp(prop.model, prop.position, prop.yaw, prop.scale))
            mPieces.Last().scenery = true;
    }
}

// A chest of gold: a body, a rounded lid along its long side, two iron bands over both and a golden lock in front
void Castle::AddChest(std::vector<UInt>& indexes, const Vec3F& min, const Vec3F& max, const Color4& color,
                      const CastleGeometry::Look& look)
{
    bool alongX = max.x - min.x >= max.y - min.y;
    float height = max.z - min.z;
    float bodyTop = min.z + height*0.6f;
    CastleGeometry::AddBox(mVertices, indexes, min, Vec3F(max.x, max.y, bodyTop), color, look);

    // The lid: a half of a cylinder lying along the long side, its ends the rings of a prism
    auto lid = [&](float from, float to, float grow, const Color4& tone)
    {
        const int steps = 7;
        float across0 = alongX ? min.y : min.x;
        float across1 = alongX ? max.y : max.x;
        float middle = (across0 + across1)*0.5f;
        float radius = (across1 - across0)*0.5f*grow;
        float rise = (max.z - bodyTop)*grow;
        float base = bodyTop - (grow - 1.0f)*height*0.05f;
        Vector<Vec3F> points;
        for (int ring = 0; ring < 2; ring++)
        {
            float along = ring == 0 ? from : to;
            for (int k = 0; k <= steps; k++)
            {
                // Counter-clockwise seen from the far end: from one side over the top to the other
                float angle = Math::PI()*(float)k/(float)steps;
                float across = middle + std::cos(angle)*radius*(alongX ? 1.0f : -1.0f);
                float up = base + std::sin(angle)*rise;
                points.Add(alongX ? Vec3F(along, across, up) : Vec3F(across, along, up));
            }
        }

        CastleGeometry::AddPrism(mVertices, indexes, points, tone, look, unit);
    };

    float length0 = alongX ? min.x : min.y;
    float length1 = alongX ? max.x : max.y;
    float length = length1 - length0;
    lid(length0, length1, 1.0f, CastleGeometry::Shade(color, 1.05f));

    // The bands of iron round the body and over the lid
    Color4 iron(62, 58, 60, 255);
    float band = Math::Max(length*0.07f, 2.0f);
    float out = Math::Min(max.x - min.x, max.y - min.y)*0.03f;
    for (float at : { 0.22f, 0.78f })
    {
        float a = length0 + length*at - band*0.5f;
        float b = a + band;
        Vec3F bandMin = alongX ? Vec3F(a, min.y - out, min.z) : Vec3F(min.x - out, a, min.z);
        Vec3F bandMax = alongX ? Vec3F(b, max.y + out, bodyTop) : Vec3F(max.x + out, b, bodyTop);
        CastleGeometry::AddBox(mVertices, indexes, bandMin, bandMax, iron, look);
        lid(a, b, 1.06f, iron);
    }

    // The lock on the side that faces the battery, under the lid
    Color4 gold(236, 186, 64, 255);
    float lockHalf = Math::Min(length*0.08f, height*0.16f);
    float lockTop = bodyTop + lockHalf*0.4f;
    float middle = (length0 + length1)*0.5f;
    Vec3F lockMin = alongX ? Vec3F(middle - lockHalf, min.y - out*2.0f, lockTop - lockHalf*2.0f) :
        Vec3F(min.x - out*2.0f, middle - lockHalf, lockTop - lockHalf*2.0f);
    Vec3F lockMax = alongX ? Vec3F(middle + lockHalf, min.y, lockTop) : Vec3F(min.x, middle + lockHalf, lockTop);
    CastleGeometry::AddBox(mVertices, indexes, lockMin, lockMax, gold, look);
}

void Castle::BuildPropMesh()
{
    const Mesh3DAsset* model = barrelModel ? barrelModel.Get() : nullptr;
    if (!model || model->vertices.IsEmpty() || model->indices.IsEmpty())
        return;

    for (int i = 0; i < mPieces.Count(); i++)
    {
        Piece& piece = mPieces[i];
        if (piece.kind != Kind::Explosive || piece.material != M::Barrel || piece.vertexCount == 0 || piece.chunk < 0)
            continue;

        // The model fills the box of the prism it stands for
        const PieceVertex* own = &mVertices[(size_t)piece.sourceVertex];
        Vec3F boxMin = own[0].position, boxMax = own[0].position;
        for (int k = 1; k < piece.vertexCount; k++)
        {
            const Vec3F& p = own[k].position;
            boxMin = Vec3F(Math::Min(boxMin.x, p.x), Math::Min(boxMin.y, p.y), Math::Min(boxMin.z, p.z));
            boxMax = Vec3F(Math::Max(boxMax.x, p.x), Math::Max(boxMax.y, p.y), Math::Max(boxMax.z, p.z));
        }

        AddPropModel(*model, boxMin, boxMax, i);

        // Its prism stays in the chunk for the chips it leaves, folded into a point
        auto& chunk = mChunks[piece.chunk];
        VertexIndex* chunkIndexes = chunk.mesh->GetIndexes() + piece.firstIndex;
        for (int k = 0; k < piece.indexCount; k++)
            chunkIndexes[k] = (VertexIndex)piece.meshOffset;

        chunk.mesh->OnChanged();
    }

    MakePropMesh();
}

void Castle::AddPropModel(const Mesh3DAsset& model, const Vec3F& boxMin, const Vec3F& boxMax, int piece)
{
    if (model.vertices.IsEmpty() || model.indices.IsEmpty())
        return;

    Vec3F modelMin = model.vertices[0], modelMax = model.vertices[0];
    for (auto& point : model.vertices)
    {
        modelMin = Vec3F(Math::Min(modelMin.x, point.x), Math::Min(modelMin.y, point.y), Math::Min(modelMin.z, point.z));
        modelMax = Vec3F(Math::Max(modelMax.x, point.x), Math::Max(modelMax.y, point.y), Math::Max(modelMax.z, point.z));
    }

    Vec3F scale((boxMax.x - boxMin.x)/Math::Max(modelMax.x - modelMin.x, 1e-3f),
                (boxMax.y - boxMin.y)/Math::Max(modelMax.y - modelMin.y, 1e-3f),
                (boxMax.z - boxMin.z)/Math::Max(modelMax.z - modelMin.z, 1e-3f));
    float encode = 1.0f + (float)piece;
    UInt white = Color4::White().ABGR();
    size_t base = mPropVertices.size();
    for (int k = 0; k < model.vertices.Count(); k++)
    {
        const Vec3F& point = model.vertices[k];
        Vec3F at = boxMin + Vec3F((point.x - modelMin.x)*scale.x, (point.y - modelMin.y)*scale.y, (point.z - modelMin.z)*scale.z);
        Vec3F normal = k < model.normals.Count() ? model.normals[k] : Vec3F(0.0f, 0.0f, 1.0f);
        normal = Vec3F(normal.x/Math::Max(scale.x, 1e-3f), normal.y/Math::Max(scale.y, 1e-3f), normal.z/Math::Max(scale.z, 1e-3f)).Normalized();
        Vec2F uv = k < model.uvs.Count() ? model.uvs[k] : Vec2F();

        Vertex vertex(at.x, at.y, at.z, white, uv.x, uv.y);
        vertex.nx = normal.x*encode;
        vertex.ny = normal.y*encode;
        vertex.nz = normal.z*encode;
        mPropVertices.push_back(vertex);
    }

    size_t firstIndex = mPropIndexes.size();
    for (auto index : model.indices)
        mPropIndexes.push_back((VertexIndex)(base + index));

    TwoSided::AddBackFaces(mPropVertices, mPropIndexes, firstIndex, [](const Vertex& vertex) { return &vertex.x; });
    mPropMeshDirty = true;
}

void Castle::MakePropMesh()
{
    mPropMeshDirty = false;
    mPropMesh = nullptr;
    if (mPropVertices.empty())
        return;

    mPropMesh = mmake<Mesh>(TextureRef(), (UInt)mPropVertices.size(), (UInt)(mPropIndexes.size()/3));
    Vertex* out = mPropMesh->GetVertices<Vertex>();
    VertexIndex* outIndexes = mPropMesh->GetIndexes();
    for (size_t k = 0; k < mPropVertices.size(); k++)
        out[k] = mPropVertices[k];

    for (size_t k = 0; k < mPropIndexes.size(); k++)
        outIndexes[k] = mPropIndexes[k];

    mPropMesh->vertexCount = (UInt)mPropVertices.size();
    mPropMesh->polyCount = (UInt)(mPropIndexes.size()/3);
    mPropMesh->SetPersistent(true);
}

String Castle::GetLooseProps() const
{
    String json = "[";
    for (auto& piece : mPieces)
    {
        if (!piece.alive || !piece.decor || piece.fixed || piece.part >= 0)
            continue;

        if (json.Length() > 1)
            json += ",";

        json += String("{\"x\":") + String(piece.position.x) + ",\"y\":" + String(piece.position.y) + ",\"z\":" +
            String(piece.position.z) + "}";
    }

    return json + "]";
}

void Castle::PropBox(const Mesh3DAsset& model, const Vec3F& at, float yaw, const Vec3F& scale, Vec3F& center, Vec3F& half)
{
    Vec3F modelMin = model.vertices[0], modelMax = model.vertices[0];
    for (auto& point : model.vertices)
    {
        modelMin = Vec3F(Math::Min(modelMin.x, point.x), Math::Min(modelMin.y, point.y), Math::Min(modelMin.z, point.z));
        modelMax = Vec3F(Math::Max(modelMax.x, point.x), Math::Max(modelMax.y, point.y), Math::Max(modelMax.z, point.z));
    }

    Vec3F size((modelMax.x - modelMin.x)*scale.x, (modelMax.y - modelMin.y)*scale.y, (modelMax.z - modelMin.z)*scale.z);
    half = Vec3F(Math::Max(size.x*0.5f, 4.0f), Math::Max(size.y*0.5f, 4.0f), Math::Max(size.z*0.5f, 4.0f));

    // The body stands at the middle of the model's box, turned by the yaw
    Vec3F middle(((modelMin.x + modelMax.x)*0.5f)*scale.x, ((modelMin.y + modelMax.y)*0.5f)*scale.y, modelMin.z*scale.z + half.z);
    float c = std::cos(yaw), s = std::sin(yaw);
    center = at + Vec3F(middle.x*c - middle.y*s, middle.x*s + middle.y*c, middle.z);
}

void Castle::PieceBounds(const Piece& piece, Vec3F& low, Vec3F& high) const
{
    Vec3F half = piece.half.SqrLength() > 0.0f ? piece.half : Vec3F(piece.reach, piece.reach, piece.reach)*0.7f;
    Vec3F extent = half;
    if (!B3_IS_NULL(piece.body) && b3Body_IsValid(piece.body))
    {
        Rotation turn(b3Body_GetTransform(piece.body).q);
        extent = Vec3F(std::abs(turn.m[0])*half.x + std::abs(turn.m[1])*half.y + std::abs(turn.m[2])*half.z,
                       std::abs(turn.m[3])*half.x + std::abs(turn.m[4])*half.y + std::abs(turn.m[5])*half.z,
                       std::abs(turn.m[6])*half.x + std::abs(turn.m[7])*half.y + std::abs(turn.m[8])*half.z);
    }

    low = piece.position - extent;
    high = piece.position + extent;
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
    int count = (int)road.size();
    std::vector<float> heights((size_t)count);
    for (int i = 0; i < count; i++)
        heights[(size_t)i] = GetGroundHeight(road[(size_t)i].x, road[(size_t)i].y);

    // Under the water, or lower than the ground on both sides of it by more than a man's height; a wide valley is not
    // a ditch: the banks are looked for within about half a moat each way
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

        Vec3F a(road[(size_t)from].x, road[(size_t)from].y, heights[(size_t)from]);
        Vec3F b(road[(size_t)to].x, road[(size_t)to].y, heights[(size_t)to]);
        float length = Vec2F(b.x - a.x, b.y - a.y).Length();
        if (length < 120.0f || length > 1100.0f)
            continue;

        banks.push_back(a);
        banks.push_back(b);
    }
}

bool Castle::IsPropSpotFree(const Mesh3DAsset* model, const Vec3F& at, float yaw, const Vec3F& scale) const
{
    if (!model || model->vertices.IsEmpty())
        return false;


    Vec3F center, half;
    PropBox(*model, at, yaw, scale, center, half);
    float c = std::abs(std::cos(yaw)), s = std::abs(std::sin(yaw));
    Vec3F extent(c*half.x + s*half.y, s*half.x + c*half.y, half.z);
    float radius = std::sqrt(half.x*half.x + half.y*half.y);
    const float margin = 12.0f; // Clear of the walls: a prop is not pressed into them when its body wakes
    const float apart = 8.0f;   // ... and of the other props

    for (auto& piece : mPieces)
    {
        if (!piece.alive || piece.rubble)
            continue;

        Vec2F offset(piece.position.x - center.x, piece.position.y - center.y);
        if (piece.loose)
        {
            // Two props keep their footprints apart: the rounds of their boxes nearly touch at most
            float other = std::sqrt(piece.half.x*piece.half.x + piece.half.y*piece.half.y);
            float need = (radius + other)*0.95f + apart;
            if (offset.SqrLength() < need*need)
                return false;

            continue;
        }

        float far = piece.reach*1.8f + radius + margin;
        if (offset.SqrLength() > far*far)
            continue;

        Vec3F low, high;
        PieceBounds(piece, low, high);
        if (center.x + extent.x + margin > low.x && center.x - extent.x - margin < high.x &&
            center.y + extent.y + margin > low.y && center.y - extent.y - margin < high.y &&
            center.z + extent.z > low.z && center.z - extent.z < high.z)
        {
            return false;
        }
    }

    return true;
}

String Castle::AuditLooseProps() const
{
    int count = 0, moved = 0, inPieces = 0, pressed = 0;
    for (int i = 0; i < mPieces.Count(); i++)
    {
        const Piece& prop = mPieces[i];
        if (!prop.alive || !prop.loose)
            continue;

        count++;
        if ((prop.position - prop.home).Length() > 12.0f)
            moved++;

        Vec3F low, high;
        PieceBounds(prop, low, high);
        for (int j = 0; j < mPieces.Count(); j++)
        {
            const Piece& piece = mPieces[j];
            if (j == i || !piece.alive || piece.rubble)
                continue;

            Vec3F otherLow, otherHigh;
            PieceBounds(piece, otherLow, otherHigh);

            // Overlap deeper than a few units on every axis: resting against something is fine
            const float depth = 4.0f;
            bool overlap = high.x - depth > otherLow.x && low.x + depth < otherHigh.x && high.y - depth > otherLow.y &&
                low.y + depth < otherHigh.y && high.z - depth > otherLow.z && low.z + depth < otherHigh.z;
            if (!overlap)
                continue;

            if (!piece.loose)
            {
                inPieces++;
                break;
            }

            if (j > i)
                pressed++;
        }
    }

    return String("{\"count\":") + String(count) + ",\"moved\":" + String(moved) + ",\"inPieces\":" + String(inPieces) +
        ",\"pressed\":" + String(pressed) + "}";
}

bool Castle::AddSceneryProp(const Mesh3DAsset* model, const Vec3F& at, float yaw, const Vec3F& scale)
{
    if (!AddLooseProp(model, at, yaw, scale))
        return false;

    PendingProp prop;
    prop.model = model;
    prop.position = at;
    prop.yaw = yaw;
    prop.scale = scale;
    mSceneryProps.push_back(prop);
    mPieces.Last().scenery = true;
    return true;
}

void Castle::ClearSceneryProps()
{
    mSceneryProps.clear();
    for (int i = 0; i < mPieces.Count(); i++)
    {
        Piece& piece = mPieces[i];
        if (!piece.scenery || !piece.alive)
            continue;

        if (b3Body_IsValid(piece.body))
        {
            if (piece.body.index1 < (int)mBodyToPiece.size())
                mBodyToPiece[piece.body.index1] = 0;

            b3DestroyBody(piece.body);
        }

        piece.body = b3_nullBodyId;
        piece.alive = false;
        HidePalette(i);
        mLooseProps--;
    }
}

bool Castle::AddLooseProp(const Mesh3DAsset* model, const Vec3F& at, float yaw, const Vec3F& scale)
{
    if (!model || model->vertices.IsEmpty() || model->indices.IsEmpty() || mLooseProps >= maxLooseProps || mPieces.IsEmpty() ||
        !IsPropSpotFree(model, at, yaw, scale))
    {
        return false;
    }

    Vec3F center, half;
    PropBox(*model, at, yaw, scale, center, half);
    Quat turn = Quat::FromAxisAngle(Vec3F(0.0f, 0.0f, 1.0f), yaw);

    b3BodyDef bodyDef = b3DefaultBodyDef();
    bodyDef.type = b3_dynamicBody;
    bodyDef.position = PhysicsUtils::ToPhysics(center);
    bodyDef.rotation = b3Quat{ { turn.x, turn.y, turn.z }, turn.w };
    bodyDef.isAwake = false;
    bodyDef.sleepThreshold = sleepSpeed;

    Piece piece;
    piece.body = b3CreateBody(o2Physics3D.GetWorldId(), &bodyDef);
    piece.material = M::Planks;
    piece.stage = 0;
    piece.part = -1;
    piece.home = center;
    piece.position = center;
    piece.half = half;
    piece.reach = Math::Max(half.x, Math::Max(half.y, half.z));
    piece.weight = 0.0f;
    piece.counted = true;
    piece.decor = true;
    piece.loose = true;
    piece.strength = loosePropStrength;
    piece.shade = 1.0f;
    piece.color = Color4(176, 128, 84, 255);
    piece.alive = true;

    float toPhysics = 1.0f/PhysicsUtils::Scale();
    b3ShapeDef shapeDef = MakeShapeDef(loosePropDensity, 0.8f, 0.1f, PhysicsLayers::Piece, PhysicsLayers::All, true);
    b3BoxHull hull = b3MakeBoxHull(half.x*toPhysics, half.y*toPhysics, half.z*toPhysics);
    b3CreateHullShape(piece.body, &shapeDef, &hull.base);

    int index = mPieces.Count();
    EnsurePalette(index + 1);
    if (piece.body.index1 >= (int)mBodyToPiece.size())
        mBodyToPiece.resize((size_t)piece.body.index1 + 256, 0);

    mBodyToPiece[piece.body.index1] = index + 1;
    mPieces.Add(piece);
    WritePiece(mPieces.Last(), b3Body_GetTransform(piece.body));
    WritePaletteLook(index);

    // The model in the space of the body: its box around the body's middle
    AddPropModel(*model, -half, half, index);
    mLooseProps++;
    return true;
}

void Castle::BuildPiece(int index, const CastlePieceDef& def, std::vector<UInt>& indexes)
{
    const CastleMaterialInfo& material = MaterialOf(def.material);

    Piece piece;
    piece.material = def.material;
    piece.kind = def.kind;
    piece.stage = def.stage;
    piece.part = def.part;
    piece.decor = def.decor;
    piece.passing = def.passing;
    piece.color = PieceColor(def);
    piece.tile = material.tile + (material.tileVariants > 1 ? def.tint%material.tileVariants : 0);
    piece.loot = def.loot;

    // Glass of offices and factories, rusty steel and sheets
    if (def.kind == Kind::Glass && def.style == 1)
        piece.tile = 20;
    else if (def.material == M::Steel && def.tint%6 == 3)
        piece.tile = 17;

    if (def.look >= 0)
        piece.tile = def.look;

    piece.trigger = def.trigger;
    piece.thrust = def.thrust;
    piece.lift = def.lift;

    if (piece.loot > 0)
    {
        mLootLeft += piece.loot;
        mChestsLeft++;
        if (piece.stage >= 0)
        {
            while (mStageChests.Count() <= piece.stage)
            {
                mStageChests.Add(0);
                mStageChestsLeft.Add(0);
            }

            mStageChests[piece.stage]++;
            mStageChestsLeft[piece.stage]++;
        }
    }
    piece.home = mOrigin + def.position;
    piece.reach = Math::Max(def.size.x, Math::Max(def.size.y, def.size.z))*0.5f;
    piece.sourceVertex = (int)mVertices.size();
    piece.fixed = def.fixed;
    piece.weight = def.fixed ? 0.0f : PieceWeight(def);

    // A brick-sized piece takes the strength of its material; bigger ones a bit more
    float size = Math::Max(def.size.x, Math::Max(def.size.y, def.size.z))/(unit*2.0f);
    piece.strength = material.strength*def.strength*Math::Clamp(0.6f + 0.4f*size, 0.5f, 2.5f);

    CastleGeometry::Look look = LookOfPiece(def.material, piece.tile);
    piece.body = MakeBody(piece.home, def.rotation, def.fixed);
    b3Vec3 upLocal = b3InvRotateVector(b3Body_GetRotation(piece.body), b3Vec3{ 0.0f, 0.0f, 1.0f });
    piece.upLocal = Vec3F(upLocal.x, upLocal.y, upLocal.z);

    // A plaque shows one cell of its tile: a number of a dart board
    if (def.cell >= 0)
    {
        RectF tile = look.tile;
        int column = def.cell%5;
        int row = def.cell/5%4;
        look.tile.left = Math::Lerp(tile.left, tile.right, (float)column/5.0f);
        look.tile.right = Math::Lerp(tile.left, tile.right, (float)(column + 1)/5.0f);
        look.tile.top = Math::Lerp(tile.top, tile.bottom, (float)row/4.0f);
        look.tile.bottom = Math::Lerp(tile.top, tile.bottom, (float)(row + 1)/4.0f);
    }

    // Dynamite and gas share a tile: the sticks wrap its left half, the cylinder its right one
    if (def.material == M::Dynamite)
        look.tile = SubTile(look.tile, 0.0f, 0.5f);
    else if (def.material == M::Gas)
        look.tile = SubTile(look.tile, 0.5f, 1.0f);

    b3ShapeDef shapeDef = MakeShapeDef(material.density*def.mass, material.friction, material.restitution, PhysicsLayers::Piece,
                                       PhysicsLayers::All, true);
    float toPhysics = 1.0f/PhysicsUtils::Scale();
    piece.along = def.along;

    if (def.shape == Shape::Box)
    {
        Vec3F half = def.size*0.5f;
        Vec3F min = half*-1.0f;
        Vec3F max = half;

        // The face a brick shows outside stands out of the wall; its body stays on the grid
        Vec3F outward = def.outward;
        for (int axis = 0; axis < 3; axis++)
        {
            if (outward.Get(axis) > 0.5f)
                max.Get(axis) += def.relief;
            else if (outward.Get(axis) < -0.5f)
                min.Get(axis) -= def.relief;
        }

        if (def.kind == Kind::Metal && def.style == 1)
        {
            int longAxis = def.along >= 0 ? def.along : (half.x >= half.y && half.x >= half.z ? 0 : (half.y >= half.z ? 1 : 2));
            CastleGeometry::AddProfile(mVertices, indexes, min, max, longAxis == 2 ? 0 : 2, longAxis, piece.color, look);
        }
        else if (def.material == M::Dynamite)
        {
            // Three sticks in a band and a fuse out of the middle one
            float radius = Math::Min(half.x/3.0f, half.y);
            for (int i = 0; i < 3; i++)
            {
                Vec3F base(-half.x + radius*(1.0f + 2.0f*(float)i), (i == 1 ? 0.25f : -0.15f)*radius, -half.z);
                CastleGeometry::AddCylinder(mVertices, indexes, base, radius*0.98f, half.z*2.0f, 8, piece.color, look);
            }

            float fuse = radius*0.22f;
            CastleGeometry::AddBox(mVertices, indexes, Vec3F(-fuse, -fuse, half.z), Vec3F(fuse, fuse, half.z + radius*1.6f),
                                   Color4(70, 60, 52, 255), look);
        }
        else if (def.kind == Kind::Chest)
            AddChest(indexes, min, max, piece.color, look);
        else
            CastleGeometry::AddBox(mVertices, indexes, min, max, piece.color, look);

        if (def.tip > 0.0f)
            CastleGeometry::AddPointedTop(mVertices, indexes, min, max, def.tip, piece.color, look);

        b3BoxHull hull = b3MakeBoxHull(half.x*toPhysics, half.y*toPhysics, half.z*toPhysics);
        b3CreateHullShape(piece.body, &shapeDef, &hull.base);
        piece.half = half;
    }
    else if (def.shape == Shape::Ball)
    {
        float radius = def.size.x*0.5f;
        UInt seed = (UInt)(def.position.x*31.0f + def.position.y*17.0f + def.position.z*7.0f) + (UInt)index*977u;
        CastleGeometry::AddBall(mVertices, indexes, Vec3F(), radius, 20, 0.35f, seed, piece.color, look);

        b3Sphere sphere = { b3Vec3{ 0.0f, 0.0f, 0.0f }, radius*toPhysics };
        b3CreateSphereShape(piece.body, &shapeDef, &sphere);
        piece.half = Vec3F(radius, radius, radius)*0.7f;
    }
    else
    {
        std::vector<b3Vec3> points;
        Vector<Vec3F> hullPoints = def.points;

        if (def.shape == Shape::Slab)
        {
            CastleGeometry::AddSlab(mVertices, indexes, def.points, def.size.z, piece.color, look, roofTileSize);

            Vec3F normal = (def.points[1] - def.points[0]).Cross(def.points[2] - def.points[0]).Normalized();
            for (auto& point : def.points)
                hullPoints.Add(point - normal*def.size.z);
        }
        else if (def.style == CastlePieceDef::blockStyle)
            CastleGeometry::AddBlock(mVertices, indexes, def.points, def.outward, def.relief, piece.color, look);
        else
        {
            bool wrap = def.kind == Kind::Explosive || (def.kind == Kind::Metal && def.style == 2);
            CastleGeometry::AddPrism(mVertices, indexes, def.points, piece.color, look, roofTileSize, wrap);

            // A cylinder of gas wears a valve on its top
            if (def.material == M::Gas)
            {
                float top = -1e9f;
                for (auto& point : def.points)
                    top = Math::Max(top, point.z);

                float valve = def.size.x*0.14f;
                CastleGeometry::AddBox(mVertices, indexes, Vec3F(-valve, -valve, top), Vec3F(valve, valve, top + valve*2.2f),
                                       Color4(120, 124, 132, 255), look);
            }
        }

        for (auto& point : hullPoints)
        {
            points.push_back(b3Vec3{ point.x*toPhysics, point.y*toPhysics, point.z*toPhysics });
            piece.center += point*(1.0f/(float)hullPoints.Count());
        }

        b3HullData* hull = b3CreateHull(points.data(), (int)points.size(), (int)points.size());
        if (hull)
        {
            b3CreateHullShape(piece.body, &shapeDef, hull);
            b3DestroyHull(hull);
        }
    }

    piece.vertexCount = (int)mVertices.size() - piece.sourceVertex;
    piece.position = piece.home + piece.center;
    piece.alive = true;

    if (piece.body.index1 >= (int)mBodyToPiece.size())
        mBodyToPiece.resize((size_t)piece.body.index1 + 256, 0);

    mBodyToPiece[piece.body.index1] = index + 1;

    if (piece.stage >= 0 && piece.stage < mStages.Count())
        mStages[piece.stage].total += piece.weight;

    if (piece.part >= 0 && piece.part < mParts.Count())
        mParts[piece.part].total += piece.weight;

    mPieces.Add(piece);
}

// Splits the pieces between meshes and fills them with the pieces standing in their places
void Castle::BuildChunks(const std::vector<int>& firstIndexes, const std::vector<UInt>& indexes)
{
    TextureRef textureRef;
    if (texture)
        textureRef = texture->GetTextureSource().texture;

    int first = 0;
    while (first < mPieces.Count())
    {
        int last = first;
        int vertices = 0;
        while (last < mPieces.Count() && (vertices == 0 || vertices + mPieces[last].vertexCount <= kChunkVertices))
        {
            vertices += mPieces[last].vertexCount;
            last++;
        }

        int firstVertex = mPieces[first].sourceVertex;
        int firstIndex = firstIndexes[first];
        int indexCount = firstIndexes[last] - firstIndex;

        Chunk chunk;
        chunk.firstVertex = firstVertex;
        for (int i = first; i < last && !chunk.glass; i++)
            chunk.glass = mPieces[i].material == M::Glass;

        mHasGlass = mHasGlass || chunk.glass;
        chunk.mesh = mmake<Mesh>(textureRef, (UInt)vertices, (UInt)(indexCount/3));
        chunk.mesh->vertexCount = (UInt)vertices;
        chunk.mesh->polyCount = (UInt)(indexCount/3);

        VertexIndex* meshIndexes = chunk.mesh->GetIndexes();
        for (int i = 0; i < indexCount; i++)
            meshIndexes[i] = indexes[(size_t)(firstIndex + i)] - (UInt)firstVertex;

        WriteLooks(chunk.mesh->GetVertices<Vertex>(), &mVertices[(size_t)firstVertex], vertices);

        int chunkIndex = mChunks.Count();
        mChunks.Add(chunk);

        EnsurePalette(mPieces.Count());
        Vertex* chunkVertices = chunk.mesh->GetVertices<Vertex>();
        for (int i = first; i < last; i++)
        {
            Piece& piece = mPieces[i];
            piece.chunk = chunkIndex;
            piece.meshOffset = piece.sourceVertex - firstVertex;
            piece.firstIndex = firstIndexes[i] - firstIndex;
            piece.indexCount = firstIndexes[i + 1] - firstIndexes[i];
            WriteLocal(chunkVertices + piece.meshOffset, piece, i);
            WritePiece(piece, b3Body_GetTransform(piece.body));
            WritePaletteLook(i);
        }

        chunk.mesh->SetPersistent(true);
        chunk.mesh->OnChanged();
        first = last;
    }
}

// One mesh for the pieces split off broken ones: a slot of vertices and triangles for each, filled when a
// piece takes it
void Castle::BuildFragmentChunk()
{
    mFreeSlots.clear();
    mFragmentSlotsUsed = 0;
    if (maxFragments <= 0)
        return;

    TextureRef textureRef;
    if (texture)
        textureRef = texture->GetTextureSource().texture;

    Chunk chunk;
    chunk.firstVertex = 0;
    chunk.glass = mHasGlass;
    chunk.mesh = mmake<Mesh>(textureRef, (UInt)(maxFragments*kFragmentVertices), (UInt)(maxFragments*kFragmentTriangles));
    chunk.mesh->vertexCount = 0;
    chunk.mesh->polyCount = 0;
    chunk.mesh->SetPersistent(true);

    VertexIndex* meshIndexes = chunk.mesh->GetIndexes();
    for (int slot = 0; slot < maxFragments; slot++)
    {
        for (int i = 0; i < kFragmentTriangles*3; i++)
            meshIndexes[(size_t)slot*kFragmentTriangles*3 + i] = (UInt)(slot*kFragmentVertices);
    }

    CollapseVertices(chunk.mesh->GetVertices<Vertex>(), maxFragments*kFragmentVertices);

    for (int slot = maxFragments - 1; slot >= 0; slot--)
        mFreeSlots.push_back(slot);

    mFragmentChunk = mChunks.Count();
    mChunks.Add(chunk);

    // The splinter cards of the fragments, slot for slot with them: their own texture, cut out by its alpha
    mSplinterMesh = nullptr;
    if (splinterTexture && splinterCards > 0)
    {
        mSplinterMesh = mmake<Mesh>(splinterTexture->GetTextureSource().texture, (UInt)(maxFragments*kCardVertices),
                                    (UInt)(maxFragments*kCardTriangles));
        mSplinterMesh->vertexCount = 0;
        mSplinterMesh->polyCount = 0;
        mSplinterMesh->SetPersistent(true);
        VertexIndex* cardIndexes = mSplinterMesh->GetIndexes();
        for (int slot = 0; slot < maxFragments; slot++)
        {
            for (int i = 0; i < kCardTriangles*3; i++)
                cardIndexes[(size_t)slot*kCardTriangles*3 + i] = (UInt)(slot*kCardVertices);
        }

        CollapseVertices(mSplinterMesh->GetVertices<Vertex>(), maxFragments*kCardVertices);
    }
}

void Castle::BuildJoints()
{
    b3WorldId world = o2Physics3D.GetWorldId();

    if (!mHasAnchor)
    {
        b3BodyDef anchorDef = b3DefaultBodyDef();
        mAnchor = b3CreateBody(world, &anchorDef);
        mHasAnchor = true;
    }

    mJoints.Reserve(mBlueprint.joints.Count());

    for (auto& def : mBlueprint.joints)
    {
        Joint joint;
        joint.kind = def.kind;

        bool valid = def.pieceA >= 0 && def.pieceA < mPieces.Count() && def.pieceB < mPieces.Count();
        if (valid && mPieces[def.pieceA].fixed && (def.pieceB < 0 || mPieces[def.pieceB].fixed))
            valid = false;

        if (valid)
        {
            b3BodyId bodyA = mPieces[def.pieceA].body;
            b3BodyId bodyB = def.pieceB >= 0 ? mPieces[def.pieceB].body : mAnchor;
            b3Pos anchor = PhysicsUtils::ToPhysics(mOrigin + def.anchor);

            // Frames of the world's axes: the weld keeps the turn the bodies stand at
            b3WeldJointDef weld = b3DefaultWeldJointDef();
            weld.base.bodyIdA = bodyA;
            weld.base.bodyIdB = bodyB;
            weld.base.localFrameA.p = b3Body_GetLocalPoint(bodyA, anchor);
            weld.base.localFrameA.q = b3Conjugate(b3Body_GetRotation(bodyA));
            weld.base.localFrameB.p = b3Body_GetLocalPoint(bodyB, anchor);
            weld.base.localFrameB.q = b3Conjugate(b3Body_GetRotation(bodyB));
            weld.base.collideConnected = def.kind == JointKind::Tie;
            weld.base.userData = (void*)(size_t)(mJoints.Count() + 1);

            if (def.kind == JointKind::Tie)
            {
                joint.force = tieBreakForce*def.strength;
                joint.torque = tieBreakTorque*def.strength;
                weld.linearHertz = tieHertz;
                weld.angularHertz = tieHertz;
                weld.linearDampingRatio = tieDamping;
                weld.angularDampingRatio = tieDamping;
            }
            else if (def.kind == JointKind::Plastic)
            {
                // The metal of the two decides: concrete on steel bends with the steel
                const CastleMaterialInfo* material = &MaterialOf(mPieces[def.pieceA].material);
                if (def.pieceB >= 0 && MaterialOf(mPieces[def.pieceB].material).plastic > material->plastic)
                    material = &MaterialOf(mPieces[def.pieceB].material);

                float plastic = Math::Max(material->plastic, 0.05f);
                joint.force = plasticTearForce*def.strength*plastic;
                joint.torque = plasticYieldTorque*def.strength*plastic;
                joint.maxBend = material->maxBend*Math::PI()/180.0f;
            }
            else if (def.kind == JointKind::Bend)
            {
                // A beam starts to bend under its yield torque, the joint gets soft and snaps later
                float bend = Math::Max(MaterialOf(mPieces[def.pieceA].material).bend, 0.2f);
                joint.force = bendBreakForce*def.strength*bend;
                joint.torque = bendYieldTorque*def.strength*bend;
                mPieces[def.pieceA].bendJoint = mJoints.Count();
                if (def.pieceB >= 0)
                    mPieces[def.pieceB].bendJoint = mJoints.Count();
            }
            else
            {
                joint.force = jointBreakForce*def.strength;
                joint.torque = jointBreakTorque*def.strength;

                // Wood nailed to wood gives a little and springs back: the frames sway before they break
                if (IsWood(mPieces[def.pieceA].material) && (def.pieceB < 0 || IsWood(mPieces[def.pieceB].material)))
                {
                    weld.linearHertz = woodHertz;
                    weld.angularHertz = woodHertz;
                    weld.linearDampingRatio = woodDamping;
                    weld.angularDampingRatio = woodDamping;
                }
            }

            weld.base.forceThreshold = joint.force;
            weld.base.torqueThreshold = joint.torque;

            PhysicsUtils::OrderWeldBodies(weld);
            joint.id = b3CreateWeldJoint(world, &weld);
            joint.alive = true;

            if (def.kind == JointKind::Plastic)
            {
                joint.rest = b3Joint_GetLocalFrameB(joint.id).q;
                int index = mJoints.Count();
                for (int piece : { def.pieceA, def.pieceB })
                {
                    if (piece < 0)
                        continue;

                    int* slots = mPieces[piece].plastic;
                    if (slots[0] < 0)
                        slots[0] = index;
                    else if (slots[1] < 0)
                        slots[1] = index;
                }

                if (def.pieceB >= 0)
                {
                    BuildSkin(def.pieceA, def.pieceB, index, mOrigin + def.anchor);
                    BuildSkin(def.pieceB, def.pieceA, index, mOrigin + def.anchor);
                }
            }
        }

        mJoints.Add(joint);
    }

    // The skin of a piece is one run of it
    std::stable_sort(mSkin.begin(), mSkin.end(), [](const SkinVertex& a, const SkinVertex& b) { return a.owner < b.owner; });
    for (size_t i = 0; i < mSkin.size(); i++)
    {
        Piece& piece = mPieces[mSkin[i].owner];
        if (piece.skinCount == 0)
            piece.skinFirst = (int)i;

        piece.skinCount++;
    }
}

void Castle::BuildFlags()
{
    Vec3F along = windDirection.Normalized();
    if (along.SqrLength() < 0.5f)
        along = Vec3F(1.0f, 0.0f, 0.0f);

    CastleTheme theme;
    if (!themes.IsEmpty())
        theme = themes[mBlueprint.theme%themes.Count()];

    for (auto& def : mBlueprint.flags)
    {
        if (def.pole < 0 || def.pole >= mPieces.Count())
            continue;

        mFlags.Add(Flag());
        Flag& flag = mFlags.Last();
        flag.pole = def.pole;
        flag.top = def.top - mBlueprint.pieces[def.pole].position;
        flag.cloth.Create(mOrigin + def.top, along, def.width, def.height, def.style, theme.flag,
                          MixColors(theme.flag, Color4(255, 255, 255, 255), 0.72f));
    }

    if (mFlags.IsEmpty())
        return;

    UInt vertices = (UInt)(mFlags.Count()*FlagCloth::GetVertexCount());
    UInt triangles = (UInt)(mFlags.Count()*FlagCloth::GetTrianglesCount());

    TextureRef textureRef;
    if (texture)
        textureRef = texture->GetTextureSource().texture;

    mClothMesh = mmake<Mesh>(textureRef, vertices, triangles);
    FillCloth();
}

void Castle::FillCloth()
{
    if (!mClothMesh || mFlags.IsEmpty())
        return;

    Vertex* vertices = mClothMesh->GetVertices<Vertex>();
    VertexIndex* indexes = mClothMesh->GetIndexes();
    int perFlag = FlagCloth::GetVertexCount();
    int trianglesPerFlag = FlagCloth::GetTrianglesCount();

    for (int i = 0; i < mFlags.Count(); i++)
        mFlags[i].cloth.Fill(vertices + i*perFlag, indexes + i*trianglesPerFlag*3, (UInt)(i*perFlag), mTiles[3]);

    mClothMesh->vertexCount = (UInt)(mFlags.Count()*perFlag);
    mClothMesh->polyCount = (UInt)(mFlags.Count()*trianglesPerFlag);
}

// A piece is placed by its elements of the palette; a bending member of steel moves its own vertices in the world
void Castle::WritePiece(Piece& piece, const b3WorldTransform& transform, float scale)
{
    if (piece.skinMeshOffset >= 0 && mSkinMesh)
    {
        Vertex* vertices = mSkinMesh->GetVertices<Vertex>() + piece.skinMeshOffset;
        WriteVertices(vertices, &mVertices[(size_t)piece.sourceVertex], piece.vertexCount, transform, piece.center, scale);
        if (piece.skinCount > 0 && scale >= 1.0f)
            ApplySkin(piece, vertices);
    }
    else
        WritePalette((int)(&piece - mPieces.Data()), transform, piece.center, scale);

    piece.position = PhysicsUtils::PointToWorld(transform.p) + Rotation(transform.q)*piece.center;
}

void Castle::HidePiece(Piece& piece)
{
    if (piece.skinMeshOffset >= 0 && mSkinMesh)
        CollapseVertices(mSkinMesh->GetVertices<Vertex>() + piece.skinMeshOffset, piece.vertexCount);
    else
        HidePalette((int)(&piece - mPieces.Data()));
}

void Castle::PaintPiece(Piece& piece, float brightness)
{
    piece.shade = brightness;
    if (piece.skinMeshOffset >= 0 && mSkinMesh)
    {
        Vertex* vertices = mSkinMesh->GetVertices<Vertex>() + piece.skinMeshOffset;
        for (int i = 0; i < piece.vertexCount; i++)
            vertices[i].color = Darken(mVertices[(size_t)(piece.sourceVertex + i)].color, brightness);
    }
    else
        WritePaletteLook((int)(&piece - mPieces.Data()));
}

// The vertices of a piece in the space of its body for the palette: the length of a normal is one more than its index
void Castle::WriteLocal(Vertex* out, const Piece& piece, int index)
{
    const PieceVertex* in = &mVertices[(size_t)piece.sourceVertex];
    float encode = 1.0f + (float)index;
    for (int i = 0; i < piece.vertexCount; i++)
    {
        Vec3F normal = in[i].normal;
        float length = normal.Length();
        normal = length > 1e-6f ? normal/length : Vec3F(0.0f, 0.0f, 1.0f);

        Vertex& v = out[i];
        v.x = in[i].position.x;
        v.y = in[i].position.y;
        v.z = in[i].position.z;
        v.nx = normal.x*encode;
        v.ny = normal.y*encode;
        v.nz = normal.z*encode;
    }
}

void Castle::WriteSplinterSlot(int slot, int piece, const std::vector<PieceVertex>& vertices, const std::vector<UInt>& indexes)
{
    if (!mSplinterMesh || slot < 0 || slot >= maxFragments)
        return;

    int count = Math::Min((int)vertices.size(), kCardVertices);
    Vertex* out = mSplinterMesh->GetVertices<Vertex>() + (size_t)slot*kCardVertices;
    if (count > 0)
    {
        WriteLooks(out, vertices.data(), count);
        float encode = 1.0f + (float)piece;
        for (int i = 0; i < count; i++)
        {
            out[i].x = vertices[(size_t)i].position.x;
            out[i].y = vertices[(size_t)i].position.y;
            out[i].z = vertices[(size_t)i].position.z;
            Vec3F normal = vertices[(size_t)i].normal;
            out[i].nx = normal.x*encode;
            out[i].ny = normal.y*encode;
            out[i].nz = normal.z*encode;
        }
    }

    VertexIndex* slotIndexes = mSplinterMesh->GetIndexes() + (size_t)slot*kCardTriangles*3;
    UInt base = (UInt)(slot*kCardVertices);
    int indexCount = Math::Min((int)indexes.size(), kCardTriangles*3);
    for (int i = 0; i < kCardTriangles*3; i++)
        slotIndexes[i] = i < indexCount && count > 0 ? (UInt)Math::Min((int)indexes[(size_t)i], count - 1) + base : base;

    mSplinterMesh->vertexCount = (UInt)(mFragmentSlotsUsed*kCardVertices);
    mSplinterMesh->polyCount = (UInt)(mFragmentSlotsUsed*kCardTriangles);
    mSplinterMesh->OnChanged();
}

void Castle::EnsurePalette(int pieces)
{
    if (!mPalette)
        mPalette = mmake<RenderDataBuffer>();

    if (mPalette->GetCount() < pieces*4)
        mPalette->Resize(Math::Max(pieces*4, mPalette->GetCount()*3/2));

    mPaletteDirty = true;
}

// The rows of the turn scaled about the pivot, the place in their w: world = turn*local*scale + the place
void Castle::WritePalette(int index, const b3WorldTransform& transform, const Vec3F& pivot, float scale)
{
    if (!mPalette || index < 0 || (index + 1)*4 > mPalette->GetCount())
        return;

    float s = scale < 1.0f ? scale : 1.0f;
    Rotation r(transform.q);
    Vec3F place = PhysicsUtils::PointToWorld(transform.p) + r*(pivot*(1.0f - s));
    float* x = mPalette->GetElement(index*4);
    float* y = x + 4;
    float* z = x + 8;
    x[0] = r.m[0]*s; x[1] = r.m[1]*s; x[2] = r.m[2]*s; x[3] = place.x;
    y[0] = r.m[3]*s; y[1] = r.m[4]*s; y[2] = r.m[5]*s; y[3] = place.y;
    z[0] = r.m[6]*s; z[1] = r.m[7]*s; z[2] = r.m[8]*s; z[3] = place.z;
    mPaletteDirty = true;
}

void Castle::WritePaletteLook(int index)
{
    if (!mPalette || index < 0 || (index + 1)*4 > mPalette->GetCount())
        return;

    const Piece& piece = mPieces[index];
    float* look = mPalette->GetElement(index*4 + 3);
    look[0] = piece.material == M::Glass ? -1.0f - piece.shade : piece.shade;
    look[1] = (float)(255 - piece.burnLevel)/255.0f;
    look[2] = piece.decor && piece.part >= 0 && piece.part == mHardPart ? mHardGlow : 0.0f;
    look[3] = !piece.decor && piece.stage == mFlashStage ? mStageGlow : 0.0f;
    mPaletteDirty = true;
}

void Castle::HidePalette(int index)
{
    if (!mPalette || index < 0 || (index + 1)*4 > mPalette->GetCount())
        return;

    float* x = mPalette->GetElement(index*4);
    for (int i = 0; i < 12; i++)
        x[i] = 0.0f;

    x[11] = -100000.0f;
    mPaletteDirty = true;
}

// The members of steel whose ends follow their neighbours get vertices of their own in the world: the palette cannot
// bend them
void Castle::BuildSkinMesh()
{
    mSkinMesh = nullptr;
    int vertices = 0, triangles = 0;
    for (auto& piece : mPieces)
    {
        piece.skinMeshOffset = -1;
        if (piece.skinCount > 0 && piece.alive && piece.chunk >= 0 && piece.chunk != mFragmentChunk && piece.indexCount > 0)
        {
            vertices += piece.vertexCount;
            triangles += piece.indexCount/3;
        }
    }

    if (vertices == 0)
        return;

    TextureRef textureRef;
    if (texture)
        textureRef = texture->GetTextureSource().texture;

    mSkinMesh = mmake<Mesh>(textureRef, (UInt)vertices, (UInt)triangles);
    Vertex* out = mSkinMesh->GetVertices<Vertex>();
    VertexIndex* outIndexes = mSkinMesh->GetIndexes();
    int vertex = 0, index = 0;
    for (int i = 0; i < mPieces.Count(); i++)
    {
        Piece& piece = mPieces[i];
        if (piece.skinCount <= 0 || !piece.alive || piece.chunk < 0 || piece.chunk == mFragmentChunk || piece.indexCount <= 0)
            continue;

        const VertexIndex* chunkIndexes = mChunks[piece.chunk].mesh->GetIndexes() + piece.firstIndex;
        for (int k = 0; k < piece.indexCount; k++)
            outIndexes[index++] = (VertexIndex)((int)chunkIndexes[k] - piece.meshOffset + vertex);

        WriteLooks(out + vertex, &mVertices[(size_t)piece.sourceVertex], piece.vertexCount);
        piece.skinMeshOffset = vertex;
        vertex += piece.vertexCount;

        HidePalette(i);
        WritePiece(piece, b3Body_GetTransform(piece.body));
        if (piece.shade < 1.0f)
            PaintPiece(piece, piece.shade);
    }

    mSkinMesh->vertexCount = (UInt)vertices;
    mSkinMesh->polyCount = (UInt)triangles;
}

// Moves the vertices of the pieces that are awake, and once more of the ones that have just fallen
// asleep; a piece that has gone far from its place counts as destroyed
void Castle::SyncPieces()
{
    float limitSqr = displacedDistance*displacedDistance;
    int moved = 0;
    Vector<int> knocked;
    for (auto& piece : mPieces)
    {
        if (!piece.alive || piece.rubble)
            continue;

        bool awake = b3Body_IsAwake(piece.body);
        if (!awake && !piece.awake)
            continue;

        piece.awake = awake;
        b3WorldTransform transform = b3Body_GetTransform(piece.body);
        WritePiece(piece, transform);
        moved++;

        if (!piece.counted && piece.collapse < 0.0f && (PhysicsUtils::PointToWorld(transform.p) - piece.home).SqrLength() > limitSqr)
        {
            CountDestroyed(piece);
            // A rocket takes its coins up with it, to burst in the sky
            if (piece.loot > 0 && piece.vent < 0.0f)
                knocked.Add((int)(&piece - mPieces.Data()));
        }
    }

    // A chest knocked off its place bursts open
    for (int index : knocked)
        BreakPiece(index);

    mStats.movedMax = Math::Max(mStats.movedMax, moved);

    if (moved > 0 || mActiveDebris > 0)
        SceneLighting::MarkShadowsDirty();
}

void Castle::ProcessHits()
{
    b3ContactEvents events = PhysicsUtils::GetHits(mLastHitsSignature);
    if (events.hitCount == 0)
        return;

    mStats.hits += events.hitCount;

    struct Hit
    {
        int   piece;
        float impact;
        bool  direct;
        int   source; // Stage of the piece that hit it, -1 for the rest
        uint64_t shot;
    };

    // Collected first: breaking a piece destroys its shapes, and the events refer to them
    Vector<Hit> hits;
    for (int i = 0; i < events.hitCount; i++)
    {
        const b3ContactHitEvent& hit = events.hitEvents[i];
        if (!b3Shape_IsValid(hit.shapeIdA) || !b3Shape_IsValid(hit.shapeIdB))
            continue;

        b3BodyId bodyA = b3Shape_GetBody(hit.shapeIdA);
        b3BodyId bodyB = b3Shape_GetBody(hit.shapeIdB);
        int pieceA = FindPiece(bodyA);
        int pieceB = FindPiece(bodyB);
        if (pieceA < 0 && pieceB < 0)
            continue;

        // A shot into a stage waiting for its turn is told about
        for (int side = 0; side < 2 && protectAhead; side++)
        {
            int piece = side == 0 ? pieceA : pieceB;
            int other = side == 0 ? pieceB : pieceA;
            if (piece < 0 || other >= 0 || mPieces[piece].stage <= mFocusStage || mPieces[piece].rubble || mPieces[piece].decor)
                continue;

            if (b3Shape_GetFilter(side == 0 ? hit.shapeIdB : hit.shapeIdA).categoryBits & PhysicsLayers::Projectile)
                mProtectedHits++;
        }

        // A shot into a wall framing the site makes it glow and is told about: the structures are what to break
        for (int side = 0; side < 2; side++)
        {
            int piece = side == 0 ? pieceA : pieceB;
            if (piece < 0 || !IsHard(mPieces[piece]))
                continue;

            b3ShapeId shotShape = side == 0 ? hit.shapeIdB : hit.shapeIdA;
            if (b3Shape_GetFilter(shotShape).categoryBits & PhysicsLayers::Projectile)
            {
                uint64_t shot = b3StoreBodyId(b3Shape_GetBody(shotShape));
                if (std::find(mHardHitters.begin(), mHardHitters.end(), shot) == mHardHitters.end())
                {
                    mHardHitters.push_back(shot);
                    mHardHits++;
                }

                FlashHardWall(mPieces[piece].part);
            }
        }

        // A shot into a piece knocks by the piece's material, louder the harder it hits
        for (int side = 0; side < 2; side++)
        {
            int piece = side == 0 ? pieceA : pieceB;
            if (piece < 0 || !(b3Shape_GetFilter(side == 0 ? hit.shapeIdB : hit.shapeIdA).categoryBits & PhysicsLayers::Projectile))
                continue;

            const Piece& struck = mPieces[piece];
            float loudness = Math::Clamp01(hit.approachSpeed*PhysicsUtils::Scale()/1500.0f);
            if (loudness < 0.15f)
                continue;

            SoundBank::PlayAt(struck.material == M::Iron ? "metal" : (IsWood(struck.material) ? "wood_hit" : "stone_hit"),
                              struck.position, 0.4f + 0.6f*loudness);
            if (loudness > 0.45f)
                SoundBank::Haptic("hit", loudness);
        }

        // A static body has no mass and acts as an immovable one
        float massA = b3Body_GetMass(bodyA);
        float massB = b3Body_GetMass(bodyB);
        float reduced = massA > 0.0f && massB > 0.0f ? massA*massB/(massA + massB) : Math::Max(massA, massB);
        float impact = hit.approachSpeed*reduced;
        if (hit.approachSpeed > dustSpeed && (pieceA < 0) != (pieceB < 0) &&
            b3Body_GetType(pieceA < 0 ? bodyA : bodyB) == b3_staticBody)
        {
            // A piece falling on the ground: a thud by its material and size, and a little of the debris noise
            int fallen = pieceA < 0 ? pieceB : pieceA;
            Vec3F point = PhysicsUtils::PointToWorld(hit.point);
            RaiseDust(fallen, point, hit.approachSpeed);
            const Piece& landed = mPieces[fallen];
            if (landed.reach > unit*0.45f)
            {
                float size = Math::Clamp01(landed.reach/150.0f);
                float speed = Math::Clamp01(hit.approachSpeed/(dustSpeed*3.0f));
                bool wood = IsWood(landed.material);
                SoundBank::PlayAt(wood ? "thud_wood" : "thud_stone", point, (0.35f + 0.65f*speed)*(0.5f + 0.5f*size),
                                  1.15f - 0.3f*size);
                AddDebrisNoise(point, 0.35f*size*speed, wood);
            }
        }

        if (hit.approachSpeed > rumbleSpeed)
        {
            float weight = (pieceA >= 0 ? mPieces[pieceA].weight : 0.0f) + (pieceB >= 0 ? mPieces[pieceB].weight : 0.0f);
            mRumble += weight*hit.approachSpeed;
        }

        if (impact < minImpact)
            continue;

        // Glass remembers where and how it was hit: it cracks from that point
        Vec3F point = PhysicsUtils::PointToWorld(hit.point);
        Vec3F normal = FromPhysics(hit.normal);
        float speed = hit.approachSpeed*PhysicsUtils::Scale();
        if (pieceA >= 0)
        {
            Piece& piece = mPieces[pieceA];
            piece.hit = true;
            piece.hitPoint = point;
            piece.hitVelocity = normal*-speed;
            bool direct = (b3Shape_GetFilter(hit.shapeIdB).categoryBits & PhysicsLayers::Projectile) != 0;
            hits.Add({ pieceA, impact, direct, pieceB >= 0 ? mPieces[pieceB].stage : -1, direct ? b3StoreBodyId(bodyB) : 0 });
        }

        if (pieceB >= 0)
        {
            Piece& piece = mPieces[pieceB];
            piece.hit = true;
            piece.hitPoint = point;
            piece.hitVelocity = normal*speed;
            bool direct = (b3Shape_GetFilter(hit.shapeIdA).categoryBits & PhysicsLayers::Projectile) != 0;
            hits.Add({ pieceB, impact, direct, pieceA >= 0 ? mPieces[pieceA].stage : -1, direct ? b3StoreBodyId(bodyA) : 0 });
        }
    }

    for (auto& hit : hits)
    {
        mDirectDamage = hit.direct;
        mDamageStage = hit.source;
        mDamageShot = hit.shot;
        DamagePiece(hit.piece, hit.impact);
        mDirectDamage = false;
        mDamageStage = -1;
        mDamageShot = 0;
    }
}

// Joints pulled over their thresholds at the last physics step: a bend joint yields first, the rest tear
void Castle::ProcessJoints()
{
    b3JointEvents events = b3World_GetJointEvents(o2Physics3D.GetWorldId());
    for (int i = 0; i < events.count; i++)
    {
        const b3JointEvent& event = events.jointEvents[i];

        int index = (int)(size_t)event.userData - 1;
        if (index < 0 || index >= mJoints.Count())
            continue;

        Joint& joint = mJoints[index];
        if (!joint.alive || joint.id.index1 != event.jointId.index1 || joint.id.generation != event.jointId.generation)
            continue;

        if (!b3Joint_IsValid(joint.id))
        {
            joint.alive = false;
            continue;
        }

        if (joint.kind == JointKind::Bend && !joint.yielded)
        {
            YieldJoint(index);
            continue;
        }

        // A metal joint yields under its torque; only a pull past its force tears it
        if (joint.kind == JointKind::Plastic)
        {
            b3Vec3 force = b3Joint_GetConstraintForce(joint.id);
            float pull = std::sqrt(force.x*force.x + force.y*force.y + force.z*force.z);
            if (pull < joint.force)
            {
                StartFlow(index);
                continue;
            }
        }

        TearJoint(index);
    }
}

void Castle::TearJoint(int index)
{
    Joint& joint = mJoints[index];
    if (!joint.alive)
        return;

    if (b3Joint_IsValid(joint.id))
    {
        if (IsSweeping())
        {
            int a = FindPiece(b3Joint_GetBodyA(joint.id)), b = FindPiece(b3Joint_GetBodyB(joint.id));
            b3Vec3 f = b3Joint_GetConstraintForce(joint.id), t = b3Joint_GetConstraintTorque(joint.id);
            o2Debug.LogStr(String("TORN kind ") + String((int)joint.kind) + " " + (a >= 0 ? MaterialOf(mPieces[a].material).name : String("ground")) +
                           "/" + (b >= 0 ? MaterialOf(mPieces[b].material).name : String("ground")) + " force " +
                           String::Format("%.1f/%.1f torque %.1f/%.1f", (double)std::sqrt(f.x*f.x + f.y*f.y + f.z*f.z), (double)joint.force,
                                          (double)std::sqrt(t.x*t.x + t.y*t.y + t.z*t.z), (double)joint.torque));
        }

        b3Joint_WakeBodies(joint.id);
        b3DestroyJoint(joint.id, true);
    }

    joint.alive = false;
    joint.flowing = false;
    mTornJoints++;
    mTornTies += joint.kind == JointKind::Tie ? 1 : 0;
    mStats.tornJoints++;
}

// A beam cracks at its middle: the joint of its halves gets soft and lets it bend, and snaps under a
// few times the load that bent it
void Castle::YieldJoint(int index)
{
    Joint& joint = mJoints[index];
    if (!joint.alive || joint.yielded || !b3Joint_IsValid(joint.id))
        return;

    joint.yielded = true;
    b3WeldJoint_SetAngularHertz(joint.id, bendHertz);
    b3WeldJoint_SetAngularDampingRatio(joint.id, bendDamping);
    b3Joint_SetTorqueThreshold(joint.id, joint.torque*bendBreakFactor);
    b3Joint_SetForceThreshold(joint.id, joint.force);
    b3Joint_WakeBodies(joint.id);
    mStats.bent++;

    int pieces[2] = { FindPiece(b3Joint_GetBodyA(joint.id)), FindPiece(b3Joint_GetBodyB(joint.id)) };
    for (int piece : pieces)
    {
        if (piece >= 0 && mPieces[piece].shade > 0.86f)
            PaintPiece(mPieces[piece], 0.86f);
    }
}

void Castle::DamagePiece(int index, float amount)
{
    Piece& piece = mPieces[index];
    if (!piece.alive)
        return;

    // A framing wall wears down under a battering, then its piece breaks as any other: every hit chips it, a third of
    // the way it darkens as cracked - its glow, the hint that the structures are what to break, stays
    if (IsHard(piece))
    {
        piece.damage += amount/Math::Max(hardWallToughness, 1.0f);
        if (piece.damage >= piece.strength)
        {
            BreakPiece(index);
            return;
        }

        if (mEffectsThisFrame < breakEffectsPerFrame && amount > 0.0f && !Integration::IsHeadless())
        {
            mEffectsThisFrame++;
            Vec3F at = piece.hit ? piece.hitPoint : piece.position;
            EffectPool::Play(MaterialOf(piece.material).breakEffect, at);
            SpawnDebris(piece, piece.hit ? piece.hitVelocity*-0.25f + Vec3F(0.0f, 0.0f, 220.0f) : Vec3F(0.0f, 0.0f, 260.0f), 2, 0.45f);
        }

        if (!piece.cracked && piece.damage > piece.strength*0.33f)
        {
            piece.cracked = true;
            PaintPiece(piece, Math::Min(piece.shade, 0.68f));
        }

        return;
    }

    if (IsInert(piece))
        return;

    if (piece.trigger >= 0 && amount > 0.0f && mDirectDamage &&
        (mDamageShot == 0 || std::find(mTriggerShots.begin(), mTriggerShots.end(), mDamageShot) == mTriggerShots.end()))
    {
        if (mDamageShot != 0)
            mTriggerShots.push_back(mDamageShot);

        FireTrigger(index);
    }

    // The bombs of a stage are set off by its own blasts and pieces, never by the ones of another stage: a bomb thrown
    // over to the next stage does not take it down before its turn
    if (mDamageStage >= 0 && piece.stage != mDamageStage && MaterialOf(piece.material).explosionRadius > 0.0f)
        return;

    piece.damage += amount;
    if (piece.damage >= piece.strength)
    {
        // A bomb knocked or caught by a blast burns its fuse first, so a heap of them goes off one by one
        if (!mDirectDamage && LightFuse(index))
            return;

        BreakPiece(index);
        return;
    }

    if (!piece.cracked && piece.damage > piece.strength*MaterialOf(piece.material).crack)
    {
        piece.cracked = true;

        // A beam bends where it cracks, a metal member yields at its joints, a cylinder vents; the rest darkens
        if (piece.bendJoint >= 0)
            YieldJoint(piece.bendJoint);
        else if (piece.plastic[0] >= 0)
        {
            for (int joint : piece.plastic)
            {
                if (joint >= 0)
                    StartFlow(joint);
            }
        }
        else if (MaterialOf(piece.material).thrust > 0.0f)
            StartVent(index);
        else if (piece.kind != Kind::Glass)
            PaintPiece(piece, Math::Min(piece.shade, 0.7f));
    }
}

void Castle::BreakPiece(int index)
{
    // Rubble lies as it is
    if (index < 0 || index >= mPieces.Count() || !mPieces[index].alive || mPieces[index].rubble)
        return;

    // A copy: the pieces split off it go to the same list
    Piece piece = mPieces[index];
    const CastleMaterialInfo& material = MaterialOf(piece.material);

    b3WorldTransform transform = b3Body_GetTransform(piece.body);
    Vec3F velocity = PhysicsUtils::VectorToWorld(b3Body_GetLinearVelocity(piece.body));
    Vec3F spin = FromPhysics(b3Body_GetAngularVelocity(piece.body));
    mStats.breaks++;

    // Many pieces broken at once share a few puffs of dust; the sound of the break by the material, bigger lower
    if (mEffectsThisFrame < breakEffectsPerFrame)
    {
        mEffectsThisFrame++;
        EffectPool::Play(material.breakEffect, piece.position);
        const char* cue = piece.kind == Kind::Glass ? "glass" : (piece.material == M::Iron ? "metal" :
                          (IsWood(piece.material) ? "wood_break" : "stone_break"));
        float size = Math::Clamp01(piece.reach/120.0f);
        SoundBank::PlayAt(cue, piece.position, 0.5f + 0.5f*size, 1.15f - 0.3f*size);
    }

    float breakSize = Math::Clamp01(piece.reach/120.0f);
    AddDebrisNoise(piece.position, breakSize, IsWood(piece.material));
    SoundBank::Haptic("break", 0.35f + 0.5f*breakSize);

    // What leaned on the piece has to notice it is gone; its joints go with the body
    b3Body_SetAwake(piece.body, true);
    Piece& stored = mPieces[index];
    RetireBody(stored);

    stored.alive = false;
    stored.awake = false;
    stored.burning = false;
    HidePiece(stored);
    CountDestroyed(stored);

    if (stored.slot >= 0)
    {
        mFreeSlots.push_back(stored.slot);
        stored.slot = -1;
    }

    if (stored.bendJoint >= 0 && stored.bendJoint < mJoints.Count())
        mJoints[stored.bendJoint].alive = false;

    for (int joint : stored.plastic)
    {
        if (joint >= 0 && joint < mJoints.Count())
        {
            mJoints[joint].alive = false;
            mJoints[joint].flowing = false;
        }
    }

    if (stored.outline >= 0)
        mShards.Remove(index);

    if (piece.loot > 0)
    {
        stored.loot = 0;
        OpenChest(piece);
    }

    // What it turns into
    if (material.explosionRadius > 0.0f)
    {
        Blast blast;
        blast.position = piece.position;
        blast.radius = material.explosionRadius*(0.55f + 0.45f*mBlastScale);
        blast.damage = material.explosionDamage*mBlastScale;
        blast.impulse = material.explosionImpulse*mBlastScale;
        blast.ignite = material.igniteShare;
        blast.delay = chainDelay;
        blast.stage = piece.stage;
        mBlasts.Add(blast);
        SpawnDebris(piece, velocity, material.chips, material.chipScale);
        return;
    }

    bool burntOut = piece.burning && piece.burnLeft <= 0.0f;

    // Glass cracks from the point it was hit at
    if (!burntOut && material.fracture == Fracture::Shatter && mShardsThisFrame < shardsPerFrame)
    {
        bool shattered = piece.outline >= 0 ? ShatterShard(piece, transform, velocity) : ShatterPane(piece, transform, velocity);
        if (shattered)
        {
            SpawnDebris(piece, velocity, Math::Max(2, material.chips/2), material.chipScale);
            return;
        }
    }

    // A prop breaks into chips only: its halves would be boards, not the thing it was
    bool block = index < mBlueprint.pieces.Count() && mBlueprint.pieces[index].shape == Shape::Prism &&
        mBlueprint.pieces[index].style == CastlePieceDef::blockStyle;
    bool split = !burntOut && !piece.loose && material.fracture == Fracture::Split && (piece.half.SqrLength() > 0.0f || block) &&
        piece.reach*2.0f >= material.splitSize*unit &&
        (block ? SplitBlock(index, piece, transform, velocity, spin) : SplitPiece(piece, transform, velocity, spin));

    int chips = piece.loose ? material.chips + 2 : material.chips;
    if (split)
        chips = Math::Max(1, chips/2);

    float scale = material.chipScale*(piece.burning || piece.shade < 0.5f ? 0.7f : 1.0f);
    SpawnDebris(piece, velocity, chips, scale);
}

// Halves a box along its longest side at a random place; the halves part a little and fly on
bool Castle::SplitPiece(const Piece& piece, const b3WorldTransform& transform, const Vec3F& velocity, const Vec3F& spin)
{
    if (mFragmentChunk < 0 || mFreeSlots.size() < 2)
        return false;

    Vec3F extents = piece.half;
    int axis = extents.x >= extents.y && extents.x >= extents.z ? 0 : (extents.y >= extents.z ? 1 : 2);
    float length = extents.Get(axis)*2.0f;
    float cut = length*Math::Random(0.36f, 0.64f);

    Rotation rotation(transform.q);
    Vec3F direction = rotation*Vec3F(axis == 0 ? 1.0f : 0.0f, axis == 1 ? 1.0f : 0.0f, axis == 2 ? 1.0f : 0.0f);
    Vec3F origin = PhysicsUtils::PointToWorld(transform.p);

    mStats.splits++;
    for (int part = 0; part < 2; part++)
    {
        float from = part == 0 ? 0.0f : cut;
        float to = part == 0 ? cut : length;
        Vec3F half = piece.half;
        half.Get(axis) = (to - from)*0.5f - 0.5f;

        float middle = (from + to)*0.5f - length*0.5f;
        Vec3F position = origin + direction*middle;
        Vec3F push = direction*(part == 0 ? -fragmentPush : fragmentPush);
        Vec3F twist = spin + Vec3F(RandomSigned(), RandomSigned(), RandomSigned())*2.0f;

        CarryFire(piece, SpawnFragment(piece, half, position, transform.q, velocity + push, twist, axis, part == 0 ? 1.0f : -1.0f));
    }

    return true;
}

// Halves a block of a polygonal wall across its longest reach at a random place, as SplitPiece halves a box; a block
// of more corners than a fragment's slot holds crumbles
bool Castle::SplitBlock(int index, const Piece& piece, const b3WorldTransform& transform, const Vec3F& velocity, const Vec3F& spin)
{
    const CastlePieceDef& def = mBlueprint.pieces[index];
    int count = def.points.Count()/2;
    if (mFragmentChunk < 0 || mFreeSlots.size() < 2 || count < 3 || count > 6)
        return false;

    Vector<Vec2F> outline;
    for (int i = 0; i < count; i++)
        outline.Add(Vec2F(def.points[i].x, def.points[i].y));

    Vec2F axis(1.0f, 0.0f);
    float longest = 0.0f;
    for (int i = 0; i < count; i++)
    {
        for (int j = i + 1; j < count; j++)
        {
            Vec2F delta = outline[j] - outline[i];
            if (delta.SqrLength() > longest)
            {
                longest = delta.SqrLength();
                axis = delta.Normalized();
            }
        }
    }

    float low = 1e9f, high = -1e9f;
    for (auto& point : outline)
    {
        low = Math::Min(low, point.Dot(axis));
        high = Math::Max(high, point.Dot(axis));
    }

    float cut = Math::Lerp(low, high, Math::Random(0.36f, 0.64f));
    float bottom = def.points[0].z;
    float top = def.points[count].z;
    Rotation rotation(transform.q);
    Vec3F origin = PhysicsUtils::PointToWorld(transform.p);
    Vec3F direction = rotation*Vec3F(axis.x, axis.y, 0.0f);

    mStats.splits++;
    for (int part = 0; part < 2; part++)
    {
        // The side of the cut the part keeps, half a world unit off it as a box's halves part
        float side = part == 0 ? -1.0f : 1.0f;
        float limit = cut + side*0.5f;
        Vector<Vec2F> half;
        for (int i = 0; i < count; i++)
        {
            Vec2F a = outline[i];
            Vec2F b = outline[(i + 1)%count];
            float da = (a.Dot(axis) - limit)*side;
            float db = (b.Dot(axis) - limit)*side;
            if (da >= 0.0f)
                half.Add(a);

            if ((da >= 0.0f) != (db >= 0.0f))
                half.Add(a + (b - a)*(da/(da - db)));
        }

        if (half.Count() < 3)
            continue;

        Vec2F center;
        for (auto& point : half)
            center += point*(1.0f/(float)half.Count());

        Vector<Vec3F> points;
        for (int ring = 0; ring < 2; ring++)
        {
            for (auto& point : half)
                points.Add(Vec3F(point.x - center.x, point.y - center.y, ring == 0 ? bottom : top));
        }

        Vec3F position = origin + rotation*Vec3F(center.x, center.y, 0.0f);
        Vec3F push = direction*(side*fragmentPush);
        Vec3F twist = spin + Vec3F(RandomSigned(), RandomSigned(), RandomSigned())*2.0f;
        CarryFire(piece, SpawnBlockFragment(piece, def, points, position, transform.q, velocity + push, twist));
    }

    return true;
}

// A half of a broken block in a slot of the mesh of fragments, a block itself
int Castle::SpawnBlockFragment(const Piece& parent, const CastlePieceDef& def, const Vector<Vec3F>& points, const Vec3F& position,
                               const b3Quat& rotation, const Vec3F& velocity, const Vec3F& spin)
{
    Vec3F min(1e9f, 1e9f, 1e9f), max(-1e9f, -1e9f, -1e9f);
    for (auto& point : points)
    {
        min = Vec3F(Math::Min(min.x, point.x), Math::Min(min.y, point.y), Math::Min(min.z, point.z));
        max = Vec3F(Math::Max(max.x, point.x), Math::Max(max.y, point.y), Math::Max(max.z, point.z));
    }

    Vec3F size = max - min;
    if (mFreeSlots.empty() || size.x <= 2.0f || size.y <= 2.0f || size.z <= 2.0f)
        return -1;

    const CastleMaterialInfo& material = MaterialOf(parent.material);
    float toPhysics = 1.0f/PhysicsUtils::Scale();
    std::vector<b3Vec3> hullPoints;
    Vec3F center;
    for (auto& point : points)
    {
        hullPoints.push_back(b3Vec3{ point.x*toPhysics, point.y*toPhysics, point.z*toPhysics });
        center += point*(1.0f/(float)points.Count());
    }

    b3HullData* hull = b3CreateHull(hullPoints.data(), (int)hullPoints.size(), (int)hullPoints.size());
    if (!hull)
        return -1;

    b3BodyDef bodyDef = b3DefaultBodyDef();
    bodyDef.type = b3_dynamicBody;
    bodyDef.position = PhysicsUtils::ToPhysics(position);
    bodyDef.rotation = rotation;
    bodyDef.linearVelocity = PhysicsUtils::VectorToPhysics(velocity);
    bodyDef.angularVelocity = b3Vec3{ spin.x, spin.y, spin.z };
    bodyDef.angularDamping = 0.05f;
    bodyDef.sleepThreshold = sleepSpeed;

    Piece piece;
    piece.body = b3CreateBody(o2Physics3D.GetWorldId(), &bodyDef);
    piece.material = parent.material;
    piece.kind = parent.kind;
    piece.stage = parent.stage;
    piece.home = position;
    piece.center = center;
    piece.position = position + Rotation(rotation)*center;
    piece.reach = Math::Max(size.x, Math::Max(size.y, size.z))*0.5f;
    piece.weight = 0.0f;
    piece.counted = true;
    piece.color = parent.color;
    piece.tile = parent.tile;
    piece.shade = parent.shade;
    piece.awake = true;

    piece.strength = material.strength*Math::Clamp(0.6f + 0.4f*piece.reach/unit, 0.5f, 2.5f);
    piece.damage = Math::Min(parent.damage*fragmentDamage, piece.strength*0.8f);
    piece.cracked = piece.damage > piece.strength*material.crack;

    b3ShapeDef shapeDef = MakeShapeDef(material.density, material.friction, material.restitution, PhysicsLayers::Piece,
                                       PhysicsLayers::All, true);
    b3CreateHullShape(piece.body, &shapeDef, hull);
    b3DestroyHull(hull);

    std::vector<UInt> indexes;
    piece.sourceVertex = (int)mVertices.size();
    CastleGeometry::AddBlock(mVertices, indexes, points, def.outward, def.relief, piece.color, LookOfPiece(piece.material, piece.tile));
    piece.vertexCount = (int)mVertices.size() - piece.sourceVertex;
    return PlaceFragment(piece, indexes);
}

// A piece split off a broken one, in a slot of the mesh of fragments; wood gets splinters on the end it broke at
int Castle::SpawnFragment(const Piece& parent, const Vec3F& half, const Vec3F& position, const b3Quat& rotation,
                          const Vec3F& velocity, const Vec3F& spin, int cutAxis, float cutSide)
{
    if (mFreeSlots.empty() || half.x <= 1.0f || half.y <= 1.0f || half.z <= 1.0f)
        return -1;

    const CastleMaterialInfo& material = MaterialOf(parent.material);

    b3BodyDef bodyDef = b3DefaultBodyDef();
    bodyDef.type = b3_dynamicBody;
    bodyDef.position = PhysicsUtils::ToPhysics(position);
    bodyDef.rotation = rotation;
    bodyDef.linearVelocity = PhysicsUtils::VectorToPhysics(velocity);
    bodyDef.angularVelocity = b3Vec3{ spin.x, spin.y, spin.z };
    bodyDef.angularDamping = 0.05f;
    bodyDef.sleepThreshold = sleepSpeed;

    Piece piece;
    piece.body = b3CreateBody(o2Physics3D.GetWorldId(), &bodyDef);
    piece.material = parent.material;
    piece.kind = parent.kind;
    piece.stage = parent.stage;
    piece.home = position;
    piece.position = position;
    piece.half = half;
    piece.reach = Math::Max(half.x, Math::Max(half.y, half.z));
    piece.weight = 0.0f;
    piece.counted = true;
    piece.color = parent.color;
    piece.tile = parent.tile;
    piece.shade = parent.shade;
    piece.awake = true;

    float size = piece.reach/unit;
    piece.strength = material.strength*Math::Clamp(0.6f + 0.4f*size, 0.5f, 2.5f);
    piece.damage = Math::Min(parent.damage*fragmentDamage, piece.strength*0.8f);
    piece.cracked = piece.damage > piece.strength*material.crack;

    float toPhysics = 1.0f/PhysicsUtils::Scale();
    b3ShapeDef shapeDef = MakeShapeDef(material.density, material.friction, material.restitution, PhysicsLayers::Piece,
                                       PhysicsLayers::All, true);
    b3BoxHull hull = b3MakeBoxHull(half.x*toPhysics, half.y*toPhysics, half.z*toPhysics);
    b3CreateHullShape(piece.body, &shapeDef, &hull.base);

    std::vector<UInt> indexes;
    piece.sourceVertex = (int)mVertices.size();
    CastleGeometry::Look look = LookOfPiece(piece.material, piece.tile);
    CastleGeometry::AddBox(mVertices, indexes, half*-1.0f, half, piece.color, look);
    bool splintered = IsWood(piece.material) && cutAxis >= 0;
    if (splintered && splinterTeeth > 0)
        CastleGeometry::AddSplinters(mVertices, indexes, half, cutAxis, cutSide, Math::Min(splinterTeeth, kMaxTeeth),
                                     CastleGeometry::Shade(piece.color, 1.1f), look);

    // The torn fibers over the jagged end: cards of the splinter texture
    std::vector<PieceVertex> cardVertices;
    std::vector<UInt> cardIndexes;
    if (splintered && mSplinterMesh)
        CastleGeometry::AddSplinterCards(cardVertices, cardIndexes, half, cutAxis, cutSide, Math::Min(splinterCards, 4),
                                         CastleGeometry::Shade(piece.color, 1.15f));

    piece.vertexCount = (int)mVertices.size() - piece.sourceVertex;
    int placed = PlaceFragment(piece, indexes);
    if (placed >= 0 && !cardVertices.empty())
        WriteSplinterSlot(mPieces[placed].slot, placed, cardVertices, cardIndexes);

    return placed;
}

// Gives a piece split off a broken one a slot of the mesh of fragments and puts it in the list of pieces
int Castle::PlaceFragment(Piece& piece, const std::vector<UInt>& indexes)
{
    int slot = mFreeSlots.back();
    mFreeSlots.pop_back();

    piece.vertexCount = Math::Min(piece.vertexCount, kFragmentVertices);
    piece.chunk = mFragmentChunk;
    piece.meshOffset = slot*kFragmentVertices;
    piece.slot = slot;
    piece.alive = true;

    int index = mPieces.Count();
    EnsurePalette(index + 1);

    Chunk& chunk = mChunks[mFragmentChunk];
    WriteLooks(chunk.mesh->GetVertices<Vertex>() + piece.meshOffset, &mVertices[(size_t)piece.sourceVertex], piece.vertexCount);
    WriteLocal(chunk.mesh->GetVertices<Vertex>() + piece.meshOffset, piece, index);

    // The triangles of the slot: the piece's own, the rest folded into a point
    VertexIndex* slotIndexes = chunk.mesh->GetIndexes() + (size_t)slot*kFragmentTriangles*3;
    UInt slotBase = (UInt)(slot*kFragmentVertices);
    int indexCount = Math::Min((int)indexes.size(), kFragmentTriangles*3);
    for (int i = 0; i < kFragmentTriangles*3; i++)
        slotIndexes[i] = i < indexCount ? indexes[(size_t)i] - (UInt)piece.sourceVertex + slotBase : slotBase;

    mFragmentSlotsUsed = Math::Max(mFragmentSlotsUsed, slot + 1);
    WriteSplinterSlot(slot, -1, {}, {});
    chunk.mesh->vertexCount = (UInt)(mFragmentSlotsUsed*kFragmentVertices);
    chunk.mesh->polyCount = (UInt)(mFragmentSlotsUsed*kFragmentTriangles);
    chunk.mesh->OnChanged();

    if (piece.body.index1 >= (int)mBodyToPiece.size())
        mBodyToPiece.resize((size_t)piece.body.index1 + 256, 0);

    mBodyToPiece[piece.body.index1] = index + 1;
    mPieces.Add(piece);
    WritePiece(mPieces.Last(), b3Body_GetTransform(piece.body));
    WritePaletteLook(index);

    return index;
}

float Castle::TakeBigBlast(float atLeast)
{
    float blast = mBigBlast >= atLeast ? mBigBlast : 0.0f;
    mBigBlast = 0.0f;
    return blast;
}

void Castle::Explode(const Vec3F& center, float radius, float damage, float impulse)
{
    mBigBlast = Math::Max(mBigBlast, radius);

    // A big blast booms and shakes the hand that holds the phone; a small one pops
    bool big = radius >= 260.0f;
    SoundBank::PlayAt(big ? "explosion" : "blast", center, 1.0f, big ? 1.0f - Math::Clamp01((radius - 260.0f)/1500.0f)*0.3f : 1.0f);
    SoundBank::Haptic(big ? "explosion" : "medium", big ? Math::Clamp(radius/1200.0f, 0.55f, 1.0f) : 0.8f);

    Vector<int> damaged;
    Vector<float> amounts;
    for (int i = 0; i < mPieces.Count(); i++)
    {
        Piece& piece = mPieces[i];
        bool hard = IsHard(piece);
        if (!piece.alive || (IsInert(piece) && !hard))
            continue;

        float distance = Math::Max(0.0f, (piece.position - center).Length() - piece.reach);
        if (distance >= radius)
            continue;

        if (hard)
            FlashHardWall(piece.part);

        damaged.Add(i);
        amounts.Add(damage*(1.0f - distance/radius));

        if (piece.kind == Kind::Glass)
        {
            piece.hit = true;
            piece.hitPoint = center;
            piece.hitVelocity = (piece.position - center).Normalized()*(700.0f*impulse*(1.0f - distance/radius) + 150.0f);
        }
    }

    for (int i = 0; i < damaged.Count(); i++)
        DamagePiece(damaged[i], amounts[i]);

    Push(center, radius, impulse);
}

void Castle::Push(const Vec3F& center, float radius, float impulse)
{
    b3ExplosionDef explosion = b3DefaultExplosionDef();
    explosion.position = PhysicsUtils::ToPhysics(center);
    explosion.radius = radius/PhysicsUtils::Scale();
    explosion.falloff = explosion.radius*0.5f;
    explosion.impulsePerArea = impulse;
    b3World_Explode(o2Physics3D.GetWorldId(), &explosion);
}

// Explosions of barrels wait a moment, so a row of them goes off one by one
void Castle::UpdateBlasts(float dt)
{
    for (int i = 0; i < mBlasts.Count(); i++)
    {
        mBlasts[i].delay -= dt;
        if (mBlasts[i].delay > 0.0f)
            continue;

        Blast blast = mBlasts[i];
        mBlasts.RemoveAt(i);
        i--;

        EffectPool::Play(explosionEffect, blast.position);
        SceneLighting::AddFlash(blast.position + Vec3F(0.0f, 0.0f, 80.0f), blast.radius*2.6f, Color4(255, 168, 80, 255), 1.8f, 0.5f);
        SceneLighting::AddScorch(blast.position, blast.radius*0.8f);
        mDamageStage = blast.stage;
        Explode(blast.position, blast.radius, blast.damage, blast.impulse);
        if (blast.ignite > 0.0f)
            Ignite(blast.position, blast.radius*blast.ignite);
        mDamageStage = -1;
        SceneLighting::MarkShadowsDirty();
    }
}

// Lights the fuse of a bomb: true while it burns, false when the bomb is no bomb or has no fuse and goes off now
bool Castle::LightFuse(int index)
{
    Piece& piece = mPieces[index];
    const CastleMaterialInfo& material = MaterialOf(piece.material);
    float fuse = mLevelFuse >= 0.0f ? mLevelFuse : chainFuse;
    if (material.explosionRadius <= 0.0f || fuse <= 0.0f)
        return false;

    // A cylinder vents first: its jet is its fuse
    if (material.thrust > 0.0f)
    {
        StartVent(index);
        return piece.vent >= 0.0f;
    }

    if (piece.lit >= 0.0f)
        return true;

    piece.lit = fuse*Math::Max(material.fuseScale, 0.4f)*Math::Random(0.8f, 1.25f);
    piece.litTotal = piece.lit;
    piece.litSpark = 0.0f;
    mLit.Add(index);
    SoundBank::PlayAt("ignite", piece.position, 0.6f, 1.25f);
    return true;
}

// A lit bomb sparks and blinks faster and faster, then goes off
void Castle::UpdateFuses(float dt)
{
    int sparks = 0;
    for (int k = mLit.Count() - 1; k >= 0; k--)
    {
        int index = mLit[k];
        Piece& piece = mPieces[index];
        if (!piece.alive || piece.lit < 0.0f)
        {
            mLit.RemoveAt(k);
            continue;
        }

        piece.lit -= dt;
        if (piece.lit <= 0.0f)
        {
            mLit.RemoveAt(k);
            piece.lit = -1.0f;
            BreakPiece(index);
            continue;
        }

        float left = Math::Clamp01(piece.lit/Math::Max(piece.litTotal, 0.05f));
        piece.litSpark -= dt;
        if (piece.litSpark <= 0.0f && sparks < 4)
        {
            sparks++;
            piece.litSpark = 0.1f + 0.12f*left;
            if (!Integration::IsHeadless())
                EffectPool::Play(fuseEffect, piece.position + Vec3F(0.0f, 0.0f, piece.reach*0.7f));
        }

        float blink = 0.5f + 0.5f*std::sin((1.0f - left)*(1.0f - left)*60.0f + 1.0f);
        TintPiece(index, Color4(255, 60, 30, 255), (0.25f + 0.5f*(1.0f - left))*blink);
    }
}

void Castle::Ignite(const Vec3F& center, float radius)
{
    for (int i = 0; i < mPieces.Count(); i++)
    {
        const Piece& piece = mPieces[i];
        if (!piece.alive || piece.burning || piece.ashen || IsInert(piece) || !MaterialOf(piece.material).flammable)
            continue;

        if (mDamageStage >= 0 && mDamageStage != mFocusStage && piece.stage != mDamageStage)
            continue;

        if ((piece.position - center).Length() - piece.reach < radius)
            StartBurning(i);
    }
}

void Castle::StartBurning(int index)
{
    Piece& piece = mPieces[index];
    if (!piece.alive || piece.burning || piece.ashen || IsInert(piece))
        return;

    const CastleMaterialInfo& material = MaterialOf(piece.material);
    piece.burning = true;
    piece.burnLeft = material.burnTime*Math::Random(0.8f, 1.2f);
    piece.burnTotal = piece.burnLeft;
    piece.spreadTimer = (mLevelFireStep >= 0.0f ? mLevelFireStep : fireSpreadTime)*Math::Random(0.5f, 1.0f);
    piece.fuse = material.explosionRadius > 0.0f && material.thrust <= 0.0f ?
        fuseTime*material.fuseScale*Math::Random(0.8f, 1.2f) : -1.0f;
    mBurning.Add(index);

    if (material.thrust > 0.0f)
        StartVent(index);
}

// Burning pieces char, spread the fire to their flammable neighbours and burn away; barrels go off.
// The flames shown are a few looping effects kept on the burning pieces
void Castle::UpdateFires(float dt)
{
    bool shaded = IsBurnShaded();
    for (int k = mBurning.Count() - 1; k >= 0; k--)
    {
        int index = mBurning[k];
        Piece& piece = mPieces[index];
        if (!piece.alive || !piece.burning)
        {
            mBurning.RemoveAt(k);
            continue;
        }

        if (piece.fuse >= 0.0f)
        {
            piece.fuse -= dt;
            if (piece.fuse < 0.0f)
            {
                mBurning.RemoveAt(k);
                BreakPiece(index);
                continue;
            }
        }

        const CastleMaterialInfo& material = MaterialOf(piece.material);
        piece.burnLeft -= dt;

        // The shader of the pieces turns the wood to char and glowing coal by the level; without it the
        // piece darkens and shows the char tile
        if (shaded)
            SetBurnLevel(piece, Math::RoundToInt((1.0f - Math::Clamp01(piece.burnLeft/Math::Max(piece.burnTotal, 0.1f)))*kBurnLevels));
        else
        {
            float shade = 0.28f + 0.72f*Math::Clamp01(piece.burnLeft/Math::Max(material.burnTime, 0.1f));
            if (piece.shade - shade > 0.06f)
            {
                if (!piece.charred && material.charTile >= 0 && shade < charShade)
                {
                    RetilePiece(piece, material.charTile);
                    shade = Math::Min(1.0f, shade + 0.3f);
                }

                PaintPiece(piece, shade);
            }
        }

        if (piece.burnLeft <= 0.0f)
        {
            mBurning.RemoveAt(k);
            CrumbleToAsh(index);
            continue;
        }

        piece.spreadTimer -= dt;
        if (piece.spreadTimer > 0.0f)
            continue;

        piece.spreadTimer = mLevelFireStep >= 0.0f ? mLevelFireStep : fireSpreadTime;
        Vec3F center = piece.position;
        float reach = piece.reach + (mLevelFireReach >= 0.0f ? mLevelFireReach : fireReach);
        float chance = mLevelFireChance >= 0.0f ? mLevelFireChance : fireSpreadChance;

        for (int i = 0; i < mPieces.Count(); i++)
        {
            const Piece& other = mPieces[i];
            if (!other.alive || other.burning || other.ashen || IsInert(other) || !MaterialOf(other.material).flammable)
                continue;

            // What is left burning of a stage past its turn does not set the next one alight, as its late blasts
            if (other.stage != piece.stage && piece.stage != mFocusStage)
                continue;

            if ((other.position - center).Length() - other.reach < reach && Math::Random(0.0f, 1.0f) < chance)
                StartBurning(i);
        }
    }

    mStats.burning = Math::Max(mStats.burning, mBurning.Count());

    // The first fires light what is around them; the shader makes them flicker
    Vector<Vec3F> lights;
    for (int i = 0; i < mBurning.Count() && lights.Count() < 3; i++)
        lights.Add(mPieces[mBurning[i]].position + Vec3F(0.0f, 0.0f, 50.0f));

    SceneLighting::SetFireLights(lights, 340.0f, Color4(255, 150, 60, 255), 1.0f);

    UpdateFireViews();
}

// The flames of a burning piece run along its longest side: the emitters of a fire effect emit over the box
// of the piece as it is now, more of them for a longer piece, within the budget of the flames of all fires.
// A fire stays with its piece while it burns; a free one goes to the burning piece nearest to the camera that
// is not next to another fire
void Castle::UpdateFireViews()
{
    if (!fireEffect)
        return;

    int assigned = 0;
    for (auto& fire : mFires)
    {
        if (fire.piece >= 0 && (fire.piece >= mPieces.Count() || !mPieces[fire.piece].alive || !mPieces[fire.piece].burning))
            fire.piece = -1;

        if (fire.piece >= 0)
            assigned++;
    }

    int wanted = Math::Min(mBurning.Count(), maxFires);
    for (int i = mFires.Count() - 1; i >= 0 && assigned > wanted; i--)
    {
        if (mFires[i].piece >= 0)
        {
            mFires[i].piece = -1;
            assigned--;
        }
    }

    Vec3F view = SceneLighting::GetViewPoint();
    float apart = Math::Max(fireSpan, 1.0f)*1.2f;
    while (assigned < wanted)
    {
        int best = -1;
        float bestScore = 0.0f;
        for (int index : mBurning)
        {
            const Piece& piece = mPieces[index];
            bool taken = false;
            float score = (piece.position - view).Length();
            for (auto& fire : mFires)
            {
                if (fire.piece == index)
                {
                    taken = true;
                    break;
                }

                if (fire.piece >= 0 && (mPieces[fire.piece].position - piece.position).Length() < apart)
                    score += 5000.0f;
            }

            if (!taken && (best < 0 || score < bestScore))
            {
                best = index;
                bestScore = score;
            }
        }

        if (best < 0)
            break;

        FireView* free = nullptr;
        for (auto& fire : mFires)
        {
            if (fire.piece < 0)
            {
                free = &fire;
                break;
            }
        }

        if (!free)
        {
            auto prevMode = Actor::GetDefaultCreationMode();
            Actor::SetDefaultCreationMode(ActorCreateMode::InScene);
            auto actor = fireEffect->Instantiate();
            Actor::SetDefaultCreationMode(prevMode);

            if (!actor)
                break;

            GetActor()->AddChild(actor);
            actor->transform->SetWorldPosition(mPieces[best].position);

            FireView fire;
            fire.actor = actor;
            fire.emitters = actor->GetComponentsInChildren<ParticlesEmitterComponent>();
            for (auto& emitter : fire.emitters)
            {
                fire.rates.Add(emitter->GetParticlesPerSecond());
                fire.limits.Add(emitter->GetMaxParticles());
            }

            mFires.Add(fire);
            free = &mFires.Last();
        }

        free->piece = best;
        assigned++;
    }

    float budget = (Math::Max(fireBudget, 1.0f) - 1.0f)*(float)Math::Max(maxFires, 1);
    for (auto& fire : mFires)
    {
        bool used = fire.piece >= 0;
        if (fire.actor->IsEnabled() != used)
            fire.actor->SetEnabled(used);

        if (!used)
            continue;

        const Piece& piece = mPieces[fire.piece];
        Vec3F half = piece.half.SqrLength() > 0.0f ? piece.half : Vec3F(piece.reach, piece.reach, piece.reach)*0.6f;
        int axis = half.x >= half.y && half.x >= half.z ? 0 : (half.y >= half.z ? 1 : 2);
        float length = half.Get(axis)*2.0f;
        float scale = Math::Clamp(length/Math::Max(fireSpan, 1.0f), 1.0f, Math::Max(fireMaxScale, 1.0f));
        scale = Math::Min(scale, 1.0f + Math::Max(budget, 0.0f));
        budget -= scale - 1.0f;

        Rotation rotation(b3Body_GetRotation(piece.body));
        Vec3F axes[3] = { rotation*Vec3F(1.0f, 0.0f, 0.0f), rotation*Vec3F(0.0f, 1.0f, 0.0f), rotation*Vec3F(0.0f, 0.0f, 1.0f) };
        int second = (axis + 1)%3;
        int third = (axis + 2)%3;

        // The sphere shape emits in x and y of 0..1 and z of -0.5..0.5 of the basis
        Basis3D basis;
        basis.xv = axes[axis]*length*0.92f;
        basis.yv = axes[second]*half.Get(second)*2.0f;
        basis.zv = axes[third]*half.Get(third)*2.0f;
        basis.origin = piece.position - basis.xv*0.5f - basis.yv*0.5f;

        // The lower qualities burn with fewer flames and less smoke: every layer of them costs the phone's graphics
        float share = SceneLighting::GetParticleShare();
        for (int k = 0; k < fire.emitters.Count(); k++)
        {
            auto& emitter = fire.emitters[k];
            emitter->Set3DBasis(basis);
            emitter->SetParticlesPerSecond(fire.rates[k]*scale*share);
            emitter->SetMaxParticles(Math::Max(1, Math::CeilToInt((float)fire.limits[k]*scale*share)));
        }
    }
}

// A big piece hitting the ground or a rock raises a puff of dust, a few a second at most
void Castle::RaiseDust(int piece, const Vec3F& point, float speed)
{
    if (piece < 0 || mPieces[piece].reach < unit*0.7f || mTime - mLastDust < dustInterval || mEffectsThisFrame >= breakEffectsPerFrame ||
        Integration::IsHeadless())
        return;

    if (!impactDust)
        impactDust = AssetRef<ActorAsset>("Effects/GroundDust.proto");

    mLastDust = mTime;
    mEffectsThisFrame++;
    EffectPool::Play(impactDust, point);
}

void Castle::AddDebrisNoise(const Vec3F& point, float size, bool wood)
{
    float total = mDebrisWood + mDebrisStone;
    mDebrisSpot = total > 0.0f ? Math::Lerp(mDebrisSpot, point, size/(total + size)) : point;
    (wood ? mDebrisWood : mDebrisStone) += size;
}

void Castle::UpdateDebrisNoise(float dt)
{
    float total = mDebrisWood + mDebrisStone;
    if (total > 0.9f && mTime - mLastRustle > 0.4f)
    {
        mLastRustle = mTime;
        bool wood = mDebrisWood > mDebrisStone;
        SoundBank::PlayAt(wood ? "wood_rustle" : "stone_rustle", mDebrisSpot, Math::Clamp(0.35f + total*0.12f, 0.35f, 1.0f));
        if (mDebrisWood > 0.6f && mDebrisStone > 0.6f)
            SoundBank::PlayAt(wood ? "stone_rustle" : "wood_rustle", mDebrisSpot, 0.5f);
    }

    if (total > 4.0f && mTime - mLastCrumble > 1.1f)
    {
        mLastCrumble = mTime;
        float strength = Math::Clamp01(total/10.0f);
        SoundBank::PlayAt("crumble", mDebrisSpot, 0.55f + 0.45f*strength);
        SoundBank::Haptic("crumble", 0.5f + 0.5f*strength);
    }

    // The noise of the breaks fades over a third of a second or so
    float keep = std::exp(-dt*3.0f);
    mDebrisWood *= keep;
    mDebrisStone *= keep;
}

void Castle::IgniteAround(float x, float y, float z, float radius)
{
    Ignite(Vec3F(x, y, z), radius);
}

int Castle::GetBurningCount() const
{
    return mBurning.Count();
}

bool Castle::IsBurnShaded() const
{
    return SceneLighting::GetPieceMaterial() != nullptr;
}

// The level is written to the alpha of the piece's own vertices too, so a repaint keeps it
void Castle::SetBurnLevel(Piece& piece, int level)
{
    level = Math::Clamp(level, 0, kBurnLevels);
    if (level == piece.burnLevel)
        return;

    piece.burnLevel = level;
    UInt alpha = (UInt)(255 - level) << 24;
    Vertex* skin = piece.skinMeshOffset >= 0 && mSkinMesh ? mSkinMesh->GetVertices<Vertex>() + piece.skinMeshOffset : nullptr;
    for (int i = 0; i < piece.vertexCount; i++)
    {
        PieceVertex& source = mVertices[(size_t)(piece.sourceVertex + i)];
        source.color = (source.color & 0x00FFFFFFu) | alpha;
        if (skin)
            skin[i].color = (skin[i].color & 0x00FFFFFFu) | alpha;
    }

    WritePaletteLook((int)(&piece - mPieces.Data()));
}

// A piece split off a burning one burns on from where its parent was
void Castle::CarryFire(const Piece& parent, int index)
{
    if (index < 0 || index >= mPieces.Count())
        return;

    Piece& piece = mPieces[index];
    if (IsBurnShaded())
        SetBurnLevel(piece, parent.burnLevel);

    if (!parent.burning || parent.burnLeft <= 0.0f || piece.burning)
        return;

    piece.burning = true;
    piece.burnTotal = parent.burnTotal;
    piece.burnLeft = parent.burnLeft;
    piece.spreadTimer = fireSpreadTime;
    piece.fuse = -1.0f;
    mBurning.Add(index);
}

// The pieces' shader gets the time of the glowing coal and where the char tile is
void Castle::UpdateBurnMaterial()
{
    RectF strip = SceneLighting::GetTextureRect(texture);
    int charTile = materials.Count() > M::Timber && materials[M::Timber].charTile >= 0 ? materials[M::Timber].charTile : 10;
    Vector<float> values = {
        mTime, strip.left, (strip.right - strip.left)/(float)kTiles, (float)charTile,
        strip.bottom, strip.top - strip.bottom, emberGlow, 0.0f };

    for (const Ref<Material>& material : { SceneLighting::GetPieceMaterial(), SceneLighting::GetPiecePlainMaterial() })
    {
        auto param = material ? DynamicCast<ShaderParamFloatVector>(material->GetShaderParam("u_burn")) : nullptr;
        if (!param)
            continue;

        param->SetValue(values);
        material->InvalidateHash();
    }
}

int Castle::SpawnDebris(const Piece& piece, const Vec3F& velocity, int count, float scale)
{
    int last = -1;
    float speed = velocity.Length();
    float spread = piece.reach*0.6f;
    bool shards = MaterialOf(piece.material).fracture == Fracture::Shatter;

    for (int i = 0; i < count && mDebrisThisFrame < debrisPerFrame; i++)
    {
        int index = TakeDebris();
        if (index < 0)
            break;

        mDebrisThisFrame++;
        mStats.debris++;

        Debris& debris = mDebris[index];
        debris.active = true;
        debris.timeLeft = debrisLifetime*Math::Random(0.7f, 1.2f);
        mActiveDebris++;

        CastleGeometry::Look look = LookOfPiece(piece.material, piece.tile);
        look.rim = 2.5f;
        look.rimShade = 0.8f;

        Vec3F half = debris.half*scale;
        if (shards)
            half.y *= 0.25f;

        Color4 color = CastleGeometry::Shade(piece.color, piece.shade);
        color.a = 255 - piece.burnLevel;
        std::vector<UInt> indexes;
        debris.vertices.clear();
        CastleGeometry::AddBox(debris.vertices, indexes, half*-1.0f, half, color, look);

        Vec3F position = piece.position + Vec3F(RandomSigned(), RandomSigned(), RandomSigned())*spread;
        float burst = shards ? 260.0f : 150.0f;
        Vec3F launch = velocity*0.6f + Vec3F(RandomSigned(), RandomSigned(), Math::Random(0.2f, 1.0f))*(burst + speed*0.25f);

        b3Body_Enable(debris.body);
        b3Body_SetTransform(debris.body, PhysicsUtils::ToPhysics(position), b3Quat{ b3Vec3{ 0.0f, 0.0f, 0.0f }, 1.0f });
        b3Body_SetLinearVelocity(debris.body, PhysicsUtils::VectorToPhysics(launch));
        b3Body_SetAngularVelocity(debris.body, b3Vec3{ RandomSigned()*8.0f, RandomSigned()*8.0f, RandomSigned()*8.0f });
        last = index;
    }

    return last;
}

// Returns a free chip of the pool; makes one while the pool is not full. The bodies of the chips are
// made once and switched on and off
int Castle::TakeDebris()
{
    for (int i = 0; i < mDebris.Count() && i < maxDebris; i++)
    {
        if (!mDebris[i].active)
            return i;
    }

    if (mDebris.Count() >= maxDebris)
        return -1;

    float size = unit*Math::Random(0.25f, 0.5f);

    Debris debris;
    debris.half = Vec3F(size*Math::Random(0.8f, 1.4f), size, size*Math::Random(0.7f, 1.1f))*0.5f;

    b3BodyDef bodyDef = b3DefaultBodyDef();
    bodyDef.type = b3_dynamicBody;
    bodyDef.isEnabled = false;
    debris.body = b3CreateBody(o2Physics3D.GetWorldId(), &bodyDef);

    // Chips fly through shots and through each other
    b3ShapeDef shapeDef = MakeShapeDef(1.0f, 0.8f, 0.0f, PhysicsLayers::Debris,
                                       PhysicsLayers::All & ~(PhysicsLayers::Debris | PhysicsLayers::Projectile), false);
    float toPhysics = 1.0f/PhysicsUtils::Scale();
    b3BoxHull hull = b3MakeBoxHull(debris.half.x*toPhysics, debris.half.y*toPhysics, debris.half.z*toPhysics);
    b3CreateHullShape(debris.body, &shapeDef, &hull.base);

    mDebris.Add(debris);

    // One mesh draws the whole pool; the triangles of every chip are the same. It is made again when the pool outgrows
    // it: a higher quality raises maxDebris during the battle
    if (!mDebrisMesh || mDebrisMesh->GetMaxVertexCount() < (UInt)(mDebris.Count()*kBoxVertices))
    {
        TextureRef textureRef;
        if (texture)
            textureRef = texture->GetTextureSource().texture;

        mDebrisMesh = mmake<Mesh>(textureRef, (UInt)(maxDebris*kBoxVertices), (UInt)(maxDebris*kBoxTriangles));

        std::vector<PieceVertex> vertices;
        std::vector<UInt> indexes;
        CastleGeometry::AddBox(vertices, indexes, Vec3F(-1.0f, -1.0f, -1.0f), Vec3F(1.0f, 1.0f, 1.0f), Color4(), CastleGeometry::Look());

        VertexIndex* meshIndexes = mDebrisMesh->GetIndexes();
        for (int slot = 0; slot < maxDebris; slot++)
        {
            for (size_t i = 0; i < indexes.size(); i++)
                meshIndexes[(size_t)slot*indexes.size() + i] = indexes[i] + (UInt)(slot*kBoxVertices);
        }
    }

    return mDebris.Count() - 1;
}

void Castle::UpdateDebris(float dt)
{
    if (mActiveDebris <= 0 || !mDebrisMesh)
        return;

    Vertex* vertices = mDebrisMesh->GetVertices<Vertex>();
    int last = -1;

    for (int i = 0; i < mDebris.Count(); i++)
    {
        Debris& debris = mDebris[i];
        Vertex* out = vertices + i*kBoxVertices;

        if (debris.active)
        {
            debris.timeLeft -= dt;
            if (debris.timeLeft <= 0.0f)
            {
                b3Body_Disable(debris.body);
                debris.active = false;
                mActiveDebris--;
            }
        }

        if (!debris.active || (int)debris.vertices.size() != kBoxVertices)
        {
            CollapseVertices(out, kBoxVertices);
            continue;
        }

        last = i;
        WriteVertices(out, debris.vertices.data(), kBoxVertices, b3Body_GetTransform(debris.body));
        WriteLooks(out, debris.vertices.data(), kBoxVertices);
    }

    mDebrisMesh->vertexCount = (UInt)((last + 1)*kBoxVertices);
    mDebrisMesh->polyCount = (UInt)((last + 1)*kBoxTriangles);
}

// The cloth follows its pole wherever the pole goes; without the pole it falls and is gone in a while
void Castle::UpdateFlags(float dt)
{
    if (mFlags.IsEmpty())
        return;

    FlagCloth::Wind wind;
    wind.direction = windDirection.Normalized();
    wind.strength = windStrength;
    wind.gusts = windGusts;
    wind.flutter = windFlutter;
    wind.gravity = clothGravity;

    for (int i = mFlags.Count() - 1; i >= 0; i--)
    {
        Flag& flag = mFlags[i];
        const Piece& pole = mPieces[flag.pole];

        if (pole.alive)
        {
            b3WorldTransform transform = b3Body_GetTransform(pole.body);
            Rotation rotation(transform.q);
            flag.cloth.Pin(PhysicsUtils::PointToWorld(transform.p) + rotation*flag.top, rotation*Vec3F(0.0f, 0.0f, -1.0f));
        }
        else if (!flag.cloth.IsLoose())
            flag.cloth.Release();

        flag.cloth.Update(dt, mTime, wind);

        if (flag.cloth.IsLoose() && flag.cloth.GetLooseTime() > looseClothTime)
            mFlags.RemoveAt(i);
    }

    FillCloth();
}

// Paints the piece with another tile of the strip: its texture coordinates move by the distance between the tiles
void Castle::RetilePiece(Piece& piece, int tile)
{
    tile = Math::Clamp(tile, 0, kTiles - 1);
    piece.charred = true;
    if (piece.tile == tile || mTiles.empty())
        return;

    float shiftU = mTiles[(size_t)tile].left - mTiles[(size_t)piece.tile].left;
    float shiftV = mTiles[(size_t)tile].bottom - mTiles[(size_t)piece.tile].bottom;
    piece.tile = tile;

    Mesh* mesh = mChunks[piece.chunk].mesh.Get();
    Vertex* vertices = mesh->GetVertices<Vertex>() + piece.meshOffset;
    Vertex* skin = piece.skinMeshOffset >= 0 && mSkinMesh ? mSkinMesh->GetVertices<Vertex>() + piece.skinMeshOffset : nullptr;
    for (int i = 0; i < piece.vertexCount; i++)
    {
        PieceVertex& source = mVertices[(size_t)(piece.sourceVertex + i)];
        source.uv.x += shiftU;
        source.uv.y += shiftV;
        vertices[i].tu = source.uv.x;
        vertices[i].tv = source.uv.y;
        if (skin)
        {
            skin[i].tu = source.uv.x;
            skin[i].tv = source.uv.y;
        }
    }

    mesh->OnChanged();
}

int Castle::GrabAround(b3BodyId holder, b3BodyId body, const Vec3F& point, float radius, int count, std::vector<b3JointId>& joints)
{
    int center = FindPiece(body);
    if (center < 0 || mPieces[center].fixed || IsInert(mPieces[center]) || count <= 0)
        return 0;

    const Piece& held = mPieces[center];

    Vector<int> near;
    Vector<float> distances;
    for (int i = 0; i < mPieces.Count(); i++)
    {
        const Piece& piece = mPieces[i];
        if (i == center || !piece.alive || piece.fixed || IsInert(piece) || piece.stage != held.stage)
            continue;

        float distance = (piece.position - point).Length() - piece.reach;
        if (distance > radius)
            continue;

        int at = near.Count();
        while (at > 0 && distances[at - 1] > distance)
            at--;

        near.Insert(i, at);
        distances.Insert(distance, at);
    }

    int made = 0;
    b3WorldId world = o2Physics3D.GetWorldId();
    for (int k = 0; k < near.Count() && made < count; k++)
    {
        const Piece& piece = mPieces[near[k]];
        b3Pos anchor = PhysicsUtils::ToPhysics((piece.position + point)*0.5f);

        b3WeldJointDef weld = b3DefaultWeldJointDef();
        weld.base.bodyIdA = holder;
        weld.base.bodyIdB = piece.body;
        weld.base.localFrameA.p = b3Body_GetLocalPoint(holder, anchor);
        weld.base.localFrameA.q = b3Conjugate(b3Body_GetRotation(holder));
        weld.base.localFrameB.p = b3Body_GetLocalPoint(piece.body, anchor);
        weld.base.localFrameB.q = b3Conjugate(b3Body_GetRotation(piece.body));
        weld.base.collideConnected = false;

        PhysicsUtils::OrderWeldBodies(weld);
        joints.push_back(b3CreateWeldJoint(world, &weld));
        b3Body_SetAwake(piece.body, true);
        made++;
    }

    return made;
}

int Castle::GetPieceSlots() const
{
    return mPieces.Count();
}

bool Castle::IsPieceAlive(int index) const
{
    return index >= 0 && index < mPieces.Count() && mPieces[index].alive;
}

bool Castle::IsPieceHard(int index) const
{
    return index >= 0 && index < mPieces.Count() && IsHard(mPieces[index]);
}

Vec3F Castle::GetPiecePosition(int index) const
{
    return IsPieceAlive(index) ? mPieces[index].position : Vec3F();
}

int Castle::GetPieceStage(int index) const
{
    return index >= 0 && index < mPieces.Count() ? mPieces[index].stage : -1;
}

b3BodyId Castle::GetPieceBody(int index) const
{
    return IsPieceAlive(index) ? mPieces[index].body : b3BodyId{};
}

float Castle::GetPieceThickness(int index) const
{
    if (!IsPieceAlive(index))
        return 0.0f;

    const Piece& piece = mPieces[index];
    if (piece.half.SqrLength() > 0.0f)
        return Math::Min(piece.half.x, Math::Min(piece.half.y, piece.half.z))*2.0f;

    return piece.reach;
}

bool Castle::IsPieceWood(int index) const
{
    return IsPieceAlive(index) && IsWood(mPieces[index].material);
}

bool Castle::IsPieceMetal(int index) const
{
    return IsPieceAlive(index) && mPieces[index].material == M::Iron;
}

bool Castle::IsPieceExplosive(int index) const
{
    return IsPieceAlive(index) && MaterialOf(mPieces[index].material).explosionRadius > 0.0f;
}

void Castle::DamagePieceBy(int index, float amount)
{
    if (!IsPieceAlive(index))
        return;

    mDirectDamage = true;
    DamagePiece(index, amount);
    mDirectDamage = false;
}

void Castle::TintPiece(int index, const Color4& tint, float amount)
{
    if (!IsPieceAlive(index))
        return;

    Piece& piece = mPieces[index];
    float coef = Math::Clamp01(amount);
    UInt mix = (UInt)(coef*256.0f);
    UInt keep = 256 - mix;
    UInt tintAbgr = tint.ABGR();

    bool skinned = piece.skinMeshOffset >= 0 && mSkinMesh;
    Mesh* mesh = skinned ? mSkinMesh.Get() : mChunks[piece.chunk].mesh.Get();
    Vertex* vertices = mesh->GetVertices<Vertex>() + (skinned ? piece.skinMeshOffset : piece.meshOffset);
    for (int i = 0; i < piece.vertexCount; i++)
    {
        UInt source = mVertices[(size_t)(piece.sourceVertex + i)].color;
        UInt own = skinned ? Darken(source, piece.shade) : source;
        UInt result = own & 0xFF000000;
        for (int shift = 0; shift < 24; shift += 8)
        {
            UInt channel = (((own >> shift) & 0xFF)*keep + ((tintAbgr >> shift) & 0xFF)*mix) >> 8;
            result |= Math::Min(channel, 255u) << shift;
        }

        vertices[i].color = result;
    }

    if (!skinned)
        mesh->OnChanged();
}

void Castle::FindPieces(const Vec3F& center, float radius, Vector<int>& pieces) const
{
    for (int i = 0; i < mPieces.Count(); i++)
    {
        const Piece& piece = mPieces[i];
        if (piece.alive && !IsInert(piece) && (piece.position - center).Length() - piece.reach < radius)
            pieces.Add(i);
    }
}

// The landform under the site: the raised grounds of the structures standing at one height, the outer line and the
// bounds of the site with its framing walls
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

    // The yard round the structures of a raised ground is raised with them; its edge keeps near the structures before
    // the battery (TerrainShape::Rise.frontReach), which sees their foot from the long slope up to it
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

// Height of the raised grounds: every one flat at its height, its slopes down by the landform - long and gentle round a
// hilltop, steep along the sides of a ridge, cliffs round a crag with a ramp up the road, steps of a mountain's
// terraces, a steep bank over the river before the site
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
            case 7: side = Math::Max(200.0f, b*0.5f); front = Math::Max(1700.0f, b*4.2f); back = Math::Max(600.0f, b*2.0f); break;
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
        rise.roundness = mTerrain == 12 && !p.line ? 0.9f : (mTerrain == 6 || mTerrain == 7 ? 0.65f : (mTerrain == 9 ? 0.6f : 0.5f));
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
            // Steepest at the top and easing out below, never bulging: the line of fire from anywhere on it clears its top
            height = Math::Max(height, b*std::pow(1.0f - Math::Clamp01((p.y0 - y)/ramp), 1.35f)*across);
        }
    }

    return height;
}

// Half width of a pass or of the hollow of a mountain at the depth: the outer line with the walls from its ends
// closes it from slope to slope, it opens wider before the line towards the battery
float Castle::LandEdge(float y, float side) const
{
    float middle = (mLineX0 + mLineX1)*0.5f;
    float site = Math::Max(mSiteX1 - middle, middle - mSiteX0) + (mTerrain == 9 ? 150.0f : 40.0f);

    // Each slope wanders out its own way, but where the outer line closes the way from slope to slope
    float wander = ((0.5f + 0.5f*TerrainShape::Fbm(y/1300.0f, side*7.3f, seed + 51, 2))*450.0f +
                    (0.5f + 0.5f*TerrainShape::Fbm(y/550.0f, side*7.3f, seed + 53, 2))*260.0f)*Smooth(Math::Abs(y - mLineY)/700.0f);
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

    // A pass and a mountain's hollow: steep slopes on both sides from the ground at their feet, ledges on their walls;
    // the line of their feet bends and the slopes rise in spurs and ravines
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
        float behind = bent.y - mSiteY1 - 400.0f - (0.5f + 0.5f*TerrainShape::Fbm(bent.x/1100.0f, 3.7f, seed + 57, 3))*900.0f;
        float spurs = 0.55f + 0.9f*TerrainShape::Ridged(x/2200.0f, y/2200.0f, seed + 59, 2);
        if (behind > 0.0f)
            height = Math::Max(height, mSiteTop + Math::Min(behind*0.55f*spurs, 3200.0f)*Smooth(behind/600.0f)*rugged);
    }

    return height;
}

// Height of the ground: raised flat pads under the barriers with slopes down to the field, a cliff under the
// castle on a cliff, hills around the field away from the line of fire, water dug out for a moat, a river or
// lakes. yard is how trodden the ground is, clear how far it is from the hills and the woods: the field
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

        // On a landform the raised grounds carry the structures with their own slopes. Elsewhere the ground of a raised
        // structure reaches out in lobes, hardly towards the battery, down slopes of their own steepness and gullies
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

    // The plain is never quite flat: a gentle swell over it, never below its level - no puddles of a river's water
    // ... calmer on the battery's way before the site: no hump between it and the foot of what it shoots at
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

    // No ground is flat: soft bumps and hollows everywhere, the yards of the stages too - gentler there, around their
    // level - but the structures themselves stand level
    // In the yards of the site the bumps are low: the shots at the stages deeper in fly low over them
    float yards = 0.0f;
    {
        float ox = Math::Max(Math::Max(fieldX0 - 200.0f - x, x - fieldX1 - 200.0f), 0.0f);
        float oy = Math::Max(Math::Max(fieldY0 - y, y - fieldY1 - 200.0f), 0.0f);
        yards = fieldX0 <= fieldX1 ? 1.0f - Smooth(std::sqrt(ox*ox + oy*oy)/400.0f) : 0.0f;
    }

    float bumps = (26.0f*TerrainShape::Fbm(x/430.0f, y/430.0f, seed + 301, 2) +
                   16.0f*TerrainShape::Fbm(x/980.0f, y/980.0f, seed + 307, 2))*(1.0f - 0.85f*corridor)*(1.0f - 0.7f*yards);
    height += bumps;
    for (auto& stage : mStages)
    {
        float dx = stage.across ? 0.0f : Math::Max(Math::Max(stage.min.x - padMargin - x, x - stage.max.x - padMargin), 0.0f);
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
        Vec2F lakes[2] = { Vec2F(fieldX0 - 300.0f, fieldY1 + 2100.0f), Vec2F(fieldX1 + 2200.0f, (fieldY0 + fieldY1)*0.5f + 400.0f) };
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
            mHeights[row*mTerrainColumns + column] = mOrigin.z + TerrainProfile(x - mOrigin.x, y - mOrigin.y, yard, clear);
            mTerrainYards[row*mTerrainColumns + column] = yard;
        }
    }

    return true;
}

void Castle::FinishTerrain()
{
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
                    bounds.min = Vec3F(Math::Min(bounds.min.x, source.x), Math::Min(bounds.min.y, source.y), Math::Min(bounds.min.z, source.z));
                    bounds.max = Vec3F(Math::Max(bounds.max.x, source.x), Math::Max(bounds.max.y, source.y), Math::Max(bounds.max.z, source.z));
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

// Rain wears the slopes down into gullies and fans; the ground of the structures and the water keep their shapes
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
    auto rain = [work, columns = mTerrainColumns, rows = mTerrainRows, cell = terrainCell, drops = (int)((float)count*erosion),
                 rainSeed = seed + 977]()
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



// The fields the ground shader paints the level by, one texel a point of the grid: r - the kind of grass, lush near
// the water and dry up the hills and on the steep slopes; g - broad brighter and darker patches; b - the distance to the
// water's edge (0.5 at it, 1200 units a whole); a - bare soil showing in the grass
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
            float bare = Smooth((TerrainShape::Fbm(x/650.0f, y/650.0f, seed + 221, 2) - 0.35f)/0.3f)*(0.3f + 0.7f*Math::Clamp01(kind))*0.8f;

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

// The ground of the site and of the way to it painted in fine texels for the ground shader: r - the road, bending over
// the field and straight into the gate, on through the yards to the heart; g - the paths trodden from it to the doors of
// the buildings, in curves; b - the worn ground round the buildings, at the gate, in patches of the yards; a - the lush
// grass along the walls where nobody walks. Soft at the edges: the shader breaks them up with noise
void Castle::BakeGroundPaint()
{
    SceneLighting::SetGroundPaint(TextureRef(), Vec2F(), Vec2F());
    mGroundWays.clear();
    mGroundWayWidths.clear();
    if (mStages.IsEmpty() || mParts.IsEmpty() || Integration::IsHeadless() || !Render::IsSingletonInitialzed())
        return;

    using Role = CastleArchitect::Role;
    const float approach = 8000.0f;
    Vec2F low = Vec2F(mOrigin.x + mSiteX0 - 1600.0f, mOrigin.y + mSiteY0 - approach);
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

    // A smooth curve through the points, each span cut into pieces of about the step
    auto curve = [&](const std::vector<Vec2F>& keys, float step)
    {
        std::vector<Vec2F> points;
        for (size_t i = 0; i + 1 < keys.size(); i++)
        {
            Vec2F p0 = keys[i > 0 ? i - 1 : 0], p1 = keys[i], p2 = keys[i + 1], p3 = keys[Math::Min(i + 2, keys.size() - 1)];
            int pieces = Math::Max(2, (int)((p2 - p1).Length()/step));
            for (int k = 0; k < pieces; k++)
            {
                float t = (float)k/(float)pieces, t2 = t*t, t3 = t2*t;
                points.push_back((p1*2.0f + (p2 - p0)*t + (p0*2.0f - p1*5.0f + p2*4.0f - p3)*t2 + (p3 - p0 + p1*3.0f - p2*3.0f)*t3)*0.5f);
            }
        }

        points.push_back(keys.back());
        return points;
    };

    const Stage& first = mStages[0];
    const Stage& heart = mStages.Last();
    Vec2F gate(mOrigin.x + (first.min.x + first.max.x)*0.5f, mOrigin.y + first.min.y);
    Vec2F heartDoor(mOrigin.x + (heart.min.x + heart.max.x)*0.5f, mOrigin.y + heart.min.y);

    // The road bends over the field and comes straight into the gate for its last stretch
    std::vector<Vec2F> keys;
    float meander = 220.0f + 200.0f*Hash(seed, 3, 77);
    for (float back = approach; back > 600.0f; back -= 650.0f)
    {
        float fade = Smooth((back - 550.0f)/2000.0f);
        keys.push_back(gate + Vec2F(TerrainShape::Fbm(back/2400.0f, 1.7f, seed + 401, 2)*meander*2.0f*fade, -back));
    }

    keys.push_back(gate - Vec2F(0.0f, 320.0f));
    keys.push_back(gate);
    std::vector<Vec2F> outside = curve(keys, 40.0f);
    stroke(Road, outside, 180.0f, 1.0f, seed + 411);
    mGroundWays.push_back(outside);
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

    std::vector<Vec2F> yardRoad = curve(inner, 30.0f);
    stroke(Road, yardRoad, 140.0f, 0.85f, seed + 413);
    mGroundWays.push_back(yardRoad);
    mGroundWayWidths.push_back(140.0f);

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
        Vec2F door = beside ? Vec2F(center.x + (roadX > center.x ? half.x : -half.x) + 30.0f*(roadX > center.x ? 1.0f : -1.0f), center.y)
                            : Vec2F(center.x, center.y - half.y - 30.0f);
        Vec2F to = nearestOnRoad(door);
        if ((to - door).Length() < 60.0f)
            continue;

        Vec2F middle = (door + to)*0.5f + Vec2F(-(to - door).y, (to - door).x).Normalized()*((Hash(i, 5, seed + 427) - 0.5f)*0.5f*(to - door).Length());
        std::vector<Vec2F> path = curve({ door, middle, to }, 25.0f);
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

// The ground of the level into the folder of CC_TERRAIN_DUMP for Work/castle/terrain/render.py: a check of its shapes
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

// The kit around the barriers: cliff blocks along the slopes of the raised ground, woods and boulders away
// from the field, bushes along its edges. All of them are baked into a few meshes by the palette of the kit;
// the cliffs and the boulders by the field get static bodies
void BakeTextured(const Mesh3DAsset& model, const Vec3F& position, float yaw, const Vec3F& scale, float shade,
                  std::vector<Vertex>& vertices, std::vector<VertexIndex>& indexes, UInt limit,
                  const std::function<void()>& flush)
{
    const auto& points = model.vertices;
    const auto& normals = model.normals;
    const auto& uvs = model.uvs;
    const auto& indices = model.indices;
    if (points.IsEmpty() || indices.IsEmpty() || (UInt)points.Count() > limit)
        return;

    if (vertices.size() + (size_t)points.Count() > limit)
        flush();

    float c = std::cos(yaw);
    float s = std::sin(yaw);
    UInt color = Color4((int)Math::Clamp(255.0f*shade, 0.0f, 255.0f), (int)Math::Clamp(255.0f*shade, 0.0f, 255.0f),
                        (int)Math::Clamp(255.0f*shade, 0.0f, 255.0f), 255).ABGR();
    size_t base = vertices.size();
    for (int i = 0; i < points.Count(); i++)
    {
        Vec3F local(points[i].x*scale.x, points[i].y*scale.y, points[i].z*scale.z);
        Vec3F at = position + Vec3F(local.x*c - local.y*s, local.x*s + local.y*c, local.z);
        Vec3F normal = i < normals.Count() ? normals[i] : Vec3F(0.0f, 0.0f, 1.0f);
        normal = Vec3F(normal.x/scale.x, normal.y/scale.y, normal.z/scale.z).Normalized();
        Vec2F uv = i < uvs.Count() ? uvs[i] : Vec2F();

        Vertex vertex(at.x, at.y, at.z, color, uv.x, uv.y);
        vertex.nx = normal.x*c - normal.y*s;
        vertex.ny = normal.x*s + normal.y*c;
        vertex.nz = normal.z;
        vertices.push_back(vertex);
    }

    for (int k = 0; k < indices.Count(); k++)
        indexes.push_back((VertexIndex)(base + indices[k]));
}

namespace
{
    // The tile of the props atlas a face of the landscape kit is painted with, by the color of the palette it takes:
    // the bark, the greens - needles on the conifers, leaves elsewhere, moss on the stones - the stone, the soil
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
        if (!decor[i].model)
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

    // A rock jutting out of a slope: from below its foot up past its brow, its own shape kept - a little wider or
    // taller, turned down the slope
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

    // Rocks out of the steep slopes of the raised ground, where the slope really is steep - not along the boxes of the
    // structures - and in groups. Not on the slope before the battery: the shots at the foot of the structures fly over it
    int outcrops = 0;
    const int maxOutcrops = 150;
    for (int s = 0; s < mParts.Count() && !kinds[(int)CastleDecor::Place::Cliff].IsEmpty() && outcrops < maxOutcrops; s++)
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
                bool ahead = py - mOrigin.y < stage.min.y && px - mOrigin.x > stage.min.x - 300.0f && px - mOrigin.x < stage.max.x + 300.0f;
                if (ahead || TerrainShape::Fbm(px/1400.0f, py/1400.0f, seed + 93, 2) < -0.15f || outcrops >= maxOutcrops)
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

    // The life of the site: by the buildings barrels, crates, sacks, a bench, a cart, tufts of grass, flowers and a bush
    // at their walls; plants along the walls and the fences, some of the dressing on their inner side; grass and
    // flowers along the edges of the road and the paths. None of it stops a shot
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

            Vec2F lo(mOrigin.x + part.min.x, mOrigin.y + part.min.y), hi(mOrigin.x + part.max.x, mOrigin.y + part.max.y);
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
                else if (along < size.x*2.0f + size.y) { at = Vec2F(hi.x - (along - size.x - size.y), hi.y); out = Vec2F(0.0f, 1.0f); }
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
                bool dress = canDress && dressed < maxDressed && (building ? random() < 0.5f : inward && random() < 0.2f);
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
                        Vec2F next = p + Vec2F(-out.y, out.x)*((random() < 0.5f ? -1.0f : 1.0f)*(70.0f + 40.0f*random()));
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
    auto scatter = [&](CastleDecor::Place place, float spacing, float density, float clearFrom, float clearTo, float clump)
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
                instance.scale = Vec3F(size*(0.85f + 0.3f*random()), size*(0.85f + 0.3f*random()), size*(0.9f + 0.25f*random()));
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

    // Outcrops of rock where the land is steep away from the field: a block from the foot of the slope up to its brow,
    // looking down it. They gather in a few places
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
                bounds.min = Vec3F(Math::Min(bounds.min.x, vertex.x), Math::Min(bounds.min.y, vertex.y), Math::Min(bounds.min.z, vertex.z));
                bounds.max = Vec3F(Math::Max(bounds.max.x, vertex.x), Math::Max(bounds.max.y, vertex.y), Math::Max(bounds.max.z, vertex.z));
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
                                                                          kind.place == CastleDecor::Place::Bush ? 80.0f : 42.0f)).first;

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

        // Painted with the props atlas: the tile by the color of the palette - bark, the greens as leaves or needles,
        // the stone as rock or as cliff strata, the soil - laid flat over every triangle along the axis it faces most,
        // from the corner of the model's box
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
                              Math::Max(Math::Max(fieldY0 - instance.position.y, instance.position.y - fieldY1), 0.0f), 0.0f);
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

    o2Debug.Log(String("Castle: decor ") + String((int)instances.size()) + " - trees " + String(counts[0]) + ", rocks " +
                String(counts[1]) + ", cliffs " + String(counts[2]) + ", bushes " + String(counts[3]) + ", dressing " + String(counts[4]) + ", plants " + String(counts[5]) + "; vertices " +
                String(vertexCount) + ", meshes " + String(mDecorMeshes.Count()) + " (casting " + String(mDecorCasters) + ")");
}

// Water lies over the whole ground at its level and shows where the ground is dug lower
void Castle::BuildWater()
{
    SceneLighting::SetWater(mWater > 0, waterLevel + mOrigin.z);
    if (mWater <= 0 || mTerrainColumns < 2)
        return;

    // The water lies only over the cells of the ground it covers, split the way the ground is, so the depth over the
    // ground in the first texture coordinate runs out to zero right where the two meet; the second is the depth that
    // already looks deep. The normal leans the way a river flows, the color is the one of the shallows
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
            float lowest = Math::Min(Math::Min(heights[0], heights[1]), Math::Min(heights[mTerrainColumns], heights[mTerrainColumns + 1]));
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

void Castle::SetQuality(int quality)
{
    int q = Math::Clamp(quality, 0, 2);
    SceneLighting::SetQuality(q);

    const float densities[3] = { 0.25f, 0.45f, 1.0f };
    const int debris[3] = { 14, 26, 64 };
    const int debrisFrame[3] = { 4, 7, 16 };
    const int effects[3] = { 1, 2, 3 };
    const int fires[3] = { 3, 5, 8 };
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

// Nothing damages, burns or grabs the stages waiting for their turn (with protectAhead), the walls that only frame
// the site and what is left of the taken stages
bool Castle::IsInert(const Piece& piece) const
{
    return piece.rubble || (piece.decor && !piece.loose) || piece.collapse >= 0.0f ||
        (protectAhead && !piece.loose && piece.stage > mFocusStage);
}

void Castle::CountDestroyed(Piece& piece)
{
    if (piece.counted)
        return;

    piece.counted = true;
    if (piece.stage >= 0 && piece.stage < mStages.Count())
        mStages[piece.stage].destroyed += piece.weight;

    if (piece.part >= 0 && piece.part < mParts.Count())
        mParts[piece.part].destroyed += piece.weight;
}

// Collects what the frames cost and logs it every few seconds while something is going on
void Castle::UpdateStats(float frameTime, float updateTime)
{
    b3WorldId world = o2Physics3D.GetWorldId();
    float physics = b3World_GetProfile(world).step*0.001f;

    mStats.frames++;
    mStats.frameSum += frameTime;
    mStats.frameMax = Math::Max(mStats.frameMax, frameTime);
    mStats.physicsSum += physics;
    mStats.physicsMax = Math::Max(mStats.physicsMax, physics);
    mStats.updateSum += updateTime;
    mStats.updateMax = Math::Max(mStats.updateMax, updateTime);
    mStats.drawSum += mDrawTime;
    mStats.drawMax = Math::Max(mStats.drawMax, mDrawTime);
    mStats.contactsMax = Math::Max(mStats.contactsMax, b3World_GetCounters(world).contactCount);
    mStats.awakeMax = Math::Max(mStats.awakeMax, GetAwakeBodies());
    mStats.drawCalls = Math::Max(mStats.drawCalls, o2Render.GetDrawCallsCount());

    mStatsTimer -= frameTime;
    if (mStatsTimer > 0.0f)
        return;

    mStatsTimer = 2.0f;

    if (mStats.frames > 0 && !IsSweeping())
    {
        float frames = (float)mStats.frames;
        o2Debug.LogStr(String("Castle stats: ") + String(mStats.frames) + " frames, frame avg " +
                       Milliseconds(mStats.frameSum/frames) + " max " + Milliseconds(mStats.frameMax) +
                       " | physics avg " + Milliseconds(mStats.physicsSum/frames) + " max " + Milliseconds(mStats.physicsMax) +
                       " | castle update avg " + Milliseconds(mStats.updateSum/frames) + " max " + Milliseconds(mStats.updateMax) +
                       " | castle draw avg " + Milliseconds(mStats.drawSum/frames) + " max " + Milliseconds(mStats.drawMax) +
                       " ms | awake " + String(mStats.awakeMax) + ", moved " + String(mStats.movedMax) + ", contacts " +
                       String(mStats.contactsMax) + ", hits " + String(mStats.hits) + ", breaks " + String(mStats.breaks) +
                       ", splits " + String(mStats.splits) + ", bent " + String(mStats.bent) + ", torn joints " +
                       String(mStats.tornJoints) + ", debris " + String(mStats.debris) + ", burning " +
                       String(mStats.burning) + ", pieces " + String(mPieces.Count()) + ", substeps " +
                       String(o2Config.physics3D.subStepCount) + ", draw calls " + String(mStats.drawCalls) +
                       ", destroyed " + String((int)(GetDestruction()*100.0f)) + "%");
    }

    mStats = Stats();
}

// The stability check: every barrier of it is built alone, woken up whole and left to stand. It goes
// through all the layouts with their usual materials
void Castle::StartSweepCastle()
{
    typedef CastleArchitect::Layout Layout;

    CastleArchitect::StagePlan plan;
    const int kinds = 18;
    int kind = mSweepIndex%kinds;
    int round = mSweepIndex/kinds;

    switch (kind)
    {
        case 11: plan.layout = Layout::Office; plan.width = 12 + (round%3)*2; plan.floors = 3 + round%3; break;
        case 12: plan.layout = Layout::Skyscraper; plan.width = 12 - (round%2)*4; plan.floors = 12 - round%4; break;
        case 13: plan.layout = Layout::Factory; plan.wall = M::Brick; plan.width = 14 + round%5; break;
        case 14: plan.layout = Layout::WaterTower; plan.width = 5 + round%2; break;
        case 15: plan.layout = Layout::Hangar; plan.width = 14 + round%6; break;
        case 16: plan.layout = Layout::Bridge; plan.width = 16 + round%6; break;
        case 17: plan.layout = Layout::Fort; plan.wall = M::Brick; plan.width = 16 + round%6; plan.iron = 0.5f; break;
        case 0: plan.layout = Layout::House; plan.wall = M::Planks; plan.width = 6 + round%5; break;
        case 1: plan.layout = Layout::House; plan.wall = M::Adobe; plan.width = 8 + round%7; break;
        case 2: plan.layout = Layout::Tower; plan.wall = M::Sandstone; plan.width = 5 + round%3; plan.iron = 0.5f; break;
        case 3: plan.layout = Layout::Palisade; plan.width = 12 + round%8; break;
        case 4: plan.layout = Layout::Wall; plan.wall = M::Stone; plan.width = 12 + round%10; plan.iron = 0.4f; break;
        case 5: plan.layout = Layout::Fort; plan.wall = M::Granite; plan.width = 16 + round%6; plan.iron = 0.7f; break;
        default: plan.layout = Layout::Keep; plan.archetype = kind - 6; plan.width = 14 + round%8; plan.iron = 0.3f; break;
    }

    plan.barrels = 2;
    plan.crates = 1;
    plan.dynamite = kind >= 11 ? 1 : 0;
    plan.gas = kind >= 11 ? 1 : 0;
    plan.chests = 2;
    plan.glass = 0.8f;
    plan.budget = kind >= 11 ? 520 : 420;

    Vector<CastleArchitect::StagePlan> plans;
    plans.Add(plan);

    mSweepBuilding = true;
    Build(sweepFirstSeed + mSweepIndex, plans);
    mSweepBuilding = false;

    for (auto& piece : mPieces)
        b3Body_SetAwake(piece.body, true);

    mSweepTime = 0.0f;
}

void Castle::UpdateSweep()
{
    b3WorldId world = o2Physics3D.GetWorldId();

    for (int i = 0; i < sweepStepsPerFrame && mSweepTime < sweepSeconds; i++)
    {
        b3World_Step(world, sweepStep, sweepSubsteps);
        mSweepTime += sweepStep;

        ProcessHits();
        ProcessJoints();
    }

    if (mSweepTime < sweepSeconds)
        return;

    FinishSweepCastle();

    mSweepIndex++;
    if (mSweepIndex < Math::Max(0, sweepFrom) + sweepCastles)
        StartSweepCastle();
    else
    {
        o2Debug.LogStr(String("Sweep done: ") + String(sweepCastles) + " barriers, unstable " + String(mSweepUnstable));
        mSweepIndex = -1;
    }
}

void Castle::FinishSweepCastle()
{
    static const char* kinds[] = { "brick", "wood", "roof", "door", "pole", "glass", "explosive", "metal", "chest" };

    int shifted = 0, fallen = 0, broken = 0, awake = 0, built = 0, bent = 0;
    float worst = 0.0f;
    float shiftLimit = unit*0.25f;

    // The fastest bodies tell what keeps a castle from falling asleep
    int fastest[3] = { -1, -1, -1 };
    float speeds[3] = { 0.0f, 0.0f, 0.0f };

    for (auto& joint : mJoints)
        bent += joint.yielded ? 1 : 0;

    for (int i = 0; i < mPieces.Count(); i++)
    {
        Piece& piece = mPieces[i];
        if (piece.slot >= 0)
            continue;

        built++;
        if (!piece.alive)
        {
            broken++;
            continue;
        }

        float moved = (PhysicsUtils::PointToWorld(b3Body_GetPosition(piece.body)) - piece.home).Length();
        worst = Math::Max(worst, moved);

        if (moved > displacedDistance)
            fallen++;
        else if (moved > shiftLimit)
            shifted++;

        if (b3Body_IsAwake(piece.body))
            awake++;

        b3Vec3 velocity = b3Body_GetLinearVelocity(piece.body);
        b3Vec3 spin = b3Body_GetAngularVelocity(piece.body);
        float speed = std::sqrt(velocity.x*velocity.x + velocity.y*velocity.y + velocity.z*velocity.z) +
            piece.reach/PhysicsUtils::Scale()*std::sqrt(spin.x*spin.x + spin.y*spin.y + spin.z*spin.z);

        for (int k = 0; k < 3; k++)
        {
            if (speed <= speeds[k])
                continue;

            for (int m = 2; m > k; m--)
            {
                speeds[m] = speeds[m - 1];
                fastest[m] = fastest[m - 1];
            }

            speeds[k] = speed;
            fastest[k] = i;
            break;
        }
    }

    bool unstable = fallen + broken > 0 || shifted > built/40;
    if (unstable)
        mSweepUnstable++;

    String moving;
    for (int k = 0; k < 3; k++)
    {
        if (fastest[k] < 0)
            continue;

        const Piece& piece = mPieces[fastest[k]];
        moving += String(" ") + kinds[(int)piece.kind] + "/" + MaterialOf(piece.material).name + "@" +
            String((int)piece.position.z) + ":" + String::Format("%.3f", (double)speeds[k]);
    }

    o2Debug.LogStr(String("Sweep ") + String(mSweepIndex) + ": seed " + String(seed) + " " + GetStageName(0) + ", pieces " +
                   String(built) + ", shifted " + String(shifted) + ", fallen " + String(fallen) + ", broken " +
                   String(broken) + ", worst " + String::Format("%.1f", (double)worst) + ", torn joints " +
                   String(mTornJoints) + " (ties " + String(mTornTies) + "), bent " + String(bent) + ", awake " +
                   String(awake) + ", fastest" + moving + (unstable ? " UNSTABLE" : " ok"));
}

// Moves the vertices at the end of a segment of a metal member to the segment it is joined to: the member
// bends in one curve instead of a row of kinks
void Castle::BuildSkin(int pieceIndex, int neighbourIndex, int joint, const Vec3F& anchor)
{
    Piece& piece = mPieces[pieceIndex];
    const Piece& neighbour = mPieces[neighbourIndex];
    if (piece.half.SqrLength() <= 0.0f || piece.vertexCount <= 0 || !neighbour.alive)
        return;

    b3WorldTransform own = b3Body_GetTransform(piece.body);
    b3WorldTransform other = b3Body_GetTransform(neighbour.body);
    Rotation ownRotation(own.q);
    Rotation otherRotation(other.q);
    Vec3F ownOrigin = PhysicsUtils::PointToWorld(own.p);
    Vec3F otherOrigin = PhysicsUtils::PointToWorld(other.p);

    // Only the segments of one member in a row: their ends meet at the joint
    if (piece.along < 0 || neighbour.along < 0)
        return;

    const Vec3F& half = piece.half;
    int axis = piece.along;
    Vec3F ownAxis = ownRotation*AxisVector(axis);
    Vec3F otherAxis = otherRotation*AxisVector(neighbour.along);
    if (Math::Abs(ownAxis.Dot(otherAxis)) < 0.95f)
        return;

    Vec3F localAnchor = ownRotation.Inverse(anchor - ownOrigin);
    float end = At(localAnchor, axis) >= 0.0f ? At(half, axis) : -At(half, axis);
    float section = Math::Max(At(half, (axis + 1)%3), At(half, (axis + 2)%3));
    float blend = Math::Min(section*1.6f, At(half, axis)*0.9f);
    if (blend <= 0.0f || Math::Abs(At(localAnchor, axis) - end) > section*0.5f + 1.0f)
        return;

    for (int i = 0; i < piece.vertexCount; i++)
    {
        const PieceVertex& vertex = mVertices[(size_t)(piece.sourceVertex + i)];
        float distance = Math::Abs(At(vertex.position, axis) - end);
        if (distance >= blend)
            continue;

        SkinVertex skin;
        skin.owner = pieceIndex;
        skin.vertex = i;
        skin.neighbour = neighbourIndex;
        skin.joint = joint;
        skin.position = otherRotation.Inverse(ownOrigin + ownRotation*vertex.position - otherOrigin);
        skin.normal = otherRotation.Inverse(ownRotation*vertex.normal);
        skin.weight = 0.5f*(1.0f - distance/blend);
        mSkin.push_back(skin);
    }
}

void Castle::ApplySkin(const Piece& piece, Vertex* vertices)
{
    int last = -1;
    Rotation rotation;
    Vec3F origin;

    for (int i = 0; i < piece.skinCount; i++)
    {
        const SkinVertex& skin = mSkin[(size_t)(piece.skinFirst + i)];
        if (skin.joint < 0 || !mJoints[skin.joint].alive || !mPieces[skin.neighbour].alive)
            continue;

        if (skin.neighbour != last)
        {
            b3WorldTransform transform = b3Body_GetTransform(mPieces[skin.neighbour].body);
            rotation = Rotation(transform.q);
            origin = PhysicsUtils::PointToWorld(transform.p);
            last = skin.neighbour;
        }

        Vertex& vertex = vertices[skin.vertex];
        Vec3F target = origin + rotation*skin.position;
        Vec3F normal = rotation*skin.normal;
        float w = skin.weight;

        vertex.x += (target.x - vertex.x)*w;
        vertex.y += (target.y - vertex.y)*w;
        vertex.z += (target.z - vertex.z)*w;

        Vec3F blended = Vec3F(vertex.nx, vertex.ny, vertex.nz)*(1.0f - w) + normal*w;
        float length = blended.Length();
        if (length > 1e-4f)
        {
            vertex.nx = blended.x/length;
            vertex.ny = blended.y/length;
            vertex.nz = blended.z/length;
        }
    }
}

// A metal joint overloaded starts to flow: it gets soft and its rest shape follows the shape it is bent to
void Castle::StartFlow(int index)
{
    Joint& joint = mJoints[index];
    if (!joint.alive || joint.flowing || joint.kind != JointKind::Plastic || !b3Joint_IsValid(joint.id))
        return;

    joint.flowing = true;
    joint.still = 0.0f;
    b3WeldJoint_SetAngularHertz(joint.id, plasticHertz);
    b3WeldJoint_SetAngularDampingRatio(joint.id, plasticDamping);
    b3Joint_SetTorqueThreshold(joint.id, FLT_MAX);
    b3Joint_WakeBodies(joint.id);
    mFlowing.Add(index);
    mStats.bent++;
}

// Flowing joints take the shape they stand in for good; one that stands still sets stiff again, harder than
// before, so the next one along the member yields next. Bent too far, it tears
void Castle::UpdatePlastic(float dt)
{
    if (mFlowing.IsEmpty())
        return;

    float blend = 1.0f - std::exp(-plasticFlow*dt);
    for (int k = mFlowing.Count() - 1; k >= 0; k--)
    {
        int index = mFlowing[k];
        Joint& joint = mJoints[index];
        if (!joint.alive || !joint.flowing || !b3Joint_IsValid(joint.id))
        {
            joint.flowing = false;
            mFlowing.RemoveAt(k);
            continue;
        }

        b3BodyId bodyA = b3Joint_GetBodyA(joint.id);
        b3BodyId bodyB = b3Joint_GetBodyB(joint.id);
        b3Transform frameA = b3Joint_GetLocalFrameA(joint.id);
        b3Transform frameB = b3Joint_GetLocalFrameB(joint.id);

        b3Quat target = b3InvMulQuat(b3Body_GetRotation(bodyB), b3MulQuat(b3Body_GetRotation(bodyA), frameA.q));
        float alignment = target.v.x*frameB.q.v.x + target.v.y*frameB.q.v.y + target.v.z*frameB.q.v.z + target.s*frameB.q.s;
        if (alignment < 0.0f)
            target = b3NegateQuat(target);

        b3Vec3 anchor = b3Body_GetLocalPoint(bodyB, b3Body_GetWorldPoint(bodyA, frameA.p));

        frameB.q = b3NLerp(frameB.q, target, blend);
        frameB.p = b3Vec3{ frameB.p.x + (anchor.x - frameB.p.x)*blend, frameB.p.y + (anchor.y - frameB.p.y)*blend,
                           frameB.p.z + (anchor.z - frameB.p.z)*blend };

        float rest = Math::Abs(joint.rest.v.x*frameB.q.v.x + joint.rest.v.y*frameB.q.v.y + joint.rest.v.z*frameB.q.v.z +
                               joint.rest.s*frameB.q.s);
        joint.bent = 2.0f*std::acos(Math::Min(1.0f, rest));

        // A member bent hard is wrecked: it counts as destroyed though it hangs on
        if (joint.bent > wreckedBend*Math::PI()/180.0f)
        {
            int pieces[2] = { FindPiece(bodyA), FindPiece(bodyB) };
            for (int piece : pieces)
            {
                if (piece >= 0)
                    CountDestroyed(mPieces[piece]);
            }
        }

        if (joint.bent > joint.maxBend)
        {
            TearJoint(index);
            mFlowing.RemoveAt(k);
            continue;
        }

        b3Vec3 spinA = b3Body_GetAngularVelocity(bodyA);
        b3Vec3 spinB = b3Body_GetAngularVelocity(bodyB);
        b3Vec3 relative = b3Vec3{ spinA.x - spinB.x, spinA.y - spinB.y, spinA.z - spinB.z };
        float speed = std::sqrt(relative.x*relative.x + relative.y*relative.y + relative.z*relative.z);
        joint.still = speed < plasticRest ? joint.still + dt : 0.0f;

        if (joint.still >= plasticSettle)
        {
            frameB.q = target;
            frameB.p = anchor;
            b3WeldJoint_SetAngularHertz(joint.id, 0.0f);
            joint.torque *= plasticHarden;
            b3Joint_SetTorqueThreshold(joint.id, joint.torque);
            joint.flowing = false;
            mBentJoints += joint.bent > 0.05f ? 1 : 0;
            mFlowing.RemoveAt(k);
        }

        b3Joint_SetLocalFrameB(joint.id, frameB);
    }
}

// The pane cracks from the point it was hit at: rays out of it and rings around it. The cells away from the
// point fly off as shards that break again where they fall; the small ones next to it go as glitter
bool Castle::ShatterPane(const Piece& piece, const b3WorldTransform& transform, const Vec3F& velocity)
{
    if (mFragmentChunk < 0 || piece.half.SqrLength() <= 0.0f)
        return false;

    const Vec3F& half = piece.half;
    int thin = half.x <= half.y && half.x <= half.z ? 0 : (half.y <= half.z ? 1 : 2);
    int first = (thin + 1)%3;
    int second = (thin + 2)%3;
    Vec2F paneHalf(At(half, first), At(half, second));
    if (paneHalf.x < At(half, thin)*1.5f || paneHalf.y < At(half, thin)*1.5f)
        return false;

    int budget = Math::Min(maxShards, Math::Min((int)mFreeSlots.size() - 4, shardsPerFrame - mShardsThisFrame));
    if (budget < 3)
        return false;

    Rotation rotation(transform.q);
    Vec3F origin = PhysicsUtils::PointToWorld(transform.p);
    Vec3F normal = rotation*AxisVector(thin);

    Vec2F impact(RandomSigned()*paneHalf.x*0.3f, RandomSigned()*paneHalf.y*0.3f);
    Vec3F hit = piece.hit ? piece.hitVelocity : normal*(normal.y > 0.0f ? 260.0f : -260.0f);
    if (piece.hit)
    {
        Vec3F local = rotation.Inverse(piece.hitPoint - origin);
        impact = Vec2F(Math::Clamp(At(local, first), -paneHalf.x*0.92f, paneHalf.x*0.92f),
                       Math::Clamp(At(local, second), -paneHalf.y*0.92f, paneHalf.y*0.92f));
    }

    float area = paneHalf.x*paneHalf.y*4.0f;
    int rays = Math::Clamp(5 + (int)(area/6000.0f), 5, 9);
    int rings = area > 9000.0f ? 2 : 1;
    UInt seed = (UInt)(piece.position.x*13.0f + piece.position.y*7.0f + piece.position.z*3.0f + mTime*1000.0f);
    Vector<CastleFracture::Cell> cells = CastleFracture::Radial(CastleFracture::Rectangle(paneHalf), impact, rays, rings, seed);

    Vector<int> order;
    Vector<float> areas;
    for (int i = 0; i < cells.Count(); i++)
    {
        order.Add(i);
        areas.Add(CastleFracture::Area(cells[i].points));
    }

    std::sort(order.begin(), order.end(), [&](int a, int b) { return areas[a] > areas[b]; });

    Outline base;
    base.u = AxisVector(first);
    base.v = AxisVector(second);
    base.halfThickness = At(half, thin);
    base.paneHalf = paneHalf;

    float hitSpeed = hit.Length();
    Vec3F direction = hitSpeed > 1.0f ? hit/hitSpeed : normal;
    float reach = paneHalf.Length()*2.0f;

    int made = 0;
    for (int k = 0; k < order.Count() && made < budget; k++)
    {
        const CastleFracture::Cell& cell = cells[order[k]];
        Vec2F center = CastleFracture::Centroid(cell.points);

        Outline outline = base;
        outline.offset = center;
        for (auto& point : cell.points)
            outline.polygon.Add(point - center);

        Vec2F away = center - impact;
        float near = 1.0f - Math::Clamp01(away.Length()/reach);
        Vec3F radial = rotation*(base.u*away.x + base.v*away.y);
        radial = radial.SqrLength() > 1e-4f ? radial.Normalized() : RandomVector().Normalized();

        Vec3F shardVelocity = velocity + direction*(hitSpeed*shardPush*near*near) + radial*(50.0f + 150.0f*near) +
            RandomVector()*30.0f + Vec3F(0.0f, 0.0f, 40.0f);
        Vec3F spin = RandomVector()*(1.5f + 9.0f*near);
        Vec3F position = origin + rotation*(base.u*center.x + base.v*center.y);

        if (SpawnShard(piece, outline, position, transform.q, shardVelocity, spin) >= 0)
            made++;
    }

    mShardsThisFrame += made;
    return made > 0;
}

// A big shard that hits hard breaks again in a few, from the point it hit at; a small one goes as glitter
bool Castle::ShatterShard(const Piece& piece, const b3WorldTransform& transform, const Vec3F& velocity)
{
    if (piece.generation >= 2 || piece.outline < 0 || piece.outline >= mOutlines.Count())
        return false;

    Outline outline = mOutlines[piece.outline];
    if (CastleFracture::Area(outline.polygon) < 900.0f)
        return false;

    int budget = Math::Min(4, Math::Min((int)mFreeSlots.size() - 4, shardsPerFrame - mShardsThisFrame));
    if (budget < 2)
        return false;

    Rotation rotation(transform.q);
    Vec3F origin = PhysicsUtils::PointToWorld(transform.p);
    Vec2F impact;
    if (piece.hit)
    {
        Vec3F local = rotation.Inverse(piece.hitPoint - origin);
        impact = Vec2F(local.Dot(outline.u), local.Dot(outline.v))*0.6f;
    }

    UInt seed = (UInt)(piece.position.x*17.0f + piece.position.y*5.0f + mTime*1000.0f);
    Vector<CastleFracture::Cell> cells = CastleFracture::Radial(outline.polygon, impact, 4, 0, seed, 0.14f, 2.1f, 0.03f);

    int made = 0;
    for (int k = 0; k < cells.Count() && made < budget; k++)
    {
        Vec2F center = CastleFracture::Centroid(cells[k].points);
        Outline part = outline;
        part.offset = outline.offset + center;
        part.polygon.Clear();
        for (auto& point : cells[k].points)
            part.polygon.Add(point - center);

        Vec3F radial = rotation*(outline.u*center.x + outline.v*center.y);
        radial = radial.SqrLength() > 1e-4f ? radial.Normalized() : RandomVector().Normalized();
        Vec3F position = origin + rotation*(outline.u*center.x + outline.v*center.y);
        Vec3F partVelocity = velocity*0.4f + radial*70.0f + Vec3F(0.0f, 0.0f, 90.0f) + RandomVector()*25.0f;

        if (SpawnShard(piece, part, position, transform.q, partVelocity, RandomVector()*6.0f) >= 0)
            made++;
    }

    mShardsThisFrame += made;
    return made > 0;
}

int Castle::SpawnShard(const Piece& parent, const Outline& outline, const Vec3F& position, const b3Quat& rotation,
                       const Vec3F& velocity, const Vec3F& spin)
{
    int corners = outline.polygon.Count();
    if (mFreeSlots.empty() || mFragmentChunk < 0 || corners < 3 || corners > 10)
        return -1;

    const CastleMaterialInfo& material = MaterialOf(parent.material);
    float toPhysics = 1.0f/PhysicsUtils::Scale();
    Vec3F normal = outline.u.Cross(outline.v);
    float thickness = Math::Max(outline.halfThickness, 1.0f);

    std::vector<b3Vec3> points;
    float reach = 0.0f;
    for (auto& point : outline.polygon)
    {
        reach = Math::Max(reach, point.Length());
        for (int side = -1; side <= 1; side += 2)
        {
            Vec3F local = outline.u*point.x + outline.v*point.y + normal*(thickness*(float)side);
            points.push_back(b3Vec3{ local.x*toPhysics, local.y*toPhysics, local.z*toPhysics });
        }
    }

    b3HullData* hull = b3CreateHull(points.data(), (int)points.size(), (int)points.size());
    if (!hull)
        return -1;

    Piece piece;
    piece.body = TakeShardBody(position, rotation, velocity, spin);
    b3ShapeDef shapeDef = MakeShapeDef(material.density, material.friction, material.restitution, PhysicsLayers::Piece,
                                       PhysicsLayers::All, true);
    b3CreateHullShape(piece.body, &shapeDef, hull);
    b3DestroyHull(hull);

    piece.material = parent.material;
    piece.kind = Kind::Glass;
    piece.stage = parent.stage;
    piece.home = position;
    piece.position = position;
    piece.reach = reach;
    piece.weight = 0.0f;
    piece.counted = true;
    piece.color = parent.color;
    piece.tile = parent.tile;
    piece.awake = true;
    piece.generation = parent.generation + 1;
    piece.expire = mTime + shardLifetime*Math::Random(0.7f, 1.3f);
    piece.strength = material.strength*Math::Clamp(0.5f + reach/unit, 0.5f, 2.0f);

    mOutlines.Add(outline);
    piece.outline = mOutlines.Count() - 1;

    std::vector<UInt> indexes;
    piece.sourceVertex = (int)mVertices.size();
    CastleGeometry::AddShard(mVertices, indexes, outline.polygon, outline.offset, outline.u, outline.v, thickness,
                             outline.paneHalf, piece.color, LookOfPiece(piece.material, piece.tile));
    piece.vertexCount = (int)mVertices.size() - piece.sourceVertex;

    int index = PlaceFragment(piece, indexes);
    mShards.Add(index);
    return index;
}

// Takes a piece out without a trace: a shard that has lain long enough
void Castle::RemoveQuietly(int index)
{
    Piece& piece = mPieces[index];
    if (!piece.alive)
        return;

    RetireBody(piece);
    piece.alive = false;
    piece.awake = false;
    piece.burning = false;
    HidePiece(piece);

    if (piece.slot >= 0)
    {
        mFreeSlots.push_back(piece.slot);
        piece.slot = -1;
    }
}

// A shard's body is not destroyed: it waits switched off for the next shard, which gives it its own shape
void Castle::RetireBody(Piece& piece)
{
    mBodyToPiece[piece.body.index1] = 0;
    if (piece.outline >= 0 && b3Body_IsValid(piece.body))
    {
        b3Body_Disable(piece.body);
        mShardBodies.push_back(piece.body);
        return;
    }

    b3DestroyBody(piece.body);
}

b3BodyId Castle::TakeShardBody(const Vec3F& position, const b3Quat& rotation, const Vec3F& velocity, const Vec3F& spin)
{
    while (!mShardBodies.empty())
    {
        b3BodyId body = mShardBodies.back();
        mShardBodies.pop_back();
        if (!b3Body_IsValid(body))
            continue;

        b3ShapeId shapes[4];
        int count = b3Body_GetShapes(body, shapes, 4);
        for (int i = 0; i < count; i++)
            b3DestroyShape(shapes[i], false);

        b3Body_SetTransform(body, PhysicsUtils::ToPhysics(position), rotation);
        b3Body_Enable(body);
        b3Body_SetLinearVelocity(body, PhysicsUtils::VectorToPhysics(velocity));
        b3Body_SetAngularVelocity(body, b3Vec3{ spin.x, spin.y, spin.z });
        b3Body_SetAwake(body, true);
        return body;
    }

    b3BodyDef bodyDef = b3DefaultBodyDef();
    bodyDef.type = b3_dynamicBody;
    bodyDef.position = PhysicsUtils::ToPhysics(position);
    bodyDef.rotation = rotation;
    bodyDef.linearVelocity = PhysicsUtils::VectorToPhysics(velocity);
    bodyDef.angularVelocity = b3Vec3{ spin.x, spin.y, spin.z };
    bodyDef.angularDamping = 0.1f;
    bodyDef.sleepThreshold = sleepSpeed;
    return b3CreateBody(o2Physics3D.GetWorldId(), &bodyDef);
}

void Castle::UpdateShards()
{
    for (int k = mShards.Count() - 1; k >= 0; k--)
    {
        int index = mShards[k];
        Piece& piece = mPieces[index];
        if (!piece.alive)
        {
            mShards.RemoveAt(k);
            continue;
        }

        if (mTime < piece.expire)
            continue;

        RemoveQuietly(index);
        mShards.RemoveAt(k);
    }
}

void Castle::StartVent(int index)
{
    Piece& piece = mPieces[index];
    if (!piece.alive || piece.vent >= 0.0f || IsInert(piece))
        return;

    const CastleMaterialInfo& material = MaterialOf(piece.material);
    piece.vent = fuseTime*material.fuseScale*Math::Random(0.8f, 1.2f)*Math::Max(1.0f, piece.thrust);
    mVenting.Add(index);

    // Knocked off its feet by the first jet, a rocket's engine aside
    b3Body_SetAwake(piece.body, true);
    if (piece.lift <= 0.0f)
        b3Body_ApplyAngularImpulse(piece.body, PhysicsUtils::VectorToPhysics(RandomVector()*0.002f*b3Body_GetMass(piece.body)), true);
}

// A venting cylinder is pushed along its axis by the jet and spins; it bursts when the gas runs out
// A boulder that went through what stands at the foot of its slope brakes: it stops before the battery
void Castle::UpdateBoulders()
{
    float front = GetSiteFront();
    for (int i = 0; i < mPieces.Count() && i < mBlueprint.pieces.Count(); i++)
    {
        Piece& piece = mPieces[i];
        if (!piece.alive || mBlueprint.pieces[i].shape != Shape::Ball || B3_IS_NULL(piece.body) || !b3Body_IsValid(piece.body))
            continue;

        Vec3F center = PhysicsUtils::PointToWorld(b3Body_GetPosition(piece.body));
        if (center.y > front)
            continue;

        b3Body_SetLinearDamping(piece.body, boulderBrake);
        b3Body_SetAngularDamping(piece.body, boulderBrake);
    }
}

void Castle::UpdateVents(float dt)
{
    for (int k = mVenting.Count() - 1; k >= 0; k--)
    {
        int index = mVenting[k];
        Piece& piece = mPieces[index];
        if (!piece.alive)
        {
            mVenting.RemoveAt(k);
            continue;
        }

        float before = piece.vent;
        piece.vent -= dt;
        if (piece.vent <= 0.0f)
        {
            mVenting.RemoveAt(k);
            BreakPiece(index);
            continue;
        }

        const CastleMaterialInfo& material = MaterialOf(piece.material);
        b3WorldTransform transform = b3Body_GetTransform(piece.body);
        Rotation rotation(transform.q);
        Vec3F axis = rotation*Vec3F(0.0f, 0.0f, 1.0f);
        float mass = b3Body_GetMass(piece.body);

        if (piece.lift > 0.0f)
        {
            piece.climb += piece.lift*dt;
            b3Body_SetLinearVelocity(piece.body, PhysicsUtils::VectorToPhysics(Vec3F(0.0f, 0.0f, piece.climb)));
            b3Body_SetAngularVelocity(piece.body, b3Vec3{ 0.0f, 0.0f, 0.0f });
        }
        else
        {
            b3Body_ApplyForceToCenter(piece.body, PhysicsUtils::VectorToPhysics(axis*(material.thrust*mass*piece.thrust)), true);
            b3Body_ApplyTorque(piece.body, b3Vec3{ std::sin(mTime*7.0f)*mass*0.05f, std::cos(mTime*5.0f)*mass*0.05f, mass*0.02f }, true);
        }

        // Puffs out of the valve
        if ((int)(before/0.12f) != (int)(piece.vent/0.12f) && mEffectsThisFrame < breakEffectsPerFrame)
        {
            mEffectsThisFrame++;
            EffectPool::Play(ventEffect, piece.position - axis*(piece.reach*0.8f));
        }
    }
}

void Castle::OpenChest(const Piece& piece)
{
    Loot loot;
    loot.coins = piece.loot;
    loot.position = piece.position;
    mLoot.Add(loot);

    mLootLeft = Math::Max(0, mLootLeft - piece.loot);
    mChestsLeft = Math::Max(0, mChestsLeft - 1);
    if (piece.stage >= 0 && piece.stage < mStageChestsLeft.Count())
        mStageChestsLeft[piece.stage] = Math::Max(0, mStageChestsLeft[piece.stage] - 1);

    EffectPool::Play(lootEffect, piece.position);
    SceneLighting::AddFlash(piece.position + Vec3F(0.0f, 0.0f, 40.0f), 380.0f, Color4(255, 214, 90, 255), 1.5f, 0.45f);
    SpawnCoins(piece.position, Math::Clamp(3 + piece.loot/6, 4, coinsShown));
}

// Gold coins fly up out of a burst chest and rain down around it; they take the chips of the pool, the oldest
// ones when the pool is full
void Castle::SpawnCoins(const Vec3F& position, int count)
{
    // The gold of the straps of the chest tile
    CastleGeometry::Look look = LookOfPiece(M::Chest, MaterialOf(M::Chest).tile);
    RectF chest = look.tile;
    look.tile = SubTile(chest, 0.17f, 0.27f);
    look.tile.bottom = Math::Lerp(chest.bottom, chest.top, 0.3f);
    look.tile.top = Math::Lerp(chest.bottom, chest.top, 0.45f);
    look.rim = 1.5f;
    look.rimShade = 0.72f;
    look.rimLean = 0.6f;

    for (int i = 0; i < count; i++)
    {
        int index = TakeDebris();
        if (index < 0)
        {
            float oldest = 1e9f;
            for (int k = 0; k < mDebris.Count(); k++)
            {
                if (mDebris[k].active && mDebris[k].timeLeft < oldest)
                {
                    oldest = mDebris[k].timeLeft;
                    index = k;
                }
            }

            if (index < 0)
                break;
        }

        Debris& debris = mDebris[index];
        if (!debris.active)
            mActiveDebris++;

        debris.active = true;
        debris.timeLeft = Math::Random(1.6f, 2.4f);

        Vec3F half(12.0f, 12.0f, 3.0f);
        Color4 color = CastleGeometry::Shade(coinColor, Math::Random(0.9f, 1.12f));
        std::vector<UInt> indexes;
        debris.vertices.clear();
        CastleGeometry::AddBox(debris.vertices, indexes, half*-1.0f, half, color, look);

        float angle = Math::Random(0.0f, Math::PI()*2.0f);
        Vec3F launch = Vec3F(std::cos(angle), std::sin(angle), 0.0f)*Math::Random(110.0f, 260.0f) +
            Vec3F(0.0f, 0.0f, Math::Random(420.0f, 640.0f));

        b3Body_Enable(debris.body);
        b3Body_SetTransform(debris.body, PhysicsUtils::ToPhysics(position + RandomVector()*12.0f + Vec3F(0.0f, 0.0f, 20.0f)),
                            b3Quat{ b3Vec3{ 0.0f, 0.0f, 0.0f }, 1.0f });
        b3Body_SetLinearVelocity(debris.body, PhysicsUtils::VectorToPhysics(launch));
        b3Body_SetAngularVelocity(debris.body, b3Vec3{ RandomSigned()*14.0f, RandomSigned()*14.0f, RandomSigned()*6.0f });
    }
}

String Castle::TakeLootEvents()
{
    Vector<int> coins;
    Vector<Vec3F> positions;
    Vector<Vec3F> views;
    for (auto& loot : mLoot)
    {
        coins.Add(loot.coins);
        positions.Add(loot.position);
        views.Add(ViewPoint(loot.position));
    }

    mLoot.Clear();
    return LootJson(coins, positions, views);
}

String Castle::LootJson(const Vector<int>& coins, const Vector<Vec3F>& positions, const Vector<Vec3F>& views)
{
    String json = "[";
    for (int i = 0; i < coins.Count() && i < positions.Count(); i++)
    {
        if (i > 0)
            json += ",";

        Vec3F view = i < views.Count() ? views[i] : Vec3F();
        json += String::Format("{\"coins\":%d,\"x\":%.1f,\"y\":%.1f,\"z\":%.1f,\"vx\":%.3f,\"vy\":%.3f}", coins[i],
                               (double)positions[i].x, (double)positions[i].y, (double)positions[i].z, (double)view.x, (double)view.y);
    }

    return json + "]";
}

String Castle::GetChests() const
{
    Vector<int> coins;
    Vector<Vec3F> positions;
    Vector<Vec3F> views;
    for (auto& piece : mPieces)
    {
        if (!piece.alive || piece.loot <= 0)
            continue;

        coins.Add(piece.loot);
        positions.Add(piece.position);
        views.Add(ViewPoint(piece.position));
    }

    return LootJson(coins, positions, views);
}

String Castle::PickTarget(int stage) const
{
    float total = 0.0f;
    for (auto& piece : mPieces)
    {
        if (piece.alive && !piece.counted && !piece.fixed && piece.stage == stage)
            total += piece.weight;
    }

    if (total <= 0.0f)
        return "{}";

    float roll = Math::Random(0.0f, total);
    for (auto& piece : mPieces)
    {
        if (!piece.alive || piece.counted || piece.fixed || piece.stage != stage)
            continue;

        roll -= piece.weight;
        if (roll > 0.0f)
            continue;

        Vec3F view = ViewPoint(piece.position);
        return String::Format("{\"x\":%.1f,\"y\":%.1f,\"z\":%.1f,\"vx\":%.3f,\"vy\":%.3f}", (double)piece.position.x,
                              (double)piece.position.y, (double)piece.position.z, (double)view.x, (double)view.y);
    }

    return "{}";
}

// Where a good player aims: a powder keg of the stage now and then, else the foot of its least damaged structure on
// the side that faces the battery, the heavier pieces likelier
String Castle::PickSpot(int stage, const String& what, int index) const
{
    Vector<int> found;
    for (int i = 0; i < mPieces.Count(); i++)
    {
        const Piece& piece = mPieces[i];
        if (!piece.alive || piece.counted || piece.decor || piece.rubble || piece.collapse >= 0.0f || piece.stage != stage)
            continue;

        const CastleMaterialInfo& material = MaterialOf(piece.material);
        bool bomb = material.explosionRadius > 0.0f;
        bool ball = i < mBlueprint.pieces.Count() && mBlueprint.pieces[i].shape == Shape::Ball;
        bool take = false;
        if (what == "bomb")
            take = bomb && !piece.fixed;
        else if (what == "crate")
            take = piece.material == M::Powder;
        else if (what == "chest" || what == "rich")
            take = piece.loot > 0;
        else if (what == "button")
            take = piece.trigger >= 0;
        else if (what == "ball")
            take = ball && (piece.home - piece.position).Length() < 120.0f;
        else if (what == "wood")
            take = material.flammable && !bomb && piece.loot <= 0 && !piece.fixed;
        else if (what == "timber")
            take = piece.material == M::Timber && !piece.fixed;
        else
            take = !piece.fixed && piece.weight > 0.0f && !bomb && piece.loot <= 0;

        if (take)
            found.Add(i);
    }

    if (found.IsEmpty())
        return "{}";

    std::stable_sort(found.begin(), found.end(), [&](int a, int b)
    {
        const Piece& pa = mPieces[a];
        const Piece& pb = mPieces[b];
        if (what == "rich" && pa.loot != pb.loot)
            return pa.loot > pb.loot;
        if (what == "front")
            return pa.position.y < pb.position.y;
        if (what == "low")
            return pa.position.z < pb.position.z;
        return pa.position.x < pb.position.x;
    });

    int pick = ((index%found.Count()) + found.Count())%found.Count();
    Vec3F position = mPieces[found[pick]].position;
    Vec3F view = ViewPoint(position);
    return String::Format("{\"x\":%.1f,\"y\":%.1f,\"z\":%.1f,\"vx\":%.3f,\"vy\":%.3f,\"count\":%d}", (double)position.x,
                          (double)position.y, (double)position.z, (double)view.x, (double)view.y, found.Count());
}

String Castle::PickWeakSpot(int stage) const
{
    auto point = [&](const Vec3F& position)
    {
        Vec3F view = ViewPoint(position);
        return String::Format("{\"x\":%.1f,\"y\":%.1f,\"z\":%.1f,\"vx\":%.3f,\"vy\":%.3f}", (double)position.x,
                              (double)position.y, (double)position.z, (double)view.x, (double)view.y);
    };

    auto usable = [&](const Piece& piece)
    {
        return piece.alive && !piece.counted && !piece.fixed && !piece.decor && !piece.rubble && piece.collapse < 0.0f &&
            piece.stage == stage;
    };

    Vector<int> kegs;
    for (int i = 0; i < mPieces.Count(); i++)
    {
        if (usable(mPieces[i]) && MaterialOf(mPieces[i].material).explosionRadius > 0.0f)
            kegs.Add(i);
    }

    if (!kegs.IsEmpty() && Math::Random(0.0f, 1.0f) < 0.5f)
        return point(mPieces[kegs[Math::Min((int)Math::Random(0.0f, (float)kegs.Count()), kegs.Count() - 1)]].position);

    int weakest = -1;
    float least = 2.0f;
    for (int i = 0; i < mParts.Count(); i++)
    {
        const Stage& part = mParts[i];
        if (part.stage != stage || part.total <= 0.0f)
            continue;

        float share = part.destroyed/part.total;
        if (share < least)
        {
            least = share;
            weakest = i;
        }
    }

    if (weakest < 0)
        return PickTarget(stage);

    const Stage& part = mParts[weakest];
    float middle = (part.zoneMin.y + part.zoneMax.y)*0.5f;
    float height = Math::Max(part.max.z - part.min.z, 1.0f);
    float total = 0.0f;
    Vector<float> chances;
    for (int i = 0; i < mPieces.Count(); i++)
    {
        const Piece& piece = mPieces[i];
        float chance = 0.0f;
        if (usable(piece) && piece.part == weakest)
        {
            float t = (piece.position.z - part.min.z)/height;
            chance = piece.weight*(piece.position.y < middle ? 2.0f : 0.4f)*(t > 0.1f && t < 0.45f ? 3.0f : 0.5f);
        }

        chances.Add(chance);
        total += chance;
    }

    if (total <= 0.0f)
        return PickTarget(stage);

    float roll = Math::Random(0.0f, total);
    for (int i = 0; i < mPieces.Count(); i++)
    {
        roll -= chances[i];
        if (roll <= 0.0f && chances[i] > 0.0f)
            return point(mPieces[i].position);
    }

    return PickTarget(stage);
}

int Castle::GetLootLeft() const
{
    return mLootLeft;
}

int Castle::GetChestsLeft() const
{
    return mChestsLeft;
}

int Castle::GetStageChests(int stage) const
{
    return stage >= 0 && stage < mStageChests.Count() ? mStageChests[stage] : 0;
}

int Castle::GetStageChestsLeft(int stage) const
{
    return stage >= 0 && stage < mStageChestsLeft.Count() ? mStageChestsLeft[stage] : 0;
}

// A button hit sets off its piece once: a cylinder starts to vent, a bomb lights its fuse, anything else breaks
void Castle::FireTrigger(int index)
{
    Piece& button = mPieces[index];
    int target = button.trigger;
    button.trigger = -1;
    if (target < 0 || target >= mPieces.Count() || !mPieces[target].alive)
        return;

    // A console's button lights up; the wall of a hut that sets off its own crate stays as it is
    if (button.fixed)
        PaintPiece(button, Math::Min(button.shade, 0.6f));
    if (button.fixed && !Integration::IsHeadless())
    {
        SceneLighting::AddFlash(button.position + Vec3F(0.0f, 0.0f, 30.0f), 260.0f, Color4(255, 80, 60, 255), 1.2f, 0.35f);
        SoundBank::PlayAt("metal", button.position, 1.0f, 1.4f);
    }

    Piece& piece = mPieces[target];
    if (MaterialOf(piece.material).thrust > 0.0f)
        StartVent(target);
    else if (!LightFuse(target))
    {
        // A field of a board that opens its chest breaks out with it: the hit that set it off finishes it
        if (piece.loot > 0)
            button.strength = 0.0f;

        BreakPiece(target);
    }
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

void Castle::StartSweep(int first, int count)
{
    sweepFrom = Math::Max(0, first);
    sweepCastles = Math::Max(1, count);
    mSweepIndex = sweepFrom;
    mSweepUnstable = 0;
    StartSweepCastle();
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

ENUM_META(CastleDecor::Place, CastleDecor__Place)
{
    ENUM_ENTRY(Bush);
    ENUM_ENTRY(Cliff);
    ENUM_ENTRY(Dressing);
    ENUM_ENTRY(Forest);
    ENUM_ENTRY(Plant);
    ENUM_ENTRY(Rock);
}
END_ENUM_META;

ENUM_META(CastleMaterialInfo::Fracture, CastleMaterialInfo__Fracture)
{
    ENUM_ENTRY(Crumble);
    ENUM_ENTRY(Explode);
    ENUM_ENTRY(Shatter);
    ENUM_ENTRY(Split);
}
END_ENUM_META;

DECLARE_CLASS(CastleTheme, CastleTheme);

DECLARE_CLASS(CastleDecor, CastleDecor);

DECLARE_CLASS(CastleMaterialInfo, CastleMaterialInfo);

DECLARE_CLASS(Castle, Castle);
// --- END META ---
