#include "o2/stdafx.h"
#include "TornadoFunnel.h"

#include "Render/SceneLighting.h"

#include <cmath>

void TornadoFunnel::SetStrength(float strength)
{
    mStrength = Math::Clamp01(strength);
}

void TornadoFunnel::Flash(float power)
{
    mFlash = Math::Max(mFlash, power);
}

Vec3F TornadoFunnel::GetAxisPoint(float share) const
{
    return mBase + AxisOffset(share) + Vec3F(0.0f, 0.0f, height*share);
}

float TornadoFunnel::GetRadius(float share) const
{
    float grow = 0.55f + 0.45f*mShown;
    return (baseRadius + (topRadius - baseRadius)*std::pow(Math::Clamp01(share), 1.7f))*grow;
}

SceneDrawableCategory TornadoFunnel::GetSceneDrawableCategory() const
{
    return SceneDrawableCategory::Scene3D;
}

bool TornadoFunnel::Get3DDrawableBounds(AABB& bounds)
{
    if (!mMesh || mMesh->polyCount == 0)
        return false;

    bounds = mBounds;
    return true;
}

bool TornadoFunnel::Is3DDrawableTransparent() const
{
    return true;
}

void TornadoFunnel::OnUpdate(float dt)
{
    if (mShells.IsEmpty())
        MakeShells();

    mTime += dt;
    mFlash = Math::Max(mFlash - dt*5.0f, 0.0f);
    mShown += (mStrength - mShown)*Math::Clamp01(dt*2.5f);

    Vec3F base = GetActor()->transform->GetWorldPosition();
    if (mPlaced && dt > 0.0f)
    {
        Vec3F velocity = (base - mLastBase)/dt;
        mDrift += (velocity - mDrift)*Math::Clamp01(dt*2.0f);
    }

    mLastBase = base;
    mBase = base;
    mPlaced = true;

    for (int i = 0; i < mShells.Count(); i++)
        mAngles[i] += spin*mShells[i].spin*dt;

    Rebuild();
}

void TornadoFunnel::OnDraw()
{
    if (!mMesh || mMesh->polyCount == 0 || !EnsureMaterial())
        return;

    mParams->SetValue({ density, softness, mFlash, 0.0f });
    mMaterial->InvalidateHash();

    Ref<Material> previous = o2Render.GetOverrideMaterial();
    o2Render.SetOverrideMaterial(mMaterial);
    mMesh->Draw();
    o2Render.SetOverrideMaterial(previous);
}

bool TornadoFunnel::EnsureMaterial()
{
    if (mMaterial)
        return true;

    if (mMaterialFailed)
        return false;

    mMaterialFailed = true;
    auto vertex = SceneLighting::CompileShader(vertexShader, Shader::Type::Vertex);
    auto fragment = vertex ? SceneLighting::CompileShader(fragmentShader, Shader::Type::Fragment) : nullptr;
    if (!vertex || !fragment)
    {
        o2Debug.LogError("TornadoFunnel: the funnel's shaders are not compiled, it is not drawn");
        return false;
    }

    auto material = mmake<Material>();
    material->SetVertexShader(vertex);
    material->SetFragmentShader(fragment);
    material->SetBlendMode(BlendMode::Normal);

    Vector<float> values;
    values.Resize(4);
    for (int i = 0; i < values.Count(); i++)
        values[i] = 0.0f;

    mParams = mmake<ShaderParamFloatVector>("u_tornado", values);
    material->AddParam(mParams);
    if (!material->Build())
    {
        o2Debug.LogError("TornadoFunnel: the funnel's material is not linked, it is not drawn");
        return false;
    }

    mMaterial = material;
    mMaterialFailed = false;
    return true;
}

