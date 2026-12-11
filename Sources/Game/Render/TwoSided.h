#pragma once

#include <cstdint>
#include <cstring>
#include <numeric>
#include <unordered_map>
#include <vector>

// The scene is drawn with the back faces culled, which is only right for closed surfaces: a part of a mesh that is
// not closed - a card of leaves, a blade of grass, a fence of one plane - gets its triangles once more the other way
// round and shows from both sides as before. A part is closed when every edge of it is met once each way
namespace TwoSided
{
    // Returns for each triangle from firstIndex on whether it belongs to a part that is not closed. position(vertex)
    // returns a pointer to its three coordinates; points of the same coordinates are one point
    template<typename TVertex, typename TIndex, typename TPosition>
    std::vector<bool> FindOpen(const std::vector<TVertex>& vertices, const std::vector<TIndex>& indexes,
                               size_t firstIndex, TPosition position)
    {
        size_t triangles = indexes.size() > firstIndex ? (indexes.size() - firstIndex)/3 : 0;
        std::vector<bool> open(triangles, false);

        struct PointKey
        {
            uint32_t bits[3];
            bool operator==(const PointKey& other) const { return memcmp(bits, other.bits, sizeof(bits)) == 0; }
        };

        struct PointHash
        {
            size_t operator()(const PointKey& key) const
            {
                uint64_t hash = 1469598103934665603ull;
                for (uint32_t bits : key.bits)
                    hash = (hash ^ bits)*1099511628211ull;

                return (size_t)hash;
            }
        };

        std::unordered_map<PointKey, uint32_t, PointHash> pointIds;
        std::vector<uint32_t> pointOf(vertices.size(), UINT32_MAX);
        auto pointId = [&](TIndex index)
        {
            if (pointOf[index] != UINT32_MAX)
                return pointOf[index];

            PointKey key;
            const float* coordinates = position(vertices[index]);
            for (int i = 0; i < 3; i++)
            {
                float value = coordinates[i] == 0.0f ? 0.0f : coordinates[i];
                memcpy(&key.bits[i], &value, sizeof(float));
            }

            auto inserted = pointIds.emplace(key, (uint32_t)pointIds.size());
            pointOf[index] = inserted.first->second;
            return pointOf[index];
        };

        std::vector<size_t> parent(triangles);
        std::iota(parent.begin(), parent.end(), 0);
        auto root = [&](size_t t)
        {
            while (parent[t] != t)
            {
                parent[t] = parent[parent[t]];
                t = parent[t];
            }

            return t;
        };

        struct Edge
        {
            int    forward = 0;  // Times it goes from the lower point to the higher one
            int    backward = 0;
            size_t triangle = 0; // The first triangle on it
        };

        std::unordered_map<uint64_t, Edge> edges;
        std::vector<bool> degenerate(triangles, false);
        for (size_t t = 0; t < triangles; t++)
        {
            uint32_t points[3];
            for (int k = 0; k < 3; k++)
                points[k] = pointId(indexes[firstIndex + t*3 + k]);

            if (points[0] == points[1] || points[1] == points[2] || points[2] == points[0])
            {
                degenerate[t] = true;
                continue;
            }

            for (int k = 0; k < 3; k++)
            {
                uint32_t from = points[k], to = points[(k + 1)%3];
                uint64_t key = from < to ? ((uint64_t)from << 32) | to : ((uint64_t)to << 32) | from;
                auto inserted = edges.emplace(key, Edge());
                Edge& edge = inserted.first->second;
                if (inserted.second)
                    edge.triangle = t;
                else
                    parent[root(t)] = root(edge.triangle);

                if (from < to)
                    edge.forward++;
                else
                    edge.backward++;
            }
        }

        std::vector<bool> openPart(triangles, false);
        for (auto& item : edges)
        {
            if (item.second.forward != item.second.backward)
                openPart[root(item.second.triangle)] = true;
        }

        for (size_t t = 0; t < triangles; t++)
            open[t] = !degenerate[t] && openPart[root(t)];

        return open;
    }

    // Adds the triangles of the parts that are not closed once more the other way round, each right after its own: the
    // GPU takes their corners from the ones it has just placed. Returns how many
    template<typename TVertex, typename TIndex, typename TPosition>
    size_t AddBackFaces(const std::vector<TVertex>& vertices, std::vector<TIndex>& indexes, size_t firstIndex,
                        TPosition position)
    {
        std::vector<bool> open = FindOpen(vertices, indexes, firstIndex, position);
        size_t added = 0;
        for (bool value : open)
            added += value ? 1 : 0;

        if (added == 0)
            return 0;

        std::vector<TIndex> result;
        result.reserve(indexes.size() + added*3);
        result.insert(result.end(), indexes.begin(), indexes.begin() + firstIndex);
        for (size_t t = 0; t < open.size(); t++)
        {
            size_t at = firstIndex + t*3;
            TIndex a = indexes[at], b = indexes[at + 1], c = indexes[at + 2];
            result.insert(result.end(), { a, b, c });
            if (open[t])
                result.insert(result.end(), { a, c, b });
        }

        result.insert(result.end(), indexes.begin() + firstIndex + open.size()*3, indexes.end());
        indexes.swap(result);
        return added;
    }
}
