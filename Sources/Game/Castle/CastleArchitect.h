#pragma once

#include "Castle/CastleBlueprint.h"

#include <map>

// Procedural castle generator: a site of structures on a grid of units (half a brick), placed by role; deterministic
class CastleArchitect
{
public:
    struct Settings
    {
        float unit = 50.0f;      // World size of the grid unit
        int   themes = 4;        // Number of color themes to pick from
        float tieSpacing = 2.9f; // Units between the ties of one timber; zero builds no ties
        float relief = 1.0f;     // Scale of how far bricks stand out of the walls
    };

    enum class Layout { House, Tower, Palisade, Wall, Fort, Keep, Office, Skyscraper, Factory, WaterTower, Hangar,
                        Bridge, Jenga, Cards, Dominoes, Henge, Rocket, Stack, Village, Stilts, Word, Darts, Boulders,
                        Mystery, Launch, Eiffel, Greenhouse, Gallery, Bowling, Topple };

    // Where a structure stands on the site, in depth from the player: outposts, outer, flanks, rows, inner, main
    enum class Role { Free, Front, Outer, Gate, Flank, Watch, Row, Aside, Inner, InnerFlank, Main, Enclosure,
                      InnerEnclosure };
    static const int rolesCount = 13;
    enum class Top { Battlements, Overhang, Cone, Pyramid, Gable, Flat, Sawtooth };

    // Plan of the towers and houses: a rectangle, or a regular polygon with a flat side to the front
    enum class Footprint { Rect, Hex, Oct, Round };

    struct StagePlan
    {
        Layout layout = Layout::Keep;
        int    archetype = -1;  // Layout of a keep: 0 fortress, 1 citadel, 2 spires, 3 row, 4 ziggurat; -1 by seed
        int    width = 16;      // Units
        float  height = 1.0f;   // Scale of the heights
        int    wall = CastleMaterials::Stone;
        int    roof = -1;       // Top of the towers and houses as Top; -1 by seed
        Footprint shape = Footprint::Rect; // Of the towers and houses of the tower and house layouts
        float  glass = 0.5f;    // Chance of glass in a window
        float  iron = 0.0f;     // Chance of iron bands, bars and gates
        int    floors = 0;      // Storeys of an office or a skyscraper; 0 by the layout
        int    barrels = 0;
        int    crates = 0;      // Powder crates: kept inside the houses and towers, in front when nothing has an inside
        int    dynamite = 0;
        int    gas = 0;         // Gas cylinders
        int    chests = 0;      // Chests of gold, the most of them in the places hard to reach
        int    loot = 20;       // Coins in a chest
        int    gap = 9;         // Units of free ground before the next barrier
        int    budget = 420;    // Upper bound of masonry pieces; heights shrink until it fits
        int    span = 0;        // Units of a barrier across the whole field; its middle width units are to break
        float  rise = 0.0f;     // Units the ground under the barrier stands above the field
        float  shift = 0.0f;    // Units the barrier stands aside of the line of fire
        float  front = 0.0f;    // Units along the line of fire its front stands at, below zero towards the battery
        bool   placed = false;  // The front is given; otherwise the barrier stands its gap before the next one
        int    count = 0;       // Houses, huts, cubes, rockets of a show structure; 0 by its width
        String word;            // Letters a word wall shows
        int    stage = -1;      // Stage of play the structure is taken in; -1 - its own, by its order
        Role   role = Role::Free;
    };

    static const int archetypesCount = 5;

public:
    CastleBlueprint Build(int seed, const Vector<StagePlan>& stages, const Settings& settings);

    // The plan of a level when the game gives none: barriers get more and harder with the level
    static Vector<StagePlan> DefaultPlan(int level, int seed);

