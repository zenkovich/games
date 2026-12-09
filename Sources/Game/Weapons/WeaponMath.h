#pragma once

#include "box3d/box3d.h"
#include "o2/Utils/Math/Vector3.h"
#include "o2/Utils/Types/Containers/Vector.h"

using namespace o2;

// The geometry behind the special weapons, free of the scene and the physics so it can be tested alone
namespace WeaponMath
{
    // A piece a tooth of the grappling hook could bite into
    struct ToothCandidate
    {
        int   tooth = 0;
        int   piece = -1;
        float distance = 0.0f;
    };

    // Gives every tooth the nearest piece it reaches, a different one for each tooth while there are enough of
    // them; a tooth with no piece of its own shares one. Returns the piece of each tooth, -1 for a tooth in the air
    Vector<int> AssignTeeth(const Vector<ToothCandidate>& candidates, int teeth);

    // One jump of an electric discharge, indexes into the points
    struct ArcJump
    {
        int from = 0;
        int to = 0;
    };

    // The way a discharge runs from the struck point on: from every point it reached to the nearest points not
    // reached yet, up to `fork` of them; iron carries it further and forks it once more. At most `jumps` jumps
    Vector<ArcJump> BuildArcChain(const Vector<Vec3F>& points, const Vector<int>& metal, int start, float range,
                                  float metalRange, int jumps, int fork);

    // The two balls of a chain shot: side by side across the course, flying apart and turning around each other
    // at the spin speed, both with the course velocity on average
    void SplitChainShot(const Vec3F& muzzle, const Vec3F& velocity, float spacing, float spread, float spin,
                        Vec3F& positionA, Vec3F& velocityA, Vec3F& positionB, Vec3F& velocityB);

    // Where a shot really goes off the aimed point: anywhere in a disc as wide as the error, across the way from the
    // muzzle to the target - on a wall before the battery to the sides and up and down, on the ground nearer and
    // farther as well. around and away are the two randoms 0..1 it is picked by
    Vec3F PickMiss(const Vec3F& muzzle, const Vec3F& target, float error, float around, float away);

    // Least launch speed that reaches a point this far along the ground and this high above the muzzle under the
    // gravity, with a margin: at it a high and a low arc both exist
    float ReachSpeed(float distance, float height, float gravity);

    // Radius of the aim mark: where the shot may land - the error of the weapon and the scatter of the projectiles of
    // one shot at the distance - never smaller than the minimum, so the mark stays in sight
    float MarkRadius(float error, float spreadDegrees, float distance, float minimum);

    // Shots a held weapon fires in the time at the spin, carrying the fraction of the next shot over
    int TakeStreamShots(float rate, float spin, float dt, float& carry);

    // A rope between the bodies: slack up to the length, holding them from flying further apart; meters
    b3DistanceJointDef MakeRope(b3BodyId a, b3BodyId b, float length);

    // The camera behind a flying shot: back along its course and up, looking a little ahead of it
    void ChaseView(const Vec3F& position, const Vec3F& velocity, float back, float up, float ahead, Vec3F& eye,
                   Vec3F& lookAt);
}
