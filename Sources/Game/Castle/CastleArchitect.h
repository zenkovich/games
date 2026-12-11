#pragma once

#include "Castle/CastleBlueprint.h"

#include <map>

// Procedural castle generator. A level is a site of structures - houses, towers, palisades, walls, forts and
// keeps, and later factories, water towers, hangars, offices and skyscrapers - each built on a grid of units (one
// unit is half a brick). The structures of a site are placed by their roles, in depth from the player: the outer
// line with its gate and flanking towers, watchtowers inside, rows of buildings round the yard, an inner wall and
// the main building at the back; walls round the sides frame it. Without roles they stand one behind another.
// Masonry is laid course by course with broken joints and relief, timber frames stand inside and are tied to
// the masonry, beams are made of two halves that bend before they snap, roofs are rafters with tile sheets
// on them, windows get glass, gates get iron, powder barrels stand around. Steel members are chains of
// segments on plastic joints, curtain walls are panes of glass between them. Deterministic for a seed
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

    enum class Layout { House, Tower, Palisade, Wall, Fort, Keep, Office, Skyscraper, Factory, WaterTower, Hangar, Bridge,
                        Jenga, Cards, Dominoes, Henge, Rocket, Stack, Village, Stilts, Word, Darts, Boulders, Mystery,
                        Launch, Eiffel, Greenhouse, Gallery, Bowling, Topple };

    // Where a structure stands on the site. Front: outposts before the outer line; Outer: the outer line across the
    // site, split by a Gate in its middle; Flank: towers at its ends, in pairs; Watch: towers inside its corners;
    // Row: buildings in rows on both sides of the road to the main building; Aside: buildings along the inner sides
    // facing the yard; Inner and InnerFlank: the inner line before the main building; Main: the main building at the
    // back; Enclosure: walls that only frame the site, the left, the right and the back one; InnerEnclosure: the same
    // round the inner line and the main building. A bridge among the outposts spans the road over the river before the
    // line, the other outposts stand at its far end on both sides of the road
    enum class Role { Free, Front, Outer, Gate, Flank, Watch, Row, Aside, Inner, InnerFlank, Main, Enclosure, InnerEnclosure };
    static const int rolesCount = 13;
    enum class Top { Battlements, Overhang, Cone, Pyramid, Gable, Flat, Sawtooth };

    // Plan of the towers and houses: a rectangle, or a regular polygon with a flat side to the front - a hexagon, an
    // octagon, a drum of ten or twelve sides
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
        int    span = 0;        // Units of a barrier running across the whole field; its middle width units are to break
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

    // A regular polygon: side 0 faces the front (-Y), the sides go counter-clockwise seen from above; corner k is
    // between the sides k and k + 1. Along a side is measured from its middle towards its corner
    struct Ring
    {
        Vec2F center;
        int   sides = 6;
        float apothem = 3.0f; // Of the outer face

        float Slope() const;                                      // Along per apothem from the middle of a side to its corner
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

    void BuildStage(int seed, int index);

    void LayoutKeep(int archetype);
    void LayoutFortress();
    void LayoutCitadel();
    void LayoutSpires();
    void LayoutRow();
    void LayoutZiggurat();
    void LayoutHouse();
    void LayoutTower();
    void LayoutWall(bool towers);

    void EmitTower(const TowerPlan& tower);
    void EmitHouse(const TowerPlan& house);
    void EmitPlankHouse(const TowerPlan& house);
    void EmitWall(WallPlan& wall);
    void EmitWallFrame(const WallPlan& wall);
    void EmitGate(const WallPlan& wall, int a0, int width, int height);
    void EmitPalisade();
    void EmitGlass(const Vector<Opening>& openings, int x0, int y0, int sx, int sy, float z0);
    void EmitExplosives();
    int StorePowder(int firstPiece, int count);
    void EmitChests(int firstPiece);

    void LayoutModern();
    void EmitOffice(bool tall);
    void EmitStoreyFrame(float x0, float x1, float y0, float y1, float z, float height, int bays, const Vector<int>& below,
                         Vector<int>& slabs, bool glassSides, bool glassBack, int tint);
    void EmitRoofTop(float x0, float x1, float y0, float y1, float z, const Vector<int>& slabs, bool tall);
    void EmitFactory();
    void EmitChimney(int x0, int y0, int size, int courses);
    void EmitSteppedGable(int a0, int a1, int c, float z, int face, int steps);
    void EmitSheetRoof(float x0, float x1, float y0, float y1, float z, float rise, int plate, bool alongY);
    void EmitWaterTower();
    void EmitHangar();
    void EmitBridge();
    void EmitJenga();
    void EmitCards();
    void EmitDominoes();
    void EmitHenge();
    void EmitRocket();
    void EmitStack();
    void EmitVillage();
    void EmitStilts();
    void EmitWord();
    void EmitDarts();
    void EmitBoulders();
    void EmitMystery();
    void EmitLaunch();
    void EmitEiffel();
    void EmitGreenhouse();
    void EmitGallery();
    void EmitBowling();
    void EmitTopple();
    int  AddLoot(const Vec3F& base, int coins, float scale = 1.0f);
    void Lift(int firstPiece, int firstJoint, float height, int floor);
    int  AddDynamite(const Vec3F& base, float angle);
    int  AddGasTank(const Vec3F& base, float radius, float height);
    int  AddPane(const Vec3F& center, const Vec3F& size, int style, float strength = 1.0f);
    int  AddSheet(const Vector<Vec3F>& corners, int segments, float thickness, int tint, Member* member = nullptr);
    Member AddMember(int material, const Vec3F& from, const Vec3F& to, float width, float height, float strength, float segment,
                     int tint, int style, const Vec3F& up = Vec3F(0.0f, 0.0f, 1.0f));
    int  MemberPiece(const Member& member, const Vec3F& point) const;
    void JoinMembers(const Member& a, const Member& b, const Vec3F& point, float strength);

    void EmitTube(int x0, int y0, int sx, int sy, float z0, int courses, const Vector<Opening>& openings,
                  bool plinth, bool cornice);
    void EmitCourse(bool alongX, int a0, int a1, int c, float z, int course, const Vector<Opening>& openings,
                    int face, int faceKey, int look);
    void EmitSegment(bool alongX, int from, int to, int c, float z, const Vector<int>& prevJoints, Vector<int>& joints,
                     int face, int look, int startLook, int endLook);
    Vector<int> ComposeRun(int length, int origin, const Vector<int>& prevJoints);

    int  EmitFrame(int x0, int y0, int sx, int sy, float z0, int courses, int storey, int support);
    int  EmitStorey(float ix0, float iy0, float ix1, float iy1, float z, float height, int support,
                    const Vector<Vec2F>* floor = nullptr);
    void EmitTop(const TowerPlan& tower, int x0, int y0, int sx, int sy, float z, int plate, bool tight);
    void EmitRoof(bool cone, float cx, float cy, float halfX, float halfY, float z, int plate, bool flag, bool tight);
    void EmitHipRoof(float cx, float cy, float z, float apex, const Vector<Vec3F>& rims, const Vector<float>& eaves,
                     const Vector<Vec3F>& cap, int plate, bool flag);

    Ring MakeRing(const TowerPlan& plan) const;
    void EmitRingTower(const TowerPlan& tower);
    void EmitRingHouse(const TowerPlan& house);
    void EmitRingPlankHouse(const TowerPlan& house);
    Vector<RingOpening> MakeRingOpenings(const TowerPlan& tower, const Ring& ring, int courses, bool door);
    void EmitRing(const Ring& ring, float z0, int courses, const Vector<RingOpening>& openings, bool plinth, bool cornice,
                  Vector<RingStone>& stones);
    void EmitRingDoor(const Ring& ring, const RingOpening& door, int material);
    void EmitRingGlass(const Ring& ring, const Vector<RingOpening>& openings, float z0);
    int  EmitRingFrame(const Ring& ring, float z0, int courses, int storey, int support, const Vector<RingStone>& stones);
    void EmitRingTop(const TowerPlan& tower, const Ring& ring, float z, int plate, const Vector<RingStone>& stones);
    void EmitRingRoof(const Ring& ring, float z, int plate, bool flag, bool low);
    void EmitRingMerlons(const Ring& ring, float z);
    int  AddRingBlock(const Ring& ring, int side, float from, float to, bool wedgeStart, bool wedgeEnd, float inner,
                      float outer, float z, float height, float gap, CastlePieceDef::Kind kind, int material, int tint,
                      float strength);
    int  AddRingBrick(const Ring& ring, int side, float from, float to, bool wedgeStart, bool wedgeEnd, float z, int look);
    int  AddFloor(const Vector<Vec2F>& outline, float z, float thickness, int tint, float strength);
    int  AddUpright(const Vector<Vec2F>& outline, float z, float height, CastlePieceDef::Kind kind, int material, int tint,
                    float strength);
    void TieStones(const Vector<RingStone>& stones, std::vector<bool>& tied, int wood, float z0, float z1, const Vec2F* post,
                   float spacing);
    void EmitGableRoof(float x0, float y0, float x1, float y1, float z, int plate, bool flag);
    void EmitMerlons(int x0, int y0, int sx, int sy, float z);
    void EmitMerlonRow(bool alongX, int a0, int a1, int c, float z, int face);
    void EmitFlag(float x, float y, float z, int support);
    void EmitTies(int firstPiece);
    void TieToNeighbours(int piece, int ties, float strength);

    Vector<Opening> MakeOpenings(const TowerPlan& tower, int x0, int y0, int sx, int sy, int courses, bool door);

    int  AddPiece(CastlePieceDef::Kind kind, int material, const Vec3F& center, const Vec3F& size, int tint,
                  float strength = 1.0f);
    int  AddPrism(CastlePieceDef::Kind kind, int material, const Vec3F& origin, const Vector<Vec3F>& points, int tint,
                  float strength);
    int  AddSlab(CastlePieceDef::Kind kind, int material, const Vector<Vec3F>& corners, float thickness, int tint,
                 float strength);
    Beam AddBeam(int material, const Vec3F& from, const Vec3F& to, float width, float height, float strength,
                 bool bendable, int tint = 0, const Vec3F& up = Vec3F(0.0f, 0.0f, 1.0f));
    int  BeamPiece(const Beam& beam, const Vec3F& point) const;
    int  AddBrick(bool alongX, float from, float to, float c, float z, int face, int look);
    void SetRelief(int brick, int look);
    int  AddBarrel(const Vec3F& base, bool crate);
    void AddJoint(int pieceA, int pieceB, const Vec3F& anchor, float strength,
                  CastleJointDef::Kind kind = CastleJointDef::Kind::Weld);
    bool Overlaps(const Vec3F& center, const Vec3F& size, int firstPiece = 0) const;
    void PieceBounds(const CastlePieceDef& piece, Vec3F& min, Vec3F& max) const;
    void PlaceStage(int index, int firstPiece, int firstJoint, int firstFlag, float backY);
    int  MarkFixed(int firstPiece);

    void BuildSite(int seed, Vector<StagePlan>& plans);
    Built BuildPart(int seed, int index, const StagePlan& plan, int twinOf = -1);
    void Measure(Built& built) const;
    void Turn(Built& built, int quarters);
    void Move(Built& built, const Vec3F& offset);
    void PlaceAt(Built& built, float centerX, float frontY, float rise);
    void AssignStages(const Vector<StagePlan>& plans);

    void Finish();
};
// --- META ---

PRE_ENUM_META(CastleArchitect::Layout);

PRE_ENUM_META(CastleArchitect::Role);

PRE_ENUM_META(CastleArchitect::Top);

PRE_ENUM_META(CastleArchitect::Footprint);
// --- END META ---
