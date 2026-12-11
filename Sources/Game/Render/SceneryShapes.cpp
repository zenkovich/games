#include "o2/stdafx.h"
#include "SceneryShapes.h"

#include <cmath>

namespace SceneryShapes
{
    namespace
    {
        float Hash(float x, float y, float seed)
        {
            float value = std::sin(x*127.1f + y*311.7f + seed*74.7f)*43758.5453f;
            return value - std::floor(value);
        }

        float Repeats(float length, float tileSize)
        {
            return Math::Max(1.0f, std::round(length/Math::Max(tileSize, 1.0f)));
        }

        void Ellipsoid(Builder& b, const Frame& f, const Vec3F& center, const Vec3F& radii, int rings, int segments,
                       const Color4& bottom, const Color4& top, float bumps, float seed)
        {
            UInt first = (UInt)b.vertices.size();
            float around = Repeats(2.0f*Math::PI()*Math::Max(radii.x, radii.y)*f.scale, b.tileSize);
            float down = Math::PI()*radii.z*f.scale/Math::Max(b.tileSize, 1.0f);
            for (int i = 0; i <= rings; i++)
            {
                float theta = Math::PI()*(float)i/(float)rings;
                float z = std::cos(theta);
                float r = std::sin(theta);
                for (int j = 0; j <= segments; j++)
                {
                    float phi = 2.0f*Math::PI()*(float)j/(float)segments;
                    Vec3F direction(r*std::cos(phi), r*std::sin(phi), z);
                    bool pole = i == 0 || i == rings;
                    float bump = 1.0f + bumps*(Hash((float)i, pole ? 0.0f : (float)(j % segments), seed) - 0.5f)*2.0f;
                    Vec3F local = center + Vec3F(direction.x*radii.x, direction.y*radii.y, direction.z*radii.z)*bump;
                    Vec3F normal = Vec3F(direction.x/radii.x, direction.y/radii.y, direction.z/radii.z).Normalized();
                    b.Add(f.Point(local), f.Normal(normal), Mix(bottom, top, z*0.5f + 0.5f),
                          around*(float)j/(float)segments, down*(float)i/(float)rings);
                }
            }

            UInt row = (UInt)segments + 1;
            for (int i = 0; i < rings; i++)
            {
                for (int j = 0; j < segments; j++)
                {
                    UInt a = first + (UInt)i*row + (UInt)j;
                    b.Triangle(a, a + 1, a + row + 1);
                    b.Triangle(a, a + row + 1, a + row);
                }
            }
        }

        void Cone(Builder& b, const Frame& f, const Vec3F& base, float radius, float height, int segments,
                  const Color4& bottom, const Color4& tip, float seed)
        {
            UInt first = (UInt)b.vertices.size();
            float slope = radius/Math::Max(height, 0.01f);
            float around = Repeats(2.0f*Math::PI()*radius*f.scale, b.tileSize);
            float slant = std::sqrt(radius*radius + height*height)*f.scale/Math::Max(b.tileSize, 1.0f);
            for (int j = 0; j <= segments; j++)
            {
                float phi = 2.0f*Math::PI()*(float)j/(float)segments;
                float wobble = 1.0f + 0.12f*(Hash((float)(j % segments), 3.0f, seed) - 0.5f);
                Vec3F normal = Vec3F(std::cos(phi), std::sin(phi), slope).Normalized();
                Vec3F rim = base + Vec3F(std::cos(phi)*radius*wobble, std::sin(phi)*radius*wobble, 0.0f);
                b.Add(f.Point(rim), f.Normal(normal), bottom, around*(float)j/(float)segments, slant);
            }

            for (int j = 0; j < segments; j++)
            {
                float phi = 2.0f*Math::PI()*((float)j + 0.5f)/(float)segments;
                Vec3F normal = Vec3F(std::cos(phi), std::sin(phi), slope).Normalized();
                float u = around*((float)j + 0.5f)/(float)segments;
                UInt top = b.Add(f.Point(base + Vec3F(0.0f, 0.0f, height)), f.Normal(normal), tip, u, 0.0f);
                b.Triangle(first + (UInt)j, first + (UInt)j + 1, top);
            }

            // The underside, so it does not show hollow from below
            UInt middle = b.Add(f.Point(base), f.Normal(Vec3F(0.0f, 0.0f, -1.0f)), Shade(bottom, 0.7f));
            for (int j = 0; j < segments; j++)
                b.Triangle(first + (UInt)j + 1, first + (UInt)j, middle);
        }

        void Box(Builder& b, const Frame& f, const Vec3F& center, const Vec3F& half, const Quat& turn,
                 const Color4& color)
        {
            static const int faces[6][4] = { { 0, 1, 3, 2 }, { 4, 6, 7, 5 }, { 0, 4, 5, 1 }, { 2, 3, 7, 6 },
                                             { 0, 2, 6, 4 }, { 1, 5, 7, 3 } };
            static const Vec3F normals[6] = { Vec3F(-1, 0, 0), Vec3F(1, 0, 0), Vec3F(0, -1, 0), Vec3F(0, 1, 0),
                                              Vec3F(0, 0, -1), Vec3F(0, 0, 1) };

            Vec3F corners[8];
            Vec3F locals[8];
            for (int i = 0; i < 8; i++)
            {
                locals[i] = Vec3F((i & 4) ? half.x : -half.x, (i & 2) ? half.y : -half.y, (i & 1) ? half.z : -half.z);
                corners[i] = f.Point(center + turn*locals[i]);
            }

            float toTile = f.scale/Math::Max(b.tileSize, 1.0f);
            for (int face = 0; face < 6; face++)
            {
                Vec3F normal = f.Normal(turn*normals[face]);
                Color4 shade = Shade(color, face == 5 ? 1.06f : (face == 4 ? 0.7f : 0.94f));
                UInt first = (UInt)b.vertices.size();
                for (int k = 0; k < 4; k++)
                {
                    const Vec3F& local = locals[faces[face][k]];
                    float across = face < 2 ? local.y + half.y : local.x + half.x;
                    float along = face < 4 ? half.z - local.z : local.y + half.y;
                    b.Add(corners[faces[face][k]], normal, shade, across*toTile, along*toTile);
                }

                b.Triangle(first, first + 1, first + 2);
                b.Triangle(first, first + 2, first + 3);
            }
        }

