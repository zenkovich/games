#pragma once

#include "o2/Utils/Math/Color.h"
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
    const int Steel = 12;    // Girders and columns: yield, stay bent, tear at last
    const int Concrete = 13; // Slabs, panels and blocks: break in chunks
    const int Sheet = 14;    // Corrugated sheets: fold where hit
    const int Brick = 15;    // Red factory brick
    const int Dynamite = 16; // Bundles of sticks: a short sharp blast
    const int Gas = 17;      // Gas cylinders: vent, fly off, burst in a fireball
    const int Chest = 18;    // Treasure chests: burst into coins
    const int Count = 19;
}

// One rigid piece of a castle
struct CastlePieceDef
{
    enum class Kind { Brick, Wood, Roof, Door, Pole, Glass, Explosive, Metal, Chest };
    enum class Shape { Box, Prism, Slab, Ball };

    // Style of a piece of a polygonal wall or frame: a prism is drawn as a block, its relief on the faces looking
    // along outward; the architect ties these pieces to the frame itself
    static const int blockStyle = 3;

    Kind  kind = Kind::Brick;
    Shape shape = Shape::Box;
    int   material = CastleMaterials::Stone;
    int   stage = 0;           // Stage of play the piece belongs to, from the front one
    int   part = 0;            // Structure the piece belongs to
    Vec3F position;            // Center of a box; origin of the points of a prism or a slab, castle local space
    Quat  rotation;            // Turn of a box
    Vec3F size;                // Box extents; bounds of a prism; a slab: bounds and its thickness in z
    Vector<Vec3F> points;      // Prism: bottom ring then top ring, counter-clockwise from above;
                               // slab: corners of its outer face, counter-clockwise seen from outside
    Vec3F outward;             // Unit normal of the face a brick shows outside of the wall, zero for the rest; in
                               // the space of a box, in the castle's for a prism
    float relief = 0.0f;       // How far that face stands out of the wall; the look only, the body stays on the grid
    int   tint = 0;            // Shade variant inside the material
    float strength = 1.0f;     // Multiplier of the material's strength
    float tip = 0.0f;          // Height of the pointed top drawn over a box: the look only
    bool  fixed = false;       // Stands in the far part of a long barrier: a static body that breaks but never falls
    bool  decor = false;       // A wall round the site that only frames it: static, nothing damages it
    bool  passing = false;     // A fixed piece that goes to dust once its stage is taken, as a launch tower, not to stand before the next
    int   loot = 0;            // Coins a chest gives when broken or knocked out
    int   style = 0;           // Look inside its kind: 1 an I-profile of a metal member, 2 a wrapped prism; 1 office glass;
                               // blockStyle for any kind
    int   along = -1;          // Axis of its box a segment of a metal member runs along
    float mass = 1.0f;         // Scale of the density of its material
    Color4 paint = Color4(0, 0, 0, 0); // Its own colour over the material's when not transparent
    int   look = -1;           // Its own tile of the strip, -1 the material's
    int   cell = -1;           // A box shows this cell of a grid of 5 by 4 of its tile on every face, -1 the whole tile
    int   trigger = -1;        // A button: the piece a shot into it sets off - a cylinder vents, a bomb lights its fuse, the rest breaks
    float thrust = 1.0f;       // Scale of the jet of a venting cylinder: a rocket's engine lifts the whole rocket
    float lift = 0.0f;         // A rocket's engine: its jet takes it straight up, faster by this every second, world units; 0 - pushes along its axis
};

// A weld between two pieces; pieceB < 0 welds to the ground. A tie is a soft weld that holds masonry
// and sheets to timber; a bend joins the two halves of a beam and yields before it breaks; a plastic one joins
// the segments of a metal member: it yields, takes the new shape for good and tears when bent too far
struct CastleJointDef
{
    enum class Kind { Weld, Tie, Bend, Plastic };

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

// One structure of a level: a wall, a tower, a house, the keep. Several of them may make one stage of play
struct CastlePartDef
{
    String name;
    Vec3F  boundsMin;
    Vec3F  boundsMax;
    Vec3F  zoneMin;     // The part to break: all of a structure but the far parts of a long one
    Vec3F  zoneMax;
    float  base = 0.0f; // Height of the ground the structure stands on
    bool   across = false; // Runs across the whole field
    int    stage = 0;
    int    role = 0;    // Its place on the site, CastleArchitect::Role
    float  goalScale = 1.0f; // Share of the goal and of the height to lower that take it down: a board fence goes sooner; 0 - no goal, the chests are: boulders to roll, crates to search, a word to burn, a tower to bring down, a glass house to see into, a domino run to send down
    bool   topples = false;  // A pile standing by its balance: a piece knocked out of its place is gone as a broken one
};

// A stage of play: the structures taken together, the first is the closest to the player
struct CastleStageDef
{
    String name;        // Layouts of its structures
    Vec3F  boundsMin;
    Vec3F  boundsMax;
    Vec3F  zoneMin;
    Vec3F  zoneMax;
    float  base = 0.0f;
    bool   across = false;
};

// What the architect hands to the builder: every piece and joint of one level
struct CastleBlueprint
{
    Vector<CastlePieceDef> pieces;
    Vector<CastleJointDef> joints;
    Vector<CastleFlagDef>  flags;
    Vector<CastlePartDef>  parts;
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
