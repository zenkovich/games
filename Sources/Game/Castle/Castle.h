#pragma once

#include "box3d/box3d.h"
#include "o2/Assets/Types/ActorAsset.h"
#include "o2/Assets/Types/ImageAsset.h"
#include "o2/Render/Meshes/Mesh.h"
#include "o2/Scene/Component.h"
#include "o2/Utils/Math/Color.h"
#include "o2/Utils/System/Time/Timer.h"

#include "Castle/CastleBlueprint.h"
#include "Castle/CastleGeometry.h"
#include "Castle/FlagCloth.h"

#include <vector>

using namespace o2;

// Colors of one castle look; the generator picks a theme by seed
class CastleTheme: public ISerializable
{
public:
    Color4 stoneLight = Color4(196, 190, 178, 255); // Lightest brick shade @SERIALIZABLE
    Color4 stoneDark = Color4(150, 146, 142, 255);  // Darkest brick shade @SERIALIZABLE
    Color4 roof = Color4(204, 62, 52, 255);         // Roofs @SERIALIZABLE
    Color4 flag = Color4(226, 52, 52, 255);         // Flag cloth @SERIALIZABLE

    bool operator==(const CastleTheme& other) const;

    SERIALIZABLE(CastleTheme);
};

// The enemy castle: generates a blueprint by seed and level and builds it - a timber frame welded with
// breakable joints, masonry stacked around it and tied to it here and there, roofs of loose slabs,
// cloth flags. Pieces take damage from impacts and explosions and break into short-lived debris.
//
// The pieces are not actors. Each is a body of the Box3D world made directly, and all of them are drawn
// by this component in a few meshes it keeps in world space: a castle of six hundred pieces costs the
// scene one component, and breaking a piece changes nothing in the scene tree
class Castle: public Component
{
public:
    int  seed = 1;               // Seed of the castle built on start @SERIALIZABLE @EDITOR_PROPERTY
    int  level = 1;              // Level of the castle built on start; castles grow with it @SERIALIZABLE @EDITOR_PROPERTY
    bool generateOnStart = true; // Builds a castle when the scene starts @SERIALIZABLE @EDITOR_PROPERTY
    int  forcedArchetype = -1;   // Layout to build: 0 fortress, 1 citadel, 2 spires, 3 row, 4 ziggurat; -1 by seed @SERIALIZABLE @EDITOR_PROPERTY

    float unit = 50.0f;         // Grid unit of the generator, half a brick long @SERIALIZABLE @EDITOR_PROPERTY
    int   brickBudget = 380;    // Masonry pieces limit at level 1 @SERIALIZABLE @EDITOR_PROPERTY
    int   budgetPerLevel = 10;  // Masonry pieces added to the limit with each level @SERIALIZABLE @EDITOR_PROPERTY
    int   maxBrickBudget = 460; // Masonry pieces limit cap @SERIALIZABLE @EDITOR_PROPERTY
    int   baseWidth = 16;       // Castle width at level 1, grid units @SERIALIZABLE @EDITOR_PROPERTY
    int   maxWidth = 22;        // Castle width cap, grid units @SERIALIZABLE @EDITOR_PROPERTY
    float tieSpacing = 2.9f;    // Grid units between the ties of masonry to one timber; 0 leaves the masonry loose @SERIALIZABLE @EDITOR_PROPERTY
    float reliefScale = 1.0f;   // How far bricks stand out of the walls, 1 is the generator's own @SERIALIZABLE @EDITOR_PROPERTY

    float stoneDensity = 2.0f;  // @SERIALIZABLE @EDITOR_PROPERTY
    float woodDensity = 0.7f;   // @SERIALIZABLE @EDITOR_PROPERTY
    float roofDensity = 1.5f;   // @SERIALIZABLE @EDITOR_PROPERTY
    float friction = 0.8f;      // Friction of every castle piece @SERIALIZABLE @EDITOR_PROPERTY
    bool  startAsleep = true;   // Bodies wait asleep until something hits them @SERIALIZABLE @EDITOR_PROPERTY
    float sleepSpeed = 0.15f;   // Bodies slower than this fall asleep, meters per second @SERIALIZABLE @EDITOR_PROPERTY
    int   settleSteps = 0;      // Physics steps a fresh castle sits down on its contacts for before it is shown @SERIALIZABLE @EDITOR_PROPERTY
    float substepRate = 240.0f; // Physics sub-steps per second kept at any frame rate; 0 leaves the project setting @SERIALIZABLE @EDITOR_PROPERTY

