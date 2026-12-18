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

    // Gives each tooth the nearest piece, distinct while enough exist; returns the piece per tooth, -1 in air
    Vector<int> AssignTeeth(const Vector<ToothCandidate>& candidates, int teeth);

    // One jump of an electric discharge, indexes into the points
    struct ArcJump
    {
        int from = 0;
        int to = 0;
    };

    // A discharge's way: from each reached point to up to `fork` nearest unreached; iron carries it further
    Vector<ArcJump> BuildArcChain(const Vector<Vec3F>& points, const Vector<int>& metal, int start, float range,
                                  float metalRange, int jumps, int fork);

    // The two balls of a chain shot: side by side across the course, flying apart and turning around each other
    void SplitChainShot(const Vec3F& muzzle, const Vec3F& velocity, float spacing, float spread, float spin,
                        Vec3F& positionA, Vec3F& velocityA, Vec3F& positionB, Vec3F& velocityB);

    // Where a shot really lands: in a disc of the error across the muzzle-target way; around and away are randoms 0..1
    Vec3F PickMiss(const Vec3F& muzzle, const Vec3F& target, float error, float around, float away);

    // Least launch speed that reaches a point at this distance and height, with a margin so both arcs exist
    float ReachSpeed(float distance, float height, float gravity);

    // Where the aim goes when the cursor ray hits nothing: on a backdrop across the line of fire (+Y) at backY, never
    // nearer than ahead past the muzzle; a ray straight up or leaning back still crosses it, steeply
    Vec3F BackdropPoint(const Vec3F& origin, const Vec3F& direction, const Vec3F& muzzle, float backY, float ahead);

    // The target moved along the line of fire to at least ahead past the muzzle: a weapon never turns to the back
    Vec3F KeepAhead(const Vec3F& muzzle, const Vec3F& target, float ahead);

    // Radius of the aim mark: weapon error plus projectile scatter at the distance, never below the minimum
    float MarkRadius(float error, float spreadDegrees, float distance, float minimum);

    // Shots a held weapon fires in the time at the spin, carrying the fraction of the next shot over
    int TakeStreamShots(float rate, float spin, float dt, float& carry);

    // A rope between the bodies: slack up to the length, holding them from flying further apart; meters
    b3DistanceJointDef MakeRope(b3BodyId a, b3BodyId b, float length);

    // The camera behind a flying shot: back along its course and up, looking a little ahead of it
    void ChaseView(const Vec3F& position, const Vec3F& velocity, float back, float up, float ahead, Vec3F& eye,
                   Vec3F& lookAt);
}
