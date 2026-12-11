#pragma once

#include "o2/Utils/Types/String.h"

using namespace o2;

// What the game asks of the device itself: the language its person reads, how hot it runs, its frame rate
namespace Device
{
    // Returns the language the device is set to, its two letter code in lower case ("en", "ru"); "en" when unknown
    String GetLanguage();

    // Returns how hot the device runs: 0 nominal, 1 fair, 2 serious, 3 critical (iOS, Mac and Android ask the system,
    // the rest say 0); CC_THERMAL forces a state for the checks
    int GetThermalState();

    // Caps the frames per second the screen is drawn at (iOS, Android; elsewhere nothing happens)
    void SetFrameRate(int fps);

    // Android: the thermal status the system reports (PowerManager.THERMAL_STATUS_*)
    void SetPlatformThermalStatus(int status);

    // Android: the thermal headroom the system forecasts (PowerManager.getThermalHeadroom), 1 - the severe status;
    // NaN where it is not known
    void SetPlatformThermalHeadroom(float headroom);
    float GetThermalHeadroom();

    // The headroom from which a phone counts as serious and the one below which it is not any more: a realme 8
    // throttles its CPU keeping the status at none, with the headroom at 0.72-0.85 in battles of a warm phone
    constexpr float seriousHeadroom = 0.85f;
    constexpr float coolHeadroom = 0.78f;

    // Returns the thermal state of an Android status and headroom after the previous state: severe and above are
    // critical, a headroom from seriousHeadroom is serious whatever the status says, and stays so down to coolHeadroom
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