    float brickStrength = 6.0f; // Impact a two unit brick takes before it breaks @SERIALIZABLE @EDITOR_PROPERTY
    float woodStrength = 5.0f;  // Impact a post takes before it breaks @SERIALIZABLE @EDITOR_PROPERTY
    float roofStrength = 12.0f; // Impact a roof slab takes before it breaks: strong, so a hit tears the roof apart into slabs @SERIALIZABLE @EDITOR_PROPERTY
    float minImpact = 1.2f;     // Impacts weaker than this do no damage @SERIALIZABLE @EDITOR_PROPERTY
    float crackShare = 0.45f;   // Share of its strength a piece loses before it darkens @SERIALIZABLE @EDITOR_PROPERTY

    float jointBreakForce = 40.0f;  // Force that tears a frame joint of strength 1 @SERIALIZABLE @EDITOR_PROPERTY
    float jointBreakTorque = 25.0f; // Torque that tears a frame joint of strength 1 @SERIALIZABLE @EDITOR_PROPERTY
    float tieBreakForce = 24.0f;    // Force that tears a tie of masonry to timber @SERIALIZABLE @EDITOR_PROPERTY
    float tieBreakTorque = 14.0f;   // Torque that tears a tie @SERIALIZABLE @EDITOR_PROPERTY
    float tieHertz = 12.0f;         // Stiffness of a tie: the lower, the further the masonry sags before the tie tears @SERIALIZABLE @EDITOR_PROPERTY
    float tieDamping = 2.0f;        // Damping ratio of a tie: above 1 the masonry creeps instead of swinging @SERIALIZABLE @EDITOR_PROPERTY

    float displacedDistance = 75.0f; // A piece moved further than this from its place counts as destroyed @SERIALIZABLE @EDITOR_PROPERTY

    int   maxDebris = 56;           // Debris bodies alive at once @SERIALIZABLE @EDITOR_PROPERTY
    float debrisLifetime = 2.6f;    // Seconds a debris chunk lives @SERIALIZABLE @EDITOR_PROPERTY
    int   debrisPerFrame = 12;      // Debris bodies spawned in one frame at most @SERIALIZABLE @EDITOR_PROPERTY
    int   breakEffectsPerFrame = 3; // Break effects played in one frame at most @SERIALIZABLE @EDITOR_PROPERTY

    Vector<CastleTheme> themes; // Looks the generator picks from @SERIALIZABLE @EDITOR_PROPERTY

    Color4 timberColor = Color4(126, 84, 48, 255);  // Posts and beams @SERIALIZABLE @EDITOR_PROPERTY
    Color4 planksColor = Color4(184, 134, 82, 255); // Floors and decks @SERIALIZABLE @EDITOR_PROPERTY
    Color4 lintelColor = Color4(150, 102, 58, 255); // Lintels over openings @SERIALIZABLE @EDITOR_PROPERTY
    Color4 doorColor = Color4(110, 70, 42, 255);    // Door leaves @SERIALIZABLE @EDITOR_PROPERTY
    Color4 poleColor = Color4(230, 190, 80, 255);   // Flag poles @SERIALIZABLE @EDITOR_PROPERTY

    AssetRef<ImageAsset> texture; // Strip of four tiles side by side: stone, wood, roof, cloth; tinted by the colors @SERIALIZABLE @EDITOR_PROPERTY
    float tileMargin = 0.03f;     // Part of a tile left unused at its edges against bleeding of the neighbours @SERIALIZABLE @EDITOR_PROPERTY
    float brickRim = 5.0f;        // Width of the darker rim of a brick face, world units @SERIALIZABLE @EDITOR_PROPERTY
    float brickRimShade = 0.74f;  // Brightness of that rim @SERIALIZABLE @EDITOR_PROPERTY
    float brickRimLean = 0.45f;   // How far the normals of the rim lean out: shades every brick as a pillow @SERIALIZABLE @EDITOR_PROPERTY
    float shadeJitter = 0.05f;    // Random brightness difference between bricks of one shade @SERIALIZABLE @EDITOR_PROPERTY
    float roofTileSize = 230.0f;  // World size the roof tile covers on a slope @SERIALIZABLE @EDITOR_PROPERTY
    float drawMargin = 600.0f;    // How far around the castle its pieces are counted as its drawing bounds @SERIALIZABLE @EDITOR_PROPERTY
    float shadowMargin = 500.0f;  // How far around the castle the shadows are kept sharp @SERIALIZABLE @EDITOR_PROPERTY

