#include "o2/stdafx.h"
#include "CastleArchitect.h"

#include "Castle/CastleArchitectDetail.h"
#include "o2/Utils/Math/Math.h"

#include <cmath>

using namespace CastleArchitectDetail;

// The show structures of the bonus levels: toys broken for the coins inside them, each in its own way

namespace
{
    const int kQuestionTile = 24;
    const int kNumbersTile = 26;

    // Letters of a word wall, five rows; every cell touches the next by a side, so a fire runs through all of it
    struct Glyph
    {
        char        letter;
        int         width;
        const char* rows[5];
    };

    const Glyph kGlyphs[] = {
        { 'y', 5, { "X...X", "XX.XX", ".XXX.", "..X..", "..X.." } },
        { 'e', 4, { "XXXX", "X...", "XXX.", "X...", "XXXX" } },
        { 's', 4, { "XXXX", "X...", "XXXX", "...X", "XXXX" } },
        { 'w', 5, { "X...X", "X...X", "X.X.X", "X.X.X", "XXXXX" } },
        { 'o', 4, { "XXXX", "X..X", "X..X", "X..X", "XXXX" } },
        { 'a', 4, { "XXXX", "X..X", "XXXX", "X..X", "X..X" } },
        { 'h', 4, { "X..X", "X..X", "XXXX", "X..X", "X..X" } },
        { 'i', 1, { "X", "X", "X", "X", "X" } },
        { 't', 5, { "XXXXX", "..X..", "..X..", "..X..", "..X.." } },
        { 'n', 4, { "X..X", "XX.X", "XXXX", "X.XX", "X..X" } },
        { 'b', 4, { "XXX.", "X..X", "XXXX", "X..X", "XXXX" } },
        { 'm', 5, { "X...X", "XX.XX", "XXXXX", "X.X.X", "X...X" } },
    };

    const Glyph* FindGlyph(char letter)
    {
        for (auto& glyph : kGlyphs)
        {
            if (glyph.letter == letter)
                return &glyph;
        }

        return nullptr;
    }
}

int CastleArchitect::AddLoot(const Vec3F& base, int coins, float scale)
{
    Vec3F size = Vec3F(1.0f, 0.7f, 0.72f)*scale;
    int chest = AddPiece(Kind::Chest, M::Chest, base + Vec3F(0.0f, 0.0f, size.z*0.5f + 0.01f), size, 0, 1.0f);
    mOut->pieces[chest].loot = Math::Max(1, coins);
    return chest;
}

void CastleArchitect::Lift(int firstPiece, int firstJoint, float height, int floor)
{
    for (int i = firstPiece; i < mOut->pieces.Count(); i++)
        mOut->pieces[i].position.z += height;

    for (int i = firstJoint; i < mOut->joints.Count(); i++)
    {
        CastleJointDef& joint = mOut->joints[i];
        joint.anchor.z += height;
        if (joint.pieceB < 0)
            joint.pieceB = floor;
    }
}

void CastleArchitect::EmitVillage()
{
    const int side = 4;
    const int pitch = 7;
    const Color4 roofs[] = { Color4(172, 78, 52, 255), Color4(124, 82, 58, 255), Color4(190, 112, 64, 255) };
    int count = mPlan.count > 0 ? mPlan.count : Math::Clamp(mWidth/pitch, 2, 7);
    bool bombs = mPlan.crates > 0 || mPlan.barrels > 0;

    for (int i = 0; i < count; i++)
    {
        TowerPlan house;
        house.x0 = i*pitch;
        house.y0 = 0;
        house.sx = side;
        house.sy = side;
        house.tiers.Add(3);
        house.top = Top::Gable;
        int first = mOut->pieces.Count();
        EmitPlankHouse(house);
        for (int k = first; k < mOut->pieces.Count(); k++)
        {
            if (mOut->pieces[k].material == M::Tiles)
                mOut->pieces[k].paint = roofs[i%3];
        }

        float cx = (float)house.x0 + (float)side*0.5f;
        if (bombs)
        {
            int last = mOut->pieces.Count();
            int crate = AddBarrel(Vec3F(cx, 1.35f, 0.01f), true);
            for (int k = first; k < last; k++)
                mOut->pieces[k].trigger = crate;
        }

        AddLoot(Vec3F(cx, 2.95f, 0.0f), mPlan.loot);

        if (bombs && i + 1 < count)
            AddBarrel(Vec3F((float)house.x0 + (float)side + (float)(pitch - side)*0.5f, 1.0f, 0.01f), false);
    }

    mOwnExplosives = true;
    mOwnChests = true;
}

