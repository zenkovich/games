#include "o2/stdafx.h"
#include "Castle.h"

#include "Castle/CastleDetail.h"
#include "Effects/EffectPool.h"
#include "Effects/SoundBank.h"
#include "Physics/PhysicsUtils.h"
#include "o2/Integration.h"

#include <algorithm>

using namespace CastleDetail;

namespace
{
    Vec3F FromPhysics(const b3Vec3& v)
    {
        return Vec3F(v.x, v.y, v.z);
    }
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
            if (piece < 0 || other >= 0 || mPieces[piece].stage <= mFocusStage || mPieces[piece].rubble ||
                mPieces[piece].decor)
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
            if (piece < 0 ||
                !(b3Shape_GetFilter(side == 0 ? hit.shapeIdB : hit.shapeIdA).categoryBits & PhysicsLayers::Projectile))
                continue;

            const Piece& struck = mPieces[piece];
            float loudness = Math::Clamp01(hit.approachSpeed*PhysicsUtils::Scale()/1500.0f);
            if (loudness < 0.15f)
                continue;

            SoundBank::PlayAt(struck.material == M::Iron ? "metal"
                                                         : (IsWood(struck.material) ? "wood_hit" : "stone_hit"),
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
            float weight = (pieceA >= 0 ? mPieces[pieceA].weight : 0.0f) +
                           (pieceB >= 0 ? mPieces[pieceB].weight : 0.0f);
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
            hits.Add({ pieceA, impact, direct, pieceB >= 0 ? mPieces[pieceB].stage : -1,
                       direct ? b3StoreBodyId(bodyB) : 0 });
        }

        if (pieceB >= 0)
        {
            Piece& piece = mPieces[pieceB];
            piece.hit = true;
            piece.hitPoint = point;
            piece.hitVelocity = normal*speed;
            bool direct = (b3Shape_GetFilter(hit.shapeIdA).categoryBits & PhysicsLayers::Projectile) != 0;
            hits.Add({ pieceB, impact, direct, pieceA >= 0 ? mPieces[pieceA].stage : -1,
                       direct ? b3StoreBodyId(bodyA) : 0 });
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

void Castle::DamagePiece(int index, float amount)
{
    Piece& piece = mPieces[index];
    if (!piece.alive)
        return;

    // A framing wall wears down under hits and darkens a third of the way, but its glow (the hint) stays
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
            SpawnDebris(piece, piece.hit ? piece.hitVelocity*-0.25f + Vec3F(0.0f, 0.0f, 220.0f)
                                         : Vec3F(0.0f, 0.0f, 260.0f), 2, 0.45f);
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

    // A stage's bombs are set off only by its own blasts and pieces: a bomb thrown over spares the next stage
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
        bool shattered = piece.outline >= 0 ? ShatterShard(piece, transform, velocity)
                                            : ShatterPane(piece, transform, velocity);
        if (shattered)
        {
            SpawnDebris(piece, velocity, Math::Max(2, material.chips/2), material.chipScale);
            return;
        }
    }

    // A prop breaks into chips only: its halves would be boards, not the thing it was
    bool block = index < mBlueprint.pieces.Count() && mBlueprint.pieces[index].shape == Shape::Prism &&
        mBlueprint.pieces[index].style == CastlePieceDef::blockStyle;
    bool split = !burntOut && !piece.loose && material.fracture == Fracture::Split &&
        (piece.half.SqrLength() > 0.0f || block) &&
        piece.reach*2.0f >= material.splitSize*unit &&
        (block ? SplitBlock(index, piece, transform, velocity, spin) : SplitPiece(piece, transform, velocity, spin));

    int chips = piece.loose ? material.chips + 2 : material.chips;
    if (split)
        chips = Math::Max(1, chips/2);

    float scale = material.chipScale*(piece.burning || piece.shade < 0.5f ? 0.7f : 1.0f);
    SpawnDebris(piece, velocity, chips, scale);
}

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

        CarryFire(piece, SpawnFragment(piece, half, position, transform.q, velocity + push, twist, axis,
                                       part == 0 ? 1.0f : -1.0f));
    }

    return true;
}

bool Castle::SplitBlock(int index, const Piece& piece, const b3WorldTransform& transform, const Vec3F& velocity,
                        const Vec3F& spin)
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

int Castle::SpawnBlockFragment(const Piece& parent, const CastlePieceDef& def, const Vector<Vec3F>& points,
                               const Vec3F& position, const b3Quat& rotation, const Vec3F& velocity, const Vec3F& spin)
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
    CastleGeometry::AddBlock(mVertices, indexes, points, def.outward, def.relief, piece.color,
                             LookOfPiece(piece.material, piece.tile));
    piece.vertexCount = (int)mVertices.size() - piece.sourceVertex;
    return PlaceFragment(piece, indexes);
}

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
    WriteLooks(chunk.mesh->GetVertices<Vertex>() + piece.meshOffset, &mVertices[(size_t)piece.sourceVertex],
               piece.vertexCount);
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
    SoundBank::PlayAt(big ? "explosion" : "blast", center, 1.0f,
                      big ? 1.0f - Math::Clamp01((radius - 260.0f)/1500.0f)*0.3f : 1.0f);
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
            piece.hitVelocity = (piece.position - center).Normalized()*
                                (700.0f*impulse*(1.0f - distance/radius) + 150.0f);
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
        Vec3F launch = velocity*0.6f +
                       Vec3F(RandomSigned(), RandomSigned(), Math::Random(0.2f, 1.0f))*(burst + speed*0.25f);

        b3Body_Enable(debris.body);
        b3Body_SetTransform(debris.body, PhysicsUtils::ToPhysics(position), b3Quat{ b3Vec3{ 0.0f, 0.0f, 0.0f }, 1.0f });
        b3Body_SetLinearVelocity(debris.body, PhysicsUtils::VectorToPhysics(launch));
        b3Body_SetAngularVelocity(debris.body, b3Vec3{ RandomSigned()*8.0f, RandomSigned()*8.0f, RandomSigned()*8.0f });
        last = index;
    }

    return last;
}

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
                                       PhysicsLayers::All & ~(PhysicsLayers::Debris | PhysicsLayers::Projectile),
                                       false);
    float toPhysics = 1.0f/PhysicsUtils::Scale();
    b3BoxHull hull = b3MakeBoxHull(debris.half.x*toPhysics, debris.half.y*toPhysics, debris.half.z*toPhysics);
    b3CreateHullShape(debris.body, &shapeDef, &hull.base);

    mDebris.Add(debris);

    // One mesh draws the whole pool; it is remade when the pool outgrows it (higher quality raises maxDebris)
    if (!mDebrisMesh || mDebrisMesh->GetMaxVertexCount() < (UInt)(mDebris.Count()*kBoxVertices))
    {
        TextureRef textureRef;
        if (texture)
            textureRef = texture->GetTextureSource().texture;

        mDebrisMesh = mmake<Mesh>(textureRef, (UInt)(maxDebris*kBoxVertices), (UInt)(maxDebris*kBoxTriangles));

        std::vector<PieceVertex> vertices;
        std::vector<UInt> indexes;
        CastleGeometry::AddBox(vertices, indexes, Vec3F(-1.0f, -1.0f, -1.0f), Vec3F(1.0f, 1.0f, 1.0f), Color4(),
                               CastleGeometry::Look());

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

int Castle::GrabAround(b3BodyId holder, b3BodyId body, const Vec3F& point, float radius, int count,
                       std::vector<b3JointId>& joints)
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