    // Returns the role by its name in a plan, Free for an unknown one
    static Role RoleByName(const String& name);

private:
    // A hole in a face of a tower or a wall, in absolute units along the face and courses from its base
    struct Opening
    {
        int  face = 0; // 0 front (-Y), 1 back (+Y), 2 left (-X), 3 right (+X)
        int  a0 = 0;
        int  a1 = 0;
        int  k0 = 0;
        int  k1 = 0;
    };

    struct TowerPlan
    {
        int x0 = 0, y0 = 0, sx = 5, sy = 5;
        Vector<int> tiers; // Courses of each tier; the next tier is one unit narrower on every side
        Top   top = Top::Battlements;
        bool  flag = false;
        bool  door = false;
        bool  tight = false;  // Touches another tower: nothing may hang over its footprint
        float windows = 0.5f; // Chance of a window per face per storey
        int   storey = 4;     // Courses between the floors of the frame
        int   sides = 0;      // A regular polygon of so many sides, sx across its flats; 0 the rectangle
    };

    // A regular polygon: side 0 faces the front (-Y), sides go counter-clockwise from above; corner k is after side k
    struct Ring
    {
        Vec2F center;
        int   sides = 6;
        float apothem = 3.0f; // Of the outer face

        float Slope() const;                                      // Along per apothem, middle of a side to its corner
        Vec2F Normal(int side) const;
        Vec2F Tangent(int side) const;
        Vec2F Corner(int corner, float apothem) const;
        Vec2F At(int side, float along, float apothem) const;
        Vector<Vec2F> Outline(float apothem) const;               // Counter-clockwise from above
        bool  Contains(const Vec2F& point, float apothem) const;
    };

    // A hole in a side of a polygonal wall: along its side and courses from its base
    struct RingOpening
    {
        int   side = 0;
        float a0 = 0.0f;
        float a1 = 0.0f;
        int   k0 = 0;
        int   k1 = 0;
    };

    // A piece of a polygonal wall, with what its ties need: the course, the span along its side, the inner face
    struct RingStone
    {
        int   piece = -1;
        int   side = 0;
        int   course = 0;
        float from = 0.0f;
        float to = 0.0f;
        float z0 = 0.0f;
        float z1 = 0.0f;
        Vec2F innerA;
        Vec2F innerB;
        bool  lintel = false;
    };

    struct WallPlan
    {
        bool alongX = true;
        int  a0 = 0, a1 = 0; // Extent along its axis
        int  c = 0;          // Position across
        int  courses = 6;
        int  side = 1;       // Where the frame and the walkway stand: +1 behind, -1 in front
        bool walkway = false;
        int  gateWidth = 0;
        int  gateHeight = 0;
        bool gateDoors = true;

        int  deck = -1;      // Piece of the walkway deck, set when the wall is laid
    };

    // Two halves of a beam joined by a joint that bends before it breaks; b is -1 for a short beam
    struct Beam
    {
        int   a = -1;
        int   b = -1;
        Vec3F from;
        Vec3F to;
    };

    // A steel member or a sheet: segments from its start to its end joined by plastic joints
    struct Member
    {
        Vector<int> parts;
        Vec3F from;
        Vec3F to;
    };

    // What a structure took of the blueprint and where it stands, units
    struct Built
    {
        int   firstPiece = 0, lastPiece = 0;
        int   firstJoint = 0, lastJoint = 0;
        int   firstFlag = 0, lastFlag = 0;
        Vec3F min, max;
        Vec3F zoneMin, zoneMax;
        bool  across = false;

        float Width() const { return zoneMax.x - zoneMin.x; }
        float Depth() const { return max.y - min.y; }
    };

private:
    UInt     mRandomState = 1;
    Settings mSettings;
    StagePlan mPlan;

    CastleBlueprint* mOut = nullptr;

    int   mStage = 0;
    int   mTwinOf = -1;  // Structure whose random stream this one repeats
    int   mStageBricks = 0;
    int   mWidth = 16;
    float mHeightScale = 1.0f;
    int   mBrickMaterial = CastleMaterials::Stone;
    bool  mBands = false; // Iron band courses in the masonry being laid
    float mZone0 = -1e9f; // Along X, the part of a long barrier to break
    float mZone1 = 1e9f;

