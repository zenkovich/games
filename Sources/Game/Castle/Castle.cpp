#include "o2/stdafx.h"
#include "Castle.h"

#include "Castle/CastleArchitect.h"
#include "Effects/EffectPool.h"
#include "Physics/PhysicsUtils.h"
#include "Render/SceneLighting.h"
#include "o2/Render/Render.h"
#include "o2/Scene/Scene.h"
#include "o2/Utils/Debug/Debug.h"

#include <cmath>

namespace
{
    typedef CastlePieceDef::Kind Kind;
    typedef CastlePieceDef::Shape Shape;

    const int kTiles = 4;            // Tiles of the texture strip: stone, wood, roof, cloth
    const int kChunkVertices = 8000; // Vertices of the pieces drawn by one mesh, about
    const int kBoxVertices = 48;
    const int kBoxTriangles = 60;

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
    };

    void WriteVertices(Vertex* out, const PieceVertex* in, int count, const b3WorldTransform& transform)
    {
        Rotation r(transform.q);
        Vec3F origin = PhysicsUtils::PointToWorld(transform.p);

        for (int i = 0; i < count; i++)
        {
            const Vec3F& p = in[i].position;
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

    void CollapseVertices(Vertex* out, int count)
    {
        for (int i = 0; i < count; i++)
        {
            out[i].x = 0.0f;
            out[i].y = 0.0f;
            out[i].z = -100000.0f;
        }
    }

    UInt Darken(UInt abgr, float brightness)
    {
        UInt r = (UInt)((float)(abgr & 0xFF)*brightness);
        UInt g = (UInt)((float)((abgr >> 8) & 0xFF)*brightness);
        UInt b = (UInt)((float)((abgr >> 16) & 0xFF)*brightness);
        return (abgr & 0xFF000000) | (Math::Min(b, 255u) << 16) | (Math::Min(g, 255u) << 8) | Math::Min(r, 255u);
    }

    b3ShapeDef MakeShapeDef(float density, float friction, uint64_t category, uint64_t mask, bool hitEvents)
    {
        b3ShapeDef def = b3DefaultShapeDef();
        def.density = density;
        def.baseMaterial.friction = friction;
        def.filter.categoryBits = category;
        def.filter.maskBits = mask;
        def.enableHitEvents = hitEvents;
        return def;
    }
}

bool CastleTheme::operator==(const CastleTheme& other) const
{
    return stoneLight == other.stoneLight && stoneDark == other.stoneDark && roof == other.roof && flag == other.flag;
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
}

void Castle::OnStart()
{
    // A component cloned from a running one holds the bodies of the original: it starts with nothing
    if (mSelf != this)
        Forget();

    mProjectSubsteps = o2Config.physics3D.subStepCount;

    if (sweepCastles > 0)
    {
        mSweepIndex = 0;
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
    mDebris.Clear();
    mFlags.Clear();
    mVertices.clear();
    mBodyToPiece.clear();
    mDebrisMesh = nullptr;
    mClothMesh = nullptr;
    mHasAnchor = false;
    mActiveDebris = 0;
    mSweepIndex = -1;
    mBlueprint = CastleBlueprint();
}

void Castle::OnRemoveFromScene()
{
    if (mSelf == this)
    {
        Clear();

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
    if (mSelf != this)
        return;

    float frameTime = mFrameTimer.GetDeltaTime();
    Timer timer;
    timer.Reset();

    // The same length of a sub-step at any frame rate: stacks stand the same at 30 and at 120 frames
    if (substepRate > 0.0f && dt > 0.0f)
        o2Config.physics3D.subStepCount = Math::Clamp(Math::RoundToInt(dt*substepRate), 2, 8);

    mTime += dt;
    mDebrisThisFrame = 0;
    mEffectsThisFrame = 0;

    if (IsSweeping())
        UpdateSweep();

    ProcessHits();
    ProcessJoints();
    SyncPieces();
    UpdateDebris(dt);
    UpdateFlags(dt);

    if (logStats)
        UpdateStats(frameTime, timer.GetTime());

    mDrawTime = 0.0f;
}

void Castle::OnDraw()
{
    if (mSelf != this)
        return;

    Timer timer;
    timer.Reset();

    for (auto& chunk : mChunks)
    {
        if (chunk.mesh)
            chunk.mesh->Draw();
    }

    if (mActiveDebris > 0 && mDebrisMesh)
        mDebrisMesh->Draw();

    // The cloth waves all the time; its shadow would keep the shadow map redrawn
    if (!mFlags.IsEmpty() && mClothMesh && !SceneLighting::IsDrawingShadows())
        mClothMesh->Draw();

    mDrawTime += timer.GetTime();
}

// Events of every physics step: a frame may hold several of them
void Castle::OnFixedUpdate(float dt)
{
    if (mSelf != this || IsSweeping())
        return;

    ProcessHits();
    ProcessJoints();
}

SceneDrawableCategory Castle::GetSceneDrawableCategory() const
{
    return SceneDrawableCategory::Scene3D;
}

bool Castle::Get3DDrawableBounds(AABB& bounds)
{
    if (mSelf != this || mPieces.IsEmpty())
        return false;

    Vec3F margin(drawMargin, drawMargin, 0.0f);
    bounds = AABB(mOrigin + mBlueprint.boundsMin - margin, mOrigin + mBlueprint.boundsMax + margin + Vec3F(0.0f, 0.0f, drawMargin));
    return true;
}

void Castle::Generate(int newSeed, int newLevel)
{
    if (IsSweeping() && !mSweepBuilding)
        return;

    if (mSelf != this)
        Forget();

    Timer timer;
    timer.Reset();
    Clear();
    float cleared = timer.GetTime();

    seed = newSeed;
    level = Math::Max(1, newLevel);

    CastleArchitect::Settings settings;
    settings.unit = unit;
    settings.brickBudget = Math::Min(brickBudget + budgetPerLevel*(level - 1), maxBrickBudget);
    settings.baseWidth = baseWidth;
    settings.maxWidth = maxWidth;
    settings.archetype = forcedArchetype;
    settings.themes = Math::Max(1, themes.Count());
    settings.tieSpacing = tieSpacing;
    settings.relief = reliefScale;

    CastleArchitect architect;
    mBlueprint = architect.Build(seed, level, settings);
    mOrigin = GetActor()->transform->GetWorldPosition();

    BuildPieces();
    BuildJoints();
    BuildFlags();

    mTotalWeight = 0.0f;
    for (auto& piece : mPieces)
        mTotalWeight += piece.weight;

    mDestroyedWeight = 0.0f;
    mTornJoints = 0;
    mTornTies = 0;

    // The shadows are kept sharp around the castle and where its pieces fall
    Vec3F around(shadowMargin, shadowMargin, 0.0f);
    SceneLighting::SetFocusPart(SceneLighting::castlePart, mOrigin + mBlueprint.boundsMin - around,
                                mOrigin + mBlueprint.boundsMax + around + Vec3F(0.0f, 0.0f, shadowMargin*0.5f));

    if (settleSteps > 0)
        Settle();

    if (startAsleep)
    {
        for (auto& piece : mPieces)
            b3Body_SetAwake(piece.body, false);
    }

    o2Debug.LogStr(String("Castle: seed ") + String(seed) + " level " + String(level) + " " + mBlueprint.archetype +
                   ", pieces " + String(mPieces.Count()) + ", bricks " + String(mBlueprint.bricks) +
                   ", joints " + String(mBlueprint.joints.Count()) + " of them ties " + String(mBlueprint.ties) +
                   ", flags " + String(mFlags.Count()) + ", vertices " + String((int)mVertices.size()) +
                   ", meshes " + String(mChunks.Count()) + ", cleared in " + Milliseconds(cleared) + " built in " +
                   Milliseconds(timer.GetTime() - cleared) + " ms");
}

// Lets the fresh castle sit down on its contacts before it is shown, so the first hit shakes
// what it hits and not the whole of it; the places the pieces come to are their homes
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
        WritePiece(piece, b3Body_GetTransform(piece.body));
    }
}

void Castle::Clear()
{
    if (mSelf != this)
        return;

    for (auto& piece : mPieces)
    {
        if (piece.alive && b3Body_IsValid(piece.body))
            b3DestroyBody(piece.body);
    }

    for (auto& debris : mDebris)
    {
        if (debris.active && b3Body_IsValid(debris.body))
            b3Body_Disable(debris.body);

        debris.active = false;
    }

    mPieces.Clear();
    mJoints.Clear();
    mChunks.Clear();
    mFlags.Clear();
    mVertices.clear();
    mBodyToPiece.assign(mBodyToPiece.size(), 0);
    mBlueprint = CastleBlueprint();
    mActiveDebris = 0;
    mTotalWeight = 0.0f;
    mDestroyedWeight = 0.0f;
}

float Castle::GetDestruction() const
{
    return mTotalWeight > 0.0f ? Math::Clamp01(mDestroyedWeight/mTotalWeight) : 0.0f;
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

Color4 Castle::PieceColor(const CastlePieceDef& def) const
{
    CastleTheme theme;
    if (!themes.IsEmpty())
        theme = themes[mBlueprint.theme%themes.Count()];

    switch (def.kind)
    {
        case Kind::Brick:
        {
            Color4 color = MixColors(theme.stoneLight, theme.stoneDark, (float)Math::Min(def.tint, 3)/3.0f);
            if (def.tint == 4)
                color = CastleGeometry::Shade(theme.stoneLight, 1.07f);
            else if (def.tint == 5)
                color = CastleGeometry::Shade(theme.stoneDark, 0.86f);

            return CastleGeometry::Shade(color, 1.0f + shadeJitter*RandomSigned());
        }
        case Kind::Wood: return def.tint == 1 ? planksColor : (def.tint == 2 ? lintelColor : timberColor);
        case Kind::Roof: return CastleGeometry::Shade(theme.roof, def.tint == 1 ? 0.88f : 1.0f);
        case Kind::Door: return doorColor;
        default: return poleColor;
    }
}

float Castle::PieceStrength(const CastlePieceDef& def) const
{
    switch (def.kind)
    {
        case Kind::Brick: return brickStrength*def.strength;
        case Kind::Roof: return roofStrength*def.strength;
        default: return woodStrength*def.strength;
    }
}

float Castle::PieceDensity(const CastlePieceDef& def) const
{
    switch (def.kind)
    {
        case Kind::Brick: return stoneDensity;
        case Kind::Roof: return roofDensity;
        default: return woodDensity;
    }
}

int Castle::PieceTile(const CastlePieceDef& def) const
{
    switch (def.kind)
    {
        case Kind::Brick: return 0;
        case Kind::Roof: return 2;
        case Kind::Pole: return 3;
        default: return 1;
    }
}

// Part of the texture a tile of the strip takes; the picture itself may be a part of an atlas page
RectF Castle::TileRect(int tile) const
{
    RectF rect = CastleGeometry::TileRect(tile, kTiles, tileMargin);
    RectF part = SceneLighting::GetTextureRect(texture);

    RectF result;
    result.left = Math::Lerp(part.left, part.right, rect.left);
    result.right = Math::Lerp(part.left, part.right, rect.right);
    result.bottom = Math::Lerp(part.bottom, part.top, rect.bottom);
    result.top = Math::Lerp(part.bottom, part.top, rect.top);
    return result;
}

void Castle::BuildPieces()
{
    int count = mBlueprint.pieces.Count();

    std::vector<UInt> indexes;
    std::vector<int> firstIndexes;
    indexes.reserve((size_t)count*kBoxTriangles*3);
    firstIndexes.reserve((size_t)count + 1);
    mVertices.reserve((size_t)count*kBoxVertices);
    mPieces.Reserve(count);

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
}

void Castle::BuildPiece(int index, const CastlePieceDef& def, std::vector<UInt>& indexes)
{
    Piece piece;
    piece.kind = def.kind;
    piece.color = PieceColor(def);
    piece.tile = PieceTile(def);
    piece.wood = def.kind == Kind::Wood || def.kind == Kind::Door || def.kind == Kind::Pole;
    piece.strength = PieceStrength(def);
    piece.home = mOrigin + def.position;
    piece.reach = Math::Max(def.size.x, Math::Max(def.size.y, def.size.z))*0.5f;
    piece.firstVertex = (int)mVertices.size();

    CastleGeometry::Look look;
    look.tile = mTiles[piece.tile];

    b3BodyDef bodyDef = b3DefaultBodyDef();
    bodyDef.type = b3_dynamicBody;
    bodyDef.position = PhysicsUtils::ToPhysics(piece.home);
    bodyDef.angularDamping = def.kind == Kind::Pole ? 3.0f : 0.05f;
    bodyDef.linearDamping = def.kind == Kind::Pole ? 0.5f : 0.0f;
    bodyDef.sleepThreshold = sleepSpeed;
    piece.body = b3CreateBody(o2Physics3D.GetWorldId(), &bodyDef);

    b3ShapeDef shapeDef = MakeShapeDef(PieceDensity(def), friction, PhysicsLayers::Piece, PhysicsLayers::All, true);
    float toPhysics = 1.0f/PhysicsUtils::Scale();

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

        if (def.kind == Kind::Brick)
        {
            look.rim = brickRim;
            look.rimShade = brickRimShade;
            look.rimLean = brickRimLean;
        }
        else
        {
            look.rim = 3.0f;
            look.rimShade = 0.84f;
            look.rimLean = 0.25f;
        }

        CastleGeometry::AddBox(mVertices, indexes, min, max, piece.color, look);

        b3BoxHull hull = b3MakeBoxHull(half.x*toPhysics, half.y*toPhysics, half.z*toPhysics);
        b3CreateHullShape(piece.body, &shapeDef, &hull.base);

        piece.weight = def.size.x*def.size.y*def.size.z/(unit*unit*unit);
        if (def.kind == Kind::Pole)
            piece.weight = 0.4f;
    }
    else
    {
        CastleGeometry::AddPrism(mVertices, indexes, def.points, piece.color, look, roofTileSize);

        std::vector<b3Vec3> points;
        for (auto& point : def.points)
        {
            points.push_back(b3Vec3{ point.x*toPhysics, point.y*toPhysics, point.z*toPhysics });
            piece.center += point*(1.0f/(float)def.points.Count());
        }

        b3HullData* hull = b3CreateHull(points.data(), (int)points.size(), (int)points.size());
        if (hull)
        {
            b3CreateHullShape(piece.body, &shapeDef, hull);
            b3DestroyHull(hull);
        }

        // A slab is a shell of tiles, much lighter than its bounds
        piece.weight = def.size.x*def.size.y*def.size.z*0.25f/(unit*unit*unit);
    }

    piece.vertexCount = (int)mVertices.size() - piece.firstVertex;
    piece.position = piece.home + piece.center;
    piece.alive = true;

    if (piece.body.index1 >= (int)mBodyToPiece.size())
        mBodyToPiece.resize((size_t)piece.body.index1 + 256, 0);

    mBodyToPiece[piece.body.index1] = index + 1;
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

        int firstVertex = mPieces[first].firstVertex;
        int firstIndex = firstIndexes[first];
        int indexCount = firstIndexes[last] - firstIndex;

        Chunk chunk;
        chunk.firstPiece = first;
        chunk.piecesCount = last - first;
        chunk.firstVertex = firstVertex;
        chunk.mesh = mmake<Mesh>(textureRef, (UInt)vertices, (UInt)(indexCount/3));
        chunk.mesh->vertexCount = (UInt)vertices;
        chunk.mesh->polyCount = (UInt)(indexCount/3);

        VertexIndex* meshIndexes = chunk.mesh->GetIndexes();
        for (int i = 0; i < indexCount; i++)
            meshIndexes[i] = indexes[(size_t)(firstIndex + i)] - (UInt)firstVertex;

        Vertex* meshVertices = chunk.mesh->GetVertices<Vertex>();
        for (int i = 0; i < vertices; i++)
        {
            const PieceVertex& source = mVertices[(size_t)(firstVertex + i)];
            meshVertices[i].color = source.color;
            meshVertices[i].tu = source.uv.x;
            meshVertices[i].tv = source.uv.y;
        }

        int chunkIndex = mChunks.Count();
        mChunks.Add(chunk);

        for (int i = first; i < last; i++)
        {
            mPieces[i].chunk = chunkIndex;
            WritePiece(mPieces[i], b3Body_GetTransform(mPieces[i].body));
        }

        first = last;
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

        bool valid = def.pieceA >= 0 && def.pieceA < mPieces.Count() && def.pieceB < mPieces.Count();
        if (valid)
        {
            b3BodyId bodyA = mPieces[def.pieceA].body;
            b3BodyId bodyB = def.pieceB >= 0 ? mPieces[def.pieceB].body : mAnchor;
            b3Pos anchor = PhysicsUtils::ToPhysics(mOrigin + def.anchor);

            // The breaking is done here on the event: the joint tells when it is pulled over its threshold
            b3WeldJointDef weld = b3DefaultWeldJointDef();
            weld.base.bodyIdA = bodyA;
            weld.base.bodyIdB = bodyB;
            weld.base.localFrameA.p = b3Body_GetLocalPoint(bodyA, anchor);
            weld.base.localFrameB.p = b3Body_GetLocalPoint(bodyB, anchor);
            weld.base.collideConnected = def.tie;
            weld.base.forceThreshold = (def.tie ? tieBreakForce : jointBreakForce)*def.strength;
            weld.base.torqueThreshold = (def.tie ? tieBreakTorque : jointBreakTorque)*def.strength;
            weld.base.userData = (void*)(size_t)(mJoints.Count() + 1);

            if (def.tie)
            {
                weld.linearHertz = tieHertz;
                weld.angularHertz = tieHertz;
                weld.linearDampingRatio = tieDamping;
                weld.angularDampingRatio = tieDamping;
            }

            joint.id = b3CreateWeldJoint(world, &weld);
            joint.tie = def.tie;
            joint.alive = true;
        }

        mJoints.Add(joint);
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

void Castle::WritePiece(Piece& piece, const b3WorldTransform& transform)
{
    Chunk& chunk = mChunks[piece.chunk];
    WriteVertices(chunk.mesh->GetVertices<Vertex>() + (piece.firstVertex - chunk.firstVertex),
                  &mVertices[(size_t)piece.firstVertex], piece.vertexCount, transform);

    piece.position = PhysicsUtils::PointToWorld(transform.p) + Rotation(transform.q)*piece.center;
}

void Castle::HidePiece(Piece& piece)
{
    Chunk& chunk = mChunks[piece.chunk];
    CollapseVertices(chunk.mesh->GetVertices<Vertex>() + (piece.firstVertex - chunk.firstVertex), piece.vertexCount);
}

void Castle::PaintPiece(Piece& piece, float brightness)
{
    Chunk& chunk = mChunks[piece.chunk];
    Vertex* vertices = chunk.mesh->GetVertices<Vertex>() + (piece.firstVertex - chunk.firstVertex);
    for (int i = 0; i < piece.vertexCount; i++)
        vertices[i].color = Darken(mVertices[(size_t)(piece.firstVertex + i)].color, brightness);
}

// Moves the vertices of the pieces that are awake, and once more of the ones that have just fallen
// asleep; a piece that has gone far from its place counts as destroyed
void Castle::SyncPieces()
{
    float limitSqr = displacedDistance*displacedDistance;
    int moved = 0;
    for (auto& piece : mPieces)
    {
        if (!piece.alive)
            continue;

        bool awake = b3Body_IsAwake(piece.body);
        if (!awake && !piece.awake)
            continue;

        piece.awake = awake;
        b3WorldTransform transform = b3Body_GetTransform(piece.body);
        WritePiece(piece, transform);
        moved++;

        if (!piece.counted && (PhysicsUtils::PointToWorld(transform.p) - piece.home).SqrLength() > limitSqr)
            CountDestroyed(piece);
    }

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

        // A static body has no mass and acts as an immovable one
        float massA = b3Body_GetMass(bodyA);
        float massB = b3Body_GetMass(bodyB);
        float reduced = massA > 0.0f && massB > 0.0f ? massA*massB/(massA + massB) : Math::Max(massA, massB);
        float impact = hit.approachSpeed*reduced;
        if (impact < minImpact)
            continue;

        if (pieceA >= 0)
            hits.Add({ pieceA, impact });

        if (pieceB >= 0)
            hits.Add({ pieceB, impact });
    }

    for (auto& hit : hits)
        DamagePiece(hit.piece, hit.impact);
}

// Tears the joints that were pulled over their thresholds at the last physics step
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

        if (b3Joint_IsValid(joint.id))
            b3DestroyJoint(joint.id, true);

        joint.alive = false;
        mTornJoints++;
        mTornTies += joint.tie ? 1 : 0;
        mStats.tornJoints++;
    }
}