void TornadoFunnel::MakeShells()
{
    auto shell = [&](float bottom, float top, float bottomRadius, float topRadius, float flare, const Color4& tint,
                     float light, float opacity, float keep, float spinScale, float twist, float around, float along,
                     float riseScale, float fadeBottom, float fadeTop, int rings)
    {
        Shell out;
        out.bottom = bottom;
        out.top = top;
        out.bottomRadius = bottomRadius;
        out.topRadius = topRadius;
        out.flare = flare;
        out.tint = tint;
        out.light = light;
        out.opacity = opacity;
        out.keep = keep;
        out.spin = spinScale;
        out.twist = twist;
        out.around = around;
        out.along = along;
        out.rise = riseScale;
        out.fadeBottom = fadeBottom;
        out.fadeTop = fadeTop;
        out.rings = rings;
        mShells.Add(out);
    };

    // In the order of the list: the wall cloud, the core, the body, the wisps, the skirt, the speed lines, the crown
    shell(0.88f, 1.12f, 1.4f, 3.6f, 0.5f, Color4(58, 60, 74), 0.35f, 0.95f, 0.72f, 0.25f, 0.5f, 1.1f, 3.0f, 0.3f,
          0.15f, 0.5f, 8);                                                                         // wall cloud
    shell(0.0f, 0.96f, 0.5f, 0.55f, 1.0f, Color4(96, 82, 66), 0.45f, 1.0f, 0.92f, 1.9f, 2.6f, 0.45f, 16.0f, 1.6f,
          0.03f, 0.25f, 24);                                                                       // core
    shell(0.0f, 1.0f, 1.0f, 1.0f, 1.0f, Color4(150, 126, 94), 0.55f, 1.0f, 0.74f, 1.25f, 2.0f, 0.5f, 13.0f, 1.0f,
          0.03f, 0.35f, 24);                                                                       // body
    shell(0.03f, 1.0f, 1.3f, 1.2f, 1.0f, Color4(178, 156, 122), 0.7f, 0.9f, 0.56f, 0.8f, -1.4f, 0.6f, 11.0f, 0.75f,
          0.1f, 0.3f, 20);                                                                         // wisps
    shell(0.0f, 0.18f, 2.0f, 4.2f, 0.6f, Color4(132, 108, 80), 0.5f, 0.95f, 0.72f, 1.5f, 0.9f, 1.1f, 3.5f, 1.2f,
          0.05f, 0.7f, 6);                                                                         // dust skirt
    shell(0.02f, 0.92f, 1.14f, 1.08f, 1.0f, Color4(222, 206, 176), 0.85f, 0.95f, 0.34f, 2.2f, 1.2f, 0.35f, 36.0f, 0.5f,
          0.12f, 0.3f, 24);                                                                        // speed lines
    shell(0.68f, 1.02f, 1.0f, 2.7f, 1.6f, Color4(168, 146, 114), 0.7f, 0.9f, 0.55f, 0.9f, 1.4f, 0.5f, 8.0f, 0.8f,
          0.2f, 0.35f, 14);                                                                        // crown

    mAngles.Clear();
    for (int i = 0; i < mShells.Count(); i++)
        mAngles.Add(Math::Random(0.0f, Math::PI()*2.0f));
}

Vec3F TornadoFunnel::AxisOffset(float share) const
{
    // The top sways on its own and lags behind the way, in an S; the foot stays on its point
    float bend = std::pow(Math::Clamp01(share), 1.3f);
    Vec3F swaying(std::sin(mTime*0.8f + share*2.3f) + 0.45f*std::sin(mTime*1.9f + share*5.1f),
                  std::cos(mTime*0.65f + share*1.9f) + 0.45f*std::cos(mTime*1.6f + share*4.3f), 0.0f);
    Vec3F lag = -mDrift*lean;
    lag.z = 0.0f;
    float lagLength = lag.Length();
    if (lagLength > height*0.35f)
        lag *= height*0.35f/lagLength;

    return (swaying*(sway*0.7f) + lag)*bend;
}

