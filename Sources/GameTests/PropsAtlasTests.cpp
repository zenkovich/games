#include "o2/stdafx.h"
#include <gtest/gtest.h>

#include "o2/Assets/Assets.h"
#include "o2/Utils/Bitmap/Bitmap.h"
#include "Render/SceneLighting.h"

using namespace o2;

// The props of the tiles IsCutPropsU calls solid are drawn without the cut-out: none of their texels may be a hole
TEST(PropsAtlas, CutTilesAreTheOnesWithHoles)
{
    Bitmap atlas;
    ASSERT_TRUE(atlas.Load(o2Assets.GetAssetsPath() + "Terrain/props_atlas.png"));
    ASSERT_EQ(atlas.GetFormat(), PixelFormat::R8G8B8A8);

    const int tileSize = 256;
    Vec2I size = atlas.GetSize();
    ASSERT_EQ(size, Vec2I(tileSize*8, tileSize*8));

    const UInt8* data = atlas.GetData();
    for (int tile = 0; tile < 32; tile++)
    {
        // The rows of a bitmap go from the bottom; a tile keeps its smaller levels below it
        int left = (tile%8)*tileSize, bottom = size.y - (tile/8 + 1)*2*tileSize;
        int holes = 0;
        for (int y = bottom; y < bottom + 2*tileSize; y++)
        {
            for (int x = left; x < left + tileSize; x++)
                holes += data[(y*size.x + x)*4 + 3] < 128 ? 1 : 0;
        }

        float u = SceneLighting::PropsU((SceneLighting::PropsTile)0, 0.5f) + (float)tile*16.0f;
        EXPECT_EQ(holes > 0, SceneLighting::IsCutPropsU(u)) << "tile " << tile << ", holes " << holes;
    }
}