void Castle::DamagePiece(int index, float amount)
{
    Piece& piece = mPieces[index];
    if (!piece.alive)
        return;

    piece.damage += amount;
    if (piece.damage >= piece.strength)
    {
        BreakPiece(index);
        return;
    }

    if (!piece.cracked && piece.damage > piece.strength*crackShare)
    {
        piece.cracked = true;
        PaintPiece(piece, 0.7f);
    }
}

void Castle::BreakPiece(int index)
{
    if (index < 0 || index >= mPieces.Count())
        return;

    Piece& piece = mPieces[index];
    if (!piece.alive)
        return;

    SpawnDebris(piece, PhysicsUtils::VectorToWorld(b3Body_GetLinearVelocity(piece.body)));
    mStats.breaks++;

    // Many pieces broken at once share a few puffs of dust
    if (mEffectsThisFrame < breakEffectsPerFrame)
    {
        mEffectsThisFrame++;
        EffectPool::Play(piece.wood ? woodBreakEffect : stoneBreakEffect, piece.position);
    }

    // What leaned on the piece has to notice it is gone; its joints go with the body
    b3Body_SetAwake(piece.body, true);
    mBodyToPiece[piece.body.index1] = 0;
    b3DestroyBody(piece.body);

    piece.alive = false;
    piece.awake = false;
    HidePiece(piece);
    CountDestroyed(piece);
}