void CastleArchitect::EmitStilts()
{
    const int side = 4;
    const int pitch = 11;
    const float leg = 0.45f;
    const float splay = 1.3f;
    const int storeys = 3;
    const Color4 roofs[] = { Color4(172, 78, 52, 255), Color4(124, 82, 58, 255), Color4(190, 112, 64, 255) };
    int count = mPlan.count > 0 ? mPlan.count : Math::Clamp(mWidth/pitch, 1, 4);

    for (int i = 0; i < count; i++)
    {
        float height = Math::Max(6.0f, (11.0f - (float)(i%2)*1.8f + Unit()*0.8f)*mHeightScale);
        float x0 = (float)(i*pitch);
        Vec3F middle(x0 + (float)side*0.5f, (float)side*0.5f, 0.0f);

        int deck = AddPiece(Kind::Wood, M::Planks, middle + Vec3F(0.0f, 0.0f, height + 0.15f),
                            Vec3F((float)side + 0.8f, (float)side + 0.8f, 0.3f), 1, 2.0f);

        Beam legs[4];
        Vec3F feet[4];
        Vec3F tops[4];
        for (int k = 0; k < 4; k++)
        {
            float sx = k == 0 || k == 3 ? -1.0f : 1.0f;
            float sy = k < 2 ? -1.0f : 1.0f;
            Vec3F corner = middle + Vec3F(sx*((float)side*0.5f - leg*0.5f), sy*((float)side*0.5f - leg*0.5f), 0.0f);
            feet[k] = corner + Vec3F(sx*splay, sy*splay, 0.0f);
            tops[k] = corner + Vec3F(0.0f, 0.0f, height);
            legs[k] = AddBeam(M::Timber, feet[k], tops[k], leg, leg, 1.3f, true, 1);
            AddJoint(legs[k].a, -1, feet[k], 1.5f);
            AddJoint(BeamPiece(legs[k], tops[k]), deck, tops[k], 1.5f);
        }

        // Girts round the storeys of the legs and a brace across every face between them
        Vec3F girts[storeys][4];
        for (int level = 0; level < storeys; level++)
        {
            float t = (float)(level + 1)/(float)(storeys + 1);
            for (int k = 0; k < 4; k++)
                girts[level][k] = feet[k] + (tops[k] - feet[k])*t;

            for (int k = 0; k < 4; k++)
            {
                int n = (k + 1)%4;
                Vec3F a = girts[level][k];
                Vec3F b = girts[level][n];
                Vec3F along = Normalize(b - a);
                Beam girt = AddBeam(M::Timber, a + along*(leg*0.6f), b - along*(leg*0.6f), 0.26f, 0.26f, 1.0f, false,
                                    2);
                AddJoint(girt.a, BeamPiece(legs[k], a), a, 1.0f, JointKind::Tie);
                AddJoint(girt.a, BeamPiece(legs[n], b), b, 1.0f, JointKind::Tie);
            }
        }

        // The braces zigzag up the faces
        for (int level = 0; level + 1 < storeys; level++)
        {
            for (int k = 0; k < 4; k++)
            {
                int from = level%2 == 0 ? k : (k + 1)%4;
                int to = level%2 == 0 ? (k + 1)%4 : k;
                Vec3F a = girts[level][from];
                Vec3F b = girts[level + 1][to];
                Vec3F along = Normalize(b - a);
                Vec3F out = Normalize(Vec3F((a + b).x*0.5f - middle.x, (a + b).y*0.5f - middle.y, 0.0f));
                Beam brace = AddBeam(M::Timber, a + along*(leg*0.8f) + out*0.3f, b - along*(leg*0.8f) + out*0.3f,
                                     0.2f, 0.2f, 0.8f, false, 2);
                AddJoint(brace.a, BeamPiece(legs[from], a), a, 0.8f, JointKind::Tie);
                AddJoint(brace.a, BeamPiece(legs[to], b), b, 0.8f, JointKind::Tie);
            }
        }

        int firstPiece = mOut->pieces.Count();
        int firstJoint = mOut->joints.Count();
        TowerPlan hut;
        hut.x0 = (int)x0;
        hut.y0 = 0;
        hut.sx = side;
        hut.sy = side;
        hut.tiers.Add(3);
        hut.top = Top::Gable;
        EmitPlankHouse(hut);
        Lift(firstPiece, firstJoint, height + 0.3f, deck);
        for (int k = firstPiece; k < mOut->pieces.Count(); k++)
        {
            if (mOut->pieces[k].material == M::Tiles)
                mOut->pieces[k].paint = roofs[i%3];
        }

        AddLoot(middle + Vec3F(0.0f, 0.4f, height + 0.3f), mPlan.loot);
    }

    mOwnExplosives = true;
    mOwnChests = true;
}

