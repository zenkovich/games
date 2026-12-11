#include "o2/stdafx.h"
#include "FlameStream.h"

#include "Castle/Castle.h"
#include "Effects/EffectPool.h"
#include "Physics/PhysicsUtils.h"
#include "Render/SceneLighting.h"
#include "o2/Physics/PhysicsWorld3D.h"

#include <cmath>

void FlameStream::Pour(const Vec3F& nozzle, const Vec3F& velocity, float range, const Ref<Castle>& castle, float scale)
{
    mPouring = true;
    mNozzle = nozzle;
    mVelocity = velocity;
    mRange = Math::Max(range, 100.0f);
    mScale = scale;
    mCastle = castle;
}

void FlameStream::Stop()
{
    mPouring = false;
}

void FlameStream::SetSplash(const AssetRef<ActorAsset>& effect)
{
    mSplashEffect = effect;
}

float FlameStream::GetGravity() const
{
    return Math::Abs(o2Config.physics3D.gravity.z)*PhysicsUtils::Scale()*gravityScale;
}

bool FlameStream::IsBurning() const
{
    return !mDrops.IsEmpty();
}

const Vec3F& FlameStream::GetFront() const
{
    return mFront;
}

SceneDrawableCategory FlameStream::GetSceneDrawableCategory() const
{
    return SceneDrawableCategory::Scene3D;
}

bool FlameStream::Get3DDrawableBounds(AABB& bounds)
{
    if (!mMesh || mMesh->polyCount == 0)
        return false;

    bounds = mBounds;
    return true;
}

bool FlameStream::Is3DDrawableTransparent() const
{
    return true;
}

void FlameStream::OnUpdate(float dt)
{
    mTime += dt;
    if (mPouring && !mPouredNow)
        mBurst++;

    mPouredNow = mPouring;
    if (mPouring)
        Emit(dt);

    // Pour is called every frame the finger is down: a frame without it ends the pouring
    mPouring = false;

    float farthest = -1.0f;
    for (int i = mDrops.Count() - 1; i >= 0; i--)
    {
        Drop& drop = mDrops[i];
        Fly(drop, dt);

        bool gone = drop.stuck >= 0.0f ? drop.stuck > stickTime : drop.travelled > drop.range*1.15f;
        if (gone)
        {
            mDrops.RemoveAt(i);
            continue;
        }

        float reach = (drop.position - mNozzle).SqrLength();
        if (reach > farthest)
        {
            farthest = reach;
            mFront = drop.position;
        }
    }

    // What the drops hit is scorched now and then, at the latest place they hit
    mHeat -= dt;
    if (mHitThisWhile && mHeat <= 0.0f)
    {
        mHeat = heatTime;
        mHitThisWhile = false;
        if (auto castle = mCastle.Lock())
            castle->Explode(mLastHit, heatRadius*mScale, heatDamage*mScale, 0.0f);
    }

    Rebuild();
}

void FlameStream::OnDraw()
{
    if (!mMesh || mMesh->polyCount == 0 || !EnsureMaterial())
        return;

    mParams->SetValue({ mTime, 0.0f, 0.0f, 0.0f });
    mMaterial->InvalidateHash();

    Ref<Material> previous = o2Render.GetOverrideMaterial();
    o2Render.SetOverrideMaterial(mMaterial);
    mMesh->Draw();
    o2Render.SetOverrideMaterial(previous);
}

void FlameStream::Emit(float dt)
{
    mEmit += dt*rate;
    float speed = mVelocity.Length();
    if (speed < 1.0f)
        return;

    Vec3F direction = mVelocity/speed;
    Vec3F side = direction.Cross(Vec3F(0.0f, 0.0f, 1.0f));
    side = side.SqrLength() > 0.0001f ? side.Normalized() : Vec3F(1.0f, 0.0f, 0.0f);
    Vec3F up = side.Cross(direction).Normalized();
    float stray = std::tan(Math::Deg2rad(spread));

    while (mEmit >= 1.0f && mDrops.Count() < maxDrops)
    {
        mEmit -= 1.0f;
        float around = Math::Random(0.0f, Math::PI()*2.0f);
        float away = stray*std::sqrt(Math::Random(0.0f, 1.0f));
        Vec3F way = (direction + (side*std::cos(around) + up*std::sin(around))*away).Normalized();

        Drop drop;
        drop.position = mNozzle + way*Math::Random(0.0f, speed*dt);
        drop.velocity = way*(speed*Math::Random(0.94f, 1.06f));
        drop.range = mRange*Math::Random(0.9f, 1.05f);
        drop.seed = Math::Random(0.0f, 1.0f);
        drop.size = startSize;
        drop.born = mTime - Math::Random(0.0f, dt);
        drop.burst = mBurst;
        mDrops.Add(drop);
    }

    mEmit = Math::Min(mEmit, 1.0f);
}

