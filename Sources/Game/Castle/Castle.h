#pragma once

#include "box3d/box3d.h"
#include "o2/Assets/Types/ActorAsset.h"
#include "o2/Assets/Types/ImageAsset.h"
#include "o2/Assets/Types/Mesh3DAsset.h"
#include "o2/Scene/Component.h"
#include "o2/Scene/Physics3D/RigidBody3D.h"
#include "o2/Utils/Math/Color.h"
#include "o2/Utils/System/Time/Timer.h"

#include "Castle/CastleBlueprint.h"

#include <unordered_map>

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

// The enemy castle: generates a blueprint by seed and level, builds it out of rigid bodies - a timber
// frame welded with breakable joints, masonry stacked around it - and keeps the score of its
// destruction. Pieces take damage from impacts and explosions and break into short-lived debris
class Castle: public Component
{
public:
    int  seed = 1;               // Seed of the castle built on start @SERIALIZABLE @EDITOR_PROPERTY
    int  level = 1;              // Level of the castle built on start; castles grow with it @SERIALIZABLE @EDITOR_PROPERTY
    bool generateOnStart = true; // Builds a castle when the scene starts @SERIALIZABLE @EDITOR_PROPERTY
    int  forcedArchetype = -1;   // Layout to build: 0 fortress, 1 citadel, 2 spires, 3 row, 4 ziggurat; -1 by seed @SERIALIZABLE @EDITOR_PROPERTY

    float unit = 50.0f;      // Grid unit of the generator, half a brick long @SERIALIZABLE @EDITOR_PROPERTY
    int   brickBudget = 420; // Masonry pieces limit at level 1 @SERIALIZABLE @EDITOR_PROPERTY
    int   budgetPerLevel = 12; // Masonry pieces added to the limit with each level @SERIALIZABLE @EDITOR_PROPERTY
    int   maxBrickBudget = 520; // Masonry pieces limit cap @SERIALIZABLE @EDITOR_PROPERTY
    int   baseWidth = 16;    // Castle width at level 1, grid units @SERIALIZABLE @EDITOR_PROPERTY
    int   maxWidth = 22;     // Castle width cap, grid units @SERIALIZABLE @EDITOR_PROPERTY

    float stoneDensity = 2.0f;  // @SERIALIZABLE @EDITOR_PROPERTY
    float woodDensity = 0.7f;   // @SERIALIZABLE @EDITOR_PROPERTY
    float roofDensity = 0.4f;   // @SERIALIZABLE @EDITOR_PROPERTY
    float friction = 0.7f;      // Friction of every castle piece @SERIALIZABLE @EDITOR_PROPERTY
    bool  startAsleep = true;   // Bodies wait asleep until something hits them @SERIALIZABLE @EDITOR_PROPERTY

    float brickStrength = 6.0f; // Impact a two unit brick takes before it breaks @SERIALIZABLE @EDITOR_PROPERTY
    float woodStrength = 5.0f;  // Impact a post takes before it breaks @SERIALIZABLE @EDITOR_PROPERTY
    float roofStrength = 14.0f; // Impact a roof takes before it breaks @SERIALIZABLE @EDITOR_PROPERTY
    float minImpact = 1.2f;     // Impacts weaker than this do no damage @SERIALIZABLE @EDITOR_PROPERTY
    float jointBreakForce = 40.0f;  // Force that tears a frame joint of strength 1 @SERIALIZABLE @EDITOR_PROPERTY
    float jointBreakTorque = 25.0f; // Torque that tears a frame joint of strength 1 @SERIALIZABLE @EDITOR_PROPERTY
    float displacedDistance = 75.0f; // A piece moved further than this from its place counts as destroyed @SERIALIZABLE @EDITOR_PROPERTY

    int   maxDebris = 48;         // Debris bodies alive at once @SERIALIZABLE @EDITOR_PROPERTY
    float debrisLifetime = 2.6f;  // Seconds a debris chunk lives @SERIALIZABLE @EDITOR_PROPERTY
    int   debrisPerFrame = 10;    // Debris bodies spawned in one frame at most @SERIALIZABLE @EDITOR_PROPERTY
    int   breakEffectsPerFrame = 3; // Break effects spawned in one frame at most @SERIALIZABLE @EDITOR_PROPERTY

    Vector<CastleTheme> themes; // Looks the generator picks from @SERIALIZABLE @EDITOR_PROPERTY

