#pragma once

#include "o2/Utils/Math/Vector2.h"

#include <vector>

using namespace o2;

// Ground shapes of a level, scene-free for testing: gridless noise, raised grounds under structures, erosion
namespace TerrainShape
{
    // Smooth gradient noise, about -1..1
    float Noise(float x, float y, int seed);

    // Octaves of the noise, each turned against the one before: about -1..1
    float Fbm(float x, float y, int seed, int octaves = 4);

    // Crests of the noise: 0 in the hollows .. 1 along the crests
    float Ridged(float x, float y, int seed, int octaves = 3);

    // The point shifted by the noise, never farther than amount: straight lines of a shape taken there bend
    Vec2F Warp(float x, float y, float scale, float amount, int seed);

    // Signed distance to a box with rounded corners
    float RoundBox(const Vec2F& point, const Vec2F& center, const Vec2F& half, float radius);

    // A raised ground: a flat top the structures need, its slopes down to the plain of their own steepness and look
    struct Rise
    {
        Vec2F min;                // The ground on the top the structures need flat
        Vec2F max;
        float height = 0.0f;      // Height over the plain
        float side = 500.0f;      // Lengths of the slopes down to the plain: at the sides,
        float front = 500.0f;     // ... towards the battery (smaller y)
        float back = 500.0f;      // ... and behind
        float roundness = 0.6f;   // Radius of the corners by the smaller half of the top: 0 - a box, 1 - an oval
        float terraces = 0.0f;    // Benches along the slopes, 0..1
        float frontReach = 1.0f;  // How far the edge may wander out towards the battery, 0..1: 0 - the foot of what
                                  // stands on the top stays in sight from below
        int   seed = 0;
    };

    // How far past the top a raised ground may reach out at most: its edge bends and wanders out by this much
    float RiseReach();

    // Height of a raised ground at the point: full height under the structures, a wandering edge, varied slopes
    float RiseHeight(const Rise& rise, float x, float y);

    // Rain erosion of a height grid: gullies and fans; keep - share of its height each point keeps, 0..1
    void Erode(std::vector<float>& heights, int columns, int rows, float cell, const std::vector<float>& keep,
               int drops, int seed);
}
