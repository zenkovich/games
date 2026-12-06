#include "o2/stdafx.h"
#include <gtest/gtest.h>

#include "o2/Application/Application.h"
#include "o2/Assets/Assets.h"
#include "o2/Render/Render.h"
#include "o2/Scene/Components/ScriptableComponent.h"
#include "o2/Scene/Scene.h"
#include "o2/Scripts/ScriptEngine.h"
#include "o2/Utils/Debug/Debug.h"
#include "o2/Utils/FileSystem/FileSystem.h"
#include "o2/Utils/Test/AppTestDriver.h"

#include <cstdlib>
#include <fstream>
#include <sstream>

using namespace o2;

// Plays a scenario over the battle scene and saves frames: the script is a file named by CC_SCENARIO, one command a
// line - level N, js <code> (the GameFlow instance is `flow`), wait S, frames N, press/move/drag X Y (screen pixels
// from the center, y up), release, snap NAME. Frames go to CC_SHOTS (default TestScreenshots/scenario). Skipped
// without CC_SCENARIO, so the ordinary runs leave it out
class CastleScenarioUI: public ::testing::Test
{
protected:
	void TearDown() override
	{
		o2Scene.Clear(true);
		o2Scene.UpdateDestroyingEntities();
		AppTestDriver::PumpFrames(2);
	}
};

TEST_F(CastleScenarioUI, Play)
{
	const char* scenarioPath = getenv("CC_SCENARIO");
	if (!scenarioPath || !*scenarioPath)
		GTEST_SKIP() << "CC_SCENARIO is not set";

	std::ifstream scenario(scenarioPath);
	ASSERT_TRUE(scenario.good()) << scenarioPath;

	const char* shotsEnv = getenv("CC_SHOTS");
	String shots = shotsEnv && *shotsEnv ? String(shotsEnv) : String("TestScreenshots/scenario");
	if (!shots.EndsWith("/"))
		shots += "/";

	o2FileSystem.FolderCreate(shots, true);

	Vec2I windowSize(450, 975);
	if (const char* size = getenv("CC_WINDOW"))
	{
		int w = 0, h = 0;
		if (sscanf(size, "%dx%d", &w, &h) == 2)
			windowSize = Vec2I(w, h);
	}

	o2Application.SetWindowSize(windowSize);
	AppTestDriver::PumpFrames(3);

	o2Scene.Load(o2Assets.GetBuiltAssetsPath() + String("Main.scn"));
	AppTestDriver::PumpFrames(5);

	auto game = o2Scene.FindActor("game");
	ASSERT_TRUE(game);
	auto script = game->GetComponent<ScriptableComponent>();
	ASSERT_TRUE(script);
	o2Scripts.GetGlobal().SetProperty("flow", script->GetInstance());

	std::string line;
	int lineNumber = 0;
	while (std::getline(scenario, line))
	{
		lineNumber++;
		std::istringstream words(line);
		std::string command;
		words >> command;
		if (command.empty() || command[0] == '#')
			continue;

		if (command == "level")
		{
			int level = 1;
			words >> level;
			o2Scripts.Eval(String("flow.GoToLevel(") + String(level) + ")");
		}
		else if (command == "js")
		{
			std::string code;
			std::getline(words, code);
			ScriptValue result = o2Scripts.Eval(String(code.c_str()));
			o2Debug.Log("scenario js: " + result.ToString());
		}
		else if (command == "wait")
		{
			float seconds = 0.0f;
			words >> seconds;
			AppTestDriver::Wait(seconds);
		}
		else if (command == "frames")
		{
			int frames = 1;
			words >> frames;
			AppTestDriver::PumpFrames(frames);
		}
		else if (command == "press" || command == "move")
		{
			float x = 0.0f, y = 0.0f;
			words >> x >> y;
			if (command == "press")
				AppTestDriver::PressCursor(Vec2F(x, y));
			else
				AppTestDriver::MoveCursor(Vec2F(x, y));
		}
		else if (command == "release")
			AppTestDriver::ReleaseCursor();
		else if (command == "snap")
		{
			std::string name;
			words >> name;
			EXPECT_TRUE(AppTestDriver::SaveScreenshot(shots + String(name.c_str()) + ".png")) << name;
		}
		else
			ADD_FAILURE() << "unknown command at line " << lineNumber << ": " << line;
	}
}
