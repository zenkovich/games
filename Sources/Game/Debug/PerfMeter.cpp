#include "o2/stdafx.h"
#include "PerfMeter.h"

#include <cstdlib>

#include "Platform/Device.h"
#if defined(O2_PROFILER_ENABLED)
#include "o2/Utils/Debug/Profiling/ProfilerOverlay.h"
#include "o2/Utils/Debug/Profiling/ProfilerWidget.h"
#endif
#include "Render/SceneLighting.h"
#include "o2/Render/Render.h"
#include "o2/Utils/Debug/Debug.h"
#include "o2/Utils/Debug/Profiling/NanoProfiler.h"

#include <algorithm>

#include <chrono>
#include <cstdio>
#include <cstring>

namespace PerfMeter
{
    namespace
    {
        typedef std::chrono::steady_clock Clock;

        Clock::time_point frameStart;
        Clock::time_point drawStart;
        Clock::time_point windowStart;
        bool  enabled = false;
        bool  started = false;
        bool  drawStarted = false;
        int   frames = 0;
        double intervals = 0.0;
        double worst = 0.0;
        double updates = 0.0;
        double draws = 0.0;
        double calls = 0.0;
        double vertices = 0.0;

        double gpu = 0.0;

        // GPU time by the render passes summed over the window, by the pass label (Android)
        const int maxGpuPasses = 16;
        const char* gpuPassNames[maxGpuPasses] = {};
        double gpuPassSums[maxGpuPasses] = {};
        int gpuPassesCount = 0;

        void AddGpuPasses()
        {
            const char* names[maxGpuPasses];
            float seconds[maxGpuPasses];
            int count = o2Render.GetGPUPassTimes(names, seconds, maxGpuPasses);
            for (int i = 0; i < count; i++)
            {
                int slot = 0;
                while (slot < gpuPassesCount && gpuPassNames[slot] != names[i])
                    slot++;

                if (slot == gpuPassesCount)
                {
                    if (gpuPassesCount == maxGpuPasses)
                        continue;

                    gpuPassNames[gpuPassesCount++] = names[i];
                }

                gpuPassSums[slot] += seconds[i];
            }
        }

        void PrintGpuPasses(int frames)
        {
            if (gpuPassesCount == 0)
                return;

            char line[640];
            int used = snprintf(line, sizeof(line), "GPU");
            for (int i = 0; i < gpuPassesCount && used + 64 < (int)sizeof(line); i++)
            {
                used += snprintf(line + used, sizeof(line) - used, " %s=%.2f", gpuPassNames[i],
                                 gpuPassSums[i]/frames*1000.0);
                gpuPassSums[i] = 0.0;
            }

            o2Debug.Log(line);
        }
        double lastCpu = 0.0; // Seconds the processor spent on the last frame, measured whether the lines print or not
        Clock::time_point lastStart;

        Clock::time_point fpsStart;
        int   fpsFrames = -1;
        float shownFps = 0.0f;

#if defined(O2_PROFILER_ENABLED)
        // Self times of the engine profiler's scopes summed over the window, by name
        const int maxScopes = 160;
        const char* scopeNames[maxScopes] = {};
        double scopeSums[maxScopes] = {};
        int scopesCount = 0;
        NanoProfiler::AggregatedSample aggregated[NanoProfiler::maxAggregatedSamples];

        void AddProfilerFrame()
        {
            int count = NanoProfiler::AggregateFrame(aggregated, NanoProfiler::maxAggregatedSamples);
            for (int i = 0; i < count; i++)
            {
                int slot = 0;
                while (slot < scopesCount && scopeNames[slot] != aggregated[i].name)
                    slot++;

                if (slot == scopesCount)
                {
                    if (scopesCount == maxScopes)
                        continue;

                    scopeNames[scopesCount++] = aggregated[i].name;
                }

                scopeSums[slot] += (double)aggregated[i].time*1e-9;
            }
        }