    Vector<TowerPlan> mTowers;
    Vector<WallPlan>  mWalls;
    Vector<TowerPlan> mHouses;
    Vector<Vec3F>     mTops;   // Free spots on tops of towers and walkways, for barrels
    Vector<Vec3F>     mFloors; // Spots on the floors inside, for chests
    bool              mModern = false; // The barrier counts all its pieces against its budget
    bool              mTallFrame = false; // A frame of many storeys: stiffer and lighter
    bool              mOwnExplosives = false; // The layout has put the bombs of the plan in itself
    bool              mOwnChests = false;     // ... and its chests
    Vector<Vec3F>     mColumnTops;     // Tops of the columns of the storey below and their pieces
    Vector<int>       mColumnTopPieces;

    std::map<int, Vector<int>> mJointMemory; // Joints of the previous course of every face
    int mNextFaceKey = 0;

private:
    UInt  Next();
    int   Range(int from, int to);
    float Unit();
    bool  Chance(float probability);
    int   Height(int courses) const;
    Top   PickTop(bool keep);

    void BuildStage(int seed, int index); // Layout and sizes are drawn before heights: a budget shrink keeps them

    void LayoutKeep(int archetype);
    void LayoutFortress();         // Two corner towers, a gate wall with a walkway between them and a keep behind
    void LayoutCitadel();          // A stepped keep flanked by two turrets, a low bailey wall in front
    void LayoutSpires();           // Two tall slim towers joined by a bridge wall over a wide arch, a small keep behind
    void LayoutRow();              // Three towers in a row joined by walls, the middle one tiered and the tallest
    void LayoutZiggurat();         // One massive stepped tower with small turrets at the front corners
    void LayoutHouse();            // One or two houses side by side
    void LayoutTower();            // A watchtower of one tier or a keep of two
    // A curtain wall with a gate, between two towers for a fort; a long one runs out of sight, only its middle breaks
    void LayoutWall(bool towers);

    void EmitTower(const TowerPlan& tower);
    void EmitHouse(const TowerPlan& house);      // Masonry walls round a frame under a roof
    void EmitPlankHouse(const TowerPlan& house); // Boards between four corner posts, a beam frame on top carries roof
    void EmitWall(WallPlan& wall);
    // Posts against the back of a wall and a rail under its top course; touching masonry is tied to them
    void EmitWallFrame(const WallPlan& wall);
    void EmitGate(const WallPlan& wall, int a0, int width, int height); // Two plank leaves, or an iron grating of bars
    // A fence of pointed boards on two rails and posts, a two-leaf gate in the middle; a long one runs out of sight
    void EmitPalisade();
    void EmitGlass(const Vector<Opening>& openings, int x0, int y0, int sx, int sy, float z0);
    void EmitExplosives(); // Crates are kept inside, the rest stand in front, on tops and on walkways
    // Crates inside houses and towers, side by side so one going off sets off the next; returns how many found room
    int StorePowder(int firstPiece, int count);
    // Chests of gold: high on tops, roofs and inner floors first, behind the barrier when nothing is free
    void EmitChests(int firstPiece);

