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

namespace
{
    const int kBurnLevels = 200;     // Burn levels kept in the vertex alpha: 255 is fresh wood, 55 burnt out
}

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
        SceneLighting::AddFlash(blast.position + Vec3F(0.0f, 0.0f, 80.0f), blast.radius*2.6f,
                                Color4(255, 168, 80, 255), 1.8f, 0.5f);
        SceneLighting::AddScorch(blast.position, blast.radius*0.8f);
        mDamageStage = blast.stage;
        Explode(blast.position, blast.radius, blast.damage, blast.impulse);
        if (blast.ignite > 0.0f)
            Ignite(blast.position, blast.radius*blast.ignite);
        mDamageStage = -1;
        SceneLighting::MarkShadowsDirty();
    }
}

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

        // The piece shader turns wood to char and coal by level; without it the piece shows the char tile
        if (shaded)
            SetBurnLevel(piece, Math::RoundToInt(
                (1.0f - Math::Clamp01(piece.burnLeft/Math::Max(piece.burnTotal, 0.1f)))*kBurnLevels));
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

void Castle::UpdateFireViews()
{
    if (!fireEffect)
        return;

    int assigned = 0;
    for (auto& fire : mFires)
    {
        if (fire.piece >= 0 &&
            (fire.piece >= mPieces.Count() || !mPieces[fire.piece].alive || !mPieces[fire.piece].burning))
            FadeFireView(fire);

        if (fire.piece >= 0)
            assigned++;
    }

    int wanted = Math::Min(mBurning.Count(), maxFires);
    for (int i = mFires.Count() - 1; i >= 0 && assigned > wanted; i--)
    {
        if (mFires[i].piece >= 0)
        {
            FadeFireView(mFires[i]);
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

        // An idle view first; a dying one only when there are as many views as flames shown at most
        FireView* free = nullptr;
        for (auto& fire : mFires)
        {
            if (fire.piece < 0 && (!fire.fading || (!free && mFires.Count() >= maxFires)))
            {
                free = &fire;
                if (!fire.fading)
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

        StartFireView(*free, best);
        assigned++;
    }

    float budget = (Math::Max(fireBudget, 1.0f) - 1.0f)*(float)Math::Max(maxFires, 1);
    for (auto& fire : mFires)
    {
        if (fire.fading)
        {
            bool alive = false;
            for (auto& emitter : fire.emitters)
                alive = alive || emitter->IsAliveParticles();

            if (!alive)
            {
                fire.fading = false;
                fire.actor->SetEnabled(false);
            }

            continue;
        }

        if (fire.piece < 0)
        {
            if (fire.actor->IsEnabled())
                fire.actor->SetEnabled(false);

            continue;
        }

        const Piece& piece = mPieces[fire.piece];
        Vec3F half = piece.half.SqrLength() > 0.0f ? piece.half : Vec3F(piece.reach, piece.reach, piece.reach)*0.6f;
        int axis = half.x >= half.y && half.x >= half.z ? 0 : (half.y >= half.z ? 1 : 2);
        float length = half.Get(axis)*2.0f;
        float scale = Math::Clamp(length/Math::Max(fireSpan, 1.0f), 1.0f, Math::Max(fireMaxScale, 1.0f));
        scale = Math::Min(scale, 1.0f + Math::Max(budget, 0.0f));
        budget -= scale - 1.0f;

        Rotation rotation(b3Body_GetRotation(piece.body));
        Vec3F axes[3] = { rotation*Vec3F(1.0f, 0.0f, 0.0f), rotation*Vec3F(0.0f, 1.0f, 0.0f),
                          rotation*Vec3F(0.0f, 0.0f, 1.0f) };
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

void Castle::StartFireView(FireView& fire, int piece)
{
    for (auto& emitter : fire.emitters)
    {
        emitter->KillAllParticles();
        emitter->Play();
    }

    fire.piece = piece;
    fire.fading = false;
    fire.actor->transform->SetWorldPosition(mPieces[piece].position);
    if (!fire.actor->IsEnabled())
        fire.actor->SetEnabled(true);

    // An emitter takes its actor's basis when the transform updates: updated now, the piece's basis set after it stays
    fire.actor->UpdateTransform();
}

void Castle::FadeFireView(FireView& fire)
{
    fire.piece = -1;
    fire.fading = fire.actor->IsEnabled();
    for (auto& emitter : fire.emitters)
        emitter->Stop();
}

void Castle::RaiseDust(int piece, const Vec3F& point, float speed)
{
    if (piece < 0 || mPieces[piece].reach < unit*0.7f || mTime - mLastDust < dustInterval ||
        mEffectsThisFrame >= breakEffectsPerFrame ||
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
        SoundBank::PlayAt(wood ? "wood_rustle" : "stone_rustle", mDebrisSpot,
                          Math::Clamp(0.35f + total*0.12f, 0.35f, 1.0f));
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

int Castle::GetFiresShown() const
{
    int count = 0;
    for (auto& fire : mFires)
        count += fire.actor->IsEnabled() ? 1 : 0;

    return count;
}

void Castle::GetFlameParticles(Vector<Vec3F>& points) const
{
    for (auto& fire : mFires)
    {
        if (!fire.actor->IsEnabled())
            continue;

        for (auto& emitter : fire.emitters)
        {
            for (auto& particle : emitter->GetParticles())
            {
                if (particle.alive)
                    points.Add(particle.position);
            }
        }
    }
}

bool Castle::IsBurnShaded() const
{
    return SceneLighting::GetPieceMaterial() != nullptr;
}

void Castle::SetBurnLevel(Piece& piece, int level)
{
    level = Math::Clamp(level, 0, kBurnLevels);
    if (level == piece.burnLevel)
        return;

    piece.burnLevel = level;
    UInt alpha = (UInt)(255 - level) << 24;
    Vertex* skin = piece.skinMeshOffset >= 0 && mSkinMesh ? mSkinMesh->GetVertices<Vertex>() + piece.skinMeshOffset
                                                          : nullptr;
    for (int i = 0; i < piece.vertexCount; i++)
    {
        PieceVertex& source = mVertices[(size_t)(piece.sourceVertex + i)];
        source.color = (source.color & 0x00FFFFFFu) | alpha;
        if (skin)
            skin[i].color = (skin[i].color & 0x00FFFFFFu) | alpha;
    }

    WritePaletteLook((int)(&piece - mPieces.Data()));
}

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

void Castle::UpdateBurnMaterial()
{
    RectF strip = SceneLighting::GetTextureRect(texture);
    int charTile = materials.Count() > M::Timber && materials[M::Timber].charTile >= 0 ? materials[M::Timber].charTile
                                                                                       : 10;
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
        b3Body_ApplyAngularImpulse(piece.body,
                                   PhysicsUtils::VectorToPhysics(RandomVector()*0.002f*b3Body_GetMass(piece.body)),
                                   true);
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
            b3Body_ApplyForceToCenter(piece.body,
                                      PhysicsUtils::VectorToPhysics(axis*(material.thrust*mass*piece.thrust)), true);
            b3Body_ApplyTorque(piece.body,
                               b3Vec3{ std::sin(mTime*7.0f)*mass*0.05f, std::cos(mTime*5.0f)*mass*0.05f, mass*0.02f },
                               true);
        }

        // Puffs out of the valve
        if ((int)(before/0.12f) != (int)(piece.vent/0.12f) && mEffectsThisFrame < breakEffectsPerFrame)
        {
            mEffectsThisFrame++;
            EffectPool::Play(ventEffect, piece.position - axis*(piece.reach*0.8f));
        }
    }
}
