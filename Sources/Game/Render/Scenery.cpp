#include "o2/stdafx.h"
#include "Debug/PerfMeter.h"
#include "Scenery.h"

#include "Render/SceneLighting.h"
#include "Render/TwoSided.h"
#include "Render/WorldLook.h"
#include "o2/Utils/Debug/Debug.h"
#include "o2/Utils/System/Time/Time.h"

#include <algorithm>
#include <cstring>
#include <cmath>
#include <map>
#include <unordered_map>
#include <vector>

namespace
{
    const float kPi = 3.14159265f;
    const size_t kMeshVertices = 60000;

    struct Random
    {
        UInt state = 1;

        float Next()
        {
            state = state*1664525u + 1013904223u;
            return (float)((state >> 8) & 0xFFFF)/65535.0f;
        }

        float Range(float from, float to)
        {
            return from + (to - from)*Next();
        }
    };

    float Hash(float x, float y, float seed)
    {
        float value = std::sin(x*127.1f + y*311.7f + seed*74.7f)*43758.5453f;
        return value - std::floor(value);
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
        return Color4((int)Math::Clamp((float)color.r*scale, 0.0f, 255.0f), (int)Math::Clamp((float)color.g*scale, 0.0f, 255.0f),
                      (int)Math::Clamp((float)color.b*scale, 0.0f, 255.0f), 255);
    }

    using Tile = SceneLighting::PropsTile;

    // Whole repeats of a tile round a closed loop of the length, so its two ends meet
    float Repeats(float length, float tileSize)
    {
        return Math::Max(1.0f, std::round(length/Math::Max(tileSize, 1.0f)));
    }

    // Smooth shaded triangles gathered in the world, made into meshes small enough for the batches. They are painted
    // with the tile of the props atlas set last, in repeats of its world size
    struct Builder
    {
        std::vector<Vertex> vertices;
        std::vector<VertexIndex> indexes;
        Vector<Ref<Mesh>> meshes;
        Vector<AABB> bounds;
        Vector<int> cuts; // 1 when the tiles of the mesh have holes

        Tile  tile = Tile::Plain;
        float tileSize = 100.0f; // World units one repeat of the tile covers
        bool  turned = false;    // The grain runs the other way: the staves of a barrel
        bool  plainCaps = false; // The ends of the cylinders are left plain: cut logs

        void Paint(Tile newTile, float size, bool across = false)
        {
            tile = newTile;
            tileSize = size;
            turned = across;
            plainCaps = false;
        }

        // across and along are in repeats of the tile
        UInt Add(const Vec3F& position, const Vec3F& normal, const Color4& color, float across = 0.0f, float along = 0.0f)
        {
            if (turned)
                std::swap(across, along);

            // The plain tile is the palette of the flat colours of the imported models: its first cell is the plain grey
            if (tile == Tile::Plain)
                across = along = 0.5f/16.0f;

            Vertex vertex(position.x, position.y, position.z, color.ABGR(), SceneLighting::PropsU(tile, across), along);
            vertex.nx = normal.x;
            vertex.ny = normal.y;
            vertex.nz = normal.z;
            vertices.push_back(vertex);
            return (UInt)vertices.size() - 1;
        }

        // An imported model painted with its own tiles: placed, turned around Z, scaled, of the shade of white
        void Model(const Mesh3DAsset& model, const Vec3F& at, float yaw, const Vec3F& scale, float shade)
        {
            BakeTextured(model, at, yaw, scale, shade, vertices, indexes, 0x7FFFFFFF, []() {});
        }

        void Triangle(UInt a, UInt b, UInt c)
        {
            indexes.push_back(a);
            indexes.push_back(b);
            indexes.push_back(c);
        }

        // Everything gathered as one mesh
        Ref<Mesh> MakeOne() const
        {
            auto mesh = mmake<Mesh>(TextureRef(), (UInt)vertices.size(), (UInt)(indexes.size()/3));
            Vertex* out = mesh->GetVertices<Vertex>();
            VertexIndex* outIndexes = mesh->GetIndexes();
            for (size_t i = 0; i < vertices.size(); i++)
                out[i] = vertices[i];

            for (size_t i = 0; i < indexes.size(); i++)
                outIndexes[i] = indexes[i];

            mesh->vertexCount = (UInt)vertices.size();
            mesh->polyCount = (UInt)(indexes.size()/3);
            mesh->SetPersistent(true);
            return mesh;
        }

        // Everything gathered is made into meshes by patches of the land, so a patch out of the camera's view is not
        // drawn; a patch too big for the batches is cut further. The triangles of the tiles with holes go apart
        void Close(bool force)
        {
            if (vertices.empty() || !force)
                return;

            TwoSided::AddBackFaces(vertices, indexes, 0, [](const Vertex& vertex) { return &vertex.x; });
            const float patch = 2500.0f;
            std::map<int64_t, std::vector<UInt>> patches;
            for (size_t t = 0; t + 2 < indexes.size(); t += 3)
            {
                const Vertex& a = vertices[indexes[t]];
                int64_t px = (int64_t)std::floor(a.x/patch), py = (int64_t)std::floor(a.y/patch);
                patches[(px*100000 + py)*2 + (SceneLighting::IsCutPropsU(a.tu) ? 1 : 0)].push_back((UInt)t);
            }

            std::vector<int> remap(vertices.size(), -1);
            for (auto& item : patches)
            {
                const auto& triangles = item.second;
                size_t start = 0;
                while (start < triangles.size())
                {
                    std::vector<Vertex> outVertices;
                    std::vector<VertexIndex> outIndexes;
                    std::vector<UInt> touched;
                    size_t t = start;
                    for (; t < triangles.size() && outVertices.size() + 3 < kMeshVertices; t++)
                    {
                        for (int k = 0; k < 3; k++)
                        {
                            UInt index = indexes[triangles[t] + (UInt)k];
                            if (remap[index] < 0)
                            {
                                remap[index] = (int)outVertices.size();
                                outVertices.push_back(vertices[index]);
                                touched.push_back(index);
                            }

                            outIndexes.push_back((VertexIndex)remap[index]);
                        }
                    }

                    for (UInt index : touched)
                        remap[index] = -1;

                    start = t;
                    auto mesh = mmake<Mesh>(TextureRef(), (UInt)outVertices.size(), (UInt)(outIndexes.size()/3));
                    Vertex* out = mesh->GetVertices<Vertex>();
                    VertexIndex* meshIndexes = mesh->GetIndexes();
                    AABB box(Vec3F(outVertices[0].x, outVertices[0].y, outVertices[0].z),
                             Vec3F(outVertices[0].x, outVertices[0].y, outVertices[0].z));
                    for (size_t i = 0; i < outVertices.size(); i++)
                    {
                        out[i] = outVertices[i];
                        box.min = Vec3F(Math::Min(box.min.x, out[i].x), Math::Min(box.min.y, out[i].y), Math::Min(box.min.z, out[i].z));
                        box.max = Vec3F(Math::Max(box.max.x, out[i].x), Math::Max(box.max.y, out[i].y), Math::Max(box.max.z, out[i].z));
                    }

                    for (size_t i = 0; i < outIndexes.size(); i++)
                        meshIndexes[i] = outIndexes[i];

                    mesh->vertexCount = (UInt)outVertices.size();
                    mesh->polyCount = (UInt)(outIndexes.size()/3);
                    mesh->SetPersistent(true);
                    meshes.Add(mesh);
                    bounds.Add(box);
                    cuts.Add(SceneLighting::IsCutPropsU(outVertices[0].tu) ? 1 : 0);
                }
            }

            vertices.clear();
            indexes.clear();
        }
    };

    // Where a prop stands, how it is turned around the vertical and its size
    struct Frame
    {
        Vec3F at;
        float cosine = 1.0f;
        float sine = 0.0f;
        float scale = 1.0f;

        Frame(const Vec3F& at, float yaw, float scale): at(at), cosine(std::cos(yaw)), sine(std::sin(yaw)), scale(scale) {}

        Vec3F Point(const Vec3F& local) const
        {
            Vec3F scaled = local*scale;
            return at + Vec3F(scaled.x*cosine - scaled.y*sine, scaled.x*sine + scaled.y*cosine, scaled.z);
        }

        Vec3F Normal(const Vec3F& normal) const
        {
            return Vec3F(normal.x*cosine - normal.y*sine, normal.x*sine + normal.y*cosine, normal.z);
        }
    };

