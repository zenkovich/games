#include "o2/stdafx.h"
#include "Device.h"

#include <cmath>
#include <cstdlib>

#if !defined(PLATFORM_IOS) && !defined(PLATFORM_MAC)
#if defined(PLATFORM_ANDROID)
#include <EGL/egl.h>
#include <atomic>
#include <cmath>

namespace
{
    std::atomic<int> thermalStatus{ 0 };
    std::atomic<float> thermalHeadroom{ NAN };
    std::atomic<int> thermalState{ 0 };
    float displayRate = 60.0f;
    int   frameRate = 60;
    int   swapInterval = 1;

    void ApplySwapInterval()
    {
        // On the GL thread: a frame is shown for a whole number of the display's refreshes
        int interval = (int)std::lround(displayRate/(float)(frameRate > 0 ? frameRate : 60));
        interval = interval < 1 ? 1 : interval;
        if (interval == swapInterval)
            return;

        EGLDisplay display = eglGetCurrentDisplay();
        if (display != EGL_NO_DISPLAY && eglSwapInterval(display, interval))
            swapInterval = interval;
    }
}
#endif
#if defined(__EMSCRIPTEN__)
#include <emscripten.h>

EM_JS(int, DeviceLanguage, (char* out, int size), {
    var language = ((navigator.languages && navigator.languages[0]) || navigator.language || "en")
        .substring(0, 2).toLowerCase();
    stringToUTF8(language, out, size);
    return 1;
});
#endif

namespace Device
{
    String GetLanguage()
    {
#if defined(__EMSCRIPTEN__)
        char language[8] = { 0 };
        DeviceLanguage(language, sizeof(language));
        return language[0] ? String(language) : String("en");
#else
        return "en";
#endif
    }

    int GetThermalState()
    {
        const char* forced = getenv("GAME_THERMAL");
        if (forced)
            return atoi(forced);

#if defined(PLATFORM_ANDROID)
        return thermalState.load();
#else
        return 0;
#endif
    }

    void SetFrameRate(int fps)
    {
#if defined(PLATFORM_ANDROID)
        frameRate = fps;
        ApplySwapInterval();
#endif
    }

    int GetFrameRate()
    {
#if defined(PLATFORM_ANDROID)
        return (int)std::lround(displayRate/(float)swapInterval);
#else
        return 0;
#endif
    }

    void SetPlatformThermalStatus(int status)
    {
#if defined(PLATFORM_ANDROID)
        thermalStatus = status;
        thermalState = ThermalStateOf(status, thermalHeadroom.load(), thermalState.load());
#endif
    }

    void SetPlatformThermalHeadroom(float headroom)
    {
#if defined(PLATFORM_ANDROID)
        thermalHeadroom = headroom;
        thermalState = ThermalStateOf(thermalStatus.load(), headroom, thermalState.load());
#endif
    }

    float GetThermalHeadroom()
    {
#if defined(PLATFORM_ANDROID)
        return thermalHeadroom.load();
#else
        return NAN;
#endif
    }

    void SetPlatformDisplayRate(float rate)
    {
#if defined(PLATFORM_ANDROID)
        if (rate > 1.0f)
            displayRate = rate;

        ApplySwapInterval();
#endif
    }

    void KeepAwake(bool awake)
    {
    }
}
#endif
