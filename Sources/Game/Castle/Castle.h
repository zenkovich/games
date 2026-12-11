#pragma once

#include "box3d/box3d.h"
#include "o2/Assets/Types/ActorAsset.h"
#include "o2/Assets/Types/ImageAsset.h"
#include "o2/Assets/Types/Mesh3DAsset.h"
#include "o2/Render/Meshes/Mesh.h"
#include "o2/Render/Resources/RenderDataBuffer.h"
#include "o2/Scene/CameraActor.h"
#include "o2/Scene/Component.h"
#include "o2/Scene/Components/ParticlesEmitterComponent.h"
#include "o2/Utils/Math/Color.h"

#include <functional>
#include <vector>
#include "o2/Utils/System/Time/Timer.h"
#include "o2/Utils/Jobs/Job.h"

#include "Castle/CastleArchitect.h"
#include "Castle/CastleBlueprint.h"
#include "Castle/CastleFracture.h"
#include "Castle/CastleGeometry.h"
#include "Castle/FlagCloth.h"

#include <vector>

using namespace o2;

// A model painted with its own tiles of the props atlas (an imported one) appended to the vertices and the indexes in
// the world: placed, turned around Z, scaled, its normals turned with it, its color the shade of white. flush starts a
// new mesh when the gathered one would grow past the limit
void BakeTextured(const Mesh3DAsset& model, const Vec3F& position, float yaw, const Vec3F& scale, float shade,
                  std::vector<Vertex>& vertices, std::vector<VertexIndex>& indexes, UInt limit,
                  const std::function<void()>& flush);

// Colors of one castle look; the generator picks a theme by seed
class CastleTheme: public ISerializable
{
public:
    Color4 stoneLight = Color4(196, 190, 178, 255); // Lightest shade of ordinary bricks @SERIALIZABLE
    Color4 stoneDark = Color4(150, 146, 142, 255);  // Darkest shade of ordinary bricks @SERIALIZABLE
    Color4 roof = Color4(204, 62, 52, 255);         // Roof tiles @SERIALIZABLE
    Color4 flag = Color4(226, 52, 52, 255);         // Flag cloth @SERIALIZABLE

    bool operator==(const CastleTheme& other) const;

    SERIALIZABLE(CastleTheme);
};

// A model of the landscape kit and where the castle places it around the barriers
class CastleDecor: public ISerializable
{
public:
    enum class Place { Forest, Rock, Cliff, Bush, Dressing, Plant };

public:
    AssetRef<Mesh3DAsset> model; // Low-poly model, Z up, one unit high; u of a face picks its color from the palette @SERIALIZABLE
    Place place = Place::Rock;   // Forests away from the field, boulders on the slopes, cliffs along the raised ground, bushes at the edges, the yards' dressing, plants by the walls and the ways @SERIALIZABLE
    float sizeMin = 150.0f;      // Height of the smallest, world units; a cliff block takes the height of its ground @SERIALIZABLE
    float sizeMax = 300.0f;      // @SERIALIZABLE
    float weight = 1.0f;         // Chance against the other models of its place @SERIALIZABLE
    bool  collide = false;       // Stands in the way of the shots and the pieces @SERIALIZABLE
    bool  needles = false;       // Its greens are painted with needles, not leaves: the pines and the firs @SERIALIZABLE
    bool  textured = false;      // An imported model painted with its own tiles of the props atlas by its u and v @SERIALIZABLE
    AssetRef<Mesh3DAsset> lod1;  // Lighter model of it farther from the field ... @SERIALIZABLE
    AssetRef<Mesh3DAsset> lod2;  // ... and the lightest far away @SERIALIZABLE

    bool operator==(const CastleDecor& other) const;

    SERIALIZABLE(CastleDecor);
};

// How a material of the castle behaves and looks; the table of the castle is indexed by CastleMaterials
class CastleMaterialInfo: public ISerializable
{
public:
    enum class Fracture { Split, Crumble, Shatter, Explode };

public:
    String   name;                    // @SERIALIZABLE
    int      tile = 0;                // Tile of the texture strip, one row of 24: 0 stone, 1 timber, 2 roof, 3 cloth, 4 planks, 5 window, 6 iron, 7 adobe, 8 powder keg, 9 crate, 10 charred wood, 11-13 boards, 14 bark, 15 grain, 16 steel, 17 rusty steel, 18 corrugated sheet, 19 concrete, 20 office glass, 21 brick, 22 dynamite and gas cylinder, 23 chest @SERIALIZABLE
    int      tileVariants = 1;        // Tiles from the tile on the pieces pick from by their shade @SERIALIZABLE
    int      charTile = -1;           // Tile a burnt piece turns to; -1 keeps its own @SERIALIZABLE
    Color4   light = Color4(200, 196, 188, 255); // Lightest shade @SERIALIZABLE
    Color4   dark = Color4(160, 156, 150, 255);  // Darkest shade @SERIALIZABLE
    float    density = 2.0f;          // @SERIALIZABLE
    float    friction = 0.8f;         // @SERIALIZABLE
    float    restitution = 0.0f;      // @SERIALIZABLE
    float    strength = 6.0f;         // Impact a piece of the size of a brick takes before it breaks @SERIALIZABLE
    float    crack = 0.45f;           // Share of the strength lost before a piece cracks: darkens, or bends for a beam @SERIALIZABLE
    Fracture fracture = Fracture::Split; // What a broken piece turns into @SERIALIZABLE
    float    splitSize = 1.8f;        // A piece longer than this many grid units splits in two pieces; a shorter one crumbles @SERIALIZABLE
    int      chips = 2;               // Chips flying off a break @SERIALIZABLE
    float    chipScale = 1.0f;        // Size of the chips @SERIALIZABLE
    bool     flammable = false;       // Catches fire and burns away @SERIALIZABLE
    float    burnTime = 7.0f;         // Seconds a burning piece lasts @SERIALIZABLE
    float    bend = 0.0f;             // Strength of the bend of a beam of two halves; zero for a stiff one @SERIALIZABLE
    float    explosionRadius = 0.0f;  // A broken piece explodes when above zero, world units @SERIALIZABLE
    float    explosionDamage = 0.0f;  // @SERIALIZABLE
    float    explosionImpulse = 0.0f; // @SERIALIZABLE
    float    igniteShare = 0.6f;      // Share of the blast radius set on fire @SERIALIZABLE
    float    fuseScale = 1.0f;        // Scale of the fuse a burning explosive holds @SERIALIZABLE
    float    thrust = 0.0f;           // A cracked or burning cylinder vents and flies with this push, world units a second squared @SERIALIZABLE
    float    plastic = 0.0f;          // Scale of the yield and tear loads of the plastic joints of metal members @SERIALIZABLE
    float    maxBend = 80.0f;         // Degrees a plastic joint bends before it tears @SERIALIZABLE
    AssetRef<ActorAsset> breakEffect; // Played where a piece breaks @SERIALIZABLE

    bool operator==(const CastleMaterialInfo& other) const;

    SERIALIZABLE(CastleMaterialInfo);
};

// The enemy castle of a level: a site of structures taken stage by stage from the front, generated by seed, built of
// pieces of different materials - masonry, timber that bends before it snaps, planks, glass, iron, roof
// tiles, steel members and sheets on plastic joints that stay bent, concrete, explosives, chests of gold -
// held by breakable welds. Pieces take damage from impacts, explosions and fire; a broken one splits into
// smaller pieces, crumbles, explodes, or shatters into shards from the point it was hit at; a chest bursts
// into coins. The destruction is counted for every structure and every stage, in play or not; a taken stage slumps
// into a heap of rubble that freezes for good.
//
// The pieces are not actors. Each is a body of the Box3D world made directly, and all of them are drawn
// by this component in a few meshes it keeps in world space
class TornadoFunnel;

// The heights of a level's ground worn by the rain on a worker thread, while the loading screen turns
struct TerrainErosion
{
    std::vector<float> heights;
    std::vector<float> keep;
    SharedRef<Job>     job;
};

class Castle: public Component
{
public:
    int  seed = 1;               // Seed of the castle built on start @SERIALIZABLE @EDITOR_PROPERTY
    int  level = 1;              // Level of the castle built on start @SERIALIZABLE @EDITOR_PROPERTY
    bool generateOnStart = true; // Builds a castle when the scene starts @SERIALIZABLE @EDITOR_PROPERTY

    float unit = 50.0f;       // Grid unit of the generator, half a brick long @SERIALIZABLE @EDITOR_PROPERTY
    float tieSpacing = 2.9f;  // Grid units between the ties of masonry to one timber; 0 leaves the masonry loose @SERIALIZABLE @EDITOR_PROPERTY
    float reliefScale = 1.0f; // How far bricks stand out of the walls, 1 is the generator's own @SERIALIZABLE @EDITOR_PROPERTY

    Vector<CastleMaterialInfo> materials; // Physics and looks of the materials, by CastleMaterials @SERIALIZABLE @EDITOR_PROPERTY

    bool  startAsleep = true;   // Bodies wait asleep until something hits them @SERIALIZABLE @EDITOR_PROPERTY
    float sleepSpeed = 0.15f;   // Bodies slower than this fall asleep, meters per second @SERIALIZABLE @EDITOR_PROPERTY
    int   settleSteps = 0;      // Physics steps a fresh castle sits down on its contacts for before it is shown @SERIALIZABLE @EDITOR_PROPERTY
    float substepRate = 240.0f; // Physics sub-steps per second kept at any frame rate; 0 leaves the project setting @SERIALIZABLE @EDITOR_PROPERTY

    float minImpact = 1.2f;         // Impacts weaker than this do no damage @SERIALIZABLE @EDITOR_PROPERTY
    float jointBreakForce = 40.0f;  // Force that tears a weld of strength 1 @SERIALIZABLE @EDITOR_PROPERTY
    float jointBreakTorque = 25.0f; // Torque that tears a weld of strength 1 @SERIALIZABLE @EDITOR_PROPERTY
    float tieBreakForce = 24.0f;    // Force that tears a tie of masonry or sheets to timber @SERIALIZABLE @EDITOR_PROPERTY
    float tieBreakTorque = 14.0f;   // Torque that tears a tie @SERIALIZABLE @EDITOR_PROPERTY
    float tieHertz = 12.0f;         // Stiffness of a tie: the lower, the further it sags before it tears @SERIALIZABLE @EDITOR_PROPERTY
    float tieDamping = 2.0f;        // Damping ratio of a tie @SERIALIZABLE @EDITOR_PROPERTY
    float bendYieldTorque = 14.0f;  // Torque under which a beam of bend 1 starts to bend at its middle @SERIALIZABLE @EDITOR_PROPERTY
    float bendBreakFactor = 3.5f;   // A bent beam snaps under this many times the torque it started to bend under @SERIALIZABLE @EDITOR_PROPERTY
    float bendBreakForce = 90.0f;   // Pull that tears the halves of a beam of bend 1 apart @SERIALIZABLE @EDITOR_PROPERTY
    float bendHertz = 3.0f;         // Stiffness of a bent beam: how far it gives @SERIALIZABLE @EDITOR_PROPERTY
    float bendDamping = 0.6f;       // Damping ratio of a bent beam @SERIALIZABLE @EDITOR_PROPERTY

    float plasticYieldTorque = 30.0f; // Torque under which a joint of a metal member of plastic 1 starts to yield @SERIALIZABLE @EDITOR_PROPERTY
    float plasticTearForce = 160.0f;  // Pull that tears a joint of a metal member of plastic 1 @SERIALIZABLE @EDITOR_PROPERTY
    float plasticHertz = 3.0f;        // Stiffness of a yielding joint: how far it gives while it flows @SERIALIZABLE @EDITOR_PROPERTY
    float plasticDamping = 0.8f;      // Damping ratio of a yielding joint @SERIALIZABLE @EDITOR_PROPERTY
    float plasticFlow = 5.0f;         // How fast a yielding joint takes its new shape for good, per second @SERIALIZABLE @EDITOR_PROPERTY
    float plasticHarden = 1.25f;      // Every yield makes the joint this much harder to bend again @SERIALIZABLE @EDITOR_PROPERTY
    float plasticSettle = 0.3f;       // Seconds a yielding joint stays still before it sets in its new shape @SERIALIZABLE @EDITOR_PROPERTY
    float plasticRest = 0.4f;         // Turn speed between the members, radians a second, a yielding joint counts as still under @SERIALIZABLE @EDITOR_PROPERTY
    float wreckedBend = 25.0f;        // Degrees a metal joint bends by for its members to count as destroyed @SERIALIZABLE @EDITOR_PROPERTY

    int   maxShards = 14;       // Shards a pane of glass breaks into at most; the smaller pieces fly off as glitter @SERIALIZABLE @EDITOR_PROPERTY
    int   shardsPerFrame = 40;  // Shards made in one frame at most @SERIALIZABLE @EDITOR_PROPERTY
    float shardLifetime = 5.0f; // Seconds a shard lies before it is gone @SERIALIZABLE @EDITOR_PROPERTY
    float shardPush = 0.45f;    // Share of the speed of the hit the shards next to its point fly on with @SERIALIZABLE @EDITOR_PROPERTY

    AssetRef<ActorAsset> lootEffect; // Played where a chest bursts @SERIALIZABLE @EDITOR_PROPERTY
    AssetRef<ActorAsset> ventEffect; // Puffs of a venting cylinder @SERIALIZABLE @EDITOR_PROPERTY
    int    coinsShown = 12;          // Coins flying out of a chest at most @SERIALIZABLE @EDITOR_PROPERTY
    Color4 coinColor = Color4(255, 204, 60, 255); // @SERIALIZABLE @EDITOR_PROPERTY
    LinkRef<CameraActor> viewCamera; // Camera the points of the loot are projected through @SERIALIZABLE @EDITOR_PROPERTY

    float woodHertz = 25.0f;   // Stiffness of the welds of wood to wood: they give a little and spring back @SERIALIZABLE @EDITOR_PROPERTY
    float woodDamping = 0.9f;  // Damping ratio of those welds, the viscosity of wooden frames @SERIALIZABLE @EDITOR_PROPERTY
    float boulderBrake = 1.2f; // Damping of a boulder past the front of the site: it stops before the battery @SERIALIZABLE @EDITOR_PROPERTY
    float charShade = 0.7f;    // A burning piece darker than this shows charred wood @SERIALIZABLE @EDITOR_PROPERTY
    int   splinterTeeth = 12;  // Splinters on the broken end of a wooden piece @SERIALIZABLE @EDITOR_PROPERTY

