#include "o2/stdafx.h"
#include "GameApplication.h"

#include "o2/Assets/Assets.h"
#include "o2/Render/Render.h"
#include "o2/Scene/Scene.h"
#include "o2/Utils/Debug/Debug.h"
#include "o2libs/o2libs.h"
#include "Debug/PerfMeter.h"
#include "Debug/ScenarioPlayer.h"
#include "o2/Scripts/ScriptEngine.h"

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#include <string>

// Runs JavaScript in the engine for the page around the game: test scenarios and tools drive the battle with it
extern "C" EMSCRIPTEN_KEEPALIVE const char* castle_eval(const char* code)
{
	static std::string result;
	result = code ? o2Scripts.Eval(String(code)).ToString().Data() : "";
	return result.c_str();
}
#endif

GameApplication::GameApplication(RefCounter* refCounter):
	Application(refCounter)
{}

void GameApplication::OnStarted()
{
	// A portrait phone screen
	o2Application.SetWindowSize(Vec2I(450, 975));

#if defined(PLATFORM_MAC)
	// The Dock and window icon; the working folder is Bin/Mac, as for the built assets
	o2Application.SetApplicationIcon("../../Platforms/Icon/Icon_256.png");
#endif

	O2LIBS_START;

	// The battle scene: the same one the editor opens
	o2Scene.Load(o2Assets.GetBuiltAssetsPath() + mScenePath);

	ScenarioPlayer::Start();
}

const String& GameApplication::GetScenePath() const
{
	return mScenePath;
}

void GameApplication::Restart()
{
	o2Scene.Clear();
	OnStarted();
}

void GameApplication::OnUpdate(float dt)
{
	PerfMeter::FrameStart();
	ScenarioPlayer::Update(dt);

	o2Application.windowCaption = String("Castle Crush") +
		"; FPS: " + (String)((int)o2Time.GetFPS());
}

void GameApplication::OnDraw()
{
	PerfMeter::FrameDrawn();
	o2Render.camera = Camera::Default();
}
