#pragma once

#include "Castle/CastleArchitect.h"

#include <cmath>

namespace CastleArchitectDetail
{
    const float kTimber = 0.36f; // Section of posts and beams, units
    const float kPlate = 0.3f;   // Thickness of floors and caps, units
    const float kGap = 0.04f;    // Clearance between the frame and the masonry, units
    const float kMortar = 0.02f; // Horizontal gap between bricks, units

    const float kBendLength = 2.4f;   // Beams longer than this are made of two halves that bend

    // What a brick is in the look of its wall
    const int kPlinth = 1;
    const int kCornice = 2;
    const int kQuoin = 4;
    const int kJamb = 8;

    const int kPaintTile = 25;
    const Color4 kRed(212, 52, 46, 255);

    typedef CastlePieceDef::Kind Kind;
    typedef CastlePieceDef::Shape Shape;
    typedef CastleJointDef::Kind JointKind;
    namespace M = CastleMaterials;

    inline Vec3F Along(bool alongX, float along, float across, float z)
    {
        return alongX ? Vec3F(along, across, z) : Vec3F(across, along, z);
    }

    inline float Dot(const Vec3F& a, const Vec3F& b)
    {
        return a.x*b.x + a.y*b.y + a.z*b.z;
    }

    inline Vec3F Cross(const Vec3F& a, const Vec3F& b)
    {
        return Vec3F(a.y*b.z - a.z*b.y, a.z*b.x - a.x*b.z, a.x*b.y - a.y*b.x);
    }

    inline float Length(const Vec3F& v)
    {
        return std::sqrt(Dot(v, v));
    }

    inline Vec3F Normalize(const Vec3F& v)
    {
        float length = Length(v);
        return length > 1e-6f ? v*(1.0f/length) : Vec3F(0.0f, 0.0f, 1.0f);
    }

    inline float Cross2(const Vec2F& a, const Vec2F& b)
    {
        return a.x*b.y - a.y*b.x;
    }

    inline float SignedArea(const Vector<Vec2F>& polygon)
    {
        float area = 0.0f;
        for (int i = 0; i < polygon.Count(); i++)
            area += Cross2(polygon[i], polygon[(i + 1)%polygon.Count()]);

        return area*0.5f;
    }

    // Counter-clockwise from above, without repeated corners
    inline Vector<Vec2F> CleanPolygon(const Vector<Vec2F>& polygon)
    {
        Vector<Vec2F> result;
        for (auto& point : polygon)
        {
            if (result.IsEmpty() || (point - result.Last()).Length() > 1e-4f)
                result.Add(point);
        }

        while (result.Count() > 1 && (result[0] - result.Last()).Length() <= 1e-4f)
            result.PopBack();

        if (SignedArea(result) < 0.0f)
        {
            for (int i = 0, j = result.Count() - 1; i < j; i++, j--)
            {
                Vec2F tmp = result[i];
                result[i] = result[j];
                result[j] = tmp;
            }
        }

        return result;
    }

    inline Quat TurnZ(float angle)
    {
        return Quat::FromAxisAngle(Vec3F(0.0f, 0.0f, 1.0f), angle);
    }

    inline Vec3F Flat(float angle, float length)
    {
        return Vec3F(std::cos(angle)*length, std::sin(angle)*length, 0.0f);
    }

    inline Quat QuatFromBasis(const Vec3F& x, const Vec3F& y, const Vec3F& z)
    {
        float trace = x.x + y.y + z.z;
        if (trace > 0.0f)
        {
            float s = std::sqrt(trace + 1.0f)*2.0f;
            return Quat((y.z - z.y)/s, (z.x - x.z)/s, (x.y - y.x)/s, 0.25f*s);
        }

        if (x.x > y.y && x.x > z.z)
        {
            float s = std::sqrt(1.0f + x.x - y.y - z.z)*2.0f;
            return Quat(0.25f*s, (y.x + x.y)/s, (z.x + x.z)/s, (y.z - z.y)/s);
        }

        if (y.y > z.z)
        {
            float s = std::sqrt(1.0f + y.y - x.x - z.z)*2.0f;
            return Quat((y.x + x.y)/s, 0.25f*s, (z.y + y.z)/s, (z.x - x.z)/s);
        }

        float s = std::sqrt(1.0f + z.z - x.x - y.y)*2.0f;
        return Quat((z.x + x.z)/s, (z.y + y.z)/s, 0.25f*s, (x.y - y.x)/s);
    }
}