    float displacedDistance = 75.0f; // A piece moved further than this from its place counts as destroyed @SERIALIZABLE @EDITOR_PROPERTY
    bool  protectAhead = false;      // The stages past the one in play stand static and take no damage until their turn; off - every hit counts @SERIALIZABLE @EDITOR_PROPERTY
    float hardWallToughness = 4.0f; // The walls framing the site give way only to hits this many times what breaks a piece of a stage @SERIALIZABLE @EDITOR_PROPERTY
    float hardWallFlash = 1.6f;      // Seconds a framing wall glows after a hit, telling it is not what to break @SERIALIZABLE @EDITOR_PROPERTY

    int   maxFragments = 240;   // Pieces split off broken ones alive at once @SERIALIZABLE @EDITOR_PROPERTY
    float fragmentPush = 70.0f; // Speed the halves of a split piece part with, world units a second @SERIALIZABLE @EDITOR_PROPERTY
    float fragmentDamage = 0.35f; // Share of the damage of a piece its halves keep @SERIALIZABLE @EDITOR_PROPERTY

    int   maxDebris = 64;           // Chips alive at once @SERIALIZABLE @EDITOR_PROPERTY
    float debrisLifetime = 2.6f;    // Seconds a chip lives @SERIALIZABLE @EDITOR_PROPERTY
    int   debrisPerFrame = 16;      // Chips spawned in one frame at most @SERIALIZABLE @EDITOR_PROPERTY
    int   breakEffectsPerFrame = 3; // Break effects played in one frame at most @SERIALIZABLE @EDITOR_PROPERTY

    float chainDelay = 0.09f;       // Seconds between an explosion and the explosions it sets off @SERIALIZABLE @EDITOR_PROPERTY
    AssetRef<ActorAsset> explosionEffect; // Played where a barrel explodes @SERIALIZABLE @EDITOR_PROPERTY
    float chainFuse = 0.9f;         // Seconds a bomb knocked or caught by a blast burns its fuse before it goes off; 0 - at once @SERIALIZABLE @EDITOR_PROPERTY
    AssetRef<ActorAsset> fuseEffect; // Sparks of a burning fuse @SERIALIZABLE @EDITOR_PROPERTY

    float collapseSpeed = 240.0f;   // Speed the top of a taken stage slumps with, less down to its foot, world units a second @SERIALIZABLE @EDITOR_PROPERTY
    float collapseInward = 0.35f;   // Share of that speed towards the middle of its structure, the rest scatters @SERIALIZABLE @EDITOR_PROPERTY
    float collapseFoot = 0.25f;     // Share of the height of a structure at its foot that crumbles to dust @SERIALIZABLE @EDITOR_PROPERTY
    float collapseCrumble = 0.3f;   // Share of the rest that crumbles too: the heap is lower than the structure @SERIALIZABLE @EDITOR_PROPERTY
    int   collapseMaxFalling = 170; // Pieces of a taken stage that fall into the heap at most, about; the rest crumble @SERIALIZABLE @EDITOR_PROPERTY
    float collapseSpin = 1.6f;      // Spin of its pieces at most, radians a second @SERIALIZABLE @EDITOR_PROPERTY
    float collapseRumble = 240.0f;  // Rumble of a collapse for the camera, see TakeRumble @SERIALIZABLE @EDITOR_PROPERTY
    float doneHeight = 0.5f;        // A structure is down when what still stands of it is lower than this share of its height @SERIALIZABLE @EDITOR_PROPERTY
    float rubbleSettle = 3.5f;      // Seconds after a collapse the pieces still moving freeze anyway @SERIALIZABLE @EDITOR_PROPERTY
    float rubbleTrimHeight = 150.0f; // Frozen rubble reaching higher than this over the ground shrinks away: the heaps stay low, world units @SERIALIZABLE @EDITOR_PROPERTY
    float rubbleTrimSpread = 1.2f;  // Seconds the pieces trimmed off a heap go one after another over @SERIALIZABLE @EDITOR_PROPERTY
    float rubbleVanishTime = 0.45f; // Seconds a trimmed piece shrinks to nothing in @SERIALIZABLE @EDITOR_PROPERTY

    AssetRef<ActorAsset> fireEffect; // Looping flame shown on burning pieces @SERIALIZABLE @EDITOR_PROPERTY
    int   maxFires = 10;          // Flames shown at once @SERIALIZABLE @EDITOR_PROPERTY
    float fireSpreadTime = 0.7f;  // Seconds between the tries of a fire to spread @SERIALIZABLE @EDITOR_PROPERTY
    float fireSpreadChance = 0.4f; // Chance of a try to light a flammable neighbour @SERIALIZABLE @EDITOR_PROPERTY
    float fireReach = 40.0f;      // How far around its piece a fire reaches, world units @SERIALIZABLE @EDITOR_PROPERTY
    float fuseTime = 1.3f;        // Seconds a burning barrel holds before it explodes @SERIALIZABLE @EDITOR_PROPERTY
    float fireSpan = 120.0f;      // Length of a burning piece one flame covers; a longer one burns along all of it with more @SERIALIZABLE @EDITOR_PROPERTY
    float fireMaxScale = 3.0f;    // The most flames of one fire a long piece gets, by the flames of a short one @SERIALIZABLE @EDITOR_PROPERTY
    float fireBudget = 1.6f;      // Flames of all the fires shown, by maxFires short ones @SERIALIZABLE @EDITOR_PROPERTY
    float emberGlow = 1.0f;       // Brightness of the glowing coal of burning wood @SERIALIZABLE @EDITOR_PROPERTY

    AssetRef<ActorAsset> impactDust; // Puff of dust where a big piece hits the ground; Effects/GroundDust.proto when empty @SERIALIZABLE @EDITOR_PROPERTY

    // The bonuses: the saboteur's charges inside a stage and the tornado
    float sabotageRadius = 190.0f;   // Each of the charges, world units @SERIALIZABLE @EDITOR_PROPERTY
    float sabotageDamage = 7.0f;     // @SERIALIZABLE @EDITOR_PROPERTY
    float sabotageImpulse = 1.2f;    // @SERIALIZABLE @EDITOR_PROPERTY
    float sabotageDelay = 0.6f;      // Seconds before the first one goes off ... @SERIALIZABLE @EDITOR_PROPERTY
    float sabotageInterval = 0.4f;   // ... and between them, a little uneven @SERIALIZABLE @EDITOR_PROPERTY
    float sabotageHeight = 0.22f;    // Share of a structure's height the charges are laid at @SERIALIZABLE @EDITOR_PROPERTY
    int   sabotageCharges = 7;       // Charges laid in the stage, set off one after another @SERIALIZABLE @EDITOR_PROPERTY
    AssetRef<ActorAsset> tornadoEffect; // The funnel mesh, its lightnings and the dust; its child `funnel` is turned around the axis @SERIALIZABLE @EDITOR_PROPERTY
    AssetRef<ActorAsset> ashEffect;     // Falls where a burnt out piece crumbles @SERIALIZABLE @EDITOR_PROPERTY
    AssetRef<Mesh3DAsset> barrelModel;  // The powder barrels are drawn with this model of the props, Z up, one unit high @SERIALIZABLE @EDITOR_PROPERTY
    int   maxLooseProps = 90;           // Props of the yards and of the land near the field the shots move and break @SERIALIZABLE @EDITOR_PROPERTY
    float loosePropStrength = 1.4f;     // Damage that breaks a prop into chips @SERIALIZABLE @EDITOR_PROPERTY
    float loosePropDensity = 1.2f;      // Heavier than boards: crates and sacks are full @SERIALIZABLE @EDITOR_PROPERTY
    float tornadoTime = 6.5f;     // Seconds a tornado rages @SERIALIZABLE @EDITOR_PROPERTY
    float tornadoRadius = 300.0f; // Radius it grips the pieces in at the ground, wider up @SERIALIZABLE @EDITOR_PROPERTY
    float tornadoHeight = 1300.0f; // Its height: up there the pieces are flung out @SERIALIZABLE @EDITOR_PROPERTY
    float tornadoSwirl = 1300.0f; // Speed the pieces are whirled around at, world units a second @SERIALIZABLE @EDITOR_PROPERTY
    float tornadoPull = 600.0f;   // ... drawn in at @SERIALIZABLE @EDITOR_PROPERTY
    float tornadoLift = 1500.0f;  // ... and lifted at near the ground @SERIALIZABLE @EDITOR_PROPERTY
    float tornadoFling = 1350.0f; // Speed they are flung out at from its top @SERIALIZABLE @EDITOR_PROPERTY
    float tornadoGrip = 3.5f;     // How fast the pieces take those speeds, a second @SERIALIZABLE @EDITOR_PROPERTY
    float tornadoDamage = 5.0f;   // Damage a second to a piece at its axis @SERIALIZABLE @EDITOR_PROPERTY
    float tornadoSpin = 6.5f;     // Radians a second the dust around the funnel turns @SERIALIZABLE @EDITOR_PROPERTY
    float tornadoBolts = 2.4f;    // Lightnings a second in the storm cloud and out of it @SERIALIZABLE @EDITOR_PROPERTY
    float tornadoBoltDamage = 3.0f; // Damage of a lightning to the piece it strikes @SERIALIZABLE @EDITOR_PROPERTY
    float tornadoBoltIgnite = 0.35f; // Chance of a lightning to set a piece it strikes on fire @SERIALIZABLE @EDITOR_PROPERTY
    float tornadoDebris = 18.0f;  // Chips torn up from the ground round its foot a second @SERIALIZABLE @EDITOR_PROPERTY
    float tornadoStorm = 1.0f;    // How dark the storm it brings makes the world, 0..1 @SERIALIZABLE @EDITOR_PROPERTY
    float dustSpeed = 3.5f;       // A piece hitting the ground faster than this, meters a second, raises dust @SERIALIZABLE @EDITOR_PROPERTY
    float dustInterval = 0.08f;   // Seconds between two puffs of dust at least @SERIALIZABLE @EDITOR_PROPERTY

    Vector<CastleTheme> themes; // Looks the generator picks from @SERIALIZABLE @EDITOR_PROPERTY
    Color4 poleColor = Color4(230, 190, 80, 255); // Flag poles @SERIALIZABLE @EDITOR_PROPERTY

    AssetRef<ImageAsset> texture; // Strip of ten tiles side by side, tinted by the colors @SERIALIZABLE @EDITOR_PROPERTY
    AssetRef<ImageAsset> splinterTexture; // Torn fibers of a broken end of wood, cut out by its alpha @SERIALIZABLE @EDITOR_PROPERTY
    int splinterCards = 3;                // Crossed cards of those fibers on such an end @SERIALIZABLE @EDITOR_PROPERTY
    float tileMargin = 0.03f;     // Part of a tile left unused at its edges against bleeding of the neighbours @SERIALIZABLE @EDITOR_PROPERTY
    float brickRim = 5.0f;        // Width of the darker rim of a brick face, world units @SERIALIZABLE @EDITOR_PROPERTY
    float brickRimShade = 0.74f;  // Brightness of that rim @SERIALIZABLE @EDITOR_PROPERTY
    float brickRimLean = 0.45f;   // How far the normals of the rim lean out: shades every brick as a pillow @SERIALIZABLE @EDITOR_PROPERTY
    float shadeJitter = 0.05f;    // Random brightness difference between bricks of one shade @SERIALIZABLE @EDITOR_PROPERTY
    float roofTileSize = 160.0f;  // World size the roof tile covers on a sheet @SERIALIZABLE @EDITOR_PROPERTY
    float drawMargin = 600.0f;    // How far around the castle its pieces are counted as its drawing bounds @SERIALIZABLE @EDITOR_PROPERTY
    float shadowMargin = 500.0f;  // How far around the barriers ahead the shadows are kept sharp @SERIALIZABLE @EDITOR_PROPERTY

    Vec3F windDirection = Vec3F(1.0f, 0.3f, 0.0f); // Where the flags fly @SERIALIZABLE @EDITOR_PROPERTY
    float windStrength = 900.0f;  // Pull of the wind on the cloth @SERIALIZABLE @EDITOR_PROPERTY
    float windGusts = 0.35f;      // Share of the wind that comes and goes @SERIALIZABLE @EDITOR_PROPERTY
    float windFlutter = 1400.0f;  // Strength of the ripples of the cloth @SERIALIZABLE @EDITOR_PROPERTY
    float clothGravity = 500.0f;  // Pull down on the cloth @SERIALIZABLE @EDITOR_PROPERTY
    float looseClothTime = 5.0f;  // Seconds a flag that lost its pole stays @SERIALIZABLE @EDITOR_PROPERTY

    Color4 grassColor = Color4(124, 190, 92, 255);  // The field @SERIALIZABLE @EDITOR_PROPERTY
    Color4 dirtColor = Color4(190, 172, 128, 255);  // Trodden ground around the barriers @SERIALIZABLE @EDITOR_PROPERTY
    Color4 rockColor = Color4(150, 142, 132, 255);  // Steep slopes @SERIALIZABLE @EDITOR_PROPERTY
    float  terrainCell = 150.0f;    // Grid step of the ground, world units @SERIALIZABLE @EDITOR_PROPERTY
    float  terrainExtent = 12000.0f; // Half width of the ground and its depth past the castle @SERIALIZABLE @EDITOR_PROPERTY
    float  terrainSlope = 650.0f;   // Length of the slope from a raised barrier down to the field @SERIALIZABLE @EDITOR_PROPERTY
    float  yardMargin = 300.0f;     // Flat trodden ground left around a barrier @SERIALIZABLE @EDITOR_PROPERTY
    float  terrainErosion = 1.2f;   // Drops of rain per point of the ground grid wearing its slopes, 0 - none @SERIALIZABLE @EDITOR_PROPERTY
    float  hillHeight = 520.0f;     // Height of the hills around the field @SERIALIZABLE @EDITOR_PROPERTY
    float  hillSize = 2200.0f;      // Size of a hill @SERIALIZABLE @EDITOR_PROPERTY