    // A rounded lump: the outline is bumped by the noise, the shading stays that of the smooth ellipsoid; darker below
    void Ellipsoid(Builder& b, const Frame& f, const Vec3F& center, const Vec3F& radii, int rings, int segments,
                   const Color4& bottom, const Color4& top, float bumps, float seed)
    {
        UInt first = (UInt)b.vertices.size();
        float around = Repeats(2.0f*kPi*Math::Max(radii.x, radii.y)*f.scale, b.tileSize);
        float down = kPi*radii.z*f.scale/Math::Max(b.tileSize, 1.0f);
        for (int i = 0; i <= rings; i++)
        {
            float theta = kPi*(float)i/(float)rings;
            float z = std::cos(theta);
            float r = std::sin(theta);
            for (int j = 0; j <= segments; j++)
            {
                float phi = 2.0f*kPi*(float)j/(float)segments;
                Vec3F direction(r*std::cos(phi), r*std::sin(phi), z);
                bool pole = i == 0 || i == rings;
                float bump = 1.0f + bumps*(Hash((float)i, pole ? 0.0f : (float)(j % segments), seed) - 0.5f)*2.0f;
                Vec3F local = center + Vec3F(direction.x*radii.x, direction.y*radii.y, direction.z*radii.z)*bump;
                Vec3F normal = Vec3F(direction.x/radii.x, direction.y/radii.y, direction.z/radii.z).Normalized();
                b.Add(f.Point(local), f.Normal(normal), Mix(bottom, top, z*0.5f + 0.5f), around*(float)j/(float)segments,
                      down*(float)i/(float)rings);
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

    // A cone standing on its base: smooth sides, the tip lighter
    void Cone(Builder& b, const Frame& f, const Vec3F& base, float radius, float height, int segments, const Color4& bottom,
              const Color4& tip, float seed)
    {
        UInt first = (UInt)b.vertices.size();
        float slope = radius/Math::Max(height, 0.01f);
        float around = Repeats(2.0f*kPi*radius*f.scale, b.tileSize);
        float slant = std::sqrt(radius*radius + height*height)*f.scale/Math::Max(b.tileSize, 1.0f);
        for (int j = 0; j <= segments; j++)
        {
            float phi = 2.0f*kPi*(float)j/(float)segments;
            float wobble = 1.0f + 0.12f*(Hash((float)(j % segments), 3.0f, seed) - 0.5f);
            Vec3F normal = Vec3F(std::cos(phi), std::sin(phi), slope).Normalized();
            Vec3F rim = base + Vec3F(std::cos(phi)*radius*wobble, std::sin(phi)*radius*wobble, 0.0f);
            b.Add(f.Point(rim), f.Normal(normal), bottom, around*(float)j/(float)segments, slant);
        }

        for (int j = 0; j < segments; j++)
        {
            float phi = 2.0f*kPi*((float)j + 0.5f)/(float)segments;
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

    // A cylinder between two points, with its ends closed when asked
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
        float around = Repeats(2.0f*kPi*radius*f.scale, b.tileSize);
        float along = length*f.scale/Math::Max(b.tileSize, 1.0f);
        for (int j = 0; j <= segments; j++)
        {
            float phi = 2.0f*kPi*(float)j/(float)segments;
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
                float phi = 2.0f*kPi*(float)j/(float)segments;
                b.Add(f.Point(center + (side*std::cos(phi) + other*std::sin(phi))*radius), f.Normal(normal), Shade(ends, 0.9f),
                      reach*(1.0f + std::cos(phi)), reach*(1.0f + std::sin(phi)));
            }

            for (int j = 0; j < segments; j++)
                b.Triangle(middle, ring + (UInt)j, ring + (UInt)j + 1);
        }

        b.tile = sideTile;
    }

    // A box turned by the rotation around its middle; the planks, the posts, the crates are boxes
    void Box(Builder& b, const Frame& f, const Vec3F& center, const Vec3F& half, const Quat& turn, const Color4& color)
    {
        static const int faces[6][4] = { { 0, 1, 3, 2 }, { 4, 6, 7, 5 }, { 0, 4, 5, 1 }, { 2, 3, 7, 6 }, { 0, 2, 6, 4 }, { 1, 5, 7, 3 } };
        static const Vec3F normals[6] = { Vec3F(-1, 0, 0), Vec3F(1, 0, 0), Vec3F(0, -1, 0), Vec3F(0, 1, 0), Vec3F(0, 0, -1), Vec3F(0, 0, 1) };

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

    // A tuft of grass: thin blades leaning out, lit as if they faced the sky
    void Tuft(Builder& b, const Frame& f, Random& random, const Color4& base, const Color4& tip, int blades)
    {
        for (int k = 0; k < blades; k++)
        {
            float angle = random.Range(0.0f, 2.0f*kPi);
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

    // A few flowers on stems over a tuft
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
                float phi = 2.0f*kPi*(float)j/5.0f;
                b.Add(f.Point(at + Vec3F(std::cos(phi)*0.11f, std::sin(phi)*0.11f, 0.0f)), f.Normal(up), petals);
            }

            for (int j = 0; j < 5; j++)
                b.Triangle(middle, ring + (UInt)j, ring + (UInt)j + 1);
        }
    }

    // The trees: a round broad-leaved one, a pine and a tall poplar
    void RoundTree(Builder& b, const Frame& f, Random& random, const Color4& leaves)
    {
        Color4 bark(104, 78, 56, 255);
        b.Paint(Tile::Bark, 70.0f);
        Cylinder(b, f, Vec3F(0.0f, 0.0f, -0.05f), Vec3F(0.0f, 0.0f, 0.52f), 0.055f, 7, bark, bark, false);
        b.Paint(Tile::Leaves, 140.0f);
        int blobs = 3 + (int)(random.Next()*2.0f);
        for (int k = 0; k < blobs; k++)
        {
            float angle = random.Range(0.0f, 2.0f*kPi);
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
            Cone(b, f, Vec3F(0.0f, 0.0f, bases[k]), radii[k]*random.Range(0.92f, 1.08f), heights[k], 10, Shade(tone, 0.72f),
                 Shade(tone, 1.2f), random.Range(0.0f, 50.0f));
        }
    }

    void Poplar(Builder& b, const Frame& f, Random& random, const Color4& leaves)
    {
        Color4 bark(150, 138, 120, 255);
        b.Paint(Tile::Bark, 60.0f);
        Cylinder(b, f, Vec3F(0.0f, 0.0f, -0.05f), Vec3F(0.0f, 0.0f, 0.4f), 0.04f, 6, bark, bark, false);
        b.Paint(Tile::Leaves, 90.0f);
        Ellipsoid(b, f, Vec3F(0.0f, 0.0f, 0.66f), Vec3F(0.17f, 0.17f, 0.4f), 7, 10, Shade(leaves, 0.65f), Shade(leaves, 1.2f),
                  0.08f, random.Range(0.0f, 50.0f));
    }

    void Bush(Builder& b, const Frame& f, Random& random, const Color4& leaves)
    {
        b.Paint(Tile::Leaves, 70.0f);
        int blobs = 2 + (int)(random.Next()*2.0f);
        for (int k = 0; k < blobs; k++)
        {
            float angle = random.Range(0.0f, 2.0f*kPi);
            float out = k == 0 ? 0.0f : random.Range(0.25f, 0.4f);
            float size = random.Range(0.35f, 0.5f);
            Color4 tone = Shade(leaves, random.Range(0.85f, 1.05f));
            Ellipsoid(b, f, Vec3F(std::cos(angle)*out, std::sin(angle)*out, size*0.45f), Vec3F(size, size, size*0.75f), 5, 9,
                      Shade(tone, 0.6f), Shade(tone, 1.15f), 0.12f, random.Range(0.0f, 50.0f));
        }
    }

    void Rock(Builder& b, const Frame& f, Random& random)
    {
        Color4 stone = Mix(Color4(150, 144, 134, 255), Color4(170, 160, 142, 255), random.Next());
        b.Paint(Tile::Rock, 130.0f);
        Ellipsoid(b, f, Vec3F(0.0f, 0.0f, 0.12f), Vec3F(random.Range(0.5f, 0.7f), random.Range(0.4f, 0.55f), random.Range(0.3f, 0.45f)),
                  6, 10, Shade(stone, 0.6f), Shade(stone, 1.12f), 0.16f, random.Range(0.0f, 50.0f));
    }

    void Haystack(Builder& b, const Frame& f, Random& random)
    {
        Color4 straw(214, 178, 96, 255);
        b.Paint(Tile::Straw, 100.0f);
        Ellipsoid(b, f, Vec3F(0.0f, 0.0f, 0.18f), Vec3F(0.5f, 0.5f, 0.55f), 7, 12, Shade(straw, 0.68f), Shade(straw, 1.12f),
                  0.05f, random.Range(0.0f, 50.0f));
        Cone(b, f, Vec3F(0.0f, 0.0f, 0.62f), 0.16f, 0.2f, 8, Shade(straw, 0.95f), Shade(straw, 1.1f), random.Range(0.0f, 50.0f));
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
            Cylinder(b, f, Vec3F(0.0f, 0.34f*(float)side, 0.3f), Vec3F(0.0f, 0.4f*(float)side, 0.3f), 0.3f, 12, dark, wood, true);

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
        Cylinder(b, f, Vec3F(0.0f, 0.0f, -0.05f), Vec3F(0.0f, 0.0f, 0.42f), 0.42f, 14, stone, Color4(44, 52, 58, 255), true);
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

    // A drawbridge let down over a moat or a ditch: a deck of planks on two beams from bank to bank with iron straps
    // over its ends, two posts on the castle's bank and the chains sagging from their tops to the far end of the deck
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
            Box(b, f, middle + Vec3F(0.0f, (half - 14.0f)*(float)side, -12.0f), Vec3F(deck*0.5f, 10.0f, 9.0f), tilt, dark);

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
                    Quat::FromAxisAngle(Vec3F(1.0f, 0.0f, 0.0f), k%2 == 0 ? 0.0f : kPi*0.5f);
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
        Box(b, f, Vec3F(0.22f, 0.0f, 1.0f), Vec3F(0.26f, 0.025f, 0.07f), Quat::FromAxisAngle(Vec3F(0.0f, 0.0f, 1.0f), 0.2f), board);
        Box(b, f, Vec3F(-0.2f, 0.0f, 0.8f), Vec3F(0.24f, 0.025f, 0.065f), Quat::FromAxisAngle(Vec3F(0.0f, 0.0f, 1.0f), -0.35f), board);
    }

    // How round a ring of the far land is: the near ones follow the rectangle of the ground, the far ones a circle
    float RoundBlend(float out)
    {
        float t = Math::Clamp01((out - 2000.0f)/8000.0f);
        return t*t*(3.0f - 2.0f*t);
    }

    // A fence span along the frame's X: two rails between the posts at its ends
    void Fence(Builder& b, const Frame& f, float length)
    {
        Color4 wood(132, 98, 66, 255);
        b.Paint(Tile::Planks, 70.0f);
        Box(b, f, Vec3F(0.0f, 0.0f, 0.42f), Vec3F(0.045f, 0.045f, 0.45f), Quat(), Shade(wood, 0.9f));
        Box(b, f, Vec3F(length, 0.0f, 0.42f), Vec3F(0.045f, 0.045f, 0.45f), Quat(), Shade(wood, 0.9f));
        Box(b, f, Vec3F(length*0.5f, 0.0f, 0.33f), Vec3F(length*0.5f + 0.04f, 0.025f, 0.035f), Quat(), wood);
        Box(b, f, Vec3F(length*0.5f, 0.0f, 0.68f), Vec3F(length*0.5f + 0.04f, 0.025f, 0.035f), Quat(), wood);
    }

    // A flat face of four corners turned to look the way of the hint; the first two corners and the last two can be
    // shaded apart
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

    // A thin face seen from both sides: the sails of a mill
    void Sheet(Builder& b, const Frame& f, const Vec3F& p0, const Vec3F& p1, const Vec3F& p2, const Vec3F& p3,
               const Vec3F& facing, const Color4& color)
    {
        Vec3F back = facing*-0.03f;
        Quad(b, f, p0, p1, p2, p3, facing, color, color);
        Quad(b, f, p0 + back, p1 + back, p2 + back, p3 + back, facing*-1.0f, Shade(color, 0.85f), Shade(color, 0.85f));
    }

    // How a house is built: the colors of its parts, the floors, the pitch of the roof, the door and the windows
    struct HouseLook
    {
        Color4 walls, plinth, trim, roof, door, glass, stack; // The stack is the chimney
        Color4 timber = Color4(102, 74, 52, 255);
        int    floors = 1;
        float  floorHeight = 2.7f;
        float  rise = 0.9f;        // Height of the ridge over the half depth of the house
        float  roofThick = 0.18f;
        float  doorWidth = 1.0f;
        float  doorHeight = 2.0f;
        float  windowWidth = 0.9f; // None when zero
        bool   timbered = false;   // Dark posts and beams over the walls
        bool   chimney = true;
        Tile   wallTile = Tile::Plaster;
        float  wallSize = 4.5f;    // Meters one repeat of the tile covers
        Tile   roofTile = Tile::Roof;
        float  roofSize = 2.3f;
    };

    // A gable roof along X over the walls of the half sizes standing up to the height: two slopes reaching out over
    // the walls, thick at the eaves and the verges, a rounded ridge, the gables of the walls' color under them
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
            Quad(b, f, Vec3F(x, -halfY, top - 0.02f), Vec3F(x, halfY, top - 0.02f), Vec3F(x, 0.001f, ridge), Vec3F(x, -0.001f, ridge),
                 normal, gable, gable);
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
            Quad(b, f, ridgeA + lift, ridgeB + lift, eaveB + lift, eaveA + lift, up, Shade(look.roof, 1.05f), Shade(look.roof, 0.9f));
            Quad(b, f, eaveA, eaveB, eaveB + lift, eaveA + lift, Vec3F(0.0f, s, 0.0f), edge, edge);
            Quad(b, f, ridgeA, eaveA, eaveA + lift, ridgeA + lift, Vec3F(-1.0f, 0.0f, 0.0f), edge, edge);
            Quad(b, f, ridgeB, eaveB, eaveB + lift, ridgeB + lift, Vec3F(1.0f, 0.0f, 0.0f), edge, edge);
            Quad(b, f, ridgeA, ridgeB, eaveB, eaveA, up*-1.0f, Shade(look.roof, 0.55f), Shade(look.roof, 0.6f));
        }

        float cap = look.roofThick*0.95f;
        Cylinder(b, f, Vec3F(-endX, 0.0f, ridge + cap*0.6f), Vec3F(endX, 0.0f, ridge + cap*0.6f), cap, 8, Shade(look.roof, 0.95f),
                 Shade(look.roof, 0.85f), true);
    }

    // A house along X with the door looking to +Y: walls on a plinth, windows on the long sides of every floor, a
    // gable roof and a chimney. Its frame stands at the highest ground under it, the walls go down by the foot
    void House(Builder& b, const Frame& f, Random& random, float halfX, float halfY, float foot, const HouseLook& look)
    {
        float top = look.floorHeight*(float)look.floors;
        b.Paint(look.wallTile, look.wallSize*f.scale);
        Box(b, f, Vec3F(0.0f, 0.0f, (top - foot)*0.5f), Vec3F(halfX, halfY, (top + foot)*0.5f), Quat(), look.walls);
        b.Paint(Tile::Masonry, 1.6f*f.scale);
        Box(b, f, Vec3F(0.0f, 0.0f, (0.4f - foot)*0.5f), Vec3F(halfX + 0.07f, halfY + 0.07f, (0.4f + foot)*0.5f), Quat(), look.plinth);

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
        Box(b, f, Vec3F(doorX, halfY + 0.03f, look.doorHeight*0.5f + 0.02f), Vec3F(look.doorWidth*0.5f + 0.12f, 0.05f, look.doorHeight*0.5f + 0.08f),
            Quat(), look.trim);
        b.Paint(Tile::Planks, 1.0f*f.scale, true);
        Box(b, f, Vec3F(doorX, halfY + 0.06f, look.doorHeight*0.5f), Vec3F(look.doorWidth*0.5f, 0.06f, look.doorHeight*0.5f), Quat(), look.door);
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
                        Box(b, f, Vec3F(x, y + 0.03f*(float)side, z), Vec3F(half + 0.12f, 0.04f, 0.62f), Quat(), look.trim);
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
            Box(b, f, Vec3F(x, -halfY*0.3f, (top + ridge + 0.7f)*0.5f), Vec3F(0.32f, 0.32f, (ridge + 0.7f - top)*0.5f), Quat(), look.stack);
            Box(b, f, Vec3F(x, -halfY*0.3f, ridge + 0.72f), Vec3F(0.4f, 0.4f, 0.08f), Quat(), Shade(look.stack, 0.85f));
        }
    }

