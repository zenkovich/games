#if defined(PLATFORM_IOS) || defined(PLATFORM_MAC)
#import <Foundation/Foundation.h>
#if defined(PLATFORM_IOS)
#import <UIKit/UIKit.h>
#import <CoreHaptics/CoreHaptics.h>
#endif

#include "Device.h"

#include <cstdlib>
#if defined(PLATFORM_IOS)
#include "o2/Application/iOS/ApplicationPlatformWrapper.h"
#endif

#if defined(PLATFORM_IOS)
namespace
{
    CHHapticEngine* engine = nil;
    bool engineFailed = false;

    // The engine stops when the app goes to the background or the system resets it: started again on the next knock
    CHHapticEngine* Engine()
    {
        if (engine || engineFailed)
            return engine;

        if (!CHHapticEngine.capabilitiesForHardware.supportsHaptics)
        {
            engineFailed = true;
            return nil;
        }

        NSError* error = nil;
        engine = [[CHHapticEngine alloc] initAndReturnError:&error];
        if (!engine)
        {
            engineFailed = true;
            return nil;
        }

        engine.playsHapticsOnly = YES;
        engine.autoShutdownEnabled = YES;
        engine.resetHandler = ^{ [engine startAndReturnError:nil]; };
        [engine startAndReturnError:nil];
        return engine;
    }
}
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

    void Haptic(const String& kind)
    {
#if defined(PLATFORM_IOS)
        if (kind == "tap")
        {
            static UISelectionFeedbackGenerator* selection = [[UISelectionFeedbackGenerator alloc] init];
            [selection selectionChanged];
        }
        else if (kind == "success" || kind == "warning" || kind == "error")
        {
            static UINotificationFeedbackGenerator* notification = [[UINotificationFeedbackGenerator alloc] init];
            [notification notificationOccurred:kind == "success" ? UINotificationFeedbackTypeSuccess :
                                               kind == "warning" ? UINotificationFeedbackTypeWarning : UINotificationFeedbackTypeError];
        }
        else
        {
            static UIImpactFeedbackGenerator* light = [[UIImpactFeedbackGenerator alloc] initWithStyle:UIImpactFeedbackStyleLight];
            static UIImpactFeedbackGenerator* medium = [[UIImpactFeedbackGenerator alloc] initWithStyle:UIImpactFeedbackStyleMedium];
            static UIImpactFeedbackGenerator* heavy = [[UIImpactFeedbackGenerator alloc] initWithStyle:UIImpactFeedbackStyleHeavy];
            UIImpactFeedbackGenerator* impact = kind == "heavy" ? heavy : (kind == "medium" ? medium : light);
            [impact impactOccurred];
        }
#endif
    }

    void HapticPulse(float intensity, float sharpness, float duration)
    {
#if defined(PLATFORM_IOS)
        intensity = fminf(fmaxf(intensity, 0.0f), 1.0f);
        sharpness = fminf(fmaxf(sharpness, 0.0f), 1.0f);
        CHHapticEngine* haptics = Engine();
        if (!haptics)
        {
            static UIImpactFeedbackGenerator* heavy = [[UIImpactFeedbackGenerator alloc] initWithStyle:UIImpactFeedbackStyleHeavy];
            [heavy impactOccurredWithIntensity:intensity];
            return;
        }

        NSMutableArray<CHHapticEvent*>* events = [NSMutableArray array];
        NSArray<CHHapticEventParameter*>* knock = @[
            [[CHHapticEventParameter alloc] initWithParameterID:CHHapticEventParameterIDHapticIntensity value:intensity],
            [[CHHapticEventParameter alloc] initWithParameterID:CHHapticEventParameterIDHapticSharpness value:sharpness]];
        [events addObject:[[CHHapticEvent alloc] initWithEventType:CHHapticEventTypeHapticTransient parameters:knock
                                                      relativeTime:0.0]];

        NSArray<CHHapticParameterCurve*>* curves = @[];
        if (duration > 0.02f)
        {
            NSArray<CHHapticEventParameter*>* rumble = @[
                [[CHHapticEventParameter alloc] initWithParameterID:CHHapticEventParameterIDHapticIntensity value:intensity*0.85f],
                [[CHHapticEventParameter alloc] initWithParameterID:CHHapticEventParameterIDHapticSharpness value:sharpness*0.5f]];
            [events addObject:[[CHHapticEvent alloc] initWithEventType:CHHapticEventTypeHapticContinuous parameters:rumble
                                                          relativeTime:0.0 duration:duration]];

            // The rumble dies away: full at once, a third at the middle, nothing at the end
            NSArray<CHHapticParameterCurveControlPoint*>* points = @[
                [[CHHapticParameterCurveControlPoint alloc] initWithRelativeTime:0.0 value:1.0],
                [[CHHapticParameterCurveControlPoint alloc] initWithRelativeTime:duration*0.5 value:0.35],
                [[CHHapticParameterCurveControlPoint alloc] initWithRelativeTime:duration value:0.0]];
            curves = @[[[CHHapticParameterCurve alloc] initWithParameterID:CHHapticDynamicParameterIDHapticIntensityControl
                                                         controlPoints:points relativeTime:0.0]];
        }

        NSError* error = nil;
        CHHapticPattern* pattern = [[CHHapticPattern alloc] initWithEvents:events parameterCurves:curves error:&error];
        id<CHHapticPatternPlayer> player = pattern ? [haptics createPlayerWithPattern:pattern error:&error] : nil;
        if (!player)
            return;

        if (![player startAtTime:CHHapticTimeImmediate error:&error])
        {
            [haptics startAndReturnError:nil];
            [player startAtTime:CHHapticTimeImmediate error:nil];
        }
#endif
    }

    int GetThermalState()
    {
        if (const char* forced = getenv("CC_THERMAL"))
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