void Castle::Explode(const Vec3F& center, float radius, float damage, float impulse)
{
    Vector<int> damaged;
    Vector<float> amounts;
    for (int i = 0; i < mPieces.Count(); i++)
    {
        Piece& piece = mPieces[i];
        if (!piece.alive)
            continue;

        float distance = Math::Max(0.0f, (piece.position - center).Length() - piece.reach);
        if (distance >= radius)
            continue;

        damaged.Add(i);
        amounts.Add(damage*(1.0f - distance/radius));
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

void Castle::SpawnDebris(const Piece& piece, const Vec3F& velocity)
{
    int count = Math::Clamp((int)(piece.weight*1.5f) + 1, 2, 4);
    float speed = velocity.Length();
    float spread = piece.reach*0.6f;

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

        CastleGeometry::Look look;
        look.tile = mTiles[piece.tile];
        look.rim = 2.5f;
        look.rimShade = 0.8f;

        std::vector<UInt> indexes;
        debris.vertices.clear();
        CastleGeometry::AddBox(debris.vertices, indexes, debris.half*-1.0f, debris.half, piece.color, look);

        Vec3F position = piece.position + Vec3F(RandomSigned(), RandomSigned(), RandomSigned())*spread;
        Vec3F launch = velocity*0.6f + Vec3F(RandomSigned(), RandomSigned(), Math::Random(0.2f, 1.0f))*(150.0f + speed*0.25f);

        b3Body_Enable(debris.body);
        b3Body_SetTransform(debris.body, PhysicsUtils::ToPhysics(position), b3Quat{ b3Vec3{ 0.0f, 0.0f, 0.0f }, 1.0f });
        b3Body_SetLinearVelocity(debris.body, PhysicsUtils::VectorToPhysics(launch));
        b3Body_SetAngularVelocity(debris.body, b3Vec3{ RandomSigned()*8.0f, RandomSigned()*8.0f, RandomSigned()*8.0f });
    }
}

// Returns a free chunk of the pool; makes one while the pool is not full. The bodies of the chunks
// are made once and switched on and off
int Castle::TakeDebris()
{
    for (int i = 0; i < mDebris.Count(); i++)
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
    b3ShapeDef shapeDef = MakeShapeDef(stoneDensity*0.5f, friction, PhysicsLayers::Debris,
                                       PhysicsLayers::All & ~(PhysicsLayers::Debris | PhysicsLayers::Projectile), false);
    float toPhysics = 1.0f/PhysicsUtils::Scale();
    b3BoxHull hull = b3MakeBoxHull(debris.half.x*toPhysics, debris.half.y*toPhysics, debris.half.z*toPhysics);
    b3CreateHullShape(debris.body, &shapeDef, &hull.base);

    mDebris.Add(debris);

    // One mesh draws the whole pool; the triangles of every chunk are the same
    if (!mDebrisMesh)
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
        for (int k = 0; k < kBoxVertices; k++)
        {
            out[k].color = debris.vertices[(size_t)k].color;
            out[k].tu = debris.vertices[(size_t)k].uv.x;
            out[k].tv = debris.vertices[(size_t)k].uv.y;
        }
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

void Castle::CountDestroyed(Piece& piece)
{
    if (piece.counted)
        return;

    piece.counted = true;
    mDestroyedWeight += piece.weight;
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
                       ", torn joints " + String(mStats.tornJoints) + ", debris " + String(mStats.debris) +
                       ", substeps " + String(o2Config.physics3D.subStepCount) + ", draw calls " + String(mStats.drawCalls) +
                       ", destroyed " + String((int)(GetDestruction()*100.0f)) + "%");
    }

    mStats = Stats();
}