        void Quad(Builder& b, const Frame& f, const Vec3F& p0, const Vec3F& p1, const Vec3F& p2, const Vec3F& p3,
                  const Vec3F& outward, const Color4& color, const Color4& farColor)
        {
            Vec3F normal = (p1 - p0).Cross(p2 - p0).Normalized();
            bool flip = normal.Dot(outward) < 0.0f;
            if (flip)
                normal = normal*-1.0f;

            Vec3F e1 = (p1 - p0).Normalized();
            Vec3F e2 = (p3 - p0) - e1*(p3 - p0).Dot(e1);
            e2 = e2.SqrLength() > 1e-12f ? e2.Normalized() : normal.Cross(e1);
            const Vec3F* points[4] = { &p0, &p1, &p2, &p3 };
            float across[4], along[4];
            float leastAcross = 1e9f, leastAlong = 1e9f;
            for (int k = 0; k < 4; k++)
            {
                across[k] = (*points[k] - p0).Dot(e1)*f.scale/Math::Max(b.tileSize, 1.0f);
                along[k] = (*points[k] - p0).Dot(e2)*f.scale/Math::Max(b.tileSize, 1.0f);
                leastAcross = Math::Min(leastAcross, across[k]);
                leastAlong = Math::Min(leastAlong, along[k]);
            }

            UInt first = (UInt)b.vertices.size();
            for (int k = 0; k < 4; k++)
            {
                b.Add(f.Point(*points[k]), f.Normal(normal), k < 2 ? color : farColor, across[k] - leastAcross,
                      along[k] - leastAlong);
            }
            if (flip)
            {
                b.Triangle(first, first + 2, first + 1);
                b.Triangle(first, first + 3, first + 2);
            }
            else
            {
                b.Triangle(first, first + 1, first + 2);
                b.Triangle(first, first + 2, first + 3);
            }
        }

        void Sheet(Builder& b, const Frame& f, const Vec3F& p0, const Vec3F& p1, const Vec3F& p2, const Vec3F& p3,
                   const Vec3F& facing, const Color4& color)
        {
            Vec3F back = facing*-0.03f;
            Quad(b, f, p0, p1, p2, p3, facing, color, color);
            Quad(b, f, p0 + back, p1 + back, p2 + back, p3 + back, facing*-1.0f, Shade(color, 0.85f),
                 Shade(color, 0.85f));
        }

        void GableRoof(Builder& b, const Frame& f, float halfX, float halfY, float top, const HouseLook& look)
        {
            float rise = halfY*look.rise;
            float over = 0.4f;
            float ridge = top + rise;
            float eaveY = halfY + over;
            float eaveZ = top - over*look.rise;
            float endX = halfX + over*0.75f;
            Color4 gable = Shade(look.walls, 0.96f);

            b.Paint(look.wallTile, look.wallSize*f.scale);
            for (int end = -1; end <= 1; end += 2)
            {
                float x = halfX*(float)end;
                Vec3F normal((float)end, 0.0f, 0.0f);
                Quad(b, f, Vec3F(x, -halfY, top - 0.02f), Vec3F(x, halfY, top - 0.02f), Vec3F(x, 0.001f, ridge),
                     Vec3F(x, -0.001f, ridge), normal, gable, gable);
            }

            b.Paint(look.roofTile, look.roofSize*f.scale);
            for (int side = -1; side <= 1; side += 2)
            {
                float s = (float)side;
                Vec3F up = Vec3F(0.0f, s*rise, halfY).Normalized();
                Vec3F lift = up*look.roofThick;
                Vec3F ridgeA(-endX, 0.0f, ridge), ridgeB(endX, 0.0f, ridge);
                Vec3F eaveA(-endX, s*eaveY, eaveZ), eaveB(endX, s*eaveY, eaveZ);
                Color4 edge = Shade(look.roof, 0.82f);
                Quad(b, f, ridgeA + lift, ridgeB + lift, eaveB + lift, eaveA + lift, up, Shade(look.roof, 1.05f),
                     Shade(look.roof, 0.9f));
                Quad(b, f, eaveA, eaveB, eaveB + lift, eaveA + lift, Vec3F(0.0f, s, 0.0f), edge, edge);
                Quad(b, f, ridgeA, eaveA, eaveA + lift, ridgeA + lift, Vec3F(-1.0f, 0.0f, 0.0f), edge, edge);
                Quad(b, f, ridgeB, eaveB, eaveB + lift, ridgeB + lift, Vec3F(1.0f, 0.0f, 0.0f), edge, edge);
                Quad(b, f, ridgeA, ridgeB, eaveB, eaveA, up*-1.0f, Shade(look.roof, 0.55f), Shade(look.roof, 0.6f));
            }

            float cap = look.roofThick*0.95f;
            Cylinder(b, f, Vec3F(-endX, 0.0f, ridge + cap*0.6f), Vec3F(endX, 0.0f, ridge + cap*0.6f), cap, 8,
                     Shade(look.roof, 0.95f), Shade(look.roof, 0.85f), true);
        }
    }

    float Noise(float x, float y, float seed)
    {
        float ix = std::floor(x), iy = std::floor(y);
        float fx = x - ix, fy = y - iy;
        fx = fx*fx*(3.0f - 2.0f*fx);
        fy = fy*fy*(3.0f - 2.0f*fy);
        float a = Hash(ix, iy, seed), b = Hash(ix + 1.0f, iy, seed);
        float c = Hash(ix, iy + 1.0f, seed), d = Hash(ix + 1.0f, iy + 1.0f, seed);
        return Math::Lerp(Math::Lerp(a, b, fx), Math::Lerp(c, d, fx), fy);
    }