    void LayoutModern();
    // Steel-frame storeys, glass on the front, concrete behind; a tall one is all glass, steps back, has a mast
    void EmitOffice(bool tall);
    void EmitStoreyFrame(float x0, float x1, float y0, float y1, float z, float height, int bays,
                         const Vector<int>& below, Vector<int>& slabs, bool glassSides, bool glassBack, int tint);
    void EmitRoofTop(float x0, float x1, float y0, float y1, float z, const Vector<int>& slabs, bool tall);
    void EmitFactory(); // A brick hall with paned windows, a sheet gate, stepped gables over corrugated roofs
    void EmitChimney(int x0, int y0, int size, int courses);
    // A masonry gable: every course one unit shorter at both ends
    void EmitSteppedGable(int a0, int a1, int c, float z, int face, int steps);
    // Two corrugated slopes from the eaves at x0 and x1; the ridge beam stands on two posts on the plate
    void EmitSheetRoof(float x0, float x1, float y0, float y1, float z, float rise, int plate, bool alongY);
    void EmitWaterTower(); // Four steel legs braced by struts and rods, a deck and a riveted tank under a cone roof
    void EmitHangar();     // Steel portal frames every bay, corrugated walls and roof, a shutter in the middle
    void EmitBridge();     // A steel truss between two brick piers, a plank deck on cross beams
    // Bonus-level piles stand by balance alone with bombs inside; a bomb going off lights its neighbours' fuses
    void EmitJenga();     // Bars three to a layer, each layer across the one below; some middle bars are bombs
    void EmitCards();     // Leaning pairs under flat cards, a pair fewer per row, weak nails; bombs in the low tents
    void EmitDominoes();  // A spiral in to the chests on a block in the middle; a bomb behind the first one starts it
    void EmitHenge();     // Standing stones with lintels, three trilithons round an altar; bombs at their feet
    void EmitRocket();    // Gas tanks on fins and a timber gantry with chests and bombs; a hit tank drives it off
    void EmitStack();     // Wooden crates stepped back to the top, powder crates and barrels hidden among them
    void EmitVillage();   // Plank huts along the horizon, a crate and a chest in each, barrels between carry the blast
    void EmitStilts();    // Plank huts on braced timber legs, a chest in each: a lost leg drops its hut
    void EmitWord();      // A stone wall with a word of wood and powder crates: fire runs along the letters
    void EmitDarts();     // A dart board with a fixed chest behind every scoring field; a field opens only its own
    void EmitBoulders();  // Boulders on a height behind a fort: a hook pulls one over the edge and it rolls down
    void EmitMystery();   // Big question crates spread wide: some hide a chest, the rest nothing or a bomb
    void EmitLaunch();     // Iron-sheet rockets before girder towers; a shot into the red button of a console fires one
    void EmitEiffel();     // A girder tower on four inward-leaning legs, three platforms with crates and chests, apart
    void EmitGreenhouse(); // A glass house on a white frame, tables with flower pots and chests inside
    void EmitGallery();    // A booth with three shelves of loose targets that hold coins: hit, one falls and pays
    void EmitBowling();    // Big skittles in a triangle with chests on their heads: the head pin hit, the rest follow
    void EmitTopple();     // Dominoes winding across the view, chests on every fourth; the starter faces the battery
    int  AddLoot(const Vec3F& base, int coins, float scale = 1.0f);
    // Raises what was built since the first piece and joint; what was fixed to the ground holds to the floor
    void Lift(int firstPiece, int firstJoint, float height, int floor);
    int  AddDynamite(const Vec3F& base, float angle);
    int  AddGasTank(const Vec3F& base, float radius, float height);
    int  AddPane(const Vec3F& center, const Vec3F& size, int style, float strength = 1.0f);
    // A corrugated sheet over four corners counter-clockwise from outside: segments from its lower edge to the upper
    int  AddSheet(const Vector<Vec3F>& corners, int segments, float thickness, int tint, Member* member = nullptr);
    Member AddMember(int material, const Vec3F& from, const Vec3F& to, float width, float height, float strength,
                     float segment, int tint, int style, const Vec3F& up = Vec3F(0.0f, 0.0f, 1.0f));
    int  MemberPiece(const Member& member, const Vec3F& point) const;
    void JoinMembers(const Member& a, const Member& b, const Vec3F& point, float strength);

