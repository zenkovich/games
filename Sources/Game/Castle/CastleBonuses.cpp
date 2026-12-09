#include "o2/stdafx.h"
#include "Castle.h"

#include "Effects/SoundBank.h"
#include "Effects/TornadoFunnel.h"
#include "Weapons/ArcLines.h"
#include "Physics/PhysicsUtils.h"
#include "Render/SceneLighting.h"
#include "o2/Scene/Components/ParticlesEmitterComponent.h"

#include <algorithm>
#include <cmath>

bool Castle::Sabotage(int stage)
{
    if (stage < 0 || stage >= GetStagesCount())
        return false;

    // The stage's structures still standing, the heaviest first: the charges go where they bring down the most
    Vector<int> parts;
    for (int i = 0; i < mParts.Count(); i++)
    {
        const Stage& part = mParts[i];
        if (part.stage == stage && !part.taken && part.standing > 0.0f)
            parts.Add(i);
    }

    if (parts.IsEmpty())
        return false;

    std::sort(parts.begin(), parts.end(), [&](int a, int b) { return mParts[a].standing > mParts[b].standing; });

    // Many small charges one after another: round the structures, each at another place along it and another height,
    // the pauses between them uneven
    int charges = Math::Max(sabotageCharges, 1);
    float delay = sabotageDelay;
    for (int k = 0; k < charges; k++)
    {
        int partIndex = parts[k%parts.Count()];
        const Stage& part = mParts[partIndex];
        int round = k/parts.Count();
        float along = Math::Clamp(0.5f + (round%2 == 0 ? 1.0f : -1.0f)*0.18f*(float)((round + 1)/2) +
                                  Math::Random(-0.1f, 0.1f), 0.1f, 0.9f);
        float height = round%2 == 0 ? sabotageHeight : sabotageHeight*2.2f;
        Vec3F aim(Math::Lerp(part.min.x, part.max.x, along), Math::Lerp(part.min.y, part.max.y, Math::Random(0.3f, 0.7f)),
                  part.min.z + (part.max.z - part.min.z)*height);

        // Laid against the piece standing nearest to that point inside the structure
        int nearest = -1;
        float best = FLT_MAX;
        for (int i = 0; i < mPieces.Count(); i++)
        {
            const Piece& piece = mPieces[i];
            if (!piece.alive || piece.rubble || piece.decor || piece.part != partIndex)
                continue;

            float distance = (piece.position - aim).SqrLength();
            if (distance < best)
            {
                best = distance;
                nearest = i;
            }
        }

        Blast blast;
        blast.position = nearest >= 0 ? mPieces[nearest].position : aim;
        blast.radius = sabotageRadius;
        blast.damage = sabotageDamage;
        blast.impulse = sabotageImpulse;
        blast.ignite = 0.3f;
        blast.delay = delay;
        mBlasts.Add(blast);
        delay += sabotageInterval*Math::Random(0.6f, 1.5f);

        // The charge blinks where it is laid till it goes off
        SceneLighting::AddFlash(blast.position + Vec3F(0.0f, 0.0f, 30.0f), 140.0f, Color4(255, 70, 50, 255), 1.3f,
                                blast.delay, false);
    }

    SoundBank::PlayAt("ignite", mParts[parts[0]].min*0.5f + mParts[parts[0]].max*0.5f);
    return true;
}

bool Castle::SummonTornado(int stage)
{
    if (mTornado.active || stage < 0 || stage >= GetStagesCount())
        return false;

    ClearTornado();
    mTornado.active = true;
    mTornado.stage = stage;
    mTornado.time = 0.0f;
    mTornado.angle = 0.0f;
    mTornado.fading = -1.0f;
    mTornado.centerX = GetStageCenterX(stage);
    mTornado.halfWidth = GetStageWidth(stage)*0.5f;
    mTornado.front = GetStageFront(stage);
    mTornado.back = GetStageBack(stage);

    if (tornadoEffect)
    {
        auto prevMode = Actor::GetDefaultCreationMode();
        Actor::SetDefaultCreationMode(ActorCreateMode::InScene);
        mTornado.view = tornadoEffect->Instantiate();
        Actor::SetDefaultCreationMode(prevMode);
    }

    UpdateTornado(0.0f);
    SoundBank::PlayAt("collapse", mTornado.position, 1.0f, 0.6f);
    return true;
}