void FlameStream::Fly(Drop& drop, float dt)
{
    if (drop.stuck >= 0.0f)
    {
        // A flame licking the surface it hit: it swells, rises a little and dies down
        drop.stuck += dt;
        float t = Math::Clamp01(drop.stuck/Math::Max(stickTime, 0.01f));
        drop.size = Math::Lerp(drop.size, endSize*mScale*1.1f, Math::Clamp01(dt*6.0f));
        drop.position.z += 70.0f*dt;
        drop.heat = 0.85f*(1.0f - t);
        return;
    }

    Vec3F from = drop.position;
    drop.velocity.z -= GetGravity()*dt;
    Vec3F step = drop.velocity*dt;
    float length = step.Length();
    drop.travelled += length;

    float share = Math::Clamp01(drop.travelled/Math::Max(drop.range, 1.0f));
    drop.size = Math::Lerp(startSize, endSize*mScale, std::pow(share, 0.65f));
    drop.heat = 0.92f - 0.5f*std::sqrt(share) - Math::Clamp01((share - 1.0f)/0.15f)*0.4f;

    // Only what the fire reaches catches it: the drop's way this frame against the world
    b3QueryFilter filter = b3DefaultQueryFilter();
    filter.maskBits = PhysicsLayers::All & ~(PhysicsLayers::Projectile | PhysicsLayers::Debris);
    b3RayResult hit = length > 0.01f ?
        b3World_CastRayClosest(o2Physics3D.GetWorldId(), PhysicsUtils::ToPhysics(from), PhysicsUtils::VectorToPhysics(step), filter) :
        b3RayResult{};

    if (hit.hit && share < 1.0f)
    {
        Vec3F point = PhysicsUtils::PointToWorld(hit.point);
        Hit(drop, point, Vec3F(hit.normal.x, hit.normal.y, hit.normal.z), hit.shapeId);
        return;
    }

    drop.position = from + step;
}

void FlameStream::Hit(Drop& drop, const Vec3F& point, const Vec3F& normal, b3ShapeId shape)
{
    drop.position = point + normal*8.0f;
    drop.stuck = 0.0f;

    // A little push of the burning fuel on what it hits
    b3BodyId body = b3Shape_GetBody(shape);
    if (b3Body_IsValid(body) && b3Body_GetType(body) == b3_dynamicBody)
    {
        b3Vec3 momentum = PhysicsUtils::VectorToPhysics(drop.velocity*(push*mScale));
        b3Body_ApplyLinearImpulse(body, momentum, PhysicsUtils::ToPhysics(point), true);
    }

    if (auto castle = mCastle.Lock())
        castle->Ignite(point, contactRadius*mScale);

    mHitThisWhile = true;
    mLastHit = point;

    if (mTime - mSplash > splashTime)
    {
        mSplash = mTime;
        EffectPool::Play(mSplashEffect, point);
    }
}

bool FlameStream::EnsureMaterial()
{
    if (mMaterial)
        return true;

    if (mMaterialFailed)
        return false;

    mMaterialFailed = true;
    AssetRef<BinaryAsset> vertex = vertexShader ? vertexShader : AssetRef<BinaryAsset>("Shaders/Tornado.vsh");
    AssetRef<BinaryAsset> fragment = fragmentShader ? fragmentShader : AssetRef<BinaryAsset>("Shaders/Flame.fsh");
    auto vertexProgram = SceneLighting::CompileShader(vertex, Shader::Type::Vertex);
    auto fragmentProgram = vertexProgram ? SceneLighting::CompileShader(fragment, Shader::Type::Fragment) : nullptr;
    if (!vertexProgram || !fragmentProgram)
    {
        o2Debug.LogError("FlameStream: the flame's shaders are not compiled, it is not drawn");
        return false;
    }

    auto material = mmake<Material>();
    material->SetVertexShader(vertexProgram);
    material->SetFragmentShader(fragmentProgram);
    material->SetBlendMode(BlendMode::Add);

    Vector<float> values;
    values.Resize(4);
    for (int i = 0; i < values.Count(); i++)
        values[i] = 0.0f;

    mParams = mmake<ShaderParamFloatVector>("u_flame", values);
    material->AddParam(mParams);
    if (!material->Build())
    {
        o2Debug.LogError("FlameStream: the flame's material is not linked, it is not drawn");
        return false;
    }

    mMaterial = material;
    mMaterialFailed = false;
    return true;
}

