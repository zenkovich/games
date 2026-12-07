#pragma once

#include "box3d/box3d.h"
#include "o2/Config/ProjectConfig.h"
#include "o2/Physics/PhysicsWorld3D.h"
#include "o2/Physics/Box3DConvert.h"
#include "o2/Scene/Physics3D/RigidBody3D.h"
#include "o2/Utils/Math/Vector3.h"

using namespace o2;

// Collision categories of the game bodies. The ground and anything untouched keep all the bits
namespace PhysicsLayers
{
    const uint64_t Piece = 2;
    const uint64_t Projectile = 4;
    const uint64_t Debris = 8;
    const uint64_t Wreck = 16; // Frozen rubble of the taken stages: the pieces lie on it, the shots fly through
    const uint64_t All = UINT64_MAX;
}

// Helpers over the raw Box3D world the engine's RigidBody3D actors live in
namespace PhysicsUtils
{
    inline float Scale()
    {
        return o2Config.physics3D.scale;
    }

    inline b3Pos ToPhysics(const Vec3F& world)
    {
        float inv = 1.0f/Scale();
        b3Pos result;
        result.x = world.x*inv;
        result.y = world.y*inv;
        result.z = world.z*inv;
        return result;
    }

    inline Vec3F PointToWorld(const b3Pos& point)
    {
        float scale = Scale();
        return Vec3F((float)point.x*scale, (float)point.y*scale, (float)point.z*scale);
    }

    inline Vec3F VectorToWorld(const b3Vec3& vector)
    {
        float scale = Scale();
        return Vec3F(vector.x*scale, vector.y*scale, vector.z*scale);
    }

    inline b3Vec3 VectorToPhysics(const Vec3F& world)
    {
        float inv = 1.0f/Scale();
        return b3Vec3{ world.x*inv, world.y*inv, world.z*inv };
    }

    // The engine creates the Box3D body after the actor got into the scene
    inline bool IsBodyReady(const Ref<RigidBody3D>& body)
    {
        return body && b3Body_IsValid(body->GetBodyId());
    }

    // Takes the body out of the game without destroying it. Destroying a rigid body actor in a scene
    // of hundreds of bodies costs the engine hundreds of milliseconds - a second at the worst, which
    // is a frozen frame per broken brick. A switched off body costs nothing and comes back as a
    // new piece, a chip or a shot
    inline void RetireBody(const Ref<RigidBody3D>& body)
    {
        if (body)
            body->SetEnabled(false);
    }

    // Returns true when the body is simulated: created by the engine and switched on
    inline bool IsBodyActive(const Ref<RigidBody3D>& body)
    {
        return IsBodyReady(body) && b3Body_IsEnabled(body->GetBodyId());
    }

    // Brings a retired body back at the world pose, at rest
    inline void ReviveBody(const Ref<RigidBody3D>& body, const Vec3F& position, const Quat& rotation)
    {
        body->SetEnabled(true);
        body->transform->SetWorldPosition(position);
        body->transform->SetRotation(rotation);

        b3BodyId id = body->GetBodyId();
        if (b3Body_IsValid(id))
        {
            b3Body_SetTransform(id, ToPhysics(position), ToBox3D(rotation));
            b3Body_SetLinearVelocity(id, b3Vec3{ 0.0f, 0.0f, 0.0f });
            b3Body_SetAngularVelocity(id, b3Vec3{ 0.0f, 0.0f, 0.0f });
        }
    }

    inline void SetupShapes(b3BodyId body, uint64_t category, uint64_t mask, bool hitEvents)
    {
        b3ShapeId shapes[8];
        int count = b3Body_GetShapes(body, shapes, 8);
        for (int i = 0; i < count; i++)
        {
            b3Filter filter = b3Shape_GetFilter(shapes[i]);
            filter.categoryBits = category;
            filter.maskBits = mask;
            b3Shape_SetFilter(shapes[i], filter, false);
            b3Shape_EnableHitEvents(shapes[i], hitEvents);
        }
    }

    // Box3D prepares a joint with its second body awake: a static body goes first
    inline void OrderWeldBodies(b3WeldJointDef& weld)
    {
        if (b3Body_GetType(weld.base.bodyIdB) != b3_staticBody || b3Body_GetType(weld.base.bodyIdA) == b3_staticBody)
            return;

        std::swap(weld.base.bodyIdA, weld.base.bodyIdB);
        std::swap(weld.base.localFrameA, weld.base.localFrameB);
    }

    // Hit events of the last physics step; the signature tells a new step from the one already seen
    inline b3ContactEvents GetHits(UInt64& signature)
    {
        b3ContactEvents events = b3World_GetContactEvents(o2Physics3D.GetWorldId());

        UInt64 hash = (UInt64)events.hitCount*1099511628211ull;
        for (int i = 0; i < events.hitCount; i++)
        {
            const b3ContactHitEvent& hit = events.hitEvents[i];
            UInt bits = 0;
            memcpy(&bits, &hit.approachSpeed, sizeof(bits));
            hash = (hash ^ (UInt64)hit.shapeIdA.index1)*1099511628211ull;
            hash = (hash ^ (UInt64)hit.shapeIdB.index1)*1099511628211ull;
            hash = (hash ^ (UInt64)bits)*1099511628211ull;
        }

        if (hash == signature)
            events.hitCount = 0;

        signature = hash;
        return events;
    }
}
