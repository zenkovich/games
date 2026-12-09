#pragma once

#include "o2/Assets/Types/ActorAsset.h"
#include "o2/Utils/Math/Color.h"

#include "Castle/Castle.h"

using namespace o2;

// Acid eating into the castle: every piece a splash reaches corrodes for a while - it turns green, loses its
// strength bit by bit and crumbles once it has none left; iron goes fastest. Fumes rise from the pieces
class Corrosion
{
public:
    Color4 tint = Color4(120, 235, 50, 255); // What the eaten pieces turn to
    float  metalFactor = 3.0f;  // Iron corrodes this many times faster
    float  fumeTime = 0.45f;    // Seconds between the fumes of one piece
    int    fumesPerFrame = 3;   // Most fumes started in one frame
    float  maxTint = 0.8f;

public:
    // Starts the corrosion of the pieces around the center: damage is what a piece at the center takes over the time
    void Add(const Ref<Castle>& castle, const Vec3F& center, float radius, float damage, float time,
             const AssetRef<ActorAsset>& fume);

    void Update(float dt);

    // Stops all of it
    void Clear();

    // Returns the number of pieces corroding now
    int GetCount() const;

private:
    struct Spot
    {
        int   piece = -1;
        float rate = 0.0f;  // Damage a second
        float time = 0.0f;
        float age = 0.0f;
        float fumeTimer = 0.0f; // Seconds till its next fume

        AssetRef<ActorAsset> fume;
    };

private:
    WeakRef<Castle> mCastle;
    Vector<Spot>    mSpots;
};
