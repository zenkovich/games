#include "o2/stdafx.h"
#include "ArcLines.h"

#include "Render/SceneLighting.h"

#include <cmath>

namespace
{
    const int kForkPoints = 4;
}

void ArcLines::AddArc(const Vec3F& from, const Vec3F& to, float life, float scale)
{
    if (mArcs.Count() >= maxArcs)
        mArcs.RemoveAt(0);

    Arc arc;
    arc.from = from;
    arc.to = to;
    arc.life = Math::Max(life, 0.02f);
    arc.scale = scale;
    Reshape(arc);
    mArcs.Add(arc);
    Rebuild();
}

void ArcLines::SetEye(const Vec3F& eye)
{
    mEye = eye;
}

void ArcLines::Clear()
{
    mArcs.Clear();
    Rebuild();
}

int ArcLines::GetArcsCount() const
{
    return mArcs.Count();
}

SceneDrawableCategory ArcLines::GetSceneDrawableCategory() const
{
    return SceneDrawableCategory::Scene3D;
}

bool ArcLines::Get3DDrawableBounds(AABB& bounds)
{
    if (mArcs.IsEmpty())
        return false;

    bounds = mBounds;
    return true;
}

bool ArcLines::Is3DDrawableTransparent() const
{
    return true;
}

void ArcLines::OnUpdate(float dt)
{
    if (mArcs.IsEmpty())
        return;

    for (int i = mArcs.Count() - 1; i >= 0; i--)
    {
        Arc& arc = mArcs[i];
        arc.age += dt;
        if (arc.age >= arc.life)
        {
            mArcs.RemoveAt(i);
            continue;
        }

        arc.reshape -= dt;
        if (arc.reshape <= 0.0f)
            Reshape(arc);
    }

    Rebuild();
}

void ArcLines::OnDraw()
{
    if (!mArcs.IsEmpty() && mMesh && mMesh->polyCount > 0)
        mMesh->Draw();
}

// A new jagged shape: points strayed off the straight line, most in the middle, and maybe a short fork
void ArcLines::Reshape(Arc& arc)
{
    arc.reshape = 1.0f/Math::Max(flicker, 1.0f);

    Vec3F delta = arc.to - arc.from;
    float length = delta.Length();
    Vec3F direction = length > 0.001f ? delta*(1.0f/length) : Vec3F(0.0f, 0.0f, 1.0f);
    Vec3F side = direction.Cross(mEye - (arc.from + arc.to)*0.5f);
    if (side.SqrLength() < 0.0001f)
        side = direction.Cross(Vec3F(0.0f, 0.0f, 1.0f));

    if (side.SqrLength() < 0.0001f)
        side = Vec3F(1.0f, 0.0f, 0.0f);

    side = side.Normalized();
    Vec3F lift = direction.Cross(side).Normalized();

    int count = Math::Max(bends, 1) + 1;
    float reach = length*stray;
    arc.points.resize((size_t)count);
    for (int i = 0; i < count; i++)
    {
        float t = (float)i/(float)(count - 1);
        float envelope = std::sin(t*Math::PI());
        Vec3F offset = side*Math::Random(-1.0f, 1.0f) + lift*Math::Random(-0.6f, 0.6f);
        arc.points[(size_t)i] = arc.from + delta*t + offset*(reach*envelope);
    }

    arc.fork.clear();
    if (count > 3 && Math::Random(0.0f, 1.0f) < forkChance)
    {
        int at = (int)Math::Random(1.0f, (float)(count - 2));
        Vec3F start = arc.points[(size_t)at];
        Vec3F away = (direction*0.6f + side*Math::Random(-1.0f, 1.0f) + lift*Math::Random(-0.5f, 0.5f)).Normalized();
        float forkLength = length*Math::Random(0.15f, 0.3f);
        for (int i = 0; i < kForkPoints; i++)
        {
            float t = (float)i/(float)(kForkPoints - 1);
            Vec3F jitter = side*Math::Random(-1.0f, 1.0f)*(forkLength*0.2f*t);
            arc.fork.push_back(start + away*(forkLength*t) + jitter);
        }
    }
}

