#include "o2/stdafx.h"
#include "Castle.h"

#include "Castle/CastleArchitect.h"
#include "Effects/TimedDestroy.h"
#include "Physics/PhysicsUtils.h"
#include "o2/Physics/Box3DConvert.h"
#include "o2/Scene/Components/Mesh3DComponent.h"
#include "o2/Scene/Components/MeshPrimitiveComponent.h"
#include "o2/Scene/Physics3D/BoxCollider3D.h"
#include "o2/Scene/Scene.h"
#include "o2/Utils/Debug/Debug.h"
#include "o2/Utils/System/Time/Time.h"

namespace
{
    typedef CastlePieceDef::Kind Kind;
    typedef CastlePieceDef::Shape Shape;

    Color4 MixColors(const Color4& a, const Color4& b, float coef)
    {
        return Color4((int)Math::Lerp((float)a.r, (float)b.r, coef), (int)Math::Lerp((float)a.g, (float)b.g, coef),
                      (int)Math::Lerp((float)a.b, (float)b.b, coef), 255);
    }

    float RandomSigned()
    {
        return Math::Random(-1.0f, 1.0f);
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
    if (generateOnStart)
        Generate(seed, level);
}

void Castle::OnUpdate(float dt)
{
    FinishPieces();
    ProcessHits();
    ProcessJoints();
    UpdateDebris(dt);

    mScoreTimer -= dt;
    if (mScoreTimer <= 0.0f)
    {
        mScoreTimer = 0.2f;
        UpdateScore();
    }

    if (logStats)
    {
        mStatsTimer -= dt;
        if (mStatsTimer <= 0.0f)
        {
            mStatsTimer = 3.0f;
            o2Debug.LogStr(String("Castle stats: fps ") + String((int)o2Time.GetFPS()) + ", awake " +
                           String(GetAwakeBodies()) + ", debris " + String(mDebris.Count()) + ", destroyed " +
                           String((int)(GetDestruction()*100.0f)) + "%");
        }
    }
}

void Castle::OnFixedUpdate(float dt)
{
    ProcessHits();
}

void Castle::OnRemoveFromScene()
{
    Clear();
    Component::OnRemoveFromScene();
}

void Castle::Generate(int newSeed, int newLevel)
{
    Clear();

    seed = newSeed;
    level = Math::Max(1, newLevel);

    CastleArchitect::Settings settings;
    settings.unit = unit;
    settings.brickBudget = Math::Min(brickBudget + budgetPerLevel*(level - 1), maxBrickBudget);
    settings.baseWidth = baseWidth;
    settings.maxWidth = maxWidth;
    settings.archetype = forcedArchetype;
    settings.themes = Math::Max(1, themes.Count());

    CastleArchitect architect;
    mBlueprint = architect.Build(seed, level, settings);

    // Bodies get their Box3D side only when created in the scene
    auto prevMode = Actor::GetDefaultCreationMode();
    Actor::SetDefaultCreationMode(ActorCreateMode::InScene);

    mPieces.Reserve(mBlueprint.pieces.Count());
    for (auto& def : mBlueprint.pieces)
        SpawnPiece(def);

    Actor::SetDefaultCreationMode(prevMode);

    mTotalWeight = 0.0f;
    for (auto& piece : mPieces)
        mTotalWeight += piece.weight;

    mDestroyedWeight = 0.0f;
    mPiecesReady = false;

    o2Debug.LogStr(String("Castle: seed ") + String(seed) + " level " + String(level) + " " + mBlueprint.archetype +
                   ", pieces " + String(mPieces.Count()) + ", bricks " + String(mBlueprint.bricks) +
                   ", joints " + String(mBlueprint.joints.Count()));
}

void Castle::Clear()
{
    // Everything under the castle actor is the castle: its pieces and debris, and whatever a clone
    // of this actor has brought along
    if (auto owner = GetActor())
    {
        Vector<Ref<Actor>> children = owner->GetChildren();
        for (auto& child : children)
        {
            if (auto body = DynamicCast<RigidBody3D>(child))
                PhysicsUtils::DestroyBody(body);
            else
                o2Scene.DestroyActor(child);
        }
    }

    for (auto& joint : mJoints)
    {
        if (joint.alive && b3Joint_IsValid(joint.id))
            b3DestroyJoint(joint.id, false);
    }

    if (mHasAnchor && b3Body_IsValid(mAnchor))
        b3DestroyBody(mAnchor);

    mHasAnchor = false;
    mPieces.Clear();
    mJoints.Clear();
    mDebris.Clear();
    mBodyToPiece.clear();
    mBlueprint = CastleBlueprint();
    mPiecesReady = true;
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

int Castle::FindPiece(b3BodyId body) const
{
    auto found = mBodyToPiece.find(body.index1);
    if (found == mBodyToPiece.end())
        return -1;

    const Piece& piece = mPieces[found->second];
    if (piece.broken || !piece.body)
        return -1;

    // The index may have been reused by a body of another owner
    b3BodyId own = piece.body->GetBodyId();
    return own.generation == body.generation ? found->second : -1;
}

Ref<RigidBody3D> Castle::MakeBody(const String& name, const Vec3F& position)
{
    auto owner = GetActor();

    auto body = mmake<RigidBody3D>();
    body->SetName(name);
    owner->AddChild(body);
    body->SetLayer(owner->GetLayer());
    body->transform->SetPosition(position);

    return body;
}

Ref<Actor> Castle::MakePart(const Ref<Actor>& parent, const String& name, const Vec3F& position)
{
    auto part = mmake<Actor>();
    part->SetName(name);
    parent->AddChild(part);
    part->SetLayer(parent->GetLayer());
    part->transform->SetPosition(position);

    return part;
}

void Castle::AddBoxMesh(const Ref<Actor>& actor, const Vec3F& size, const Color4& color,
                        const AssetRef<ImageAsset>& texture)
{
    auto mesh = mmake<MeshPrimitiveComponent>();
    mesh->SetPrimitiveType(PrimitiveType3D::Box);
    mesh->SetSize(size);
    mesh->SetColor(color);

    if (texture)
        mesh->SetTexture(texture);

    actor->AddComponent(mesh);
}

void Castle::AddBoxCollider(const Ref<Actor>& actor, const Vec3F& size, float density)
{
    auto collider = mmake<BoxCollider3D>();
    collider->SetSize(size);
    collider->SetDensity(density);
    collider->SetFriction(friction);

    actor->AddComponent(collider);
}

Color4 Castle::PieceColor(const CastlePieceDef& def) const
{
    CastleTheme theme;
    if (!themes.IsEmpty())
        theme = themes[mBlueprint.theme%themes.Count()];

    switch (def.kind)
    {
        case Kind::Brick: return MixColors(theme.stoneLight, theme.stoneDark, (float)(def.tint%4)/3.0f);
        case Kind::Wood: return def.tint == 1 ? planksColor : (def.tint == 2 ? lintelColor : timberColor);
        case Kind::Roof: return theme.roof;
        case Kind::Door: return doorColor;
        default: return theme.flag;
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

void Castle::SpawnPiece(const CastlePieceDef& def)
{
    static const char* names[] = { "brick", "timber", "roof", "door", "flag" };

    Piece piece;
    piece.def = def;
    piece.home = def.position;
    piece.color = PieceColor(def);
    piece.strength = PieceStrength(def);
    piece.weight = def.size.x*def.size.y*def.size.z/(unit*unit*unit);

    float density = PieceDensity(def);
    auto body = MakeBody(names[(int)def.kind], def.position);

    if (def.shape == Shape::Box)
    {
        AddBoxMesh(body, def.size, piece.color, def.kind == Kind::Brick ? stoneTexture : woodTexture);
        AddBoxCollider(body, def.size, density);
    }
    else if (def.shape == Shape::Flag)
    {
        Vec3F poleSize(def.size.y, def.size.y, def.size.z);
        AddBoxMesh(body, poleSize, poleColor, AssetRef<ImageAsset>());
        AddBoxCollider(body, poleSize, density);

        float clothHeight = def.size.z*0.3f;
        auto cloth = MakePart(body, "cloth", Vec3F((def.size.y + def.size.x)*0.5f, 0.0f, (def.size.z - clothHeight)*0.5f));
        AddBoxMesh(cloth, Vec3F(def.size.x, def.size.y*0.3f, clothHeight), piece.color, AssetRef<ImageAsset>());

        piece.weight = 0.5f;
    }
    else
    {
        const AssetRef<Mesh3DAsset>& meshAsset = def.shape == Shape::Cone ? coneMesh : pyramidMesh;
        bool hasMesh = meshAsset && !meshAsset->vertices.IsEmpty();
        if (hasMesh)
        {
            // Lifted a little, so the base of the roof does not flicker against the top of the walls
            auto visual = MakePart(body, "mesh", Vec3F(0.0f, 0.0f, unit*0.04f));
            visual->transform->SetScale(def.size);

            auto mesh = mmake<Mesh3DComponent>();
            mesh->SetMeshAsset(meshAsset);
            mesh->SetColor(piece.color);

            if (roofTexture)
                mesh->SetTexture(roofTexture);

            visual->AddComponent(mesh);
        }

        // Three stacked boxes stand for the slopes in physics
        const float widths[3] = { 0.85f, 0.55f, 0.25f };
        for (int i = 0; i < 3; i++)
        {
            Vec3F stepSize(def.size.x*widths[i], def.size.y*widths[i], def.size.z/3.0f);
            auto step = MakePart(body, "step", Vec3F(0.0f, 0.0f, def.size.z*(((float)i + 0.5f)/3.0f - 0.5f)));
            AddBoxCollider(step, stepSize, density);

            if (!hasMesh)
                AddBoxMesh(step, stepSize, piece.color, roofTexture);
        }

        piece.weight *= 0.4f;
    }

    piece.body = body;
    mPieces.Add(piece);
}

// Runs every frame until the engine has created the Box3D bodies of all pieces
void Castle::FinishPieces()
{
    if (mPiecesReady)
        return;

    bool allReady = true;
    for (int i = 0; i < mPieces.Count(); i++)
    {
        Piece& piece = mPieces[i];
        if (piece.ready || piece.broken)
            continue;

        if (!PhysicsUtils::IsBodyReady(piece.body))
        {
            allReady = false;
            continue;
        }

        b3BodyId id = piece.body->GetBodyId();
        PhysicsUtils::SetupShapes(id, PhysicsLayers::Piece, PhysicsLayers::All, true);
        mBodyToPiece[id.index1] = i;
        piece.ready = true;
    }

    if (!allReady)
        return;

    CreateJoints();

    if (startAsleep)
    {
        for (auto& piece : mPieces)
        {
            if (piece.ready && !piece.broken)
                b3Body_SetAwake(piece.body->GetBodyId(), false);
        }
    }

    mPiecesReady = true;
}

void Castle::CreateJoints()
{
    b3WorldId world = o2Physics3D.GetWorldId();

    if (!mHasAnchor)
    {
        b3BodyDef anchorDef = b3DefaultBodyDef();
        mAnchor = b3CreateBody(world, &anchorDef);
        mHasAnchor = true;
    }

    Vec3F origin = GetActor()->transform->GetWorldPosition();

    for (auto& def : mBlueprint.joints)
    {
        Joint joint;
        joint.strength = def.strength;

        bool valid = def.pieceA >= 0 && def.pieceA < mPieces.Count() && mPieces[def.pieceA].ready &&
            def.pieceB < mPieces.Count() && (def.pieceB < 0 || mPieces[def.pieceB].ready);

        if (valid)
        {
            b3BodyId bodyA = mPieces[def.pieceA].body->GetBodyId();
            b3BodyId bodyB = def.pieceB >= 0 ? mPieces[def.pieceB].body->GetBodyId() : mAnchor;
            b3Pos anchor = PhysicsUtils::ToPhysics(origin + def.anchor);

            b3WeldJointDef weld = b3DefaultWeldJointDef();
            weld.base.bodyIdA = bodyA;
            weld.base.bodyIdB = bodyB;
            weld.base.localFrameA.p = b3Body_GetLocalPoint(bodyA, anchor);
            weld.base.localFrameA.q = b3Conjugate(b3Body_GetRotation(bodyA));
            weld.base.localFrameB.p = b3Body_GetLocalPoint(bodyB, anchor);
            weld.base.localFrameB.q = b3Conjugate(b3Body_GetRotation(bodyB));
            weld.base.collideConnected = false;

            joint.id = b3CreateWeldJoint(world, &weld);
            joint.alive = true;
        }

        mJoints.Add(joint);
    }
}

void Castle::ProcessHits()
{
    b3ContactEvents events = PhysicsUtils::GetHits(mLastHitsSignature);
    if (events.hitCount == 0)
        return;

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

void Castle::ProcessJoints()
{
    for (auto& joint : mJoints)
    {
        if (!joint.alive)
            continue;

        if (!b3Joint_IsValid(joint.id))
        {
            joint.alive = false;
            continue;
        }

        b3Vec3 force = b3Joint_GetConstraintForce(joint.id);
        b3Vec3 torque = b3Joint_GetConstraintTorque(joint.id);
        float forceSqr = force.x*force.x + force.y*force.y + force.z*force.z;
        float torqueSqr = torque.x*torque.x + torque.y*torque.y + torque.z*torque.z;

        if (forceSqr > Math::Sqr(jointBreakForce*joint.strength) || torqueSqr > Math::Sqr(jointBreakTorque*joint.strength))
        {
            b3DestroyJoint(joint.id, true);
            joint.alive = false;
        }
    }
}

void Castle::DamagePiece(int index, float amount)
{
    Piece& piece = mPieces[index];
    if (piece.broken)
        return;

    piece.damage += amount;
    if (piece.damage >= piece.strength)
    {
        BreakPiece(index);
        return;
    }

    // A cracked piece darkens
    if (piece.damage > piece.strength*0.45f && piece.def.shape == Shape::Box)
    {
        if (auto mesh = piece.body->GetComponent<MeshPrimitiveComponent>())
            mesh->SetColor(MixColors(piece.color, Color4(40, 36, 34, 255), 0.3f));
    }
}

void Castle::BreakPiece(int index)
{
    if (index < 0 || index >= mPieces.Count())
        return;

    Piece& piece = mPieces[index];
    if (piece.broken || !piece.body)
        return;

    Vec3F position = piece.body->transform->GetWorldPosition();
    Quat rotation = piece.body->transform->GetWorldRotation();
    Vec3F velocity;
    if (piece.ready)
        velocity = PhysicsUtils::VectorToWorld(b3Body_GetLinearVelocity(piece.body->GetBodyId()));

    SpawnDebris(piece, position, rotation, velocity);
    TimedDestroy::Spawn(piece.def.kind == Kind::Brick ? stoneBreakEffect : woodBreakEffect, position);

    if (piece.ready)
        mBodyToPiece.erase(piece.body->GetBodyId().index1);

    PhysicsUtils::DestroyBody(piece.body);
    piece.body = nullptr;
    piece.broken = true;

    CountDestroyed(piece);
}

void Castle::Explode(const Vec3F& center, float radius, float damage, float impulse)
{
    Vector<int> damaged;
    Vector<float> amounts;
    for (int i = 0; i < mPieces.Count(); i++)
    {
        Piece& piece = mPieces[i];
        if (piece.broken || !piece.body)
            continue;

        Vec3F position = piece.body->transform->GetWorldPosition();
        float reach = Math::Max(piece.def.size.x, Math::Max(piece.def.size.y, piece.def.size.z))*0.5f;
        float distance = Math::Max(0.0f, (position - center).Length() - reach);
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

void Castle::SpawnDebris(const Piece& piece, const Vec3F& position, const Quat& rotation, const Vec3F& velocity)
{
    if (piece.def.shape == Shape::Flag)
        return;

    auto prevMode = Actor::GetDefaultCreationMode();
    Actor::SetDefaultCreationMode(ActorCreateMode::InScene);

    Vec3F size = piece.def.size;
    int count = piece.def.kind == Kind::Roof ? 5 : Math::Clamp((int)(piece.weight*1.5f) + 1, 2, 4);
    float speed = velocity.Length();
    Vec3F origin = GetActor()->transform->GetWorldPosition();

    for (int i = 0; i < count && mDebris.Count() < maxDebris; i++)
    {
        Vec3F offset(RandomSigned()*size.x*0.3f, RandomSigned()*size.y*0.3f, RandomSigned()*size.z*0.3f);
        float chunk = Math::Clamp(Math::Min(size.x, Math::Min(size.y, size.z))*Math::Random(0.45f, 0.75f),
                                  unit*0.2f, unit*0.6f);
        Vec3F chunkSize(chunk*Math::Random(0.8f, 1.4f), chunk, chunk*Math::Random(0.7f, 1.1f));

        auto body = MakeBody("debris", position + rotation*offset - origin);
        body->transform->SetRotation(rotation);
        AddBoxMesh(body, chunkSize, piece.color, piece.def.kind == Kind::Brick ? stoneTexture : woodTexture);
        AddBoxCollider(body, chunkSize, PieceDensity(piece.def)*0.5f);

        Debris debris;
        debris.body = body;
        debris.timeLeft = debrisLifetime*Math::Random(0.7f, 1.2f);
        debris.velocity = velocity*0.6f + Vec3F(RandomSigned(), RandomSigned(), Math::Random(0.2f, 1.0f))*(150.0f + speed*0.25f);
        debris.spin = Vec3F(RandomSigned(), RandomSigned(), RandomSigned())*8.0f;
        mDebris.Add(debris);
    }

    Actor::SetDefaultCreationMode(prevMode);
}

void Castle::UpdateDebris(float dt)
{
    for (int i = mDebris.Count() - 1; i >= 0; i--)
    {
        Debris& debris = mDebris[i];

        if (!debris.launched && PhysicsUtils::IsBodyReady(debris.body))
        {
            b3BodyId id = debris.body->GetBodyId();
            PhysicsUtils::SetupShapes(id, PhysicsLayers::Debris, PhysicsLayers::Piece, false);
            b3Body_SetLinearVelocity(id, PhysicsUtils::VectorToPhysics(debris.velocity));
            b3Body_SetAngularVelocity(id, b3Vec3{ debris.spin.x, debris.spin.y, debris.spin.z });
            debris.launched = true;
        }

        debris.timeLeft -= dt;
        if (debris.timeLeft <= 0.0f)
        {
            PhysicsUtils::DestroyBody(debris.body);
            mDebris.RemoveAt(i);
        }
    }
}

void Castle::UpdateScore()
{
    float limitSqr = displacedDistance*displacedDistance;
    for (auto& piece : mPieces)
    {
        if (piece.counted || piece.broken || !piece.body)
            continue;

        Vec3F moved = piece.body->transform->GetPosition() - piece.home;
        if (moved.SqrLength() > limitSqr)
            CountDestroyed(piece);
    }
}

void Castle::CountDestroyed(Piece& piece)
{
    if (piece.counted)
        return;

    piece.counted = true;
    mDestroyedWeight += piece.weight;
}
// --- META ---

DECLARE_CLASS(CastleTheme, CastleTheme);

DECLARE_CLASS(Castle, Castle);
// --- END META ---