    Vec3F windDirection = Vec3F(1.0f, 0.3f, 0.0f); // Where the flags fly @SERIALIZABLE @EDITOR_PROPERTY
    float windStrength = 900.0f;  // Pull of the wind on the cloth @SERIALIZABLE @EDITOR_PROPERTY
    float windGusts = 0.35f;      // Share of the wind that comes and goes @SERIALIZABLE @EDITOR_PROPERTY
    float windFlutter = 1400.0f;  // Strength of the ripples of the cloth @SERIALIZABLE @EDITOR_PROPERTY
    float clothGravity = 500.0f;  // Pull down on the cloth @SERIALIZABLE @EDITOR_PROPERTY
    float looseClothTime = 5.0f;  // Seconds a flag that lost its pole stays @SERIALIZABLE @EDITOR_PROPERTY

    AssetRef<ActorAsset> stoneBreakEffect; // Played where a brick breaks @SERIALIZABLE @EDITOR_PROPERTY
    AssetRef<ActorAsset> woodBreakEffect;  // Played where a timber breaks @SERIALIZABLE @EDITOR_PROPERTY

    bool logStats = false; // Logs frame times, physics and drawing costs every few seconds @SERIALIZABLE @EDITOR_PROPERTY

    int   sweepCastles = 0;        // Stability check: builds this many castles one after another and logs how each stands; 0 is off @SERIALIZABLE @EDITOR_PROPERTY
    int   sweepFirstSeed = 1;      // Seed of the first castle of the check @SERIALIZABLE @EDITOR_PROPERTY
    int   sweepMaxLevel = 9;       // Levels of the check go from 1 to this, by turns @SERIALIZABLE @EDITOR_PROPERTY
    float sweepSeconds = 5.0f;     // Simulated time each castle of the check stands awake @SERIALIZABLE @EDITOR_PROPERTY
    float sweepStep = 0.016667f;   // Physics step of the check, seconds @SERIALIZABLE @EDITOR_PROPERTY
    int   sweepSubsteps = 4;       // Sub-steps of that step @SERIALIZABLE @EDITOR_PROPERTY
    int   sweepStepsPerFrame = 12; // Steps of the check done in one frame @SERIALIZABLE @EDITOR_PROPERTY

public:
    Castle();

    // Builds a new castle from the seed and level, replacing the current one @SCRIPTABLE
    void Generate(int newSeed, int newLevel);

    // Removes the castle @SCRIPTABLE
    void Clear();

    // Returns the destroyed share of the castle, 0..1 @SCRIPTABLE
    float GetDestruction() const;

    // Returns the number of pieces the castle was built of @SCRIPTABLE
    int GetPiecesCount() const;

    // Returns how many bodies of the physics world are awake now @SCRIPTABLE
    int GetAwakeBodies() const;

    // Returns the name of the layout the castle was built by @SCRIPTABLE
    String GetArchetype() const;

    // Returns the castle width, world units @SCRIPTABLE
    float GetWidth() const;

    // Returns the castle height, world units @SCRIPTABLE
    float GetHeight() const;

    // Returns the castle depth, world units @SCRIPTABLE
    float GetDepth() const;

    // Returns true while the stability check runs @SCRIPTABLE
    bool IsSweeping() const;

    // Returns the index of the piece the physics body belongs to, -1 when it is not a castle piece
    int FindPiece(b3BodyId body) const;

    // Breaks the piece at once, whatever strength it has left
    void BreakPiece(int index);

    // Damages every piece around the center and pushes the rest away; all in world units
    void Explode(const Vec3F& center, float radius, float damage, float impulse);