void ArcLines::AddStrip(const std::vector<Vec3F>& points, float halfWidth, const Color4& color, const RectF& tile,
                        UInt& vertex, UInt& index, Vec3F& low, Vec3F& high)
{
    int count = (int)points.size();
    if (count < 2)
        return;

    Vertex* vertices = mMesh->GetVertices<Vertex>();
    VertexIndex* indexes = mMesh->GetIndexes();
    UInt first = vertex;
    UInt shade = color.ABGR();

    for (int i = 0; i < count; i++)
    {
        const Vec3F& point = points[(size_t)i];
        Vec3F tangent = points[(size_t)Math::Min(i + 1, count - 1)] - points[(size_t)Math::Max(i - 1, 0)];
        Vec3F side = tangent.Cross(mEye - point);
        side = side.SqrLength() > 0.0001f ? side.Normalized()*halfWidth : Vec3F(halfWidth, 0.0f, 0.0f);

        // The ends taper to a point
        float taper = (i == 0 || i == count - 1) ? 0.35f : 1.0f;
        float v = Math::Lerp(tile.bottom, tile.top, (float)i/(float)(count - 1));

        for (int edge = 0; edge < 2; edge++)
        {
            Vec3F position = point + side*(edge == 0 ? -taper : taper);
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
            high = Vec3F(Math::Max(high.x, position.x), Math::Max(high.y, position.y), Math::Max(high.z, position.z));
        }
    }

    for (int i = 0; i < count - 1; i++)
    {
        UInt a = first + (UInt)(i*2);
        indexes[index++] = a;
        indexes[index++] = a + 1;
        indexes[index++] = a + 3;
        indexes[index++] = a;
        indexes[index++] = a + 3;
        indexes[index++] = a + 2;
    }
}

void ArcLines::Rebuild()
{
    UInt vertexCount = 0;
    UInt polyCount = 0;
    for (auto& arc : mArcs)
    {
        vertexCount += (UInt)((arc.points.size() + arc.fork.size())*4);
        polyCount += (UInt)((arc.points.size() + arc.fork.size())*4);
    }

    if (!mMesh)
    {
        TextureRef texture;
        if (glow)
            texture = glow->GetTextureSource().texture;

        mMesh = mmake<Mesh>(texture, Math::Max(vertexCount, 256u), Math::Max(polyCount, 256u));
    }

    if (mMesh->GetMaxVertexCount() < vertexCount || mMesh->GetMaxPolyCount() < polyCount)
        mMesh->Resize(vertexCount*2, polyCount*2);

    RectF tile = SceneLighting::GetTextureRect(glow);
    Vec3F low(1e9f, 1e9f, 1e9f);
    Vec3F high(-1e9f, -1e9f, -1e9f);
    UInt vertex = 0;
    UInt index = 0;

    for (auto& arc : mArcs)
    {
        float fade = 1.0f - arc.age/arc.life;
        float alpha = fade*Math::Random(0.7f, 1.0f);
        float core = width*0.5f*arc.scale;

        Color4 glowShade = glowColor;
        glowShade.a = Math::Clamp((int)((float)glowColor.a*alpha), 0, 255);
        Color4 coreShade = coreColor;
        coreShade.a = Math::Clamp((int)((float)coreColor.a*alpha), 0, 255);

        AddStrip(arc.points, core*glowWidth, glowShade, tile, vertex, index, low, high);
        AddStrip(arc.points, core, coreShade, tile, vertex, index, low, high);
        AddStrip(arc.fork, core*glowWidth*0.6f, glowShade, tile, vertex, index, low, high);
        AddStrip(arc.fork, core*0.6f, coreShade, tile, vertex, index, low, high);
    }

    mMesh->vertexCount = vertex;
    mMesh->polyCount = index/3;
    mBounds = AABB(low, high);
}
DECLARE_TEMPLATE_CLASS(o2::LinkRef<ArcLines>);
// --- META ---

DECLARE_CLASS(ArcLines, ArcLines);
// --- END META ---
