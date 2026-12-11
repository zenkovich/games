#include "o2/stdafx.h"
#include "Castle.h"

#include "Castle/CastleDetail.h"
#include "Effects/EffectPool.h"
#include "Effects/SoundBank.h"
#include "Physics/PhysicsUtils.h"
#include "Render/SceneLighting.h"
#include "o2/Integration.h"

#include <algorithm>
#include <cmath>

using namespace CastleDetail;

void Castle::OpenChest(const Piece& piece)
{
    Loot loot;
    loot.coins = piece.loot;
    loot.position = piece.position;
    mLoot.Add(loot);

    mLootLeft = Math::Max(0, mLootLeft - piece.loot);
    mChestsLeft = Math::Max(0, mChestsLeft - 1);
    if (piece.stage >= 0 && piece.stage < mStageChestsLeft.Count())
        mStageChestsLeft[piece.stage] = Math::Max(0, mStageChestsLeft[piece.stage] - 1);

    EffectPool::Play(lootEffect, piece.position);
    SceneLighting::AddFlash(piece.position + Vec3F(0.0f, 0.0f, 40.0f), 380.0f, Color4(255, 214, 90, 255), 1.5f, 0.45f);
    SpawnCoins(piece.position, Math::Clamp(3 + piece.loot/6, 4, coinsShown));
}

void Castle::SpawnCoins(const Vec3F& position, int count)
{
    // The gold of the straps of the chest tile
    CastleGeometry::Look look = LookOfPiece(M::Chest, MaterialOf(M::Chest).tile);
    RectF chest = look.tile;
    look.tile = SubTile(chest, 0.17f, 0.27f);
    look.tile.bottom = Math::Lerp(chest.bottom, chest.top, 0.3f);
    look.tile.top = Math::Lerp(chest.bottom, chest.top, 0.45f);
    look.rim = 1.5f;
    look.rimShade = 0.72f;
    look.rimLean = 0.6f;

    for (int i = 0; i < count; i++)
    {
        int index = TakeDebris();
        if (index < 0)
        {
            float oldest = 1e9f;
            for (int k = 0; k < mDebris.Count(); k++)
            {
                if (mDebris[k].active && mDebris[k].timeLeft < oldest)
                {
                    oldest = mDebris[k].timeLeft;
                    index = k;
                }
            }

            if (index < 0)
                break;
        }

        Debris& debris = mDebris[index];
        if (!debris.active)
            mActiveDebris++;

        debris.active = true;
        debris.timeLeft = Math::Random(1.6f, 2.4f);

        Vec3F half(12.0f, 12.0f, 3.0f);
        Color4 color = CastleGeometry::Shade(coinColor, Math::Random(0.9f, 1.12f));
        std::vector<UInt> indexes;
        debris.vertices.clear();
        CastleGeometry::AddBox(debris.vertices, indexes, half*-1.0f, half, color, look);

        float angle = Math::Random(0.0f, Math::PI()*2.0f);
        Vec3F launch = Vec3F(std::cos(angle), std::sin(angle), 0.0f)*Math::Random(110.0f, 260.0f) +
            Vec3F(0.0f, 0.0f, Math::Random(420.0f, 640.0f));

        b3Body_Enable(debris.body);
        b3Body_SetTransform(debris.body,
                            PhysicsUtils::ToPhysics(position + RandomVector()*12.0f + Vec3F(0.0f, 0.0f, 20.0f)),
                            b3Quat{ b3Vec3{ 0.0f, 0.0f, 0.0f }, 1.0f });
        b3Body_SetLinearVelocity(debris.body, PhysicsUtils::VectorToPhysics(launch));
        b3Body_SetAngularVelocity(debris.body,
                                  b3Vec3{ RandomSigned()*14.0f, RandomSigned()*14.0f, RandomSigned()*6.0f });
    }
}

String Castle::TakeLootEvents()
{
    Vector<int> coins;
    Vector<Vec3F> positions;
    Vector<Vec3F> views;
    for (auto& loot : mLoot)
    {
        coins.Add(loot.coins);
        positions.Add(loot.position);
        views.Add(ViewPoint(loot.position));
    }

    mLoot.Clear();
    return LootJson(coins, positions, views);
}

