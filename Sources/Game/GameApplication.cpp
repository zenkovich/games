#include "o2/stdafx.h"
#include "GameApplication.h"

#include "OrchardView.h"
#include "o2/Utils/FileSystem/FileSystem.h"
#include "o2/Assets/Assets.h"
#include "o2/Render/Render.h"
#include "o2/Scene/Scene.h"
#include "o2/Utils/Debug/Debug.h"
#include "o2libs/o2libs.h"

GameApplication::GameApplication(RefCounter* refCounter):
	Application(refCounter)
{}

void GameApplication::OnStarted()
{
	o2Application.SetWindowSize(Vec2I(486, 864));

	O2LIBS_START;
	o2Debug.Log("Brain Orchard " + o2Build.GetDisplayVersion() + ", store " + o2Build.GetStoreName() +
				", services " + o2Build.GetEnvironment());

	auto sceneFile = o2Assets.GetBuiltAssetsPath() + mScenePath;
	if (o2FileSystem.IsFileExist(sceneFile))
		o2Scene.Load(sceneFile);
	else
		CreateOrchardScene();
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
	o2Application.windowCaption = String("Brain Orchard ") + o2Build.GetDisplayVersion() +
		"; FPS: " + (String)((int)o2Time.GetFPS());
}

void GameApplication::OnDraw()
{
	o2Render.camera = Camera::Default();

	// A web store hides its own loading screen once the game draws
	o2StoreSdk.LoadingFinished();
}