    Color4 timberColor = Color4(126, 84, 48, 255);  // Posts and beams @SERIALIZABLE @EDITOR_PROPERTY
    Color4 planksColor = Color4(184, 134, 82, 255); // Floors and decks @SERIALIZABLE @EDITOR_PROPERTY
    Color4 lintelColor = Color4(150, 102, 58, 255); // Lintels over openings @SERIALIZABLE @EDITOR_PROPERTY
    Color4 doorColor = Color4(110, 70, 42, 255);    // Door leaves @SERIALIZABLE @EDITOR_PROPERTY
    Color4 poleColor = Color4(230, 190, 80, 255);   // Flag poles @SERIALIZABLE @EDITOR_PROPERTY

    AssetRef<ImageAsset> stoneTexture; // Face texture of bricks, tinted by the theme @SERIALIZABLE @EDITOR_PROPERTY
    AssetRef<ImageAsset> woodTexture;  // Face texture of timber @SERIALIZABLE @EDITOR_PROPERTY
    AssetRef<ImageAsset> roofTexture;  // Texture of roofs @SERIALIZABLE @EDITOR_PROPERTY

    AssetRef<Mesh3DAsset> coneMesh;    // Unit cone, base at z -0.5, apex at z 0.5 @SERIALIZABLE @EDITOR_PROPERTY
    AssetRef<Mesh3DAsset> pyramidMesh; // Unit square pyramid, base at z -0.5, apex at z 0.5 @SERIALIZABLE @EDITOR_PROPERTY

    AssetRef<ActorAsset> stoneBreakEffect; // Spawned where a brick breaks @SERIALIZABLE @EDITOR_PROPERTY
    AssetRef<ActorAsset> woodBreakEffect;  // Spawned where a timber breaks @SERIALIZABLE @EDITOR_PROPERTY

    bool logStats = false; // Logs frame times, physics and destruction costs every few seconds @SERIALIZABLE @EDITOR_PROPERTY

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

    // Returns the index of the piece the physics body belongs to, -1 when it is not a castle piece
    int FindPiece(b3BodyId body) const;

    // Breaks the piece at once, whatever strength it has left
    void BreakPiece(int index);

    // Damages every piece around the center and pushes the rest away; all in world units
    void Explode(const Vec3F& center, float radius, float damage, float impulse);

    // Pushes the bodies around the center away without damaging them
    void Push(const Vec3F& center, float radius, float impulse);

    SERIALIZABLE(Castle);
    CLONEABLE_REF(Castle);

private:
    struct Piece
    {
        Ref<RigidBody3D> body;
        CastlePieceDef   def;
        Vec3F            home;
        Color4           color;
        float            strength = 1.0f;
        float            damage = 0.0f;
        float            weight = 1.0f;
        UInt64           key = 0;
        bool             ready = false;
        bool             broken = false;
        bool             counted = false;

        bool operator==(const Piece& other) const { return false; }
    };

    struct Joint
    {
        b3JointId id = {};
        float     strength = 1.0f;
        bool      alive = false;

        bool operator==(const Joint& other) const { return false; }
    };

    // A body out of the game, kept to become a piece of the same shape and size again
    struct Spare
    {
        Ref<RigidBody3D> body;
        UInt64           key = 0;

        bool operator==(const Spare& other) const { return false; }
    };

    // What the frames of one logging period cost
    struct Stats
    {
        int   frames = 0;
        float frameSum = 0.0f;
        float frameMax = 0.0f;
        float physicsMax = 0.0f;
        float physicsPairs = 0.0f;
        float physicsCollide = 0.0f;
        float physicsSolve = 0.0f;
        int   contactsMax = 0;
        int   awakeMax = 0;
        int   hits = 0;
        int   breaks = 0;
        int   debris = 0;
        float hitsSum = 0.0f;
        float hitsMax = 0.0f;
        float debrisSum = 0.0f;
        float explodeSum = 0.0f;
        float updateSum = 0.0f;
        float updateMax = 0.0f;
    };

    struct Debris
    {
        Ref<RigidBody3D> body;
        Vec3F            velocity;
        Vec3F            spin;
        float            timeLeft = 0.0f;
        bool             launched = false;
        bool             active = false;

        bool operator==(const Debris& other) const { return false; }
    };

private:
    CastleBlueprint mBlueprint;

    Vector<Piece>  mPieces;
    Vector<Joint>  mJoints;
    Vector<Debris> mDebris; // Pool of chips: created once, shown and hidden
    Vector<Spare>  mSpares; // Bodies of broken pieces and of the castles before

    std::unordered_map<int, int> mBodyToPiece; // Box3D body index to piece index

