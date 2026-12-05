#pragma once

#include "Castle/CastleBlueprint.h"

#include <map>

// Procedural castle generator. Works on a grid of units (one unit is half a brick): picks a layout
// archetype, sizes its towers and walls, cuts windows and gates, lays the masonry course by course
// with broken joints, then builds the timber frame inside and the tops. Deterministic for a seed
class CastleArchitect
{
public:
    struct Settings
    {
        float unit = 50.0f;      // World size of the grid unit
        int   brickBudget = 420; // Upper bound of masonry pieces; heights shrink until it fits
        int   baseWidth = 16;    // Castle width in units at level 1
        int   maxWidth = 22;     // Castle width cap
        int   archetype = -1;    // Forces a layout, -1 picks by seed
        int   themes = 4;        // Number of color themes to pick from
    };

    static const int archetypesCount = 5;

    enum class Top { Battlements, Overhang, Cone, Pyramid };

public:
    CastleBlueprint Build(int seed, int level, const Settings& settings);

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
        int  side = 1;       // Where the walkway hangs: +1 behind, -1 in front
        bool walkway = false;
        int  gateWidth = 0;
        int  gateHeight = 0;
        bool gateDoors = true;
    };

private:
    UInt     mRandomState = 1;
    Settings mSettings;

    CastleBlueprint* mOut = nullptr;

    int   mLevel = 1;
    int   mWidth = 16;
    float mHeightScale = 1.0f;

    Vector<TowerPlan> mTowers;
    Vector<WallPlan>  mWalls;

    std::map<int, Vector<int>> mJointMemory; // Joints of the previous course of every face
    int mNextFaceKey = 0;

private:
    UInt  Next();
    int   Range(int from, int to);
    float Unit();
    bool  Chance(float probability);
    int   Height(int courses) const;
    Top   PickTop(bool keep);

    void LayoutFortress();
    void LayoutCitadel();
    void LayoutSpires();
    void LayoutRow();
    void LayoutZiggurat();

    void EmitTower(const TowerPlan& tower);
    void EmitWall(const WallPlan& wall);

    void EmitTube(int x0, int y0, int sx, int sy, float z0, int courses, const Vector<Opening>& openings);
    void EmitCourse(bool alongX, int a0, int a1, int c, float z, int course, const Vector<Opening>& openings,
                    int face, int faceKey);
    void EmitSegment(bool alongX, int from, int to, int c, float z, const Vector<int>& prevJoints, Vector<int>& joints);
    Vector<int> ComposeRun(int length, int origin, const Vector<int>& prevJoints);

    int  EmitFrame(int x0, int y0, int sx, int sy, float z0, int courses, int storey, int support);
    int  EmitStorey(float ix0, float iy0, float ix1, float iy1, float z, float height, int support);
    void EmitTop(const TowerPlan& tower, int x0, int y0, int sx, int sy, float z, int plate, bool tight);
    void EmitMerlons(int x0, int y0, int sx, int sy, float z);
    void EmitMerlonRow(bool alongX, int a0, int a1, int c, float z);
    void EmitFlag(float x, float y, float z, int support);

    Vector<Opening> MakeOpenings(const TowerPlan& tower, int x0, int y0, int sx, int sy, int courses, bool door);

    int AddPiece(CastlePieceDef::Kind kind, const Vec3F& center, const Vec3F& size, int tint, float strength = 1.0f);
    int AddBrick(bool alongX, float from, float to, float c, float z);
    void AddJoint(int pieceA, int pieceB, const Vec3F& anchor, float strength);

    void Finish();
};
// --- META ---

PRE_ENUM_META(CastleArchitect::Top);
// --- END META ---
