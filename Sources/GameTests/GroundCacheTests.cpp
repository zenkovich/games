#include "o2/stdafx.h"
#include <gtest/gtest.h>

#include "Render/GroundCache.h"

#include <climits>
#include <vector>

namespace
{
    // The texture of a square as the GPU keeps it: every slot remembers the texel of the world baked into it last
    struct Wrapped
    {
        std::vector<Vec2I> held = std::vector<Vec2I>((size_t)GroundCache::side*GroundCache::side,
                                                     Vec2I(INT_MIN, INT_MIN));

        static int Slot(int value)
        {
            int slot = value % GroundCache::side;
            return slot < 0 ? slot + GroundCache::side : slot;
        }

        void Bake(const GroundCache::Strip& strip)
        {
            for (int y = strip.y0; y < strip.y1; y++)
            {
                for (int x = strip.x0; x < strip.x1; x++)
                    held[(size_t)(Slot(y)*GroundCache::side + Slot(x))] = Vec2I(x, y);
            }
        }

        int Stale(const GroundCache::Square& square) const
        {
            int stale = 0;
            for (int y = square.origin.y; y < square.origin.y + GroundCache::side; y++)
            {
                for (int x = square.origin.x; x < square.origin.x + GroundCache::side; x++)
                    stale += held[(size_t)(Slot(y)*GroundCache::side + Slot(x))] != Vec2I(x, y) ? 1 : 0;
            }

            return stale;
        }
    };

    int PlanAndBake(GroundCache::Square& square, const Vec2I& wanted, int budget, Wrapped& texture)
    {
        Vector<GroundCache::Strip> strips;
        int used = GroundCache::Plan(square, wanted, budget, strips);
        int texels = 0;
        for (auto& strip : strips)
        {
            texture.Bake(strip);
            texels += strip.Texels();
        }

        EXPECT_EQ(used, texels);
        EXPECT_LE(used, budget);
        return used;
    }
}

TEST(GroundCache, NewSquareIsBakedInRowsWithinTheBudget)
{
    GroundCache::Square square;
    Wrapped texture;
    int frames = 0;
    while (!square.baked && frames < 100)
    {
        EXPECT_FALSE(square.baked);
        PlanAndBake(square, Vec2I(-512, 96), GroundCache::budget, texture);
        frames++;
    }

    EXPECT_EQ(frames, GroundCache::side/GroundCache::band);
    EXPECT_EQ(square.origin, Vec2I(-512, 96));
    EXPECT_EQ(texture.Stale(square), 0);
}

TEST(GroundCache, SquareFollowsByStripsAndStaysWhole)
{
    GroundCache::Square square;
    Wrapped texture;
    while (!square.baked)
        PlanAndBake(square, Vec2I(0, 0), GroundCache::budget, texture);

    // Moves of every size and sign, across the wraps of the texture: after each frame the square holds its own ground
    const Vec2I path[] = { Vec2I(48, 0), Vec2I(48, -16), Vec2I(400, 304), Vec2I(-704, 528), Vec2I(-704, 528),
                           Vec2I(-1600, -896), Vec2I(-1584, -912), Vec2I(2048, 2048) };
    for (const Vec2I& wanted : path)
    {
        for (int frame = 0; frame < 40 && (square.origin != wanted || !square.baked); frame++)
        {
            PlanAndBake(square, wanted, GroundCache::budget, texture);
            if (square.baked)
                ASSERT_EQ(texture.Stale(square), 0) << "toward " << wanted.x << ", " << wanted.y;
        }

        EXPECT_EQ(square.origin, wanted);
        EXPECT_TRUE(square.baked);
    }
}

TEST(GroundCache, SmallMoveBakesOnlyANarrowStrip)
{
    GroundCache::Square square;
    Wrapped texture;
    while (!square.baked)
        PlanAndBake(square, Vec2I(0, 0), GroundCache::budget, texture);

    Vector<GroundCache::Strip> strips;
    int used = GroundCache::Plan(square, Vec2I(16, 0), GroundCache::budget, strips);
    ASSERT_EQ(strips.Count(), 1);
    EXPECT_EQ(strips[0], (GroundCache::Strip{ GroundCache::side, 0, GroundCache::side + 16, GroundCache::side }));
    EXPECT_EQ(used, 16*GroundCache::side);

    // Nothing to bake while the square stands, nothing at all without a budget
    strips.Clear();
    EXPECT_EQ(GroundCache::Plan(square, Vec2I(16, 0), GroundCache::budget, strips), 0);
    EXPECT_EQ(GroundCache::Plan(square, Vec2I(64, 0), 0, strips), 0);
    EXPECT_TRUE(strips.IsEmpty());
    EXPECT_EQ(square.origin, Vec2I(16, 0));
}

TEST(GroundCache, CornerHoldsThePointInTheMiddleByWholeSteps)
{
    EXPECT_EQ(GroundCache::CornerFor(Vec2F(0.0f, 0.0f), 1.0f), Vec2I(-512, -512));
    EXPECT_EQ(GroundCache::CornerFor(Vec2F(10.5f, -3.2f), 1.0f), Vec2I(-512, -528));
    EXPECT_EQ(GroundCache::CornerFor(Vec2F(4000.0f, 1000.0f), 2.0f), Vec2I(1488, -16));
}