    b3BodyId mAnchor = {};      // Static body the posts are welded to
    bool     mHasAnchor = false;

    Castle* mSelf = nullptr; // The component the runtime state belongs to; differs in a clone of it

    bool  mPiecesReady = true;
    float mTotalWeight = 0.0f;
    float mDestroyedWeight = 0.0f;
    float mScoreTimer = 0.0f;

    UInt64 mLastHitsSignature = 0;
    float  mStatsTimer = 0.0f;
    Stats  mStats;
    Timer  mFrameTimer;
    int    mDebrisThisFrame = 0;
    int    mEffectsThisFrame = 0;

private:
    void OnStart() override;
    void OnUpdate(float dt) override;
    void OnFixedUpdate(float dt) override;
    void OnRemoveFromScene() override;
    void StartClean();

    void SpawnPiece(const CastlePieceDef& def);
    Ref<RigidBody3D> BuildBody(const CastlePieceDef& def, const Color4& color);
    Ref<RigidBody3D> TakeSpare(UInt64 key);
    void Repaint(const Ref<RigidBody3D>& body, const CastlePieceDef& def, const Color4& color);
    void RetirePiece(Piece& piece);
    UInt64 PieceKey(const CastlePieceDef& def) const;
    Ref<RigidBody3D> MakeBody(const String& name, const Vec3F& position);
    Ref<Actor> MakePart(const Ref<Actor>& parent, const String& name, const Vec3F& position);
    void AddBoxMesh(const Ref<Actor>& actor, const Vec3F& size, const Color4& color, const AssetRef<ImageAsset>& texture);
    void AddBoxCollider(const Ref<Actor>& actor, const Vec3F& size, float density);

    Color4 PieceColor(const CastlePieceDef& def) const;
    float  PieceStrength(const CastlePieceDef& def) const;
    float  PieceDensity(const CastlePieceDef& def) const;

