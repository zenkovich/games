#pragma once

#include "o2/Utils/Math/Color.h"
#include "o2/Utils/Math/Rect.h"
#include "o2/Utils/Math/Vector3.h"
#include "o2/Utils/Math/Vertex.h"
#include "o2/Utils/Types/CommonTypes.h"

#include <vector>

using namespace o2;

// Cloth of a flag: a grid of points held together by threads, simulated by Verlet steps. Its hoist
// edge is pinned to the pole, the wind pulls and ripples the rest; a cloth let go of its pole falls
class FlagCloth
{
public:
    static const int columns = 10;
    static const int rows = 7;

    struct Wind
    {
        Vec3F direction = Vec3F(1.0f, 0.0f, 0.0f); // Where it blows, unit vector
        float strength = 900.0f;  // Pull along the wind, world units per second squared
        float gusts = 0.35f;      // Share of the strength that comes and goes
        float flutter = 1400.0f;  // Strength of the ripples running along the cloth
        float gravity = 500.0f;   // Pull down
        float damping = 0.985f;   // Share of the speed kept by a step
        float ground = 4.0f;      // Height the cloth lies on
    };

public:
    // Lays the cloth out along the wind from its upper hoist corner; style 0 banner, 1 pennant, 2 swallowtail
    void Create(const Vec3F& top, const Vec3F& along, float width, float height, int style, const Color4& color,
                const Color4& accent);

    // Moves the hoist edge to the pole: its upper corner and the unit direction down the pole
    void Pin(const Vec3F& top, const Vec3F& down);

    // Lets the cloth go of the pole
    void Release();

    bool IsLoose() const;

    // Seconds since the cloth was let go
    float GetLooseTime() const;

    void Update(float dt, float time, const Wind& wind);

    static int GetVertexCount();
    static int GetTrianglesCount();

    // Writes the two sides of the cloth; indexes are offset by firstVertex
    void Fill(Vertex* vertices, VertexIndex* indexes, UInt firstVertex, const RectF& tile) const;

private:
    struct Thread
    {
        int   a = 0;
        int   b = 0;
        float length = 0.0f;
        bool  heldA = false; // The end is on the hoist edge, held by the pole while the cloth is on it
        bool  heldB = false;
    };

private:
    std::vector<Vec3F>  mPoints;
    std::vector<Vec3F>  mPrevious;
    std::vector<Vec3F>  mPins;    // Where the hoist points are held
    std::vector<Thread> mThreads;
    std::vector<UInt>   mColors;

    float mHeight = 0.0f;
    float mPhase = 0.0f;
    float mLooseTime = 0.0f;
    bool  mLoose = false;

private:
    void Step(float dt, float time, const Wind& wind);
};
