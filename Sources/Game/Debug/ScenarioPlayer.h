#pragma once

#include "o2/Utils/Types/String.h"

using namespace o2;

// Plays a test scenario inside the game on any platform: the file named by the environment variable CC_SCENARIO, one
// command a line - level N, js <code> (the GameFlow instance is `flow`), wait S, frames N, press/move X Y (screen
// points from the center, y up, the way touches come), release, snap NAME (prints "CC_SNAP NAME" for the host to take a
// screenshot and waits a moment, or the seconds given after the name), log TEXT, fire (presses in the middle of the view and lets go: a shot at the stage
// in view), enable 0|1 PATH (switches an actor of the scene). Touches go through o2Input, as the platform's own do. On Android the scenario is the file
// cc_scenario.txt the host pushes into the app's external files folder; it is removed once read
namespace ScenarioPlayer
{
    // Starts the scenario of CC_SCENARIO when it is set; true when there is one
    bool Start();

    // Runs the commands due this frame
    void Update(float dt);
}