    void FinishPieces();
    void CreateJoints();
    void ProcessHits();
    void ProcessJoints();
    void DamagePiece(int index, float amount);
    void SpawnDebris(const Piece& piece, const Vec3F& position, const Quat& rotation, const Vec3F& velocity);
    int  TakeDebris(const Piece& piece);
    void UpdateDebris(float dt);
    void UpdateScore();
    void CountDestroyed(Piece& piece);
    void UpdateStats(float frameTime, float updateTime);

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
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(420).NAME(brickBudget);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(12).NAME(budgetPerLevel);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(520).NAME(maxBrickBudget);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(16).NAME(baseWidth);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(22).NAME(maxWidth);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(2.0f).NAME(stoneDensity);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.7f).NAME(woodDensity);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.4f).NAME(roofDensity);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.7f).NAME(friction);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(true).NAME(startAsleep);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(6.0f).NAME(brickStrength);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(5.0f).NAME(woodStrength);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(14.0f).NAME(roofStrength);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(1.2f).NAME(minImpact);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(40.0f).NAME(jointBreakForce);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(25.0f).NAME(jointBreakTorque);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(75.0f).NAME(displacedDistance);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(48).NAME(maxDebris);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(2.6f).NAME(debrisLifetime);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(10).NAME(debrisPerFrame);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(3).NAME(breakEffectsPerFrame);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().NAME(themes);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(Color4(126, 84, 48, 255)).NAME(timberColor);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(Color4(184, 134, 82, 255)).NAME(planksColor);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(Color4(150, 102, 58, 255)).NAME(lintelColor);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(Color4(110, 70, 42, 255)).NAME(doorColor);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(Color4(230, 190, 80, 255)).NAME(poleColor);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().NAME(stoneTexture);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().NAME(woodTexture);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().NAME(roofTexture);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().NAME(coneMesh);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().NAME(pyramidMesh);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().NAME(stoneBreakEffect);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().NAME(woodBreakEffect);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(false).NAME(logStats);
    FIELD().PRIVATE().NAME(mBlueprint);
    FIELD().PRIVATE().NAME(mPieces);
    FIELD().PRIVATE().NAME(mJoints);
    FIELD().PRIVATE().NAME(mDebris);
    FIELD().PRIVATE().NAME(mSpares);
    FIELD().PRIVATE().NAME(mBodyToPiece);
    FIELD().PRIVATE().NAME(mAnchor);
    FIELD().PRIVATE().DEFAULT_VALUE(false).NAME(mHasAnchor);
    FIELD().PRIVATE().DEFAULT_VALUE(nullptr).NAME(mSelf);
    FIELD().PRIVATE().DEFAULT_VALUE(true).NAME(mPiecesReady);
    FIELD().PRIVATE().DEFAULT_VALUE(0.0f).NAME(mTotalWeight);
    FIELD().PRIVATE().DEFAULT_VALUE(0.0f).NAME(mDestroyedWeight);
    FIELD().PRIVATE().DEFAULT_VALUE(0.0f).NAME(mScoreTimer);
    FIELD().PRIVATE().DEFAULT_VALUE(0).NAME(mLastHitsSignature);
    FIELD().PRIVATE().DEFAULT_VALUE(0.0f).NAME(mStatsTimer);
    FIELD().PRIVATE().NAME(mStats);
    FIELD().PRIVATE().NAME(mFrameTimer);
    FIELD().PRIVATE().DEFAULT_VALUE(0).NAME(mDebrisThisFrame);
    FIELD().PRIVATE().DEFAULT_VALUE(0).NAME(mEffectsThisFrame);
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
    FUNCTION().PUBLIC().SIGNATURE(int, FindPiece, b3BodyId);
    FUNCTION().PUBLIC().SIGNATURE(void, BreakPiece, int);
    FUNCTION().PUBLIC().SIGNATURE(void, Explode, const Vec3F&, float, float, float);
    FUNCTION().PUBLIC().SIGNATURE(void, Push, const Vec3F&, float, float);
    FUNCTION().PRIVATE().SIGNATURE(void, OnStart);
    FUNCTION().PRIVATE().SIGNATURE(void, OnUpdate, float);
    FUNCTION().PRIVATE().SIGNATURE(void, OnFixedUpdate, float);
    FUNCTION().PRIVATE().SIGNATURE(void, OnRemoveFromScene);
    FUNCTION().PRIVATE().SIGNATURE(void, StartClean);
    FUNCTION().PRIVATE().SIGNATURE(void, SpawnPiece, const CastlePieceDef&);
    FUNCTION().PRIVATE().SIGNATURE(Ref<RigidBody3D>, BuildBody, const CastlePieceDef&, const Color4&);
    FUNCTION().PRIVATE().SIGNATURE(Ref<RigidBody3D>, TakeSpare, UInt64);
    FUNCTION().PRIVATE().SIGNATURE(void, Repaint, const Ref<RigidBody3D>&, const CastlePieceDef&, const Color4&);
    FUNCTION().PRIVATE().SIGNATURE(void, RetirePiece, Piece&);
    FUNCTION().PRIVATE().SIGNATURE(UInt64, PieceKey, const CastlePieceDef&);
    FUNCTION().PRIVATE().SIGNATURE(Ref<RigidBody3D>, MakeBody, const String&, const Vec3F&);
    FUNCTION().PRIVATE().SIGNATURE(Ref<Actor>, MakePart, const Ref<Actor>&, const String&, const Vec3F&);
    FUNCTION().PRIVATE().SIGNATURE(void, AddBoxMesh, const Ref<Actor>&, const Vec3F&, const Color4&, const AssetRef<ImageAsset>&);
    FUNCTION().PRIVATE().SIGNATURE(void, AddBoxCollider, const Ref<Actor>&, const Vec3F&, float);
    FUNCTION().PRIVATE().SIGNATURE(Color4, PieceColor, const CastlePieceDef&);
    FUNCTION().PRIVATE().SIGNATURE(float, PieceStrength, const CastlePieceDef&);
    FUNCTION().PRIVATE().SIGNATURE(float, PieceDensity, const CastlePieceDef&);
    FUNCTION().PRIVATE().SIGNATURE(void, FinishPieces);
    FUNCTION().PRIVATE().SIGNATURE(void, CreateJoints);
    FUNCTION().PRIVATE().SIGNATURE(void, ProcessHits);
    FUNCTION().PRIVATE().SIGNATURE(void, ProcessJoints);
    FUNCTION().PRIVATE().SIGNATURE(void, DamagePiece, int, float);
    FUNCTION().PRIVATE().SIGNATURE(void, SpawnDebris, const Piece&, const Vec3F&, const Quat&, const Vec3F&);
    FUNCTION().PRIVATE().SIGNATURE(int, TakeDebris, const Piece&);
    FUNCTION().PRIVATE().SIGNATURE(void, UpdateDebris, float);
    FUNCTION().PRIVATE().SIGNATURE(void, UpdateScore);
    FUNCTION().PRIVATE().SIGNATURE(void, CountDestroyed, Piece&);
    FUNCTION().PRIVATE().SIGNATURE(void, UpdateStats, float, float);
}
END_META;
// --- END META ---