    Color4 Mix(const Color4& a, const Color4& b, float t)
    {
        t = Math::Clamp01(t);
        return Color4((int)Math::Lerp((float)a.r, (float)b.r, t), (int)Math::Lerp((float)a.g, (float)b.g, t),
                      (int)Math::Lerp((float)a.b, (float)b.b, t), 255);
    }

    Color4 Shade(const Color4& color, float scale)
    {
        return Color4((int)Math::Clamp((float)color.r*scale, 0.0f, 255.0f),
                      (int)Math::Clamp((float)color.g*scale, 0.0f, 255.0f),
                      (int)Math::Clamp((float)color.b*scale, 0.0f, 255.0f), 255);
    }

    void Cylinder(Builder& b, const Frame& f, const Vec3F& from, const Vec3F& to, float radius, int segments,
                  const Color4& color, const Color4& ends, bool closed)
    {
        Vec3F axis = to - from;
        float length = axis.Length();
        if (length < 0.001f)
            return;

        axis = axis/length;
        Vec3F side = Math::Abs(axis.z) < 0.9f ? axis.Cross(Vec3F(0.0f, 0.0f, 1.0f)).Normalized() :
                                                 axis.Cross(Vec3F(1.0f, 0.0f, 0.0f)).Normalized();
        Vec3F other = axis.Cross(side);

        UInt first = (UInt)b.vertices.size();
        float around = Repeats(2.0f*Math::PI()*radius*f.scale, b.tileSize);
        float along = length*f.scale/Math::Max(b.tileSize, 1.0f);
        for (int j = 0; j <= segments; j++)
        {
            float phi = 2.0f*Math::PI()*(float)j/(float)segments;
            Vec3F radial = side*std::cos(phi) + other*std::sin(phi);
            float u = around*(float)j/(float)segments;
            b.Add(f.Point(from + radial*radius), f.Normal(radial), Shade(color, 0.85f), u, 0.0f);
            b.Add(f.Point(to + radial*radius), f.Normal(radial), color, u, along);
        }

        for (int j = 0; j < segments; j++)
        {
            UInt a = first + (UInt)j*2;
            b.Triangle(a, a + 2, a + 3);
            b.Triangle(a, a + 3, a + 1);
        }

        if (!closed)
            return;

        Tile sideTile = b.tile;
        if (b.plainCaps)
            b.tile = Tile::Plain;

        float reach = radius*f.scale/Math::Max(b.tileSize, 1.0f);
        for (int end = 0; end < 2; end++)
        {
            Vec3F center = end == 0 ? from : to;
            Vec3F normal = end == 0 ? axis*-1.0f : axis;
            UInt middle = b.Add(f.Point(center), f.Normal(normal), ends, reach, reach);
            UInt ring = (UInt)b.vertices.size();
            for (int j = 0; j <= segments; j++)
            {
                float phi = 2.0f*Math::PI()*(float)j/(float)segments;
                b.Add(f.Point(center + (side*std::cos(phi) + other*std::sin(phi))*radius), f.Normal(normal),
                      Shade(ends, 0.9f), reach*(1.0f + std::cos(phi)), reach*(1.0f + std::sin(phi)));
            }

            for (int j = 0; j < segments; j++)
                b.Triangle(middle, ring + (UInt)j, ring + (UInt)j + 1);
        }

        b.tile = sideTile;
    }

    void Tuft(Builder& b, const Frame& f, Random& random, const Color4& base, const Color4& tip, int blades)
    {
        for (int k = 0; k < blades; k++)
        {
            float angle = random.Range(0.0f, 2.0f*Math::PI());
            float lean = random.Range(0.15f, 0.55f);
            float height = random.Range(0.6f, 1.0f);
            Vec3F out(std::cos(angle), std::sin(angle), 0.0f);
            Vec3F across(-out.y, out.x, 0.0f);
            Vec3F root = out*random.Range(0.0f, 0.12f);
            Vec3F top = root + out*lean*height + Vec3F(0.0f, 0.0f, height);
            Vec3F normal = (Vec3F(0.0f, 0.0f, 1.0f) + out*0.35f).Normalized();
            float column = (float)((k*5) % 16)*0.25f;
            UInt a = b.Add(f.Point(root - across*0.045f), f.Normal(normal), base, column, 0.97f);
            UInt c = b.Add(f.Point(root + across*0.045f), f.Normal(normal), base, column + 0.08f, 0.97f);
            UInt t = b.Add(f.Point(top), f.Normal(normal), tip, column + 0.04f, 0.03f);
            b.Triangle(a, c, t);
        }
    }

    void Flowers(Builder& b, const Frame& f, Random& random, const Color4& petals, const Color4& stem)
    {
        int count = 2 + (int)(random.Next()*3.0f);
        for (int k = 0; k < count; k++)
        {
            Vec3F at(random.Range(-0.35f, 0.35f), random.Range(-0.35f, 0.35f), random.Range(0.55f, 0.85f));
            Vec3F up(0.0f, 0.0f, 1.0f);
            UInt s0 = b.Add(f.Point(Vec3F(at.x - 0.02f, at.y, 0.0f)), f.Normal(up), stem);
            UInt s1 = b.Add(f.Point(Vec3F(at.x + 0.02f, at.y, 0.0f)), f.Normal(up), stem);
            UInt s2 = b.Add(f.Point(at), f.Normal(up), stem);
            b.Triangle(s0, s1, s2);

            UInt middle = b.Add(f.Point(at + Vec3F(0.0f, 0.0f, 0.02f)), f.Normal(up), Color4(250, 214, 90, 255));
            UInt ring = (UInt)b.vertices.size();
            for (int j = 0; j <= 5; j++)
            {
                float phi = 2.0f*Math::PI()*(float)j/5.0f;
                b.Add(f.Point(at + Vec3F(std::cos(phi)*0.11f, std::sin(phi)*0.11f, 0.0f)), f.Normal(up), petals);
            }

            for (int j = 0; j < 5; j++)
                b.Triangle(middle, ring + (UInt)j, ring + (UInt)j + 1);
        }
    }