    Vector<CastleDecor> decor;      // The landscape kit @SERIALIZABLE @EDITOR_PROPERTY
    Vector<Color4> decorPalette;    // Colors the faces of the kit pick by their u @SERIALIZABLE @EDITOR_PROPERTY
    float  decorDensity = 1.0f;     // Share of the trees, bushes and boulders placed @SERIALIZABLE @EDITOR_PROPERTY
    float  treeSpacing = 420.0f;    // Between the trees of a forest, world units @SERIALIZABLE @EDITOR_PROPERTY
    float  rockSpacing = 900.0f;    // Between the boulders @SERIALIZABLE @EDITOR_PROPERTY
    float  decorLodNear = 1400.0f;  // Farther than this from the field the imported models of the kit are lighter ... @SERIALIZABLE @EDITOR_PROPERTY
    float  decorLodFar = 2800.0f;   // ... and the lightest past this @SERIALIZABLE @EDITOR_PROPERTY
    int    decorVertexBudget = 380000; // Vertices of the landscape kit at most: past it the plants and the far rocks and woods go @SERIALIZABLE @EDITOR_PROPERTY
    float  decorReach = 6500.0f;    // How far around the barriers the kit is placed @SERIALIZABLE @EDITOR_PROPERTY
    float  cliffRise = 120.0f;      // Raised ground this high gets cliffs along its slopes @SERIALIZABLE @EDITOR_PROPERTY
    float  waterLevel = -40.0f;     // Water fills the ground lower than this @SERIALIZABLE @EDITOR_PROPERTY
    float  waterDepth = 170.0f;     // Depth of the moats, rivers and lakes @SERIALIZABLE @EDITOR_PROPERTY
    float  moatWidth = 340.0f;      // @SERIALIZABLE @EDITOR_PROPERTY
    Color4 waterColor = Color4(92, 152, 142, 255); // Of the shallows at the banks; the deep water is the lighting's @SERIALIZABLE @EDITOR_PROPERTY

    float  rumbleSpeed = 4.0f;      // Pieces hitting harder than this, meters a second, shake the camera @SERIALIZABLE @EDITOR_PROPERTY

    bool logStats = false; // Logs frame times, physics and drawing costs every few seconds @SERIALIZABLE @EDITOR_PROPERTY @SCRIPTABLE

    int   sweepCastles = 0;        // Stability check: builds this many barriers one after another and logs how each stands; 0 is off @SERIALIZABLE @EDITOR_PROPERTY
    int   sweepFrom = 0;           // Number of the first barrier of the check: the layouts go round by it @SERIALIZABLE @EDITOR_PROPERTY
    int   sweepFirstSeed = 1;      // Seed of the first barrier of the check @SERIALIZABLE @EDITOR_PROPERTY
    float sweepSeconds = 5.0f;     // Simulated time each barrier of the check stands awake @SERIALIZABLE @EDITOR_PROPERTY
    float sweepStep = 0.016667f;   // Physics step of the check, seconds @SERIALIZABLE @EDITOR_PROPERTY
    int   sweepSubsteps = 4;       // Sub-steps of that step @SERIALIZABLE @EDITOR_PROPERTY
    int   sweepStepsPerFrame = 12; // Steps of the check done in one frame @SERIALIZABLE @EDITOR_PROPERTY

public:
    Castle();

    // Builds the level of the default progression from the seed and level @SCRIPTABLE
    void Generate(int newSeed, int newLevel);

    // Builds a level from its plan: barriers from the front one separated by '|', each a list of key=value
    // separated by ',': layout (house, tower, palisade, wall, fort, keep, office, skyscraper, factory,
    // watertower, hangar, bridge), archetype, width, height, floors, wall (stone, sandstone, adobe, granite,
    // planks, brick, concrete, sheet), roof (battlements, overhang, cone, pyramid, gable, flat, sawtooth),
    // glass, iron, steel, barrels, crates, dynamite, gas, chests, loot, gap, budget, span, rise, shift, y (the front
    // of the barrier along the line of fire, units; without it a barrier stands its gap before the next one); the
    // ground of the level: terrain, water, trees, rocks @SCRIPTABLE
    void BuildLevel(int newSeed, const String& plan);

    // Starts building a level from its plan as BuildLevel does, a part at a time: every ContinueBuild makes the next
    // part (the ground, its decor, the structures), so a loading screen keeps moving between them @SCRIPTABLE
    void BeginBuildLevel(int newSeed, const String& plan);

    // Makes the next part of the level begun by BeginBuildLevel; returns true when it is whole @SCRIPTABLE
    bool ContinueBuild();

    // Returns true while a level begun by BeginBuildLevel is not whole yet @SCRIPTABLE
    bool IsBuilding() const;

    // Removes the castle @SCRIPTABLE
    void Clear();

    // Returns the destroyed share of all the barriers, 0..1 @SCRIPTABLE
    float GetDestruction() const;

    // Returns the number of barriers @SCRIPTABLE
    int GetStagesCount() const;

    // Returns the destroyed share of the barrier @SCRIPTABLE
    float GetStageDestruction(int stage) const;

    // Returns the world Y of the front of the barrier @SCRIPTABLE
    float GetStageFront(int stage) const;

    // Returns the world Y of the back of the barrier @SCRIPTABLE
    float GetStageBack(int stage) const;

    // Returns the width of the barrier, world units @SCRIPTABLE
    float GetStageWidth(int stage) const;

    // Returns the height of the barrier, world units @SCRIPTABLE
    float GetStageHeight(int stage) const;

    // Returns the layout name of the barrier @SCRIPTABLE
    String GetStageName(int stage) const;

    // Returns the world X of the middle of the part of the barrier to break @SCRIPTABLE
    float GetStageCenterX(int stage) const;

    // Returns the height of the ground the barrier stands on @SCRIPTABLE
    float GetStageBase(int stage) const;

    // Returns true when the barrier runs across the whole field @SCRIPTABLE
    bool IsStageAcross(int stage) const;

    // Sets the quality: 0 low, 1 medium, 2 high - the frame, the shadows, the effects, the chips and the kit
    // placed; the kit and the fragments change with the next castle @SCRIPTABLE
    void SetQuality(int quality);

    // Sets how strong the powder of the castle goes off: the barrels and the crates of an early level blow up weaker,
    // 1 - as their materials say @SCRIPTABLE
    void SetBlastScale(float scale);

    // Sets the fuse of the bombs set off by a blast or a knock for the level, seconds; negative - chainFuse @SCRIPTABLE
    void SetChainFuse(float seconds);

    // Sets how a fire spreads on the level: seconds between its tries, the chance of a try, its reach in world
    // units; negative - fireSpreadTime, fireSpreadChance, fireReach @SCRIPTABLE
    void SetFireSpread(float step, float chance, float reach);

    // Sets protectAhead: the stages past the one in play stand static and take no damage until their turn @SCRIPTABLE
    void SetProtectAhead(bool protect);

    // Returns how many bombs burn their fuses now @SCRIPTABLE
    int GetLitCount() const;

    // Returns how hard the pieces have hit the ground and each other since the last call: weight by speed @SCRIPTABLE
    float TakeRumble();

    // Returns the height of the ground at the point, world units @SCRIPTABLE
    float GetGroundHeight(float x, float y) const;

    // Gives the rectangle the grid of the ground covers in the world; false while there is no ground
    bool GetTerrainRect(Vec2F& min, Vec2F& max) const;

    // Keeps the shadows sharp around this barrier and the ones behind it @SCRIPTABLE
    void SetFocusStage(int stage);

    // Sets off every powder barrel and crate left @SCRIPTABLE
    void DetonateExplosives();

    // The charges at the foot of the stage go off: puffs of dust and flashes round its structures, a moment before it is
    // brought down by CollapseStage @SCRIPTABLE
    void BurstStage(int stage);

    // The stage is taken: its chests open, its joints let go and what stands of it slumps into a heap; the pieces
    // freeze where they come to rest - static, never moved, damaged or updated again. Returns the seconds the
    // collapse takes @SCRIPTABLE
    float CollapseStage(int stage);

    // Removes the rubble lying around the point within the radius, world units: the battery clears its place. Returns
    // the pieces removed @SCRIPTABLE
    int ClearRubbleAround(float x, float y, float radius);

    // Returns the bounds of the whole site with the walls round it, as JSON {"x0","x1","y0","y1","top"}: top is the
    // height of its highest ground @SCRIPTABLE
    String GetSiteBox() const;

    // Returns how far the stage is knocked down, 0..1, 1 takes it: the mean over its structures of how far each is down.
    // A structure is down when its pieces knocked out of their places weigh the goal share of it and what still stands
    // of it is lower than doneHeight of its height @SCRIPTABLE
    float GetStageProgress(int stage, float goal) const;

    // Returns the pieces of the stage that count and how many of them are knocked out of their places, as JSON
    // {"pieces":0,"knocked":0} @SCRIPTABLE
    String GetStagePieces(int stage) const;

    // Returns the number of structures of the stage that count @SCRIPTABLE
    int GetStagePartsCount(int stage) const;

    // Returns the weight of the pieces of the stage to break, the sum of their weights @SCRIPTABLE
    float GetStageWeight(int stage) const;

    // Returns the hits on the stages waiting for their turn since the last call @SCRIPTABLE
    int TakeProtectedHits();

    // Returns the shots into the walls framing the site since the last call; a shot counts once @SCRIPTABLE
    int TakeHardHits();

    // Returns the number of the pieces frozen as rubble @SCRIPTABLE
    int GetRubbleCount() const;

    // Returns the number of the meshes the pieces are drawn with @SCRIPTABLE
    int GetMeshesCount() const;

    // Returns the number of the structures @SCRIPTABLE
    int GetPartsCount() const;

    // Returns the structure's stage of play @SCRIPTABLE
    int GetPartStage(int part) const;

    // Returns the number of pieces the castle was built of @SCRIPTABLE
    int GetPiecesCount() const;

    // Returns how many bodies of the physics world are awake now @SCRIPTABLE
    int GetAwakeBodies() const;

    // Returns the name of the layout of the last barrier @SCRIPTABLE
    String GetArchetype() const;

    // Returns the width of all the barriers, world units @SCRIPTABLE
    float GetWidth() const;

    // Returns the height of the tallest barrier, world units @SCRIPTABLE
    float GetHeight() const;

    // Returns the depth of all the barriers, world units @SCRIPTABLE
    float GetDepth() const;

    // Returns true while the stability check runs @SCRIPTABLE
    bool IsSweeping() const;

    // Returns the chests opened since the last call as JSON: the coins, the world position and where it is seen
    // through the view camera, from -1 to 1 across the view, y up: [{"coins":25,"x":0,"y":0,"z":0,"vx":0,"vy":0}] @SCRIPTABLE
    String TakeLootEvents();

    // Returns the chests not opened yet as JSON: [{"coins":25,"x":0,"y":0,"z":0,"vx":0,"vy":0}], see TakeLootEvents @SCRIPTABLE
    String GetChests() const;

    // Returns a random piece of the barrier still standing, heavier ones likelier, as JSON {"x":0,"y":0,"z":0,"vx":0,"vy":0}
    // (see TakeLootEvents), or {} when nothing stands: where to aim for a bot or a hint @SCRIPTABLE
    String PickTarget(int stage) const;

    // Returns where a good player aims at the stage, as PickTarget: a powder keg of it now and then, else the foot of its
    // least damaged structure on the side of the battery; for the bot of a skilled player @SCRIPTABLE
    String PickWeakSpot(int stage) const;

    // Returns where one of the pieces of the stage of a kind stands, as PickTarget, or {} without any: "bomb", "crate"
    // (powder), "chest", "rich" (the chest of the most coins first), "button", "ball", "wood", "timber", "front" (the
    // nearest to the battery first), "low" (the lowest first) or any piece; the index-th of them from the left, wrapping round.
    // For a scripted player @SCRIPTABLE
    String PickSpot(int stage, const String& what, int index) const;

    // Returns the coins in the chests not opened yet @SCRIPTABLE
    int GetLootLeft() const;

    // Returns the number of the chests not opened yet @SCRIPTABLE
    int GetChestsLeft() const;

    // Returns the number of the chests the stage was built with @SCRIPTABLE
    int GetStageChests(int stage) const;

    // Returns the number of the chests of the stage not opened yet @SCRIPTABLE
    int GetStageChestsLeft(int stage) const;

    // Returns where the world point is seen through the view camera as JSON {"x":0,"y":0,"depth":0}: x and y from -1
    // to 1 across the view from its center, y up; depth is the distance in front of the camera, below zero behind it @SCRIPTABLE
    String ProjectToView(float x, float y, float z) const;

    // Returns where the world point is seen through the view camera: x and y from -1 to 1, z the depth
    Vec3F ViewPoint(const Vec3F& point) const;

    // The saboteur: three charges laid inside the stage's heaviest structures, low, go off one after another; false when
    // nothing of the stage stands @SCRIPTABLE
    bool Sabotage(int stage);

    // A tornado sweeps through the stage for tornadoTime: it whirls the pieces it reaches around, lifts them, flings
    // them out from its top and wears down what still stands; false when one rages already @SCRIPTABLE
    bool SummonTornado(int stage);

    // Returns true while a tornado rages @SCRIPTABLE
    bool IsTornadoActive() const;

    // A prop of the land near the field becomes a body the shots, the blasts and the pieces move: drawn with its model,
    // placed by the palette, never damaged and never counted in the destruction; false when there are enough of them or
    // its place is taken (IsPropSpotFree). The model stands Z up one unit high at the point, turned by the yaw, scaled
    bool AddLooseProp(const Mesh3DAsset* model, const Vec3F& at, float yaw, const Vec3F& scale);

    // A loose prop of the land the scenery gives for the level: the castle keeps it and puts it again whenever it is
    // built anew for the same level (a retry); false as AddLooseProp
    bool AddSceneryProp(const Mesh3DAsset* model, const Vec3F& at, float yaw, const Vec3F& scale);

    // Forgets the loose props of the land given for the last level and takes them away
    void ClearSceneryProps();

    // The stretches where the road to the gate crosses water or a ditch deeper than a man: for each the bank before it
    // and the bank after it, on the ground, in pairs; the scenery lays drawbridges over them
    void GetRoadGaps(std::vector<Vec3F>& banks) const;

    // Returns true where a prop of the model, put the way AddLooseProp puts it, would stand clear of the pieces of the
    // castle and keep apart from the other loose props
    bool IsPropSpotFree(const Mesh3DAsset* model, const Vec3F& at, float yaw, const Vec3F& scale) const;