bool Castle::IsTornadoActive() const
{
    return mTornado.active;
}

void Castle::ClearTornado()
{
    if (mTornado.view)
        mTornado.view->Destroy();

    if (mTornado.storm > 0.0f)
        SceneLighting::SetStorm(0.0f);

    mTornado = Tornado();
}

void Castle::UpdateTornado(float dt)
{
    if (!mTornado.active && mTornado.fading < 0.0f)
        return;

    // Once it has raged its time the funnel dies down and goes, the storm clears up after it
    if (!mTornado.active)
    {
        if (mTornado.view)
        {
            if (auto funnel = mTornado.view->GetComponentInChildren<TornadoFunnel>())
                funnel->SetStrength(0.0f);
        }

        mTornado.storm = Math::Max(mTornado.storm - dt*0.45f, 0.0f);
        SceneLighting::SetStorm(mTornado.storm*tornadoStorm);
        mTornado.fading += dt;
        if (mTornado.fading > 2.5f)
            ClearTornado();

        return;
    }

    mTornado.time += dt;
    float share = Math::Clamp01(mTornado.time/Math::Max(tornadoTime, 0.1f));

    // Its way: in from the front of the stage, deeper and deeper while it swings from side to side
    float centerX = mTornado.centerX;
    float halfWidth = mTornado.halfWidth;
    float front = mTornado.front;
    float back = mTornado.back;
    float walk = Math::Clamp01(share/0.75f);
    float depth = walk*walk*(3.0f - 2.0f*walk);
    float x = centerX + halfWidth*0.65f*std::sin(Math::PI()*2.2f*share - Math::PI()*0.5f);
    float y = Math::Lerp(front - 80.0f, Math::Max(front, back - 120.0f), depth);
    mTornado.position = Vec3F(x, y, GetGroundHeight(x, y));

    // It grows at the start and weakens at the end; the sky darkens ahead of it
    float strength = Math::Clamp01(mTornado.time/0.7f)*Math::Clamp01((tornadoTime - mTornado.time)/1.0f);
    mTornado.storm = Math::Min(mTornado.storm + dt*0.8f, 1.0f);
    SceneLighting::SetStorm(mTornado.storm*tornadoStorm);

    mTornado.angle += tornadoSpin*dt;
    if (mTornado.view)
    {
        mTornado.view->transform->SetWorldPosition(mTornado.position);
        if (auto funnel = mTornado.view->FindChild("funnel"))
            funnel->transform->SetRotation(Quat::FromAxisAngle(Vec3F(0.0f, 0.0f, 1.0f), mTornado.angle));

        for (auto& emitter : mTornado.view->GetComponentsInChildren<ParticlesEmitterComponent>())
            emitter->SetEmittingCoef(Math::Max(strength, 0.05f));

        if (auto funnel = mTornado.view->GetComponentInChildren<TornadoFunnel>())
        {
            funnel->SetStrength(Math::Max(strength, 0.15f));
            if (dt > 0.0f)
                StrikeTornadoBolts(*funnel, strength, dt);
        }
    }

    if (mTornado.time >= tornadoTime)
    {
        mTornado.active = false;
        mTornado.fading = 0.0f;
        if (mTornado.view)
        {
            for (auto& emitter : mTornado.view->GetComponentsInChildren<ParticlesEmitterComponent>())
                emitter->SetEmittingCoef(0.0f);
        }

        return;
    }

    if (dt <= 0.0f)
        return;

    // The pieces it reaches are whirled around it, drawn in and lifted; from its top they fly out. What still stands
    // is worn down and torn loose by the grip
    float grip = Math::Clamp01(tornadoGrip*dt);
    bool moved = false;
    for (int i = 0; i < mPieces.Count(); i++)
    {
        Piece& piece = mPieces[i];
        if (!piece.alive || piece.rubble || (piece.decor && piece.fixed) || B3_IS_NULL(piece.body) || !b3Body_IsValid(piece.body))
            continue;

        float falloff = 0.0f;
        Vec3F wanted = TornadoWind(piece.position, strength, falloff);
        if (falloff <= 0.0f)
            continue;

        DamagePieceBy(i, tornadoDamage*falloff*dt);
        if (!piece.alive || b3Body_GetType(piece.body) != b3_dynamicBody)
            continue;

        Vec3F velocity = PhysicsUtils::VectorToWorld(b3Body_GetLinearVelocity(piece.body));
        float mass = b3Body_GetMass(piece.body);
        Vec3F change = (wanted - velocity)*grip;
        Vec3F spin = Vec3F(wanted.y, -wanted.x, 0.0f).Normalized();
        b3Body_ApplyLinearImpulseToCenter(piece.body, PhysicsUtils::VectorToPhysics(change*mass), true);
        b3Body_ApplyAngularImpulse(piece.body, b3Vec3{ spin.x*mass*0.03f*falloff, spin.y*mass*0.03f*falloff,
                                                       mass*0.015f*falloff }, true);
        moved = true;
    }

    WhirlTornadoDebris(strength, dt);

    if (moved)
        SceneLighting::MarkShadowsDirty();
}

