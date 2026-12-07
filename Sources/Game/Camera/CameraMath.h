#pragma once

#include "o2/Utils/Math/Quaternion.h"
#include "o2/Utils/Math/Vector3.h"

using namespace o2;

// Shapes of the camera moves: eases with no jump of the speed at their ends, paths through keys, springs that
// follow a moving point without jerks, and the look of a camera that leans into its turns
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

    // The values of the channels at the moment: a Hermite curve through the keys with the tangents of their
    // neighbours (Catmull-Rom for uneven times), standing still at the first and the last key
    void EvaluatePath(const Key* keys, int count, float time, float* out, int channels);

    // Moves the value towards the target like a critically damped spring: no overshoot, no jump of the speed
    void SmoothDamp(Vec3F& value, Vec3F& velocity, const Vec3F& target, float smoothTime, float dt);

    // Rotation of a camera at the eye looking at the point (the camera looks along its -Z, its +Y is up), turned
    // around its view by the roll, radians, positive to the right
    Quat LookAt(const Vec3F& eye, const Vec3F& look, float roll = 0.0f);

    // Angle of the direction around the vertical, radians: 0 along +Y, growing to +X
    float Heading(const Vec3F& direction);
}
