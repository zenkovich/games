#include "o2/stdafx.h"
#include "Device.h"

#include <cstdlib>

#if !defined(PLATFORM_IOS) && !defined(PLATFORM_MAC)
#if defined(__EMSCRIPTEN__)
#include <emscripten.h>

EM_JS(int, DeviceLanguage, (char* out, int size), {
    var language = ((navigator.languages && navigator.languages[0]) || navigator.language || "en").substring(0, 2).toLowerCase();
    stringToUTF8(language, out, size);
    return 1;
});

EM_JS(void, DeviceVibrate, (int milliseconds), {
    if (navigator.vibrate)
        navigator.vibrate(milliseconds);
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

    void Haptic(const String& kind)
    {
#if defined(__EMSCRIPTEN__)
        int milliseconds = kind == "heavy" ? 40 : kind == "medium" ? 25 : kind == "error" ? 60 : kind == "success" ? 30 : 10;
        DeviceVibrate(milliseconds);
#endif
    }

    void HapticPulse(float intensity, float sharpness, float duration)
    {
#if defined(__EMSCRIPTEN__)
        DeviceVibrate((int)(10.0f + 30.0f*intensity + duration*400.0f));
#endif
    }

    int GetThermalState()
    {
        const char* forced = getenv("CC_THERMAL");
        return forced ? atoi(forced) : 0;
    }

    void SetFrameRate(int fps)
    {
    }

    int GetFrameRate()
    {
        return 0;
    }

    void KeepAwake(bool awake)
    {
    }
}
#endif