Vec3F Castle::TornadoWind(const Vec3F& point, float strength, float& falloff) const
{
    falloff = 0.0f;
    Vec3F offset = point - mTornado.position;
    float height = offset.z;
    if (height < -60.0f || height > tornadoHeight*1.15f)
        return Vec3F();

    float lift = Math::Clamp01(height/tornadoHeight);
    float radius = tornadoRadius*(0.8f + 0.9f*lift);
    float distance = std::sqrt(offset.x*offset.x + offset.y*offset.y);
    float reach = radius*1.35f;
    if (distance > reach)
        return Vec3F();

    falloff = strength*Math::Clamp01(1.0f - distance/reach);
    if (falloff <= 0.0f)
        return Vec3F();

    Vec3F inward = distance > 1.0f ? Vec3F(-offset.x/distance, -offset.y/distance, 0.0f) : Vec3F();
    Vec3F around(-inward.y, inward.x, 0.0f);
    Vec3F wanted = around*(tornadoSwirl*falloff) + inward*(tornadoPull*falloff*(1.0f - lift)) +
        Vec3F(0.0f, 0.0f, tornadoLift*falloff*(1.0f - lift*0.75f));
    if (lift > 0.7f)
        wanted += -inward*(tornadoFling*falloff*(lift - 0.7f)/0.3f);

    return wanted;
}

void Castle::WhirlTornadoDebris(float strength, float dt)
{
    // Chips of whatever stands or lies round its foot, torn up and thrown round it
    mTornado.debrisTimer += dt*tornadoDebris*strength;
    while (mTornado.debrisTimer >= 1.0f)
    {
        mTornado.debrisTimer -= 1.0f;
        float angle = Math::Random(0.0f, Math::PI()*2.0f);
        Vec3F out(std::cos(angle), std::sin(angle), 0.0f);
        Vec3F at = mTornado.position + out*(tornadoRadius*Math::Random(0.5f, 1.3f));

        int source = -1;
        float best = 700.0f*700.0f;
        for (int i = 0; i < mPieces.Count(); i += 3)
        {
            const Piece& piece = mPieces[i];
            if (!piece.alive || piece.loose || (piece.decor && piece.fixed))
                continue;

            float distance = Vec2F(piece.position.x - at.x, piece.position.y - at.y).SqrLength();
            if (distance < best)
            {
                best = distance;
                source = i;
            }
        }

        if (source < 0)
            break;

        int index = SpawnDebris(mPieces[source], Vec3F(), 1, Math::Random(0.6f, 1.2f));
        if (index < 0)
            break;

        Vec3F around(-out.y, out.x, 0.0f);
        Vec3F launch = around*(tornadoSwirl*Math::Random(0.5f, 0.8f)) + Vec3F(0.0f, 0.0f, tornadoLift*Math::Random(0.4f, 0.7f));
        b3Body_SetTransform(mDebris[index].body, PhysicsUtils::ToPhysics(at + Vec3F(0.0f, 0.0f, GetGroundHeight(at.x, at.y) - at.z + 25.0f)),
                            b3Quat{ b3Vec3{ 0.0f, 0.0f, 0.0f }, 1.0f });
        b3Body_SetLinearVelocity(mDebris[index].body, PhysicsUtils::VectorToPhysics(launch));
    }

    // Every chip in its reach rides the wind and stays up while it does
    float grip = Math::Clamp01(tornadoGrip*1.6f*dt);
    for (auto& debris : mDebris)
    {
        if (!debris.active || !b3Body_IsValid(debris.body))
            continue;

        Vec3F position = PhysicsUtils::PointToWorld(b3Body_GetPosition(debris.body));
        float falloff = 0.0f;
        Vec3F wanted = TornadoWind(position, strength, falloff);
        if (falloff <= 0.0f)
            continue;

        Vec3F velocity = PhysicsUtils::VectorToWorld(b3Body_GetLinearVelocity(debris.body));
        b3Body_SetLinearVelocity(debris.body, PhysicsUtils::VectorToPhysics(velocity + (wanted - velocity)*grip));
        debris.timeLeft = Math::Max(debris.timeLeft, 0.8f);
    }
}

