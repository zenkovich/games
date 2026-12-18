#if defined(PLATFORM_IOS) || defined(PLATFORM_MAC)
#import <Foundation/Foundation.h>
#if defined(PLATFORM_IOS)
#import <UIKit/UIKit.h>
#endif

#include "Device.h"

#include <cstdlib>
#if defined(PLATFORM_IOS)
#include "o2/Application/iOS/ApplicationPlatformWrapper.h"
#endif

namespace Device
{
    String GetLanguage()
    {
        NSString* preferred = [[NSLocale preferredLanguages] firstObject];
        if (!preferred || preferred.length < 2)
            return "en";

        return String([[preferred substringToIndex:2] lowercaseString].UTF8String);
    }

    int GetThermalState()
    {
        if (const char* forced = getenv("GAME_THERMAL"))
            return atoi(forced);

        switch ([[NSProcessInfo processInfo] thermalState])
        {
            case NSProcessInfoThermalStateFair: return 1;
            case NSProcessInfoThermalStateSerious: return 2;
            case NSProcessInfoThermalStateCritical: return 3;
            default: return 0;
        }
    }

    void SetFrameRate(int fps)
    {
#if defined(PLATFORM_IOS)
        if (o2::ApplicationPlatformWrapper::view)
            o2::ApplicationPlatformWrapper::view.preferredFramesPerSecond = fps;
#endif
    }

    void KeepAwake(bool awake)
    {
#if defined(PLATFORM_IOS)
        dispatch_async(dispatch_get_main_queue(), ^{ [UIApplication sharedApplication].idleTimerDisabled = awake; });
#endif
    }

    int GetFrameRate()
    {
#if defined(PLATFORM_IOS)
        if (o2::ApplicationPlatformWrapper::view)
            return (int)o2::ApplicationPlatformWrapper::view.preferredFramesPerSecond;
#endif
        return 0;
    }
}
#endif
