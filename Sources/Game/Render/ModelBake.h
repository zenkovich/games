#pragma once

#include "o2/Assets/Types/Mesh3DAsset.h"
#include "o2/Render/Meshes/Mesh.h"

#include <functional>
#include <vector>

using namespace o2;

// Smooth normals: faces meeting at a point share one unless they meet at an edge sharper than the crease, degrees
Vector<Vec3F> SmoothNormals(const Vector<Vec3F>& points, const Vector<Vec3F>& normals, const Vector<UInt>& indices,
                            float crease);

// Appends an imported model painted with its props atlas tiles, placed in the world; flush starts a mesh at the limit
void BakeTextured(const Mesh3DAsset& model, const Vec3F& position, float yaw, const Vec3F& scale, float shade,
                  std::vector<Vertex>& vertices, std::vector<VertexIndex>& indexes, UInt limit,
                  const std::function<void()>& flush);
