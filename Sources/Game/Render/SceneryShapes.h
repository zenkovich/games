#pragma once

#include "Render/ModelBake.h"
#include "Render/SceneLighting.h"
#include "Render/TwoSided.h"
#include "o2/Assets/Types/Mesh3DAsset.h"
#include "o2/Render/Meshes/Mesh.h"
#include "o2/Utils/Math/Color.h"

#include <vector>

using namespace o2;

// Procedural low-poly pieces of the scenery: the trees, the bushes, the rocks, the props of the yards and the houses
namespace SceneryShapes
{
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

    using Tile = SceneLighting::PropsTile;

    // Smooth shaded triangles gathered in the world, made into batch-sized meshes, painted with the last set atlas tile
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
        UInt Add(const Vec3F& position, const Vec3F& normal, const Color4& color, float across = 0.0f,
                 float along = 0.0f)
        {
            if (turned)
                std::swap(across, along);

            // The plain tile is the flat-colour palette of imported models: its first cell is plain grey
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

        // Makes meshes by land patch (so unseen patches are culled), cutting big ones; tiles with holes go apart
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
                        box.min = Vec3F(Math::Min(box.min.x, out[i].x), Math::Min(box.min.y, out[i].y),
                                        Math::Min(box.min.z, out[i].z));
                        box.max = Vec3F(Math::Max(box.max.x, out[i].x), Math::Max(box.max.y, out[i].y),
                                        Math::Max(box.max.z, out[i].z));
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

        Frame(const Vec3F& at, float yaw, float scale):
            at(at), cosine(std::cos(yaw)), sine(std::sin(yaw)), scale(scale) {}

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

    float Noise(float x, float y, float seed);

    Color4 Mix(const Color4& a, const Color4& b, float t);

    Color4 Shade(const Color4& color, float scale);

    // A cylinder between two points, with its ends closed when asked
    void Cylinder(Builder& b, const Frame& f, const Vec3F& from, const Vec3F& to, float radius, int segments,
                  const Color4& color, const Color4& ends, bool closed);

    // A tuft of grass: thin blades leaning out, lit as if they faced the sky
    void Tuft(Builder& b, const Frame& f, Random& random, const Color4& base, const Color4& tip, int blades);

    // A few flowers on stems over a tuft
    void Flowers(Builder& b, const Frame& f, Random& random, const Color4& petals, const Color4& stem);

    // The trees: a round broad-leaved one, a pine and a tall poplar
    void RoundTree(Builder& b, const Frame& f, Random& random, const Color4& leaves);

    void Pine(Builder& b, const Frame& f, Random& random, const Color4& needles);

    void Poplar(Builder& b, const Frame& f, Random& random, const Color4& leaves);

    void Bush(Builder& b, const Frame& f, Random& random, const Color4& leaves);

    void Rock(Builder& b, const Frame& f, Random& random);

    void Haystack(Builder& b, const Frame& f, Random& random);

    void WoodPile(Builder& b, const Frame& f);

    void Crate(Builder& b, const Frame& f, float size);

    void Cart(Builder& b, const Frame& f, Random& random);

    void Well(Builder& b, const Frame& f);

    // A drawbridge let down over a moat: plank deck on two beams, two posts on the castle's bank, sagging chains
    void Drawbridge(Builder& b, Random& random, const Vec3F& from, const Vec3F& to, float width);

    void Signpost(Builder& b, const Frame& f);

    // How round a ring of the far land is: the near ones follow the rectangle of the ground, the far ones a circle
    float RoundBlend(float out);

    // A fence span along the frame's X: two rails between the posts at its ends
    void Fence(Builder& b, const Frame& f, float length);

    // A house along X, door to +Y, gable roof and chimney; its frame is at the highest ground, walls go down by foot
    void House(Builder& b, const Frame& f, Random& random, float halfX, float halfY, float foot, const HouseLook& look);

    // A windmill: a round white tower under a pointed cap, four sails on its front looking to +Y
    void Windmill(Builder& b, const Frame& f, Random& random);

    // A round silo with a domed top and two dark bands
    void Silo(Builder& b, const Frame& f, const Color4& color);

    // The houses of an age: [0] the dwelling, [1] the second dwelling, [2] the barn, [3] the small one
    void EraHouses(int era, Random& random, HouseLook* looks);
}