namespace
{
    struct FlameShell
    {
        float radius;   // Share of the jet's radius
        int   segments;
        float id;       // 0 core, 0.5 body, 1 skin
        float wobble;   // How much its tongues stick out of its round
    };

    const FlameShell flameShells[] = { { 0.34f, 10, 0.0f, 0.12f }, { 0.8f, 14, 0.5f, 0.3f }, { 1.3f, 14, 1.0f, 0.5f } };
    const int        flameShellCount = 3;
    const int        tongueRings = 4;
    const int        tongueSegments = 8;
    const int        maxJetRings = 44;
}

void FlameStream::Rebuild()
{
    // The jets: the flying drops of a pouring from the nozzle to its front, newest first; a gap or a drop gone astray
    // breaks one. The nozzle starts the jet that is poured now
    Vector<Vector<Vec3F>> jets, jetLooks;
    Vector<Vec3F> points, looks;
    int burst = -1;
    int tongues = 0;
    bool nozzle = mPouredNow;
    auto flush = [&]()
    {
        if (points.Count() >= 2)
        {
            jets.Add(points);
            jetLooks.Add(looks);
        }

        points.Clear();
        looks.Clear();
    };

    float gap = 320.0f*Math::Max(mScale, 1.0f);
    for (int i = mDrops.Count() - 1; i >= 0; i--)
    {
        const Drop& drop = mDrops[i];
        if (drop.stuck >= 0.0f)
        {
            tongues++;
            continue;
        }

        if (!points.IsEmpty() && (drop.burst != burst || (drop.position - points.Last()).Length() > gap))
            flush();

        // Only the first part of the pouring starts at the nozzle: a part past a break would stretch back to it
        if (points.IsEmpty() && nozzle && drop.burst == mBurst)
        {
            nozzle = false;
            points.Add(mNozzle);
            looks.Add(Vec3F(startSize*0.22f, 1.0f, drop.born*10.0f + 0.4f));
        }

        burst = drop.burst;
        points.Add(drop.position);
        looks.Add(Vec3F(drop.size*0.5f, drop.heat, drop.born*10.0f));
    }
    flush();

    UInt ringVertices = 0;
    UInt ringPolys = 0;
    for (int k = 0; k < flameShellCount; k++)
    {
        ringVertices += (UInt)flameShells[k].segments;
        ringPolys += (UInt)flameShells[k].segments*2;
    }

    UInt vertexCount = (UInt)tongues*tongueRings*tongueSegments;
    UInt polyCount = (UInt)tongues*(tongueRings - 1)*tongueSegments*2;
    for (auto& jet : jets)
    {
        UInt rings = (UInt)Math::Min(jet.Count(), maxJetRings + 1);
        vertexCount += rings*ringVertices;
        polyCount += rings*ringPolys;
    }

    if (!mMesh)
        mMesh = mmake<Mesh>(TextureRef(), Math::Max(vertexCount, 2048u), Math::Max(polyCount, 4096u));

    if (mMesh->GetMaxVertexCount() < vertexCount || mMesh->GetMaxPolyCount() < polyCount)
        mMesh->Resize(vertexCount*3/2, polyCount*3/2);

    mMesh->vertexCount = 0;
    mMesh->polyCount = 0;
    if (jets.IsEmpty() && tongues == 0)
        return;

    Vec3F eye = SceneLighting::GetViewPoint();
    Vec3F low(1e9f, 1e9f, 1e9f), high(-1e9f, -1e9f, -1e9f);
    UInt vertex = 0, index = 0;

    for (int i = 0; i < jets.Count(); i++)
        AddJet(jets[i], jetLooks[i], eye, vertex, index, low, high);

    for (auto& drop : mDrops)
    {
        if (drop.stuck >= 0.0f)
            AddTongue(drop, eye, vertex, index, low, high);
    }

    mMesh->vertexCount = vertex;
    mMesh->polyCount = index/3;
    mBounds = AABB(low, high);
}

