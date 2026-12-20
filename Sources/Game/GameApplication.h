#pragma once

#include "o2/Application/Application.h"

using namespace o2;

class GameApplication: public Application
{
public:
	GameApplication(RefCounter* refCounter);

	// Reloads the scene from scratch, as if the game had just started. The web
	// preview restarts the client this way after the assets were rebuilt
	void Restart();

	// Scene the game starts with, relative to the built assets
	const String& GetScenePath() const;

protected:
	// Called when application is starting
	void OnStarted() override;

	// Called on updating
	void OnUpdate(float dt) override;

	// Called on drawing
	void OnDraw() override;

	float mSplashTime = 0.0f; // Seconds since the start: the splash comes when the view does and goes in a while at most

	BorderF mDeviceSafe;           // The safe area of the device emulated for the checks (CC_DEVICE)
	bool    mDeviceSafeSet = false;
	float   mColumnSide = -1.0f;   // Points the portrait column leaves at each side of a wide screen
	bool    mColumnOff = false;    // The landscape frames of the menu previews (CC_DEVICE=preview) take the whole screen

	// A wide screen (a desktop, a laptop's browser) shows the game in a portrait column in its middle: the safe area takes
	// the sides, the HUD paints them with its pattern and the camera frames the column as a phone's screen
	void UpdateColumn();

protected:
	String mScenePath = "Main.scn"; // Scene loaded on start and on restart
	int    mSceneDue = 0;            // Frames before the scene loads (the web: requests go out while it loads)
};