    // A check of the loose props for the tests, as JSON: {"count", "moved" - away from where they were put, "inPieces" -
    // standing in a piece of the castle, "pressed" - pairs standing in each other} @SCRIPTABLE
    String AuditLooseProps() const;

    // Returns the loose props as JSON: [{"x":0,"y":0,"z":0}], where they stand now @SCRIPTABLE
    String GetLooseProps() const;

    // Damages the pieces around the point and pushes them away, as a blast does; world units @SCRIPTABLE
    void ExplodeAt(float x, float y, float z, float radius, float damage, float impulse);

    // Wakes every piece up: a castle that stands still afterwards is stable @SCRIPTABLE
    void WakeAll();

    // Starts the stability check over the layouts from the barrier number first, count of them @SCRIPTABLE
    void StartSweep(int first, int count);

    // Returns the plastic joints bent and set in a new shape so far @SCRIPTABLE
    int GetBentJoints() const;

    // Returns the shards of glass alive now @SCRIPTABLE
    int GetShardsCount() const;

    // Parses a plan into the barriers and the ground of the level; false when it holds no barrier
    static bool ParsePlan(const String& plan, Vector<CastleArchitect::StagePlan>& plans, int& terrain, int& water,
                          float& trees, float& rocks);

    // Returns the loot events as JSON; views are where they are seen, see TakeLootEvents
    static String LootJson(const Vector<int>& coins, const Vector<Vec3F>& positions, const Vector<Vec3F>& views);

    // Returns the index of the piece the physics body belongs to, -1 when it is not a castle piece
    int FindPiece(b3BodyId body) const;

    // Is the body a boulder
    bool IsBoulder(b3BodyId body) const;

    // Is the body a boulder gone through to the front of the site
    bool IsBoulderThrough(b3BodyId body) const;

    // A shot launched anew - a spare one again - may set off a button again
    void ForgetShot(b3BodyId body);

    // Breaks the piece at once, whatever strength it has left
    void BreakPiece(int index);

    // Damages every piece around the center and pushes the rest away; all in world units
    void Explode(const Vec3F& center, float radius, float damage, float impulse);

    // Returns the radius of the biggest explosion since the last call at least as big as the radius asked, zero for
    // none; the nuke's show waits for it @SCRIPTABLE
    float TakeBigBlast(float atLeast);

    // Pushes the bodies around the center away without damaging them
    void Push(const Vec3F& center, float radius, float impulse);

    // Sets the flammable pieces around the point on fire
    void Ignite(const Vec3F& center, float radius);

    // Makes the structures of the stage blink green twice: where to aim next @SCRIPTABLE
    void FlashStage(int stage);

    // Sets the flammable pieces around the point on fire; world units @SCRIPTABLE
    void IgniteAround(float x, float y, float z, float radius);

    // Returns the number of pieces burning now @SCRIPTABLE
    int GetBurningCount() const;

    // Welds the pieces around the point next to the piece of the body to the holder: a harpoon drags them out
    // together. The welds are added to the list; returns their number
    int GrabAround(b3BodyId holder, b3BodyId body, const Vec3F& point, float radius, int count, std::vector<b3JointId>& joints);

    // Returns the number of indexes of the pieces; the pieces split off broken ones take new indexes
    int GetPieceSlots() const;

    // Returns true while the piece is in the game
    bool IsPieceAlive(int index) const;

    // Returns true for a piece of the walls framing the site still standing fixed
    bool IsPieceHard(int index) const;

    // Returns the middle of the piece in the world
    Vec3F GetPiecePosition(int index) const;

    // Returns the stage of play the piece belongs to
    int GetPieceStage(int index) const;

    // Returns the physics body of the piece
    b3BodyId GetPieceBody(int index) const;

    // Returns the smallest size of the piece, world units
    float GetPieceThickness(int index) const;

    // Returns true for timber, planks and boards
    bool IsPieceWood(int index) const;

    // Returns true for iron
    bool IsPieceMetal(int index) const;

    // Returns true for the bombs: barrels, powder, dynamite and gas
    bool IsPieceExplosive(int index) const;

    // Damages the piece; it breaks once the damage reaches its strength
    void DamagePieceBy(int index, float amount);

    // Mixes the color of the piece with the tint by the amount, 0..1, over its own shade
    void TintPiece(int index, const Color4& tint, float amount);

    // Adds the indexes of the pieces around the center whose bounds reach into the radius
    void FindPieces(const Vec3F& center, float radius, Vector<int>& pieces) const;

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
        int      material = 0;
        CastlePieceDef::Kind kind = CastlePieceDef::Kind::Brick;
        int      stage = 0;
        Vec3F    home;         // Where the body stood when built, world space
        Vec3F    upLocal;      // The axis of its body that stood upright at home
        Vec3F    center;       // Middle of the piece in the space of its body
        Vec3F    position;     // Middle of the piece in the world, as it was drawn last
        Vec3F    half;         // Half extents of a box piece, zero for the other shapes
        float    reach = 0.0f; // Half of its longest side
        float    strength = 1.0f;
        float    damage = 0.0f;
        float    weight = 1.0f;
        int      sourceVertex = 0; // First of its vertices in mVertices
        int      vertexCount = 0;
        int      chunk = 0;
        int      meshOffset = 0;   // First of its vertices in the mesh of its chunk
        int      firstIndex = 0;   // First of its triangles' indexes in the mesh of its chunk
        int      indexCount = 0;
        int      skinMeshOffset = -1; // First of its vertices in the mesh of the bending members, -1 when the palette places it
        int      slot = -1;        // Slot of a split off piece in the mesh of fragments
        int      bendJoint = -1;
        int      plastic[2] = { -1, -1 }; // Plastic joints of a segment of a metal member
        int      along = -1;              // Axis of its box a segment of a metal member runs along
        int      tile = 0;
        Color4   color;
        float    shade = 1.0f;
        float    burnLeft = 0.0f;
        float    burnTotal = 0.0f;
        int      burnLevel = 0;    // How burnt it is drawn, 0..kBurnLevels, kept in the alpha of its vertices
        float    spreadTimer = 0.0f;
        float    fuse = -1.0f;
        float    lit = -1.0f;      // Seconds the fuse of a bomb set off has left
        float    litTotal = 0.0f;
        float    litSpark = 0.0f;
        float    vent = -1.0f;   // Seconds a venting cylinder has left
        float    expire = -1.0f; // Time a shard goes at
        int      loot = 0;
        int      trigger = -1;   // The piece a button sets off when hit, -1 for the rest
        float    thrust = 1.0f;  // Scale of the jet of a venting cylinder
        float    lift = 0.0f;    // Speed a rocket's engine gains upwards every second of its jet, world units
        float    climb = 0.0f;   // Speed of a rocket's engine climbing now
        int      generation = 0; // 1 for a shard of a pane, 2 for a shard of a shard
        int      outline = -1;   // Shape of a shard in mOutlines
        int      skinFirst = 0;  // Its vertices that follow the segments it is joined to, in mSkin
        int      skinCount = 0;
        int      part = 0;
        float    collapse = -1.0f; // Time its taken stage started to slump at
        float    vanish = -1.0f;   // Time a piece trimmed off a heap starts to shrink at
        Vec3F    hitPoint;       // Where it was hit last, world space
        Vec3F    hitVelocity;    // How fast the thing that hit it moved into it
        bool     hit = false;
        bool     alive = false;
        bool     awake = false;
        bool     cracked = false;
        bool     counted = false;
        bool     burning = false;
        bool     fixed = false;
        bool     ashen = false;    // Burnt out: it crumbles to ash where it lies
        bool     loose = false;    // A prop: moved and broken by anything, never counted
        bool     scenery = false;  // ... given by the scenery for the level
        bool     charred = false;
        bool     decor = false;
        bool     passing = false; // Goes to dust once its stage is taken
        bool     rubble = false;  // Frozen for good as a heap of a taken stage

