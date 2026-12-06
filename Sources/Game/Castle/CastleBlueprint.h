#pragma once

#include "o2/Utils/Math/Quaternion.h"
#include "o2/Utils/Math/Vector3.h"
#include "o2/Utils/Reflection/Enum.h"
#include "o2/Utils/Types/Containers/Vector.h"
#include "o2/Utils/Types/String.h"

using namespace o2;

// What a castle piece is made of; the castle keeps a table of their physics and looks by these indices
namespace CastleMaterials
{
    const int Stone = 0;     // Ordinary bricks
    const int Sandstone = 1; // Softer bricks
    const int Adobe = 2;     // Mud bricks: crumble at once
    const int Granite = 3;   // Hard dark stone
    const int Timber = 4;    // Posts, beams, rafters: bend, then snap
    const int Planks = 5;    // Boards, floors, doors: snap in two
    const int Glass = 6;     // Window panes: shatter at a touch
    const int Iron = 7;      // Bands, bars, gates: bend and hardly break
    const int Tiles = 8;     // Roof sheets
    const int Barrel = 9;    // Powder barrels: explode
    const int Powder = 10;   // Powder crates: explode harder
    const int Boards = 11;   // Thin boards of fences and sheds: split along, splinter
    const int Count = 12;
}

// One rigid piece of a castle
struct CastlePieceDef
{
    enum class Kind { Brick, Wood, Roof, Door, Pole, Glass, Explosive };
    enum class Shape { Box, Prism, Slab };

    Kind  kind = Kind::Brick;
    Shape shape = Shape::Box;
    int   material = CastleMaterials::Stone;
    int   stage = 0;           // Barrier the piece belongs to, from the front one
    Vec3F position;            // Center of a box; origin of the points of a prism or a slab, castle local space
    Quat  rotation;            // Turn of a box
    Vec3F size;                // Box extents; bounds of a prism; a slab: bounds and its thickness in z
    Vector<Vec3F> points;      // Prism: bottom ring then top ring, counter-clockwise from above;
                               // slab: corners of its outer face, counter-clockwise seen from outside
    Vec3F outward;             // Unit normal of the face a brick shows outside of the wall, zero for the rest
    float relief = 0.0f;       // How far that face stands out of the wall; the look only, the body stays on the grid
    int   tint = 0;            // Shade variant inside the material
    float strength = 1.0f;     // Multiplier of the material's strength
    float tip = 0.0f;          // Height of the pointed top drawn over a box: the look only
    bool  fixed = false;       // Stands in the far part of a long barrier: a static body that breaks but never falls
};

// A weld between two pieces; pieceB < 0 welds to the ground. A tie is a soft weld that holds masonry
// and sheets to timber; a bend joins the two halves of a beam and yields before it breaks
struct CastleJointDef
{
    enum class Kind { Weld, Tie, Bend };

    int   pieceA = -1;
    int   pieceB = -1;
    Vec3F anchor;
    float strength = 1.0f;
    Kind  kind = Kind::Weld;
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

// One barrier of a level: the first is the closest to the player, the last is the castle itself
struct CastleStageDef
{
    String name;
    Vec3F  boundsMin;
    Vec3F  boundsMax;
    Vec3F  zoneMin;     // The part to break: all of a barrier but the far parts of a long one
    Vec3F  zoneMax;
    float  base = 0.0f; // Height of the ground the barrier stands on
    bool   across = false; // Runs across the whole field
};

// What the architect hands to the builder: every piece and joint of one level
struct CastleBlueprint
{
    Vector<CastlePieceDef> pieces;
    Vector<CastleJointDef> joints;
    Vector<CastleFlagDef>  flags;
    Vector<CastleStageDef> stages;

    Vec3F  boundsMin;
    Vec3F  boundsMax;
    int    bricks = 0;
    int    ties = 0;
    int    theme = 0;
    int    terrain = 0;
    String archetype;
};
// --- META ---

PRE_ENUM_META(CastlePieceDef::Kind);

PRE_ENUM_META(CastlePieceDef::Shape);

PRE_ENUM_META(CastleJointDef::Kind);
// --- END META ---
