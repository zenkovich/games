#pragma once

// The splash of the launch kept over the game's view on iOS until the first screen of the game is drawn: no black or
// half-drawn frames between the system's launch screen and the menu. Elsewhere it does nothing
namespace SplashCover
{
    // Lays the splash image over the view of the game, once; false while there is no view to lay it over yet
    bool Show();

    // Returns true while the splash is over the game
    bool IsShown();

    // Fades the splash out over the seconds and takes it away; it is not shown again
    void Hide(float seconds);
}
