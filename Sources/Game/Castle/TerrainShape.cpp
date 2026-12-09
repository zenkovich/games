#include "o2/stdafx.h"
#include "TerrainShape.h"

#include <cmath>

namespace TerrainShape
{
    namespace
    {
        const float kWarp = 260.0f;   // How far the edge of a raised ground bends either way
        const float kLobes = 900.0f;  // How far it wanders out in lobes past that: broad ones and smaller

        float Smooth(float t)
        {
            t = Math::Clamp01(t);
            return t*t*(3.0f - 2.0f*t);
        }

        UInt HashBits(int x, int y, int seed)
        {
            UInt h = (UInt)x*374761393u + (UInt)y*668265263u + (UInt)seed*2246822519u;
            h = (h ^ (h >> 13))*1274126177u;
            return h ^ (h >> 16);
        }

        // Sixteen even directions of the gradients
        const float kGradients[16][2] = {
            { 1.0f, 0.0f }, { 0.9239f, 0.3827f }, { 0.7071f, 0.7071f }, { 0.3827f, 0.9239f },
            { 0.0f, 1.0f }, { -0.3827f, 0.9239f }, { -0.7071f, 0.7071f }, { -0.9239f, 0.3827f },
            { -1.0f, 0.0f }, { -0.9239f, -0.3827f }, { -0.7071f, -0.7071f }, { -0.3827f, -0.9239f },
            { 0.0f, -1.0f }, { 0.3827f, -0.9239f }, { 0.7071f, -0.7071f }, { 0.9239f, -0.3827f }
        };

        float Corner(int x, int y, int seed, float dx, float dy)
        {
            const float* g = kGradients[HashBits(x, y, seed) & 15];
            return g[0]*dx + g[1]*dy;
        }

        float Fade(float t)
        {
            return t*t*t*(t*(t*6.0f - 15.0f) + 10.0f);
        }
    }

    float Noise(float x, float y, int seed)
    {
        int ix = (int)std::floor(x);
        int iy = (int)std::floor(y);
        float fx = x - (float)ix;
        float fy = y - (float)iy;
        float u = Fade(fx);
        float v = Fade(fy);
        float a = Corner(ix, iy, seed, fx, fy);
        float b = Corner(ix + 1, iy, seed, fx - 1.0f, fy);
        float c = Corner(ix, iy + 1, seed, fx, fy - 1.0f);
        float d = Corner(ix + 1, iy + 1, seed, fx - 1.0f, fy - 1.0f);
        return Math::Lerp(Math::Lerp(a, b, u), Math::Lerp(c, d, u), v)*1.4f;
    }

    float Fbm(float x, float y, int seed, int octaves)
    {
        float sum = 0.0f, amplitude = 1.0f, total = 0.0f;
        for (int i = 0; i < octaves; i++)
        {
            sum += Noise(x, y, seed + i*131)*amplitude;
            total += amplitude;
            amplitude *= 0.5f;

            // Every octave turned and shifted: no direction and no lattice of them line up
            float turnedX = 0.8f*x - 0.6f*y;
            float turnedY = 0.6f*x + 0.8f*y;
            x = turnedX*2.03f + 17.3f;
            y = turnedY*2.03f - 9.1f;
        }

        return sum/total*1.5f;
    }

    float Ridged(float x, float y, int seed, int octaves)
    {
        float sum = 0.0f, amplitude = 1.0f, total = 0.0f;
        for (int i = 0; i < octaves; i++)
        {
            float crest = 1.0f - std::abs(Noise(x, y, seed + i*137));
            sum += crest*crest*amplitude;
            total += amplitude;
            amplitude *= 0.5f;

            float turnedX = 0.8f*x - 0.6f*y;
            float turnedY = 0.6f*x + 0.8f*y;
            x = turnedX*2.03f + 5.7f;
            y = turnedY*2.03f + 21.4f;
        }

        return Math::Clamp01(sum/total);
    }

    Vec2F Warp(float x, float y, float scale, float amount, int seed)
    {
        Vec2F shift(Fbm(x/scale, y/scale, seed, 3), Fbm(x/scale + 31.7f, y/scale - 11.3f, seed + 1, 3));
        float length = shift.Length();
        if (length > 1.0f)
            shift /= length;

        return Vec2F(x, y) + shift*amount;
    }

    float RoundBox(const Vec2F& point, const Vec2F& center, const Vec2F& half, float radius)
    {
        float qx = std::abs(point.x - center.x) - half.x + radius;
        float qy = std::abs(point.y - center.y) - half.y + radius;
        float outside = Vec2F(Math::Max(qx, 0.0f), Math::Max(qy, 0.0f)).Length();
        return outside + Math::Min(Math::Max(qx, qy), 0.0f) - radius;
    }

