#include "o2/stdafx.h"
#include "Castle.h"

#include "Castle/CastleDetail.h"
#include "Debug/PerfMeter.h"
#include "Physics/PhysicsUtils.h"
#include "Render/SceneLighting.h"
#include "o2/Render/Render.h"
#include "o2/Utils/System/Time/Time.h"

using namespace CastleDetail;

void Castle::OnDraw()
{
    PerfMeter::Scope perfScope("castleDraw");
    if (mSelf != this)
        return;

    Timer timer;
    timer.Reset();

    // The ground casts no shadow (it would keep the map redrawn); of the kit only cliffs and boulders by the field do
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

    // Pieces stay on the GPU in body space and the palette places them; debris and bending steel use the map override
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
                      Vec3F(mTerrainCorner.x + width, mTerrainCorner.y + depth,
                            mBlueprint.boundsMax.z + drawMargin*3.0f));
        return true;
    }

    Vec3F margin(drawMargin, drawMargin, 0.0f);
    bounds = AABB(mOrigin + mBlueprint.boundsMin - margin,
                  mOrigin + mBlueprint.boundsMax + margin + Vec3F(0.0f, 0.0f, drawMargin));
    return true;
}

void Castle::WritePiece(Piece& piece, const b3WorldTransform& transform, float scale)
{
    if (piece.skinMeshOffset >= 0 && mSkinMesh)
    {
        Vertex* vertices = mSkinMesh->GetVertices<Vertex>() + piece.skinMeshOffset;
        WriteVertices(vertices, &mVertices[(size_t)piece.sourceVertex], piece.vertexCount, transform, piece.center,
                      scale);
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

void Castle::WriteSplinterSlot(int slot, int piece, const std::vector<PieceVertex>& vertices,
                               const std::vector<UInt>& indexes)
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
        slotIndexes[i] = i < indexCount && count > 0 ? (UInt)Math::Min((int)indexes[(size_t)i], count - 1) + base
                                                     : base;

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

void Castle::BuildSkinMesh()
{
    mSkinMesh = nullptr;
    int vertices = 0, triangles = 0;
    for (auto& piece : mPieces)
    {
        piece.skinMeshOffset = -1;
        if (piece.skinCount > 0 && piece.alive && piece.chunk >= 0 && piece.chunk != mFragmentChunk &&
            piece.indexCount > 0)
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
        if (piece.skinCount <= 0 || !piece.alive || piece.chunk < 0 || piece.chunk == mFragmentChunk ||
            piece.indexCount <= 0)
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

        if (!piece.counted && piece.collapse < 0.0f &&
            (PhysicsUtils::PointToWorld(transform.p) - piece.home).SqrLength() > limitSqr)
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
            flag.cloth.Pin(PhysicsUtils::PointToWorld(transform.p) + rotation*flag.top,
                           rotation*Vec3F(0.0f, 0.0f, -1.0f));
        }
        else if (!flag.cloth.IsLoose())
            flag.cloth.Release();

        flag.cloth.Update(dt, mTime, wind);

        if (flag.cloth.IsLoose() && flag.cloth.GetLooseTime() > looseClothTime)
            mFlags.RemoveAt(i);
    }

    FillCloth();
}