void TornadoFunnel::Rebuild()
{
    int columns = Math::Max(segments, 8);
    UInt vertexCount = 0;
    UInt polyCount = 0;
    for (auto& shell : mShells)
    {
        vertexCount += (UInt)((columns + 1)*(shell.rings + 1));
        polyCount += (UInt)(columns*shell.rings*2);
    }

    if (!mMesh)
        mMesh = mmake<Mesh>(TextureRef(), vertexCount, polyCount);

    if (mMesh->GetMaxVertexCount() < vertexCount || mMesh->GetMaxPolyCount() < polyCount)
        mMesh->Resize(vertexCount, polyCount);

    if (mShown < 0.01f)
    {
        mMesh->vertexCount = 0;
        mMesh->polyCount = 0;
        return;
    }

    Vec3F eye = SceneLighting::GetViewPoint();
    Vec3F low(1e9f, 1e9f, 1e9f);
    Vec3F high(-1e9f, -1e9f, -1e9f);

    Vertex* vertices = mMesh->GetVertices<Vertex>();
    VertexIndex* indexes = mMesh->GetIndexes();
    UInt vertex = 0;
    UInt index = 0;
    float twoPi = Math::PI()*2.0f;

    if (mFacing.Count() < (int)vertexCount)
        mFacing.Resize((int)vertexCount);

    Vector<UInt> firsts;
    for (int s = 0; s < mShells.Count(); s++)
    {
        const Shell& shell = mShells[s];
        UInt first = vertex;
        firsts.Add(first);

        for (int r = 0; r <= shell.rings; r++)
        {
            float along = (float)r/(float)shell.rings;
            float share = Math::Lerp(shell.bottom, shell.top, along);
            Vec3F axis = mBase + AxisOffset(share) + Vec3F(0.0f, 0.0f, height*share);
            float radius = GetRadius(Math::Min(share, 1.0f))*
                Math::Lerp(shell.bottomRadius, shell.topRadius, std::pow(along, shell.flare));

            // Eaten away at the ends; the whole shell thins out while it grows or dies down
            float fade = Math::Clamp01(along/Math::Max(shell.fadeBottom, 0.001f))*
                Math::Clamp01((1.0f - along)/Math::Max(shell.fadeTop, 0.001f));
            fade = fade*fade*(3.0f - 2.0f*fade);
            float keep = shell.keep*fade*(0.6f + 0.4f*mShown);

            Vec3F toEye = eye - axis;
            toEye.z = 0.0f;
            float eyeDistance = toEye.Length();
            Vec3F eyeDirection = eyeDistance > 1.0f ? toEye/eyeDistance : Vec3F(0.0f, -1.0f, 0.0f);

            float flow = along*shell.along - mTime*rise*shell.rise;
            float turn = mAngles[s] + shell.twist*along;

            for (int c = 0; c <= columns; c++)
            {
                float column = (float)c/(float)columns;
                float angle = column*twoPi;
                Vec3F normal(std::cos(angle), std::sin(angle), 0.0f);

                float bulge = 1.0f + wobble*(0.6f*std::sin(angle*3.0f + share*7.0f - mTime*4.0f) +
                                             0.4f*std::sin(angle*5.0f - share*11.0f + mTime*3.0f));
                Vec3F position = axis + normal*(radius*bulge);

                // Seen edge on a shell is a little denser; its side turned from the eye is darker
                float facing = normal.Dot(eyeDirection);
                mFacing[vertex] = facing;
                float edge = keep*(0.82f + 0.18f*(1.0f - facing*facing));
                float side = 0.86f + 0.14f*facing;

                Vertex& out = vertices[vertex++];
                out.x = position.x;
                out.y = position.y;
                out.z = position.z;
                out.color = Color4((int)Math::Clamp((float)shell.tint.r*side, 0.0f, 255.0f),
                                   (int)Math::Clamp((float)shell.tint.g*side, 0.0f, 255.0f),
                                   (int)Math::Clamp((float)shell.tint.b*side, 0.0f, 255.0f),
                                   (int)Math::Clamp(edge*255.0f, 0.0f, 255.0f)).ABGR();
                out.tu = shell.light;
                out.tv = shell.opacity*Math::Clamp01(mShown*1.5f);

                // The point of the noise: around the circle of the shell, turned with it, running up
                float noiseAngle = angle + turn;
                out.nx = std::cos(noiseAngle)*shell.around;
                out.ny = std::sin(noiseAngle)*shell.around;
                out.nz = flow;

                low = Vec3F(Math::Min(low.x, position.x), Math::Min(low.y, position.y), Math::Min(low.z, position.z));
                high = Vec3F(Math::Max(high.x, position.x), Math::Max(high.y, position.y),
                             Math::Max(high.z, position.z));
            }
        }

    }

    // Blended without depth: the far halves of the shells from the outer in, then the near ones from the inner out
    const int backOrder[] = { 0, 6, 4, 3, 5, 2, 1 };
    const int frontOrder[] = { 1, 2, 5, 3, 4, 6, 0 };
    UInt stride = (UInt)(columns + 1);
    for (int pass = 0; pass < 2; pass++)
    {
        for (int k = 0; k < 7; k++)
        {
            int s = pass == 0 ? backOrder[k] : frontOrder[k];
            if (s >= mShells.Count())
                continue;

            for (int r = 0; r < mShells[s].rings; r++)
            {
                for (int c = 0; c < columns; c++)
                {
                    UInt a = firsts[s] + (UInt)r*stride + (UInt)c;
                    bool near = mFacing[a] + mFacing[a + 1] > 0.0f;
                    if (near != (pass == 1))
                        continue;

                    indexes[index++] = a;
                    indexes[index++] = a + 1;
                    indexes[index++] = a + stride + 1;
                    indexes[index++] = a;
                    indexes[index++] = a + stride + 1;
                    indexes[index++] = a + stride;
                }
            }
        }
    }

    mMesh->vertexCount = vertex;
    mMesh->polyCount = index/3;
    mBounds = AABB(low, high);
}

DECLARE_TEMPLATE_CLASS(o2::LinkRef<TornadoFunnel>);
// --- META ---

DECLARE_CLASS(TornadoFunnel, TornadoFunnel);
// --- END META ---