    void EmitTube(int x0, int y0, int sx, int sy, float z0, int courses, const Vector<Opening>& openings,
                  bool plinth, bool cornice);
    void EmitCourse(bool alongX, int a0, int a1, int c, float z, int course, const Vector<Opening>& openings,
                    int face, int faceKey, int look);
    void EmitSegment(bool alongX, int from, int to, int c, float z, const Vector<int>& prevJoints, Vector<int>& joints,
                     int face, int look, int startLook, int endLook);
    // Splits a run into bricks of two and three units: of several random splits, the one least on the joints below
    Vector<int> ComposeRun(int length, int origin, const Vector<int>& prevJoints);

    // Stacks the storeys of the frame inside a tube; returns the top floor plate
    int  EmitFrame(int x0, int y0, int sx, int sy, float z0, int courses, int storey, int support);
    // Four posts, two beams and a plank floor; posts and beams are two halves that bend at the middle before they break
    int  EmitStorey(float ix0, float iy0, float ix1, float iy1, float z, float height, int support,
                    const Vector<Vec2F>* floor = nullptr);
    void EmitTop(const TowerPlan& tower, int x0, int y0, int sx, int sy, float z, int plate, bool tight);
    // A truss: eight rafters from the rim to a king post, tile sheets on them in two rows, a cap; hit, it comes apart
    void EmitRoof(bool cone, float cx, float cy, float halfX, float halfY, float z, int plate, bool flag, bool tight);
    void EmitHipRoof(float cx, float cy, float z, float apex, const Vector<Vec3F>& rims, const Vector<float>& eaves,
                     const Vector<Vec3F>& cap, int plate, bool flag);

    Ring MakeRing(const TowerPlan& plan) const;
    void EmitRingTower(const TowerPlan& tower);       // Tiers of polygonal masonry, each a unit narrower per side
    void EmitRingHouse(const TowerPlan& house);       // Polygonal masonry round a frame
    // Boards nailed from post to post, a post in every corner, a plank floor on the walls carrying the roof
    void EmitRingPlankHouse(const TowerPlan& house);
    // A door on the front side, windows on the storeys; a polygon of more sides gets fewer per side, jambs stay masonry
    Vector<RingOpening> MakeRingOpenings(const TowerPlan& tower, const Ring& ring, int courses, bool door);
    // One-unit courses: at each corner one side's course runs round it, the other ends square, alternating per course
    void EmitRing(const Ring& ring, float z0, int courses, const Vector<RingOpening>& openings,
                  bool plinth, bool cornice, Vector<RingStone>& stones);
    void EmitRingDoor(const Ring& ring, const RingOpening& door, int material);
    void EmitRingGlass(const Ring& ring, const Vector<RingOpening>& openings, float z0);
    // Storeys of a square frame as wide as fits, floors filling the ring; stones the posts and floors touch are tied
    int  EmitRingFrame(const Ring& ring, float z0, int courses, int storey, int support,
                       const Vector<RingStone>& stones);
    void EmitRingTop(const TowerPlan& tower, const Ring& ring, float z, int plate, const Vector<RingStone>& stones);
    // A pyramid with a hip rafter at every corner; a house's is half as steep as a tower's
    void EmitRingRoof(const Ring& ring, float z, int plate, bool flag, bool low);
    void EmitRingMerlons(const Ring& ring, float z); // Two on a long side, the corners stay open
    // A block on a side between the inner and outer apothems: a box, or a prism with the corner wedge at either end
    int  AddRingBlock(const Ring& ring, int side, float from, float to, bool wedgeStart, bool wedgeEnd, float inner,
                      float outer, float z, float height, float gap, CastlePieceDef::Kind kind, int material, int tint,
                      float strength);
    int  AddRingBrick(const Ring& ring, int side, float from, float to, bool wedgeStart, bool wedgeEnd, float z,
                      int look);
    int  AddFloor(const Vector<Vec2F>& outline, float z, float thickness, int tint, float strength);
    int  AddUpright(const Vector<Vec2F>& outline, float z, float height, CastlePieceDef::Kind kind, int material,
                    int tint, float strength); // A prism of the outline from above, standing on z
    // Ties stones a timber touches, every stone once and the ties of one timber no closer than the spacing
    void TieStones(const Vector<RingStone>& stones, std::vector<bool>& tied, int wood, float z0, float z1,
                   const Vec2F* post, float spacing);
    // A ridge on two posts, pairs of rafters from the eaves to the ridge, sheets lying on them
    void EmitGableRoof(float x0, float y0, float x1, float y1, float z, int plate, bool flag);
    void EmitMerlons(int x0, int y0, int sx, int sy, float z);
    void EmitMerlonRow(bool alongX, int a0, int a1, int c, float z, int face);
    void EmitFlag(float x, float y, float z, int support);
    // Softly welds masonry touching a timber to it: tied bricks hang on the frame, the walls between stay loose
    void EmitTies(int firstPiece);
    // Ties a piece to the pieces it touches, the most touching first
    void TieToNeighbours(int piece, int ties, float strength);

