#include "o2/stdafx.h"
#include "TrajectoryLine.h"

#include "Render/SceneLighting.h"
#include "o2/Utils/Math/Math.h"

#include <cmath>

namespace
{
    const int kSegments = 2; // Bends of one dash along the curve

    UInt MixColor(const Color4& a, const Color4& b, float coef, float alpha)
    {
        Color4 color((int)Math::Lerp((float)a.r, (float)b.r, coef), (int)Math::Lerp((float)a.g, (float)b.g, coef),
                     (int)Math::Lerp((float)a.b, (float)b.b, coef),
                     Math::Clamp((int)(Math::Lerp((float)a.a, (float)b.a, coef)*alpha), 0, 255));
        return color.ABGR();
    }
}

void TrajectoryLine::Show(const Vector<Vec3F>& points, const Vec3F& eye)
{
    mPoints = points;
    mEye = eye;
    mShown = points.Count() > 1;

    mDistances.Clear();
    float total = 0.0f;
    for (int i = 0; i < mPoints.Count(); i++)
    {
        if (i > 0)
            total += (mPoints[i] - mPoints[i - 1]).Length();

        mDistances.Add(total);
    }

    Rebuild();
}

void TrajectoryLine::Hide()
{
    mShown = false;
}

bool TrajectoryLine::IsShown() const
{
    return mShown;
}

SceneDrawableCategory TrajectoryLine::GetSceneDrawableCategory() const
{
    return SceneDrawableCategory::Scene3D;
}

bool TrajectoryLine::Get3DDrawableBounds(AABB& bounds)
{
    if (!mShown)
        return false;

    bounds = mBounds;
    return true;
}

bool TrajectoryLine::Is3DDrawableTransparent() const
{
    return true;
}

void TrajectoryLine::OnUpdate(float dt)
{
    mTime += dt;
}

void TrajectoryLine::OnDraw()
{
    if (mShown && mMesh && mMesh->polyCount > 0)
        mMesh->Draw();
}

Vec3F TrajectoryLine::PointAt(float distance, Vec3F& tangent) const
{
    int last = mPoints.Count() - 1;
    for (int i = 1; i <= last; i++)
    {
        if (distance > mDistances[i] && i < last)
            continue;

        float length = Math::Max(mDistances[i] - mDistances[i - 1], 0.001f);
        float coef = Math::Clamp01((distance - mDistances[i - 1])/length);
        tangent = (mPoints[i] - mPoints[i - 1])*(1.0f/length);
        return mPoints[i - 1] + (mPoints[i] - mPoints[i - 1])*coef;
    }

    tangent = Vec3F(0.0f, 1.0f, 0.0f);
    return mPoints.IsEmpty() ? Vec3F() : mPoints[0];
}

void TrajectoryLine::Rebuild()
{
    if (!mShown)
        return;

    float total = mDistances.Last();
    float period = Math::Max(dashLength + gapLength, 1.0f);
    int dashes = (int)(total/period) + 2;

    UInt vertexCount = (UInt)(dashes*(kSegments + 1)*2);
    UInt polyCount = (UInt)(dashes*kSegments*2);

    if (!mMesh)
    {
        TextureRef texture;
        if (dash)
            texture = dash->GetTextureSource().texture;

        mMesh = mmake<Mesh>(texture, vertexCount, polyCount);
    }

    if (mMesh->GetMaxVertexCount() < vertexCount || mMesh->GetMaxPolyCount() < polyCount)
        mMesh->Resize(vertexCount, polyCount);

    RectF tile = SceneLighting::GetTextureRect(dash);
    Vertex* vertices = mMesh->GetVertices<Vertex>();
    VertexIndex* indexes = mMesh->GetIndexes();

    Vec3F low(1e9f, 1e9f, 1e9f);
    Vec3F high(-1e9f, -1e9f, -1e9f);
    float shift = std::fmod(mTime*speed, period);
    float fadeLength = Math::Max(total*fadeOut, 1.0f);
    float halfWidth = width*0.5f;

    UInt vertex = 0;
    UInt index = 0;
    for (int k = -1; k < dashes; k++)
    {
        float from = (float)k*period + shift;
        float to = from + dashLength;
        if (to <= 0.0f || from >= total)
            continue;

        from = Math::Max(from, 0.0f);
        to = Math::Min(to, total);
        if (vertex + (kSegments + 1)*2 > vertexCount)
            break;

        UInt first = vertex;
        for (int s = 0; s <= kSegments; s++)
        {
            float coef = (float)s/(float)kSegments;
            float distance = Math::Lerp(from, to, coef);

            Vec3F tangent;
            Vec3F point = PointAt(distance, tangent);
            Vec3F side = tangent.Cross(mEye - point).Normalized()*halfWidth;

            float appear = Math::Clamp01(distance/Math::Max(fadeIn, 1.0f));
            float vanish = Math::Clamp01((total - distance)/fadeLength);
            float alpha = appear*appear*(3.0f - 2.0f*appear)*vanish;
            UInt shade = MixColor(color, endColor, Math::Clamp01(distance/total), alpha);
            float v = Math::Lerp(tile.bottom, tile.top, coef);

            for (int edge = 0; edge < 2; edge++)
            {
                Vec3F position = point + side*(edge == 0 ? -1.0f : 1.0f);
                Vertex& out = vertices[vertex++];
                out.x = position.x;
                out.y = position.y;
                out.z = position.z;
                out.color = shade;
                out.tu = edge == 0 ? tile.left : tile.right;
                out.tv = v;
                out.nx = 0.0f;
                out.ny = 0.0f;
                out.nz = 1.0f;

                low = Vec3F(Math::Min(low.x, position.x), Math::Min(low.y, position.y), Math::Min(low.z, position.z));
                high = Vec3F(Math::Max(high.x, position.x), Math::Max(high.y, position.y),
                             Math::Max(high.z, position.z));
            }
        }

        for (int s = 0; s < kSegments; s++)
        {
            UInt a = first + (UInt)(s*2);
            indexes[index++] = a;
            indexes[index++] = a + 1;
            indexes[index++] = a + 3;
            indexes[index++] = a;
            indexes[index++] = a + 3;
            indexes[index++] = a + 2;
        }
    }

    mMesh->vertexCount = vertex;
    mMesh->polyCount = index/3;
    mBounds = AABB(low, high);
}
DECLARE_TEMPLATE_CLASS(o2::LinkRef<TrajectoryLine>);
// --- META ---

DECLARE_CLASS(TrajectoryLine, TrajectoryLine);
// --- END META ---
