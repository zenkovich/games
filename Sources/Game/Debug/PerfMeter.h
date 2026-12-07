#pragma once

using namespace o2;

// Measures the frames of the game and prints every two seconds a line "PERF fps=.. frame=.. worst=.. cpu=.. update=..
// draw=.. calls=.. vertices=.. quality=.. scale=.. res=WxH" to the log (logcat on Android): the time between the
// frames against the time the processor spends on them tells whether the game waits for the graphics or for itself
namespace PerfMeter
{
    // Prints the lines; a test scenario turns it on
    void SetEnabled(bool enabled);

    // At the start of the update of a frame
    void FrameStart();

    // When the 3D scene starts to draw
    void SceneDrawStart();

    // When the scene is drawn: the processor's work on the frame is done
    void FrameDrawn();

    // Adds the seconds to the named part of the frame, printed after the totals; the name must live for ever
    void Add(const char* name, double seconds);

    // Measures its own life into the named part
    struct Scope
    {
        const char* name;
        double      start;

        explicit Scope(const char* name);
        ~Scope();
    };
}
