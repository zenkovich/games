#include "o2/stdafx.h"
#include "Corrosion.h"

#include "Effects/EffectPool.h"

void Corrosion::Add(const Ref<Castle>& castle, const Vec3F& center, float radius, float damage, float time,
                    const AssetRef<ActorAsset>& fume)
{
    if (!castle || radius <= 0.0f)
        return;

    if (mCastle.Lock() != castle)
        mSpots.Clear();

    mCastle = castle;

    Vector<int> pieces;
    castle->FindPieces(center, radius, pieces);
    for (int piece : pieces)
    {
        float distance = Math::Max(0.0f, (castle->GetPiecePosition(piece) - center).Length());
        float share = Math::Clamp(1.1f - distance/radius, 0.25f, 1.0f);
        float rate = damage*share/Math::Max(time, 0.1f)*(castle->IsPieceMetal(piece) ? metalFactor : 1.0f);

        Spot* spot = nullptr;
        for (auto& existing : mSpots)
        {
            if (existing.piece == piece)
                spot = &existing;
        }

        if (!spot)
        {
            mSpots.Add(Spot());
            spot = &mSpots.Last();
            spot->piece = piece;
            spot->fumeTimer = Math::Random(0.0f, fumeTime);
        }

        spot->rate = Math::Max(spot->rate, rate);
        spot->time = Math::Max(time, spot->time - spot->age);
        spot->age = 0.0f;
        spot->fume = fume;
    }
}

void Corrosion::Update(float dt)
{
    auto castle = mCastle.Lock();
    if (!castle)
    {
        mSpots.Clear();
        return;
    }

    for (int i = mSpots.Count() - 1; i >= 0; i--)
    {
        Spot& spot = mSpots[i];
        if (!castle->IsPieceAlive(spot.piece) || spot.age >= spot.time)
        {
            mSpots.RemoveAt(i);
            continue;
        }

        spot.age += dt;
        castle->TintPiece(spot.piece, tint, Math::Min(maxTint, 0.25f + spot.age/spot.time*maxTint));
        castle->DamagePieceBy(spot.piece, spot.rate*dt);
    }

    // Every eaten piece fumes by itself, the puffs of a frame limited
    int started = 0;
    for (auto& spot : mSpots)
    {
        spot.fumeTimer -= dt;
        if (spot.fumeTimer > 0.0f || started >= fumesPerFrame)
            continue;

        spot.fumeTimer = fumeTime*Math::Random(0.8f, 1.3f);
        EffectPool::Play(spot.fume, castle->GetPiecePosition(spot.piece));
        started++;
    }
}

void Corrosion::Clear()
{
    mSpots.Clear();
}

int Corrosion::GetCount() const
{
    return mSpots.Count();
}
