#include "o2/stdafx.h"
#include <gtest/gtest.h>

#include "Camera/CameraMath.h"
#include "Camera/SlowMotion.h"
#include "Camera/ViewDirector.h"
#include "UI/UiFactory.h"
#include "o2/Integration.h"
#include "o2/Scene/CameraActor.h"
#include "Physics/PhysicsUtils.h"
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
			SlowMotion::SetFixedDelta(0.0f);
			SlowMotion::Reset();
			Settle(1.0f);
			Integration::forcedFrameDeltaTime = 0.0f;
		}
	};

	// The way of the camera frame by frame: how far it went, its largest step and the largest change of a step
	struct Track
	{
		Vector<Vec3F> points;

		float MaxStep() const
		{
			float result = 0.0f;
			for (int i = 1; i < points.Count(); i++)
				result = std::max(result, (points[i] - points[i - 1]).Length());

			return result;
		}

		float MaxStepChange() const
		{
			float result = 0.0f;
			for (int i = 2; i < points.Count(); i++)
				result = std::max(result, ((points[i] - points[i - 1]) - (points[i - 1] - points[i - 2])).Length());

			return result;
		}

		float FirstStep() const { return points.Count() > 1 ? (points[1] - points[0]).Length() : 0.0f; }
		float LastStep() const { return points.Count() > 1 ? (points.Last() - points[points.Count() - 2]).Length() : 0.0f; }
	};

	struct Rig
	{
		Ref<Actor> parent;
		Ref<CameraActor> camera;
		Ref<ViewDirector> director;
		Quat rest;
	};

	// A camera behind and above its parent looking along +Y, as the battery's one
	Rig MakeRig()
	{
		Rig rig;
		rig.parent = mmake<Actor>(ActorCreateMode::InScene);
		rig.parent->transform->SetPosition(Vec3F(0.0f, -2500.0f, 0.0f));
		rig.camera = mmake<CameraActor>();
		rig.camera->SetPerspective(Math::Deg2rad(64.0f), 10.0f, 30000.0f);
		rig.parent->AddChild(rig.camera);
		rig.camera->transform->SetPosition(Vec3F(0.0f, -1050.0f, 340.0f));
		rig.rest = Quat::FromAxisAngle(Vec3F(1.0f, 0.0f, 0.0f), Math::Deg2rad(86.0f));
		rig.camera->transform->SetRotation(rig.rest);
		rig.director = rig.camera->AddComponent<ViewDirector>();
		rig.director->SetPivot(0.0f, 0.0f, 200.0f);
		rig.director->SetSite(0.0f, 600.0f, 0.0f, 1400.0f, 1600.0f, 700.0f);
		SlowMotion::SetFixedDelta(1.0f/60.0f);
		TickFrame();
		return rig;
	}

	float Angle(const Quat& a, const Quat& b)
	{
		return 2.0f*std::acos(std::min(1.0f, std::abs(a.x*b.x + a.y*b.y + a.z*b.z + a.w*b.w)));
	}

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

