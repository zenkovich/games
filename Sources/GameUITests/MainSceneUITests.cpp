#include "o2/stdafx.h"
#include <gtest/gtest.h>

#include "RotatorComponent.h"
#include "o2/Assets/Assets.h"
#include "o2/Render/Render.h"
#include "o2/Scene/Actor.h"
#include "o2/Scene/CameraActor.h"
#include "o2/Scene/Components/ImageComponent.h"
#include "o2/Scene/Components/LightComponent.h"
#include "o2/Scene/Components/MeshPrimitiveComponent.h"
#include "o2/Scene/Components/ScriptableComponent.h"
#include "o2/Scene/Scene.h"
#include "o2/Utils/Bitmap/Bitmap.h"
#include "o2/Utils/FileSystem/FileSystem.h"
#include "o2/Utils/Test/AppTestDriver.h"

using namespace o2;

namespace
{
	const String kScreenshotsDir = "TestScreenshots/";

	int CountDistinctColors(const Ref<Bitmap>& bitmap)
	{
		if (!bitmap)
			return 0;

		Vector<UInt32> seen;
		const UInt32* pixels = reinterpret_cast<const UInt32*>(bitmap->GetData());
		Vec2I size = bitmap->GetSize();
		for (int y = 0; y < size.y; y += 16)
		{
			for (int x = 0; x < size.x; x += 16)
			{
				UInt32 color = pixels[y*size.x + x];
				if (!seen.Contains(color))
					seen.Add(color);
			}
		}

		return seen.Count();
	}
}

class MainSceneUI: public ::testing::Test
{
protected:
	void SetUp() override
	{
		o2Scene.Load(o2Assets.GetBuiltAssetsPath() + String("Main.scn"));
		AppTestDriver::PumpFrames(5); // settle transforms and prime the cameras
	}

	void TearDown() override
	{
		o2Scene.Clear(true);
		o2Scene.UpdateDestroyingEntities();
		AppTestDriver::PumpFrames(2);
	}
};

TEST_F(MainSceneUI, LoadsBothCameras)
{
	Vector<Ref<CameraActor>> cameras;
	for (auto& weakCamera : o2Scene.GetCameras())
	{
		if (auto camera = weakCamera.Lock())
			cameras.Add(camera);
	}

	ASSERT_EQ(cameras.Count(), 2);
	EXPECT_TRUE(cameras.FindOrDefault([](auto& x) { return x->GetName() == "camera 3d"; }));
	EXPECT_TRUE(cameras.FindOrDefault([](auto& x) { return x->GetName() == "ui camera"; }));
}

TEST_F(MainSceneUI, HasTheBattleWorld)
{
	for (auto name : { "ground", "castle", "player/battery", "player/view/camera rig/camera 3d", "sun" })
		EXPECT_TRUE(o2Scene.FindActor(name)) << name;

	auto castle = o2Scene.FindActor("castle");
	ASSERT_TRUE(castle);
	EXPECT_TRUE(castle->GetComponent("Castle"));

	auto battery = o2Scene.FindActor("player/battery");
	ASSERT_TRUE(battery);
	EXPECT_TRUE(battery->GetComponent("WeaponController"));

	auto camera = o2Scene.FindActor("player/view/camera rig/camera 3d");
	ASSERT_TRUE(camera);
	EXPECT_TRUE(camera->GetComponent("ViewDirector"));
}

TEST_F(MainSceneUI, HasTheScreens)
{
	auto hud = o2Scene.FindActor("ui camera/hud");
	ASSERT_TRUE(hud);
	EXPECT_TRUE(hud->GetComponent<ScriptableComponent>());
	EXPECT_TRUE(hud->GetComponent("UiFactory"));

	for (auto path : { "ui camera/hud/battle/top/pause", "ui camera/hud/battle/weapons",
	                   "ui camera/hud/result/buttons/next", "ui camera/hud/pause/window/resume",
	                   "ui camera/hud/menu/list/content/campaign", "ui camera/hud/menu/bottom/play",
	                   "ui camera/hud/templates/card", "ui camera/hud/templates/weapon" })
		EXPECT_TRUE(o2Scene.FindActor(path)) << path;

	EXPECT_TRUE(o2Scene.FindActor("ui camera/list area"));
	EXPECT_TRUE(o2Scene.FindActor("ui camera/strip area"));
}

// The composed frame shows the deferred 3D scene with the 2D overlay on top
TEST_F(MainSceneUI, SceneRendersNonEmptyFrame)
{
	Ref<Bitmap> bitmap = AppTestDriver::TakeScreenshot();
	ASSERT_TRUE(bitmap);
	EXPECT_GT(CountDistinctColors(bitmap), 8) << "the lit 3D scene with 2D overlay is far from a blank frame";

	o2FileSystem.FolderCreate(kScreenshotsDir, true);
	EXPECT_TRUE(AppTestDriver::SaveScreenshot(kScreenshotsDir + "main_scene.png"));
}