// A jet along the way of its drops: their places smoothed, a ring of every shell around each, the rings turned along
// the way without twisting
void FlameStream::AddJet(const Vector<Vec3F>& points, const Vector<Vec3F>& looks, const Vec3F& eye, UInt& vertex,
                         UInt& index, Vec3F& low, Vec3F& high)
{
    int count = points.Count();
    Vector<Vec3F> spine, look;
    int stride = Math::Max(1, (count + maxJetRings - 1)/maxJetRings);
    for (int i = 0; i < count; i += stride)
    {
        // The drops stray from the line by the spread: their mean over the neighbours is the way of the jet
        int reach = Math::Min(4, Math::Min(i, count - 1 - i));
        Vec3F sum, sumLook;
        for (int j = i - reach; j <= i + reach; j++)
        {
            sum += points[j];
            sumLook += looks[j];
        }

        float share = 1.0f/(float)(reach*2 + 1);
        spine.Add(sum*share);
        look.Add(Vec3F(sumLook.x*share, sumLook.y*share, looks[i].z));

        if (i + stride > count - 1 && i != count - 1)
            i = count - 1 - stride;
    }

    int rings = spine.Count();
    if (rings < 2)
        return;

    float length = 0.0f;
    Vector<float> along;
    along.Add(0.0f);
    for (int i = 1; i < rings; i++)
    {
        length += (spine[i] - spine[i - 1]).Length();
        along.Add(length);
    }

    Vec3F tangent = (spine[1] - spine[0]).Normalized();
    Vec3F normal = tangent.Cross(Vec3F(0.0f, 0.0f, 1.0f));
    normal = normal.SqrLength() > 0.0001f ? normal.Normalized() : Vec3F(1.0f, 0.0f, 0.0f);

    Vector<Vec3F> tangents, normals;
    for (int i = 0; i < rings; i++)
    {
        Vec3F ahead = spine[Math::Min(i + 1, rings - 1)] - spine[Math::Max(i - 1, 0)];
        tangent = ahead.SqrLength() > 0.0001f ? ahead.Normalized() : tangent;
        normal = normal - tangent*normal.Dot(tangent);
        if (normal.SqrLength() < 0.0001f)
            normal = tangent.Cross(Math::Abs(tangent.z) < 0.9f ? Vec3F(0.0f, 0.0f, 1.0f) : Vec3F(1.0f, 0.0f, 0.0f));

        normal = normal.Normalized();
        tangents.Add(tangent);
        normals.Add(normal);
    }

    // The rings of a shell go one after another and are joined among themselves
    for (int k = 0; k < flameShellCount; k++)
    {
        const FlameShell& shell = flameShells[k];
        UInt first = vertex;
        for (int i = 0; i < rings; i++)
        {
            // The jet rolls as it widens: its rings stray from the way, the outer ones the more
            float share = length > 0.0f ? along[i]/length : 0.0f;
            float mark = look[i].z;
            Vec3F binormal = tangents[i].Cross(normals[i]);
            float roll = look[i].x*share*(0.18f + shell.id*0.22f);
            Vec3F center = spine[i] + normals[i]*(std::sin(mark*0.9f + mTime*5.0f + shell.id*2.0f)*roll) +
                binormal*(std::cos(mark*0.7f - mTime*4.0f + shell.id*1.3f)*roll);

            AddRing(center, normals[i], binormal, tangents[i], look[i].x*shell.radius,
                    shell.segments, shell.id, look[i].y, share, look[i].z, shell.wobble, eye, vertex, low, high);
        }

        JoinRings(first, rings, shell.segments, index);
    }
}

