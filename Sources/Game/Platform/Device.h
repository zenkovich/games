#pragma once

#include "o2/Utils/Types/String.h"

using namespace o2;

// What the game asks of the device itself: the language its person reads, how hot it runs, its frame rate
namespace Device
{
    // Returns the language the device is set to, its two letter code in lower case ("en", "ru"); "en" when unknown
    String GetLanguage();

    // Returns how hot the device runs: 0 nominal .. 3 critical (0 where the system is not asked); GAME_THERMAL forces it
    int GetThermalState();

    // Caps the frames per second the screen is drawn at (iOS, Android; elsewhere nothing happens)
    void SetFrameRate(int fps);

    // Android: the thermal status the system reports (PowerManager.THERMAL_STATUS_*)
    void SetPlatformThermalStatus(int status);

    // Android: the forecast thermal headroom (PowerManager.getThermalHeadroom), 1 = severe; NaN when unknown
    void SetPlatformThermalHeadroom(float headroom);
    float GetThermalHeadroom();

    // Headroom enter/leave thresholds for serious: a realme 8 throttles at status none with headroom 0.72-0.85
    constexpr float seriousHeadroom = 0.85f;
    constexpr float coolHeadroom = 0.78f;

    // Thermal state of an Android status and headroom: severe+ is critical, headroom serious from 0.85 down to 0.78
    inline int ThermalStateOf(int status, float headroom, int previous)
    {
        int state = status >= 3 ? 3 : status;
        float serious = previous >= 2 ? coolHeadroom : seriousHeadroom;
        return headroom >= serious && state < 2 ? 2 : state;
    }

    // Android: the refresh rate the display runs at, the frame rate is a whole part of it
    void SetPlatformDisplayRate(float rate);

    // Returns the frames a second asked of the display: 0 - as fast as it goes
    int GetFrameRate();

    // Keeps the screen on and the phone unlocked while the game is in front (iOS)
    void KeepAwake(bool awake);
}
