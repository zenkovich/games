#include "o2/stdafx.h"
#include "ModelBake.h"

#include <cmath>
#include <unordered_map>

Vector<Vec3F> SmoothNormals(const Vector<Vec3F>& points, const Vector<Vec3F>& normals, const Vector<UInt>& indices,
                            float crease)
{
    Vector<Vec3F> result;
    result.Resize(points.Count());
    for (int i = 0; i < points.Count(); i++)
        result[i] = i < normals.Count() ? normals[i] : Vec3F(0.0f, 0.0f, 1.0f);

    // The faces around every point, by the point rounded to a grid finer than the models' details
    std::unordered_map<int64_t, std::vector<Vec3F>> faces;
    auto key = [](const Vec3F& p)
    {
        int64_t x = (int64_t)std::llround(p.x*2000.0f), y = (int64_t)std::llround(p.y*2000.0f),
                z = (int64_t)std::llround(p.z*2000.0f);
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

void BakeTextured(const Mesh3DAsset& model, const Vec3F& position, float yaw, const Vec3F& scale, float shade,
                  std::vector<Vertex>& vertices, std::vector<VertexIndex>& indexes, UInt limit,
                  const std::function<void()>& flush)
{
    const auto& points = model.vertices;
    const auto& normals = model.normals;
    const auto& uvs = model.uvs;
    const auto& indices = model.indices;
    if (points.IsEmpty() || indices.IsEmpty() || (UInt)points.Count() > limit)
        return;

    if (vertices.size() + (size_t)points.Count() > limit)
        flush();

    float c = std::cos(yaw);
    float s = std::sin(yaw);
    UInt color = Color4((int)Math::Clamp(255.0f*shade, 0.0f, 255.0f), (int)Math::Clamp(255.0f*shade, 0.0f, 255.0f),
                        (int)Math::Clamp(255.0f*shade, 0.0f, 255.0f), 255).ABGR();
    size_t base = vertices.size();
    for (int i = 0; i < points.Count(); i++)
    {
        Vec3F local(points[i].x*scale.x, points[i].y*scale.y, points[i].z*scale.z);
        Vec3F at = position + Vec3F(local.x*c - local.y*s, local.x*s + local.y*c, local.z);
        Vec3F normal = i < normals.Count() ? normals[i] : Vec3F(0.0f, 0.0f, 1.0f);
        normal = Vec3F(normal.x/scale.x, normal.y/scale.y, normal.z/scale.z).Normalized();
        Vec2F uv = i < uvs.Count() ? uvs[i] : Vec2F();

        Vertex vertex(at.x, at.y, at.z, color, uv.x, uv.y);
        vertex.nx = normal.x*c - normal.y*s;
        vertex.ny = normal.x*s + normal.y*c;
        vertex.nz = normal.z;
        vertices.push_back(vertex);
    }

    for (int k = 0; k < indices.Count(); k++)
        indexes.push_back((VertexIndex)(base + indices[k]));
}
