#include "o2/stdafx.h"
#include "PerfMeter.h"

#include "Render/SceneLighting.h"
#include "o2/Render/Render.h"
#include "o2/Utils/Debug/Debug.h"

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

        const int maxParts = 16;
        const char* partNames[maxParts] = {};
        double partSums[maxParts] = {};
        int partsCount = 0;

        double Seconds(const Clock::time_point& from, const Clock::time_point& to)
        {
            return std::chrono::duration<double>(to - from).count();
        }
    }

    void SetEnabled(bool on)
    {
        enabled = on;
    }

    void FrameStart()
    {
        if (!enabled)
            return;

        Clock::time_point now = Clock::now();
        if (started)
        {
            double interval = Seconds(frameStart, now);
            intervals += interval;
            worst = interval > worst ? interval : worst;
            frames++;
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
        snprintf(line, sizeof(line), "PERF fps=%.1f frame=%.1fms worst=%.1fms cpu=%.1fms update=%.1fms draw=%.1fms calls=%.0f "
                 "vertices=%.0f quality=%d scale=%.2f res=%dx%d", (double)frames/window, intervals/frames*1000.0, worst*1000.0,
                 (updates + draws)/frames*1000.0, updates/frames*1000.0, draws/frames*1000.0, calls/frames, vertices/frames,
                 SceneLighting::GetQuality(), (double)SceneLighting::GetRenderScale(), size.x, size.y);
        size_t used = strlen(line);
        for (int i = 0; i < partsCount && used + 32 < sizeof(line); i++)
        {
            used += (size_t)snprintf(line + used, sizeof(line) - used, " %s=%.1f", partNames[i], partSums[i]/frames*1000.0);
            partSums[i] = 0.0;
        }

        o2Debug.Log(line);

        windowStart = now;
        frames = 0;
        intervals = worst = updates = draws = calls = vertices = 0.0;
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

    Scope::Scope(const char* name): name(name), start(std::chrono::duration<double>(Clock::now().time_since_epoch()).count())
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
