#pragma once

#include "o2/Utils/Math/Quaternion.h"
#include "o2/Utils/Math/Vector3.h"

using namespace o2;

// Camera move shapes: eases, paths through keys, damped springs, and a look-at with roll
namespace CameraMath
{
    // 0..1 with zero speed and zero acceleration at both ends
    float SmootherStep(float t);

    // 0 at both ends, 1 in the middle, zero speed at the ends
    float Bump(float t);

    // A key of a path: the moment, 0..1 of the whole, and the values of its channels
    struct Key
    {
        static constexpr int maxChannels = 6;

        float time = 0.0f;
        float values[maxChannels] = {};
    };

    // Channel values at the moment: Hermite curve through the keys (Catmull-Rom tangents), still at the end keys
    void EvaluatePath(const Key* keys, int count, float time, float* out, int channels);

    // Moves the value towards the target like a critically damped spring: no overshoot, no jump of the speed
    void SmoothDamp(Vec3F& value, Vec3F& velocity, const Vec3F& target, float smoothTime, float dt);

    // Rotation of a camera at the eye looking at the point (looks along -Z, +Y up), rolled by radians, positive right
    Quat LookAt(const Vec3F& eye, const Vec3F& look, float roll = 0.0f);

    // Angle of the direction around the vertical, radians: 0 along +Y, growing to +X
    float Heading(const Vec3F& direction);
}