// A recording's fixed delta lasts every frame at the normal speed too, not only the slowed ones
TEST(SlowMotion, AFixedDeltaHoldsTheNormalSpeedFrames)
{
	SlowMotionGuard guard;
	SlowMotion::SetFixedDelta(1.0f/30.0f);
	Settle(1.0f);
	EXPECT_FLOAT_EQ(Integration::forcedFrameDeltaTime, 1.0f/30.0f);

	SlowMotion::SetFixedDelta(0.0f);
	Settle(1.0f);
	EXPECT_EQ(Integration::forcedFrameDeltaTime, 0.0f);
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

TEST(CameraMath, PathsPassTheirKeysAndStandStillAtTheEnds)
{
	EXPECT_FLOAT_EQ(CameraMath::SmootherStep(0.0f), 0.0f);
	EXPECT_FLOAT_EQ(CameraMath::SmootherStep(1.0f), 1.0f);
	EXPECT_NEAR(CameraMath::SmootherStep(0.5f), 0.5f, 1e-5f);
	EXPECT_NEAR(CameraMath::Bump(0.5f), 1.0f, 1e-5f);
	EXPECT_NEAR(CameraMath::Bump(0.0f), 0.0f, 1e-5f);

	CameraMath::Key keys[4];
	float times[4] = { 0.0f, 0.3f, 0.7f, 1.0f };
	float values[4] = { 0.0f, 10.0f, -5.0f, 2.0f };
	for (int i = 0; i < 4; i++)
	{
		keys[i].time = times[i];
		keys[i].values[0] = values[i];
	}

	float out = 0.0f;
	for (int i = 0; i < 4; i++)
	{
		CameraMath::EvaluatePath(keys, 4, times[i], &out, 1);
		EXPECT_NEAR(out, values[i], 1e-4f);
	}

	// No speed at the ends: a tiny step from an end barely moves
	float a = 0.0f, b = 0.0f;
	CameraMath::EvaluatePath(keys, 4, 0.001f, &a, 1);
	CameraMath::EvaluatePath(keys, 4, 0.999f, &b, 1);
	EXPECT_LT(std::abs(a - values[0]), 0.01f);
	EXPECT_LT(std::abs(b - values[3]), 0.01f);
}

TEST(CameraMath, SpringReachesTheTargetWithoutOvershoot)
{
	Vec3F value, speed;
	Vec3F target(1000.0f, 0.0f, 0.0f);
	float last = 0.0f;
	for (int i = 0; i < 120; i++)
	{
		CameraMath::SmoothDamp(value, speed, target, 0.2f, 1.0f/60.0f);
		EXPECT_GE(value.x, last - 1e-3f);
		EXPECT_LE(value.x, 1000.0f + 1e-3f);
		last = value.x;
	}

	EXPECT_NEAR(value.x, 1000.0f, 1.0f);
}

TEST(ViewDirector, FlyInSweepsFromHighAboveTheSiteAndLandsSmoothlyInTheRestPose)
{
	SceneCleanGuard sceneGuard;
	SlowMotionGuard slowGuard;

	Rig rig = MakeRig();
	Vec3F rest = rig.camera->transform->GetWorldPosition();

	rig.director->PlayFlyIn(2.0f, 1.25f, 30.0f, 110.0f);
	Track track;
	float highest = -1e9f;
	for (int i = 0; i < 200 && rig.director->IsShowPlaying(); i++)
	{
		TickFrame(1.0f/60.0f);
		Vec3F at = rig.camera->transform->GetWorldPosition();
		track.points.Add(at);
		highest = std::max(highest, at.z);
	}

	EXPECT_FALSE(rig.director->IsShowPlaying());
	ASSERT_GT(track.points.Count(), 100);

	// It starts far from the battery, over the castle, and comes down to the rest pose
	EXPECT_GT((track.points[0] - rest).Length(), 1500.0f);
	EXPECT_GT(highest, 700.0f + 400.0f);
	TickFrames(30, 1.0f/60.0f);
	EXPECT_NEAR((rig.camera->transform->GetWorldPosition() - rest).Length(), 0.0f, 0.5f);
	EXPECT_LT(Angle(rig.camera->transform->GetRotation(), rig.rest), 0.002f);

	// No jumps: it starts and ends at a crawl and its steps change gently
	float maxStep = track.MaxStep();
	EXPECT_LT(track.FirstStep(), maxStep*0.25f);
	EXPECT_LT(track.LastStep(), maxStep*0.1f);
	EXPECT_LT(track.MaxStepChange(), maxStep*0.2f);
}

TEST(ViewDirector, TravelRisesOverTheWayAndSettlesAtTheNewPlace)
{
	SceneCleanGuard sceneGuard;
	SlowMotionGuard slowGuard;

	Rig rig = MakeRig();
	Vec3F from = rig.parent->transform->GetPosition();
	Vec3F to = from + Vec3F(600.0f, 2000.0f, 0.0f);
	Vec3F restOffset = rig.camera->transform->GetWorldPosition() - from;

	const float seconds = 2.0f;
	rig.director->PlayTravel(seconds, 500.0f, 600.0f, 1500.0f, 200.0f);
	Track track;
	float lift = 0.0f;
	int frames = (int)(seconds*60.0f);
	for (int i = 1; i <= frames + 2; i++)
	{
		float k = std::min(1.0f, (float)i/(float)frames);
		Vec3F at = Math::Lerp(from, to, CameraMath::SmootherStep(k));
		rig.parent->transform->SetPosition(at);
		TickFrame(1.0f/60.0f);
		Vec3F eye = rig.camera->transform->GetWorldPosition();
		track.points.Add(eye);
		lift = std::max(lift, eye.z - (at + restOffset).z);
	}

	EXPECT_GT(lift, 400.0f);
	TickFrames(30, 1.0f/60.0f);
	EXPECT_FALSE(rig.director->IsShowPlaying());
	EXPECT_NEAR((rig.camera->transform->GetWorldPosition() - (to + restOffset)).Length(), 0.0f, 0.5f);
	EXPECT_LT(track.MaxStepChange(), track.MaxStep()*0.2f);
}

TEST(ViewDirector, EveryShowStartsAndEndsWithoutAJump)
{
	SceneCleanGuard sceneGuard;
	SlowMotionGuard slowGuard;

	Rig rig = MakeRig();
	Vec3F rest = rig.camera->transform->GetWorldPosition();

	for (int show = 0; show < 3; show++)
	{
		rig.director->PlayShow(2.0f, 60.0f, 0.3f, 12.0f, 0.5f);
		Track track;
		track.points.Add(rest);
		for (int i = 0; i < 200 && rig.director->IsShowPlaying(); i++)
		{
			TickFrame(1.0f/60.0f);
			track.points.Add(rig.camera->transform->GetWorldPosition());
		}

		EXPECT_FALSE(rig.director->IsShowPlaying());
		float maxStep = track.MaxStep();
		EXPECT_GT(maxStep, 3.0f) << "show " << show;
		EXPECT_LT(track.FirstStep(), maxStep*0.15f) << "show " << show;
		EXPECT_LT(track.LastStep(), maxStep*0.1f) << "show " << show;
		EXPECT_LT(track.MaxStepChange(), maxStep*0.25f) << "show " << show;

		TickFrames(30, 1.0f/60.0f);
		EXPECT_NEAR((rig.camera->transform->GetWorldPosition() - rest).Length(), 0.0f, 0.5f) << "show " << show;
		EXPECT_LT(Angle(rig.camera->transform->GetRotation(), rig.rest), 0.002f) << "show " << show;
		EXPECT_NEAR(SlowMotion::GetScale(), 1.0f, 0.02f);
	}
}

TEST(ViewDirector, RisesOverAWallBetweenItAndTheStageAndComesBack)
{
	SceneCleanGuard sceneGuard;
	SlowMotionGuard slowGuard;

	Rig rig = MakeRig();
	Vec3F rest = rig.camera->transform->GetWorldPosition();

	// A tall wall halfway between the camera and the pivot
	float toPhysics = 1.0f/PhysicsUtils::Scale();
	b3BodyDef bodyDef = b3DefaultBodyDef();
	bodyDef.type = b3_staticBody;
	Vec3F middle = (rest + Vec3F(0.0f, 0.0f, 200.0f))*0.5f;
	bodyDef.position = PhysicsUtils::ToPhysics(Vec3F(middle.x, middle.y, 250.0f));
	b3BodyId wall = b3CreateBody(o2Physics3D.GetWorldId(), &bodyDef);
	b3BoxHull hull = b3MakeBoxHull(600.0f*toPhysics, 40.0f*toPhysics, 250.0f*toPhysics);
	b3ShapeDef shapeDef = b3DefaultShapeDef();
	b3CreateHullShape(wall, &shapeDef, &hull.base);

	Track track;
	for (int i = 0; i < 90; i++)
	{
		TickFrame(1.0f/60.0f);
		track.points.Add(rig.camera->transform->GetWorldPosition());
	}

	EXPECT_GT(rig.camera->transform->GetWorldPosition().z, rest.z + 150.0f);
	EXPECT_LT(track.MaxStepChange(), 6.0f);

	b3DestroyBody(wall);
	TickFrames(120, 1.0f/60.0f);
	EXPECT_NEAR((rig.camera->transform->GetWorldPosition() - rest).Length(), 0.0f, 0.5f);
	EXPECT_LT(Angle(rig.camera->transform->GetRotation(), rig.rest), 0.002f);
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

// A tap hurries a flight of the camera to its end within the hurry time; a second tap skips the rest
TEST(ViewDirector, TapsHurryAndSkipTheFlights)
{
	SceneCleanGuard sceneGuard;
	SlowMotionGuard slowGuard;

	Rig rig = MakeRig();
	rig.director->PlayFlyIn(4.0f, 1.25f, 30.0f, 110.0f);
	TickFrames(30, 1.0f/60.0f);
	rig.director->Hurry();
	EXPECT_TRUE(rig.director->IsHurried());
	int frames = 0;
	for (; frames < 240 && rig.director->IsShowPlaying(); frames++)
		TickFrame(1.0f/60.0f);

	EXPECT_LT(frames, 60) << "hurried: the rest in about the hurry time";

	rig.director->PlayShow(3.0f, 30.0f, 0.3f, 12.0f, 0.3f);
	TickFrames(10, 1.0f/60.0f);
	rig.director->Hurry();
	rig.director->Hurry();
	EXPECT_FALSE(rig.director->IsShowPlaying()) << "the second tap skips it";
	EXPECT_NEAR(SlowMotion::GetScale(), 1.0f, 1e-4f) << "the speed of the game is back";

	rig.director->Hurry();
	EXPECT_FALSE(rig.director->IsHurried()) << "nothing to hurry";
}
