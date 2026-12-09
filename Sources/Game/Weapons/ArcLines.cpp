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
    if (natural)
        ShapeNatural(arc);
    else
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
        if (arc.reshape <= 0.0f && !natural)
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

namespace
{
    // A line made jagged by halving: every span bends aside at its middle, by less as the spans get shorter
    std::vector<Vec3F> Jag(const Vec3F& from, const Vec3F& to, int levels, float roughness, const Vec3F& side,
                           const Vec3F& lift)
    {
        std::vector<Vec3F> points = { from, to };
        for (int level = 0; level < levels; level++)
        {
            std::vector<Vec3F> next;
            next.reserve(points.size()*2);
            for (size_t i = 0; i + 1 < points.size(); i++)
            {
                const Vec3F& a = points[i];
                const Vec3F& b = points[i + 1];
                float length = (b - a).Length();
                Vec3F middle = (a + b)*0.5f + side*(Math::Random(-1.0f, 1.0f)*length*roughness) +
                    lift*(Math::Random(-1.0f, 1.0f)*length*roughness*0.6f);
                next.push_back(a);
                next.push_back(middle);
            }

            next.push_back(points.back());
            points = std::move(next);
        }

        return points;
    }
}

// A storm's bolt: the main channel jagged at every scale, branches off it towards its end, some forked again
void ArcLines::ShapeNatural(Arc& arc)
{
    arc.reshape = 1000.0f;
    Vec3F delta = arc.to - arc.from;
    float length = delta.Length();
    Vec3F direction = length > 0.001f ? delta*(1.0f/length) : Vec3F(0.0f, 0.0f, -1.0f);
    Vec3F side = direction.Cross(mEye - (arc.from + arc.to)*0.5f);
    if (side.SqrLength() < 0.0001f)
        side = direction.Cross(Vec3F(1.0f, 0.0f, 0.0f));

    side = side.Normalized();
    Vec3F lift = direction.Cross(side).Normalized();

    arc.points = Jag(arc.from, arc.to, 6, 0.26f, side, lift);
    arc.fork.clear();
    arc.limbs.clear();

    int count = Math::Max(branches, 0) + (Math::Random(0.0f, 1.0f) < 0.5f ? 1 : 0);
    int last = (int)arc.points.size() - 1;
    for (int k = 0; k < count; k++)
    {
        int at = (int)Math::Random((float)last*0.12f, (float)last*0.72f);
        Vec3F start = arc.points[(size_t)at];
        float left = length*(1.0f - (float)at/(float)last);
        Vec3F away = (direction*Math::Random(0.6f, 1.0f) + side*Math::Random(-0.9f, 0.9f) + lift*Math::Random(-0.4f, 0.4f))
            .Normalized();
        Vec3F end = start + away*(left*Math::Random(0.22f, 0.5f));
        std::vector<Vec3F> limb = Jag(start, end, 4, 0.3f, side, lift);
        arc.limbs.push_back(limb);

        if (Math::Random(0.0f, 1.0f) < 0.5f && limb.size() > 4)
        {
            Vec3F twigStart = limb[limb.size()/2];
            Vec3F twigAway = (away + side*Math::Random(-0.8f, 0.8f)).Normalized();
            arc.limbs.push_back(Jag(twigStart, twigStart + twigAway*((end - start).Length()*0.45f), 3, 0.3f, side, lift));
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
        size_t points = arc.points.size() + arc.fork.size();
        for (auto& limb : arc.limbs)
            points += limb.size();

        vertexCount += (UInt)(points*4);
        polyCount += (UInt)(points*4);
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
        if (natural)
        {
            // Struck, nearly out, struck again down the same channel, then gone
            float t = arc.age/arc.life;
            float strike = t < 0.15f ? 1.0f : (t < 0.25f ? 0.15f : (t < 0.42f ? 0.95f : std::pow(1.0f - (t - 0.42f)/0.58f, 1.6f)*0.9f));
            alpha = strike*Math::Random(0.88f, 1.0f);
        }

        float core = width*0.5f*arc.scale;

        Color4 glowShade = glowColor;
        glowShade.a = Math::Clamp((int)((float)glowColor.a*alpha), 0, 255);
        Color4 coreShade = coreColor;
        coreShade.a = Math::Clamp((int)((float)coreColor.a*alpha), 0, 255);

        AddStrip(arc.points, core*glowWidth, glowShade, tile, vertex, index, low, high);
        AddStrip(arc.points, core, coreShade, tile, vertex, index, low, high);
        AddStrip(arc.fork, core*glowWidth*0.6f, glowShade, tile, vertex, index, low, high);
        AddStrip(arc.fork, core*0.6f, coreShade, tile, vertex, index, low, high);
        for (size_t k = 0; k < arc.limbs.size(); k++)
        {
            float thin = k < (size_t)branches ? 0.5f : 0.32f;
            AddStrip(arc.limbs[k], core*glowWidth*thin, glowShade, tile, vertex, index, low, high);
            AddStrip(arc.limbs[k], core*thin, coreShade, tile, vertex, index, low, high);
        }
    }

    mMesh->vertexCount = vertex;
    mMesh->polyCount = index/3;
    mBounds = AABB(low, high);
}
DECLARE_TEMPLATE_CLASS(o2::LinkRef<ArcLines>);
// --- META ---

DECLARE_CLASS(ArcLines, ArcLines);
// --- END META ---
