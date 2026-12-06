#include "o2/stdafx.h"
#include <gtest/gtest.h>

#include "Camera/SlowMotion.h"
#include "Camera/ViewDirector.h"
#include "UI/UiFactory.h"
#include "o2/Integration.h"
#include "o2/Scene/CameraActor.h"
#include "o2/Scene/Scene.h"
#include "o2/Scene/UI/Widget.h"
#include "Scene/SceneTestHelpers.h"

#include <cmath>

using namespace o2;

namespace
{
	// The speed eases by the real time: frames of a sixtieth of a second
	void Settle(float target)
	{
		for (int i = 0; i < 600 && std::abs(SlowMotion::GetScale() - target) > 0.0005f; i++)
			SlowMotion::Step(1.0f/60.0f);

		SlowMotion::Step(1.0f/60.0f);
	}

	// Every test leaves the game at the normal speed
	struct SlowMotionGuard
	{
		~SlowMotionGuard()
		{
			SlowMotion::Reset();
			Settle(1.0f);
			Integration::forcedFrameDeltaTime = 0.0f;
		}
	};

}

TEST(SlowMotion, TheSlowestRequestWinsAndShortensTheFixedStep)
{
	SlowMotionGuard guard;
	int normalFixed = o2Integration.fixedFPS;

	SlowMotion::Set("a", 0.5f);
	SlowMotion::Set("b", 0.25f);
	Settle(0.25f);

	EXPECT_NEAR(SlowMotion::GetScale(), 0.25f, 0.01f);
	EXPECT_GT(Integration::forcedFrameDeltaTime, 0.0f);
	EXPECT_EQ(o2Integration.fixedFPS, normalFixed*4);

	SlowMotion::Set("b", 1.0f);
	Settle(0.5f);
	EXPECT_NEAR(SlowMotion::GetScale(), 0.5f, 0.01f);

	SlowMotion::Reset();
	Settle(1.0f);
	EXPECT_FLOAT_EQ(SlowMotion::GetScale(), 1.0f);
	EXPECT_EQ(Integration::forcedFrameDeltaTime, 0.0f);
	EXPECT_EQ(o2Integration.fixedFPS, normalFixed);
}

TEST(SlowMotion, PauseKeepsTheFixedStepBounded)
{
	SlowMotionGuard guard;
	int normalFixed = o2Integration.fixedFPS;

	SlowMotion::Set("pause", 0.001f);
	Settle(0.001f);

	EXPECT_LT(SlowMotion::GetScale(), 0.01f);
	EXPECT_LE(o2Integration.fixedFPS, normalFixed*12);
}

TEST(ViewDirector, ProjectsPointsByTheCameraView)
{
	SceneCleanGuard sceneGuard;

	auto camera = mmake<CameraActor>();
	camera->SetPerspective(Math::Deg2rad(60.0f), 1.0f, 10000.0f);
	auto director = camera->AddComponent<ViewDirector>();
	TickFrame();

	// The camera looks along its -Z
	EXPECT_NEAR(director->ProjectX(0.0f, 0.0f, -1000.0f, 0.5f), 0.0f, 1e-4f);
	EXPECT_NEAR(director->ProjectY(0.0f, 0.0f, -1000.0f, 0.5f), 0.0f, 1e-4f);

	float tangent = std::tan(Math::Deg2rad(30.0f));
	EXPECT_NEAR(director->ProjectX(100.0f, 0.0f, -1000.0f, 0.5f), 0.1f/(tangent*0.5f), 1e-3f);
	EXPECT_NEAR(director->ProjectY(0.0f, 100.0f, -1000.0f, 0.5f), 0.1f/tangent, 1e-3f);
}

TEST(ViewDirector, ShowTurnsAroundThePivotAndComesBackToTheScenePose)
{
	SceneCleanGuard sceneGuard;
	SlowMotionGuard slowGuard;

	auto parent = mmake<Actor>(ActorCreateMode::InScene);
	parent->transform->SetPosition(Vec3F(0.0f, -1000.0f, 300.0f));
	auto camera = mmake<CameraActor>();
	parent->AddChild(camera);
	Quat rest = Quat::FromAxisAngle(Vec3F(1.0f, 0.0f, 0.0f), Math::Deg2rad(90.0f));
	camera->transform->SetRotation(rest);

	auto director = camera->AddComponent<ViewDirector>();
	director->SetPivot(0.0f, 0.0f, 0.0f);
	TickFrame();
	Vec3F start = camera->transform->GetWorldPosition();

	director->PlayShow(1.0f, 60.0f, 0.3f, 10.0f, 0.5f);
	TickFrames(20, 0.016f);
	EXPECT_TRUE(director->IsShowPlaying());
	Vec3F during = camera->transform->GetWorldPosition();
	EXPECT_GT((during - start).Length(), 50.0f);

	// The distance to the pivot shrinks by the share at most
	EXPECT_LT(during.Length(), start.Length() + 1.0f);

	for (int i = 0; i < 400 && director->IsShowPlaying(); i++)
		TickFrame(0.016f);

	TickFrame();
	EXPECT_FALSE(director->IsShowPlaying());
	EXPECT_NEAR((camera->transform->GetWorldPosition() - start).Length(), 0.0f, 0.5f);
	Quat back = camera->transform->GetRotation();
	EXPECT_NEAR(std::abs(back.x*rest.x + back.y*rest.y + back.z*rest.z + back.w*rest.w), 1.0f, 1e-3f);
}

TEST(UiFactory, MakesAnEnabledNamedCopyUnderTheParent)
{
	SceneCleanGuard sceneGuard;

	auto root = mmake<Widget>(ActorCreateMode::InScene);
	auto holder = mmake<Widget>();
	auto list = mmake<Widget>();
	root->AddChild(holder);
	root->AddChild(list);

	auto templ = mmake<Widget>();
	templ->SetName("card");
	auto child = mmake<Widget>();
	child->SetName("title");
	templ->AddChild(child);
	holder->AddChild(templ);
	templ->SetEnabled(false);

	auto factory = root->AddComponent<UiFactory>();
	auto copy = factory->Make(templ, list, "card 7");

	ASSERT_TRUE(copy);
	EXPECT_EQ(copy->GetName(), "card 7");
	EXPECT_TRUE(copy->IsEnabled());
	EXPECT_EQ(copy->GetParent().Lock(), list);
	ASSERT_EQ(copy->GetChildren().Count(), 1);
	EXPECT_EQ(copy->GetChildren()[0]->GetName(), "title");
	EXPECT_FALSE(templ->IsEnabled());
	EXPECT_EQ(list->GetChildren().Count(), 1);
}
