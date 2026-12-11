#include "o2/stdafx.h"
#include "Castle.h"

#include "Castle/CastleDetail.h"
#include "Physics/PhysicsUtils.h"
#include "o2/Utils/Debug/Debug.h"

#include <cmath>

using namespace CastleDetail;

void Castle::ProcessJoints()
{
    b3JointEvents events = b3World_GetJointEvents(o2Physics3D.GetWorldId());
    for (int i = 0; i < events.count; i++)
    {
        const b3JointEvent& event = events.jointEvents[i];

        int index = (int)(size_t)event.userData - 1;
        if (index < 0 || index >= mJoints.Count())
            continue;

        Joint& joint = mJoints[index];
        if (!joint.alive || joint.id.index1 != event.jointId.index1 || joint.id.generation != event.jointId.generation)
            continue;

        if (!b3Joint_IsValid(joint.id))
        {
            joint.alive = false;
            continue;
        }

        if (joint.kind == JointKind::Bend && !joint.yielded)
        {
            YieldJoint(index);
            continue;
        }

        // A metal joint yields under its torque; only a pull past its force tears it
        if (joint.kind == JointKind::Plastic)
        {
            b3Vec3 force = b3Joint_GetConstraintForce(joint.id);
            float pull = std::sqrt(force.x*force.x + force.y*force.y + force.z*force.z);
            if (pull < joint.force)
            {
                StartFlow(index);
                continue;
            }
        }

        TearJoint(index);
    }
}

void Castle::TearJoint(int index)
{
    Joint& joint = mJoints[index];
    if (!joint.alive)
        return;

    if (b3Joint_IsValid(joint.id))
    {
        if (IsSweeping())
        {
            int a = FindPiece(b3Joint_GetBodyA(joint.id)), b = FindPiece(b3Joint_GetBodyB(joint.id));
            b3Vec3 f = b3Joint_GetConstraintForce(joint.id), t = b3Joint_GetConstraintTorque(joint.id);
            o2Debug.LogStr(String("TORN kind ") + String((int)joint.kind) + " " +
                           (a >= 0 ? MaterialOf(mPieces[a].material).name : String("ground")) +
                           "/" + (b >= 0 ? MaterialOf(mPieces[b].material).name : String("ground")) + " force " +
                           String::Format("%.1f/%.1f torque %.1f/%.1f",
                                          (double)std::sqrt(f.x*f.x + f.y*f.y + f.z*f.z), (double)joint.force,
                                          (double)std::sqrt(t.x*t.x + t.y*t.y + t.z*t.z), (double)joint.torque));
        }

        b3Joint_WakeBodies(joint.id);
        b3DestroyJoint(joint.id, true);
    }

    joint.alive = false;
    joint.flowing = false;
    mTornJoints++;
    mTornTies += joint.kind == JointKind::Tie ? 1 : 0;
    mStats.tornJoints++;
}

void Castle::YieldJoint(int index)
{
    Joint& joint = mJoints[index];
    if (!joint.alive || joint.yielded || !b3Joint_IsValid(joint.id))
        return;

    joint.yielded = true;
    b3WeldJoint_SetAngularHertz(joint.id, bendHertz);
    b3WeldJoint_SetAngularDampingRatio(joint.id, bendDamping);
    b3Joint_SetTorqueThreshold(joint.id, joint.torque*bendBreakFactor);
    b3Joint_SetForceThreshold(joint.id, joint.force);
    b3Joint_WakeBodies(joint.id);
    mStats.bent++;

    int pieces[2] = { FindPiece(b3Joint_GetBodyA(joint.id)), FindPiece(b3Joint_GetBodyB(joint.id)) };
    for (int piece : pieces)
    {
        if (piece >= 0 && mPieces[piece].shade > 0.86f)
            PaintPiece(mPieces[piece], 0.86f);
    }
}