    float RiseReach()
    {
        return kWarp + kLobes;
    }

    float RiseHeight(const Rise& rise, float x, float y)
    {
        if (rise.height <= 0.0f)
            return 0.0f;

        // The rounded top is a little larger than the ground the structures need, so its corners never cut into it; the
        // edge is taken at a bent point and set out by as much as the bend, so it never comes nearer than that either
        Vec2F center = (rise.min + rise.max)*0.5f;
        Vec2F half = (rise.max - rise.min)*0.5f;
        float radius = Math::Clamp01(rise.roundness)*Math::Min(half.x, half.y);
        Vec2F inflated = half + Vec2F(radius, radius)*0.3f;

        // A front kept near: the box widened by the whole radius at the sides instead, so its front corners stay in
        // while its front edge is the front of the ground the structures need
        bool nearFront = rise.frontReach < 0.5f;
        if (nearFront)
        {
            inflated = Vec2F(half.x + radius, half.y + radius*0.15f);
            center.y += radius*0.15f;
        }
        Vec2F bent = Warp(x, y, 1900.0f, kWarp, rise.seed + 101);
        float broad = Math::Clamp(0.15f + Fbm(x/2600.0f, y/2600.0f, rise.seed + 31, 2), 0.0f, 1.0f);
        float small = Math::Clamp(0.5f + 0.6f*Fbm(x/800.0f, y/800.0f, rise.seed + 37, 2), 0.0f, 1.0f);
        float lobes = broad*broad*650.0f + small*250.0f;

        // Towards the battery the edge may keep near the top: the ground before the structures takes no shots
        float ahead = Smooth((rise.min.y - y)/300.0f);
        float reach = Math::Lerp(1.0f, Math::Clamp01(rise.frontReach), ahead);
        if (ahead > 0.0f)
            bent.y = Math::Lerp(bent.y, y, ahead*(1.0f - reach));

        float distance = RoundBox(bent, center, inflated, radius) - (kWarp + lobes)*reach;

        // Not quite flat on top past the ground of the structures
        if (distance <= 0.0f)
        {
            float bumps = Fbm(x/700.0f, y/700.0f, rise.seed + 53, 3)*Math::Min(rise.height*0.05f, 30.0f)*(nearFront ? 0.4f : 1.0f);
            float before = nearFront ? Smooth((rise.min.y + 400.0f - y)/300.0f) : 0.0f;
            return rise.height + bumps*Smooth(-distance/500.0f)*(1.0f - before);
        }

        // The length of the slope by its side, longer and shorter by turns along the edge
        float qx = Math::Max(std::abs(bent.x - center.x) - inflated.x + radius, 0.0f);
        float qy = Math::Max(std::abs(bent.y - center.y) - inflated.y + radius, 0.0f);
        float along = qy*qy/(qx*qx + qy*qy + 0.001f);
        float length = Math::Lerp(rise.side, bent.y < center.y ? rise.front : rise.back, along);
        float variety = 0.35f + 2.2f*Smooth(0.45f + 0.8f*Fbm(x/1500.0f, y/1500.0f, rise.seed + 41, 3));
        length *= Math::Lerp(variety, Math::Clamp(variety, 0.75f, 1.25f), nearFront ? ahead*along : ahead*(1.0f - reach));
        float t = distance/Math::Max(length, 1.0f);

        // A scarp under the edge and a long foot, or a rounded shoulder over a steep foot. Before the battery a slope
        // steepest at its top and easing out below: whatever stands on it sees over it up to the top
        float shoulder = Math::Lerp(0.6f, 1.6f, Smooth(0.5f + 0.8f*Fbm(x/2200.0f, y/2200.0f, rise.seed + 47, 2)));
        float profile = 1.0f - Smooth(std::pow(Math::Min(t, 1.0f), shoulder));
        float facingFront = nearFront ? ahead*along : 0.0f;
        profile = Math::Lerp(profile, std::pow(1.0f - Math::Min(t, 1.0f), 1.35f), facingFront);

        if (rise.terraces > 0.0f)
        {
            float bench = rise.terraces*Smooth(0.6f + Fbm(x/1800.0f, y/1800.0f, rise.seed + 59, 2))*(1.0f - facingFront);
            const float steps = 3.0f;
            float level = std::floor(profile*steps);
            float stepped = (level + Smooth((profile*steps - level - 0.5f)*3.0f + 0.5f))/steps;
            profile = Math::Lerp(profile, stepped, bench);
        }

        // The earth washed down lies in a low fan past the foot; gullies and spurs run down the slope
        float fan = 1.0f - Smooth(t/1.7f);
        float middle = Math::Min(t, 1.0f);
        float gullies = (Ridged(bent.x/340.0f, bent.y/340.0f, rise.seed + 43, 2)*2.0f - 1.0f)*4.0f*middle*(1.0f - middle);
        return Math::Max(0.0f, rise.height*(0.92f*profile + 0.08f*fan + 0.07f*gullies*(1.0f - facingFront)));
    }

