#include "o2/stdafx.h"
#include <gtest/gtest.h>

#include "Castle/FlagCloth.h"

namespace
{
    Vec3F ClothPoint(const FlagCloth& cloth, int vertex)
    {
        std::vector<Vertex> vertices((size_t)FlagCloth::GetVertexCount());
        std::vector<VertexIndex> indexes((size_t)FlagCloth::GetTrianglesCount()*3);
        cloth.Fill(vertices.data(), indexes.data(), 0, RectF(0.0f, 1.0f, 1.0f, 0.0f));

        const Vertex& front = vertices[(size_t)vertex];
        const Vertex& back = vertices[(size_t)(vertex + FlagCloth::columns*FlagCloth::rows)];
        return Vec3F((front.x + back.x)*0.5f, (front.y + back.y)*0.5f, (front.z + back.z)*0.5f);
    }
}

TEST(FlagCloth, HoistStaysOnThePoleAndTheFlyBlowsDownwind)
{
    FlagCloth cloth;
    Vec3F top(0.0f, 0.0f, 100.0f);
    cloth.Create(top, Vec3F(0.0f, 1.0f, 0.0f), 30.0f, 20.0f, 0, Color4::White(), Color4::Red());

    FlagCloth::Wind wind;
    for (int frame = 0; frame < 240; frame++)
    {
        cloth.Pin(top, Vec3F(0.0f, 0.0f, -1.0f));
        cloth.Update(1.0f/60.0f, (float)frame/60.0f, wind);
    }

    Vec3F hoist = ClothPoint(cloth, 0);
    EXPECT_NEAR(hoist.x, top.x, 0.01f);
    EXPECT_NEAR(hoist.y, top.y, 0.01f);
    EXPECT_NEAR(hoist.z, top.z, 0.01f);

    Vec3F fly = ClothPoint(cloth, FlagCloth::columns - 1);
    EXPECT_GT(fly.x, 15.0f);
    EXPECT_LT((fly - top).Length(), 30.0f*1.2f);
    EXPECT_TRUE(std::isfinite(fly.x) && std::isfinite(fly.y) && std::isfinite(fly.z));
}

TEST(FlagCloth, ReleasedClothFallsToTheGround)
{
    FlagCloth cloth;
    Vec3F top(0.0f, 0.0f, 100.0f);
    cloth.Create(top, Vec3F(1.0f, 0.0f, 0.0f), 30.0f, 20.0f, 2, Color4::White(), Color4::Red());
    cloth.Release();

    FlagCloth::Wind wind;
    for (int frame = 0; frame < 600; frame++)
        cloth.Update(1.0f/60.0f, (float)frame/60.0f, wind);

    EXPECT_TRUE(cloth.IsLoose());
    EXPECT_NEAR(cloth.GetLooseTime(), 10.0f, 0.01f);
    for (int vertex = 0; vertex < FlagCloth::columns*FlagCloth::rows; vertex++)
        EXPECT_LT(ClothPoint(cloth, vertex).z, wind.ground + 2.0f);
}
