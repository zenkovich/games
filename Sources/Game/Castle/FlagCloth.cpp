#include "o2/stdafx.h"
#include "FlagCloth.h"

#include "o2/Utils/Math/Math.h"

#include <array>
#include <cmath>

namespace
{
    int Index(int column, int row)
    {
        return row*FlagCloth::columns + column;
    }
}

void FlagCloth::Create(const Vec3F& top, const Vec3F& along, float width, float height, int style, const Color4& color,
                       const Color4& accent)
{
    mPoints.clear();
    mThreads.clear();
    mColors.clear();
    mPins.clear();

    mHeight = height;
    mPhase = Math::Random(0.0f, 6.28f);
    mLoose = false;
    mLooseTime = 0.0f;

    for (int row = 0; row < rows; row++)
    {
        for (int column = 0; column < columns; column++)
        {
            float u = (float)column/(float)(columns - 1);
            float v = (float)row/(float)(rows - 1);
            float reach = u;
            float drop = v;

            if (style == 1)
                drop = 0.5f + (v - 0.5f)*(1.0f - u*0.9f);
            else if (style == 2 && u > 0.55f)
                reach = u - (1.0f - Math::Abs(v*2.0f - 1.0f))*0.42f*(u - 0.55f)/0.45f;

            mPoints.push_back(top + along*(reach*width) - Vec3F(0.0f, 0.0f, drop*height));

            // A band across the middle of a banner, a lighter edge of the other shapes
            bool marked = style == 0 ? row == rows/2 : (row == 0 || row == rows - 1);
            mColors.push_back((marked ? accent : color).ABGR());
        }
    }

    mPrevious = mPoints;

    for (int row = 0; row < rows; row++)
        mPins.push_back(mPoints[Index(0, row)]);

    auto tie = [&](int a, int b)
    {
        Thread thread;
        thread.a = a;
        thread.b = b;
        thread.length = (mPoints[a] - mPoints[b]).Length();
        thread.heldA = a%columns == 0;
        thread.heldB = b%columns == 0;
        mThreads.push_back(thread);
    };

    for (int row = 0; row < rows; row++)
    {
        for (int column = 0; column < columns; column++)
        {
            if (column + 1 < columns)
                tie(Index(column, row), Index(column + 1, row));

            if (row + 1 < rows)
                tie(Index(column, row), Index(column, row + 1));

            if (column + 1 < columns && row + 1 < rows)
            {
                tie(Index(column, row), Index(column + 1, row + 1));
                tie(Index(column + 1, row), Index(column, row + 1));
            }

            // Threads over one point keep the cloth from folding flat
            if (column + 2 < columns)
                tie(Index(column, row), Index(column + 2, row));
        }
    }
}

void FlagCloth::Pin(const Vec3F& top, const Vec3F& down)
{
    for (int row = 0; row < rows; row++)
        mPins[row] = top + down*(mHeight*(float)row/(float)(rows - 1));
}

void FlagCloth::Release()
{
    mLoose = true;
}

bool FlagCloth::IsLoose() const
{
    return mLoose;
}

float FlagCloth::GetLooseTime() const
{
    return mLooseTime;
}

void FlagCloth::Update(float dt, float time, const Wind& wind)
{
    if (mPoints.empty())
        return;

    if (mLoose)
        mLooseTime += dt;

    // Steps of a fixed length: the threads are stiff, and a long step tears them apart
    const float step = 1.0f/120.0f;
    int steps = Math::Clamp((int)(dt/step + 0.5f), 1, 4);
    for (int i = 0; i < steps; i++)
        Step(step, time + step*(float)i, wind);
}

