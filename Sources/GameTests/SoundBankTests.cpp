#include "o2/stdafx.h"
#include "gtest/gtest.h"

#include "Effects/SoundBank.h"

// A cue never plays the same variant twice in a row, and every variant comes in its turn
TEST(SoundBank, VariantsNeverRepeatInARow)
{
    for (int count = 2; count <= 6; count++)
    {
        std::vector<int> played(count, 0);
        int last = -1;
        for (int i = 0; i < 400; i++)
        {
            int variant = SoundBank::PickVariant(count, last);
            ASSERT_GE(variant, 0);
            ASSERT_LT(variant, count);
            ASSERT_NE(variant, last);
            played[variant]++;
            last = variant;
        }

        for (int n : played)
            EXPECT_GT(n, 400/count/3);
    }

    EXPECT_EQ(SoundBank::PickVariant(1, 0), 0);
}

// A variant whose pack has not come is skipped: the others play, none at all gives -1
TEST(SoundBank, VariantsNotHereAreSkipped)
{
    for (int i = 0; i < 200; i++)
    {
        int variant = SoundBank::PickReadyVariant({ false, true, false, true }, 1);
        ASSERT_EQ(variant, 3);
    }

    EXPECT_EQ(SoundBank::PickReadyVariant({ true, false }, 0), 0);
    EXPECT_EQ(SoundBank::PickReadyVariant({ false, false }, -1), -1);
    EXPECT_EQ(SoundBank::PickReadyVariant({}, -1), -1);
}