void CastleArchitect::EmitWord()
{
    const float cell = 1.6f;
    const float depth = 1.5f;
    const int margin = 2;
    const int below = 2;
    const int above = 1;

    String word = mPlan.word.IsEmpty() ? String("yes") : mPlan.word;
    Vector<const Glyph*> letters;
    int columns = margin*2 - 1;
    for (int i = 0; i < word.Length(); i++)
    {
        if (const Glyph* glyph = FindGlyph(word[i]))
        {
            letters.Add(glyph);
            columns += glyph->width + 1;
        }
    }

    if (letters.IsEmpty())
    {
        letters.Add(FindGlyph('o'));
        columns = margin*2 + letters[0]->width;
    }

    enum Cell { Stone = 0, Wood = 1, Bomb = 2, Loot = 3 };
    int rows = below + 5 + above;
    std::vector<int> grid((size_t)(columns*rows), Stone);
    auto at = [&](int column, int row) -> int& { return grid[(size_t)(row*columns + column)]; };

    // The letters stand on a line of wood: the fire of a shot runs along it from letter to letter
    std::vector<int> starts;
    int x = margin;
    for (const Glyph* glyph : letters)
    {
        starts.push_back(x);
        for (int i = 0; i < 5; i++)
        {
            for (int j = 0; j < glyph->width; j++)
            {
                if (glyph->rows[i][j] == 'X')
                    at(x + j, below + 4 - i) = Wood;
            }
        }

        x += glyph->width + 1;
    }

    for (int column = margin; column < x - 1; column++)
        at(column, below - 1) = Wood;

    // The crates sit where the fire comes last: the far ends of every letter, counted along the wood from the line
    std::vector<int> steps(grid.size(), -1);
    std::vector<int> queue;
    for (int column = margin; column < x - 1; column++)
    {
        steps[(size_t)((below - 1)*columns + column)] = 0;
        queue.push_back((below - 1)*columns + column);
    }

    for (size_t head = 0; head < queue.size(); head++)
    {
        int column = queue[head]%columns, row = queue[head]/columns;
        int around[4][2] = { { column - 1, row }, { column + 1, row }, { column, row - 1 }, { column, row + 1 } };
        for (auto& next : around)
        {
            if (next[0] < 0 || next[0] >= columns || next[1] < 0 || next[1] >= rows || at(next[0], next[1]) != Wood ||
                steps[(size_t)(next[1]*columns + next[0])] >= 0)
                continue;

            steps[(size_t)(next[1]*columns + next[0])] = steps[(size_t)queue[head]] + 1;
            queue.push_back(next[1]*columns + next[0]);
        }
    }

    int bombs = Math::Max(1, Math::Min(2, (mPlan.crates + mPlan.barrels + mPlan.dynamite)/
                                          Math::Max(1, letters.Count())));
    for (int l = 0; l < letters.Count(); l++)
    {
        int first = -1;
        for (int e = 0; e < bombs; e++)
        {
            int best = -1;
            for (int row = below; row < below + 5; row++)
            {
                for (int column = starts[l]; column < starts[l] + letters[l]->width; column++)
                {
                    int cellIndex = row*columns + column;
                    if (at(column, row) != Wood ||
                        (first >= 0 && std::abs(column - first%columns) + std::abs(row - first/columns) < 3))
                        continue;

                    if (best < 0 || steps[(size_t)cellIndex] > steps[(size_t)best])
                        best = cellIndex;
                }
            }

            if (best < 0)
                break;

            first = first < 0 ? best : first;
            int column = best%columns, row = best/columns;
            at(column, row) = Bomb;

            // A chest in the stone beside the crate, else under it
            int spots[4][2] = { { column - 1, row }, { column + 1, row }, { column, row - 1 }, { column, row + 1 } };
            for (auto& spot : spots)
            {
                if (spot[0] >= 0 && spot[0] < columns && spot[1] >= 0 && spot[1] < rows - above &&
                    at(spot[0], spot[1]) == Stone)
                {
                    at(spot[0], spot[1]) = Loot;
                    break;
                }
            }
        }
    }

    int bricks = 0;
    for (int row = 0; row < rows; row++)
    {
        float z = (float)row*cell;
        bool merlons = row == rows - 1;
        for (int column = 0; column < columns;)
        {
            int cellKind = at(column, row);
            float cx = ((float)column + 0.5f)*cell;
            Vec3F base(cx, depth*0.5f, z);

            if (merlons)
            {
                if (column%2 == 0)
                    AddPiece(Kind::Brick, mBrickMaterial, base + Vec3F(0.0f, 0.0f, cell*0.5f),
                             Vec3F(cell - 0.02f, depth, cell - 0.02f), Range(0, 3), 1.0f);
                column++;
                continue;
            }

            if (cellKind == Wood)
            {
                int wood = AddPiece(Kind::Wood, M::Timber, base + Vec3F(0.0f, 0.0f, cell*0.5f),
                                    Vec3F(cell - 0.02f, depth*0.94f, cell - 0.02f), Range(0, 1), 1.0f);
                mOut->pieces[wood].paint = Color4(178, 104, 52, 255);
                column++;
                continue;
            }

            if (cellKind == Bomb)
            {
                AddPiece(Kind::Explosive, M::Powder, base + Vec3F(0.0f, 0.0f, cell*0.5f), Vec3F(1.3f, 1.3f, 1.3f), 0,
                         1.0f);
                column++;
                continue;
            }

            if (cellKind == Loot)
            {
                AddLoot(base + Vec3F(0.0f, 0.0f, 0.02f), mPlan.loot);
                column++;
                continue;
            }

            // Stone in a running bond: two cells long from the columns of the parity of the row
            int length = column + 1 < columns && at(column + 1, row) == Stone && (column + row)%2 == 0 ? 2 : 1;
            AddPiece(Kind::Brick, mBrickMaterial,
                     Vec3F(((float)column + (float)length*0.5f)*cell, depth*0.5f, z + cell*0.5f),
                     Vec3F((float)length*cell - 0.02f, depth, cell - 0.02f), Range(0, 3), 1.0f);
            bricks++;
            column += length;
        }
    }

    mStageBricks += bricks;
    mOwnExplosives = true;
    mOwnChests = true;
}

