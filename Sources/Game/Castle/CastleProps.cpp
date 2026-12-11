#include "o2/stdafx.h"
#include "Castle.h"

#include "Castle/CastleDetail.h"
#include "Physics/PhysicsUtils.h"
#include "Render/Scenery.h"
#include "Render/TwoSided.h"

#include <cmath>

using namespace CastleDetail;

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
        modelMin = Vec3F(Math::Min(modelMin.x, point.x), Math::Min(modelMin.y, point.y),
                         Math::Min(modelMin.z, point.z));
        modelMax = Vec3F(Math::Max(modelMax.x, point.x), Math::Max(modelMax.y, point.y),
                         Math::Max(modelMax.z, point.z));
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
        Vec3F at = boxMin + Vec3F((point.x - modelMin.x)*scale.x, (point.y - modelMin.y)*scale.y,
                                  (point.z - modelMin.z)*scale.z);
        Vec3F normal = k < model.normals.Count() ? model.normals[k] : Vec3F(0.0f, 0.0f, 1.0f);
        normal = Vec3F(normal.x/Math::Max(scale.x, 1e-3f), normal.y/Math::Max(scale.y, 1e-3f),
                       normal.z/Math::Max(scale.z, 1e-3f)).Normalized();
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

void Castle::PropBox(const Mesh3DAsset& model, const Vec3F& at, float yaw, const Vec3F& scale, Vec3F& center,
                     Vec3F& half)
{
    Vec3F modelMin = model.vertices[0], modelMax = model.vertices[0];
    for (auto& point : model.vertices)
    {
        modelMin = Vec3F(Math::Min(modelMin.x, point.x), Math::Min(modelMin.y, point.y),
                         Math::Min(modelMin.z, point.z));
        modelMax = Vec3F(Math::Max(modelMax.x, point.x), Math::Max(modelMax.y, point.y),
                         Math::Max(modelMax.z, point.z));
    }

    Vec3F size((modelMax.x - modelMin.x)*scale.x, (modelMax.y - modelMin.y)*scale.y, (modelMax.z - modelMin.z)*scale.z);
    half = Vec3F(Math::Max(size.x*0.5f, 4.0f), Math::Max(size.y*0.5f, 4.0f), Math::Max(size.z*0.5f, 4.0f));

    // The body stands at the middle of the model's box, turned by the yaw
    Vec3F middle(((modelMin.x + modelMax.x)*0.5f)*scale.x, ((modelMin.y + modelMax.y)*0.5f)*scale.y,
                 modelMin.z*scale.z + half.z);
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
    if (!model || model->vertices.IsEmpty() || model->indices.IsEmpty() || mLooseProps >= maxLooseProps ||
        mPieces.IsEmpty() || !IsPropSpotFree(model, at, yaw, scale))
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
