#include "o2/stdafx.h"
#include "gtest/gtest.h"

#include "Castle/TerrainShape.h"

// A raised ground keeps its full height over all the ground the structures need, whatever its edge does
TEST(TerrainShape, RiseCarriesItsTop)
{
    for (int seed = 0; seed < 6; seed++)
    {
        TerrainShape::Rise rise;
        rise.min = Vec2F(-900.0f, 0.0f);
        rise.max = Vec2F(900.0f, 2600.0f);
        rise.height = 400.0f;
        rise.roundness = 0.9f;
        rise.terraces = 0.5f;
        rise.frontReach = seed % 2 == 0 ? 1.0f : 0.2f;
        rise.seed = seed*31;
        for (float x = rise.min.x; x <= rise.max.x; x += 100.0f)
        {
            for (float y = rise.min.y; y <= rise.max.y; y += 100.0f)
                ASSERT_GE(TerrainShape::RiseHeight(rise, x, y), rise.height - 20.01f) << seed << " " << x << " " << y;
        }

        float reach = TerrainShape::RiseReach() + rise.back*2.6f*1.7f + 1.0f;
        EXPECT_EQ(TerrainShape::RiseHeight(rise, 0.0f, rise.max.y + reach), 0.0f);
    }
}

// Its edge is no box: along a side the slope starts at different distances from the top
TEST(TerrainShape, RiseEdgeWanders)
{
    TerrainShape::Rise rise;
    rise.min = Vec2F(-900.0f, 0.0f);
    rise.max = Vec2F(900.0f, 2600.0f);
    rise.height = 400.0f;
    rise.seed = 7;

    float nearest = 1e9f, farthest = 0.0f;
    for (float y = 0.0f; y <= 2600.0f; y += 100.0f)
    {
        float edge = 0.0f;
        while (TerrainShape::RiseHeight(rise, rise.max.x + edge, y) > rise.height*0.5f && edge < 4000.0f)
            edge += 20.0f;

        nearest = Math::Min(nearest, edge);
        farthest = Math::Max(farthest, edge);
    }

    EXPECT_GT(farthest - nearest, 250.0f);
}

TEST(TerrainShape, NoiseStaysInRange)
{
    float low = 0.0f, high = 0.0f;
    for (int i = 0; i < 4000; i++)
    {
        float x = (float)(i % 97)*0.37f, y = (float)(i/97)*0.41f;
        float value = TerrainShape::Fbm(x, y, 3);
        low = Math::Min(low, value);
        high = Math::Max(high, value);
        float ridged = TerrainShape::Ridged(x, y, 5);
        ASSERT_GE(ridged, 0.0f);
        ASSERT_LE(ridged, 1.0f);
        ASSERT_LE((TerrainShape::Warp(x*100.0f, y*100.0f, 300.0f, 50.0f, 1) - Vec2F(x*100.0f, y*100.0f)).Length(),
                  50.01f);
    }

    EXPECT_LT(low, -0.4f);
    EXPECT_GT(high, 0.4f);
    EXPECT_GT(low, -1.6f);
    EXPECT_LT(high, 1.6f);
}

// Rain wears a slope, but the points kept keep their heights exactly
TEST(TerrainShape, ErosionKeepsWhatItMust)
{
    const int columns = 60, rows = 60;
    std::vector<float> heights(columns*rows), keep(columns*rows, 0.0f);
    for (int r = 0; r < rows; r++)
    {
        for (int c = 0; c < columns; c++)
        {
            heights[r*columns + c] = 1500.0f*std::exp(-((c - 30)*(c - 30) + (r - 30)*(r - 30))/200.0f) +
                                     40.0f*TerrainShape::Noise(c*0.3f, r*0.3f, 2);
            if (c < 10)
                keep[r*columns + c] = 1.0f;
        }
    }

    std::vector<float> before = heights;
    TerrainShape::Erode(heights, columns, rows, 150.0f, keep, 4000, 9);
    float changed = 0.0f;
    for (int i = 0; i < columns*rows; i++)
    {
        if (keep[i] >= 1.0f)
            ASSERT_EQ(heights[i], before[i]);
        else
            changed = Math::Max(changed, std::abs(heights[i] - before[i]));
    }

    EXPECT_GT(changed, 5.0f);
}