void Castle::BuildSkin(int pieceIndex, int neighbourIndex, int joint, const Vec3F& anchor)
{
    Piece& piece = mPieces[pieceIndex];
    const Piece& neighbour = mPieces[neighbourIndex];
    if (piece.half.SqrLength() <= 0.0f || piece.vertexCount <= 0 || !neighbour.alive)
        return;

    b3WorldTransform own = b3Body_GetTransform(piece.body);
    b3WorldTransform other = b3Body_GetTransform(neighbour.body);
    Rotation ownRotation(own.q);
    Rotation otherRotation(other.q);
    Vec3F ownOrigin = PhysicsUtils::PointToWorld(own.p);
    Vec3F otherOrigin = PhysicsUtils::PointToWorld(other.p);

    // Only the segments of one member in a row: their ends meet at the joint
    if (piece.along < 0 || neighbour.along < 0)
        return;

    const Vec3F& half = piece.half;
    int axis = piece.along;
    Vec3F ownAxis = ownRotation*AxisVector(axis);
    Vec3F otherAxis = otherRotation*AxisVector(neighbour.along);
    if (Math::Abs(ownAxis.Dot(otherAxis)) < 0.95f)
        return;

    Vec3F localAnchor = ownRotation.Inverse(anchor - ownOrigin);
    float end = At(localAnchor, axis) >= 0.0f ? At(half, axis) : -At(half, axis);
    float section = Math::Max(At(half, (axis + 1)%3), At(half, (axis + 2)%3));
    float blend = Math::Min(section*1.6f, At(half, axis)*0.9f);
    if (blend <= 0.0f || Math::Abs(At(localAnchor, axis) - end) > section*0.5f + 1.0f)
        return;

    for (int i = 0; i < piece.vertexCount; i++)
    {
        const PieceVertex& vertex = mVertices[(size_t)(piece.sourceVertex + i)];
        float distance = Math::Abs(At(vertex.position, axis) - end);
        if (distance >= blend)
            continue;

        SkinVertex skin;
        skin.owner = pieceIndex;
        skin.vertex = i;
        skin.neighbour = neighbourIndex;
        skin.joint = joint;
        skin.position = otherRotation.Inverse(ownOrigin + ownRotation*vertex.position - otherOrigin);
        skin.normal = otherRotation.Inverse(ownRotation*vertex.normal);
        skin.weight = 0.5f*(1.0f - distance/blend);
        mSkin.push_back(skin);
    }
}

void Castle::ApplySkin(const Piece& piece, Vertex* vertices)
{
    int last = -1;
    Rotation rotation;
    Vec3F origin;

    for (int i = 0; i < piece.skinCount; i++)
    {
        const SkinVertex& skin = mSkin[(size_t)(piece.skinFirst + i)];
        if (skin.joint < 0 || !mJoints[skin.joint].alive || !mPieces[skin.neighbour].alive)
            continue;

        if (skin.neighbour != last)
        {
            b3WorldTransform transform = b3Body_GetTransform(mPieces[skin.neighbour].body);
            rotation = Rotation(transform.q);
            origin = PhysicsUtils::PointToWorld(transform.p);
            last = skin.neighbour;
        }

        Vertex& vertex = vertices[skin.vertex];
        Vec3F target = origin + rotation*skin.position;
        Vec3F normal = rotation*skin.normal;
        float w = skin.weight;

        vertex.x += (target.x - vertex.x)*w;
        vertex.y += (target.y - vertex.y)*w;
        vertex.z += (target.z - vertex.z)*w;

        Vec3F blended = Vec3F(vertex.nx, vertex.ny, vertex.nz)*(1.0f - w) + normal*w;
        float length = blended.Length();
        if (length > 1e-4f)
        {
            vertex.nx = blended.x/length;
            vertex.ny = blended.y/length;
            vertex.nz = blended.z/length;
        }
    }
}

