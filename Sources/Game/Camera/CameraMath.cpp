#include "o2/stdafx.h"
#include "CameraMath.h"

#include "o2/Utils/Math/Math.h"

#include <cmath>

namespace CameraMath
{
    float SmootherStep(float t)
    {
        t = Math::Clamp01(t);
        return t*t*t*(t*(t*6.0f - 15.0f) + 10.0f);
    }

    float Bump(float t)
    {
        float s = std::sin(Math::Clamp01(t)*Math::PI());
        return s*s;
    }

    void EvaluatePath(const Key* keys, int count, float time, float* out, int channels)
    {
        channels = Math::Clamp(channels, 0, Key::maxChannels);
        if (count <= 0)
        {
            for (int c = 0; c < channels; c++)
                out[c] = 0.0f;

            return;
        }

        if (count == 1 || time <= keys[0].time)
        {
            for (int c = 0; c < channels; c++)
                out[c] = keys[0].values[c];

            return;
        }

        if (time >= keys[count - 1].time)
        {
            for (int c = 0; c < channels; c++)
                out[c] = keys[count - 1].values[c];

            return;
        }

        int i = 0;
        while (i + 2 < count && time > keys[i + 1].time)
            i++;

        const Key& a = keys[i];
        const Key& b = keys[i + 1];
        float h = Math::Max(b.time - a.time, 0.0001f);
        float s = (time - a.time)/h;
        float s2 = s*s;
        float s3 = s2*s;
        float h00 = 2.0f*s3 - 3.0f*s2 + 1.0f;
        float h10 = s3 - 2.0f*s2 + s;
        float h01 = -2.0f*s3 + 3.0f*s2;
        float h11 = s3 - s2;

        for (int c = 0; c < channels; c++)
        {
            float tangentA = 0.0f, tangentB = 0.0f;
            if (i > 0)
                tangentA = (b.values[c] - keys[i - 1].values[c])/Math::Max(b.time - keys[i - 1].time, 0.0001f);

            if (i + 2 < count)
                tangentB = (keys[i + 2].values[c] - a.values[c])/Math::Max(keys[i + 2].time - a.time, 0.0001f);

            out[c] = h00*a.values[c] + h10*h*tangentA + h01*b.values[c] + h11*h*tangentB;
        }
    }

    void SmoothDamp(Vec3F& value, Vec3F& velocity, const Vec3F& target, float smoothTime, float dt)
    {
        if (dt <= 0.0f)
            return;

        float omega = 2.0f/Math::Max(smoothTime, 0.0001f);
        float x = omega*dt;
        float decay = 1.0f/(1.0f + x + 0.48f*x*x + 0.235f*x*x*x);
        Vec3F change = value - target;
        Vec3F temp = (velocity + change*omega)*dt;
        velocity = (velocity - temp*omega)*decay;
        value = target + (change + temp)*decay;
    }

    Quat LookAt(const Vec3F& eye, const Vec3F& look, float roll)
    {
        Vec3F forward = look - eye;
        if (forward.SqrLength() < 0.0001f)
            forward = Vec3F(0.0f, 1.0f, 0.0f);

        forward = forward.Normalized();
        Vec3F up = Math::Abs(forward.z) > 0.995f ? Vec3F(0.0f, 1.0f, 0.0f) : Vec3F(0.0f, 0.0f, 1.0f);
        Quat rotation = Quat::LookRotation(-forward, up);
        if (Math::Abs(roll) > 0.00001f)
            rotation = Quat::FromAxisAngle(forward, roll)*rotation;

        return rotation.Normalized();
    }

    float Heading(const Vec3F& direction)
    {
        return std::atan2(direction.x, direction.y);
    }
}
