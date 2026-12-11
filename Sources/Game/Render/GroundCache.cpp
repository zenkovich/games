#include "o2/stdafx.h"
#include "GroundCache.h"

#include "Render/SceneLighting.h"
#include "o2/Render/Camera.h"
#include "o2/Render/Render.h"

#include <cmath>

namespace
{
    int FloorDiv(int value, int divisor)
    {
        return value >= 0 ? value/divisor : -((-value + divisor - 1)/divisor);
    }

    int WholeSteps(int texels)
    {
        return texels >= 0 ? texels/GroundCache::step*GroundCache::step : -(-texels/GroundCache::step*GroundCache::step);
    }

    // The narrowest strip target a move fits in
    int StripWidth(int texels)
    {
        int width = GroundCache::step;
        while (width < texels)
            width *= 2;

        return Math::Min(width, GroundCache::band);
    }

    // Looks straight down on the world rectangle: its x to the right, its y up
    Camera TopDown(const Vec2F& low, const Vec2F& high)
    {
        const float height = 100000.0f;
        Camera camera = Camera::Orthographic3D(high.x - low.x, high.y - low.y, 1.0f, height*2.0f);
        camera.SetPosition(Vec3F((low.x + high.x)*0.5f, (low.y + high.y)*0.5f, height));
        return camera;
    }
}

int GroundCache::Plan(Square& square, const Vec2I& wanted, int budget, Vector<Strip>& strips)
{
    int used = 0;
    Vec2I shift = wanted - square.origin;
    bool far = Math::Abs(shift.x) >= side || Math::Abs(shift.y) >= side;
    if ((!square.baked && !square.rebuilding) || far)
    {
        square.origin = wanted;
        square.baked = false;
        square.rebuilding = true;
        square.rows = 0;
    }

    if (square.rebuilding)
    {
        while (square.rows < side && used + side*band <= budget)
        {
            int rows = Math::Min(band, side - square.rows);
            strips.Add({ square.origin.x, square.origin.y + square.rows, square.origin.x + side,
                         square.origin.y + square.rows + rows });
            square.rows += rows;
            used += side*rows;
        }

        if (square.rows >= side)
        {
            square.rebuilding = false;
            square.baked = true;
        }

        return used;
    }

    // The columns it moves onto, then the rows over the columns it stands on after that; a strip wider than the move
    // bakes again some texels it holds, to the same colors
    int moveX = WholeSteps(Math::Clamp(wanted.x - square.origin.x, -band, band));
    if (moveX != 0 && used + StripWidth(Math::Abs(moveX))*side <= budget)
    {
        int width = StripWidth(Math::Abs(moveX));
        int x0 = moveX > 0 ? square.origin.x + side + moveX - width : square.origin.x + moveX;
        strips.Add({ x0, square.origin.y, x0 + width, square.origin.y + side });
        square.origin.x += moveX;
        used += width*side;
    }

    int moveY = WholeSteps(Math::Clamp(wanted.y - square.origin.y, -band, band));
    if (moveY != 0 && used + StripWidth(Math::Abs(moveY))*side <= budget)
    {
        int width = StripWidth(Math::Abs(moveY));
        int y0 = moveY > 0 ? square.origin.y + side + moveY - width : square.origin.y + moveY;
        strips.Add({ square.origin.x, y0, square.origin.x + side, y0 + width });
        square.origin.y += moveY;
        used += width*side;
    }

    return used;
}

Vec2I GroundCache::CornerFor(const Vec2F& middle, float texel)
{
    auto corner = [texel](float value)
    {
        int texels = (int)std::floor(value/texel) - side/2;
        return FloorDiv(texels, step)*step;
    };

    return Vec2I(corner(middle.x), corner(middle.y));
}

void GroundCache::Reset()
{
    for (auto& square : mSquares)
        square = Square();

    mReady = false;
}

void GroundCache::Update(const Vec3F& eye, const Vec3F& look, const Vec2F& groundMiddle, float finest,
                         const Ref<Material>& bake, int texels)
{
    mQuads.Clear();
    if (!bake)
        return;

    if (finest != mFinest)
    {
        Reset();
        mFinest = finest;
    }

    for (int i = 0; i < rings; i++)
    {
        if (mTextures[i])
            continue;

        mTextures[i] = TextureRef(Vec2I(side, side), TextureFormat::R8G8B8A8, Texture::Usage::RenderTarget);
        if (!mTextures[i])
            return;

        mTextures[i]->SetDepthKept(false);
        mTextures[i]->SetWrap(Texture::Wrap::Repeat);
    }

    // The squares lie ahead of the eye: the near ground the view sees lies there
    Vec2F ahead(look.x, look.y);
    ahead = ahead.Length() > 0.1f ? ahead.Normalized() : Vec2F();

    int left = texels;
    Vector<Strip> strips;
    for (int i = 0; i < rings && left > 0; i++)
    {
        float texel = mFinest*(float)(1 << i);
        Vec2F middle = i == rings - 1 ? groundMiddle : Vec2F(eye.x, eye.y) + ahead*(texel*(float)side*0.4f);

        strips.Clear();
        left -= Plan(mSquares[i], CornerFor(middle, texel), left, strips);
        for (auto& strip : strips)
            BakeStrip(i, strip, bake);
    }

    bool all = true;
    for (auto& square : mSquares)
        all = all && square.baked;

    mReady = (mReady || all) && mSquares[rings - 1].baked;
}

