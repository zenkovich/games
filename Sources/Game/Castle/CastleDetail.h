#pragma once

#include "Castle/Castle.h"
#include "Physics/PhysicsUtils.h"

#include <cmath>

namespace CastleDetail
{
    typedef CastlePieceDef::Kind Kind;
    typedef CastlePieceDef::Shape Shape;
    typedef CastleJointDef::Kind JointKind;
    typedef CastleMaterialInfo::Fracture Fracture;
    namespace M = CastleMaterials;

    const int kTileColumns = 29;     // Tiles of the texture strip, one row of them
    const int kTileRows = 1;
    const int kTiles = kTileColumns*kTileRows;

    const int kBoxVertices = 48;
    const int kBoxTriangles = 60;
    const int kMaxTeeth = 12;
    const int kFragmentVertices = kBoxVertices + kMaxTeeth*12; // A fragment mesh slot: a box and splinters
    const int kFragmentTriangles = kBoxTriangles + kMaxTeeth*4;
    const int kCardVertices = 4*8;   // A slot of the splinter mesh: up to four cards, both faces
    const int kCardTriangles = 4*4;

    const float kRoadApproach = 8000.0f; // The road starts this far before the first stage

    inline float Smooth(float t)
    {
        t = Math::Clamp01(t);
        return t*t*(3.0f - 2.0f*t);
    }

    inline float Hash(int x, int y, int seed)
    {
        UInt h = (UInt)x*374761393u + (UInt)y*668265263u + (UInt)seed*2246822519u;
        h = (h ^ (h >> 13))*1274126177u;
        return (float)((h ^ (h >> 16)) & 0xFFFF)/65535.0f;
    }

    inline float ValueNoise(float x, float y, int seed)
    {
        int ix = (int)std::floor(x);
        int iy = (int)std::floor(y);
        float fx = Smooth(x - (float)ix);
        float fy = Smooth(y - (float)iy);
        float a = Math::Lerp(Hash(ix, iy, seed), Hash(ix + 1, iy, seed), fx);
        float b = Math::Lerp(Hash(ix, iy + 1, seed), Hash(ix + 1, iy + 1, seed), fx);
        return Math::Lerp(a, b, fy);
    }

    inline Color4 MixColors(const Color4& a, const Color4& b, float coef)
    {
        return Color4((int)Math::Lerp((float)a.r, (float)b.r, coef), (int)Math::Lerp((float)a.g, (float)b.g, coef),
                      (int)Math::Lerp((float)a.b, (float)b.b, coef), 255);
    }

    inline float RandomSigned()
    {
        return Math::Random(-1.0f, 1.0f);
    }

    inline String Milliseconds(float seconds)
    {
        return String::Format("%.2f", (double)(seconds*1000.0f));
    }

    // Rotation of a body as the rows of a matrix
    struct Rotation
    {
        float m[9];

        Rotation(): m{ 1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f } {}

        Rotation(const b3Quat& q)
        {
            float x = q.v.x, y = q.v.y, z = q.v.z, w = q.s;
            m[0] = 1.0f - 2.0f*(y*y + z*z); m[1] = 2.0f*(x*y - z*w);        m[2] = 2.0f*(x*z + y*w);
            m[3] = 2.0f*(x*y + z*w);        m[4] = 1.0f - 2.0f*(x*x + z*z); m[5] = 2.0f*(y*z - x*w);
            m[6] = 2.0f*(x*z - y*w);        m[7] = 2.0f*(y*z + x*w);        m[8] = 1.0f - 2.0f*(x*x + y*y);
        }

        Vec3F operator*(const Vec3F& v) const
        {
            return Vec3F(m[0]*v.x + m[1]*v.y + m[2]*v.z,
                         m[3]*v.x + m[4]*v.y + m[5]*v.z,
                         m[6]*v.x + m[7]*v.y + m[8]*v.z);
        }

        Vec3F Inverse(const Vec3F& v) const
        {
            return Vec3F(m[0]*v.x + m[3]*v.y + m[6]*v.z,
                         m[1]*v.x + m[4]*v.y + m[7]*v.z,
                         m[2]*v.x + m[5]*v.y + m[8]*v.z);
        }
    };

