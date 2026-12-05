#pragma once

#include "Castle/CastleBlueprint.h"

#include <map>

// Procedural castle generator. A level is a row of barriers - a house, a tower, a palisade, a wall, a
// fort or a castle - each built on a grid of units (one unit is half a brick) and placed one behind
// another, the castle itself the last. Masonry is laid course by course with broken joints and relief,
// timber frames stand inside and are tied to the masonry, beams are made of two halves that bend before
// they snap, roofs are rafters with tile sheets on them, windows get glass, gates get iron, powder
// barrels stand around. Deterministic for a seed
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

    enum class Layout { House, Tower, Palisade, Wall, Fort, Keep };
    enum class Top { Battlements, Overhang, Cone, Pyramid, Gable };

    struct StagePlan
    {
        Layout layout = Layout::Keep;
        int    archetype = -1;  // Layout of a keep: 0 fortress, 1 citadel, 2 spires, 3 row, 4 ziggurat; -1 by seed
        int    width = 16;      // Units
        float  height = 1.0f;   // Scale of the heights
        int    wall = CastleMaterials::Stone;
        int    roof = -1;       // Top of the towers and houses as Top; -1 by seed
        float  glass = 0.5f;    // Chance of glass in a window
        float  iron = 0.0f;     // Chance of iron bands, bars and gates
        int    barrels = 0;
        int    crates = 0;
        int    gap = 9;         // Units of free ground before the next barrier
        int    budget = 420;    // Upper bound of masonry pieces; heights shrink until it fits
        int    span = 0;        // Units of a barrier running across the whole field; its middle width units are to break
        float  rise = 0.0f;     // Units the ground under the barrier stands above the field
        float  shift = 0.0f;    // Units the barrier stands aside of the line of fire
    };

    static const int archetypesCount = 5;

public:
    CastleBlueprint Build(int seed, const Vector<StagePlan>& stages, const Settings& settings);

    // The plan of a level when the game gives none: barriers get more and harder with the level
    static Vector<StagePlan> DefaultPlan(int level, int seed);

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

private:
    UInt     mRandomState = 1;
    Settings mSettings;
    StagePlan mPlan;

    CastleBlueprint* mOut = nullptr;

    int   mStage = 0;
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
    Vector<Vec3F>     mTops; // Free spots on tops of towers and walkways, for barrels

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

    void EmitTube(int x0, int y0, int sx, int sy, float z0, int courses, const Vector<Opening>& openings,
                  bool plinth, bool cornice);
    void EmitCourse(bool alongX, int a0, int a1, int c, float z, int course, const Vector<Opening>& openings,
                    int face, int faceKey, int look);
    void EmitSegment(bool alongX, int from, int to, int c, float z, const Vector<int>& prevJoints, Vector<int>& joints,
                     int face, int look, int startLook, int endLook);
    Vector<int> ComposeRun(int length, int origin, const Vector<int>& prevJoints);

    int  EmitFrame(int x0, int y0, int sx, int sy, float z0, int courses, int storey, int support);
    int  EmitStorey(float ix0, float iy0, float ix1, float iy1, float z, float height, int support);
    void EmitTop(const TowerPlan& tower, int x0, int y0, int sx, int sy, float z, int plate, bool tight);
    void EmitRoof(bool cone, float cx, float cy, float halfX, float halfY, float z, int plate, bool flag, bool tight);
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
    int  AddBarrel(const Vec3F& base, bool crate);
    void AddJoint(int pieceA, int pieceB, const Vec3F& anchor, float strength,
                  CastleJointDef::Kind kind = CastleJointDef::Kind::Weld);
    bool Overlaps(const Vec3F& center, const Vec3F& size, int firstPiece = 0) const;
    void PieceBounds(const CastlePieceDef& piece, Vec3F& min, Vec3F& max) const;
    void PlaceStage(int index, int firstPiece, int firstJoint, int firstFlag, float backY);
    int  MarkFixed(int firstPiece);

    void Finish();
};
// --- META ---

PRE_ENUM_META(CastleArchitect::Layout);

PRE_ENUM_META(CastleArchitect::Top);
// --- END META ---