bool GroundCache::IsReady() const
{
    return mReady;
}

const TextureRef& GroundCache::GetTexture(int ring) const
{
    return mTextures[ring];
}

void GroundCache::FillValues(Vector<float>& values, float shift, float across) const
{
    values.Clear();
    for (int i = 0; i < rings; i++)
    {
        float texel = mFinest*(float)(1 << i);
        values.Add((float)mSquares[i].origin.x*texel);
        values.Add((float)mSquares[i].origin.y*texel);
        values.Add(1.0f/(texel*(float)side));
        values.Add(mSquares[i].baked ? 1.0f : 0.0f);
    }

    values.Add(1.0f/mFinest);
    values.Add(shift);
    values.Add(across);
    values.Add(0.0f);
}

TextureRef GroundCache::StripTarget(const Vec2I& size)
{
    for (auto& target : mStrips)
    {
        if (target->GetSize() == size)
            return target;
    }

    TextureRef target(size, TextureFormat::R8G8B8A8, Texture::Usage::RenderTarget);
    if (!target)
        return target;

    target->SetDepthKept(false);
    mStrips.Add(target);
    return target;
}

void GroundCache::BakeStrip(int ring, const Strip& strip, const Ref<Material>& bake)
{
    TextureRef target = StripTarget(Vec2I(strip.x1 - strip.x0, strip.y1 - strip.y0));
    if (!target)
        return;

    float texel = mFinest*(float)(1 << ring);
    Vec2F low((float)strip.x0*texel, (float)strip.y0*texel);
    Vec2F high((float)strip.x1*texel, (float)strip.y1*texel);

    Ref<Material> previousOverride = o2Render.GetOverrideMaterial();
    o2Render.SetOverrideMaterial(nullptr);
    o2Render.SetDepthTestEnabled(false);

    o2Render.PushRenderTargets({ target });
    o2Render.SetCamera(TopDown(low, high));
    int patches = SceneLighting::BakeGround(bake, low, high);
    o2Render.PopRenderTargets();

    // No ground yet: the square is baked again once it is there
    if (patches < 0)
    {
        mSquares[ring] = Square();
        o2Render.SetOverrideMaterial(previousOverride);
        return;
    }


    // The strip goes into every wrap of the texture it lies over: there the wrap is seen from above as a whole
    UInt white = Color4::White().ABGR();
    for (int tileY = FloorDiv(strip.y0, side); tileY*side < strip.y1; tileY++)
    {
        for (int tileX = FloorDiv(strip.x0, side); tileX*side < strip.x1; tileX++)
        {
            int x0 = Math::Max(strip.x0, tileX*side), x1 = Math::Min(strip.x1, (tileX + 1)*side);
            int y0 = Math::Max(strip.y0, tileY*side), y1 = Math::Min(strip.y1, (tileY + 1)*side);

            auto quad = mmake<Mesh>(target, 4, 2);
            Vertex* vertices = quad->GetVertices<Vertex>();
            auto corner = [&](int x, int y)
            {
                return Vertex((float)x*texel, (float)y*texel, 0.0f, white,
                              (float)(x - strip.x0)/(float)(strip.x1 - strip.x0),
                              (float)(y - strip.y0)/(float)(strip.y1 - strip.y0));
            };

            vertices[0] = corner(x0, y1);
            vertices[1] = corner(x1, y1);
            vertices[2] = corner(x1, y0);
            vertices[3] = corner(x0, y0);

            VertexIndex* indexes = quad->GetIndexes();
            const VertexIndex triangles[6] = { 0, 1, 2, 0, 2, 3 };
            for (int i = 0; i < 6; i++)
                indexes[i] = triangles[i];

            quad->vertexCount = 4;
            quad->polyCount = 2;

            Vec2F tileLow((float)(tileX*side)*texel, (float)(tileY*side)*texel);
            o2Render.PushRenderTargets({ mTextures[ring] });
            o2Render.SetCamera(TopDown(tileLow, tileLow + Vec2F((float)side*texel, (float)side*texel)));
            quad->Draw();
            o2Render.PopRenderTargets();
            mQuads.Add(quad);
        }
    }

    o2Render.SetOverrideMaterial(previousOverride);
}
