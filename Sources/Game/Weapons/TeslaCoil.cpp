#include "o2/stdafx.h"
#include "TeslaCoil.h"

#include "Effects/EffectPool.h"
#include "Physics/PhysicsUtils.h"
#include "Render/SceneLighting.h"
#include "Weapons/WeaponMath.h"

bool TeslaCoil::Discharge(const WeaponAim& aim)
{
    auto castle = aim.castle;
    auto bolts = arcs.Get();

    Vec3F direction = aim.target - aim.muzzle;
    float distance = direction.Length();
    direction = distance > 0.001f ? direction*(1.0f/distance) : Vec3F(0.0f, 1.0f, 0.0f);
    float length = Math::Min(reach, distance + 80.0f);

    b3QueryFilter filter = b3DefaultQueryFilter();
    filter.maskBits = PhysicsLayers::All & ~(PhysicsLayers::Projectile | PhysicsLayers::Debris);
    b3RayResult hit = b3World_CastRayClosest(o2Physics3D.GetWorldId(), PhysicsUtils::ToPhysics(aim.muzzle),
                                             PhysicsUtils::VectorToPhysics(direction*length), filter);

    Vec3F point = hit.hit ? PhysicsUtils::PointToWorld(hit.point) : aim.muzzle + direction*length;
    int piece = hit.hit && castle ? castle->FindPiece(b3Shape_GetBody(hit.shapeId)) : -1;

    if (bolts)
    {
        bolts->SetEye(aim.eye);
        bolts->AddArc(aim.muzzle, point, strikeLife, 1.7f);
        bolts->AddArc(aim.muzzle, point, strikeLife*0.7f, 1.0f);
    }

    SceneLighting::AddFlash(point + Vec3F(0.0f, 0.0f, 40.0f), 520.0f, Color4(130, 205, 255, 255), 2.2f, 0.35f);
    EffectPool::Play(sparkEffect, point);
    mLastStruck = 0;

    if (!castle)
        return true;

    if (piece < 0)
    {
        castle->Push(point, joltRadius*1.5f, jolt);
        return true;
    }

    Vector<int> near;
    castle->FindPieces(point, metalRange*3.0f, near);

    Vector<int> pieces;
    Vector<Vec3F> points;
    Vector<int> metal;
    pieces.Add(piece);
    points.Add(castle->GetPiecePosition(piece));
    metal.Add(castle->IsPieceMetal(piece) ? 1 : 0);
    for (int index : near)
    {
        if (index == piece)
            continue;

        pieces.Add(index);
        points.Add(castle->GetPiecePosition(index));
        metal.Add(castle->IsPieceMetal(index) ? 1 : 0);
    }

    float reachScale = GetReachScale();
    auto chain = WeaponMath::BuildArcChain(points, metal, 0, jumpRange*reachScale, metalRange*reachScale,
                                           jumps + upgrade, fork);

    Vector<float> dealt;
    for (int i = 0; i < points.Count(); i++)
        dealt.Add(i == 0 ? damage*GetDamageScale() : 0.0f);

    for (auto& jump : chain)
    {
        dealt[jump.to] = dealt[jump.from]*(metal[jump.from] != 0 ? 1.0f : jumpKeep);
        if (bolts)
            bolts->AddArc(points[jump.from], points[jump.to], strikeLife*Math::Random(0.8f, 1.2f), 0.85f);
    }

    // Breaking a piece adds fragments to the castle: the whole way is laid out before anything breaks
    int sparks = 0;
    for (int i = 0; i < points.Count(); i++)
    {
        if (dealt[i] <= 0.0f)
            continue;

        castle->DamagePieceBy(pieces[i], dealt[i]);
        castle->Push(points[i], joltRadius, jolt);
        mLastStruck++;

        if (i > 0 && sparks < maxSparks)
        {
            sparks++;
            EffectPool::Play(sparkEffect, points[i]);
        }
    }

    SceneLighting::MarkShadowsDirty();
    return true;
}

void TeslaCoil::UpdateWeapon(float dt, const Vec3F& eye)
{
    Weapon::UpdateWeapon(dt, eye);

    auto bolts = arcs.Get();
    auto head = muzzle.Get();
    if (!bolts || !head)
        return;

    bolts->SetEye(eye);

    mCrackle -= dt;
    if (mCrackle > 0.0f)
        return;

    mCrackle = crackleTime*Math::Random(0.5f, 1.5f);
    Vec3F from = head->transform->GetWorldPosition();
    Vec3F away = Vec3F(Math::Random(-1.0f, 1.0f), Math::Random(-1.0f, 1.0f), Math::Random(-0.6f, 1.0f)).Normalized();
    bolts->AddArc(from, from + away*crackleReach*Math::Random(0.6f, 1.2f), 0.12f, 0.45f);
}

int TeslaCoil::GetLastStruck() const
{
    return mLastStruck;
}
// --- META ---

DECLARE_CLASS(TeslaCoil, TeslaCoil);
// --- END META ---