        bool operator==(const Piece& other) const { return false; }
    };

    struct Joint
    {
        b3JointId id = {};
        CastleJointDef::Kind kind = CastleJointDef::Kind::Weld;
        float     torque = 0.0f; // Threshold it was made with
        float     force = 0.0f;
        float     bent = 0.0f;   // Radians a plastic joint has bent by for good
        float     maxBend = 1.4f;
        float     still = 0.0f;  // Seconds a flowing plastic joint has stood still
        b3Quat    rest = {};     // Turn of its second frame as built
        bool      yielded = false;
        bool      flowing = false;
        bool      alive = false;

        bool operator==(const Joint& other) const { return false; }
    };

    // Pieces drawn by one mesh
    struct Chunk
    {
        Ref<Mesh> mesh;
        int       firstVertex = 0;
        bool      glass = false; // Holds glass, drawn again by the glass pass

        bool operator==(const Chunk& other) const { return false; }
    };

    // A stage of play, or one structure of it
    struct Stage
    {
        Vec3F min;
        Vec3F max;
        Vec3F zoneMin;
        Vec3F zoneMax;
        float base = 0.0f;
        bool  across = false;
        float total = 0.0f;
        float destroyed = 0.0f;
        int   stage = 0;
        bool  taken = false;
        float standing = 0.0f; // Weight of its pieces still in their places, of this frame
        float top = 0.0f;      // Height under which nearly all of them stand
        float goalScale = 1.0f;
        bool  topples = false;
        String name;

        bool operator==(const Stage& other) const { return false; }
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

    // A looping fire effect kept on a burning piece: its emitters spread along the piece
    struct FireView
    {
        Ref<Actor> actor;
        Vector<Ref<ParticlesEmitterComponent>> emitters;
        Vector<float> rates;  // Particles a second of the emitters as made
        Vector<int>   limits;
        int           piece = -1; // The burning piece it shows

        bool operator==(const FireView& other) const { return false; }
    };

    struct Blast
    {
        Vec3F position;
        float radius = 0.0f;
        float damage = 0.0f;
        float impulse = 0.0f;
        float ignite = 0.6f;
        float delay = 0.0f;
        int   stage = -1;

        bool operator==(const Blast& other) const { return false; }
    };

    // A vertex of a segment of a metal member pulled to the segment it is joined to, so the member bends smoothly
    struct SkinVertex
    {
        int   owner = -1;
        int   vertex = 0;   // Of the piece, from its first vertex
        int   neighbour = -1;
        int   joint = -1;
        Vec3F position;     // In the space of the neighbour
        Vec3F normal;
        float weight = 0.5f;

        bool operator==(const SkinVertex& other) const { return false; }
    };

    // The shape of a shard of glass: a polygon in the plane of two axes of its body
    struct Outline
    {
        Vector<Vec2F> polygon;
        Vec3F u;
        Vec3F v;
        float halfThickness = 1.0f;
        Vec2F paneHalf;     // Half extents of the pane it came from
        Vec2F offset;       // Where its center lay on that pane

        bool operator==(const Outline& other) const { return false; }
    };

    struct Loot
    {
        int   coins = 0;
        Vec3F position;

        bool operator==(const Loot& other) const { return false; }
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
        int   splits = 0;
        int   tornJoints = 0;
        int   bent = 0;
        int   debris = 0;
        int   burning = 0;
        int   drawCalls = 0;
    };

private:
    CastleBlueprint mBlueprint;

    Vector<Piece>  mPieces;
    Vector<Joint>  mJoints;
    Vector<Chunk>  mChunks;
    Vector<Stage>  mStages;
    Vector<Stage>  mParts;  // The structures
    Vector<Debris> mDebris; // Pool of chips: bodies made once, switched on and off
    Vector<Flag>   mFlags;
    Vector<Blast>  mBlasts; // Explosions set off and waiting for their moment

    // A tornado sweeping through a stage
    struct Tornado
    {
        bool       active = false;
        int        stage = 0;
        float      time = 0.0f;
        float      angle = 0.0f;
        float      fading = -1.0f; // Seconds since it ended, while its funnel dies down
        float      boltTimer = 0.0f;
        float      debrisTimer = 0.0f;
        float      storm = 0.0f;
        float      centerX = 0.0f; // Its way, taken from the stage when it came: a fallen stage has no bounds
        float      halfWidth = 0.0f;
        float      front = 0.0f;
        float      back = 0.0f;
        Vec3F      position;
        Ref<Actor> view;

        bool operator==(const Tornado& other) const { return false; }
    };
    Tornado mTornado;
    Vector<int>    mCollapsing; // Pieces of the taken stages slumping and not frozen yet
    Vector<int>    mVanishing;  // Rubble trimmed off the heaps, shrinking away
    Vector<int>    mBurning;
    Vector<int>    mLit;      // Bombs burning their fuses
    Vector<FireView> mFires;
    Vector<int>    mFlowing;  // Plastic joints yielding now
    Vector<int>    mShards;   // Shards of glass alive
    Vector<int>    mVenting;  // Cylinders venting
    Vector<Outline> mOutlines;
    Vector<Loot>   mLoot;     // Chests opened and not taken yet
    std::vector<SkinVertex> mSkin;
    std::vector<b3BodyId>   mShardBodies; // Bodies of shards gone, switched off and waiting for the next ones
    std::vector<float>      mStandingBins; // Weight still standing of every structure by heights, of this frame

    // The landform under the site: its raised grounds (the structures standing at one height and the yard between
    // them), the outer line and the bounds of the site
    struct Plateau
    {
        float x0 = 0.0f, x1 = 0.0f, y0 = 0.0f, y1 = 0.0f, base = 0.0f;
        bool  line = false; // The outer line stands on it: the battery comes up onto it
    };
    std::vector<Plateau> mPlateaus;
    float mSiteX0 = 0.0f;
    float mSiteX1 = 0.0f;
    float mSiteY0 = 0.0f;
    float mSiteY1 = 0.0f;
    float mSiteTop = 0.0f;
    float mLineX0 = 0.0f;
    float mLineX1 = 0.0f;
    float mLineY = 0.0f;
    float mLineBack = 0.0f;

    std::vector<PieceVertex> mVertices;    // Vertices of all pieces in the spaces of their bodies
    std::vector<int>         mBodyToPiece; // Box3D body index to piece index plus one
    std::vector<int>         mFreeSlots;   // Free slots of the mesh of fragments
    Ref<Mesh>                mSplinterMesh; // The splinter cards of the fragments, slot for slot with their mesh
    std::vector<RectF>       mTiles;       // Parts of the texture the tiles of the strip take

    Ref<Mesh> mDebrisMesh;
    Ref<Mesh> mPropMesh;                // The pieces drawn with models of the props, in the spaces of their bodies
    std::vector<Vertex>      mPropVertices; // ... their vertices and triangles, kept to add props to
    std::vector<VertexIndex> mPropIndexes;
    bool      mPropMeshDirty = false;
    int       mLooseProps = 0;
    float     mBigBlast = 0.0f;

    // The dressing of the yards kept by BuildDecor, made loose props once the pieces of the castle are built
    // The box of a prop of the model put at the point: its middle and half extents in its own turn
    static void PropBox(const Mesh3DAsset& model, const Vec3F& at, float yaw, const Vec3F& scale, Vec3F& center, Vec3F& half);

    // The box in the world of a piece as it stands now
    void PieceBounds(const Piece& piece, Vec3F& low, Vec3F& high) const;

    // Returns true when the point is on the road or a path of the site, or nearer to it than the margin
    bool IsOnGroundWay(const Vec2F& at, float margin) const;

    struct PendingProp
    {
        const Mesh3DAsset* model = nullptr;
        Vec3F position;
        float yaw = 0.0f;
        Vec3F scale;

        bool operator==(const PendingProp& other) const { return false; }
    };
    std::vector<PendingProp> mPendingProps;
    std::vector<PendingProp> mSceneryProps; // The scenery's for this level, put after the yards' on every build
    Ref<Mesh> mClothMesh;
    Ref<Mesh> mSkinMesh;                // The bending members of steel: their vertices are moved in the world
    Ref<RenderDataBuffer> mPalette;     // Four elements a piece the vertex shader places it by: the rows of its turn and
                                        // scale with its place, then its shade and how burnt it is
    bool      mPaletteDirty = false;    // The palette has changed since it was sent to draw
    int       mFragmentChunk = -1;
    bool      mHasGlass = false;      // Some pieces are of glass: the scene pass draws them see-through
    bool      mGlassShown = false;    // The scene pass is given the way to draw the glass
    bool      mGroundShown = false;   // The scene pass is given the ways to draw the ground and the decor with holes
    int       mDrawnFrame = -1;       // The frame the castle was last drawn in
    int       mRubbleChunk = -1;  // Mesh the frozen fragments are moved to, out of the slots of the fragments
    int       mRubbleVertices = 0;
    int       mRubbleTriangles = 0;
    int       mRubbleCount = 0;
    int       mProtectedHits = 0;
    int       mHardHits = 0;         // Shots into the framing walls since they were taken
    std::vector<uint64_t> mHardHitters; // Bodies of the shots counted in mHardHits: a shot counts once, however it bounces
    int       mHardPart = -1;        // The framing wall glowing after a hit ...
    float     mHardFlashEnd = -1.0f; // ... till this time
    float     mHardGlow = 0.0f;
    int       mFragmentSlotsUsed = 0;
    int       mActiveDebris = 0;

    b3BodyId mAnchor = {};      // Static body the posts are welded to
    bool     mHasAnchor = false;

    int         mTerrain = 0;           // 0 field, 1 terraces, 2 cliff, 3 hills, 4 mounds, 5 valley; the landforms the site
                                        // stands on: 6 hilltop, 7 ridge, 8 crag, 9 mountain, 10 pass, 11 banks, 12 hillfort
    int         mWater = 0;             // 0 none, 1 moat, 2 river, 3 lakes
    float       mTrees = 1.0f;          // Density of the kit of the level
    float       mRocks = 1.0f;
    float       mBlastScale = 1.0f;
    float       mLevelFuse = -1.0f;
    float       mLevelFireStep = -1.0f;
    float       mLevelFireChance = -1.0f;
    float       mLevelFireReach = -1.0f;
    bool        mDirectDamage = false; // The damage dealt now comes from a shot straight into the piece
    int         mDamageStage = -1;     // Stage of the blast or the piece dealing the damage now; -1 none of them
    uint64_t    mDamageShot = 0;       // Body of the shot dealing the damage now, 0 none
    std::vector<uint64_t> mTriggerShots; // Shots that set off a button: one each, however they bounce
    float       mRumble = 0.0f;
    Vector<Ref<Mesh>> mDecorMeshes;    // Casters first
    Vector<AABB>      mDecorBounds;    // Of every mesh: a mesh is a patch of the land, the ones out of the view are not drawn
    Vector<int>       mDecorCut;       // Of every mesh: 1 when its tiles have holes, drawn by the cut-out material after the rest
    int         mDecorCasters = 0;
    Ref<Mesh>   mWaterMesh;
    std::vector<b3BodyId> mDecorBodies;
    Ref<Mesh>   mTerrainMesh;
    bool        mTerrainWhole = false; // The ground is built to its end: its decor and water go on it
    Vector<float>   mTerrainYards;          // How much of a yard every point of the ground is, while it is built
    TerrainErosion* mErosion = nullptr;     // The rain wearing the ground being built
    Vector<Ref<Mesh>> mTerrainPatches; // The ground cut in patches: the ones out of the view are not drawn
    Vector<AABB>      mTerrainPatchBounds;
    b3BodyId    mTerrainBody = {};
    b3MeshData* mTerrainData = nullptr;
    Vector<float> mHeights;             // Heights of the ground grid by rows along X
    int         mTerrainColumns = 0;
    int         mTerrainRows = 0;
    Vec2F       mTerrainCorner;         // World XY of the first point of the grid

    Castle* mSelf = nullptr; // The component the runtime state belongs to; differs in a clone of it

    Vec3F mOrigin;
    float mTime = 0.0f;
    int   mFocusStage = 0;

    UInt64 mLastHitsSignature = 0;
    int    mDebrisThisFrame = 0;
    float  mLastDust = -1.0f;
    int    mFlashStage = -1;      // The stage blinking now, and since when
    float  mFlashStart = 0.0f;
    float  mStageGlow = 0.0f;
    float  mDebrisWood = 0.0f;    // The breaks of the last moments by their sizes: the rustle and the crumble of the debris
    float  mDebrisStone = 0.0f;
    Vec3F  mDebrisSpot;
    float  mLastRustle = -1.0f;
    float  mLastCrumble = -1.0f;
    int    mEffectsThisFrame = 0;

    float  mStatsTimer = 0.0f;
    float  mDrawTime = 0.0f;
    Stats  mStats;
    Timer  mFrameTimer;

    int    mBuildStep = -1;    // The next part of a level built a part at a time; -1 - none is being built
    int    mBuildSeed = 0;
    std::vector<CastleArchitect::StagePlan> mBuildPlans;
    Timer  mBuildTimer;        // The time the parts of the level take, for the log
    float  mBuildCleared = 0.0f;
    String mBuildTimes;

    int   mProjectSubsteps = 0; // Sub-steps of the project settings, given back when the castle goes

    int   mSweepIndex = -1;
    bool  mSweepBuilding = false;
    float mSweepTime = 0.0f;
    int   mSweepUnstable = 0;
    int   mTornJoints = 0;
    int   mTornTies = 0;
    int   mBentJoints = 0;
    int   mShardsThisFrame = 0;
    int   mLootLeft = 0;
    int   mChestsLeft = 0;
    Vector<int> mStageChests;     // Chests of every stage as built
    Vector<int> mStageChestsLeft; // ... and not opened yet

private:
    void OnStart() override;
    void OnUpdate(float dt) override;
    void OnFixedUpdate(float dt) override;
    void OnDraw() override;
    void DrawGlass();
    void DrawGround();

    // The patches of the ground over the world rectangle drawn with the material, for their colors to be baked
    int BakeGround(const Ref<Material>& material, const Vec2F& low, const Vec2F& high);
    void DrawDecor(const Ref<Material>& material, int count, int cut);
    void OnRemoveFromScene() override;
    void Forget();
    void SetDefaultMaterials();

    void Build(int newSeed, const Vector<CastleArchitect::StagePlan>& plans);
    void ReadPlan(int newSeed, const String& plan, Vector<CastleArchitect::StagePlan>& plans);
    bool BuildGround(int newSeed, const Vector<CastleArchitect::StagePlan>& plans);
    bool LayLevel(int newSeed, const Vector<CastleArchitect::StagePlan>& plans);
    void BuildDecorPart();
    void BuildStructures();
    void NoteBuildTime(const char* part, float start);
    void BuildPieces();
    void BuildPiece(int index, const CastlePieceDef& def, std::vector<UInt>& indexes);
    void BuildChunks(const std::vector<int>& firstIndexes, const std::vector<UInt>& indexes);
    void BuildFragmentChunk();
    void BuildJoints();
    void BuildFlags();
    void FillCloth();
    void Settle();

    const CastleMaterialInfo& MaterialOf(int material) const;
    Color4 PieceColor(const CastlePieceDef& def) const;
    float  PieceWeight(const CastlePieceDef& def) const;
    RectF  TileRect(int tile) const;
    CastleGeometry::Look LookOf(int material) const;
    CastleGeometry::Look LookOfPiece(int material, int tile) const;
    b3BodyId MakeBody(const Vec3F& position, const Quat& rotation, bool fixed);
    bool IsWood(int material) const;
    void RetilePiece(Piece& piece, int tile);

    void BuildTerrain();
    bool ShapeTerrain();
    void StartErosion(bool background);
    bool IsErosionDone() const;
    void FinishErosion();
    void DropErosion();
    void FinishTerrain();
    void ClearTerrain();
    float TerrainProfile(float x, float y, float& yard, float& clear) const;
    void BakeGroundFields();
    void BakeGroundPaint();
    std::vector<std::vector<Vec2F>> mGroundWays; // The road and the paths painted on the ground, world points
    std::vector<float>              mGroundWayWidths;
    void DumpTerrain(const Vector<float>& yards) const;
    void MeasureLand();
    float LandformHeight(float x, float y) const;
    float LandPlateaus(float x, float y) const;
    float LandEdge(float y, float side) const;
    void BuildDecor();
    void BuildWater();

    void SyncPieces();
    void WritePiece(Piece& piece, const b3WorldTransform& transform, float scale = 1.0f);
    void WriteLocal(Vertex* out, const Piece& piece, int index);
    void WritePalette(int index, const b3WorldTransform& transform, const Vec3F& pivot, float scale);
    void WritePaletteLook(int index);
    void HidePalette(int index);
    void EnsurePalette(int pieces);
    void BuildSkinMesh();
    float PieceTop(const Piece& piece, const b3WorldTransform& transform) const;
    void UpdateVanishing();
    void UpdateStanding();
    void HidePiece(Piece& piece);
    void PaintPiece(Piece& piece, float brightness);

    void ProcessHits();
    void ProcessJoints();
    void YieldJoint(int index);
    void StartFlow(int index);
    void TearJoint(int index);
    void UpdatePlastic(float dt);
    void BuildSkin(int piece, int neighbour, int joint, const Vec3F& anchor);
    void ApplySkin(const Piece& piece, Vertex* vertices);
    bool ShatterPane(const Piece& piece, const b3WorldTransform& transform, const Vec3F& velocity);
    bool ShatterShard(const Piece& piece, const b3WorldTransform& transform, const Vec3F& velocity);
    int  SpawnShard(const Piece& parent, const Outline& outline, const Vec3F& position, const b3Quat& rotation,
                    const Vec3F& velocity, const Vec3F& spin);
    int  PlaceFragment(Piece& piece, const std::vector<UInt>& indexes);

    // Writes the splinter cards of the fragment in the slot into their mesh, placed by the piece's palette entry; none
    // folds the slot
    void WriteSplinterSlot(int slot, int piece, const std::vector<PieceVertex>& vertices, const std::vector<UInt>& indexes);
    void RemoveQuietly(int index);
    void RetireBody(Piece& piece);
    b3BodyId TakeShardBody(const Vec3F& position, const b3Quat& rotation, const Vec3F& velocity, const Vec3F& spin);
    void UpdateShards();
    void UpdateVents(float dt);
    void UpdateBoulders();
    float GetSiteFront() const;
    void StartVent(int index);
    void FireTrigger(int index);
    void OpenChest(const Piece& piece);
    void SpawnCoins(const Vec3F& position, int count);
    void DamagePiece(int index, float amount);
    bool SplitPiece(const Piece& piece, const b3WorldTransform& transform, const Vec3F& velocity, const Vec3F& spin);
    int  SpawnFragment(const Piece& parent, const Vec3F& half, const Vec3F& position, const b3Quat& rotation,
                       const Vec3F& velocity, const Vec3F& spin, int cutAxis, float cutSide);
    bool SplitBlock(int index, const Piece& piece, const b3WorldTransform& transform, const Vec3F& velocity, const Vec3F& spin);
    int  SpawnBlockFragment(const Piece& parent, const CastlePieceDef& def, const Vector<Vec3F>& points, const Vec3F& position,
                            const b3Quat& rotation, const Vec3F& velocity, const Vec3F& spin);
    int  SpawnDebris(const Piece& piece, const Vec3F& velocity, int count, float scale); // The last chip, -1 for none
    int  TakeDebris();
    void UpdateDebris(float dt);
    void UpdateBlasts(float dt);

    // Moves the tornado along its way through the stage and grips the pieces it reaches
    void UpdateTornado(float dt);

    // Removes the tornado and its funnel at once
    void ClearTornado();

    // Plays the lightnings of the tornado's funnel
    void StrikeTornadoBolts(TornadoFunnel& funnel, float strength, float dt);

    // Tears chips up from the ground round the tornado's foot and whirls every chip it reaches
    void WhirlTornadoDebris(float strength, float dt);

    // The velocity the tornado wants of a body at the point: round it, in, up and out at its top; zero out of its reach
    Vec3F TornadoWind(const Vec3F& point, float strength, float& falloff) const;

    // A piece burnt out crumbles to ash where it lies: it shrinks away while a little ash falls from it
    void CrumbleToAsh(int index);

    // Appends the model fitted into the box, in the space of the body of the piece, to the vertices of mPropMesh
    void AddPropModel(const Mesh3DAsset& model, const Vec3F& boxMin, const Vec3F& boxMax, int piece);

    // Makes mPropMesh of the vertices gathered
    void MakePropMesh();

    // Adds the shape of a chest between the corners of its box to the vertices of the piece being built
    void AddChest(std::vector<UInt>& indexes, const Vec3F& min, const Vec3F& max, const Color4& color,
                  const CastleGeometry::Look& look);

    // The powder barrels get the model of the props instead of their prisms: their triangles in the chunks fold away and
    // the model fitted to each one goes into mPropMesh, placed by the palette like the rest
    void BuildPropMesh();
    void UpdateCollapse();
    void FreezePiece(int index);
    void MoveToRubbleChunk(Piece& piece);
    void ReleaseJoints(int stage);
    void ProtectStages();
    bool IsHard(const Piece& piece) const;
    void FlashHardWall(int part);
    void UpdateHardFlash();
    void StartBurning(int index);
    void UpdateFires(float dt);
    bool LightFuse(int index);
    void UpdateFuses(float dt);
    void UpdateFireViews();
    void SetBurnLevel(Piece& piece, int level);
    void CarryFire(const Piece& parent, int index);
    void UpdateBurnMaterial();
    void RaiseDust(int piece, const Vec3F& point, float speed);

    // Blinks the stage asked by FlashStage
    void UpdateStageFlash();

    // Counts a break into the noise of the debris near the point
    void AddDebrisNoise(const Vec3F& point, float size, bool wood);

    // Many breaks at once sound as the rustle of the debris and the crumble of the masonry, not as many one breaks
    void UpdateDebrisNoise(float dt);
    bool IsBurnShaded() const;
    void UpdateFlags(float dt);
    bool IsInert(const Piece& piece) const;
    void CountDestroyed(Piece& piece);
    void UpdateFocus();
    void UpdateStats(float frameTime, float updateTime);
    void UpdateSweep();
    void StartSweepCastle();
    void FinishSweepCastle();

    REF_COUNTERABLE_IMPL(Component);
};
// --- META ---

