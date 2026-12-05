#pragma once

#include "box3d/box3d.h"
#include "o2/Config/ProjectConfig.h"
#include "o2/Physics/PhysicsWorld3D.h"
#include "o2/Scene/Physics3D/RigidBody3D.h"
#include "o2/Scene/Scene.h"
#include "o2/Utils/Math/Vector3.h"

using namespace o2;

// Collision categories of the game bodies. The ground and anything untouched keep all the bits
namespace PhysicsLayers
{
    const uint64_t Piece = 2;
    const uint64_t Projectile = 4;
    const uint64_t Debris = 8;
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

    // Takes the body out of the simulation at once; the actor itself goes at the end of the frame
    inline void DestroyBody(const Ref<RigidBody3D>& body)
    {
        if (!body)
            return;

        b3BodyId id = body->GetBodyId();
        if (b3Body_IsValid(id))
            b3Body_Disable(id);

        o2Scene.DestroyActor(body);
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
