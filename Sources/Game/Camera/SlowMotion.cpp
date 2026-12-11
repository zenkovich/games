#include "o2/stdafx.h"
#include "SlowMotion.h"

#include "o2/Integration.h"
#include "o2/Utils/System/Time/Time.h"
#include "o2/Utils/Types/Containers/Map.h"

#include <chrono>

namespace SlowMotion
{
    namespace
    {
        Map<String, float> requests;
        float scale = 1.0f;
        float realDelta = 1.0f/60.0f;
        int   lastFrame = -1;
        int   normalFixedFPS = 0;
        std::chrono::steady_clock::time_point lastTime;
        bool  timed = false;
        float fixedDelta = 0.0f;

        const float easeRate = 9.0f; // How fast the speed follows the target, per real second
    }

    void Set(const String& key, float target)
    {
        if (target >= 0.999f)
            requests.Remove(key);
        else
            requests[key] = Math::Clamp(target, 0.001f, 1.0f);
    }

    void Reset()
    {
        requests.Clear();
    }

    float GetScale()
    {
        return scale;
    }

    float GetRealDelta()
    {
        return realDelta;
    }

    void Update()
    {
        int frame = o2Time.GetCurrentFrame();
        if (frame == lastFrame)
            return;

        lastFrame = frame;

        auto now = std::chrono::steady_clock::now();
        float delta = fixedDelta > 0.0f ? fixedDelta
                                        : (timed ? std::chrono::duration<float>(now - lastTime).count() : 1.0f/60.0f);
        lastTime = now;
        timed = true;

        Step(delta);
    }

    void Step(float delta)
    {
        realDelta = Math::Clamp(delta, Integration::minFrameDeltaTime, Integration::maxFrameDeltaTime);

        float target = 1.0f;
        for (auto& request : requests)
            target = Math::Min(target, request.second);

        scale = Math::Lerp(scale, target, Math::Min(1.0f, realDelta*easeRate));
        if (Math::Abs(scale - target) < 0.01f)
            scale = target;

        auto& integration = o2Integration;
        if (normalFixedFPS == 0)
            normalFixedFPS = integration.fixedFPS;

        if (scale < 0.999f)
        {
            Integration::forcedFrameDeltaTime = realDelta*scale;
            integration.fixedFPS = Math::Clamp((int)(normalFixedFPS/scale + 0.5f), normalFixedFPS, normalFixedFPS*12);
        }
        else
        {
            // A fixed delta holds the whole game to it, not only the slow parts: a recording runs at the speed it plays
            Integration::forcedFrameDeltaTime = fixedDelta;
            integration.fixedFPS = normalFixedFPS;
        }
    }

    void SetFixedDelta(float realDelta)
    {
        fixedDelta = Math::Max(realDelta, 0.0f);
    }
}