    void RoundTree(Builder& b, const Frame& f, Random& random, const Color4& leaves)
    {
        Color4 bark(104, 78, 56, 255);
        b.Paint(Tile::Bark, 70.0f);
        Cylinder(b, f, Vec3F(0.0f, 0.0f, -0.05f), Vec3F(0.0f, 0.0f, 0.52f), 0.055f, 7, bark, bark, false);
        b.Paint(Tile::Leaves, 140.0f);
        int blobs = 3 + (int)(random.Next()*2.0f);
        for (int k = 0; k < blobs; k++)
        {
            float angle = random.Range(0.0f, 2.0f*Math::PI());
            float out = k == 0 ? 0.0f : random.Range(0.12f, 0.2f);
            float size = k == 0 ? random.Range(0.3f, 0.36f) : random.Range(0.2f, 0.28f);
            Vec3F center(std::cos(angle)*out, std::sin(angle)*out, k == 0 ? 0.7f : random.Range(0.55f, 0.82f));
            Color4 tone = Shade(leaves, random.Range(0.9f, 1.08f));
            Ellipsoid(b, f, center, Vec3F(size, size, size*0.9f), 6, 10, Shade(tone, 0.62f), Shade(tone, 1.18f), 0.1f,
                      random.Range(0.0f, 50.0f));
        }
    }

    void Pine(Builder& b, const Frame& f, Random& random, const Color4& needles)
    {
        Color4 bark(96, 72, 54, 255);
        b.Paint(Tile::Bark, 60.0f);
        Cylinder(b, f, Vec3F(0.0f, 0.0f, -0.05f), Vec3F(0.0f, 0.0f, 0.3f), 0.045f, 6, bark, bark, false);
        b.Paint(Tile::Needles, 150.0f);
        float radii[3] = { 0.3f, 0.24f, 0.17f };
        float bases[3] = { 0.16f, 0.38f, 0.58f };
        float heights[3] = { 0.42f, 0.36f, 0.34f };
        for (int k = 0; k < 3; k++)
        {
            Color4 tone = Shade(needles, 0.92f + 0.08f*(float)k);
            Cone(b, f, Vec3F(0.0f, 0.0f, bases[k]), radii[k]*random.Range(0.92f, 1.08f), heights[k], 10,
                 Shade(tone, 0.72f), Shade(tone, 1.2f), random.Range(0.0f, 50.0f));
        }
    }

    void Poplar(Builder& b, const Frame& f, Random& random, const Color4& leaves)
    {
        Color4 bark(150, 138, 120, 255);
        b.Paint(Tile::Bark, 60.0f);
        Cylinder(b, f, Vec3F(0.0f, 0.0f, -0.05f), Vec3F(0.0f, 0.0f, 0.4f), 0.04f, 6, bark, bark, false);
        b.Paint(Tile::Leaves, 90.0f);
        Ellipsoid(b, f, Vec3F(0.0f, 0.0f, 0.66f), Vec3F(0.17f, 0.17f, 0.4f), 7, 10, Shade(leaves, 0.65f),
                  Shade(leaves, 1.2f), 0.08f, random.Range(0.0f, 50.0f));
    }

    void Bush(Builder& b, const Frame& f, Random& random, const Color4& leaves)
    {
        b.Paint(Tile::Leaves, 70.0f);
        int blobs = 2 + (int)(random.Next()*2.0f);
        for (int k = 0; k < blobs; k++)
        {
            float angle = random.Range(0.0f, 2.0f*Math::PI());
            float out = k == 0 ? 0.0f : random.Range(0.25f, 0.4f);
            float size = random.Range(0.35f, 0.5f);
            Color4 tone = Shade(leaves, random.Range(0.85f, 1.05f));
            Ellipsoid(b, f, Vec3F(std::cos(angle)*out, std::sin(angle)*out, size*0.45f),
                      Vec3F(size, size, size*0.75f), 5, 9, Shade(tone, 0.6f), Shade(tone, 1.15f), 0.12f,
                      random.Range(0.0f, 50.0f));
        }
    }

    void Rock(Builder& b, const Frame& f, Random& random)
    {
        Color4 stone = Mix(Color4(150, 144, 134, 255), Color4(170, 160, 142, 255), random.Next());
        b.Paint(Tile::Rock, 130.0f);
        Ellipsoid(b, f, Vec3F(0.0f, 0.0f, 0.12f),
                  Vec3F(random.Range(0.5f, 0.7f), random.Range(0.4f, 0.55f), random.Range(0.3f, 0.45f)),
                  6, 10, Shade(stone, 0.6f), Shade(stone, 1.12f), 0.16f, random.Range(0.0f, 50.0f));
    }

    void Haystack(Builder& b, const Frame& f, Random& random)
    {
        Color4 straw(214, 178, 96, 255);
        b.Paint(Tile::Straw, 100.0f);
        Ellipsoid(b, f, Vec3F(0.0f, 0.0f, 0.18f), Vec3F(0.5f, 0.5f, 0.55f), 7, 12, Shade(straw, 0.68f),
                  Shade(straw, 1.12f), 0.05f, random.Range(0.0f, 50.0f));
        Cone(b, f, Vec3F(0.0f, 0.0f, 0.62f), 0.16f, 0.2f, 8, Shade(straw, 0.95f), Shade(straw, 1.1f),
             random.Range(0.0f, 50.0f));
    }

    void WoodPile(Builder& b, const Frame& f)
    {
        Color4 bark(112, 82, 58, 255);
        Color4 cut(206, 170, 120, 255);
        b.Paint(Tile::Bark, 50.0f);
        b.plainCaps = true;
        int rows[3] = { 4, 3, 2 };
        for (int row = 0; row < 3; row++)
        {
            for (int k = 0; k < rows[row]; k++)
            {
                float y = ((float)k - (float)(rows[row] - 1)*0.5f)*0.2f;
                float z = 0.1f + (float)row*0.17f;
                Cylinder(b, f, Vec3F(-0.45f, y, z), Vec3F(0.45f, y, z), 0.1f, 7, bark, cut, true);
            }
        }
    }