void CastleArchitect::EmitDarts()
{
    static const int numbers[20] = { 20, 1, 18, 4, 13, 6, 10, 15, 2, 17, 3, 19, 7, 16, 8, 11, 14, 9, 12, 5 };
    const float thick = 0.5f;
    const Color4 black(40, 40, 44, 255);
    const Color4 cream(236, 222, 186, 255);
    const Color4 green(34, 140, 70, 255);

    float scale = Math::Clamp((float)mWidth/14.0f, 0.7f, 1.6f);
    float bull = 0.5f*scale;
    float outerBull = 1.1f*scale;
    float treble0 = 3.35f*scale;
    float treble1 = 4.0f*scale;
    float double0 = 5.45f*scale;
    float double1 = 6.1f*scale;
    float rim = 7.3f*scale;
    float plaques = 6.7f*scale;

    float cx = rim + 0.5f;
    float cz = rim + 1.4f;
    float back = 2.0f;

    auto point = [&](float angle, float radius)
    {
        return Vec3F(cx + std::cos(angle)*radius, back, cz + std::sin(angle)*radius);
    };

    auto paintPiece = [&](int piece, const Color4& paint, bool decor)
    {
        CastlePieceDef& def = mOut->pieces[piece];
        def.paint = paint;
        def.look = kPaintTile;
        def.fixed = true;
        def.decor = decor;
    };

    auto segment = [&](float a0, float a1, float r0, float r1, const Color4& paint, bool decor)
    {
        Vector<Vec3F> corners = { point(a0, r0), point(a0, r1), point(a1, r1), point(a1, r0) };
        int piece = AddSlab(Kind::Wood, M::Planks, corners, thick, 0, decor ? 1.0f : 40.0f);
        paintPiece(piece, paint, decor);
        return piece;
    };

    // The chest of a field behind its middle: nothing but its field opens it, not a shock nor a shot through a hole
    auto chest = [&](float angle, float radius, int score, float size)
    {
        Vec3F at = point(angle, radius) + Vec3F(0.0f, 0.35f*size + 0.06f, -0.36f*size);
        int piece = AddLoot(at, Math::Max(1, score*mPlan.loot/4), size);
        mOut->pieces[piece].fixed = true;
        mOut->pieces[piece].strength = 1000.0f;
        return piece;
    };

    Vector<Vec3F> disc;
    for (int k = 0; k < 12; k++)
        disc.Add(point(Math::PI()*2.0f*(float)k/12.0f, bull));

    int bullPiece = AddSlab(Kind::Wood, M::Planks, disc, thick, 0, 40.0f);
    paintPiece(bullPiece, kRed, false);
    mOut->pieces[bullPiece].trigger = chest(0.0f, 0.0f, 50, 0.6f*scale);

    for (int k = 0; k < 8; k++)
    {
        float a0 = Math::PI()*2.0f*(float)k/8.0f;
        mOut->pieces[segment(a0, a0 + Math::PI()*0.25f, bull, outerBull, green, false)].trigger =
            chest(a0 + Math::PI()*0.125f, (bull + outerBull)*0.5f, 25, 0.35f*scale);
    }

    const float slice = Math::PI()/10.0f;
    for (int k = 0; k < 20; k++)
    {
        float angle = Math::PI()*0.5f - (float)k*slice;
        float a0 = angle - slice*0.5f;
        float a1 = angle + slice*0.5f;
        bool dark = k%2 == 0;
        const Color4& single = dark ? black : cream;
        const Color4& ring = dark ? kRed : green;
        int number = numbers[k];

        mOut->pieces[segment(a0, a1, outerBull, treble0, single, false)].trigger =
            chest(angle, (outerBull + treble0)*0.55f, number, 0.6f*scale);
        mOut->pieces[segment(a0, a1, treble0, treble1, ring, false)].trigger =
            chest(angle, (treble0 + treble1)*0.5f, number*3, 0.5f*scale);
        mOut->pieces[segment(a0, a1, treble1, double0, single, false)].trigger =
            chest(angle, (treble1 + double0)*0.5f, number, 0.75f*scale);
        mOut->pieces[segment(a0, a1, double0, double1, ring, false)].trigger =
            chest(angle, (double0 + double1)*0.5f, number*2, 0.5f*scale);
        segment(a0, a1, double1, rim, black, true);

        float plaque = 0.95f*scale;
        int label = AddPiece(Kind::Wood, M::Planks, point(angle, plaques) + Vec3F(0.0f, -thick - 0.12f, 0.0f),
                             Vec3F(plaque, 0.2f, plaque*0.9f), 0, 1.0f);
        paintPiece(label, Color4(255, 255, 255, 255), true);
        mOut->pieces[label].look = kNumbersTile;
        mOut->pieces[label].cell = number - 1;
    }

    // The stand: a post on either side of the board and a bar over it
    for (int side = 0; side < 2; side++)
    {
        float x = cx + (side == 0 ? -1.0f : 1.0f)*(rim + 0.4f);
        int post = AddPiece(Kind::Wood, M::Timber, Vec3F(x, back - thick*0.5f, (cz + rim + 0.3f)*0.5f),
                            Vec3F(0.5f, 0.6f, cz + rim + 0.3f), 1, 1.0f);
        mOut->pieces[post].fixed = true;
        mOut->pieces[post].decor = true;
    }

    int bar = AddPiece(Kind::Wood, M::Timber, Vec3F(cx, back - thick*0.5f, cz + rim + 0.55f),
                       Vec3F(rim*2.0f + 1.3f, 0.6f, 0.5f), 1, 1.0f);
    mOut->pieces[bar].fixed = true;
    mOut->pieces[bar].decor = true;

    mOwnExplosives = true;
    mOwnChests = true;
}