void Castle::StartFlow(int index)
{
    Joint& joint = mJoints[index];
    if (!joint.alive || joint.flowing || joint.kind != JointKind::Plastic || !b3Joint_IsValid(joint.id))
        return;

    joint.flowing = true;
    joint.still = 0.0f;
    b3WeldJoint_SetAngularHertz(joint.id, plasticHertz);
    b3WeldJoint_SetAngularDampingRatio(joint.id, plasticDamping);
    b3Joint_SetTorqueThreshold(joint.id, FLT_MAX);
    b3Joint_WakeBodies(joint.id);
    mFlowing.Add(index);
    mStats.bent++;
}

void Castle::UpdatePlastic(float dt)
{
    if (mFlowing.IsEmpty())
        return;

    float blend = 1.0f - std::exp(-plasticFlow*dt);
    for (int k = mFlowing.Count() - 1; k >= 0; k--)
    {
        int index = mFlowing[k];
        Joint& joint = mJoints[index];
        if (!joint.alive || !joint.flowing || !b3Joint_IsValid(joint.id))
        {
            joint.flowing = false;
            mFlowing.RemoveAt(k);
            continue;
        }

        b3BodyId bodyA = b3Joint_GetBodyA(joint.id);
        b3BodyId bodyB = b3Joint_GetBodyB(joint.id);
        b3Transform frameA = b3Joint_GetLocalFrameA(joint.id);
        b3Transform frameB = b3Joint_GetLocalFrameB(joint.id);

        b3Quat target = b3InvMulQuat(b3Body_GetRotation(bodyB), b3MulQuat(b3Body_GetRotation(bodyA), frameA.q));
        float alignment = target.v.x*frameB.q.v.x + target.v.y*frameB.q.v.y + target.v.z*frameB.q.v.z +
                          target.s*frameB.q.s;
        if (alignment < 0.0f)
            target = b3NegateQuat(target);

        b3Vec3 anchor = b3Body_GetLocalPoint(bodyB, b3Body_GetWorldPoint(bodyA, frameA.p));

        frameB.q = b3NLerp(frameB.q, target, blend);
        frameB.p = b3Vec3{ frameB.p.x + (anchor.x - frameB.p.x)*blend, frameB.p.y + (anchor.y - frameB.p.y)*blend,
                           frameB.p.z + (anchor.z - frameB.p.z)*blend };

        float rest = Math::Abs(joint.rest.v.x*frameB.q.v.x + joint.rest.v.y*frameB.q.v.y + joint.rest.v.z*frameB.q.v.z +
                               joint.rest.s*frameB.q.s);
        joint.bent = 2.0f*std::acos(Math::Min(1.0f, rest));

        // A member bent hard is wrecked: it counts as destroyed though it hangs on
        if (joint.bent > wreckedBend*Math::PI()/180.0f)
        {
            int pieces[2] = { FindPiece(bodyA), FindPiece(bodyB) };
            for (int piece : pieces)
            {
                if (piece >= 0)
                    CountDestroyed(mPieces[piece]);
            }
        }

        if (joint.bent > joint.maxBend)
        {
            TearJoint(index);
            mFlowing.RemoveAt(k);
            continue;
        }

        b3Vec3 spinA = b3Body_GetAngularVelocity(bodyA);
        b3Vec3 spinB = b3Body_GetAngularVelocity(bodyB);
        b3Vec3 relative = b3Vec3{ spinA.x - spinB.x, spinA.y - spinB.y, spinA.z - spinB.z };
        float speed = std::sqrt(relative.x*relative.x + relative.y*relative.y + relative.z*relative.z);
        joint.still = speed < plasticRest ? joint.still + dt : 0.0f;

        if (joint.still >= plasticSettle)
        {
            frameB.q = target;
            frameB.p = anchor;
            b3WeldJoint_SetAngularHertz(joint.id, 0.0f);
            joint.torque *= plasticHarden;
            b3Joint_SetTorqueThreshold(joint.id, joint.torque);
            joint.flowing = false;
            mBentJoints += joint.bent > 0.05f ? 1 : 0;
            mFlowing.RemoveAt(k);
        }

        b3Joint_SetLocalFrameB(joint.id, frameB);
    }
}