    void Crate(Builder& b, const Frame& f, float size)
    {
        Color4 planks(170, 128, 82, 255);
        b.Paint(Tile::Planks, 60.0f);
        Box(b, f, Vec3F(0.0f, 0.0f, size*0.5f), Vec3F(size, size, size)*0.5f, Quat(), planks);
    }

    void Cart(Builder& b, const Frame& f, Random& random)
    {
        Color4 wood(138, 98, 62, 255);
        Color4 dark(92, 66, 46, 255);
        b.Paint(Tile::Planks, 70.0f);
        Box(b, f, Vec3F(0.0f, 0.0f, 0.42f), Vec3F(0.55f, 0.32f, 0.05f), Quat(), wood);
        Box(b, f, Vec3F(0.0f, 0.31f, 0.56f), Vec3F(0.55f, 0.025f, 0.12f), Quat(), wood);
        Box(b, f, Vec3F(0.0f, -0.31f, 0.56f), Vec3F(0.55f, 0.025f, 0.12f), Quat(), wood);
        Box(b, f, Vec3F(-0.53f, 0.0f, 0.56f), Vec3F(0.025f, 0.3f, 0.12f), Quat(), wood);
        Box(b, f, Vec3F(0.95f, 0.16f, 0.4f), Vec3F(0.42f, 0.025f, 0.025f), Quat(), dark);
        Box(b, f, Vec3F(0.95f, -0.16f, 0.4f), Vec3F(0.42f, 0.025f, 0.025f), Quat(), dark);
        for (int side = -1; side <= 1; side += 2)
            Cylinder(b, f, Vec3F(0.0f, 0.34f*(float)side, 0.3f), Vec3F(0.0f, 0.4f*(float)side, 0.3f), 0.3f, 12, dark,
                     wood, true);

        b.Paint(Tile::Straw, 80.0f);
        if (random.Next() < 0.6f)
            Ellipsoid(b, f, Vec3F(0.0f, 0.0f, 0.58f), Vec3F(0.5f, 0.28f, 0.22f), 5, 10, Color4(170, 140, 74, 255),
                      Color4(226, 196, 112, 255), 0.1f, random.Range(0.0f, 50.0f));
    }

    void Well(Builder& b, const Frame& f)
    {
        Color4 stone(158, 152, 142, 255);
        Color4 wood(128, 92, 60, 255);
        Color4 roof(150, 76, 58, 255);
        b.Paint(Tile::Masonry, 80.0f);
        b.plainCaps = true;
        Cylinder(b, f, Vec3F(0.0f, 0.0f, -0.05f), Vec3F(0.0f, 0.0f, 0.42f), 0.42f, 14, stone,
                 Color4(44, 52, 58, 255), true);
        b.Paint(Tile::Planks, 60.0f);
        Box(b, f, Vec3F(0.0f, 0.38f, 0.75f), Vec3F(0.04f, 0.04f, 0.5f), Quat(), wood);
        Box(b, f, Vec3F(0.0f, -0.38f, 0.75f), Vec3F(0.04f, 0.04f, 0.5f), Quat(), wood);
        Cylinder(b, f, Vec3F(0.0f, -0.36f, 0.95f), Vec3F(0.0f, 0.36f, 0.95f), 0.04f, 6, wood, wood, false);
        Quat left = Quat::FromAxisAngle(Vec3F(0.0f, 1.0f, 0.0f), 0.6f);
        Quat right = Quat::FromAxisAngle(Vec3F(0.0f, 1.0f, 0.0f), -0.6f);
        b.Paint(Tile::Roof, 70.0f);
        Box(b, f, Vec3F(-0.2f, 0.0f, 1.28f), Vec3F(0.27f, 0.5f, 0.025f), left, roof);
        Box(b, f, Vec3F(0.2f, 0.0f, 1.28f), Vec3F(0.27f, 0.5f, 0.025f), right, roof);
    }