void CastleArchitect::EmitBoulders()
{
    int count = mPlan.count > 0 ? mPlan.count : 3;
    float radius = 1.45f*Math::Clamp(mHeightScale, 0.7f, 1.8f);
    float span = Math::Max((float)mWidth - radius*2.0f, (float)(count - 1)*(radius*2.0f + 0.6f));

    // Each boulder at the front edge is held by a low log: pulled over it, it rolls down; spread over the fort's width
    for (int i = 0; i < count; i++)
    {
        float r = radius*(0.92f + 0.16f*Unit());
        float x = (count > 1 ? (float)i*span/(float)(count - 1) : 0.0f) + radius;
        int boulder = AddPiece(Kind::Brick, M::Granite, Vec3F(x, radius + 0.2f, r + 0.01f),
                               Vec3F(r*2.0f, r*2.0f, r*2.0f), Range(0, 2), 60.0f);
        mOut->pieces[boulder].shape = Shape::Ball;
        // As heavy as a boulder of the old size whatever its size: the winch drags it over the edge
        mOut->pieces[boulder].mass = 1.6f*std::pow(1.45f/r, 3.0f);
        mOut->pieces[boulder].paint = Color4(176, 170, 160, 255);

        AddPiece(Kind::Wood, M::Timber, Vec3F(x, radius + 0.2f - r*0.6f, 0.12f), Vec3F(r*1.2f, 0.3f, 0.24f), 0, 0.3f);
    }

    mOwnExplosives = true;
    mOwnChests = true;
}