        void PrintProfilerWindow(int frames)
        {
            int order[maxScopes];
            for (int i = 0; i < scopesCount; i++)
                order[i] = i;

            std::sort(order, order + scopesCount, [](int a, int b) { return scopeSums[a] > scopeSums[b]; });

            char line[1600];
            int used = snprintf(line, sizeof(line), "PROF gpu=%.1fms samples=%d lost=%d", gpu/frames*1000.0,
                                NanoProfiler::GetFrameSamplesCount(), NanoProfiler::GetFrameDroppedSamples());
            for (int i = 0; i < scopesCount && i < 24 && used + 100 < (int)sizeof(line); i++)
            {
                double ms = scopeSums[order[i]]/frames*1000.0;
                if (ms < 0.05)
                    break;

                used += snprintf(line + used, sizeof(line) - used, " | %.60s=%.2f", scopeNames[order[i]], ms);
            }

            o2Debug.Log(line);
            for (int i = 0; i < scopesCount; i++)
                scopeSums[i] = 0.0;
        }
#endif

        const int maxParts = 16;
        const char* partNames[maxParts] = {};
        double partSums[maxParts] = {};
        int partsCount = 0;

        double Seconds(const Clock::time_point& from, const Clock::time_point& to)
        {
            return std::chrono::duration<double>(to - from).count();
        }
    }

    void AddProfilerMetrics()
    {
#if defined(O2_PROFILER_ENABLED)
        // The panel is made when it is shown first: made at the start of the game it never shows
        static bool added = false;
        auto overlay = ProfilerOverlay::InstancePtr();
        if (added || !overlay || !overlay->IsVisible())
            return;

        added = true;
        PerfMetricSettings ms;
        ms.goodValue = 12.0;
        ms.badValue = 16.7;
        overlay->AddMetric(PerfMetric("CPU ms", []() { return lastCpu*1000.0; }, ms, { 5.0, 10.0, 20.0, 40.0 }));

        PerfMetricSettings heat;
        heat.goodValue = 0.0;
        heat.badValue = 2.0;
        overlay->AddMetric(PerfMetric("Thermal", []() { return (double)Device::GetThermalState(); }, heat, { 3.0 }));

        PerfMetricSettings cap;
        cap.goodValue = 60.0;
        cap.badValue = 30.0;
        overlay->AddMetric(PerfMetric("FPS cap", []() { return (double)Device::GetFrameRate(); }, cap,
                                      { 60.0, 120.0 }));

        PerfMetricSettings scale;
        scale.goodValue = 1.0;
        scale.badValue = 0.5;
        overlay->AddMetric(PerfMetric("3D scale", []() { return (double)SceneLighting::GetRenderScale(); }, scale,
                                      { 1.0 }));
#endif
    }

    float GetFps()
    {
        return shownFps;
    }

    void SetProfilerShown(bool shown)
    {
#if defined(O2_PROFILER_ENABLED)
        if (auto overlay = ProfilerOverlay::InstancePtr())
            overlay->SetVisible(shown);
#endif
    }

    bool IsProfilerShown()
    {
#if defined(O2_PROFILER_ENABLED)
        if (auto overlay = ProfilerOverlay::InstancePtr())
            return overlay->IsVisible();
#endif
        return false;
    }

    void SetEnabled(bool on)
    {
        enabled = on;
        // CC_GPUTIME: per-pass GPU times; on Mali the queries slow the frame down, so fps is measured without them
        if (Render::IsSingletonInitialzed())
            o2Render.SetGPUPassTiming(on && getenv("CC_GPUTIME") != nullptr);

#if defined(O2_PROFILER_ENABLED)
        // CC_NO_PROF: the frame profiler's scopes stay off, for an outside profiler to see the game as it plays
        if (on && !getenv("CC_NO_PROF"))
            NanoProfiler::SetEnabled(true);
#endif
    }