    void Drawbridge(Builder& b, Random& random, const Vec3F& from, const Vec3F& to, float width)
    {
        Vec3F along = to - from;
        float length = Vec2F(along.x, along.y).Length();
        if (length < 1.0f)
            return;

        Frame f(from, std::atan2(along.y, along.x), 1.0f);
        float pitch = std::atan2(along.z, length);
        Quat tilt = Quat::FromAxisAngle(Vec3F(0.0f, 1.0f, 0.0f), -pitch);
        Vec3F direction(std::cos(pitch), 0.0f, std::sin(pitch));
        const float overhang = 55.0f;
        float deck = Vec2F(length, along.z).Length() + overhang*2.0f;
        Vec3F middle(length*0.5f, 0.0f, along.z*0.5f + 8.0f);
        float half = width*0.5f;

        Color4 wood(150, 108, 68, 255);
        Color4 dark(96, 70, 48, 255);
        Color4 iron(64, 64, 70, 255);

        // The planks across, a little uneven, a gap between them
        b.Paint(Tile::Planks, 70.0f);
        int planks = Math::Max(4, (int)(deck/21.0f));
        for (int k = 0; k < planks; k++)
        {
            float s = -deck*0.5f + (float)k*deck/(float)planks + deck/(float)planks*0.5f;
            Vec3F center = middle + direction*s + Vec3F(0.0f, random.Range(-4.0f, 4.0f), random.Range(-0.8f, 0.8f));
            Color4 tone = Shade(wood, random.Range(0.86f, 1.08f));
            Box(b, f, center, Vec3F(deck/(float)planks*0.5f - 1.2f, half - random.Range(0.0f, 6.0f), 4.5f), tilt, tone);
        }

        // The beams under the edges and the iron over the ends
        for (int side = -1; side <= 1; side += 2)
            Box(b, f, middle + Vec3F(0.0f, (half - 14.0f)*(float)side, -12.0f), Vec3F(deck*0.5f, 10.0f, 9.0f), tilt,
                dark);

        b.Paint(Tile::Metal, 40.0f);
        for (int end = -1; end <= 1; end += 2)
            Box(b, f, middle + direction*((deck*0.5f - 16.0f)*(float)end) + Vec3F(0.0f, 0.0f, 3.0f),
                Vec3F(5.0f, half + 3.0f, 5.5f), tilt, iron);

        // The posts on the castle's bank and the chains from their tops to the outer end of the deck
        Vec3F outer = middle + direction*(-deck*0.5f + 24.0f);
        for (int side = -1; side <= 1; side += 2)
        {
            Vec3F post(length + overhang*0.5f + 10.0f, (half + 20.0f)*(float)side, along.z);
            b.Paint(Tile::Planks, 70.0f);
            Box(b, f, post + Vec3F(0.0f, 0.0f, 120.0f), Vec3F(15.0f, 15.0f, 150.0f), Quat(), dark);
            Box(b, f, post + Vec3F(0.0f, 0.0f, 275.0f), Vec3F(20.0f, 20.0f, 8.0f), Quat(), wood);

            b.Paint(Tile::Metal, 40.0f);
            Vec3F top = post + Vec3F(-12.0f, -6.0f*(float)side, 255.0f);
            Vec3F end = outer + Vec3F(0.0f, (half - 8.0f)*(float)side, 6.0f);
            Vec3F span = end - top;
            float spanLength = span.Length();
            int links = Math::Max(6, (int)(spanLength/15.0f));
            for (int k = 0; k < links; k++)
            {
                float t0 = (float)k/(float)links, t1 = (float)(k + 1)/(float)links;
                Vec3F p0 = top + span*t0 - Vec3F(0.0f, 0.0f, 4.0f*spanLength*0.06f*t0*(1.0f - t0));
                Vec3F p1 = top + span*t1 - Vec3F(0.0f, 0.0f, 4.0f*spanLength*0.06f*t1*(1.0f - t1));
                Vec3F link = p1 - p0;
                float linkYaw = std::atan2(link.y, link.x);
                float linkPitch = std::atan2(link.z, Vec2F(link.x, link.y).Length());
                Quat turn = Quat::FromAxisAngle(Vec3F(0.0f, 0.0f, 1.0f), linkYaw)*
                    Quat::FromAxisAngle(Vec3F(0.0f, 1.0f, 0.0f), -linkPitch)*
                    Quat::FromAxisAngle(Vec3F(1.0f, 0.0f, 0.0f), k%2 == 0 ? 0.0f : Math::PI()*0.5f);
                Box(b, f, (p0 + p1)*0.5f, Vec3F(link.Length()*0.5f + 1.5f, 1.8f, 4.0f), turn, iron);
            }
        }
    }

    void Signpost(Builder& b, const Frame& f)
    {
        Color4 wood(128, 92, 60, 255);
        Color4 board(176, 136, 88, 255);
        b.Paint(Tile::Planks, 50.0f);
        Box(b, f, Vec3F(0.0f, 0.0f, 0.6f), Vec3F(0.04f, 0.04f, 0.62f), Quat(), wood);
        Box(b, f, Vec3F(0.22f, 0.0f, 1.0f), Vec3F(0.26f, 0.025f, 0.07f),
            Quat::FromAxisAngle(Vec3F(0.0f, 0.0f, 1.0f), 0.2f), board);
        Box(b, f, Vec3F(-0.2f, 0.0f, 0.8f), Vec3F(0.24f, 0.025f, 0.065f),
            Quat::FromAxisAngle(Vec3F(0.0f, 0.0f, 1.0f), -0.35f), board);
    }

    float RoundBlend(float out)
    {
        float t = Math::Clamp01((out - 2000.0f)/8000.0f);
        return t*t*(3.0f - 2.0f*t);
    }

    void Fence(Builder& b, const Frame& f, float length)
    {
        Color4 wood(132, 98, 66, 255);
        b.Paint(Tile::Planks, 70.0f);
        Box(b, f, Vec3F(0.0f, 0.0f, 0.42f), Vec3F(0.045f, 0.045f, 0.45f), Quat(), Shade(wood, 0.9f));
        Box(b, f, Vec3F(length, 0.0f, 0.42f), Vec3F(0.045f, 0.045f, 0.45f), Quat(), Shade(wood, 0.9f));
        Box(b, f, Vec3F(length*0.5f, 0.0f, 0.33f), Vec3F(length*0.5f + 0.04f, 0.025f, 0.035f), Quat(), wood);
        Box(b, f, Vec3F(length*0.5f, 0.0f, 0.68f), Vec3F(length*0.5f + 0.04f, 0.025f, 0.035f), Quat(), wood);
    }