void CastleArchitect::EmitMystery()
{
    const float side = 3.0f;
    const float wall = 0.24f;
    const float pitchX = 8.0f;
    const float pitchY = 9.0f;
    int count = mPlan.count > 0 ? mPlan.count : Math::Clamp(mWidth/4, 3, 12);
    int perRow = Math::Min(count, Math::Max(3, Math::RoundToInt(std::sqrt((float)count))));

    // What every crate hides: the chests of the plan, then its bombs, the rest empty, shuffled
    Vector<int> contents;
    for (int i = 0; i < count; i++)
        contents.Add(i < mPlan.chests ? 1 : (i < mPlan.chests + mPlan.dynamite + mPlan.crates ? 2 : 0));

    for (int i = count - 1; i > 0; i--)
    {
        int j = Range(0, i);
        int swap = contents[i];
        contents[i] = contents[j];
        contents[j] = swap;
    }

    for (int i = 0; i < count; i++)
    {
        int row = i/perRow;
        int column = i%perRow;
        float x = ((float)column + (row%2 == 1 ? 0.5f : 0.0f))*pitchX + side + (Unit() - 0.5f)*1.6f;
        float y = (float)row*pitchY + side + (Unit() - 0.5f)*1.4f;
        float turn = (Unit() - 0.5f)*0.8f;
        Vec3F base(x, y, 0.0f);

        int chest = -1;
        if (contents[i] == 1)
        {
            chest = AddLoot(base + Vec3F(0.0f, 0.0f, 0.01f), mPlan.loot*(1 + Range(0, 2)), 1.6f);
            mOut->pieces[chest].rotation = TurnZ(turn);
        }
        else if (contents[i] == 2)
            AddDynamite(base + Vec3F(0.0f, 0.0f, 0.01f), turn);

        int panels[4];
        for (int f = 0; f < 4; f++)
        {
            float angle = turn + Math::PI()*0.5f*(float)f;
            Vec3F out = Flat(angle - Math::PI()*0.5f, 1.0f);
            float width = f%2 == 0 ? side : side - wall*2.0f - 0.02f;
            panels[f] = AddPiece(Kind::Wood, M::Planks,
                                 base + out*(side*0.5f - wall*0.5f) + Vec3F(0.0f, 0.0f, side*0.5f + 0.01f),
                                 Vec3F(width, wall, side), 0, 0.55f);
            CastlePieceDef& def = mOut->pieces[panels[f]];
            def.rotation = TurnZ(angle);
            def.look = kQuestionTile;
            def.paint = Color4(255, 255, 255, 255);
            def.trigger = chest;
        }

        int lid = AddPiece(Kind::Wood, M::Planks, base + Vec3F(0.0f, 0.0f, side + wall*0.5f + 0.02f),
                           Vec3F(side, side, wall), 0, 0.55f);
        mOut->pieces[lid].rotation = TurnZ(turn);
        mOut->pieces[lid].look = kQuestionTile;
        mOut->pieces[lid].paint = Color4(255, 255, 255, 255);
        mOut->pieces[lid].trigger = chest;

        for (int f = 0; f < 4; f++)
        {
            Vec3F corner = base + Flat(turn + Math::PI()*0.5f*(float)f - Math::PI()*0.75f, side*0.68f);
            AddJoint(panels[f], panels[(f + 3)%4], corner + Vec3F(0.0f, 0.0f, side*0.5f), 0.5f, JointKind::Tie);
            AddJoint(lid, panels[f],
                     base + Flat(turn + Math::PI()*0.5f*(float)f - Math::PI()*0.5f, side*0.45f) +
                         Vec3F(0.0f, 0.0f, side),
                     0.5f, JointKind::Tie);
        }
    }

    mOwnExplosives = true;
    mOwnChests = true;
}
