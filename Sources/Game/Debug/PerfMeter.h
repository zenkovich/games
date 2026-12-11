#pragma once

using namespace o2;

// Logs a "PERF fps=.. frame=.. cpu=.. ..." line every two seconds: frame time vs cpu time shows GPU or CPU waiting
namespace PerfMeter
{
    // Prints the lines; a test scenario turns it on
    void SetEnabled(bool enabled);

    // Adds cpu time, heat, fps cap and 3D view scale to the engine's profiler panel on its first open; call every frame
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