    void Erode(std::vector<float>& heights, int columns, int rows, float cell, const std::vector<float>& keep,
               int drops, int seed)
    {
        if (columns < 6 || rows < 6 || drops <= 0 || cell <= 0.0f || heights.size() != (size_t)(columns*rows))
            return;

        // In cells: the slopes the drops feel do not depend on the size of a cell
        std::vector<float> h(heights.size());
        for (size_t i = 0; i < heights.size(); i++)
            h[i] = heights[i]/cell;

        struct Tap { int dx, dy; float weight; };
        std::vector<Tap> brush;
        float brushSum = 0.0f;
        for (int dy = -2; dy <= 2; dy++)
        {
            for (int dx = -2; dx <= 2; dx++)
            {
                float weight = 2.5f - std::sqrt((float)(dx*dx + dy*dy));
                if (weight > 0.0f)
                {
                    brush.push_back({ dx, dy, weight });
                    brushSum += weight;
                }
            }
        }

        for (auto& tap : brush)
            tap.weight /= brushSum;

        UInt state = (UInt)seed*2654435761u + 12345u;
        auto random = [&]()
        {
            state = state*1664525u + 1013904223u;
            return (float)(state >> 8)/16777216.0f;
        };

        auto sample = [&](float px, float py, float& gx, float& gy)
        {
            int ix = (int)px, iy = (int)py;
            float fx = px - (float)ix, fy = py - (float)iy;
            int i = iy*columns + ix;
            float a = h[i], b = h[i + 1], c = h[i + columns], d = h[i + columns + 1];
            gx = (b - a)*(1.0f - fy) + (d - c)*fy;
            gy = (c - a)*(1.0f - fx) + (d - b)*fx;
            return a*(1.0f - fx)*(1.0f - fy) + b*fx*(1.0f - fy) + c*(1.0f - fx)*fy + d*fx*fy;
        };

        const float inertia = 0.1f;
        const float capacityFactor = 1.5f;
        const float minCapacity = 0.01f;
        const float depositSpeed = 0.3f;
        const float erodeSpeed = 0.2f;
        const float evaporate = 0.025f;
        const float gravity = 4.0f;
        const int lifetime = 40;

        for (int drop = 0; drop < drops; drop++)
        {
            float px = 2.0f + random()*(float)(columns - 5);
            float py = 2.0f + random()*(float)(rows - 5);
            float dx = 0.0f, dy = 0.0f, speed = 1.0f, water = 1.0f, sediment = 0.0f;
            for (int step = 0; step < lifetime; step++)
            {
                int ix = (int)px, iy = (int)py;
                float fx = px - (float)ix, fy = py - (float)iy;
                float gx, gy;
                float height = sample(px, py, gx, gy);

                dx = dx*inertia - gx*(1.0f - inertia);
                dy = dy*inertia - gy*(1.0f - inertia);
                float length = std::sqrt(dx*dx + dy*dy);
                if (length < 1e-5f)
                    break;

                dx /= length;
                dy /= length;
                px += dx;
                py += dy;
                if (px < 2.0f || py < 2.0f || px >= (float)(columns - 3) || py >= (float)(rows - 3))
                    break;

                float ngx, ngy;
                float delta = sample(px, py, ngx, ngy) - height;
                float capacity = Math::Max(-delta*speed*water*capacityFactor, minCapacity);
                int i = iy*columns + ix;
                if (sediment > capacity || delta > 0.0f)
                {
                    float amount = delta > 0.0f ? Math::Min(delta, sediment) : (sediment - capacity)*depositSpeed;
                    sediment -= amount;
                    h[i] += amount*(1.0f - fx)*(1.0f - fy);
                    h[i + 1] += amount*fx*(1.0f - fy);
                    h[i + columns] += amount*(1.0f - fx)*fy;
                    h[i + columns + 1] += amount*fx*fy;
                }
                else
                {
                    float amount = Math::Min((capacity - sediment)*erodeSpeed, -delta);
                    for (auto& tap : brush)
                    {
                        int k = (iy + tap.dy)*columns + ix + tap.dx;
                        h[k] -= amount*tap.weight;
                    }

                    sediment += amount;
                }

                speed = std::sqrt(Math::Max(0.0f, speed*speed - delta*gravity));
                water *= 1.0f - evaporate;
            }
        }

        for (size_t i = 0; i < heights.size(); i++)
        {
            float kept = i < keep.size() ? Math::Clamp01(keep[i]) : 0.0f;
            if (kept < 1.0f)
                heights[i] = Math::Lerp(h[i]*cell, heights[i], kept);
        }
    }
}