    void House(Builder& b, const Frame& f, Random& random, float halfX, float halfY, float foot, const HouseLook& look)
    {
        float top = look.floorHeight*(float)look.floors;
        b.Paint(look.wallTile, look.wallSize*f.scale);
        Box(b, f, Vec3F(0.0f, 0.0f, (top - foot)*0.5f), Vec3F(halfX, halfY, (top + foot)*0.5f), Quat(), look.walls);
        b.Paint(Tile::Masonry, 1.6f*f.scale);
        Box(b, f, Vec3F(0.0f, 0.0f, (0.4f - foot)*0.5f), Vec3F(halfX + 0.07f, halfY + 0.07f, (0.4f + foot)*0.5f),
            Quat(), look.plinth);

        b.Paint(Tile::Planks, 1.2f*f.scale);
        if (look.timbered)
        {
            for (int corner = 0; corner < 4; corner++)
            {
                float x = (corner & 1) ? halfX : -halfX;
                float y = (corner & 2) ? halfY : -halfY;
                Box(b, f, Vec3F(x, y, top*0.5f + 0.2f), Vec3F(0.16f, 0.16f, top*0.5f - 0.2f), Quat(), look.timber);
            }

            for (int floor = 1; floor <= look.floors; floor++)
            {
                float z = look.floorHeight*(float)floor - 0.12f;
                for (int side = -1; side <= 1; side += 2)
                {
                    Box(b, f, Vec3F(0.0f, halfY*(float)side, z), Vec3F(halfX, 0.1f, 0.12f), Quat(), look.timber);
                    Box(b, f, Vec3F(halfX*(float)side, 0.0f, z), Vec3F(0.1f, halfY, 0.12f), Quat(), look.timber);
                }
            }
        }

        float doorX = random.Range(-0.35f, 0.35f)*halfX;
        b.Paint(Tile::Plain, 1.0f*f.scale);
        Box(b, f, Vec3F(doorX, halfY + 0.03f, look.doorHeight*0.5f + 0.02f),
            Vec3F(look.doorWidth*0.5f + 0.12f, 0.05f, look.doorHeight*0.5f + 0.08f), Quat(), look.trim);
        b.Paint(Tile::Planks, 1.0f*f.scale, true);
        Box(b, f, Vec3F(doorX, halfY + 0.06f, look.doorHeight*0.5f),
            Vec3F(look.doorWidth*0.5f, 0.06f, look.doorHeight*0.5f), Quat(), look.door);
        b.Paint(Tile::Plain, 1.0f*f.scale);

        if (look.windowWidth > 0.0f)
        {
            int count = Math::Max(1, (int)((halfX*2.0f - 0.8f)/(look.windowWidth + 1.7f)));
            float half = look.windowWidth*0.5f;
            for (int floor = 0; floor < look.floors; floor++)
            {
                float z = look.floorHeight*(float)floor + 1.5f;
                for (int k = 0; k < count; k++)
                {
                    float x = -halfX + (halfX*2.0f)*((float)k + 0.5f)/(float)count;
                    for (int side = -1; side <= 1; side += 2)
                    {
                        if (floor == 0 && side > 0 && Math::Abs(x - doorX) < look.doorWidth*0.5f + half + 0.5f)
                            continue;

                        float y = halfY*(float)side;
                        Box(b, f, Vec3F(x, y + 0.03f*(float)side, z), Vec3F(half + 0.12f, 0.04f, 0.62f), Quat(),
                            look.trim);
                        Box(b, f, Vec3F(x, y + 0.06f*(float)side, z), Vec3F(half, 0.04f, 0.5f), Quat(), look.glass);
                    }
                }
            }
        }

        GableRoof(b, f, halfX, halfY, top, look);

        if (look.chimney)
        {
            float x = halfX*0.55f*(random.Next() < 0.5f ? -1.0f : 1.0f);
            float ridge = top + halfY*look.rise;
            b.Paint(Tile::Masonry, 1.2f*f.scale);
            Box(b, f, Vec3F(x, -halfY*0.3f, (top + ridge + 0.7f)*0.5f),
                Vec3F(0.32f, 0.32f, (ridge + 0.7f - top)*0.5f), Quat(), look.stack);
            Box(b, f, Vec3F(x, -halfY*0.3f, ridge + 0.72f), Vec3F(0.4f, 0.4f, 0.08f), Quat(), Shade(look.stack, 0.85f));
        }
    }

    void Windmill(Builder& b, const Frame& f, Random& random)
    {
        Color4 tower(226, 218, 200, 255);
        Color4 cap(126, 88, 62, 255);
        Color4 wood(132, 96, 64, 255);
        Color4 cloth(238, 230, 212, 255);
        b.Paint(Tile::Plaster, 4.0f*f.scale);
        Cylinder(b, f, Vec3F(0.0f, 0.0f, -0.8f), Vec3F(0.0f, 0.0f, 6.6f), 2.1f, 16, tower, tower, false);
        b.Paint(Tile::Planks, 1.3f*f.scale);
        Cone(b, f, Vec3F(0.0f, 0.0f, 6.5f), 2.45f, 2.6f, 16, Shade(cap, 0.85f), Shade(cap, 1.1f),
             random.Range(0.0f, 50.0f));
        Box(b, f, Vec3F(0.0f, 2.02f, 1.0f), Vec3F(0.5f, 0.12f, 1.0f), Quat(), wood);
        Box(b, f, Vec3F(0.0f, 2.0f, 3.9f), Vec3F(0.32f, 0.14f, 0.42f), Quat(), Color4(70, 76, 84, 255));

        Vec3F hub(0.0f, 2.9f, 6.3f);
        Vec3F facing(0.0f, 1.0f, 0.0f);
        Cylinder(b, f, Vec3F(0.0f, 1.6f, 6.3f), hub + Vec3F(0.0f, 0.15f, 0.0f), 0.3f, 8, wood, Shade(wood, 0.9f), true);
        float turn = random.Range(0.0f, Math::PI()*0.5f);
        for (int k = 0; k < 4; k++)
        {
            float angle = turn + (float)k*Math::PI()*0.5f;
            Vec3F along(std::cos(angle), 0.0f, std::sin(angle));
            Vec3F side(-along.z, 0.0f, along.x);
            b.Paint(Tile::Planks, 1.0f*f.scale);
            Sheet(b, f, hub + side*0.09f, hub + along*6.2f + side*0.09f, hub + along*6.2f - side*0.09f,
                  hub - side*0.09f, facing, wood);
            b.Paint(Tile::Cloth, 1.5f*f.scale);
            Sheet(b, f, hub + along*1.3f + side*0.15f + facing*0.04f, hub + along*6.0f + side*0.15f + facing*0.04f,
                  hub + along*6.0f + side*1.15f + facing*0.04f, hub + along*1.3f + side*1.15f + facing*0.04f,
                  facing, cloth);
        }
    }