    // Pushes the bodies around the center away without damaging them
    void Push(const Vec3F& center, float radius, float impulse);

    // Returns 3D render category
    SceneDrawableCategory GetSceneDrawableCategory() const override;

    // Returns the space the pieces may fly in: the castle is never culled
    bool Get3DDrawableBounds(AABB& bounds) override;

    SERIALIZABLE(Castle);
    CLONEABLE_REF(Castle);

private:
    struct Piece
    {
        b3BodyId body = {};
        CastlePieceDef::Kind kind = CastlePieceDef::Kind::Brick;
        Vec3F    home;         // Where the body stood when built, world space
        Vec3F    center;       // Middle of the piece in the space of its body
        Vec3F    position;     // Middle of the piece in the world, as it was drawn last
        float    reach = 0.0f; // Half of its longest side
        float    strength = 1.0f;
        float    damage = 0.0f;
        float    weight = 1.0f;
        int      firstVertex = 0;
        int      vertexCount = 0;
        int      chunk = 0;
        int      tile = 0;
        Color4   color;
        bool     wood = false;
        bool     alive = false;
        bool     awake = false;
        bool     cracked = false;
        bool     counted = false;

        bool operator==(const Piece& other) const { return false; }
    };

    struct Joint
    {
        b3JointId id = {};
        bool      tie = false;
        bool      alive = false;

        bool operator==(const Joint& other) const { return false; }
    };

    // Pieces drawn by one mesh
    struct Chunk
    {
        Ref<Mesh> mesh;
        int       firstPiece = 0;
        int       piecesCount = 0;
        int       firstVertex = 0;

        bool operator==(const Chunk& other) const { return false; }
    };

    struct Debris
    {
        b3BodyId body = {};
        Vec3F    half;
        float    timeLeft = 0.0f;
        bool     active = false;

        std::vector<PieceVertex> vertices; // Its box painted as a chip of the piece it came from

        bool operator==(const Debris& other) const { return false; }
    };

    struct Flag
    {
        FlagCloth cloth;
        int       pole = -1;
        Vec3F     top; // Upper hoist corner in the space of the pole body

        bool operator==(const Flag& other) const { return false; }
    };

    // What the frames of one logging period cost
    struct Stats
    {
        int   frames = 0;
        float frameSum = 0.0f;
        float frameMax = 0.0f;
        float physicsSum = 0.0f;
        float physicsMax = 0.0f;
        float updateSum = 0.0f;
        float updateMax = 0.0f;
        float drawSum = 0.0f;
        float drawMax = 0.0f;
        int   contactsMax = 0;
        int   awakeMax = 0;
        int   movedMax = 0;
        int   hits = 0;
        int   breaks = 0;
        int   tornJoints = 0;
        int   debris = 0;
        int   drawCalls = 0;
    };

private:
    CastleBlueprint mBlueprint;

    Vector<Piece>  mPieces;
    Vector<Joint>  mJoints;
    Vector<Chunk>  mChunks;
    Vector<Debris> mDebris; // Pool of chips: bodies made once, switched on and off
    Vector<Flag>   mFlags;

    std::vector<PieceVertex> mVertices;    // Vertices of all pieces in the spaces of their bodies
    std::vector<int>         mBodyToPiece; // Box3D body index to piece index plus one

    Ref<Mesh> mDebrisMesh;
    Ref<Mesh> mClothMesh;
    std::vector<RectF> mTiles;  // Parts of the texture the tiles of the strip take
    int       mActiveDebris = 0;

    b3BodyId mAnchor = {};      // Static body the posts are welded to
    bool     mHasAnchor = false;

    Castle* mSelf = nullptr; // The component the runtime state belongs to; differs in a clone of it

    Vec3F mOrigin;
    float mTotalWeight = 0.0f;
    float mDestroyedWeight = 0.0f;
    float mTime = 0.0f;

    UInt64 mLastHitsSignature = 0;
    int    mDebrisThisFrame = 0;
    int    mEffectsThisFrame = 0;

    float  mStatsTimer = 0.0f;
    float  mDrawTime = 0.0f;
    Stats  mStats;
    Timer  mFrameTimer;