// Lightnings in the storm cloud over the funnel and out of its base into the stage: a piece struck is damaged and may
// catch fire. Each lights the sky and the land for a moment
void Castle::StrikeTornadoBolts(TornadoFunnel& funnel, float strength, float dt)
{
    auto bolts = mTornado.view->GetComponentInChildren<ArcLines>();
    if (!bolts || strength < 0.3f)
        return;

    mTornado.boltTimer -= dt;
    if (mTornado.boltTimer > 0.0f)
        return;

    mTornado.boltTimer = Math::Random(0.5f, 1.5f)/Math::Max(tornadoBolts, 0.1f);
    bolts->SetEye(SceneLighting::GetViewPoint());

    auto around = [](float radius)
    {
        float angle = Math::Random(0.0f, Math::PI()*2.0f);
        return Vec3F(std::cos(angle), std::sin(angle), 0.0f)*radius;
    };

    Color4 light(175, 190, 255, 255);
    Vec3F cloud = funnel.GetAxisPoint(1.0f);
    float cloudRadius = funnel.GetRadius(1.0f);
    if (Math::Random(0.0f, 1.0f) < 0.4f)
    {
        Vec3F from = cloud + around(cloudRadius*Math::Random(1.2f, 2.4f)) + Vec3F(0.0f, 0.0f, Math::Random(80.0f, 260.0f));
        Vec3F to = cloud + around(cloudRadius*Math::Random(0.6f, 2.0f)) + Vec3F(0.0f, 0.0f, Math::Random(-200.0f, 60.0f));
        bolts->AddArc(from, to, Math::Random(0.3f, 0.45f), 1.4f);
        SceneLighting::AddFlash((from + to)*0.5f, 1800.0f, light, 1.3f, 0.3f, false);
        SceneLighting::AddSkyFlash(0.45f);
        funnel.Flash(0.6f);
        return;
    }

    // Out of the base of the cloud into the piece standing nearest to a random point near the foot, or into the ground
    Vec3F aim = mTornado.position + around(Math::Random(150.0f, 700.0f));
    int target = -1;
    float best = 320.0f*320.0f;
    for (int i = 0; i < mPieces.Count(); i++)
    {
        const Piece& piece = mPieces[i];
        if (!piece.alive || piece.rubble || piece.ashen || (piece.decor && piece.fixed))
            continue;

        Vec3F offset = piece.position - aim;
        offset.z = 0.0f;
        float distance = offset.SqrLength() - piece.position.z*0.5f;
        if (distance < best)
        {
            best = distance;
            target = i;
        }
    }

    Vec3F to = target >= 0 ? mPieces[target].position : Vec3F(aim.x, aim.y, GetGroundHeight(aim.x, aim.y));
    Vec3F from = cloud + around(cloudRadius*Math::Random(1.0f, 2.2f)) + Vec3F(0.0f, 0.0f, Math::Random(120.0f, 300.0f));
    bolts->AddArc(from, to, 0.5f, 2.3f);
    SceneLighting::AddFlash(to + Vec3F(0.0f, 0.0f, 60.0f), 1500.0f, light, 3.6f, 0.4f, false);
    SceneLighting::AddSkyFlash(1.0f);
    funnel.Flash(1.0f);
    SoundBank::PlayAt("thunder", to, 1.0f, Math::Random(0.85f, 1.1f));

    if (target >= 0)
    {
        if (Math::Random(0.0f, 1.0f) < tornadoBoltIgnite && MaterialOf(mPieces[target].material).flammable)
            StartBurning(target);

        DamagePieceBy(target, tornadoBoltDamage);
    }
}