PRE_ENUM_META(CastleDecor::Place);

PRE_ENUM_META(CastleMaterialInfo::Fracture);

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

CLASS_BASES_META(CastleDecor)
{
    BASE_CLASS(ISerializable);
}
END_META;
CLASS_FIELDS_META(CastleDecor)
{
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().NAME(model);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(Place::Rock).NAME(place);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(150.0f).NAME(sizeMin);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(300.0f).NAME(sizeMax);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(1.0f).NAME(weight);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(false).NAME(collide);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(false).NAME(needles);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(false).NAME(textured);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().NAME(lod1);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().NAME(lod2);
}
END_META;
CLASS_METHODS_META(CastleDecor)
{
}
END_META;

CLASS_BASES_META(CastleMaterialInfo)
{
    BASE_CLASS(ISerializable);
}
END_META;
CLASS_FIELDS_META(CastleMaterialInfo)
{
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().NAME(name);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0).NAME(tile);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(1).NAME(tileVariants);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(-1).NAME(charTile);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(Color4(200, 196, 188, 255)).NAME(light);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(Color4(160, 156, 150, 255)).NAME(dark);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(2.0f).NAME(density);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.8f).NAME(friction);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.0f).NAME(restitution);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(6.0f).NAME(strength);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.45f).NAME(crack);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(Fracture::Split).NAME(fracture);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(1.8f).NAME(splitSize);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(2).NAME(chips);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(1.0f).NAME(chipScale);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(false).NAME(flammable);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(7.0f).NAME(burnTime);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.0f).NAME(bend);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.0f).NAME(explosionRadius);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.0f).NAME(explosionDamage);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.0f).NAME(explosionImpulse);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.6f).NAME(igniteShare);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(1.0f).NAME(fuseScale);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.0f).NAME(thrust);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.0f).NAME(plastic);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(80.0f).NAME(maxBend);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().NAME(breakEffect);
}
END_META;
CLASS_METHODS_META(CastleMaterialInfo)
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
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(50.0f).NAME(unit);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(2.9f).NAME(tieSpacing);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(1.0f).NAME(reliefScale);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().NAME(materials);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(true).NAME(startAsleep);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.15f).NAME(sleepSpeed);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0).NAME(settleSteps);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(240.0f).NAME(substepRate);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(1.2f).NAME(minImpact);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(40.0f).NAME(jointBreakForce);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(25.0f).NAME(jointBreakTorque);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(24.0f).NAME(tieBreakForce);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(14.0f).NAME(tieBreakTorque);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(12.0f).NAME(tieHertz);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(2.0f).NAME(tieDamping);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(14.0f).NAME(bendYieldTorque);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(3.5f).NAME(bendBreakFactor);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(90.0f).NAME(bendBreakForce);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(3.0f).NAME(bendHertz);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.6f).NAME(bendDamping);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(30.0f).NAME(plasticYieldTorque);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(160.0f).NAME(plasticTearForce);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(3.0f).NAME(plasticHertz);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.8f).NAME(plasticDamping);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(5.0f).NAME(plasticFlow);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(1.25f).NAME(plasticHarden);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.3f).NAME(plasticSettle);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.4f).NAME(plasticRest);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(25.0f).NAME(wreckedBend);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(14).NAME(maxShards);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(40).NAME(shardsPerFrame);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(5.0f).NAME(shardLifetime);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.45f).NAME(shardPush);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().NAME(lootEffect);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().NAME(ventEffect);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(12).NAME(coinsShown);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(Color4(255, 204, 60, 255)).NAME(coinColor);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().NAME(viewCamera);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(25.0f).NAME(woodHertz);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.9f).NAME(woodDamping);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(1.2f).NAME(boulderBrake);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.7f).NAME(charShade);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(12).NAME(splinterTeeth);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(75.0f).NAME(displacedDistance);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(false).NAME(protectAhead);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(4.0f).NAME(hardWallToughness);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(1.6f).NAME(hardWallFlash);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(240).NAME(maxFragments);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(70.0f).NAME(fragmentPush);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.35f).NAME(fragmentDamage);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(64).NAME(maxDebris);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(2.6f).NAME(debrisLifetime);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(16).NAME(debrisPerFrame);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(3).NAME(breakEffectsPerFrame);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.09f).NAME(chainDelay);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().NAME(explosionEffect);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.9f).NAME(chainFuse);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().NAME(fuseEffect);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(240.0f).NAME(collapseSpeed);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.35f).NAME(collapseInward);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.25f).NAME(collapseFoot);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.3f).NAME(collapseCrumble);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(170).NAME(collapseMaxFalling);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(1.6f).NAME(collapseSpin);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(240.0f).NAME(collapseRumble);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.5f).NAME(doneHeight);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(3.5f).NAME(rubbleSettle);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(150.0f).NAME(rubbleTrimHeight);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(1.2f).NAME(rubbleTrimSpread);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.45f).NAME(rubbleVanishTime);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().NAME(fireEffect);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(10).NAME(maxFires);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.7f).NAME(fireSpreadTime);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.4f).NAME(fireSpreadChance);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(40.0f).NAME(fireReach);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(1.3f).NAME(fuseTime);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(120.0f).NAME(fireSpan);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(3.0f).NAME(fireMaxScale);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(1.6f).NAME(fireBudget);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(1.0f).NAME(emberGlow);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().NAME(impactDust);
    FIELD().PUBLIC().DEFAULT_VALUE(190.0f).NAME(sabotageRadius);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(7.0f).NAME(sabotageDamage);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(1.2f).NAME(sabotageImpulse);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.6f).NAME(sabotageDelay);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.4f).NAME(sabotageInterval);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.22f).NAME(sabotageHeight);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(7).NAME(sabotageCharges);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().NAME(tornadoEffect);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().NAME(ashEffect);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().NAME(barrelModel);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(90).NAME(maxLooseProps);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(1.4f).NAME(loosePropStrength);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(1.2f).NAME(loosePropDensity);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(6.5f).NAME(tornadoTime);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(300.0f).NAME(tornadoRadius);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(1300.0f).NAME(tornadoHeight);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(1300.0f).NAME(tornadoSwirl);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(600.0f).NAME(tornadoPull);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(1500.0f).NAME(tornadoLift);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(1350.0f).NAME(tornadoFling);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(3.5f).NAME(tornadoGrip);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(5.0f).NAME(tornadoDamage);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(6.5f).NAME(tornadoSpin);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(2.4f).NAME(tornadoBolts);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(3.0f).NAME(tornadoBoltDamage);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.35f).NAME(tornadoBoltIgnite);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(18.0f).NAME(tornadoDebris);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(1.0f).NAME(tornadoStorm);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(3.5f).NAME(dustSpeed);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.08f).NAME(dustInterval);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().NAME(themes);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(Color4(230, 190, 80, 255)).NAME(poleColor);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().NAME(texture);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().NAME(splinterTexture);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(3).NAME(splinterCards);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.03f).NAME(tileMargin);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(5.0f).NAME(brickRim);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.74f).NAME(brickRimShade);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.45f).NAME(brickRimLean);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.05f).NAME(shadeJitter);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(160.0f).NAME(roofTileSize);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(600.0f).NAME(drawMargin);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(500.0f).NAME(shadowMargin);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(Vec3F(1.0f, 0.3f, 0.0f)).NAME(windDirection);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(900.0f).NAME(windStrength);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.35f).NAME(windGusts);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(1400.0f).NAME(windFlutter);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(500.0f).NAME(clothGravity);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(5.0f).NAME(looseClothTime);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(Color4(124, 190, 92, 255)).NAME(grassColor);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(Color4(190, 172, 128, 255)).NAME(dirtColor);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(Color4(150, 142, 132, 255)).NAME(rockColor);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(150.0f).NAME(terrainCell);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(12000.0f).NAME(terrainExtent);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(650.0f).NAME(terrainSlope);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(300.0f).NAME(yardMargin);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(1.2f).NAME(terrainErosion);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(520.0f).NAME(hillHeight);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(2200.0f).NAME(hillSize);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().NAME(decor);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().NAME(decorPalette);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(1.0f).NAME(decorDensity);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(420.0f).NAME(treeSpacing);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(900.0f).NAME(rockSpacing);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(1400.0f).NAME(decorLodNear);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(2800.0f).NAME(decorLodFar);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(380000).NAME(decorVertexBudget);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(6500.0f).NAME(decorReach);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(120.0f).NAME(cliffRise);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(-40.0f).NAME(waterLevel);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(170.0f).NAME(waterDepth);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(340.0f).NAME(moatWidth);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(Color4(92, 152, 142, 255)).NAME(waterColor);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(4.0f).NAME(rumbleSpeed);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SCRIPTABLE_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(false).NAME(logStats);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0).NAME(sweepCastles);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0).NAME(sweepFrom);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(1).NAME(sweepFirstSeed);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(5.0f).NAME(sweepSeconds);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.016667f).NAME(sweepStep);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(4).NAME(sweepSubsteps);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(12).NAME(sweepStepsPerFrame);
    FIELD().PRIVATE().NAME(mBlueprint);
    FIELD().PRIVATE().NAME(mPieces);
    FIELD().PRIVATE().NAME(mJoints);
    FIELD().PRIVATE().NAME(mChunks);
    FIELD().PRIVATE().NAME(mStages);
    FIELD().PRIVATE().NAME(mParts);
    FIELD().PRIVATE().NAME(mDebris);
    FIELD().PRIVATE().NAME(mFlags);
    FIELD().PRIVATE().NAME(mBlasts);
    FIELD().PRIVATE().NAME(mTornado);
    FIELD().PRIVATE().NAME(mCollapsing);
    FIELD().PRIVATE().NAME(mVanishing);
    FIELD().PRIVATE().NAME(mBurning);
    FIELD().PRIVATE().NAME(mLit);
    FIELD().PRIVATE().NAME(mFires);
    FIELD().PRIVATE().NAME(mFlowing);
    FIELD().PRIVATE().NAME(mShards);
    FIELD().PRIVATE().NAME(mVenting);
    FIELD().PRIVATE().NAME(mOutlines);
    FIELD().PRIVATE().NAME(mLoot);
    FIELD().PRIVATE().NAME(mSkin);
    FIELD().PRIVATE().NAME(mShardBodies);
    FIELD().PRIVATE().NAME(mStandingBins);
    FIELD().PRIVATE().NAME(mPlateaus);
    FIELD().PRIVATE().DEFAULT_VALUE(0.0f).NAME(mSiteX0);
    FIELD().PRIVATE().DEFAULT_VALUE(0.0f).NAME(mSiteX1);
    FIELD().PRIVATE().DEFAULT_VALUE(0.0f).NAME(mSiteY0);
    FIELD().PRIVATE().DEFAULT_VALUE(0.0f).NAME(mSiteY1);
    FIELD().PRIVATE().DEFAULT_VALUE(0.0f).NAME(mSiteTop);
    FIELD().PRIVATE().DEFAULT_VALUE(0.0f).NAME(mLineX0);
    FIELD().PRIVATE().DEFAULT_VALUE(0.0f).NAME(mLineX1);
    FIELD().PRIVATE().DEFAULT_VALUE(0.0f).NAME(mLineY);
    FIELD().PRIVATE().DEFAULT_VALUE(0.0f).NAME(mLineBack);
    FIELD().PRIVATE().NAME(mVertices);
    FIELD().PRIVATE().NAME(mBodyToPiece);
    FIELD().PRIVATE().NAME(mFreeSlots);
    FIELD().PRIVATE().NAME(mSplinterMesh);
    FIELD().PRIVATE().NAME(mTiles);
    FIELD().PRIVATE().NAME(mDebrisMesh);
    FIELD().PRIVATE().NAME(mPropMesh);
    FIELD().PRIVATE().NAME(mPropVertices);
    FIELD().PRIVATE().NAME(mPropIndexes);
    FIELD().PRIVATE().DEFAULT_VALUE(false).NAME(mPropMeshDirty);
    FIELD().PRIVATE().DEFAULT_VALUE(0).NAME(mLooseProps);
    FIELD().PRIVATE().DEFAULT_VALUE(0.0f).NAME(mBigBlast);
    FIELD().PRIVATE().NAME(mPendingProps);
    FIELD().PRIVATE().NAME(mSceneryProps);
    FIELD().PRIVATE().NAME(mClothMesh);
    FIELD().PRIVATE().NAME(mSkinMesh);
    FIELD().PRIVATE().NAME(mPalette);
    FIELD().PRIVATE().DEFAULT_VALUE(false).NAME(mPaletteDirty);
    FIELD().PRIVATE().DEFAULT_VALUE(-1).NAME(mFragmentChunk);
    FIELD().PRIVATE().DEFAULT_VALUE(false).NAME(mHasGlass);
    FIELD().PRIVATE().DEFAULT_VALUE(false).NAME(mGlassShown);
    FIELD().PRIVATE().DEFAULT_VALUE(false).NAME(mGroundShown);
    FIELD().PRIVATE().DEFAULT_VALUE(-1).NAME(mDrawnFrame);
    FIELD().PRIVATE().DEFAULT_VALUE(-1).NAME(mRubbleChunk);
    FIELD().PRIVATE().DEFAULT_VALUE(0).NAME(mRubbleVertices);
    FIELD().PRIVATE().DEFAULT_VALUE(0).NAME(mRubbleTriangles);
    FIELD().PRIVATE().DEFAULT_VALUE(0).NAME(mRubbleCount);
    FIELD().PRIVATE().DEFAULT_VALUE(0).NAME(mProtectedHits);
    FIELD().PRIVATE().DEFAULT_VALUE(0).NAME(mHardHits);
    FIELD().PRIVATE().NAME(mHardHitters);
    FIELD().PRIVATE().DEFAULT_VALUE(-1).NAME(mHardPart);
    FIELD().PRIVATE().DEFAULT_VALUE(-1.0f).NAME(mHardFlashEnd);
    FIELD().PRIVATE().DEFAULT_VALUE(0.0f).NAME(mHardGlow);
    FIELD().PRIVATE().DEFAULT_VALUE(0).NAME(mFragmentSlotsUsed);
    FIELD().PRIVATE().DEFAULT_VALUE(0).NAME(mActiveDebris);
    FIELD().PRIVATE().NAME(mAnchor);
    FIELD().PRIVATE().DEFAULT_VALUE(false).NAME(mHasAnchor);
    FIELD().PRIVATE().DEFAULT_VALUE(0).NAME(mTerrain);
    FIELD().PRIVATE().DEFAULT_VALUE(0).NAME(mWater);
    FIELD().PRIVATE().DEFAULT_VALUE(1.0f).NAME(mTrees);
    FIELD().PRIVATE().DEFAULT_VALUE(1.0f).NAME(mRocks);
    FIELD().PRIVATE().DEFAULT_VALUE(1.0f).NAME(mBlastScale);
    FIELD().PRIVATE().DEFAULT_VALUE(-1.0f).NAME(mLevelFuse);
    FIELD().PRIVATE().DEFAULT_VALUE(-1.0f).NAME(mLevelFireStep);
    FIELD().PRIVATE().DEFAULT_VALUE(-1.0f).NAME(mLevelFireChance);
    FIELD().PRIVATE().DEFAULT_VALUE(-1.0f).NAME(mLevelFireReach);
    FIELD().PRIVATE().DEFAULT_VALUE(false).NAME(mDirectDamage);
    FIELD().PRIVATE().DEFAULT_VALUE(-1).NAME(mDamageStage);
    FIELD().PRIVATE().DEFAULT_VALUE(0).NAME(mDamageShot);
    FIELD().PRIVATE().NAME(mTriggerShots);
    FIELD().PRIVATE().DEFAULT_VALUE(0.0f).NAME(mRumble);
    FIELD().PRIVATE().NAME(mDecorMeshes);
    FIELD().PRIVATE().NAME(mDecorBounds);
    FIELD().PRIVATE().NAME(mDecorCut);
    FIELD().PRIVATE().DEFAULT_VALUE(0).NAME(mDecorCasters);
    FIELD().PRIVATE().NAME(mWaterMesh);
    FIELD().PRIVATE().NAME(mDecorBodies);
    FIELD().PRIVATE().NAME(mTerrainMesh);
    FIELD().PRIVATE().DEFAULT_VALUE(false).NAME(mTerrainWhole);
    FIELD().PRIVATE().NAME(mTerrainYards);
    FIELD().PRIVATE().DEFAULT_VALUE(nullptr).NAME(mErosion);
    FIELD().PRIVATE().NAME(mTerrainPatches);
    FIELD().PRIVATE().NAME(mTerrainPatchBounds);
    FIELD().PRIVATE().NAME(mTerrainBody);
    FIELD().PRIVATE().DEFAULT_VALUE(nullptr).NAME(mTerrainData);
    FIELD().PRIVATE().NAME(mHeights);
    FIELD().PRIVATE().DEFAULT_VALUE(0).NAME(mTerrainColumns);
    FIELD().PRIVATE().DEFAULT_VALUE(0).NAME(mTerrainRows);
    FIELD().PRIVATE().NAME(mTerrainCorner);
    FIELD().PRIVATE().DEFAULT_VALUE(nullptr).NAME(mSelf);
    FIELD().PRIVATE().NAME(mOrigin);
    FIELD().PRIVATE().DEFAULT_VALUE(0.0f).NAME(mTime);
    FIELD().PRIVATE().DEFAULT_VALUE(0).NAME(mFocusStage);
    FIELD().PRIVATE().DEFAULT_VALUE(0).NAME(mLastHitsSignature);
    FIELD().PRIVATE().DEFAULT_VALUE(0).NAME(mDebrisThisFrame);
    FIELD().PRIVATE().DEFAULT_VALUE(-1.0f).NAME(mLastDust);
    FIELD().PRIVATE().DEFAULT_VALUE(-1).NAME(mFlashStage);
    FIELD().PRIVATE().DEFAULT_VALUE(0.0f).NAME(mFlashStart);
    FIELD().PRIVATE().DEFAULT_VALUE(0.0f).NAME(mStageGlow);
    FIELD().PRIVATE().DEFAULT_VALUE(0.0f).NAME(mDebrisWood);
    FIELD().PRIVATE().DEFAULT_VALUE(0.0f).NAME(mDebrisStone);
    FIELD().PRIVATE().NAME(mDebrisSpot);
    FIELD().PRIVATE().DEFAULT_VALUE(-1.0f).NAME(mLastRustle);
    FIELD().PRIVATE().DEFAULT_VALUE(-1.0f).NAME(mLastCrumble);
    FIELD().PRIVATE().DEFAULT_VALUE(0).NAME(mEffectsThisFrame);
    FIELD().PRIVATE().DEFAULT_VALUE(0.0f).NAME(mStatsTimer);
    FIELD().PRIVATE().DEFAULT_VALUE(0.0f).NAME(mDrawTime);
    FIELD().PRIVATE().NAME(mStats);
    FIELD().PRIVATE().NAME(mFrameTimer);
    FIELD().PRIVATE().DEFAULT_VALUE(-1).NAME(mBuildStep);
    FIELD().PRIVATE().DEFAULT_VALUE(0).NAME(mBuildSeed);
    FIELD().PRIVATE().NAME(mBuildPlans);
    FIELD().PRIVATE().NAME(mBuildTimer);
    FIELD().PRIVATE().DEFAULT_VALUE(0.0f).NAME(mBuildCleared);
    FIELD().PRIVATE().NAME(mBuildTimes);
    FIELD().PRIVATE().DEFAULT_VALUE(0).NAME(mProjectSubsteps);
    FIELD().PRIVATE().DEFAULT_VALUE(-1).NAME(mSweepIndex);
    FIELD().PRIVATE().DEFAULT_VALUE(false).NAME(mSweepBuilding);
    FIELD().PRIVATE().DEFAULT_VALUE(0.0f).NAME(mSweepTime);
    FIELD().PRIVATE().DEFAULT_VALUE(0).NAME(mSweepUnstable);
    FIELD().PRIVATE().DEFAULT_VALUE(0).NAME(mTornJoints);
    FIELD().PRIVATE().DEFAULT_VALUE(0).NAME(mTornTies);
    FIELD().PRIVATE().DEFAULT_VALUE(0).NAME(mBentJoints);
    FIELD().PRIVATE().DEFAULT_VALUE(0).NAME(mShardsThisFrame);
    FIELD().PRIVATE().DEFAULT_VALUE(0).NAME(mLootLeft);
    FIELD().PRIVATE().DEFAULT_VALUE(0).NAME(mChestsLeft);
    FIELD().PRIVATE().NAME(mStageChests);
    FIELD().PRIVATE().NAME(mStageChestsLeft);
    FIELD().PRIVATE().NAME(mGroundWays);
    FIELD().PRIVATE().NAME(mGroundWayWidths);
}
END_META;
CLASS_METHODS_META(Castle)
{

    FUNCTION().PUBLIC().CONSTRUCTOR();
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(void, Generate, int, int);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(void, BuildLevel, int, const String&);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(void, BeginBuildLevel, int, const String&);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(bool, ContinueBuild);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(bool, IsBuilding);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(void, Clear);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(float, GetDestruction);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(int, GetStagesCount);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(float, GetStageDestruction, int);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(float, GetStageFront, int);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(float, GetStageBack, int);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(float, GetStageWidth, int);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(float, GetStageHeight, int);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(String, GetStageName, int);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(float, GetStageCenterX, int);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(float, GetStageBase, int);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(bool, IsStageAcross, int);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(void, SetQuality, int);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(void, SetBlastScale, float);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(void, SetChainFuse, float);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(void, SetFireSpread, float, float, float);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(void, SetProtectAhead, bool);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(int, GetLitCount);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(float, TakeRumble);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(float, GetGroundHeight, float, float);
    FUNCTION().PUBLIC().SIGNATURE(bool, GetTerrainRect, Vec2F&, Vec2F&);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(void, SetFocusStage, int);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(void, DetonateExplosives);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(void, BurstStage, int);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(float, CollapseStage, int);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(int, ClearRubbleAround, float, float, float);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(String, GetSiteBox);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(float, GetStageProgress, int, float);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(String, GetStagePieces, int);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(int, GetStagePartsCount, int);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(float, GetStageWeight, int);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(int, TakeProtectedHits);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(int, TakeHardHits);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(int, GetRubbleCount);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(int, GetMeshesCount);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(int, GetPartsCount);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(int, GetPartStage, int);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(int, GetPiecesCount);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(int, GetAwakeBodies);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(String, GetArchetype);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(float, GetWidth);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(float, GetHeight);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(float, GetDepth);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(bool, IsSweeping);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(String, TakeLootEvents);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(String, GetChests);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(String, PickTarget, int);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(String, PickWeakSpot, int);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(String, PickSpot, int, const String&, int);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(int, GetLootLeft);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(int, GetChestsLeft);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(int, GetStageChests, int);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(int, GetStageChestsLeft, int);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(String, ProjectToView, float, float, float);
    FUNCTION().PUBLIC().SIGNATURE(Vec3F, ViewPoint, const Vec3F&);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(bool, Sabotage, int);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(bool, SummonTornado, int);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(bool, IsTornadoActive);
    FUNCTION().PUBLIC().SIGNATURE(bool, AddLooseProp, const Mesh3DAsset*, const Vec3F&, float, const Vec3F&);
    FUNCTION().PUBLIC().SIGNATURE(bool, AddSceneryProp, const Mesh3DAsset*, const Vec3F&, float, const Vec3F&);
    FUNCTION().PUBLIC().SIGNATURE(void, ClearSceneryProps);
    FUNCTION().PUBLIC().SIGNATURE(void, GetRoadGaps, std::vector<Vec3F>&);
    FUNCTION().PUBLIC().SIGNATURE(bool, IsPropSpotFree, const Mesh3DAsset*, const Vec3F&, float, const Vec3F&);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(String, AuditLooseProps);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(String, GetLooseProps);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(void, ExplodeAt, float, float, float, float, float, float);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(void, WakeAll);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(void, StartSweep, int, int);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(int, GetBentJoints);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(int, GetShardsCount);
    FUNCTION().PUBLIC().SIGNATURE_STATIC(bool, ParsePlan, const String&, Vector<CastleArchitect::StagePlan>&, int&, int&, float&, float&);
    FUNCTION().PUBLIC().SIGNATURE_STATIC(String, LootJson, const Vector<int>&, const Vector<Vec3F>&, const Vector<Vec3F>&);
    FUNCTION().PUBLIC().SIGNATURE(int, FindPiece, b3BodyId);
    FUNCTION().PUBLIC().SIGNATURE(bool, IsBoulder, b3BodyId);
    FUNCTION().PUBLIC().SIGNATURE(bool, IsBoulderThrough, b3BodyId);
    FUNCTION().PUBLIC().SIGNATURE(void, ForgetShot, b3BodyId);
    FUNCTION().PUBLIC().SIGNATURE(void, BreakPiece, int);
    FUNCTION().PUBLIC().SIGNATURE(void, Explode, const Vec3F&, float, float, float);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(float, TakeBigBlast, float);
    FUNCTION().PUBLIC().SIGNATURE(void, Push, const Vec3F&, float, float);
    FUNCTION().PUBLIC().SIGNATURE(void, Ignite, const Vec3F&, float);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(void, FlashStage, int);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(void, IgniteAround, float, float, float, float);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(int, GetBurningCount);
    FUNCTION().PUBLIC().SIGNATURE(int, GrabAround, b3BodyId, b3BodyId, const Vec3F&, float, int, std::vector<b3JointId>&);
    FUNCTION().PUBLIC().SIGNATURE(int, GetPieceSlots);
    FUNCTION().PUBLIC().SIGNATURE(bool, IsPieceAlive, int);
    FUNCTION().PUBLIC().SIGNATURE(bool, IsPieceHard, int);
    FUNCTION().PUBLIC().SIGNATURE(Vec3F, GetPiecePosition, int);
    FUNCTION().PUBLIC().SIGNATURE(int, GetPieceStage, int);
    FUNCTION().PUBLIC().SIGNATURE(b3BodyId, GetPieceBody, int);
    FUNCTION().PUBLIC().SIGNATURE(float, GetPieceThickness, int);
    FUNCTION().PUBLIC().SIGNATURE(bool, IsPieceWood, int);
    FUNCTION().PUBLIC().SIGNATURE(bool, IsPieceMetal, int);
    FUNCTION().PUBLIC().SIGNATURE(bool, IsPieceExplosive, int);
    FUNCTION().PUBLIC().SIGNATURE(void, DamagePieceBy, int, float);
    FUNCTION().PUBLIC().SIGNATURE(void, TintPiece, int, const Color4&, float);
    FUNCTION().PUBLIC().SIGNATURE(void, FindPieces, const Vec3F&, float, Vector<int>&);
    FUNCTION().PUBLIC().SIGNATURE(SceneDrawableCategory, GetSceneDrawableCategory);
    FUNCTION().PUBLIC().SIGNATURE(bool, Get3DDrawableBounds, AABB&);
    FUNCTION().PRIVATE().SIGNATURE_STATIC(void, PropBox, const Mesh3DAsset&, const Vec3F&, float, const Vec3F&, Vec3F&, Vec3F&);
    FUNCTION().PRIVATE().SIGNATURE(void, PieceBounds, const Piece&, Vec3F&, Vec3F&);
    FUNCTION().PRIVATE().SIGNATURE(bool, IsOnGroundWay, const Vec2F&, float);
    FUNCTION().PRIVATE().SIGNATURE(void, OnStart);
    FUNCTION().PRIVATE().SIGNATURE(void, OnUpdate, float);
    FUNCTION().PRIVATE().SIGNATURE(void, OnFixedUpdate, float);
    FUNCTION().PRIVATE().SIGNATURE(void, OnDraw);
    FUNCTION().PRIVATE().SIGNATURE(void, DrawGlass);
    FUNCTION().PRIVATE().SIGNATURE(void, DrawGround);
    FUNCTION().PRIVATE().SIGNATURE(int, BakeGround, const Ref<Material>&, const Vec2F&, const Vec2F&);
    FUNCTION().PRIVATE().SIGNATURE(void, DrawDecor, const Ref<Material>&, int, int);
    FUNCTION().PRIVATE().SIGNATURE(void, OnRemoveFromScene);
    FUNCTION().PRIVATE().SIGNATURE(void, Forget);
    FUNCTION().PRIVATE().SIGNATURE(void, SetDefaultMaterials);
    FUNCTION().PRIVATE().SIGNATURE(void, Build, int, const Vector<CastleArchitect::StagePlan>&);
    FUNCTION().PRIVATE().SIGNATURE(void, ReadPlan, int, const String&, Vector<CastleArchitect::StagePlan>&);
    FUNCTION().PRIVATE().SIGNATURE(bool, BuildGround, int, const Vector<CastleArchitect::StagePlan>&);
    FUNCTION().PRIVATE().SIGNATURE(bool, LayLevel, int, const Vector<CastleArchitect::StagePlan>&);
    FUNCTION().PRIVATE().SIGNATURE(void, BuildDecorPart);
    FUNCTION().PRIVATE().SIGNATURE(void, BuildStructures);
    FUNCTION().PRIVATE().SIGNATURE(void, NoteBuildTime, const char*, float);
    FUNCTION().PRIVATE().SIGNATURE(void, BuildPieces);
    FUNCTION().PRIVATE().SIGNATURE(void, BuildPiece, int, const CastlePieceDef&, std::vector<UInt>&);
    FUNCTION().PRIVATE().SIGNATURE(void, BuildChunks, const std::vector<int>&, const std::vector<UInt>&);
    FUNCTION().PRIVATE().SIGNATURE(void, BuildFragmentChunk);
    FUNCTION().PRIVATE().SIGNATURE(void, BuildJoints);
    FUNCTION().PRIVATE().SIGNATURE(void, BuildFlags);
    FUNCTION().PRIVATE().SIGNATURE(void, FillCloth);
    FUNCTION().PRIVATE().SIGNATURE(void, Settle);
    FUNCTION().PRIVATE().SIGNATURE(const CastleMaterialInfo&, MaterialOf, int);
    FUNCTION().PRIVATE().SIGNATURE(Color4, PieceColor, const CastlePieceDef&);
    FUNCTION().PRIVATE().SIGNATURE(float, PieceWeight, const CastlePieceDef&);
    FUNCTION().PRIVATE().SIGNATURE(RectF, TileRect, int);
    FUNCTION().PRIVATE().SIGNATURE(CastleGeometry::Look, LookOf, int);
    FUNCTION().PRIVATE().SIGNATURE(CastleGeometry::Look, LookOfPiece, int, int);
    FUNCTION().PRIVATE().SIGNATURE(b3BodyId, MakeBody, const Vec3F&, const Quat&, bool);
    FUNCTION().PRIVATE().SIGNATURE(bool, IsWood, int);
    FUNCTION().PRIVATE().SIGNATURE(void, RetilePiece, Piece&, int);
    FUNCTION().PRIVATE().SIGNATURE(void, BuildTerrain);
    FUNCTION().PRIVATE().SIGNATURE(bool, ShapeTerrain);
    FUNCTION().PRIVATE().SIGNATURE(void, StartErosion, bool);
    FUNCTION().PRIVATE().SIGNATURE(bool, IsErosionDone);
    FUNCTION().PRIVATE().SIGNATURE(void, FinishErosion);
    FUNCTION().PRIVATE().SIGNATURE(void, DropErosion);
    FUNCTION().PRIVATE().SIGNATURE(void, FinishTerrain);
    FUNCTION().PRIVATE().SIGNATURE(void, ClearTerrain);
    FUNCTION().PRIVATE().SIGNATURE(float, TerrainProfile, float, float, float&, float&);
    FUNCTION().PRIVATE().SIGNATURE(void, BakeGroundFields);
    FUNCTION().PRIVATE().SIGNATURE(void, BakeGroundPaint);
    FUNCTION().PRIVATE().SIGNATURE(void, DumpTerrain, const Vector<float>&);
    FUNCTION().PRIVATE().SIGNATURE(void, MeasureLand);
    FUNCTION().PRIVATE().SIGNATURE(float, LandformHeight, float, float);
    FUNCTION().PRIVATE().SIGNATURE(float, LandPlateaus, float, float);
    FUNCTION().PRIVATE().SIGNATURE(float, LandEdge, float, float);
    FUNCTION().PRIVATE().SIGNATURE(void, BuildDecor);
    FUNCTION().PRIVATE().SIGNATURE(void, BuildWater);
    FUNCTION().PRIVATE().SIGNATURE(void, SyncPieces);
    FUNCTION().PRIVATE().SIGNATURE(void, WritePiece, Piece&, const b3WorldTransform&, float);
    FUNCTION().PRIVATE().SIGNATURE(void, WriteLocal, Vertex*, const Piece&, int);
    FUNCTION().PRIVATE().SIGNATURE(void, WritePalette, int, const b3WorldTransform&, const Vec3F&, float);
    FUNCTION().PRIVATE().SIGNATURE(void, WritePaletteLook, int);
    FUNCTION().PRIVATE().SIGNATURE(void, HidePalette, int);
    FUNCTION().PRIVATE().SIGNATURE(void, EnsurePalette, int);
    FUNCTION().PRIVATE().SIGNATURE(void, BuildSkinMesh);
    FUNCTION().PRIVATE().SIGNATURE(float, PieceTop, const Piece&, const b3WorldTransform&);
    FUNCTION().PRIVATE().SIGNATURE(void, UpdateVanishing);
    FUNCTION().PRIVATE().SIGNATURE(void, UpdateStanding);
    FUNCTION().PRIVATE().SIGNATURE(void, HidePiece, Piece&);
    FUNCTION().PRIVATE().SIGNATURE(void, PaintPiece, Piece&, float);
    FUNCTION().PRIVATE().SIGNATURE(void, ProcessHits);
    FUNCTION().PRIVATE().SIGNATURE(void, ProcessJoints);
    FUNCTION().PRIVATE().SIGNATURE(void, YieldJoint, int);
    FUNCTION().PRIVATE().SIGNATURE(void, StartFlow, int);
    FUNCTION().PRIVATE().SIGNATURE(void, TearJoint, int);
    FUNCTION().PRIVATE().SIGNATURE(void, UpdatePlastic, float);
    FUNCTION().PRIVATE().SIGNATURE(void, BuildSkin, int, int, int, const Vec3F&);
    FUNCTION().PRIVATE().SIGNATURE(void, ApplySkin, const Piece&, Vertex*);
    FUNCTION().PRIVATE().SIGNATURE(bool, ShatterPane, const Piece&, const b3WorldTransform&, const Vec3F&);
    FUNCTION().PRIVATE().SIGNATURE(bool, ShatterShard, const Piece&, const b3WorldTransform&, const Vec3F&);
    FUNCTION().PRIVATE().SIGNATURE(int, SpawnShard, const Piece&, const Outline&, const Vec3F&, const b3Quat&, const Vec3F&, const Vec3F&);
    FUNCTION().PRIVATE().SIGNATURE(int, PlaceFragment, Piece&, const std::vector<UInt>&);
    FUNCTION().PRIVATE().SIGNATURE(void, WriteSplinterSlot, int, int, const std::vector<PieceVertex>&, const std::vector<UInt>&);
    FUNCTION().PRIVATE().SIGNATURE(void, RemoveQuietly, int);
    FUNCTION().PRIVATE().SIGNATURE(void, RetireBody, Piece&);
    FUNCTION().PRIVATE().SIGNATURE(b3BodyId, TakeShardBody, const Vec3F&, const b3Quat&, const Vec3F&, const Vec3F&);
    FUNCTION().PRIVATE().SIGNATURE(void, UpdateShards);
    FUNCTION().PRIVATE().SIGNATURE(void, UpdateVents, float);
    FUNCTION().PRIVATE().SIGNATURE(void, UpdateBoulders);
    FUNCTION().PRIVATE().SIGNATURE(float, GetSiteFront);
    FUNCTION().PRIVATE().SIGNATURE(void, StartVent, int);
    FUNCTION().PRIVATE().SIGNATURE(void, FireTrigger, int);
    FUNCTION().PRIVATE().SIGNATURE(void, OpenChest, const Piece&);
    FUNCTION().PRIVATE().SIGNATURE(void, SpawnCoins, const Vec3F&, int);
    FUNCTION().PRIVATE().SIGNATURE(void, DamagePiece, int, float);
    FUNCTION().PRIVATE().SIGNATURE(bool, SplitPiece, const Piece&, const b3WorldTransform&, const Vec3F&, const Vec3F&);
    FUNCTION().PRIVATE().SIGNATURE(int, SpawnFragment, const Piece&, const Vec3F&, const Vec3F&, const b3Quat&, const Vec3F&, const Vec3F&, int, float);
    FUNCTION().PRIVATE().SIGNATURE(bool, SplitBlock, int, const Piece&, const b3WorldTransform&, const Vec3F&, const Vec3F&);
    FUNCTION().PRIVATE().SIGNATURE(int, SpawnBlockFragment, const Piece&, const CastlePieceDef&, const Vector<Vec3F>&, const Vec3F&, const b3Quat&, const Vec3F&, const Vec3F&);
    FUNCTION().PRIVATE().SIGNATURE(int, SpawnDebris, const Piece&, const Vec3F&, int, float);
    FUNCTION().PRIVATE().SIGNATURE(int, TakeDebris);
    FUNCTION().PRIVATE().SIGNATURE(void, UpdateDebris, float);
    FUNCTION().PRIVATE().SIGNATURE(void, UpdateBlasts, float);
    FUNCTION().PRIVATE().SIGNATURE(void, UpdateTornado, float);
    FUNCTION().PRIVATE().SIGNATURE(void, ClearTornado);
    FUNCTION().PRIVATE().SIGNATURE(void, StrikeTornadoBolts, TornadoFunnel&, float, float);
    FUNCTION().PRIVATE().SIGNATURE(void, WhirlTornadoDebris, float, float);
    FUNCTION().PRIVATE().SIGNATURE(Vec3F, TornadoWind, const Vec3F&, float, float&);
    FUNCTION().PRIVATE().SIGNATURE(void, CrumbleToAsh, int);
    FUNCTION().PRIVATE().SIGNATURE(void, AddPropModel, const Mesh3DAsset&, const Vec3F&, const Vec3F&, int);
    FUNCTION().PRIVATE().SIGNATURE(void, MakePropMesh);
    FUNCTION().PRIVATE().SIGNATURE(void, AddChest, std::vector<UInt>&, const Vec3F&, const Vec3F&, const Color4&, const CastleGeometry::Look&);
    FUNCTION().PRIVATE().SIGNATURE(void, BuildPropMesh);
    FUNCTION().PRIVATE().SIGNATURE(void, UpdateCollapse);
    FUNCTION().PRIVATE().SIGNATURE(void, FreezePiece, int);
    FUNCTION().PRIVATE().SIGNATURE(void, MoveToRubbleChunk, Piece&);
    FUNCTION().PRIVATE().SIGNATURE(void, ReleaseJoints, int);
    FUNCTION().PRIVATE().SIGNATURE(void, ProtectStages);
    FUNCTION().PRIVATE().SIGNATURE(bool, IsHard, const Piece&);
    FUNCTION().PRIVATE().SIGNATURE(void, FlashHardWall, int);
    FUNCTION().PRIVATE().SIGNATURE(void, UpdateHardFlash);
    FUNCTION().PRIVATE().SIGNATURE(void, StartBurning, int);
    FUNCTION().PRIVATE().SIGNATURE(void, UpdateFires, float);
    FUNCTION().PRIVATE().SIGNATURE(bool, LightFuse, int);
    FUNCTION().PRIVATE().SIGNATURE(void, UpdateFuses, float);
    FUNCTION().PRIVATE().SIGNATURE(void, UpdateFireViews);
    FUNCTION().PRIVATE().SIGNATURE(void, SetBurnLevel, Piece&, int);
    FUNCTION().PRIVATE().SIGNATURE(void, CarryFire, const Piece&, int);
    FUNCTION().PRIVATE().SIGNATURE(void, UpdateBurnMaterial);
    FUNCTION().PRIVATE().SIGNATURE(void, RaiseDust, int, const Vec3F&, float);
    FUNCTION().PRIVATE().SIGNATURE(void, UpdateStageFlash);
    FUNCTION().PRIVATE().SIGNATURE(void, AddDebrisNoise, const Vec3F&, float, bool);
    FUNCTION().PRIVATE().SIGNATURE(void, UpdateDebrisNoise, float);
    FUNCTION().PRIVATE().SIGNATURE(bool, IsBurnShaded);
    FUNCTION().PRIVATE().SIGNATURE(void, UpdateFlags, float);
    FUNCTION().PRIVATE().SIGNATURE(bool, IsInert, const Piece&);
    FUNCTION().PRIVATE().SIGNATURE(void, CountDestroyed, Piece&);
    FUNCTION().PRIVATE().SIGNATURE(void, UpdateFocus);
    FUNCTION().PRIVATE().SIGNATURE(void, UpdateStats, float, float);
    FUNCTION().PRIVATE().SIGNATURE(void, UpdateSweep);
    FUNCTION().PRIVATE().SIGNATURE(void, StartSweepCastle);
    FUNCTION().PRIVATE().SIGNATURE(void, FinishSweepCastle);
}
END_META;
// --- END META ---