    // A windmill: a round white tower under a pointed cap, four sails on its front looking to +Y
    void Windmill(Builder& b, const Frame& f, Random& random)
    {
        Color4 tower(226, 218, 200, 255);
        Color4 cap(126, 88, 62, 255);
        Color4 wood(132, 96, 64, 255);
        Color4 cloth(238, 230, 212, 255);
        b.Paint(Tile::Plaster, 4.0f*f.scale);
        Cylinder(b, f, Vec3F(0.0f, 0.0f, -0.8f), Vec3F(0.0f, 0.0f, 6.6f), 2.1f, 16, tower, tower, false);
        b.Paint(Tile::Planks, 1.3f*f.scale);
        Cone(b, f, Vec3F(0.0f, 0.0f, 6.5f), 2.45f, 2.6f, 16, Shade(cap, 0.85f), Shade(cap, 1.1f), random.Range(0.0f, 50.0f));
        Box(b, f, Vec3F(0.0f, 2.02f, 1.0f), Vec3F(0.5f, 0.12f, 1.0f), Quat(), wood);
        Box(b, f, Vec3F(0.0f, 2.0f, 3.9f), Vec3F(0.32f, 0.14f, 0.42f), Quat(), Color4(70, 76, 84, 255));

        Vec3F hub(0.0f, 2.9f, 6.3f);
        Vec3F facing(0.0f, 1.0f, 0.0f);
        Cylinder(b, f, Vec3F(0.0f, 1.6f, 6.3f), hub + Vec3F(0.0f, 0.15f, 0.0f), 0.3f, 8, wood, Shade(wood, 0.9f), true);
        float turn = random.Range(0.0f, kPi*0.5f);
        for (int k = 0; k < 4; k++)
        {
            float angle = turn + (float)k*kPi*0.5f;
            Vec3F along(std::cos(angle), 0.0f, std::sin(angle));
            Vec3F side(-along.z, 0.0f, along.x);
            b.Paint(Tile::Planks, 1.0f*f.scale);
            Sheet(b, f, hub + side*0.09f, hub + along*6.2f + side*0.09f, hub + along*6.2f - side*0.09f, hub - side*0.09f, facing, wood);
            b.Paint(Tile::Cloth, 1.5f*f.scale);
            Sheet(b, f, hub + along*1.3f + side*0.15f + facing*0.04f, hub + along*6.0f + side*0.15f + facing*0.04f,
                  hub + along*6.0f + side*1.15f + facing*0.04f, hub + along*1.3f + side*1.15f + facing*0.04f, facing, cloth);
        }
    }

    // A round silo with a domed top and two dark bands
    void Silo(Builder& b, const Frame& f, const Color4& color)
    {
        Color4 band = Shade(color, 0.78f);
        b.Paint(Tile::Metal, 3.0f*f.scale);
        Cylinder(b, f, Vec3F(0.0f, 0.0f, -0.8f), Vec3F(0.0f, 0.0f, 8.0f), 1.7f, 16, color, color, false);
        Cylinder(b, f, Vec3F(0.0f, 0.0f, 2.6f), Vec3F(0.0f, 0.0f, 2.8f), 1.73f, 16, band, band, false);
        Cylinder(b, f, Vec3F(0.0f, 0.0f, 5.6f), Vec3F(0.0f, 0.0f, 5.8f), 1.73f, 16, band, band, false);
        Ellipsoid(b, f, Vec3F(0.0f, 0.0f, 8.0f), Vec3F(1.72f, 1.72f, 1.2f), 6, 16, Shade(color, 0.85f), Shade(color, 1.1f), 0.0f, 0.0f);
    }

