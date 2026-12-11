#pragma once

using namespace o2;

// Measures the frames of the game and prints every two seconds a line "PERF fps=.. frame=.. worst=.. cpu=.. update=..
// draw=.. calls=.. vertices=.. quality=.. scale=.. res=WxH" to the log (logcat on Android): the time between the
// frames against the time the processor spends on them tells whether the game waits for the graphics or for itself
namespace PerfMeter
{
    // Prints the lines; a test scenario turns it on
    void SetEnabled(bool enabled);

    // Puts the frame's own numbers on the engine's profiler panel (the long tap in the corner) the first time it opens:
    // the processor's work on the frame, how hot the device runs, the frames a second it is capped at and the share of
    // the screen the 3D view is drawn at - the frame time beyond the processor's is waiting for the graphics or the cap.
    // Called every frame
    void AddProfilerMetrics();

    // At the start of the update of a frame
    void FrameStart();

    // Returns the frames a second over the last half a second, measured always
    float GetFps();

    // Shows or hides the engine's profiler panel
    void SetProfilerShown(bool shown);

    bool IsProfilerShown();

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
