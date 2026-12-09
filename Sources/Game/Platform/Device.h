#pragma once

#include "o2/Utils/Types/String.h"

using namespace o2;

// What the game asks of the device itself: the language its person reads, the taps of its haptic engine
namespace Device
{
    // Returns the language the device is set to, its two letter code in lower case ("en", "ru"); "en" when unknown
    String GetLanguage();

    // Plays a haptic: "tap" (a selection tick), "light", "medium", "heavy" (impacts), "success", "warning", "error"
    // (notifications). iOS taps its engine, the web vibrates where it can, elsewhere nothing happens
    void Haptic(const String& kind);

    // A knock of the haptic engine, intensity and sharpness 0..1; with a duration it rumbles on and dies away over it.
    // iOS plays it on Core Haptics (an impact of that strength where there is none), the web vibrates
    void HapticPulse(float intensity, float sharpness, float duration);

    // Returns how hot the device runs: 0 nominal, 1 fair, 2 serious, 3 critical (iOS and Mac ask the system, the rest
    // say 0); CC_THERMAL forces a state for the checks
    int GetThermalState();

    // Caps the frames per second the screen is drawn at (iOS; elsewhere nothing happens)
    void SetFrameRate(int fps);

    // Returns the frames a second asked of the display: 0 - as fast as it goes
    int GetFrameRate();

    // Keeps the screen on and the phone unlocked while the game is in front (iOS)
    void KeepAwake(bool awake);
}