    int   mProjectSubsteps = 0; // Sub-steps of the project settings, given back when the castle goes

    int   mSweepIndex = -1;
    bool  mSweepBuilding = false;
    float mSweepTime = 0.0f;
    int   mSweepUnstable = 0;
    int   mTornJoints = 0;
    int   mTornTies = 0;

private:
    void OnStart() override;
    void OnUpdate(float dt) override;
    void OnFixedUpdate(float dt) override;
    void OnDraw() override;
    void OnRemoveFromScene() override;
    void Forget();

    void BuildPieces();
    void BuildPiece(int index, const CastlePieceDef& def, std::vector<UInt>& indexes);
    void BuildChunks(const std::vector<int>& firstIndexes, const std::vector<UInt>& indexes);
    void BuildJoints();
    void BuildFlags();
    void FillCloth();
    void Settle();

    Color4 PieceColor(const CastlePieceDef& def) const;
    float  PieceStrength(const CastlePieceDef& def) const;
    float  PieceDensity(const CastlePieceDef& def) const;
    int    PieceTile(const CastlePieceDef& def) const;
    RectF  TileRect(int tile) const;

    void SyncPieces();
    void WritePiece(Piece& piece, const b3WorldTransform& transform);
    void HidePiece(Piece& piece);
    void PaintPiece(Piece& piece, float brightness);

    void ProcessHits();
    void ProcessJoints();
    void DamagePiece(int index, float amount);
    void SpawnDebris(const Piece& piece, const Vec3F& velocity);
    int  TakeDebris();
    void UpdateDebris(float dt);
    void UpdateFlags(float dt);
    void CountDestroyed(Piece& piece);
    void UpdateStats(float frameTime, float updateTime);
    void UpdateSweep();
    void StartSweepCastle();
    void FinishSweepCastle();

    REF_COUNTERABLE_IMPL(Component);
};
// --- META ---

CLASS_BASES_META(CastleTheme)
{
    BASE_CLASS(ISerializable);
}
END_META;
CLASS_FIELDS_META(CastleTheme)
{
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(Color4(196, 190, 178, 255)).NAME(stoneLight);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(Color4(150, 146, 142, 255)).NAME(stoneDark);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(Color4(204, 62, 52, 255)).NAME(roof);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(Color4(226, 52, 52, 255)).NAME(flag);
}
END_META;
CLASS_METHODS_META(CastleTheme)
{
}
END_META;

