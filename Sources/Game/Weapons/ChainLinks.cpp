#include "o2/stdafx.h"
#include "ChainLinks.h"

#include "Physics/PhysicsUtils.h"
#include "o2/Utils/System/Time/Time.h"

#include <cmath>

namespace
{
    const int kRing = 10; // Points around a link
    const int kTube = 4;  // Points around the wire
}

void ChainLinks::Track(b3BodyId from, b3BodyId to, float length)
{
    mFrom = from;
    mTo = to;
    mLength = length;
    mShown = true;
}

void ChainLinks::Hide()
{
    mShown = false;
}

bool ChainLinks::IsShown() const
{
    return mShown;
}

SceneDrawableCategory ChainLinks::GetSceneDrawableCategory() const
{
    return SceneDrawableCategory::Scene3D;
}

bool ChainLinks::Get3DDrawableBounds(AABB& bounds)
{
    Vec3F from, to;
    if (!GetEnds(from, to))
        return false;

    Vec3F margin(mLength, mLength, mLength);
    bounds = AABB(Vec3F(Math::Min(from.x, to.x), Math::Min(from.y, to.y), Math::Min(from.z, to.z)) - margin,
                  Vec3F(Math::Max(from.x, to.x), Math::Max(from.y, to.y), Math::Max(from.z, to.z)) + margin);
    return true;
}

bool ChainLinks::GetEnds(Vec3F& from, Vec3F& to) const
{
    if (!mShown || !b3Body_IsValid(mFrom) || !b3Body_IsValid(mTo) || !b3Body_IsEnabled(mFrom) || !b3Body_IsEnabled(mTo))
        return false;

    from = PhysicsUtils::PointToWorld(b3Body_GetPosition(mFrom));
    to = PhysicsUtils::PointToWorld(b3Body_GetPosition(mTo));
    return true;
}

void ChainLinks::OnDraw()
{
    Vec3F from, to;
    if (!GetEnds(from, to))
        return;

    int frame = o2Time.GetCurrentFrame();
    if (frame != mBuiltFrame)
    {
        mBuiltFrame = frame;
        Rebuild();
    }

    if (mMesh && mMesh->polyCount > 0)
        mMesh->Draw();
}

// Every link is a flattened torus along the chain, turned a quarter round from its neighbours
void ChainLinks::Rebuild()
{
    Vec3F from, to;
    GetEnds(from, to);

    int count = Math::Max(links, 2);
    UInt vertexCount = (UInt)(count*kRing*kTube);
    UInt polyCount = (UInt)(count*kRing*kTube*2);
    if (!mMesh)
        mMesh = mmake<Mesh>(TextureRef(), vertexCount, polyCount);

    if (mMesh->GetMaxVertexCount() < vertexCount || mMesh->GetMaxPolyCount() < polyCount)
        mMesh->Resize(vertexCount, polyCount);

    Vec3F delta = to - from;
    float distance = delta.Length();
    Vec3F along = distance > 0.01f ? delta*(1.0f/distance) : Vec3F(1.0f, 0.0f, 0.0f);
    Vec3F across = along.Cross(Vec3F(0.0f, 0.0f, 1.0f));
    across = across.SqrLength() > 0.0001f ? across.Normalized() : Vec3F(0.0f, 1.0f, 0.0f);
    Vec3F up = across.Cross(along).Normalized();

    float slack = Math::Max(0.0f, mLength - distance);
    float step = distance/(float)count;
    float halfLength = Math::Max(step*0.62f, linkWidth*0.6f);
    float halfWidth = linkWidth*0.5f;
    float tube = wire*0.5f;
    UInt shade = color.ABGR();

    Vertex* vertices = mMesh->GetVertices<Vertex>();
    VertexIndex* indexes = mMesh->GetIndexes();
    UInt vertex = 0;
    UInt index = 0;

    for (int k = 0; k < count; k++)
    {
        float t = ((float)k + 0.5f)/(float)count;
        Vec3F center = from + delta*t - Vec3F(0.0f, 0.0f, slack*0.6f*4.0f*t*(1.0f - t));

        // The sag tilts the links along the curve
        float slope = slack*0.6f*4.0f*(1.0f - 2.0f*t)/Math::Max(distance, 1.0f);
        Vec3F axis = (along - Vec3F(0.0f, 0.0f, slope)).Normalized();
        Vec3F side = (k % 2 == 0) ? across : up;
        Vec3F normalOut = axis.Cross(side).Normalized();

        UInt first = vertex;
        for (int i = 0; i < kRing; i++)
        {
            float a = (float)i/(float)kRing*Math::PI()*2.0f;
            Vec3F ringPoint = center + axis*(std::cos(a)*(halfLength - tube)) + side*(std::sin(a)*(halfWidth - tube));
            Vec3F ringNormal = (axis*(std::cos(a)/halfLength) + side*(std::sin(a)/halfWidth)).Normalized();

            for (int j = 0; j < kTube; j++)
            {
                float b = (float)j/(float)kTube*Math::PI()*2.0f;
                Vec3F normal = (ringNormal*std::cos(b) + normalOut*std::sin(b)).Normalized();
                Vec3F position = ringPoint + normal*tube;

                Vertex& out = vertices[vertex++];
                out.x = position.x;
                out.y = position.y;
                out.z = position.z;
                out.nx = normal.x;
                out.ny = normal.y;
                out.nz = normal.z;
                out.color = shade;
                out.tu = 0.0f;
                out.tv = 0.0f;
            }

        }

        for (int i = 0; i < kRing; i++)
        {
            for (int j = 0; j < kTube; j++)
            {
                UInt a = first + (UInt)(i*kTube + j);
                UInt b = first + (UInt)(((i + 1)%kRing)*kTube + j);
                UInt c = first + (UInt)(((i + 1)%kRing)*kTube + (j + 1)%kTube);
                UInt d = first + (UInt)(i*kTube + (j + 1)%kTube);
                indexes[index++] = a;
                indexes[index++] = b;
                indexes[index++] = c;
                indexes[index++] = a;
                indexes[index++] = c;
                indexes[index++] = d;
            }
        }
    }

    mMesh->vertexCount = vertex;
    mMesh->polyCount = index/3;
}
// --- META ---

DECLARE_CLASS(ChainLinks, ChainLinks);
// --- END META ---
