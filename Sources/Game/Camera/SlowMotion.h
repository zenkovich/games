#pragma once

#include "o2/Utils/Types/String.h"

using namespace o2;

// Slows the whole game down - the scene updates, the physics, the effects - while the real time goes on: the camera
// showing a collapse and the blast of a big bomb ask for it. Several requests may stand at once under their
// keys, the slowest wins; the speed eases to the target. The engine has no time scale, so the frame delta is forced
// and the fixed steps are made shorter to keep the physics smooth
namespace SlowMotion
{
    // Asks for the speed under the key, 1 is the normal speed and takes the request back
    void Set(const String& key, float scale);

    // Takes every request back at once
    void Reset();

    // Returns the speed the game runs at now
    float GetScale();

    // Returns the real duration of the last frame, seconds
    float GetRealDelta();

    // Applies the requests; called every frame by whoever needs the slow motion, the calls after the first in a frame do nothing
    void Update();

    // Applies the requests after the real seconds have passed
    void Step(float realDelta);

    // Makes every frame last the real seconds instead of the clock's, 0 gives the clock back: for the tests
    void SetFixedDelta(float realDelta);
}