    void FrameStart()
    {
        lastStart = Clock::now();
        if (fpsFrames < 0)
        {
            fpsStart = lastStart;
            fpsFrames = 0;
        }
        else if (++fpsFrames, Seconds(fpsStart, lastStart) >= 0.5)
        {
            shownFps = (float)(fpsFrames/Seconds(fpsStart, lastStart));
            fpsStart = lastStart;
            fpsFrames = 0;
        }

        AddProfilerMetrics();
        if (!enabled)
            return;

        Clock::time_point now = Clock::now();
        if (started)
        {
            double interval = Seconds(frameStart, now);
            intervals += interval;
            worst = interval > worst ? interval : worst;
#if defined(O2_RENDER_GPU_FRAME_TIME)
            gpu += o2Render.GetGPUFrameTime();
#endif
            AddGpuPasses();
            frames++;
#if defined(O2_PROFILER_ENABLED)
            AddProfilerFrame();
#endif
        }
        else
        {
            windowStart = now;
            started = true;
        }

        frameStart = now;
        drawStarted = false;

        double window = Seconds(windowStart, now);
        if (window < 2.0 || frames == 0)
            return;

        Vec2I size = o2Render.GetResolution();
        char line[640];
        snprintf(line, sizeof(line),
                 "PERF fps=%.1f frame=%.1fms worst=%.1fms cpu=%.1fms update=%.1fms draw=%.1fms calls=%.0f "
                 "vertices=%.0f quality=%d scale=%.2f res=%dx%d thermal=%d cap=%d",
                 (double)frames/window, intervals/frames*1000.0,
                 worst*1000.0, (updates + draws)/frames*1000.0, updates/frames*1000.0, draws/frames*1000.0,
                 calls/frames,
                 vertices/frames, SceneLighting::GetQuality(), (double)SceneLighting::GetRenderScale(), size.x, size.y,
                 Device::GetThermalState(), Device::GetFrameRate());
        size_t used = strlen(line);
#if defined(PLATFORM_ANDROID)
        used += (size_t)snprintf(line + used, sizeof(line) - used, " headroom=%.2f",
                                 (double)Device::GetThermalHeadroom());
#endif
        for (int i = 0; i < partsCount && used + 32 < sizeof(line); i++)
        {
            used += (size_t)snprintf(line + used, sizeof(line) - used, " %s=%.1f", partNames[i],
                                     partSums[i]/frames*1000.0);
            partSums[i] = 0.0;
        }

        o2Debug.Log(line);
        PrintGpuPasses(frames);
#if defined(O2_PROFILER_ENABLED)
        PrintProfilerWindow(frames);
#endif

        windowStart = now;
        frames = 0;
        intervals = worst = updates = draws = calls = vertices = gpu = 0.0;
    }

    void Add(const char* name, double seconds)
    {
        if (!enabled)
            return;

        for (int i = 0; i < partsCount; i++)
        {
            if (partNames[i] == name)
            {
                partSums[i] += seconds;
                return;
            }
        }

        if (partsCount < maxParts)
        {
            partNames[partsCount] = name;
            partSums[partsCount++] = seconds;
        }
    }

    Scope::Scope(const char* name):
        name(name), start(std::chrono::duration<double>(Clock::now().time_since_epoch()).count())
    {}

    Scope::~Scope()
    {
        Add(name, std::chrono::duration<double>(Clock::now().time_since_epoch()).count() - start);
    }

    void SceneDrawStart()
    {
        if (!started || drawStarted)
            return;

        drawStart = Clock::now();
        drawStarted = true;
    }

    void FrameDrawn()
    {
        lastCpu = Seconds(lastStart, Clock::now());
        if (!started)
            return;

        Clock::time_point now = Clock::now();
        Clock::time_point split = drawStarted ? drawStart : now;
        updates += Seconds(frameStart, split);
        draws += Seconds(split, now);
        calls += (double)o2Render.GetDrawCallsCount();
        vertices += (double)o2Render.GetBatchStatistics().vertices;
    }
}