    Vector<Opening> MakeOpenings(const TowerPlan& tower, int x0, int y0, int sx, int sy, int courses, bool door);

    int  AddPiece(CastlePieceDef::Kind kind, int material, const Vec3F& center, const Vec3F& size, int tint,
                  float strength = 1.0f);
    int  AddPrism(CastlePieceDef::Kind kind, int material, const Vec3F& origin, const Vector<Vec3F>& points, int tint,
                  float strength);
    // A thin plate lying on the corners, counter-clockwise from outside: origin in the middle of its outer face
    int  AddSlab(CastlePieceDef::Kind kind, int material, const Vector<Vec3F>& corners, float thickness, int tint,
                 float strength);
    Beam AddBeam(int material, const Vec3F& from, const Vec3F& to, float width, float height, float strength,
                 bool bendable, int tint = 0, const Vec3F& up = Vec3F(0.0f, 0.0f, 1.0f));
    int  BeamPiece(const Beam& beam, const Vec3F& point) const;
    int  AddBrick(bool alongX, float from, float to, float c, float z, int face, int look);
    // Every brick stands out by its own bit; base, top band, corners and opening frames stand out together
    void SetRelief(int brick, int look);
    int  AddBarrel(const Vec3F& base, bool crate);
    void AddJoint(int pieceA, int pieceB, const Vec3F& anchor, float strength,
                  CastleJointDef::Kind kind = CastleJointDef::Kind::Weld);
    bool Overlaps(const Vec3F& center, const Vec3F& size, int firstPiece = 0) const;
    void PieceBounds(const CastlePieceDef& piece, Vec3F& min, Vec3F& max) const;
    // Centers the barrier across and puts its back at backY
    void PlaceStage(int index, int firstPiece, int firstJoint, int firstFlag, float backY);
    // Pieces outside the part to break stand fixed; returns the masonry and boards left to break
    int  MarkFixed(int firstPiece);

    // Places structures by role from the outer line back to the main; the inside is built first, side walls last
    void BuildSite(int seed, Vector<StagePlan>& plans);
    Built BuildPart(int seed, int index, const StagePlan& plan, int twinOf = -1);
    void Measure(Built& built) const;
    void Turn(Built& built, int quarters); // Counter-clockwise from above, about the middle of the part to break
    void Move(Built& built, const Vec3F& offset);
    void PlaceAt(Built& built, float centerX, float frontY, float rise);
    // A stage spans its structures, not the framing walls; a structure without a number is a stage of its own
    void AssignStages(const Vector<StagePlan>& plans);

    void Finish();
};
// --- META ---

PRE_ENUM_META(CastleArchitect::Layout);

PRE_ENUM_META(CastleArchitect::Role);

PRE_ENUM_META(CastleArchitect::Top);

PRE_ENUM_META(CastleArchitect::Footprint);
// --- END META ---