CLASS_BASES_META(Castle)
{
    BASE_CLASS(Component);
}
END_META;
CLASS_FIELDS_META(Castle)
{
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(1).NAME(seed);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(1).NAME(level);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(true).NAME(generateOnStart);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(-1).NAME(forcedArchetype);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(50.0f).NAME(unit);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(380).NAME(brickBudget);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(10).NAME(budgetPerLevel);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(460).NAME(maxBrickBudget);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(16).NAME(baseWidth);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(22).NAME(maxWidth);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(2.9f).NAME(tieSpacing);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(1.0f).NAME(reliefScale);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(2.0f).NAME(stoneDensity);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.7f).NAME(woodDensity);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(1.5f).NAME(roofDensity);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.8f).NAME(friction);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(true).NAME(startAsleep);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.15f).NAME(sleepSpeed);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0).NAME(settleSteps);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(240.0f).NAME(substepRate);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(6.0f).NAME(brickStrength);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(5.0f).NAME(woodStrength);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(12.0f).NAME(roofStrength);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(1.2f).NAME(minImpact);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.45f).NAME(crackShare);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(40.0f).NAME(jointBreakForce);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(25.0f).NAME(jointBreakTorque);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(24.0f).NAME(tieBreakForce);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(14.0f).NAME(tieBreakTorque);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(12.0f).NAME(tieHertz);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(2.0f).NAME(tieDamping);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(75.0f).NAME(displacedDistance);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(56).NAME(maxDebris);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(2.6f).NAME(debrisLifetime);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(12).NAME(debrisPerFrame);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(3).NAME(breakEffectsPerFrame);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().NAME(themes);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(Color4(126, 84, 48, 255)).NAME(timberColor);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(Color4(184, 134, 82, 255)).NAME(planksColor);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(Color4(150, 102, 58, 255)).NAME(lintelColor);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(Color4(110, 70, 42, 255)).NAME(doorColor);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(Color4(230, 190, 80, 255)).NAME(poleColor);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().NAME(texture);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.03f).NAME(tileMargin);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(5.0f).NAME(brickRim);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.74f).NAME(brickRimShade);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.45f).NAME(brickRimLean);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.05f).NAME(shadeJitter);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(230.0f).NAME(roofTileSize);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(600.0f).NAME(drawMargin);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(500.0f).NAME(shadowMargin);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(Vec3F(1.0f, 0.3f, 0.0f)).NAME(windDirection);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(900.0f).NAME(windStrength);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.35f).NAME(windGusts);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(1400.0f).NAME(windFlutter);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(500.0f).NAME(clothGravity);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(5.0f).NAME(looseClothTime);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().NAME(stoneBreakEffect);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().NAME(woodBreakEffect);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(false).NAME(logStats);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0).NAME(sweepCastles);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(1).NAME(sweepFirstSeed);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(9).NAME(sweepMaxLevel);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(5.0f).NAME(sweepSeconds);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.016667f).NAME(sweepStep);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(4).NAME(sweepSubsteps);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(12).NAME(sweepStepsPerFrame);
    FIELD().PRIVATE().NAME(mBlueprint);
    FIELD().PRIVATE().NAME(mPieces);
    FIELD().PRIVATE().NAME(mJoints);
    FIELD().PRIVATE().NAME(mChunks);
    FIELD().PRIVATE().NAME(mDebris);
    FIELD().PRIVATE().NAME(mFlags);
    FIELD().PRIVATE().NAME(mVertices);
    FIELD().PRIVATE().NAME(mBodyToPiece);
    FIELD().PRIVATE().NAME(mDebrisMesh);
    FIELD().PRIVATE().NAME(mClothMesh);
    FIELD().PRIVATE().NAME(mTiles);
    FIELD().PRIVATE().DEFAULT_VALUE(0).NAME(mActiveDebris);
    FIELD().PRIVATE().NAME(mAnchor);
    FIELD().PRIVATE().DEFAULT_VALUE(false).NAME(mHasAnchor);
    FIELD().PRIVATE().DEFAULT_VALUE(nullptr).NAME(mSelf);
    FIELD().PRIVATE().NAME(mOrigin);
    FIELD().PRIVATE().DEFAULT_VALUE(0.0f).NAME(mTotalWeight);
    FIELD().PRIVATE().DEFAULT_VALUE(0.0f).NAME(mDestroyedWeight);
    FIELD().PRIVATE().DEFAULT_VALUE(0.0f).NAME(mTime);
    FIELD().PRIVATE().DEFAULT_VALUE(0).NAME(mLastHitsSignature);
    FIELD().PRIVATE().DEFAULT_VALUE(0).NAME(mDebrisThisFrame);
    FIELD().PRIVATE().DEFAULT_VALUE(0).NAME(mEffectsThisFrame);
    FIELD().PRIVATE().DEFAULT_VALUE(0.0f).NAME(mStatsTimer);
    FIELD().PRIVATE().DEFAULT_VALUE(0.0f).NAME(mDrawTime);
    FIELD().PRIVATE().NAME(mStats);
    FIELD().PRIVATE().NAME(mFrameTimer);
    FIELD().PRIVATE().DEFAULT_VALUE(0).NAME(mProjectSubsteps);
    FIELD().PRIVATE().DEFAULT_VALUE(-1).NAME(mSweepIndex);
    FIELD().PRIVATE().DEFAULT_VALUE(false).NAME(mSweepBuilding);
    FIELD().PRIVATE().DEFAULT_VALUE(0.0f).NAME(mSweepTime);
    FIELD().PRIVATE().DEFAULT_VALUE(0).NAME(mSweepUnstable);
    FIELD().PRIVATE().DEFAULT_VALUE(0).NAME(mTornJoints);
    FIELD().PRIVATE().DEFAULT_VALUE(0).NAME(mTornTies);
}
END_META;
CLASS_METHODS_META(Castle)
{

    FUNCTION().PUBLIC().CONSTRUCTOR();
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(void, Generate, int, int);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(void, Clear);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(float, GetDestruction);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(int, GetPiecesCount);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(int, GetAwakeBodies);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(String, GetArchetype);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(float, GetWidth);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(float, GetHeight);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(float, GetDepth);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(bool, IsSweeping);
    FUNCTION().PUBLIC().SIGNATURE(int, FindPiece, b3BodyId);
    FUNCTION().PUBLIC().SIGNATURE(void, BreakPiece, int);
    FUNCTION().PUBLIC().SIGNATURE(void, Explode, const Vec3F&, float, float, float);
    FUNCTION().PUBLIC().SIGNATURE(void, Push, const Vec3F&, float, float);
    FUNCTION().PUBLIC().SIGNATURE(SceneDrawableCategory, GetSceneDrawableCategory);
    FUNCTION().PUBLIC().SIGNATURE(bool, Get3DDrawableBounds, AABB&);
    FUNCTION().PRIVATE().SIGNATURE(void, OnStart);
    FUNCTION().PRIVATE().SIGNATURE(void, OnUpdate, float);
    FUNCTION().PRIVATE().SIGNATURE(void, OnFixedUpdate, float);
    FUNCTION().PRIVATE().SIGNATURE(void, OnDraw);
    FUNCTION().PRIVATE().SIGNATURE(void, OnRemoveFromScene);
    FUNCTION().PRIVATE().SIGNATURE(void, Forget);
    FUNCTION().PRIVATE().SIGNATURE(void, BuildPieces);
    FUNCTION().PRIVATE().SIGNATURE(void, BuildPiece, int, const CastlePieceDef&, std::vector<UInt>&);
    FUNCTION().PRIVATE().SIGNATURE(void, BuildChunks, const std::vector<int>&, const std::vector<UInt>&);
    FUNCTION().PRIVATE().SIGNATURE(void, BuildJoints);
    FUNCTION().PRIVATE().SIGNATURE(void, BuildFlags);
    FUNCTION().PRIVATE().SIGNATURE(void, FillCloth);
    FUNCTION().PRIVATE().SIGNATURE(void, Settle);
    FUNCTION().PRIVATE().SIGNATURE(Color4, PieceColor, const CastlePieceDef&);
    FUNCTION().PRIVATE().SIGNATURE(float, PieceStrength, const CastlePieceDef&);
    FUNCTION().PRIVATE().SIGNATURE(float, PieceDensity, const CastlePieceDef&);
    FUNCTION().PRIVATE().SIGNATURE(int, PieceTile, const CastlePieceDef&);
    FUNCTION().PRIVATE().SIGNATURE(RectF, TileRect, int);
    FUNCTION().PRIVATE().SIGNATURE(void, SyncPieces);
    FUNCTION().PRIVATE().SIGNATURE(void, WritePiece, Piece&, const b3WorldTransform&);
    FUNCTION().PRIVATE().SIGNATURE(void, HidePiece, Piece&);
    FUNCTION().PRIVATE().SIGNATURE(void, PaintPiece, Piece&, float);
    FUNCTION().PRIVATE().SIGNATURE(void, ProcessHits);
    FUNCTION().PRIVATE().SIGNATURE(void, ProcessJoints);
    FUNCTION().PRIVATE().SIGNATURE(void, DamagePiece, int, float);
    FUNCTION().PRIVATE().SIGNATURE(void, SpawnDebris, const Piece&, const Vec3F&);
    FUNCTION().PRIVATE().SIGNATURE(int, TakeDebris);
    FUNCTION().PRIVATE().SIGNATURE(void, UpdateDebris, float);
    FUNCTION().PRIVATE().SIGNATURE(void, UpdateFlags, float);
    FUNCTION().PRIVATE().SIGNATURE(void, CountDestroyed, Piece&);
    FUNCTION().PRIVATE().SIGNATURE(void, UpdateStats, float, float);
    FUNCTION().PRIVATE().SIGNATURE(void, UpdateSweep);
    FUNCTION().PRIVATE().SIGNATURE(void, StartSweepCastle);
    FUNCTION().PRIVATE().SIGNATURE(void, FinishSweepCastle);
}
END_META;
// --- END META ---