    // The houses of an age: [0] the dwelling, [1] the second dwelling, [2] the barn, [3] the small one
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

bool SceneryModel::operator==(const SceneryModel& other) const
{
    return model == other.model && role == other.role;
}

Vector<Vec3F> SmoothNormals(const Vector<Vec3F>& points, const Vector<Vec3F>& normals, const Vector<UInt>& indices, float crease)
{
    Vector<Vec3F> result;
    result.Resize(points.Count());
    for (int i = 0; i < points.Count(); i++)
        result[i] = i < normals.Count() ? normals[i] : Vec3F(0.0f, 0.0f, 1.0f);

    // The faces around every point, by the point rounded to a grid finer than the models' details
    std::unordered_map<int64_t, std::vector<Vec3F>> faces;
    auto key = [](const Vec3F& p)
    {
        int64_t x = (int64_t)std::llround(p.x*2000.0f), y = (int64_t)std::llround(p.y*2000.0f), z = (int64_t)std::llround(p.z*2000.0f);
        return (x*73856093) ^ (y*19349663) ^ (z*83492791);
    };

    for (int t = 0; t + 2 < indices.Count(); t += 3)
    {
        UInt a = indices[t], b = indices[t + 1], c = indices[t + 2];
        if (a >= (UInt)points.Count() || b >= (UInt)points.Count() || c >= (UInt)points.Count())
            continue;

        Vec3F face = (points[b] - points[a]).Cross(points[c] - points[a]);
        if (face.SqrLength() < 1e-12f)
            continue;

        for (UInt corner : { a, b, c })
            faces[key(points[corner])].push_back(face);
    }

    float threshold = std::cos(Math::Deg2rad(crease));
    for (int i = 0; i < points.Count(); i++)
    {
        auto found = faces.find(key(points[i]));
        if (found == faces.end())
            continue;

        Vec3F own = result[i].SqrLength() > 1e-8f ? result[i].Normalized() : found->second[0].Normalized();
        Vec3F sum;
        for (auto& face : found->second)
        {
            if (face.Normalized().Dot(own) >= threshold)
                sum += face;
        }

        if (sum.SqrLength() > 1e-12f)
            result[i] = sum.Normalized();
    }

    return result;
}

void Scenery::OnUpdate(float dt)
{
    PerfMeter::Scope perfScope("sceneryUpd");
    auto ground = castle.Get();
    if (ground && ground->IsBuilding())
        return;

    String signature = MakeSignature();
    if (signature != mSignature)
        Rebuild();
}

String Scenery::MakeSignature() const
{
    auto ground = castle.Get();
    Vec2F min, max;
    if (!ground || !ground->GetTerrainRect(min, max))
        return String();

    // A new level, the quality, the look of the leaves or the age of the houses change the land
    float first = ground->GetStagesCount() > 0 ? ground->GetStageFront(0) + ground->GetStageCenterX(0)*3.0f : 0.0f;
    const LookPreset& look = WorldLook::GetCurrent();
    return String(ground->seed) + ":" + String((int)min.x) + ":" + String((int)max.y) + ":" + String((int)first) + ":" +
        String(SceneLighting::GetQuality()) + ":" + look.name + ":" + String(WorldLook::GetEra());
}

String Scenery::MakeLevelKey() const
{
    auto ground = castle.Get();
    if (!ground)
        return String();

    float first = ground->GetStagesCount() > 0 ? ground->GetStageFront(0) + ground->GetStageCenterX(0)*3.0f : 0.0f;
    return String(ground->seed) + ":" + String((int)first);
}

int Scenery::GetPropsCount() const
{
    return mProps;
}

void Scenery::Rebuild()
{
    Timer timer;
    mSignature = MakeSignature();
    mMeshes.Clear();
    mMeshBounds.Clear();
    mMeshCut.Clear();
    mHorizon = nullptr;
    mCasters = 0;
    mProps = 0;
    mHouses = 0;
    mHasBounds = false;

    auto ground = castle.Get();
    Vec2F min, max;
    if (!ground || !ground->GetTerrainRect(min, max))
        return;

    String level = MakeLevelKey();
    mGiveLoose = level != mLooseLevel;
    if (mGiveLoose)
        ground->ClearSceneryProps();

    BuildHorizon(ground, min, max);
    BuildProps(ground, min, max);
    mLooseLevel = level;

    Vec2F center = (min + max)*0.5f;
    mBounds = AABB(Vec3F(center.x - horizonRadius - 2000.0f, center.y - horizonRadius - 2000.0f, -2000.0f),
                   Vec3F(center.x + horizonRadius + 2000.0f, center.y + horizonRadius + 2000.0f, horizonHills*2.0f + 3000.0f));
    mHasBounds = true;
    SceneLighting::MarkShadowsDirty();
    SceneLighting::MarkStillShadowsDirty();

    UInt vertices = mHorizon ? mHorizon->vertexCount : 0, triangles = mHorizon ? mHorizon->polyCount : 0;
    for (auto& mesh : mMeshes)
    {
        vertices += mesh->vertexCount;
        triangles += mesh->polyCount;
    }

    o2Debug.LogStr(String("Scenery: props ") + String(mProps) + ", bridges " + String(mBridges) + ", houses " + String(mHouses) + " at " + String((int)mHamlet.x) + "," +
                   String((int)mHamlet.y) + ", meshes " + String(mMeshes.Count()) + " (casting " +
                   String(mCasters) + "), vertices " + String((int)vertices) + ", triangles " + String((int)triangles) +
                   ", of the models " + mModelVertices + ", built in " + String((int)(timer.GetDeltaTime()*1000.0f)) + " ms");
}

// Rings around the ground of the level, each a rectangle a little bigger than the last that rounds into a circle far
// out: the first ring hides under the edge of the ground, the next ones take its height and roll on into hills that
// grow towards the horizon, where the haze of the lighting takes them
void Scenery::BuildHorizon(Castle* ground, const Vec2F& min, const Vec2F& max)
{
    const float steps[] = { -450.0f, 160.0f, 700.0f, 1500.0f, 2700.0f, 4400.0f, 6800.0f, 9800.0f, 13500.0f, 18000.0f, 23000.0f, 27000.0f };
    const int rings = (int)(sizeof(steps)/sizeof(steps[0]));
    int sides = Math::Clamp(horizonSides, 16, 400);

    Vec2F center = (min + max)*0.5f;
    Vec2F half = (max - min)*0.5f;
    float reach = Math::Max(horizonRadius, 6000.0f)/steps[rings - 1];
    float seed = (float)(ground->seed % 1000);

    // The level of the far land: the edge of the ground on the average
    float level = 0.0f;
    for (int k = 0; k < 64; k++)
    {
        float t = (float)k/64.0f;
        Vec2F p = k < 16 ? Vec2F(Math::Lerp(min.x, max.x, t*4.0f), min.y + 1.0f) :
                  k < 32 ? Vec2F(Math::Lerp(min.x, max.x, t*4.0f - 1.0f), max.y - 1.0f) :
                  k < 48 ? Vec2F(min.x + 1.0f, Math::Lerp(min.y, max.y, t*4.0f - 2.0f)) :
                           Vec2F(max.x - 1.0f, Math::Lerp(min.y, max.y, t*4.0f - 3.0f));
        level += ground->GetGroundHeight(p.x, p.y)/64.0f;
    }

    std::vector<Vec3F> points((size_t)(rings*sides));
    for (int r = 0; r < rings; r++)
    {
        float out = r < 3 ? steps[r] : steps[r]*reach;
        for (int k = 0; k < sides; k++)
        {
            float angle = 2.0f*kPi*(float)k/(float)sides;
            Vec2F direction(std::cos(angle), std::sin(angle));

            // Where the ray from the middle leaves the rectangle grown by the step
            float tx = Math::Abs(direction.x) > 0.0001f ? (half.x + out)/Math::Abs(direction.x) : 1e9f;
            float ty = Math::Abs(direction.y) > 0.0001f ? (half.y + out)/Math::Abs(direction.y) : 1e9f;
            Vec2F onRect = center + direction*Math::Min(tx, ty);
            Vec2F onCircle = center + direction*(Math::Max(half.x, half.y) + out);
            Vec2F p = Math::Lerp(onRect, onCircle, RoundBlend(out));

            Vec2F edge(Math::Clamp(p.x, min.x + 1.0f, max.x - 1.0f), Math::Clamp(p.y, min.y + 1.0f, max.y - 1.0f));
            float edgeHeight = ground->GetGroundHeight(edge.x, edge.y);
            float height;
            if (r == 0)
                height = ground->GetGroundHeight(p.x, p.y) - 30.0f;
            else
            {
                float hills = Noise(p.x/5200.0f, p.y/5200.0f, seed)*0.65f + Noise(p.x/2100.0f, p.y/2100.0f, seed + 9.0f)*0.35f;
                float rise = std::pow(Math::Clamp01((out - 600.0f)/(steps[rings - 1]*reach)), 0.8f);
                float far = level + (hills - 0.3f)*horizonHills*rise + rise*horizonHills*0.35f;
                height = Math::Lerp(edgeHeight - 8.0f, far, Math::Clamp01((out - 160.0f)/2600.0f));
            }

            points[(size_t)(r*sides + k)] = Vec3F(p.x, p.y, height);
        }
    }

    Builder b;
    Color4 grass(124, 190, 92, 255);
    Color4 rock(150, 142, 132, 255);
    for (int r = 0; r < rings; r++)
    {
        for (int k = 0; k < sides; k++)
        {
            const Vec3F& p = points[(size_t)(r*sides + k)];
            const Vec3F& left = points[(size_t)(r*sides + (k + sides - 1) % sides)];
            const Vec3F& right = points[(size_t)(r*sides + (k + 1) % sides)];
            const Vec3F& inner = points[(size_t)(Math::Max(r - 1, 0)*sides + k)];
            const Vec3F& outer = points[(size_t)(Math::Min(r + 1, rings - 1)*sides + k)];
            Vec3F normal = (right - left).Cross(outer - inner).Normalized();
            if (normal.z < 0.0f)
                normal = normal*-1.0f;

            float patches = Noise(p.x/1700.0f, p.y/1700.0f, 5.0f);
            Color4 color = Shade(grass, 0.9f + 0.2f*patches);
            color = Mix(color, rock, (0.86f - normal.z)*4.0f);
            b.Add(p, normal, color);
        }
    }

    for (int r = 0; r + 1 < rings; r++)
    {
        for (int k = 0; k < sides; k++)
        {
            UInt a = (UInt)(r*sides + k);
            UInt c = (UInt)(r*sides + (k + 1) % sides);
            b.Triangle(a, c, c + (UInt)sides);
            b.Triangle(a, c + (UInt)sides, a + (UInt)sides);
        }
    }

    if (!b.vertices.empty())
        mHorizon = b.MakeOne();
}

void Scenery::BuildProps(Castle* ground, const Vec2F& min, const Vec2F& max)
{
    Random random;
    random.state = (UInt)ground->seed*2246822519u + 3266489917u;
    const LookPreset& look = WorldLook::GetCurrent();
    int quality = SceneLighting::GetQuality();
    float share = Math::Clamp(density, 0.0f, 2.0f)*(quality == 0 ? 0.5f : 1.0f);

    // The stages with their prepared ground and the line of fire before them
    struct Area
    {
        float x0, y0, x1, y1;

        bool Has(float x, float y, float margin = 0.0f) const
        {
            return x > x0 - margin && x < x1 + margin && y > y0 - margin && y < y1 + margin;
        }

        float Distance(float x, float y) const
        {
            float dx = Math::Max(Math::Max(x0 - x, x - x1), 0.0f);
            float dy = Math::Max(Math::Max(y0 - y, y - y1), 0.0f);
            return std::sqrt(dx*dx + dy*dy);
        }
    };

    std::vector<Area> yards;
    Area zone = { 1e9f, 1e9f, -1e9f, -1e9f };
    for (int i = 0; i < ground->GetStagesCount(); i++)
    {
        float x = ground->GetStageCenterX(i);
        float half = ground->GetStageWidth(i)*0.5f;
        float front = ground->GetStageFront(i);
        float back = ground->GetStageBack(i);
        yards.push_back({ x - half - 420.0f, front - 420.0f, x + half + 420.0f, back + 420.0f });
        zone.x0 = Math::Min(zone.x0, x - half);
        zone.x1 = Math::Max(zone.x1, x + half);
        zone.y0 = Math::Min(zone.y0, front);
        zone.y1 = Math::Max(zone.y1, back);
    }

    if (yards.empty())
        return;

    float back = zone.y1;
    float front = zone.y0;
    zone = { zone.x0 - fieldMargin, front - fieldBack, zone.x1 + fieldMargin, back + 350.0f };

    Vec2F roadStart, roadGate, roadEnd;
    float roadWidth = SceneLighting::GetRoad(roadStart, roadGate, roadEnd);
    auto roadDistance = [&](float x, float y)
    {
        if (roadWidth <= 0.0f)
            return 1e9f;

        auto segment = [&](const Vec2F& a, const Vec2F& c)
        {
            Vec2F ab = c - a;
            float t = Math::Clamp01(((Vec2F(x, y) - a).Dot(ab))/Math::Max(ab.Dot(ab), 1.0f));
            return (Vec2F(x, y) - a - ab*t).Length();
        };

        return Math::Min(segment(roadStart, roadGate), segment(roadGate, roadEnd));
    };

    float waterLevel = -1e9f;
    if (!SceneLighting::GetWater(waterLevel))
        waterLevel = -1e9f;

    auto slope = [&](float x, float y)
    {
        float dx = ground->GetGroundHeight(x + 60.0f, y) - ground->GetGroundHeight(x - 60.0f, y);
        float dy = ground->GetGroundHeight(x, y + 60.0f) - ground->GetGroundHeight(x, y - 60.0f);
        return std::sqrt(dx*dx + dy*dy)/120.0f;
    };

    // The plots of the houses built: x, y and the radius
    std::vector<Vec3F> taken;

    // Free ground for a prop: on the grid, dry, not too steep, off the road, the yards, the line of fire and the houses
    auto isFree = [&](float x, float y, float keep, float steepest, bool inField)
    {
        if (x < min.x + 200.0f || x > max.x - 200.0f || y < min.y + 200.0f || y > max.y - 200.0f)
            return false;

        for (auto& plot : taken)
        {
            float dx = x - plot.x, dy = y - plot.y, reach = plot.z + Math::Max(keep, 0.0f);
            if (dx*dx + dy*dy < reach*reach)
                return false;
        }

        if (!inField && zone.Has(x, y, keep))
            return false;

        for (auto& yard : yards)
        {
            if (yard.Has(x, y, keep))
                return false;
        }

        if (roadDistance(x, y) < roadWidth*0.5f + 60.0f + keep)
            return false;

        if (ground->GetGroundHeight(x, y) < waterLevel + 30.0f)
            return false;

        return slope(x, y) <= steepest;
    };

    auto groundAt = [&](float x, float y, float sink) { return Vec3F(x, y, ground->GetGroundHeight(x, y) - sink); };

    Builder casters, props, small;
    Color4 leaves = look.foliage;
    Color4 leavesAlt = look.foliageAlt;
    Color4 needles = Mix(Color4(66, 118, 78, 255), look.foliage, 0.15f);

    // The imported models by their roles; a role without them keeps the props made here
    auto pickModel = [&](const char* role) -> const SceneryModel*
    {
        float total = 0.0f;
        for (auto& item : models)
        {
            if (item.role == role && item.model)
                total += Math::Max(item.weight, 0.01f);
        }

        if (total <= 0.0f)
            return nullptr;

        float roll = random.Next()*total;
        const SceneryModel* last = nullptr;
        for (auto& item : models)
        {
            if (item.role != role || !item.model)
                continue;

            last = &item;
            roll -= Math::Max(item.weight, 0.01f);
            if (roll <= 0.0f)
                return &item;
        }

        return last;
    };

    std::map<std::string, int> roleVertices;
    auto countModel = [&](const char* role, const Mesh3DAsset* asset) { roleVertices[role] += asset->vertices.Count(); };

    // Stands the model of the role on the ground: of its height, turned any way, a little thicker or thinner; the
    // lighter one far from the field
    auto placeModel = [&](Builder& b, const char* role, float x, float y, float sink, float sizeScale, float yaw = -1.0f)
    {
        const SceneryModel* item = pickModel(role);
        if (!item)
            return false;

        float size = Math::Lerp(item->sizeMin, item->sizeMax, random.Next())*sizeScale;
        float wide = size*random.Range(0.9f, 1.1f);
        float distance = zone.Distance(x, y);
        const Mesh3DAsset* asset = distance > lodFar && item->lod2 ? item->lod2.Get() :
            distance > lodNear && item->lod1 ? item->lod1.Get() : item->model.Get();
        Vec3F at = groundAt(x, y, sink*size);
        float turn = yaw < 0.0f ? random.Range(0.0f, 2.0f*kPi) : yaw;
        Vec3F scale(wide, wide*random.Range(0.92f, 1.08f), size);
        float shade = random.Range(0.9f, 1.08f);

        // The small things of the farms by the field are bodies of the castle: the shots, the blasts and the pieces move
        // them. The castle keeps them for the level, so a rebuild for the quality leaves their places empty; where a
        // wall or another prop stands the thing is left out
        static const char* loose[] = { "crate", "farmcrate", "bag", "bucket", "bench", "dummy", "cart" };
        bool movable = distance < looseReach && std::any_of(std::begin(loose), std::end(loose),
                                                            [&](const char* name) { return strcmp(name, role) == 0; });
        if (movable)
        {
            if (!mGiveLoose || !ground->IsPropSpotFree(item->model.Get(), at, turn, scale))
                return true;

            if (ground->AddSceneryProp(item->model.Get(), at, turn, scale))
            {
                countModel(role, item->model.Get());
                return true;
            }
        }

        countModel(role, asset);
        b.Model(*asset, at, turn, scale, shade);
        return true;
    };

    // A model of the role placed at the point as it is given: turned, of the scale of the world along each axis
    auto placeScaled = [&](Builder& b, const char* role, const Vec3F& at, float yaw, float height, float length)
    {
        const SceneryModel* item = pickModel(role);
        if (!item)
            return false;

        float size = height > 0.0f ? height : Math::Lerp(item->sizeMin, item->sizeMax, random.Next());
        countModel(role, item->model.Get());
        b.Model(*item->model.Get(), at, yaw, Vec3F(length > 0.0f ? length : size, size, size), random.Range(0.92f, 1.06f));
        return true;
    };

    // A span of the imported fence along the yaw, its middle at the point; the model is 2.43 times as long as high
    auto fence = [&](const Vec3F& middle, float yaw, float length)
    {
        const SceneryModel* item = pickModel("fence");
        if (!item)
            return false;

        float height = Math::Lerp(item->sizeMin, item->sizeMax, random.Next());
        countModel("fence", item->model.Get());
        props.Model(*item->model.Get(), middle, yaw, Vec3F(length/2.43f, height, height), random.Range(0.92f, 1.06f));
        return true;
    };

    auto bush = [&](Builder& b, float x, float y, float size, const Color4& tone)
    {
        if (!placeModel(b, "bush", x, y, 0.04f, size/110.0f))
            Bush(b, Frame(groundAt(x, y, 8.0f), random.Range(0.0f, 2.0f*kPi), size), random, tone);
    };

    auto rock = [&](Builder& b, float x, float y, float size)
    {
        if (!placeModel(b, "rock", x, y, 0.12f, size/120.0f))
            Rock(b, Frame(groundAt(x, y, 20.0f), random.Range(0.0f, 2.0f*kPi), size), random);
    };

    auto tree = [&](Builder& b, float x, float y, float sizeScale)
    {
        if (placeModel(b, random.Next() < 0.5f ? "tree" : "pine", x, y, 0.01f, sizeScale))
        {
            b.Close(false);
            mProps++;
            return;
        }

        float roll = random.Next();
        float size = random.Range(380.0f, 560.0f)*sizeScale;
        Frame frame(groundAt(x, y, 6.0f), random.Range(0.0f, 2.0f*kPi), size);
        Color4 tone = random.Next() < 0.5f ? leaves : leavesAlt;
        if (roll < 0.45f)
            RoundTree(b, frame, random, tone);
        else if (roll < 0.8f)
            Pine(b, Frame(frame.at, random.Range(0.0f, 2.0f*kPi), size*1.15f), random, needles);
        else
            Poplar(b, Frame(frame.at, 0.0f, size*1.1f), random, Mix(tone, Color4(140, 170, 80, 255), 0.25f));

        b.Close(false);
        mProps++;
    };

    auto nearField = [&](float x, float y) { return zone.Distance(x, y) < 2600.0f; };

    // A hamlet of a few houses of the chapter's age behind the castle and to its side, away from the line of fire, where
    // the battery sees it past the castle; a mill or a silo by it. The houses face the middle of the hamlet
    const float meter = 70.0f;
    int era = WorldLook::GetEra();
    HouseLook looks[4];
    EraHouses(era, random, looks);
    float middleX = (zone.x0 + zone.x1)*0.5f;
    Vec2F hamlet;
    bool hamletFound = false;
    for (int attempt = 0; attempt < 60 && !hamletFound; attempt++)
    {
        float side = random.Next() < 0.5f ? -1.0f : 1.0f;
        hamlet = Vec2F(middleX + side*random.Range(700.0f, 2300.0f), back + random.Range(1100.0f, 3200.0f));
        hamletFound = isFree(hamlet.x, hamlet.y, 750.0f, 0.15f, false);
    }

    if (hamletFound)
    {
        mHamlet = hamlet;
        struct Plan { int look; float halfX, halfY; };
        Plan plans[4] = { { 0, 4.2f, 3.0f }, { 1, 3.4f, 2.6f }, { 2, 5.2f, 3.6f }, { 3, 2.6f, 2.2f } };
        int houses = quality == 0 ? 2 : 3 + (random.Next() < 0.4f ? 1 : 0);
        float turn = random.Range(0.0f, 2.0f*kPi);
        Vec2F barn;
        bool barnBuilt = false;
        for (int k = 0; k < houses; k++)
        {
            const Plan& plan = plans[k];
            float radius = Vec2F(plan.halfX, plan.halfY).Length()*meter + 40.0f;
            for (int attempt = 0; attempt < 8; attempt++)
            {
                float angle = turn + (float)k*2.0f*kPi/(float)houses + random.Range(-0.35f, 0.35f);
                Vec2F p = hamlet + Vec2F(std::cos(angle), std::sin(angle))*random.Range(480.0f, 680.0f);
                if (!isFree(p.x, p.y, radius, 0.22f, false))
                    continue;

                Vec2F toMiddle = (hamlet - p)/Math::Max((hamlet - p).Length(), 1.0f);
                float yaw = std::atan2(-toMiddle.x, toMiddle.y) + random.Range(-0.25f, 0.25f);
                Frame flat(Vec3F(p.x, p.y, 0.0f), yaw, meter);
                float high = -1e9f, low = 1e9f;
                for (int corner = 0; corner < 4; corner++)
                {
                    Vec3F at = flat.Point(Vec3F((corner & 1) ? plan.halfX : -plan.halfX, (corner & 2) ? plan.halfY : -plan.halfY, 0.0f));
                    float z = ground->GetGroundHeight(at.x, at.y);
                    high = Math::Max(high, z);
                    low = Math::Min(low, z);
                }

                Builder& b = nearField(p.x, p.y) ? casters : props;
                const char* roles[4] = { "house", "cottage", "barn", "shed" };
                if (era > 1 || !placeScaled(b, roles[plan.look], Vec3F(p.x, p.y, low - 8.0f), yaw, 0.0f, 0.0f))
                {
                    House(b, Frame(Vec3F(p.x, p.y, high - 3.0f), yaw, meter), random, plan.halfX, plan.halfY,
                          (high - low)/meter + 0.4f, looks[plan.look]);
                }

                // A tree in the garden behind it, a wood pile or barrels by its side
                Vec2F behind = p - toMiddle*(radius + 160.0f);
                if (random.Next() < 0.7f && isFree(behind.x, behind.y, 0.0f, 0.5f, false))
                    tree(b, behind.x, behind.y, 0.85f);

                Vec2F aside = p + Vec2F(toMiddle.y, -toMiddle.x)*(radius + 40.0f);
                if (plan.look != 2 && isFree(aside.x, aside.y, 0.0f, 0.4f, false))
                {
                    if (era == 0 || random.Next() < 0.5f)
                        WoodPile(b, Frame(groundAt(aside.x, aside.y, 4.0f), yaw, 110.0f));
                    // No barrels in the land: a barrel is the castle's powder keg, what to shoot at
                    else if (!placeModel(b, "bag", aside.x, aside.y, 0.0f, 1.0f, yaw))
                        placeModel(b, "crate", aside.x, aside.y, 0.0f, 1.0f, yaw);
                }

                b.Close(false);
                taken.push_back(Vec3F(p.x, p.y, radius));
                mProps++;
                mHouses++;
                if (plan.look == 2)
                {
                    barn = p + Vec2F(toMiddle.y, -toMiddle.x)*(radius + 170.0f);
                    barnBuilt = true;
                }
                break;
            }
        }

        // A market stall in the middle of the hamlet
        if (isFree(hamlet.x, hamlet.y, 140.0f, 0.3f, false))
        {
            Builder& b = nearField(hamlet.x, hamlet.y) ? casters : props;
            if (placeModel(b, "stall", hamlet.x, hamlet.y, 0.02f, 1.0f, turn))
                taken.push_back(Vec3F(hamlet.x, hamlet.y, 140.0f));
        }

        // The mill of the middle ages stands on its own a little way off, later a silo stands by the barn
        if (quality > 0)
        {
            Vec2F spot = barn;
            bool found = era > 0 && barnBuilt && isFree(spot.x, spot.y, 140.0f, 0.3f, false);
            for (int attempt = 0; attempt < 12 && !found && era == 0; attempt++)
            {
                float angle = random.Range(0.0f, 2.0f*kPi);
                spot = hamlet + Vec2F(std::cos(angle), std::sin(angle))*random.Range(1100.0f, 1500.0f);
                found = isFree(spot.x, spot.y, 260.0f, 0.2f, false);
            }

            if (found)
            {
                Vec2F toZone = Vec2F((zone.x0 + zone.x1)*0.5f, zone.y0) - spot;
                float yaw = std::atan2(-toZone.x, toZone.y);
                Builder& b = nearField(spot.x, spot.y) ? casters : props;
                if (era == 0)
                {
                    if (!placeScaled(b, "mill", groundAt(spot.x, spot.y, 8.0f), yaw, 0.0f, 0.0f))
                        Windmill(b, Frame(groundAt(spot.x, spot.y, 3.0f), yaw, meter), random);
                }
                else
                    Silo(b, Frame(groundAt(spot.x, spot.y, 3.0f), yaw, meter), era == 1 ? Color4(198, 186, 166, 255) : Color4(206, 212, 218, 255));

                b.Close(false);
                taken.push_back(Vec3F(spot.x, spot.y, (era == 0 ? 2.6f : 1.8f)*meter + 40.0f));
                mProps++;
            }
        }
    }

    // Groves at the sides of the field and behind the castle
    int groves = (int)(7.0f*share + 0.5f);
    for (int g = 0; g < groves; g++)
    {
        Vec2F center;
        bool found = false;
        for (int attempt = 0; attempt < 40 && !found; attempt++)
        {
            float side = random.Next() < 0.5f ? -1.0f : 1.0f;
            float x = side < 0.0f ? zone.x0 - random.Range(500.0f, 4200.0f) : zone.x1 + random.Range(500.0f, 4200.0f);
            float y = random.Range(front - 2500.0f, back + 4200.0f);

            // Some stand behind the castle, where the battery sees them over it
            if (g % 3 == 0)
            {
                x = random.Range(zone.x0 - 1500.0f, zone.x1 + 1500.0f);
                y = back + random.Range(1300.0f, 3800.0f);
            }
            found = isFree(x, y, 300.0f, 0.7f, false);
            center = Vec2F(x, y);
        }

        if (!found)
            continue;

        int count = 5 + (int)(random.Next()*8.0f);
        for (int k = 0; k < count; k++)
        {
            float angle = random.Range(0.0f, 2.0f*kPi);
            float out = random.Range(0.0f, 850.0f);
            float x = center.x + std::cos(angle)*out;
            float y = center.y + std::sin(angle)*out;
            if (!isFree(x, y, 120.0f, 0.75f, false))
                continue;

            tree(nearField(x, y) ? casters : props, x, y, 1.0f);
        }

        for (int k = 0; k < 4; k++)
        {
            float angle = random.Range(0.0f, 2.0f*kPi);
            float x = center.x + std::cos(angle)*random.Range(600.0f, 1100.0f);
            float y = center.y + std::sin(angle)*random.Range(600.0f, 1100.0f);
            if (!isFree(x, y, 60.0f, 0.75f, false))
                continue;

            bush(props, x, y, random.Range(90.0f, 150.0f), random.Next() < 0.5f ? leaves : leavesAlt);
            props.Close(false);
            mProps++;
        }
    }

    // Lone trees with a bush or a rock at their foot, nearer to the field
    int lone = (int)(12.0f*share + 0.5f);
    for (int k = 0; k < lone; k++)
    {
        for (int attempt = 0; attempt < 20; attempt++)
        {
            float x = random.Next() < 0.5f ? zone.x0 - random.Range(250.0f, 2200.0f) : zone.x1 + random.Range(250.0f, 2200.0f);
            float y = random.Range(front - 3000.0f, back + 2500.0f);
            if (!isFree(x, y, 150.0f, 0.6f, false))
                continue;

            tree(casters, x, y, random.Range(0.9f, 1.15f));
            float angle = random.Range(0.0f, 2.0f*kPi);
            float footX = x + std::cos(angle)*160.0f, footY = y + std::sin(angle)*160.0f;
            if (random.Next() < 0.5f)
                bush(casters, footX, footY, random.Range(80.0f, 120.0f), leavesAlt);
            else
                rock(casters, footX, footY, random.Range(70.0f, 120.0f));

            casters.Close(false);
            break;
        }
    }

    // Boulders and bushes scattered over the slopes and the edges of the field
    int scattered = (int)(34.0f*share + 0.5f);
    for (int k = 0; k < scattered; k++)
    {
        for (int attempt = 0; attempt < 12; attempt++)
        {
            float x = random.Range(zone.x0 - 4500.0f, zone.x1 + 4500.0f);
            float y = random.Range(front - 4000.0f, back + 5000.0f);
            if (!isFree(x, y, 80.0f, 0.9f, false))
                continue;

            Builder& b = nearField(x, y) ? casters : props;
            if (random.Next() < 0.65f)
                rock(b, x, y, random.Range(70.0f, 200.0f));
            else
                bush(b, x, y, random.Range(80.0f, 150.0f), random.Next() < 0.5f ? leaves : leavesAlt);

            b.Close(false);
            mProps++;
            break;
        }
    }

    // Farmsteads at the sides of the field: haystacks, a cart, a wood pile, barrels and crates, a well, a fenced
    // paddock and a crop field, turned to face the field
    int farms = quality == 0 ? 1 : 2;
    for (int farm = 0; farm < farms; farm++)
    {
        float side = farm == 0 ? (random.Next() < 0.5f ? -1.0f : 1.0f) : 0.0f;
        Vec2F center;
        bool found = false;
        for (int attempt = 0; attempt < 40 && !found; attempt++)
        {
            float useSide = side != 0.0f ? side : (random.Next() < 0.5f ? -1.0f : 1.0f);
            float x = useSide < 0.0f ? zone.x0 - random.Range(700.0f, 2200.0f) : zone.x1 + random.Range(700.0f, 2200.0f);
            float y = random.Range(front - 2200.0f, back + 1500.0f);
            found = isFree(x, y, 700.0f, 0.18f, false);
            center = Vec2F(x, y);
        }

        if (!found)
            continue;

        float yaw = std::atan2((zone.y0 + zone.y1)*0.5f - center.y, (zone.x0 + zone.x1)*0.5f - center.x);
        Vec2F along(std::cos(yaw), std::sin(yaw));
        Vec2F across(-along.y, along.x);
        auto at = [&](float a, float c) { return center + along*a + across*c; };
        auto placeAt = [&](float a, float c, float sink) { Vec2F p = at(a, c); return groundAt(p.x, p.y, sink); };

        for (int k = 0; k < 3; k++)
        {
            Vec2F p = at(random.Range(-250.0f, 150.0f), -350.0f + (float)k*230.0f);
            if (isFree(p.x, p.y, 0.0f, 0.3f, false))
                Haystack(casters, Frame(groundAt(p.x, p.y, 12.0f), random.Range(0.0f, 2.0f*kPi), random.Range(170.0f, 230.0f)), random);
        }

        Vec2F cartAt = at(250.0f, 120.0f);
        if (!placeModel(casters, "cart", cartAt.x, cartAt.y, 0.0f, 1.0f, yaw + random.Range(-0.8f, 0.8f)))
            Cart(casters, Frame(placeAt(250.0f, 120.0f, 2.0f), yaw + random.Range(-0.8f, 0.8f), 150.0f), random);
        WoodPile(casters, Frame(placeAt(-120.0f, 380.0f, 4.0f), yaw + kPi*0.5f, 120.0f));
        if (!placeScaled(casters, "well", placeAt(380.0f, -260.0f, 6.0f), yaw, 0.0f, 0.0f))
            Well(casters, Frame(placeAt(380.0f, -260.0f, 4.0f), yaw, 130.0f));
        for (int k = 0; k < 3; k++)
        {
            Vec2F p = at(40.0f + (float)k*48.0f, 470.0f + (float)(k % 2)*50.0f);
            if (!placeModel(casters, k == 1 ? "bucket" : "bag", p.x, p.y, 0.0f, 1.0f))
                placeModel(casters, "crate", p.x, p.y, 0.0f, 1.0f);
        }

        Vec2F crateAt = at(-40.0f, 520.0f);
        if (!placeModel(casters, "crate", crateAt.x, crateAt.y, 0.0f, 1.0f, yaw + 0.3f))
        {
            Crate(casters, Frame(placeAt(-40.0f, 520.0f, 2.0f), yaw + 0.3f, 100.0f), 0.55f);
            Crate(casters, Frame(placeAt(-40.0f, 520.0f, -52.0f), yaw + 0.8f, 100.0f), 0.42f);
        }

        // The rest of the yard: crates of the harvest, a bucket, sacks, a bench, a scarecrow of a dummy
        const char* yard[] = { "farmcrate", "farmcrate", "bucket", "bag", "bag", "bench", "dummy" };
        Vec2F spots[] = { Vec2F(-130.0f, 500.0f), Vec2F(-150.0f, 420.0f), Vec2F(330.0f, -200.0f), Vec2F(110.0f, 560.0f),
                          Vec2F(150.0f, 540.0f), Vec2F(250.0f, 330.0f), Vec2F(-420.0f, 0.0f) };
        for (int k = 0; k < 7; k++)
        {
            Vec2F p = at(spots[k].x, spots[k].y);
            if (isFree(p.x, p.y, 0.0f, 0.4f, false))
                placeModel(casters, yard[k], p.x, p.y, 0.0f, 1.0f, yaw + random.Range(-0.6f, 0.6f));
        }
        casters.Close(false);
        mProps += 9;

        // The paddock: a fence around a rectangle behind the farm, open towards it
        float fenceA0 = -900.0f, fenceA1 = -400.0f, fenceC0 = -500.0f, fenceC1 = 500.0f;
        Vec2F corners[4] = { at(fenceA0, fenceC0), at(fenceA1, fenceC0), at(fenceA1, fenceC1), at(fenceA0, fenceC1) };
        for (int edge = 0; edge < 4; edge++)
        {
            Vec2F from = corners[edge];
            Vec2F to = corners[(edge + 1) % 4];
            float length = (to - from).Length();
            int spans = Math::Max(1, (int)(length/170.0f));
            Vec2F step = (to - from)/(float)spans;
            float direction = std::atan2(step.y, step.x);
            for (int s = 0; s < spans; s++)
            {
                if (edge == 1 && s == spans/2)
                    continue;

                Vec2F p = from + step*(float)s;
                if (!isFree(p.x, p.y, -100.0f, 0.4f, false))
                    continue;

                if (!fence(groundAt(p.x + step.x*0.5f, p.y + step.y*0.5f, 4.0f), direction, step.Length()))
                    Fence(props, Frame(groundAt(p.x, p.y, 4.0f), direction, 100.0f), step.Length()/100.0f);
            }
        }

        // A crop field: rows of the imported wheat; made rows of wheat or of greens on dark soil without it
        bool planted = pickModel("wheat") != nullptr;
        bool wheat = planted || random.Next() < 0.6f;
        for (int row = 0; row < 12 && planted; row++)
        {
            float c = -480.0f + (float)row*85.0f;
            for (float a = 500.0f; a <= 1350.0f; a += 48.0f)
            {
                Vec2F p = at(a + random.Range(-10.0f, 10.0f), c + random.Range(-10.0f, 10.0f));
                if (isFree(p.x, p.y, -150.0f, 0.2f, false))
                    placeModel(props, "wheat", p.x, p.y, 0.02f, 1.0f);
            }

            props.Close(false);
        }

        Color4 crop = wheat ? Color4(214, 182, 92, 255) : Color4(92, 140, 70, 255);
        Color4 soil(104, 82, 62, 255);
        for (int row = 0; row < 12 && !planted; row++)
        {
            float c = -480.0f + (float)row*85.0f;
            Vec2F a = at(500.0f, c);
            Vec2F d = at(1350.0f, c);
            if (!isFree(a.x, a.y, -150.0f, 0.2f, false) || !isFree(d.x, d.y, -150.0f, 0.2f, false))
                continue;

            int pieces = 6;
            for (int k = 0; k < pieces; k++)
            {
                Vec2F p0 = Math::Lerp(a, d, (float)k/(float)pieces);
                Vec2F p1 = Math::Lerp(a, d, (float)(k + 1)/(float)pieces);
                Vec3F from = groundAt(p0.x, p0.y, -14.0f);
                Vec3F to = groundAt(p1.x, p1.y, -14.0f);
                Frame frame(Vec3F(), 0.0f, 1.0f);
                props.Paint(Tile::Soil, 120.0f);
                Cylinder(props, frame, from - Vec3F(0.0f, 0.0f, 4.0f), to - Vec3F(0.0f, 0.0f, 4.0f), 34.0f, 6, soil, soil, false);
                props.Paint(Tile::Crops, 90.0f);
                Cylinder(props, frame, from + Vec3F(0.0f, 0.0f, wheat ? 14.0f : 6.0f), to + Vec3F(0.0f, 0.0f, wheat ? 14.0f : 6.0f),
                         wheat ? 22.0f : 26.0f, 6, Shade(crop, 0.85f + 0.1f*(float)(row % 2)), crop, false);
            }

            props.Close(false);
        }

        mProps++;
    }

    // Fences along the road on its way to the field, and a signpost where it comes into it
    if (roadWidth > 0.0f)
    {
        Vec2F way = roadGate - roadStart;
        float length = way.Length();
        Vec2F direction = way/Math::Max(length, 1.0f);
        Vec2F normal(-direction.y, direction.x);
        float yaw = std::atan2(direction.y, direction.x);
        for (float t = 0.0f; t < length; t += 175.0f)
        {
            for (int side = -1; side <= 1; side += 2)
            {
                Vec2F p = roadStart + direction*t + normal*((roadWidth*0.5f + 90.0f)*(float)side);
                if ((int)(t/175.0f + (float)side) % 9 == 0 || !isFree(p.x, p.y, -roadWidth, 0.3f, false))
                    continue;

                Vec2F middle = p + direction*87.5f;
                if (!fence(groundAt(middle.x, middle.y, 4.0f), yaw, 175.0f))
                    Fence(props, Frame(groundAt(p.x, p.y, 4.0f), yaw, 100.0f), 1.75f);
            }

            props.Close(false);
        }

        float t = Math::Clamp((zone.y0 - 250.0f - roadStart.y)/Math::Max(way.y, 1.0f), 0.0f, 1.0f);
        Vec2F post = roadStart + way*t + normal*(roadWidth*0.5f + 120.0f);
        if (isFree(post.x, post.y, -roadWidth, 0.5f, true))
        {
            Signpost(casters, Frame(groundAt(post.x, post.y, 4.0f), yaw + kPi*0.5f, 130.0f));
            casters.Close(false);
            mProps++;
        }
    }

    // Grass, flowers and plants over the field and around it, pebbles here and there: thick near the battery, thinner
    // far away. Without the imported models, tufts of grass and flowers made here
    // ... in clumps of a few, as grass grows
    bool planted = pickModel("grass") != nullptr;
    int clumps = quality == 0 ? 0 : (int)((quality == 1 ? 130.0f : 220.0f)*share);
    for (int k = 0; k < clumps && planted; k++)
    {
        float near = random.Next();
        float cx = random.Range(zone.x0 - 1800.0f, zone.x1 + 1800.0f);
        float cy = Math::Lerp(front - fieldBack - 800.0f, back + 1500.0f, near*near*near);
        float roll = random.Next();
        const char* role = roll < 0.66f ? "grass" : roll < 0.8f ? "flowers" : roll < 0.93f ? "plant" : "pebble";
        int count = 1 + (int)(random.Next()*(role[0] == 'g' ? 3.0f : 1.6f));
        for (int i = 0; i < count; i++)
        {
            float angle = random.Next()*kPi*2.0f;
            float out = i == 0 ? 0.0f : random.Range(35.0f, 95.0f);
            float x = cx + std::cos(angle)*out, y = cy + std::sin(angle)*out;
            if (!isFree(x, y, 30.0f, 0.8f, true))
                continue;

            placeModel(small, role, x, y, 0.02f, 1.0f);
            small.Close(false);
        }
    }

    int tufts = planted || quality == 0 ? 0 : (int)((quality == 1 ? 450.0f : 900.0f)*share);
    Color4 grassBase = Mix(Color4(70, 112, 50, 255), look.foliage, 0.2f);
    Color4 grassTip = Mix(Color4(150, 176, 84, 255), look.foliageAlt, 0.25f);
    Color4 petalsColors[4] = { Color4(250, 248, 236, 255), Color4(250, 214, 96, 255), Color4(236, 140, 170, 255), Color4(150, 170, 240, 255) };
    for (int k = 0; k < tufts; k++)
    {
        float near = random.Next();
        float x = random.Range(zone.x0 - 1800.0f, zone.x1 + 1800.0f);
        float y = Math::Lerp(front - fieldBack - 800.0f, back + 1500.0f, near*near*near);
        if (!isFree(x, y, 30.0f, 0.8f, true))
            continue;

        Frame frame(groundAt(x, y, 2.0f), random.Range(0.0f, 2.0f*kPi), random.Range(55.0f, 95.0f));
        small.Paint(Tile::Grass, 1.0f);
        Tuft(small, frame, random, grassBase, grassTip, 7);
        small.Paint(Tile::Plain, 1.0f);
        if (random.Next() < 0.4f)
            Flowers(small, frame, random, petalsColors[(int)(random.Next()*3.99f)], grassBase);

        small.Close(false);
    }

    // Drawbridges over the moat and the ditches the road crosses
    std::vector<Vec3F> banks;
    ground->GetRoadGaps(banks);
    for (size_t i = 0; i + 1 < banks.size(); i += 2)
        Drawbridge(casters, random, banks[i], banks[i + 1], 200.0f);
    mBridges = (int)banks.size()/2;

    casters.Close(true);
    props.Close(true);
    small.Close(true);

    mModelVertices = "";
    for (auto& item : roleVertices)
        mModelVertices += String(item.first.c_str()) + " " + String(item.second) + " ";

    for (auto* builder : { &casters, &props, &small })
    {
        for (int i = 0; i < builder->meshes.Count(); i++)
        {
            mMeshes.Add(builder->meshes[i]);
            mMeshBounds.Add(builder->bounds[i]);
            mMeshCut.Add(builder->cuts[i]);
        }

        if (builder == &casters)
            mCasters = mMeshes.Count();
    }
}

SceneDrawableCategory Scenery::GetSceneDrawableCategory() const
{
    return SceneDrawableCategory::Scene3D;
}

bool Scenery::Get3DDrawableBounds(AABB& bounds)
{
    if (!mHasBounds)
        return false;

    bounds = mBounds;
    return true;
}

void Scenery::OnDraw()
{
    PerfMeter::Scope perfScope("scenery");
    // Only the props by the field cast shadows, all staying put: the far land and the small ones would keep the map
    // redrawn. Into the shadow map by the material that cuts their leaves out
    if (SceneLighting::IsDrawingShadows())
    {
        if (SceneLighting::GetShadowLayer() != SceneLighting::ShadowLayer::Moving)
            DrawMeshes(SceneLighting::GetPropsShadowMaterial(), mCasters, -1);

        return;
    }

    // The ones with holes and the far land are drawn after the rest of the opaque world, hidden by it
    const Ref<Material>& solid = SceneLighting::GetPropsSolidMaterial();
    DrawMeshes(solid ? solid : SceneLighting::GetPropsMaterial(), mMeshes.Count(), solid ? 0 : -1);
    mDrawnFrame = o2Time.GetCurrentFrame();
    if (mLateDrawn != this)
    {
        mLateDrawn = this;
        SceneLighting::SetCutPropsDraw(this, [this]() { DrawLate(); });
    }
}

void Scenery::DrawLate()
{
    if (mDrawnFrame != o2Time.GetCurrentFrame())
        return;

    if (SceneLighting::GetPropsSolidMaterial())
        DrawMeshes(SceneLighting::GetPropsMaterial(), mMeshes.Count(), 1);

    if (mHorizon)
    {
        if (mHorizon->GetMaterial() != SceneLighting::GetTerrainMaterial())
            mHorizon->SetMaterial(SceneLighting::GetTerrainMaterial());

        mHorizon->Draw();
    }
}

// The meshes of the first count in the view, by the material: all of them (cut -1), the solid (0) or the ones with
// holes (1)
void Scenery::DrawMeshes(const Ref<Material>& material, int count, int cut)
{
    if (!material)
        return;

    static Vector<int> order;
    order.Clear();
    for (int i = 0; i < count && i < mMeshes.Count(); i++)
    {
        if (cut >= 0 && i < mMeshCut.Count() && mMeshCut[i] != cut)
            continue;

        if (SceneLighting::IsVisible(mMeshBounds[i]))
            order.Add(i);
    }

    SceneLighting::SortNearFirst(order, mMeshBounds);
    for (int i : order)
    {
        if (mMeshes[i]->GetMaterial() != material)
            mMeshes[i]->SetMaterial(material);

        mMeshes[i]->Draw();
    }
}

void Scenery::OnRemoveFromScene()
{
    if (mLateDrawn == this)
        SceneLighting::SetCutPropsDraw(this, Function<void()>());

    mLateDrawn = nullptr;
}
// --- META ---

DECLARE_CLASS(SceneryModel, SceneryModel);

DECLARE_CLASS(Scenery, Scenery);
// --- END META ---
