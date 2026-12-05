#pragma once

#include "o2/Utils/Math/Quaternion.h"
#include "o2/Utils/Math/Vector3.h"
#include "o2/Utils/Reflection/Enum.h"
#include "o2/Utils/Types/Containers/Vector.h"
#include "o2/Utils/Types/String.h"

using namespace o2;

// One rigid piece of a castle: a brick, a timber of the frame, a slab of a roof, a door leaf or a flag pole
struct CastlePieceDef
{
    enum class Kind { Brick, Wood, Roof, Door, Pole };
    enum class Shape { Box, Prism };

    Kind  kind = Kind::Brick;
    Shape shape = Shape::Box;
    Vec3F position;        // Center of a box; origin of the points of a prism, castle local space
    Vec3F size;            // Box extents; bounds of a prism
    Vector<Vec3F> points;  // Prism: its bottom ring, then the top ring of the same count, counter-clockwise from above
    Vec3F outward;         // Unit normal of the face a brick shows outside of the wall, zero for the rest
    float relief = 0.0f;   // How far that face stands out of the wall; the look only, the body stays on the grid
    int   tint = 0;        // Shade variant inside the kind
    float strength = 1.0f; // Multiplier of the kind's base strength
};

// A breakable weld between two pieces; pieceB < 0 welds to the ground. A tie is a soft weld that
// holds masonry to the timber frame and gives before it tears
struct CastleJointDef
{
    int   pieceA = -1;
    int   pieceB = -1;
    Vec3F anchor;
    float strength = 1.0f;
    bool  tie = false;
};

// A cloth on a pole piece
struct CastleFlagDef
{
    int   pole = -1;
    Vec3F top;           // Where the upper corner of the cloth is tied, castle local space
    float width = 150.0f;
    float height = 90.0f;
    int   style = 0;     // 0 banner, 1 pennant, 2 swallowtail
};

// What the architect hands to the builder: every piece and joint of one castle
struct CastleBlueprint
{
    Vector<CastlePieceDef> pieces;
    Vector<CastleJointDef> joints;
    Vector<CastleFlagDef>  flags;

    Vec3F  boundsMin;
    Vec3F  boundsMax;
    int    bricks = 0;
    int    ties = 0;
    int    theme = 0;
    String archetype;
};
// --- META ---

PRE_ENUM_META(CastlePieceDef::Kind);

PRE_ENUM_META(CastlePieceDef::Shape);
// --- END META ---
