#include "o2/stdafx.h"
#include "WeaponMath.h"

#include <algorithm>
#include <cmath>

namespace WeaponMath
{
    Vector<int> AssignTeeth(const Vector<ToothCandidate>& candidates, int teeth)
    {
        Vector<int> result;
        for (int i = 0; i < teeth; i++)
            result.Add(-1);

        std::vector<ToothCandidate> sorted(candidates.begin(), candidates.end());
        std::stable_sort(sorted.begin(), sorted.end(),
                         [](const ToothCandidate& a, const ToothCandidate& b) { return a.distance < b.distance; });

        Vector<int> taken;
        for (auto& candidate : sorted)
        {
            if (candidate.tooth < 0 || candidate.tooth >= teeth || result[candidate.tooth] >= 0 ||
                taken.Contains(candidate.piece))
            {
                continue;
            }

            result[candidate.tooth] = candidate.piece;
            taken.Add(candidate.piece);
        }

        for (auto& candidate : sorted)
        {
            if (candidate.tooth >= 0 && candidate.tooth < teeth && result[candidate.tooth] < 0)
                result[candidate.tooth] = candidate.piece;
        }

        return result;
    }

    Vector<ArcJump> BuildArcChain(const Vector<Vec3F>& points, const Vector<int>& metal, int start, float range,
                                  float metalRange, int jumps, int fork)
    {
        Vector<ArcJump> result;
        if (start < 0 || start >= points.Count())
            return result;

        std::vector<char> reached((size_t)points.Count(), 0);
        reached[(size_t)start] = 1;

        Vector<int> queue;
        queue.Add(start);
        for (int head = 0; head < queue.Count() && result.Count() < jumps; head++)
        {
            int from = queue[head];
            bool conductor = from < metal.Count() && metal[from] != 0;
            float reach = conductor ? metalRange : range;
            int forks = conductor ? fork + 1 : fork;

            for (int k = 0; k < forks && result.Count() < jumps; k++)
            {
                int nearest = -1;
                float best = reach*reach;
                for (int i = 0; i < points.Count(); i++)
                {
                    if (reached[(size_t)i])
                        continue;

                    float distance = (points[i] - points[from]).SqrLength();
                    if (distance <= best)
                    {
                        best = distance;
                        nearest = i;
                    }
                }

                if (nearest < 0)
                    break;

                reached[(size_t)nearest] = 1;
                queue.Add(nearest);

                ArcJump jump;
                jump.from = from;
                jump.to = nearest;
                result.Add(jump);
            }
        }

        return result;
    }

    Vec3F PickMiss(const Vec3F& muzzle, const Vec3F& target, float error, float around, float away)
    {
        if (error <= 0.0f)
            return Vec3F();

        Vec3F way = (target - muzzle).Normalized();
        Vec3F side = Math::Abs(way.z) < 0.95f ? way.Cross(Vec3F(0.0f, 0.0f, 1.0f)).Normalized() :
                                                Vec3F(1.0f, 0.0f, 0.0f);
        Vec3F up = side.Cross(way);
        float angle = around*Math::PI()*2.0f;
        return (side*std::cos(angle) + up*std::sin(angle))*(error*std::sqrt(Math::Clamp01(away)));
    }

    float ReachSpeed(float distance, float height, float gravity)
    {
        float reachSqr = gravity*(height + std::sqrt(height*height + distance*distance));
        return std::sqrt(Math::Max(reachSqr, 0.0f))*1.03f;
    }

    Vec3F BackdropPoint(const Vec3F& origin, const Vec3F& direction, const Vec3F& muzzle, float backY, float ahead)
    {
        float planeY = Math::Max(backY, muzzle.y + ahead);

        // A ray along the plane or away from it would cross it at infinity or behind: it is bent to cross it steeply
        Vec3F ray = direction;
        ray.y = Math::Max(ray.y, 0.1f);
        float distance = Math::Max(planeY - origin.y, 0.0f)/ray.y;
        return KeepAhead(muzzle, origin + ray*distance, ahead);
    }

    Vec3F KeepAhead(const Vec3F& muzzle, const Vec3F& target, float ahead)
    {
        return Vec3F(target.x, Math::Max(target.y, muzzle.y + ahead), target.z);
    }

    float MarkRadius(float error, float spreadDegrees, float distance, float minimum)
    {
        float scatter = spreadDegrees > 0.0f ? distance*std::tan(Math::Deg2rad(Math::Min(spreadDegrees, 60.0f))) : 0.0f;
        return Math::Max(Math::Max(error, 0.0f) + scatter, minimum);
    }

    void SplitChainShot(const Vec3F& muzzle, const Vec3F& velocity, float spacing, float spread, float spin,
                        Vec3F& positionA, Vec3F& velocityA, Vec3F& positionB, Vec3F& velocityB)
    {
        Vec3F forward = velocity.Normalized();
        if (forward.SqrLength() < 0.5f)
            forward = Vec3F(0.0f, 1.0f, 0.0f);

        Vec3F side = forward.Cross(Vec3F(0.0f, 0.0f, 1.0f));
        if (side.SqrLength() < 0.0001f)
            side = Vec3F(1.0f, 0.0f, 0.0f);

        side = side.Normalized();
        Vec3F flat = Vec3F(0.0f, 0.0f, 1.0f).Cross(side).Normalized();

        positionA = muzzle - side*(spacing*0.5f);
        positionB = muzzle + side*(spacing*0.5f);
        velocityA = velocity - side*spread + flat*spin;
        velocityB = velocity + side*spread - flat*spin;
    }

    int TakeStreamShots(float rate, float spin, float dt, float& carry)
    {
        carry += Math::Max(0.0f, rate*spin*dt);
        int shots = (int)carry;
        carry -= (float)shots;
        return shots;
    }

    b3DistanceJointDef MakeRope(b3BodyId a, b3BodyId b, float length)
    {
        b3DistanceJointDef rope = b3DefaultDistanceJointDef();
        rope.base.bodyIdA = a;
        rope.base.bodyIdB = b;
        rope.base.collideConnected = false;
        rope.length = length;
        rope.enableSpring = true;
        rope.hertz = 0.0f;
        rope.enableLimit = true;
        rope.minLength = 0.0f;
        rope.maxLength = length;
        return rope;
    }

    void ChaseView(const Vec3F& position, const Vec3F& velocity, float back, float up, float ahead, Vec3F& eye,
                   Vec3F& lookAt)
    {
        Vec3F forward = velocity.Normalized();
        if (forward.SqrLength() < 0.5f)
            forward = Vec3F(0.0f, 1.0f, 0.0f);

        eye = position - forward*back + Vec3F(0.0f, 0.0f, up);
        lookAt = position + forward*ahead;
    }
}
