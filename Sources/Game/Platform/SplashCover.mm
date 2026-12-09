#if defined(PLATFORM_IOS)
#import <UIKit/UIKit.h>
#endif

#include "SplashCover.h"

#if defined(PLATFORM_IOS)

namespace
{
    UIImageView* splash = nil;
    bool done = false;

    UIView* GameView()
    {
        for (UIScene* scene in UIApplication.sharedApplication.connectedScenes)
        {
            if (![scene isKindOfClass:[UIWindowScene class]])
                continue;

            for (UIWindow* window in ((UIWindowScene*)scene).windows)
            {
                if (window.rootViewController.view)
                    return window.rootViewController.view;
            }
        }

        return nil;
    }

    bool ShowOver(UIView* view);
}

// The window turns visible before the game loads its scene: the cover goes over it at once, so the launch screen
// gives way to the same picture and not to an empty view
__attribute__((constructor)) static void WatchTheWindow()
{
    [[NSNotificationCenter defaultCenter] addObserverForName:UIWindowDidBecomeVisibleNotification object:nil queue:nil
                                                  usingBlock:^(NSNotification* note) {
        UIWindow* window = (UIWindow*)note.object;
        if ([window isKindOfClass:[UIWindow class]] && window.rootViewController.view)
            ShowOver(window.rootViewController.view);
    }];
}

namespace
{
    bool ShowOver(UIView* view)
    {
        if (splash || done)
            return true;

        UIImage* image = [UIImage imageNamed:@"Splash"];
        if (!view || !image)
            return false;

        splash = [[UIImageView alloc] initWithFrame:view.bounds];
        splash.image = image;
        splash.contentMode = UIViewContentModeScaleAspectFill;
        splash.clipsToBounds = YES;
        splash.userInteractionEnabled = NO;
        splash.autoresizingMask = UIViewAutoresizingFlexibleWidth | UIViewAutoresizingFlexibleHeight;
        splash.backgroundColor = [UIColor colorWithRed:0.047 green:0.204 blue:0.627 alpha:1.0];
        [view addSubview:splash];
        return true;
    }
}

namespace SplashCover
{
    bool Show()
    {
        return ShowOver(GameView());
    }

    bool IsShown()
    {
        return splash != nil;
    }

    void Hide(float seconds)
    {
        done = true;
        if (!splash)
            return;

        UIImageView* fading = splash;
        splash = nil;
        [UIView animateWithDuration:seconds animations:^{ fading.alpha = 0.0; }
                         completion:^(BOOL) { [fading removeFromSuperview]; }];
    }
}

#else

namespace SplashCover
{
    bool Show() { return true; }
    bool IsShown() { return false; }
    void Hide(float) {}
}

#endif
