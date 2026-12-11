#pragma once

#include "Camera/SlowMotion.h"
#include "o2/Integration.h"
#include "o2/Scene/Scene.h"

using namespace o2;

// The game time of the camera and slow motion tests: frames stepped by hand, the slow motion reset after a test
namespace CameraTestHelpers
{
    // The speed eases by the real time: frames of a sixtieth of a second
    inline void Settle(float target)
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
}