String Castle::LootJson(const Vector<int>& coins, const Vector<Vec3F>& positions, const Vector<Vec3F>& views)
{
    String json = "[";
    for (int i = 0; i < coins.Count() && i < positions.Count(); i++)
    {
        if (i > 0)
            json += ",";

        Vec3F view = i < views.Count() ? views[i] : Vec3F();
        json += String::Format("{\"coins\":%d,\"x\":%.1f,\"y\":%.1f,\"z\":%.1f,\"vx\":%.3f,\"vy\":%.3f}", coins[i],
                               (double)positions[i].x, (double)positions[i].y, (double)positions[i].z,
                               (double)view.x, (double)view.y);
    }

    return json + "]";
}

String Castle::GetChests() const
{
    Vector<int> coins;
    Vector<Vec3F> positions;
    Vector<Vec3F> views;
    for (auto& piece : mPieces)
    {
        if (!piece.alive || piece.loot <= 0)
            continue;

        coins.Add(piece.loot);
        positions.Add(piece.position);
        views.Add(ViewPoint(piece.position));
    }

    return LootJson(coins, positions, views);
}

String Castle::PickTarget(int stage) const
{
    float total = 0.0f;
    for (auto& piece : mPieces)
    {
        if (piece.alive && !piece.counted && !piece.fixed && piece.stage == stage)
            total += piece.weight;
    }

    if (total <= 0.0f)
        return "{}";

    float roll = Math::Random(0.0f, total);
    for (auto& piece : mPieces)
    {
        if (!piece.alive || piece.counted || piece.fixed || piece.stage != stage)
            continue;

        roll -= piece.weight;
        if (roll > 0.0f)
            continue;

        Vec3F view = ViewPoint(piece.position);
        return String::Format("{\"x\":%.1f,\"y\":%.1f,\"z\":%.1f,\"vx\":%.3f,\"vy\":%.3f}", (double)piece.position.x,
                              (double)piece.position.y, (double)piece.position.z, (double)view.x, (double)view.y);
    }

    return "{}";
}

String Castle::PickSpot(int stage, const String& what, int index) const
{
    Vector<int> found;
    for (int i = 0; i < mPieces.Count(); i++)
    {
        const Piece& piece = mPieces[i];
        if (!piece.alive || piece.counted || piece.decor || piece.rubble || piece.collapse >= 0.0f ||
            piece.stage != stage)
            continue;

        const CastleMaterialInfo& material = MaterialOf(piece.material);
        bool bomb = material.explosionRadius > 0.0f;
        bool ball = i < mBlueprint.pieces.Count() && mBlueprint.pieces[i].shape == Shape::Ball;
        bool take = false;
        if (what == "bomb")
            take = bomb && !piece.fixed;
        else if (what == "crate")
            take = piece.material == M::Powder;
        else if (what == "chest" || what == "rich")
            take = piece.loot > 0;
        else if (what == "button")
            take = piece.trigger >= 0;
        else if (what == "ball")
            take = ball && (piece.home - piece.position).Length() < 120.0f;
        else if (what == "wood")
            take = material.flammable && !bomb && piece.loot <= 0 && !piece.fixed;
        else if (what == "timber")
            take = piece.material == M::Timber && !piece.fixed;
        else
            take = !piece.fixed && piece.weight > 0.0f && !bomb && piece.loot <= 0;

        if (take)
            found.Add(i);
    }

    if (found.IsEmpty())
        return "{}";

    std::stable_sort(found.begin(), found.end(), [&](int a, int b)
    {
        const Piece& pa = mPieces[a];
        const Piece& pb = mPieces[b];
        if (what == "rich" && pa.loot != pb.loot)
            return pa.loot > pb.loot;
        if (what == "front")
            return pa.position.y < pb.position.y;
        if (what == "low")
            return pa.position.z < pb.position.z;
        return pa.position.x < pb.position.x;
    });

    int pick = ((index%found.Count()) + found.Count())%found.Count();
    Vec3F position = mPieces[found[pick]].position;
    Vec3F view = ViewPoint(position);
    return String::Format("{\"x\":%.1f,\"y\":%.1f,\"z\":%.1f,\"vx\":%.3f,\"vy\":%.3f,\"count\":%d}", (double)position.x,
                          (double)position.y, (double)position.z, (double)view.x, (double)view.y, found.Count());
}

