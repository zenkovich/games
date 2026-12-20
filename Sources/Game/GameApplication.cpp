#include "o2/stdafx.h"
#include "GameApplication.h"

#include "o2/Assets/Assets.h"
#include "o2/Integration.h"
#include "o2/Render/Render.h"
#include "o2/Scene/Scene.h"
#include "o2/Utils/Debug/Debug.h"
#include "o2libs/o2libs.h"
#include "Camera/SlowMotion.h"
#include "Debug/PerfMeter.h"
#include "Debug/ScenarioPlayer.h"
#include "Platform/Device.h"
#include "Platform/SplashCover.h"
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
	// A game is watched, not touched all the time: the phone must not lock in the middle of a battle
	Device::KeepAwake(true);

	// CC_FIXED_FPS=30 makes every frame 1/30 of a second of the game however long it takes to draw: the frames saved by
	// a scenario play back at that rate at the real speed
	if (const char* fps = getenv("CC_FIXED_FPS"))
	{
		float delta = 1.0f/Math::Max((float)atof(fps), 1.0f);
		SlowMotion::SetFixedDelta(delta);
		Integration::forcedFrameDeltaTime = delta;
	}

	// A portrait phone screen; CC_DEVICE=iphone12 gives the size and the safe area of an iPhone 12 for the checks
	o2Application.SetWindowSize(Vec2I(450, 975));
	// CC_DEVICE gives the size and the safe area (left, bottom, right, top, points) of a device for the checks
	struct DeviceShape { const char* name; int width; int height; BorderF safe; };
	static const DeviceShape devices[] = {
		{ "iphone12", 390, 844, BorderF(0.0f, 34.0f, 0.0f, 47.0f) },
		{ "iphonese", 375, 667, BorderF(0.0f, 0.0f, 0.0f, 20.0f) },
		{ "promax", 430, 932, BorderF(0.0f, 34.0f, 0.0f, 59.0f) },
		{ "ipad", 820, 1180, BorderF(0.0f, 20.0f, 0.0f, 24.0f) },
		{ "android", 412, 915, BorderF(0.0f, 16.0f, 0.0f, 32.0f) },
		{ "desktop", 1280, 800, BorderF() },
		{ "preview", 640, 320, BorderF() } };
	if (const char* device = getenv("CC_DEVICE"))
	{
		for (auto& shape : devices)
		{
			if (String(device) == shape.name)
			{
				// CC_SCALE=3 renders the device at its pixels for close looks at the edges
				float scale = getenv("CC_SCALE") ? (float)atof(getenv("CC_SCALE")) : 1.0f;
				scale = scale > 0.0f ? scale : 1.0f;
				BorderF safe(shape.safe.left*scale, shape.safe.bottom*scale, shape.safe.right*scale, shape.safe.top*scale);
				o2Application.SetWindowSize(Vec2I((int)(shape.width*scale), (int)(shape.height*scale)));
				o2Integration.SetSafeAreaOverride(safe);
				mDeviceSafe = safe;
				mDeviceSafeSet = true;
				mColumnOff = String(device) == "preview";
			}
		}
	}

#if defined(PLATFORM_MAC)
	// The Dock and window icon; the working folder is Bin/Mac, as for the built assets
	o2Application.SetApplicationIcon("../../Platforms/Icon/Icon_256.png");
#endif

	O2LIBS_START;
	o2Debug.Log("Castle Crush " + o2Build.GetDisplayVersion() + ", store " + o2Build.GetStoreName() +
				", services " + o2Build.GetEnvironment());

	// The splash of the launch stays over the view until the game draws its first screen (WorldLook::HideSplash)
	SplashCover::Show();

	// Before the scene: its "env" lines are read at the scene's start
	ScenarioPlayer::Start();

	// The battle scene: the same one the editor opens. A browser starts a request in a task of its own, after the next
	// frame: the scene waits a few frames there, so the content manifest is on its way while the scene loads, and it
	// waits for the applied patch to come back from the browser's cache (or a hot patch), not to load twice
#if defined(PLATFORM_WASM)
	mSceneDue = 3;
#else
	o2Scene.Load(o2Assets.GetBuiltAssetsPath() + mScenePath);
#endif
}

void GameApplication::UpdateColumn()
{
	// Up to 4:5 the screen is the game's; wider, the game takes a 3:5 column
	const float widest = 0.8f, column = 0.6f;
	if (mColumnOff)
		return;

	Vec2I content = o2Application.GetContentSize();
	if (content.x <= 0 || content.y <= 0)
		return;

	float aspect = (float)content.x/(float)content.y;
	float side = aspect > widest ? ((float)content.x - (float)content.y*column)*0.5f : 0.0f;
	if (Math::Abs(side - mColumnSide) < 0.5f)
		return;

	mColumnSide = side;
	BorderF base = mDeviceSafeSet ? mDeviceSafe : BorderF();
	if (side > 0.0f)
		o2Integration.SetSafeAreaOverride(BorderF(base.left + side, base.bottom, base.right + side, base.top));
	else if (mDeviceSafeSet)
		o2Integration.SetSafeAreaOverride(base);
	else
		o2Integration.ResetSafeAreaOverride();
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
	if (mSceneDue > 0)
	{
		bool applying = false;
#if defined(O2LIBS_PACKS)
		applying = o2libs::Packs::IsSingletonInitialzed() && o2Packs.IsApplyingContent();
#endif
		if (mSceneDue > 1)
			mSceneDue--;
		else if (!applying)
		{
			mSceneDue = 0;
			o2Scene.Load(o2Assets.GetBuiltAssetsPath() + mScenePath);
		}
	}

#if defined(O2LIBS_PACKS)
	// A hot patch replaced assets the scene had loaded: it starts again over the patched ones
	if (o2libs::Packs::IsSingletonInitialzed() && o2Packs.IsStartupDone() && o2Packs.IsReloadNeeded())
	{
		o2Packs.ResetReloadNeeded();
		o2Debug.Log("Content patched under the loaded scene: the scene starts again");
		Restart();
		return;
	}
#endif

	PerfMeter::FrameStart();
	ScenarioPlayer::Update(dt);
	UpdateColumn();

	// The splash comes over the view as soon as there is one, and never stays longer than a while
	mSplashTime += dt;
	if (mSplashTime < 0.5f)
		SplashCover::Show();
	else if (mSplashTime > 10.0f && (SplashCover::IsShown() || !o2StoreSdk.IsLoadingFinished()))
	{
		SplashCover::Hide(0.3f);
		o2StoreSdk.LoadingFinished();
	}

	o2Application.windowCaption = String("Castle Crush ") + o2Build.GetDisplayVersion() +
		"; FPS: " + (String)((int)o2Time.GetFPS());
}

void GameApplication::OnDraw()
{
	PerfMeter::FrameDrawn();
	o2Render.camera = Camera::Default();
}