    void Silo(Builder& b, const Frame& f, const Color4& color)
    {
        Color4 band = Shade(color, 0.78f);
        b.Paint(Tile::Metal, 3.0f*f.scale);
        Cylinder(b, f, Vec3F(0.0f, 0.0f, -0.8f), Vec3F(0.0f, 0.0f, 8.0f), 1.7f, 16, color, color, false);
        Cylinder(b, f, Vec3F(0.0f, 0.0f, 2.6f), Vec3F(0.0f, 0.0f, 2.8f), 1.73f, 16, band, band, false);
        Cylinder(b, f, Vec3F(0.0f, 0.0f, 5.6f), Vec3F(0.0f, 0.0f, 5.8f), 1.73f, 16, band, band, false);
        Ellipsoid(b, f, Vec3F(0.0f, 0.0f, 8.0f), Vec3F(1.72f, 1.72f, 1.2f), 6, 16, Shade(color, 0.85f),
                  Shade(color, 1.1f), 0.0f, 0.0f);
    }

    void EraHouses(int era, Random& random, HouseLook* looks)
    {
        if (era == 0)
        {
            HouseLook cottage;
            cottage.walls = Color4(234, 224, 198, 255);
            cottage.plinth = Color4(150, 142, 128, 255);
            cottage.trim = Color4(112, 82, 58, 255);
            cottage.roof = Color4(198, 166, 98, 255);
            cottage.door = Color4(106, 76, 52, 255);
            cottage.glass = Color4(66, 74, 82, 255);
            cottage.stack = Color4(156, 146, 132, 255);
            cottage.rise = 1.05f;
            cottage.roofThick = 0.38f;
            cottage.windowWidth = 0.7f;
            cottage.timbered = true;
            cottage.roofTile = Tile::Straw;
            cottage.roofSize = 2.0f;
            looks[0] = cottage;
            looks[0].floors = random.Next() < 0.5f ? 2 : 1;
            looks[1] = cottage;
            looks[1].roof = Color4(140, 96, 70, 255);
            looks[1].roofTile = Tile::Roof;
            looks[1].roofSize = 2.3f;
            looks[1].roofThick = 0.2f;
            looks[1].timbered = false;
            looks[1].walls = Color4(222, 208, 180, 255);
            looks[3] = cottage;
            looks[3].chimney = false;

            HouseLook barn = cottage;
            barn.walls = Color4(150, 110, 74, 255);
            barn.wallTile = Tile::Planks;
            barn.wallSize = 2.0f;
            barn.roofTile = Tile::Planks;
            barn.roofSize = 2.2f;
            barn.roof = Color4(124, 88, 64, 255);
            barn.roofThick = 0.2f;
            barn.timbered = false;
            barn.chimney = false;
            barn.floorHeight = 3.4f;
            barn.rise = 0.9f;
            barn.doorWidth = 2.4f;
            barn.doorHeight = 2.8f;
            barn.windowWidth = 0.0f;
            looks[2] = barn;
        }
        else if (era == 1)
        {
            HouseLook brick;
            brick.walls = Color4(178, 100, 78, 255);
            brick.plinth = Color4(118, 110, 104, 255);
            brick.trim = Color4(236, 230, 216, 255);
            brick.roof = Color4(98, 104, 118, 255);
            brick.door = Color4(64, 92, 76, 255);
            brick.glass = Color4(72, 86, 100, 255);
            brick.stack = Color4(158, 88, 70, 255);
            brick.wallTile = Tile::Masonry;
            brick.wallSize = 1.6f;
            brick.rise = 0.8f;
            brick.windowWidth = 0.95f;
            looks[0] = brick;
            looks[0].floors = 2;
            looks[1] = brick;
            looks[1].walls = Color4(196, 124, 96, 255);
            looks[1].floors = random.Next() < 0.5f ? 2 : 1;

            HouseLook barn = brick;
            barn.walls = Color4(172, 74, 62, 255);
            barn.wallTile = Tile::Planks;
            barn.wallSize = 2.0f;
            barn.roof = Color4(104, 106, 114, 255);
            barn.chimney = false;
            barn.floorHeight = 3.6f;
            barn.rise = 0.95f;
            barn.doorWidth = 2.6f;
            barn.doorHeight = 3.0f;
            barn.door = Color4(236, 230, 216, 255);
            barn.windowWidth = 0.0f;
            looks[2] = barn;

            HouseLook shed = brick;
            shed.walls = Color4(156, 132, 102, 255);
            shed.wallTile = Tile::Planks;
            shed.wallSize = 2.0f;
            shed.roof = Color4(146, 146, 148, 255);
            shed.chimney = false;
            shed.rise = 0.5f;
            shed.door = Color4(118, 92, 66, 255);
            looks[3] = shed;
        }
        else
        {
            HouseLook home;
            home.walls = Color4(240, 236, 228, 255);
            home.plinth = Color4(168, 168, 166, 255);
            home.trim = Color4(252, 252, 250, 255);
            home.roof = Color4(84, 92, 106, 255);
            home.door = Color4(122, 92, 70, 255);
            home.glass = Color4(104, 136, 160, 255);
            home.stack = Color4(200, 196, 190, 255);
            home.rise = 0.6f;
            home.windowWidth = 1.5f;
            home.wallSize = 6.0f;
            looks[0] = home;
            looks[0].floors = 2;
            looks[1] = home;
            looks[1].walls = Color4(228, 212, 182, 255);
            looks[1].roof = Color4(178, 100, 76, 255);
            looks[1].chimney = false;

            HouseLook barn = home;
            barn.walls = Color4(178, 188, 196, 255);
            barn.wallTile = Tile::Metal;
            barn.wallSize = 5.0f;
            barn.roofTile = Tile::Metal;
            barn.roofSize = 5.0f;
            barn.roof = Color4(148, 158, 168, 255);
            barn.trim = Color4(156, 166, 176, 255);
            barn.door = Color4(150, 160, 170, 255);
            barn.chimney = false;
            barn.floorHeight = 4.0f;
            barn.rise = 0.35f;
            barn.doorWidth = 3.0f;
            barn.doorHeight = 3.2f;
            barn.windowWidth = 0.0f;
            looks[2] = barn;

            looks[3] = home;
            looks[3].walls = Color4(214, 224, 228, 255);
            looks[3].chimney = false;
        }
    }
}
