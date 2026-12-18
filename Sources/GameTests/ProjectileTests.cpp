#include <gtest/gtest.h>

#include "Physics/PhysicsUtils.h"
#include "Scene/SceneTestHelpers.h"
#include "Weapons/Projectile.h"
#include "o2/Physics/PhysicsWorld3D.h"
#include "o2/Scene/Physics3D/BoxCollider3D.h"
#include "o2/Scene/Physics3D/RigidBody3D.h"

using namespace o2;

// A lobbed shot turns end over end as it flies: its top rolls forward, along the course, whichever way it is aimed
TEST(Projectile, LobbedShotTumblesForward)
{
    SceneCleanGuard guard;
    ActorCreateMode mode = Actor::GetDefaultCreationMode();
    Actor::SetDefaultCreationMode(ActorCreateMode::InScene);

    Quat heading = Quat::FromAxisAngle(Vec3F(0.0f, 0.0f, 1.0f), 0.7f);
    Vec3F forward = heading*Vec3F(0.0f, 1.0f, 0.0f);

    auto body = mmake<RigidBody3D>();
    body->SetBodyType(RigidBody3D::Type::Dynamic);
    body->transform->SetPosition(Vec3F(0.0f, 0.0f, 500.0f));
    body->transform->SetRotation(heading);
    body->AddComponent<BoxCollider3D>()->SetSize(Vec3F(20.0f, 20.0f, 20.0f));

    auto projectile = body->AddComponent<Projectile>();
    projectile->tumble = 6.0f;
    projectile->spin = 0.0f;
    projectile->Launch(nullptr, forward*1500.0f + Vec3F(0.0f, 0.0f, 900.0f));

    // The body comes a frame after the actor and the launch waits for it
    for (int i = 0; i < 6; i++)
    {
        TickFrame(1.0f/60.0f);
        o2Physics3D.PreUpdate();
        o2Physics3D.Update(1.0f/60.0f);
        o2Physics3D.PostUpdate();
    }

    ASSERT_TRUE(PhysicsUtils::IsBodyActive(body));
    ASSERT_TRUE(projectile->IsFlying());
    // Radians a second: the physics' length scale does not apply
    b3Vec3 angular = b3Body_GetAngularVelocity(body->GetBodyId());
    Vec3F turn(angular.x, angular.y, angular.z);
    Vec3F top = turn.Cross(Vec3F(0.0f, 0.0f, 1.0f));
    EXPECT_NEAR(top.Dot(forward), 6.0f, 0.3f) << "the top goes forward";
    EXPECT_NEAR(turn.Dot(Vec3F(0.0f, 0.0f, 1.0f)), 0.0f, 0.3f) << "no turn about the upright";

    Actor::SetDefaultCreationMode(mode);
}
