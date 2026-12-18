#include "o2/stdafx.h"
#include "Castle.h"

#include "Castle/CastleDetail.h"
#include "Effects/EffectPool.h"
#include "Effects/SoundBank.h"
#include "Physics/PhysicsUtils.h"
#include "Render/SceneLighting.h"
#include "o2/Integration.h"

#include <cmath>

using namespace CastleDetail;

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

int Castle::GetFocusStage() const
{
    return mFocusStage;
}

void Castle::ProtectStages()
{
    bool released = false;
    for (auto& piece : mPieces)
    {
        if (!piece.alive || piece.rubble || piece.fixed || piece.decor || piece.outline >= 0 ||
            !b3Body_IsValid(piece.body))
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
        if (piece.alive && !piece.rubble && piece.stage == mFocusStage && piece.collapse < 0.0f &&
            b3Body_IsValid(piece.body) &&
            b3Body_GetType(piece.body) == b3_dynamicBody)
        {
            b3Body_SetAwake(piece.body, false);
            piece.awake = false;
        }
    }
}

void Castle::UpdateFocus()
{
    if (mStages.IsEmpty())
        return;

    Vec3F min = mStages[mFocusStage].zoneMin;
    Vec3F max = mStages[mFocusStage].zoneMax;
    for (int i = mFocusStage + 1; i < mStages.Count(); i++)
    {
        min = Vec3F(Math::Min(min.x, mStages[i].zoneMin.x), Math::Min(min.y, mStages[i].zoneMin.y),
                    Math::Min(min.z, mStages[i].base));
        max = Vec3F(Math::Max(max.x, mStages[i].zoneMax.x), Math::Max(max.y, mStages[i].zoneMax.y),
                    Math::Max(max.z, mStages[i].zoneMax.z));
    }

    Vec3F around(shadowMargin, shadowMargin, 0.0f);
    SceneLighting::SetFocusPart(SceneLighting::castlePart, min - around,
                                max + around + Vec3F(0.0f, 0.0f, shadowMargin*0.5f));
}

void Castle::DetonateExplosives()
{
    for (int i = 0; i < mPieces.Count(); i++)
    {
        if (mPieces[i].alive && !IsInert(mPieces[i]) && MaterialOf(mPieces[i].material).explosionRadius > 0.0f)
            StartBurning(i);
    }
}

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
                    SceneLighting::AddFlash(point + Vec3F(0.0f, 0.0f, unit), unit*5.0f, Color4(255, 190, 120, 255),
                                            0.9f, 0.3f);
            }

            float x = side == 0 ? part.zoneMin.x : part.zoneMax.x;
            for (int k = 0; k < across; k++)
                EffectPool::Play(impactDust,
                                 Vec3F(x, Math::Lerp(part.zoneMin.y, part.zoneMax.y,
                                                     ((float)k + 0.5f)/(float)across), z));
        }
    }

    mRumble += collapseRumble*0.6f;
}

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

    float crumble = Math::Max(collapseCrumble,
                              1.0f - (float)collapseMaxFalling/Math::Max(1.0f, (float)falling*(1.0f - collapseFoot)));

    for (int i = 0; i < mPieces.Count(); i++)
    {
        Piece& piece = mPieces[i];
        if (!piece.alive || piece.rubble || piece.fixed || piece.decor || piece.stage != stage ||
            piece.collapse >= 0.0f)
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

        // The foot and a share of the rest crumble to dust; wide roof sheets would lie flat over the heap, so most go
        float share = piece.kind == Kind::Roof || piece.kind == Kind::Glass ? Math::Max(crumble, 0.75f) : crumble;
        if (standing && piece.kind != Kind::Chest && (t < collapseFoot || Math::Random(0.0f, 1.0f) < share))
        {
            RemoveQuietly(i);
            continue;
        }

        if (standing)
        {
            Vec3F middle((part.zoneMin.x + part.zoneMax.x)*0.5f, (part.zoneMin.y + part.zoneMax.y)*0.5f,
                         piece.position.z);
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
            Vec3F local(Math::Random(-0.7f, 0.7f)*half.x, Math::Random(-0.7f, 0.7f)*half.y,
                        Math::Random(-0.5f, 0.5f)*half.z);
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
    memcpy(to->GetVertices<Vertex>() + mRubbleVertices, from->GetVertices<Vertex>() + piece.meshOffset,
           sizeof(Vertex)*(size_t)piece.vertexCount);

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
        if (part.topples &&
            (piece.position - piece.home - piece.center).Length() > Math::Max(piece.reach*0.8f, unit*0.6f))
            continue;

        // A domino or a stone leaning on its neighbour is down too
        if (part.topples && piece.upLocal.SqrLength() > 0.5f && b3Body_IsValid(piece.body))
        {
            b3Vec3 up = b3RotateVector(b3Body_GetRotation(piece.body),
                                       b3Vec3{ piece.upLocal.x, piece.upLocal.y, piece.upLocal.z });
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

int Castle::GetPartsCount() const
{
    return mParts.Count();
}

int Castle::GetPartStage(int part) const
{
    return part >= 0 && part < mParts.Count() ? mParts[part].stage : -1;
}

float Castle::GetSiteFront() const
{
    float front = 1e9f;
    for (auto& part : mParts)
        front = Math::Min(front, part.min.y);

    return front;
}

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

void Castle::UpdateBoulders()
{
    float front = GetSiteFront();
    for (int i = 0; i < mPieces.Count() && i < mBlueprint.pieces.Count(); i++)
    {
        Piece& piece = mPieces[i];
        if (!piece.alive || mBlueprint.pieces[i].shape != Shape::Ball || B3_IS_NULL(piece.body) ||
            !b3Body_IsValid(piece.body))
            continue;

        Vec3F center = PhysicsUtils::PointToWorld(b3Body_GetPosition(piece.body));
        if (center.y > front)
            continue;

        b3Body_SetLinearDamping(piece.body, boulderBrake);
        b3Body_SetAngularDamping(piece.body, boulderBrake);
    }
}