    inline float At(const Vec3F& v, int axis)
    {
        return axis == 0 ? v.x : (axis == 1 ? v.y : v.z);
    }

    // A part of a tile: u from u0 to u1 of its width, all of its height
    inline RectF SubTile(const RectF& tile, float u0, float u1)
    {
        RectF result = tile;
        result.left = Math::Lerp(tile.left, tile.right, u0);
        result.right = Math::Lerp(tile.left, tile.right, u1);
        return result;
    }

    inline Vec3F AxisVector(int axis)
    {
        return Vec3F(axis == 0 ? 1.0f : 0.0f, axis == 1 ? 1.0f : 0.0f, axis == 2 ? 1.0f : 0.0f);
    }

    inline Vec3F RandomVector()
    {
        return Vec3F(Math::Random(-1.0f, 1.0f), Math::Random(-1.0f, 1.0f), Math::Random(-1.0f, 1.0f));
    }

    // A scale below one shrinks the vertices to the pivot, in the space of the body
    inline void WriteVertices(Vertex* out, const PieceVertex* in, int count, const b3WorldTransform& transform,
                       const Vec3F& pivot = Vec3F(), float scale = 1.0f)
    {
        Rotation r(transform.q);
        Vec3F origin = PhysicsUtils::PointToWorld(transform.p);

        for (int i = 0; i < count; i++)
        {
            const Vec3F p = scale < 1.0f ? pivot + (in[i].position - pivot)*scale : in[i].position;
            const Vec3F& n = in[i].normal;
            Vertex& v = out[i];

            v.x = origin.x + r.m[0]*p.x + r.m[1]*p.y + r.m[2]*p.z;
            v.y = origin.y + r.m[3]*p.x + r.m[4]*p.y + r.m[5]*p.z;
            v.z = origin.z + r.m[6]*p.x + r.m[7]*p.y + r.m[8]*p.z;
            v.nx = r.m[0]*n.x + r.m[1]*n.y + r.m[2]*n.z;
            v.ny = r.m[3]*n.x + r.m[4]*n.y + r.m[5]*n.z;
            v.nz = r.m[6]*n.x + r.m[7]*n.y + r.m[8]*n.z;
        }
    }

    inline void WriteLooks(Vertex* out, const PieceVertex* in, int count)
    {
        for (int i = 0; i < count; i++)
        {
            out[i].color = in[i].color;
            out[i].tu = in[i].uv.x;
            out[i].tv = in[i].uv.y;
        }
    }

    // Empty slot: the normal length encodes piece 0, a zero normal reads before the palette (GPU fault on iPhones)
    inline void CollapseVertices(Vertex* out, int count)
    {
        for (int i = 0; i < count; i++)
            out[i] = Vertex(0.0f, 0.0f, -100000.0f, Color32Bit(0), 0.0f, 0.0f);
    }

    inline UInt Darken(UInt abgr, float brightness)
    {
        UInt r = (UInt)((float)(abgr & 0xFF)*brightness);
        UInt g = (UInt)((float)((abgr >> 8) & 0xFF)*brightness);
        UInt b = (UInt)((float)((abgr >> 16) & 0xFF)*brightness);
        return (abgr & 0xFF000000) | (Math::Min(b, 255u) << 16) | (Math::Min(g, 255u) << 8) | Math::Min(r, 255u);
    }

    inline b3ShapeDef MakeShapeDef(float density, float friction, float restitution, uint64_t category, uint64_t mask,
                                   bool hitEvents)
    {
        b3ShapeDef def = b3DefaultShapeDef();
        def.density = density;
        def.baseMaterial.friction = friction;
        def.baseMaterial.restitution = restitution;
        def.filter.categoryBits = category;
        def.filter.maskBits = mask;
        def.enableHitEvents = hitEvents;
        return def;
    }

    inline b3Quat ToPhysics(const Quat& q)
    {
        return b3Quat{ b3Vec3{ q.x, q.y, q.z }, q.w };
    }
}
