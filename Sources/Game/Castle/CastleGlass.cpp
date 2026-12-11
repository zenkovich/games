#include "o2/stdafx.h"
#include "Castle.h"

#include "Castle/CastleDetail.h"
#include "Physics/PhysicsUtils.h"

#include <algorithm>

using namespace CastleDetail;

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
    Vector<CastleFracture::Cell> cells = CastleFracture::Radial(CastleFracture::Rectangle(paneHalf), impact, rays,
                                                                rings, seed);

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
    Vector<CastleFracture::Cell> cells = CastleFracture::Radial(outline.polygon, impact, 4, 0, seed, 0.14f, 2.1f,
                                                                0.03f);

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