String Castle::PickWeakSpot(int stage) const
{
    auto point = [&](const Vec3F& position)
    {
        Vec3F view = ViewPoint(position);
        return String::Format("{\"x\":%.1f,\"y\":%.1f,\"z\":%.1f,\"vx\":%.3f,\"vy\":%.3f}", (double)position.x,
                              (double)position.y, (double)position.z, (double)view.x, (double)view.y);
    };

    auto usable = [&](const Piece& piece)
    {
        return piece.alive && !piece.counted && !piece.fixed && !piece.decor && !piece.rubble &&
            piece.collapse < 0.0f && piece.stage == stage;
    };

    Vector<int> kegs;
    for (int i = 0; i < mPieces.Count(); i++)
    {
        if (usable(mPieces[i]) && MaterialOf(mPieces[i].material).explosionRadius > 0.0f)
            kegs.Add(i);
    }

    if (!kegs.IsEmpty() && Math::Random(0.0f, 1.0f) < 0.5f)
        return point(mPieces[kegs[Math::Min((int)Math::Random(0.0f, (float)kegs.Count()), kegs.Count() - 1)]].position);

    int weakest = -1;
    float least = 2.0f;
    for (int i = 0; i < mParts.Count(); i++)
    {
        const Stage& part = mParts[i];
        if (part.stage != stage || part.total <= 0.0f)
            continue;

        float share = part.destroyed/part.total;
        if (share < least)
        {
            least = share;
            weakest = i;
        }
    }

    if (weakest < 0)
        return PickTarget(stage);

    const Stage& part = mParts[weakest];
    float middle = (part.zoneMin.y + part.zoneMax.y)*0.5f;
    float height = Math::Max(part.max.z - part.min.z, 1.0f);
    float total = 0.0f;
    Vector<float> chances;
    for (int i = 0; i < mPieces.Count(); i++)
    {
        const Piece& piece = mPieces[i];
        float chance = 0.0f;
        if (usable(piece) && piece.part == weakest)
        {
            float t = (piece.position.z - part.min.z)/height;
            chance = piece.weight*(piece.position.y < middle ? 2.0f : 0.4f)*(t > 0.1f && t < 0.45f ? 3.0f : 0.5f);
        }

        chances.Add(chance);
        total += chance;
    }

    if (total <= 0.0f)
        return PickTarget(stage);

    float roll = Math::Random(0.0f, total);
    for (int i = 0; i < mPieces.Count(); i++)
    {
        roll -= chances[i];
        if (roll <= 0.0f && chances[i] > 0.0f)
            return point(mPieces[i].position);
    }

    return PickTarget(stage);
}

int Castle::GetLootLeft() const
{
    return mLootLeft;
}

int Castle::GetChestsLeft() const
{
    return mChestsLeft;
}

int Castle::GetStageChests(int stage) const
{
    return stage >= 0 && stage < mStageChests.Count() ? mStageChests[stage] : 0;
}

int Castle::GetStageChestsLeft(int stage) const
{
    return stage >= 0 && stage < mStageChestsLeft.Count() ? mStageChestsLeft[stage] : 0;
}

void Castle::FireTrigger(int index)
{
    Piece& button = mPieces[index];
    int target = button.trigger;
    button.trigger = -1;
    if (target < 0 || target >= mPieces.Count() || !mPieces[target].alive)
        return;

    // A console's button lights up; the wall of a hut that sets off its own crate stays as it is
    if (button.fixed)
        PaintPiece(button, Math::Min(button.shade, 0.6f));
    if (button.fixed && !Integration::IsHeadless())
    {
        SceneLighting::AddFlash(button.position + Vec3F(0.0f, 0.0f, 30.0f), 260.0f, Color4(255, 80, 60, 255), 1.2f,
                                0.35f);
        SoundBank::PlayAt("metal", button.position, 1.0f, 1.4f);
    }

    Piece& piece = mPieces[target];
    if (MaterialOf(piece.material).thrust > 0.0f)
        StartVent(target);
    else if (!LightFuse(target))
    {
        // A field of a board that opens its chest breaks out with it: the hit that set it off finishes it
        if (piece.loot > 0)
            button.strength = 0.0f;

        BreakPiece(target);
    }
}
