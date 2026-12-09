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
    drop.size = Math::Lerp(startSize, endSize*mScale, std::pow(share, 0.8f));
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

void FlameStream::Rebuild()
{
    UInt vertexCount = (UInt)mDrops.Count()*4;
    UInt polyCount = (UInt)mDrops.Count()*2;
    if (!mMesh)
        mMesh = mmake<Mesh>(TextureRef(), Math::Max(vertexCount, 256u), Math::Max(polyCount, 128u));

    if (mMesh->GetMaxVertexCount() < vertexCount || mMesh->GetMaxPolyCount() < polyCount)
        mMesh->Resize(vertexCount*2, polyCount*2);

    if (mDrops.IsEmpty())
    {
        mMesh->vertexCount = 0;
        mMesh->polyCount = 0;
        return;
    }

    Vec3F eye = SceneLighting::GetViewPoint();
    Vec3F low(1e9f, 1e9f, 1e9f), high(-1e9f, -1e9f, -1e9f);
    Vertex* vertices = mMesh->GetVertices<Vertex>();
    VertexIndex* indexes = mMesh->GetIndexes();
    UInt vertex = 0, index = 0;

    for (auto& drop : mDrops)
    {
        // A tongue along its way, turned to the eye: its head ahead, its ragged tail behind; a stuck one stands up
        Vec3F along = drop.stuck >= 0.0f ? Vec3F(0.0f, 0.0f, 1.0f) : drop.velocity;
        float speed = along.Length();
        along = speed > 0.001f ? along/speed : Vec3F(0.0f, 0.0f, 1.0f);
        Vec3F side = along.Cross(eye - drop.position);
        side = side.SqrLength() > 0.0001f ? side.Normalized() : Vec3F(1.0f, 0.0f, 0.0f);

        float width = drop.size*0.5f;
        float length = drop.stuck >= 0.0f ? drop.size*1.6f : drop.size*1.3f + speed*0.045f;
        Vec3F head = drop.position + along*(length*0.35f);
        Vec3F tail = drop.position - along*(length*0.65f);
        float intensity = drop.stuck >= 0.0f ? 0.8f : 1.0f;
        UInt color = Color4(255, 255, 255, Math::Clamp((int)(drop.heat*255.0f), 0, 255)).ABGR();

        const Vec3F corners[4] = { head - side*width, head + side*width, tail + side*width, tail - side*width };
        const float us[4] = { -1.0f, 1.0f, 1.0f, -1.0f };
        const float vs[4] = { 0.0f, 0.0f, 1.0f, 1.0f };
        UInt first = vertex;
        for (int k = 0; k < 4; k++)
        {
            Vertex& out = vertices[vertex++];
            out.x = corners[k].x;
            out.y = corners[k].y;
            out.z = corners[k].z;
            out.color = color;
            out.tu = us[k];
            out.tv = vs[k];
            out.nx = drop.seed;
            out.ny = drop.stuck >= 0.0f ? 1.0f : 0.0f;
            out.nz = intensity;

            low = Vec3F(Math::Min(low.x, corners[k].x), Math::Min(low.y, corners[k].y), Math::Min(low.z, corners[k].z));
            high = Vec3F(Math::Max(high.x, corners[k].x), Math::Max(high.y, corners[k].y), Math::Max(high.z, corners[k].z));
        }

        indexes[index++] = first;
        indexes[index++] = first + 1;
        indexes[index++] = first + 2;
        indexes[index++] = first;
        indexes[index++] = first + 2;
        indexes[index++] = first + 3;
    }

    mMesh->vertexCount = vertex;
    mMesh->polyCount = index/3;
    mBounds = AABB(low, high);
}

DECLARE_TEMPLATE_CLASS(o2::LinkRef<FlameStream>);
// --- META ---

DECLARE_CLASS(FlameStream, FlameStream);
// --- END META ---