void FlagCloth::Step(float dt, float time, const Wind& wind)
{
    Vec3F side = wind.direction.Cross(Vec3F(0.0f, 0.0f, 1.0f)).Normalized();
    float pull = wind.strength*(1.0f - wind.gusts + wind.gusts*(0.5f + 0.5f*std::sin(time*1.3f + mPhase)));

    // A cloth off its pole gets little of the wind and falls
    float blow = mLoose ? 0.15f : 1.0f;
    float squared = dt*dt;

    // The ripple of a point is the sine of its column's phase shifted by its row: one sine and cosine a column
    static const auto rowShifts = []
    {
        std::array<Vec2F, rows> shifts;
        for (int row = 0; row < rows; row++)
            shifts[row] = Vec2F(std::cos((float)row*0.35f), std::sin((float)row*0.35f));

        return shifts;
    }();

    for (int column = 0; column < columns; column++)
    {
        if (column == 0 && !mLoose)
        {
            for (int row = 0; row < rows; row++)
            {
                mPoints[Index(0, row)] = mPins[row];
                mPrevious[Index(0, row)] = mPins[row];
            }

            continue;
        }

        float u = (float)column/(float)(columns - 1);
        float phase = time*11.0f - u*7.5f + mPhase;
        float sine = std::sin(phase);
        float cosine = std::cos(phase);
        float lift = std::cos(time*7.0f - u*5.0f + mPhase*1.7f);

        Vec3F steady = (wind.direction*(pull*blow) +
                        Vec3F(0.0f, 0.0f, lift*wind.flutter*0.25f*u*blow - wind.gravity))*squared;
        Vec3F ripple = side*(wind.flutter*u*blow*squared);

        for (int row = 0; row < rows; row++)
        {
            int index = Index(column, row);
            float wave = sine*rowShifts[row].x + cosine*rowShifts[row].y;

            Vec3F position = mPoints[index];
            mPoints[index] = position + (position - mPrevious[index])*wind.damping + steady + ripple*wave;
            mPrevious[index] = position;
        }
    }

    for (int pass = 0; pass < 3; pass++)
    {
        for (const auto& thread : mThreads)
        {
            Vec3F delta = mPoints[thread.b] - mPoints[thread.a];
            float squaredLength = delta.SqrLength();
            if (squaredLength < 0.0001f*0.0001f)
                continue;

            float length = std::sqrt(squaredLength);
            Vec3F shift = delta*(0.5f*(length - thread.length)/length);
            bool heldA = !mLoose && thread.heldA;
            bool heldB = !mLoose && thread.heldB;

            if (heldA && heldB)
                continue;

            if (heldA)
                mPoints[thread.b] -= shift*2.0f;
            else if (heldB)
                mPoints[thread.a] += shift*2.0f;
            else
            {
                mPoints[thread.a] += shift;
                mPoints[thread.b] -= shift;
            }
        }
    }

    for (auto& point : mPoints)
    {
        if (point.z < wind.ground)
            point.z = wind.ground;
    }
}

int FlagCloth::GetVertexCount()
{
    return columns*rows*2;
}

int FlagCloth::GetTrianglesCount()
{
    return (columns - 1)*(rows - 1)*4;
}

void FlagCloth::Fill(Vertex* vertices, VertexIndex* indexes, UInt firstVertex, const RectF& tile) const
{
    const float thickness = 0.8f;
    int count = columns*rows;

    for (int row = 0; row < rows; row++)
    {
        for (int column = 0; column < columns; column++)
        {
            int index = Index(column, row);
            const Vec3F& left = mPoints[Index(Math::Max(column - 1, 0), row)];
            const Vec3F& right = mPoints[Index(Math::Min(column + 1, columns - 1), row)];
            const Vec3F& up = mPoints[Index(column, Math::Max(row - 1, 0))];
            const Vec3F& down = mPoints[Index(column, Math::Min(row + 1, rows - 1))];

            Vec3F normal = (right - left).Cross(up - down).Normalized();
            if (normal.SqrLength() < 0.5f)
                normal = Vec3F(0.0f, -1.0f, 0.0f);

            float u = Math::Lerp(tile.left, tile.right, (float)column/(float)(columns - 1));
            float v = Math::Lerp(tile.bottom, tile.top, (float)row/(float)(rows - 1));

            for (int side = 0; side < 2; side++)
            {
                Vec3F facing = side == 0 ? normal : normal*-1.0f;
                Vec3F position = mPoints[index] + facing*(thickness*0.5f);

                Vertex& vertex = vertices[index + side*count];
                vertex.x = position.x;
                vertex.y = position.y;
                vertex.z = position.z;
                vertex.color = mColors[index];
                vertex.tu = u;
                vertex.tv = v;
                vertex.nx = facing.x;
                vertex.ny = facing.y;
                vertex.nz = facing.z;
            }
        }
    }

    int written = 0;
    for (int side = 0; side < 2; side++)
    {
        UInt base = firstVertex + (UInt)(side*count);
        for (int row = 0; row + 1 < rows; row++)
        {
            for (int column = 0; column + 1 < columns; column++)
            {
                UInt a = base + (UInt)Index(column, row);
                UInt b = base + (UInt)Index(column + 1, row);
                UInt c = base + (UInt)Index(column + 1, row + 1);
                UInt d = base + (UInt)Index(column, row + 1);

                indexes[written++] = a;
                indexes[written++] = side == 0 ? b : c;
                indexes[written++] = side == 0 ? c : b;
                indexes[written++] = a;
                indexes[written++] = side == 0 ? c : d;
                indexes[written++] = side == 0 ? d : c;
            }
        }
    }
}