// A cone of flame licking the surface a drop has hit: it leaps up, sways and dies down
void FlameStream::AddTongue(const Drop& drop, const Vec3F& eye, UInt& vertex, UInt& index, Vec3F& low, Vec3F& high)
{
    const float heights[tongueRings] = { 0.0f, 0.45f, 1.0f, 1.65f };
    const float radii[tongueRings] = { 0.42f, 0.5f, 0.3f, 0.05f };

    float life = Math::Clamp01(drop.stuck/Math::Max(stickTime, 0.01f));
    float size = drop.size*0.6f;
    float rise = size*(0.6f + 0.7f*Math::Clamp01(life*4.0f));
    float seed = drop.seed*31.0f;

    UInt first = vertex;
    for (int i = 0; i < tongueRings; i++)
    {
        float sway = heights[i]*size*0.18f;
        Vec3F center = drop.position + Vec3F(std::sin(mTime*8.0f + seed)*sway, std::cos(mTime*7.0f + seed*1.3f)*sway,
                                             heights[i]*rise);
        AddRing(center, Vec3F(1.0f, 0.0f, 0.0f), Vec3F(0.0f, 1.0f, 0.0f), Vec3F(0.0f, 0.0f, 1.0f), radii[i]*size,
                tongueSegments, 0.5f, drop.heat, 0.1f + heights[i]/1.65f*0.85f, seed - heights[i]*1.6f, 0.2f, eye,
                vertex, low, high);
    }

    JoinRings(first, tongueRings, tongueSegments, index);
}

void FlameStream::AddRing(const Vec3F& center, const Vec3F& normal, const Vec3F& binormal, const Vec3F& tangent,
                          float radius, int segments, float shell, float heat, float along, float mark, float phase,
                          const Vec3F& eye, UInt& vertex, Vec3F& low, Vec3F& high)
{
    Vertex* vertices = mMesh->GetVertices<Vertex>();

    // The eye across the jet: a side of the ring turned to it is seen through the whole fire, its silhouette is thin
    Vec3F look = eye - center;
    look = look - tangent*look.Dot(tangent);
    float lookLength = look.Length();
    bool endOn = lookLength < 0.001f;
    if (!endOn)
        look /= lookLength;

    UInt heatByte = (UInt)Math::Clamp((int)(heat*255.0f), 0, 255);
    UInt shellByte = (UInt)Math::Clamp((int)(shell*255.0f), 0, 255);
    for (int k = 0; k < segments; k++)
    {
        float angle = Math::PI()*2.0f*(float)k/(float)segments;
        float c = std::cos(angle), s = std::sin(angle);
        Vec3F out = normal*c + binormal*s;

        float tongue = 1.0f + phase*(std::sin(angle*2.0f + mTime*7.0f + mark*1.1f)*0.4f +
                                     std::sin(angle*3.0f - mTime*9.0f + mark*1.7f)*0.35f +
                                     std::sin(angle*5.0f + mTime*13.0f + mark*2.3f)*0.25f);
        Vec3F position = center + out*(radius*tongue);
        float facing = endOn ? 1.0f : Math::Abs(out.Dot(look));

        Vertex& v = vertices[vertex++];
        v.x = position.x;
        v.y = position.y;
        v.z = position.z;
        v.color = shellByte | ((UInt)(facing*255.0f) << 8) | (heatByte << 24);
        v.tu = (float)k/(float)segments;
        v.tv = along;
        v.nx = c*1.1f + shell*5.3f;
        v.ny = s*1.1f + shell*2.9f;
        v.nz = mark;

        low = Vec3F(Math::Min(low.x, position.x), Math::Min(low.y, position.y), Math::Min(low.z, position.z));
        high = Vec3F(Math::Max(high.x, position.x), Math::Max(high.y, position.y), Math::Max(high.z, position.z));
    }
}

void FlameStream::JoinRings(UInt first, int rings, int segments, UInt& index)
{
    VertexIndex* indexes = mMesh->GetIndexes();
    for (int i = 0; i + 1 < rings; i++)
    {
        UInt row = first + (UInt)(i*segments);
        UInt next = row + (UInt)segments;
        for (int k = 0; k < segments; k++)
        {
            UInt k1 = (UInt)((k + 1)%segments);
            indexes[index++] = row + (UInt)k;
            indexes[index++] = row + k1;
            indexes[index++] = next + k1;
            indexes[index++] = row + (UInt)k;
            indexes[index++] = next + k1;
            indexes[index++] = next + (UInt)k;
        }
    }
}

DECLARE_TEMPLATE_CLASS(o2::LinkRef<FlameStream>);
// --- META ---

DECLARE_CLASS(FlameStream, FlameStream);
// --- END META ---