// The stability check: every castle of it is built, woken up whole and left to stand
void Castle::StartSweepCastle()
{
    int archetype = mSweepIndex%CastleArchitect::archetypesCount;
    int castleLevel = 1 + (mSweepIndex/CastleArchitect::archetypesCount)%Math::Max(1, sweepMaxLevel);

    forcedArchetype = archetype;
    mSweepBuilding = true;
    Generate(sweepFirstSeed + mSweepIndex, castleLevel);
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
    if (mSweepIndex < sweepCastles)
        StartSweepCastle();
    else
    {
        o2Debug.LogStr(String("Sweep done: ") + String(sweepCastles) + " castles, unstable " + String(mSweepUnstable));
        mSweepIndex = -1;
    }
}

void Castle::FinishSweepCastle()
{
    static const char* kinds[] = { "brick", "wood", "roof", "door", "pole" };

    int shifted = 0, fallen = 0, broken = 0, awake = 0;
    float worst = 0.0f;
    float shiftLimit = unit*0.25f;

    // The fastest bodies tell what keeps a castle from falling asleep
    int fastest[3] = { -1, -1, -1 };
    float speeds[3] = { 0.0f, 0.0f, 0.0f };

    for (int i = 0; i < mPieces.Count(); i++)
    {
        Piece& piece = mPieces[i];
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

    bool unstable = fallen + broken > 0 || shifted > mPieces.Count()/40;
    if (unstable)
        mSweepUnstable++;

    String moving;
    for (int k = 0; k < 3; k++)
    {
        if (fastest[k] < 0)
            continue;

        const Piece& piece = mPieces[fastest[k]];
        moving += String(" ") + kinds[(int)piece.kind] + "@" + String((int)piece.position.z) + ":" +
            String::Format("%.3f", (double)speeds[k]);
    }

    o2Debug.LogStr(String("Sweep ") + String(mSweepIndex) + ": seed " + String(seed) + " level " + String(level) + " " +
                   mBlueprint.archetype + ", pieces " + String(mPieces.Count()) + ", shifted " + String(shifted) +
                   ", fallen " + String(fallen) + ", broken " + String(broken) + ", worst " +
                   String::Format("%.1f", (double)worst) + ", torn joints " + String(mTornJoints) + " (ties " +
                   String(mTornTies) + "), awake " + String(awake) + ", fastest" + moving +
                   (unstable ? " UNSTABLE" : " ok"));
}
// --- META ---

DECLARE_CLASS(CastleTheme, CastleTheme);

DECLARE_CLASS(Castle, Castle);
// --- END META ---
