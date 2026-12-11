#pragma once

#include "o2/Utils/Types/String.h"

using namespace o2;

// Plays a test scenario (one command per line) from the file named by CC_SCENARIO; on Android cc_scenario.txt
namespace ScenarioPlayer
{
    // Starts the scenario of CC_SCENARIO when it is set; true when there is one
    bool Start();

    // Runs the commands due this frame
    void Update(float dt);
}
