#include "o2/stdafx.h"
#include "SplashCover.h"

// The splash cover is the launch screen of iOS kept over the view; elsewhere there is none
#if !defined(PLATFORM_IOS) && !defined(PLATFORM_MAC)
namespace SplashCover
{
    bool Show() { return true; }
    bool IsShown() { return false; }
    void Hide(float) {}
}
#endif
