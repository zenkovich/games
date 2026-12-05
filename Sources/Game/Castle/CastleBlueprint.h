#pragma once

#include "o2/Utils/Math/Quaternion.h"
#include "o2/Utils/Math/Vector3.h"
#include "o2/Utils/Reflection/Enum.h"
#include "o2/Utils/Types/Containers/Vector.h"
#include "o2/Utils/Types/String.h"

using namespace o2;

// One rigid piece of a castle: a brick, a timber of the frame, a roof, a door leaf or a flag
struct CastlePieceDef
{
    enum class Kind { Brick, Wood, Roof, Door, Flag };
    enum class Shape { Box, Cone, Pyramid, Flag };

    Kind  kind = Kind::Brick;
    Shape shape = Shape::Box;
    Vec3F position;        // Center, castle local space
    Vec3F size;            // Box extents; roofs: base x, base y, height; flags: cloth length, pole section, pole height
    int   tint = 0;        // Shade variant inside the kind
    float strength = 1.0f; // Multiplier of the kind's base strength
};

// A breakable weld between two pieces of the timber frame; pieceB < 0 welds to the ground
struct CastleJointDef
{
    int   pieceA = -1;
    int   pieceB = -1;
    Vec3F anchor;
    float strength = 1.0f;
};

// What the architect hands to the builder: every piece and joint of one castle
struct CastleBlueprint
{
    Vector<CastlePieceDef> pieces;
    Vector<CastleJointDef> joints;

    Vec3F  boundsMin;
    Vec3F  boundsMax;
    int    bricks = 0;
    int    theme = 0;
    String archetype;
};
// --- META ---

PRE_ENUM_META(CastlePieceDef::Kind);

PRE_ENUM_META(CastlePieceDef::Shape);
// --- END META ---
