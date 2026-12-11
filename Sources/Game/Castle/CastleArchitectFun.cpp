#include "o2/stdafx.h"
#include "CastleArchitect.h"

#include "o2/Utils/Math/Math.h"

#include <cmath>

// The show structures of the bonus levels: toys broken for the coins inside them, each in its own way - a row of powder
// huts going off one after another, huts on stilts, a word of wood in a stone wall burning down to its bombs, a dart
// board with chests behind its sectors, boulders pulled down onto a fort, crates with a question on them, rockets that
// go up when their button is hit, a tower of girders, a glass house, a shooting gallery, skittles with chests on them

namespace
{
    typedef CastlePieceDef::Kind Kind;
    typedef CastlePieceDef::Shape Shape;
    typedef CastleJointDef::Kind JointKind;
    namespace M = CastleMaterials;

    const int kSheetTile = 18;
    const int kQuestionTile = 24;
    const int kPaintTile = 25;
    const int kNumbersTile = 26;
    const int kTargetTile = 28;

    const Color4 kWhite(244, 244, 240, 255);
    const Color4 kRed(212, 52, 46, 255);

    Quat TurnZ(float angle)
    {
        return Quat::FromAxisAngle(Vec3F(0.0f, 0.0f, 1.0f), angle);
    }

    Quat TurnX(float angle)
    {
        return Quat::FromAxisAngle(Vec3F(1.0f, 0.0f, 0.0f), angle);
    }

    Vec3F Cross(const Vec3F& a, const Vec3F& b)
    {
        return Vec3F(a.y*b.z - a.z*b.y, a.z*b.x - a.x*b.z, a.x*b.y - a.y*b.x);
    }

    Vec3F Normalize(const Vec3F& v)
    {
        float length = std::sqrt(v.x*v.x + v.y*v.y + v.z*v.z);
        return length > 1e-6f ? v*(1.0f/length) : Vec3F(0.0f, 0.0f, 1.0f);
    }

    Vec3F Flat(float angle, float length)
    {
        return Vec3F(std::cos(angle)*length, std::sin(angle)*length, 0.0f);
    }

    // A ring of points round the axis z at the height: a prism takes the bottom ring, then the top one
    void AddRing(Vector<Vec3F>& points, int sides, float radius, float z)
    {
        for (int k = 0; k < sides; k++)
        {
            float angle = Math::PI()*2.0f*((float)k + 0.5f)/(float)sides;
            points.Add(Vec3F(std::cos(angle)*radius, std::sin(angle)*radius, z));
        }
    }

    // Letters of a word wall, five rows from the top; every cell of a letter touches the next one by a side, so a fire
    // runs through all of it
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

// Raises what was built since the first piece and joint by the height: what was fixed to the ground holds to the floor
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

// A row of plank huts along the horizon, a powder crate and a chest in each and a barrel out in every gap: the blast of
// a hut sets off the barrels beside it, and they set off the huts beyond. The chest stands at the back wall, where a
// boulder from behind breaks in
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

// Plank huts high up on timber legs braced as a water tower's, a chest in every one: a leg broken, burnt or pulled away
// brings its hut down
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
                Beam girt = AddBeam(M::Timber, a + along*(leg*0.6f), b - along*(leg*0.6f), 0.26f, 0.26f, 1.0f, false, 2);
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
                Beam brace = AddBeam(M::Timber, a + along*(leg*0.8f) + out*0.3f, b - along*(leg*0.8f) + out*0.3f, 0.2f, 0.2f, 0.8f,
                                     false, 2);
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

// A wall of stone with a word laid in it in wood and powder crates in its letters: a fire runs along the letters and sets
// the crates off one after another; they blow the stone apart and the chests hidden in the niches next to them fall out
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

    int bombs = Math::Max(1, Math::Min(2, (mPlan.crates + mPlan.barrels + mPlan.dynamite)/Math::Max(1, letters.Count())));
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
                    if (at(column, row) != Wood || (first >= 0 && std::abs(column - first%columns) + std::abs(row - first/columns) < 3))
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
                if (spot[0] >= 0 && spot[0] < columns && spot[1] >= 0 && spot[1] < rows - above && at(spot[0], spot[1]) == Stone)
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
                    AddPiece(Kind::Brick, mBrickMaterial, base + Vec3F(0.0f, 0.0f, cell*0.5f), Vec3F(cell - 0.02f, depth, cell - 0.02f),
                             Range(0, 3), 1.0f);
                column++;
                continue;
            }

            if (cellKind == Wood)
            {
                int wood = AddPiece(Kind::Wood, M::Timber, base + Vec3F(0.0f, 0.0f, cell*0.5f), Vec3F(cell - 0.02f, depth*0.94f, cell - 0.02f),
                                    Range(0, 1), 1.0f);
                mOut->pieces[wood].paint = Color4(178, 104, 52, 255);
                column++;
                continue;
            }

            if (cellKind == Bomb)
            {
                AddPiece(Kind::Explosive, M::Powder, base + Vec3F(0.0f, 0.0f, cell*0.5f), Vec3F(1.3f, 1.3f, 1.3f), 0, 1.0f);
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
            AddPiece(Kind::Brick, mBrickMaterial, Vec3F(((float)column + (float)length*0.5f)*cell, depth*0.5f, z + cell*0.5f),
                     Vec3F((float)length*cell - 0.02f, depth, cell - 0.02f), Range(0, 3), 1.0f);
            bricks++;
            column += length;
        }
    }

    mStageBricks += bricks;
    mOwnExplosives = true;
    mOwnChests = true;
}

// A great dart board on a stand, every sector painted as on a real board with its number round the rim. Behind every
// scoring field - a single, the treble, the double, the bulls - stands a chest worth its score: the field a shot breaks
// out opens its own chest and no other. The board and the chests stand fixed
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

    auto point = [&](float angle, float radius) { return Vec3F(cx + std::cos(angle)*radius, back, cz + std::sin(angle)*radius); };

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

    // The chest of a field behind its middle, worth the score: nothing but its field opens it, not a shock nor a shot
    // through a hole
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
        int post = AddPiece(Kind::Wood, M::Timber, Vec3F(x, back - thick*0.5f, (cz + rim + 0.3f)*0.5f), Vec3F(0.5f, 0.6f, cz + rim + 0.3f),
                            1, 1.0f);
        mOut->pieces[post].fixed = true;
        mOut->pieces[post].decor = true;
    }

    int bar = AddPiece(Kind::Wood, M::Timber, Vec3F(cx, back - thick*0.5f, cz + rim + 0.55f), Vec3F(rim*2.0f + 1.3f, 0.6f, 0.5f), 1, 1.0f);
    mOut->pieces[bar].fixed = true;
    mOut->pieces[bar].decor = true;

    mOwnExplosives = true;
    mOwnChests = true;
}

// Boulders on a height behind a fort: a hook pulls one over the edge and it rolls down onto the fort
void CastleArchitect::EmitBoulders()
{
    int count = mPlan.count > 0 ? mPlan.count : 3;
    float radius = 1.45f*Math::Clamp(mHeightScale, 0.7f, 1.8f);
    float span = Math::Max((float)mWidth - radius*2.0f, (float)(count - 1)*(radius*2.0f + 0.6f));

    // Each boulder at the front edge held by a low log in front of it: pulled over the log, it rolls down. They are
    // spread over the width of what stands below
    for (int i = 0; i < count; i++)
    {
        float r = radius*(0.92f + 0.16f*Unit());
        float x = (count > 1 ? (float)i*span/(float)(count - 1) : 0.0f) + radius;
        int boulder = AddPiece(Kind::Brick, M::Granite, Vec3F(x, radius + 0.2f, r + 0.01f), Vec3F(r*2.0f, r*2.0f, r*2.0f),
                               Range(0, 2), 60.0f);
        mOut->pieces[boulder].shape = Shape::Ball;
        // As heavy as a boulder of the old size whatever its size: the winch drags it over the edge
        mOut->pieces[boulder].mass = 1.6f*std::pow(1.45f/r, 3.0f);
        mOut->pieces[boulder].paint = Color4(176, 170, 160, 255);

        AddPiece(Kind::Wood, M::Timber, Vec3F(x, radius + 0.2f - r*0.6f, 0.12f), Vec3F(r*1.2f, 0.3f, 0.24f), 0, 0.3f);
    }

    mOwnExplosives = true;
    mOwnChests = true;
}

// Big crates with a question mark on every side spread wide over the land: some hide a chest, the rest nothing (or a bomb
// if the plan has any). A shot into a crate with a chest opens the chest at once; they stand far enough apart for a shot
// to open one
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
            panels[f] = AddPiece(Kind::Wood, M::Planks, base + out*(side*0.5f - wall*0.5f) + Vec3F(0.0f, 0.0f, side*0.5f + 0.01f),
                                 Vec3F(width, wall, side), 0, 0.55f);
            CastlePieceDef& def = mOut->pieces[panels[f]];
            def.rotation = TurnZ(angle);
            def.look = kQuestionTile;
            def.paint = Color4(255, 255, 255, 255);
            def.trigger = chest;
        }

        int lid = AddPiece(Kind::Wood, M::Planks, base + Vec3F(0.0f, 0.0f, side + wall*0.5f + 0.02f), Vec3F(side, side, wall), 0, 0.55f);
        mOut->pieces[lid].rotation = TurnZ(turn);
        mOut->pieces[lid].look = kQuestionTile;
        mOut->pieces[lid].paint = Color4(255, 255, 255, 255);
        mOut->pieces[lid].trigger = chest;

        for (int f = 0; f < 4; f++)
        {
            Vec3F corner = base + Flat(turn + Math::PI()*0.5f*(float)f - Math::PI()*0.75f, side*0.68f);
            AddJoint(panels[f], panels[(f + 3)%4], corner + Vec3F(0.0f, 0.0f, side*0.5f), 0.5f, JointKind::Tie);
            AddJoint(lid, panels[f], base + Flat(turn + Math::PI()*0.5f*(float)f - Math::PI()*0.5f, side*0.45f) + Vec3F(0.0f, 0.0f, side),
                     0.5f, JointKind::Tie);
        }
    }

    mOwnExplosives = true;
    mOwnChests = true;
}

// A row of rockets of iron sheets, each before its launch tower of girders, and a yellow console in front of every one:
// a shot into its big red button fires the rocket. It climbs straight up on its jet and bursts high in the sky, and the
// coins it carries rain down
void CastleArchitect::EmitLaunch()
{
    int count = mPlan.count > 0 ? mPlan.count : Math::Clamp(mWidth/6, 1, 4);
    const float pitch = 5.6f;
    const float radius = 1.05f;
    const int sides = 16;
    const Color4 rust(196, 84, 46, 255);
    const Color4 yellow(236, 192, 48, 255);

    auto girder = [&](const Vec3F& center, const Vec3F& size)
    {
        int index = AddPiece(Kind::Metal, M::Steel, center, size, 2, 1000.0f);
        mOut->pieces[index].fixed = true;
        mOut->pieces[index].decor = true;
        mOut->pieces[index].passing = true;
        mOut->pieces[index].paint = rust;
        return index;
    };

    for (int i = 0; i < count; i++)
    {
        float cx = (float)i*pitch + 2.8f;
        float cy = 5.0f;
        float height = (7.0f + (float)(i%2)*1.2f + Unit()*0.6f)*mHeightScale;

        int pad = AddPiece(Kind::Brick, M::Concrete, Vec3F(cx, cy + 0.6f, 0.15f), Vec3F(4.6f, 5.6f, 0.3f), 0, 1000.0f);
        mOut->pieces[pad].fixed = true;
        mOut->pieces[pad].decor = true;
        mOut->pieces[pad].passing = true;
        float z = 0.3f;
        float bottom = z + 1.3f;

        Vector<Vec3F> body;
        AddRing(body, sides, radius, 0.0f);
        AddRing(body, sides, radius, height);
        int engine = AddPrism(Kind::Explosive, M::Gas, Vec3F(cx, cy, bottom), body, 0, 1.4f);
        CastlePieceDef& engineDef = mOut->pieces[engine];
        engineDef.look = kSheetTile;
        engineDef.paint = kWhite;
        engineDef.thrust = 1.4f;
        engineDef.lift = 210.0f;
        engineDef.loot = Math::Max(1, mPlan.loot);

        Vector<Vec3F> cone;
        AddRing(cone, sides, radius + 0.03f, 0.0f);
        AddRing(cone, sides, radius*0.55f, 1.5f);
        for (int k = 0; k < sides; k++)
            cone.Add(Vec3F(0.0f, 0.0f, 2.4f));

        int nose = AddPrism(Kind::Metal, M::Sheet, Vec3F(cx, cy, bottom + height + 0.02f), cone, 1, 1000.0f);
        mOut->pieces[nose].paint = kRed;
        mOut->pieces[nose].mass = 0.3f;
        AddJoint(engine, nose, Vec3F(cx, cy, bottom + height), 40.0f);

        // Fins down to the pad: the rocket stands on them
        for (int k = 0; k < 4; k++)
        {
            float angle = Math::PI()*0.25f + Math::PI()*0.5f*(float)k;
            Vec3F out = Flat(angle, 1.0f);
            Vec3F foot(cx, cy, z);
            float in = radius + 0.04f;
            Vector<Vec3F> corners = { foot + out*in, foot + out*(in + 1.3f), foot + out*(in + 0.5f) + Vec3F(0.0f, 0.0f, 2.3f),
                                      foot + out*in + Vec3F(0.0f, 0.0f, 3.4f) };
            int fin = AddSlab(Kind::Metal, M::Sheet, corners, 0.14f, 1, 1000.0f);
            mOut->pieces[fin].paint = kRed;
            mOut->pieces[fin].mass = 0.3f;
            AddJoint(engine, fin, foot + out*radius + Vec3F(0.0f, 0.0f, 1.8f), 40.0f);
        }

        // The launch tower behind it: four posts, rungs round them and two arms reaching to the rocket
        float tower = height + bottom + 1.6f;
        const float side = 1.5f;
        Vec3F foot(cx, cy + radius + 0.3f + side*0.5f, z);
        const float post = 0.24f;
        for (int k = 0; k < 4; k++)
        {
            float sx = k == 0 || k == 3 ? -0.5f : 0.5f;
            float sy = k < 2 ? -0.5f : 0.5f;
            girder(foot + Vec3F(sx*side, sy*side, tower*0.5f), Vec3F(post, post, tower));
        }

        for (float level = 1.8f; level < tower - 0.3f; level += 1.8f)
        {
            girder(foot + Vec3F(0.0f, -side*0.5f, level), Vec3F(side, post*0.7f, post*0.7f));
            girder(foot + Vec3F(0.0f, side*0.5f, level), Vec3F(side, post*0.7f, post*0.7f));
            girder(foot + Vec3F(-side*0.5f, 0.0f, level), Vec3F(post*0.7f, side, post*0.7f));
            girder(foot + Vec3F(side*0.5f, 0.0f, level), Vec3F(post*0.7f, side, post*0.7f));
        }

        float from = cy + std::sqrt(radius*radius - side*side*0.25f) + 0.15f;
        float to = foot.y - side*0.5f;
        for (float t : { 0.45f, 0.8f })
        {
            for (float sx : { -0.5f, 0.5f })
                girder(Vec3F(cx + sx*side, (from + to)*0.5f, bottom + height*t), Vec3F(post, to - from, post));
        }

        // The console: a yellow desk with its top sloping to the battery and the big red button on the slope
        Vec3F console(cx, cy - 4.2f, 0.0f);
        Vector<Vec3F> wedge = { Vec3F(-1.2f, -0.65f, 0.0f), Vec3F(1.2f, -0.65f, 0.0f), Vec3F(1.2f, 0.65f, 0.0f), Vec3F(-1.2f, 0.65f, 0.0f),
                                Vec3F(-1.2f, -0.65f, 0.75f), Vec3F(1.2f, -0.65f, 0.75f), Vec3F(1.2f, 0.65f, 2.05f), Vec3F(-1.2f, 0.65f, 2.05f) };
        int desk = AddPrism(Kind::Metal, M::Steel, console, wedge, 2, 1000.0f);
        CastlePieceDef& deskDef = mOut->pieces[desk];
        deskDef.fixed = true;
        deskDef.passing = true;
        deskDef.paint = yellow;
        deskDef.trigger = engine;

        float tilt = std::atan2(1.3f, 1.3f);
        Vec3F normal(0.0f, -std::sin(tilt), std::cos(tilt));
        Vector<Vec3F> knob;
        AddRing(knob, 20, 0.85f, 0.0f);
        AddRing(knob, 20, 0.85f, 0.25f);
        AddRing(knob, 20, 0.72f, 0.5f);
        for (Vec3F& point : knob)
            point = Vec3F(point.x, point.y*std::cos(tilt) - point.z*std::sin(tilt), point.y*std::sin(tilt) + point.z*std::cos(tilt));

        int button = AddPrism(Kind::Metal, M::Sheet, console + Vec3F(0.0f, 0.0f, 1.4f) + normal*0.03f, knob, 1, 1000.0f);
        CastlePieceDef& buttonDef = mOut->pieces[button];
        buttonDef.fixed = true;
        buttonDef.passing = true;
        buttonDef.paint = kRed;
        buttonDef.trigger = engine;
    }

    mOwnExplosives = true;
    mOwnChests = true;
}

// A tower of girders on four legs that lean in as they rise, three platforms: a crate of powder and a chest on each of the
// lower two, a chest on the top one. They stand apart beyond the reach of a blast: a crate brings its storey down and
// what is above falls with it
void CastleArchitect::EmitEiffel()
{
    float height = Math::Max(10.0f, 17.0f*mHeightScale);
    float base = 4.0f*Math::Clamp(mHeightScale, 0.85f, 1.3f);
    float c = base + 1.2f;
    Vec3F center(c, c, 0.0f);
    const float top = 0.38f;
    const float member = 0.42f;
    const int tint = 3;

    auto half = [&](float t) { return top + (base - top)*std::pow(1.0f - t, 1.7f); };
    auto corner = [&](int k, float t)
    {
        float sx = k == 0 || k == 3 ? -1.0f : 1.0f;
        float sy = k < 2 ? -1.0f : 1.0f;
        return center + Vec3F(sx*half(t), sy*half(t), t*height);
    };

    const float levels[] = { 0.0f, 0.28f, 0.5f, 0.7f, 1.0f };
    const int levelCount = 5;
    Vector<Member> legs[4];
    for (int k = 0; k < 4; k++)
    {
        for (int l = 0; l + 1 < levelCount; l++)
        {
            Member part = AddMember(M::Steel, corner(k, levels[l]), corner(k, levels[l + 1]), member, member, 0.5f, 2.2f, tint, 1);
            if (!legs[k].IsEmpty())
                JoinMembers(legs[k].Last(), part, corner(k, levels[l]), 1.0f);
            else if (!part.parts.IsEmpty())
                AddJoint(part.parts[0], -1, corner(k, 0.0f), 2.0f);

            legs[k].Add(part);
        }
    }

    // Girts round the legs at every level, and the arches between the feet: braces from a foot up to the first girt
    for (int l = 1; l + 1 < levelCount; l++)
    {
        for (int k = 0; k < 4; k++)
        {
            int n = (k + 1)%4;
            Vec3F a = corner(k, levels[l]);
            Vec3F b = corner(n, levels[l]);
            Vec3F along = Normalize(b - a);
            Member girt = AddMember(M::Steel, a + along*(member*0.7f), b - along*(member*0.7f), member*0.8f, member*0.8f, 0.5f, 2.4f,
                                    tint, 1);
            JoinMembers(girt, legs[k][l - 1], a + along*(member*0.7f), 0.8f);
            JoinMembers(girt, legs[n][l - 1], b - along*(member*0.7f), 0.8f);
        }
    }

    for (int k = 0; k < 4; k++)
    {
        int n = (k + 1)%4;
        for (int side = 0; side < 2; side++)
        {
            int from = side == 0 ? k : n;
            int to = side == 0 ? n : k;
            Vec3F a = corner(from, 0.05f);
            Vec3F mid = (corner(k, levels[1]) + corner(n, levels[1]))*0.5f;
            Vec3F b = corner(to, levels[1])*0.35f + mid*0.65f;
            Vec3F along = Normalize(b - a);
            Member brace = AddMember(M::Steel, a + along*member, b - along*member*0.6f, member*0.6f, member*0.6f, 0.5f, 2.4f, tint, 1);
            JoinMembers(brace, legs[from][0], a + along*member, 0.7f);
        }
    }

    // The platforms on the girts, with what they carry on the side to the battery
    int bombs = mPlan.barrels + mPlan.crates + mPlan.dynamite;
    int chests = Math::Max(mPlan.chests, 3);
    for (int p = 0; p < 3; p++)
    {
        float t = levels[p + 1];
        float h = half(t) - member*0.9f;
        float z = t*height + member*0.5f;
        int deck = AddPiece(Kind::Wood, M::Planks, center + Vec3F(0.0f, 0.0f, z + 0.13f), Vec3F(h*2.0f, h*2.0f, 0.26f), 1, 1.5f);
        for (int k = 0; k < 4; k++)
        {
            Vec3F at = corner(k, t);
            int leg = MemberPiece(legs[k][p], at);
            if (leg < 0 && p + 1 < legs[k].Count())
                leg = MemberPiece(legs[k][p + 1], at);
            AddJoint(deck, leg, at + Vec3F(0.0f, 0.0f, member*0.5f), 1.2f);
        }

        float floor = z + 0.27f;
        float side = p%2 == 0 ? -1.0f : 1.0f;
        if (p < 2 && bombs > 0)
        {
            AddBarrel(center + Vec3F(side*h*0.5f, -h*0.4f, floor), true);
            bombs--;
        }

        if (chests > 0)
        {
            AddLoot(center + Vec3F(p < 2 ? -side*h*0.5f : 0.0f, p < 2 ? -h*0.4f : 0.0f, floor), mPlan.loot, p < 2 ? 0.9f : 0.75f);
            chests--;
        }
    }

    // The spire
    Member spire = AddMember(M::Steel, center + Vec3F(0.0f, 0.0f, height), center + Vec3F(0.0f, 0.0f, height + 2.2f), 0.24f, 0.24f,
                             0.5f, 2.2f, 2, 0);
    for (int k = 0; k < 4; k++)
        JoinMembers(spire, legs[k].Last(), center + Vec3F(0.0f, 0.0f, height), 0.6f);

    mOwnExplosives = true;
    mOwnChests = true;
}

// A glass house on a white frame: walls and a gable roof of panes, tables of flower pots and chests inside, seen through
void CastleArchitect::EmitGreenhouse()
{
    float length = Math::Clamp((float)mWidth, 6.0f, 22.0f);
    float depth = 5.0f*Math::Clamp(mHeightScale, 1.0f, 1.4f);
    float wall = Math::Max(2.6f, 3.2f*mHeightScale);
    const float post = 0.24f;
    const float pane = 0.08f;
    int bays = Math::Max(3, Math::RoundToInt(length/2.4f));
    float bay = length/(float)bays;
    float rise = depth*0.36f;

    auto paintWhite = [&](const Beam& beam)
    {
        for (int piece : { beam.a, beam.b })
        {
            if (piece >= 0)
            {
                mOut->pieces[piece].paint = kWhite;
                mOut->pieces[piece].look = kPaintTile;
            }
        }
    };

    // Posts round the walls, a sill and a plate along the front and the back
    Vector<Beam> front, backPosts;
    for (int i = 0; i <= bays; i++)
    {
        float x = (float)i*bay;
        for (int side = 0; side < 2; side++)
        {
            float y = side == 0 ? 0.0f : depth;
            Beam beam = AddBeam(M::Timber, Vec3F(x, y, 0.0f), Vec3F(x, y, wall), post, post, 1.2f, false);
            AddJoint(beam.a, -1, Vec3F(x, y, 0.05f), 1.2f);
            paintWhite(beam);
            (side == 0 ? front : backPosts).Add(beam);
        }
    }

    Vector<Beam> sides[2];
    for (int s = 0; s < 2; s++)
    {
        float x = s == 0 ? 0.0f : length;
        for (int j = 1; j < 2; j++)
        {
            float y = depth*(float)j/2.0f;
            Beam beam = AddBeam(M::Timber, Vec3F(x, y, 0.0f), Vec3F(x, y, wall + rise*(1.0f - Math::Abs(y - depth*0.5f)/(depth*0.5f))),
                                post, post, 1.2f, false);
            AddJoint(beam.a, -1, Vec3F(x, y, 0.05f), 1.2f);
            paintWhite(beam);
            sides[s].Add(beam);
        }
    }

    // Panes between the posts in two rows, on the walls and the gables
    float lower = wall*0.42f;
    for (int i = 0; i < bays; i++)
    {
        float x = ((float)i + 0.5f)*bay;
        for (int side = 0; side < 2; side++)
        {
            float y = side == 0 ? 0.0f : depth;
            for (int row = 0; row < 2; row++)
            {
                float z0 = row == 0 ? 0.05f : lower + 0.04f;
                float z1 = row == 0 ? lower - 0.04f : wall - 0.04f;
                int glass = AddPane(Vec3F(x, y, (z0 + z1)*0.5f), Vec3F(bay - post - 0.04f, pane, z1 - z0), 1, 0.7f);
                Beam& left = side == 0 ? front[i] : backPosts[i];
                Beam& right = side == 0 ? front[i + 1] : backPosts[i + 1];
                AddJoint(glass, left.a, Vec3F(x - bay*0.5f, y, (z0 + z1)*0.5f), 0.5f, JointKind::Tie);
                AddJoint(glass, right.a, Vec3F(x + bay*0.5f, y, (z0 + z1)*0.5f), 0.5f, JointKind::Tie);
            }
        }
    }

    for (int s = 0; s < 2; s++)
    {
        float x = s == 0 ? 0.0f : length;
        for (int half = 0; half < 2; half++)
        {
            float y0 = half == 0 ? post*0.5f + 0.02f : depth*0.5f + post*0.5f + 0.02f;
            float y1 = half == 0 ? depth*0.5f - post*0.5f - 0.02f : depth - post*0.5f - 0.02f;
            int glass = AddPane(Vec3F(x, (y0 + y1)*0.5f, wall*0.5f), Vec3F(pane, y1 - y0, wall - 0.1f), 1, 0.7f);
            AddJoint(glass, sides[s][0].a, Vec3F(x, depth*0.5f, wall*0.5f), 0.5f, JointKind::Tie);

            // A triangle of the gable under the slope, its face outwards
            float outer = half == 0 ? y0 : y1;
            float inner = half == 0 ? y1 : y0;
            float peak = wall + rise*(1.0f - (post*0.5f + 0.02f)/(depth*0.5f)) - 0.08f;
            Vector<Vec3F> corners = { Vec3F(x, outer, wall + 0.03f), Vec3F(x, inner, wall + 0.03f), Vec3F(x, inner, peak) };
            Vec3F normal = Cross(corners[1] - corners[0], corners[2] - corners[0]);
            if ((normal.x > 0.0f) != (s == 1))
                corners = { corners[2], corners[1], corners[0] };

            int gable = AddSlab(Kind::Glass, M::Glass, corners, pane, 0, 0.7f);
            mOut->pieces[gable].style = 1;
            AddJoint(gable, sides[s][0].a, Vec3F(x, depth*0.5f, wall + rise*0.3f), 0.5f, JointKind::Tie);
        }
    }

    // The roof: rafters on the posts up to a ridge, panes between them on both slopes
    Beam ridge = AddBeam(M::Timber, Vec3F(-0.1f, depth*0.5f, wall + rise + post*0.5f), Vec3F(length + 0.1f, depth*0.5f, wall + rise + post*0.5f),
                         post, post, 1.2f, true);
    paintWhite(ridge);
    for (int s = 0; s < 2; s++)
        AddJoint(BeamPiece(ridge, Vec3F(s == 0 ? 0.0f : length, depth*0.5f, wall + rise)), sides[s][0].b >= 0 ? sides[s][0].b : sides[s][0].a,
                 Vec3F(s == 0 ? 0.0f : length, depth*0.5f, wall + rise), 1.0f);

    float slope = std::atan2(rise, depth*0.5f);
    float slant = std::sqrt(rise*rise + depth*depth*0.25f);
    for (int i = 0; i <= bays; i++)
    {
        float x = (float)i*bay;
        for (int side = 0; side < 2; side++)
        {
            float y = side == 0 ? 0.0f : depth;
            Vec3F from(x, y, wall + post*0.5f);
            Vec3F to(x, depth*0.5f + (side == 0 ? -post : post), wall + rise);
            Beam rafter = AddBeam(M::Timber, from, to, post*0.8f, post*0.8f, 1.0f, false);
            paintWhite(rafter);
            Beam& postBeam = side == 0 ? front[i] : backPosts[i];
            AddJoint(rafter.a, postBeam.b >= 0 ? postBeam.b : postBeam.a, from, 1.0f);
            AddJoint(rafter.a, BeamPiece(ridge, to), to, 1.0f);
        }

        if (i == bays)
            break;

        for (int side = 0; side < 2; side++)
        {
            float sign = side == 0 ? 1.0f : -1.0f;
            Vec3F middle(((float)i + 0.5f)*bay, side == 0 ? depth*0.25f : depth*0.75f, wall + rise*0.5f + 0.12f);
            int glass = AddPane(middle, Vec3F(bay - post - 0.04f, slant - post*2.0f - 0.25f, pane), 1, 0.7f);
            mOut->pieces[glass].rotation = TurnX(sign*slope);
            AddJoint(glass, BeamPiece(ridge, Vec3F(middle.x, depth*0.5f, wall + rise)), Vec3F(middle.x, depth*0.5f, wall + rise), 0.5f,
                     JointKind::Tie);
        }
    }

    // Inside: two rows of little tables, a chest or a pot of flowers on each: a table that goes down takes only its own
    float benchZ = 1.1f;
    for (int b = 0; b < 2; b++)
    {
        float y = b == 0 ? depth*0.3f : depth*0.7f;
        float x0 = 1.2f;
        float x1 = length - 1.2f;
        int items = Math::Max(2, (int)((x1 - x0)/2.4f) + 1);
        for (int k = 0; k < items; k++)
        {
            float x = x0 + (float)k*(x1 - x0)/(float)Math::Max(1, items - 1);
            int top = AddPiece(Kind::Wood, M::Planks, Vec3F(x, y, benchZ - 0.1f), Vec3F(1.4f, 1.2f, 0.2f), 1, 2.0f);
            int leg = AddPiece(Kind::Wood, M::Timber, Vec3F(x, y, (benchZ - 0.2f)*0.5f), Vec3F(0.35f, 0.35f, benchZ - 0.2f), 1, 2.0f);
            AddJoint(top, leg, Vec3F(x, y, benchZ - 0.2f), 2.0f);
            AddJoint(leg, -1, Vec3F(x, y, 0.05f), 2.0f);

            if ((k + b)%2 == 0)
            {
                AddLoot(Vec3F(x, y, benchZ), mPlan.loot, 0.85f);
                continue;
            }

            Vector<Vec3F> pot;
            AddRing(pot, 8, 0.28f, 0.0f);
            AddRing(pot, 8, 0.36f, 0.5f);
            AddPrism(Kind::Brick, M::Adobe, Vec3F(x, y, benchZ + 0.01f), pot, 0, 0.5f);
            int leaves = AddPiece(Kind::Wood, M::Boards, Vec3F(x, y, benchZ + 0.85f), Vec3F(0.6f, 0.6f, 0.6f), 0, 0.3f);
            mOut->pieces[leaves].paint = Color4(76, 156, 64, 255);
            mOut->pieces[leaves].look = kPaintTile;
            mOut->pieces[leaves].rotation = TurnZ(0.4f*(float)k);
        }
    }

    mOwnExplosives = true;
    mOwnChests = true;
}

// A shooting gallery: a booth with a striped back wall and an awning, three shelves of big targets on boards - bullseyes,
// ducks, stars - standing loose at the front edge. A target holds its coins: hit, it breaks or tips over the back of its
// shelf and falls, and pays. The booth stands for good
void CastleArchitect::EmitGallery()
{
    float width = Math::Clamp((float)mWidth, 8.0f, 20.0f);
    const float back = 3.4f;
    const float height = 8.6f;
    const float shelfDepth = 0.7f;
    const float gap = 0.9f;
    const Vec3F plate(1.5f, 0.14f, 1.9f);
    const float pitch = 2.15f;
    int firstPiece = mOut->pieces.Count();

    int stripes = Math::Max(4, Math::RoundToInt(width/1.0f));
    float stripe = width/(float)stripes;
    for (int i = 0; i < stripes; i++)
    {
        int board = AddPiece(Kind::Wood, M::Boards, Vec3F(((float)i + 0.5f)*stripe, back + 0.15f, height*0.5f),
                             Vec3F(stripe - 0.02f, 0.3f, height), 0, 1.0f);
        CastlePieceDef& def = mOut->pieces[board];
        def.paint = i%2 == 0 ? kRed : kWhite;
        def.look = kPaintTile;
        def.fixed = true;
        def.decor = true;
    }

    for (int side = 0; side < 2; side++)
    {
        float x = side == 0 ? -0.2f : width + 0.2f;
        int postPiece = AddPiece(Kind::Wood, M::Timber, Vec3F(x, back - 3.4f, height*0.5f + 0.4f), Vec3F(0.35f, 0.35f, height + 0.8f), 1, 1.0f);
        mOut->pieces[postPiece].fixed = true;
        mOut->pieces[postPiece].decor = true;
        mOut->pieces[postPiece].paint = kWhite;
        mOut->pieces[postPiece].look = kPaintTile;
    }

    for (int i = 0; i < stripes; i++)
    {
        float x0 = (float)i*stripe;
        float x1 = x0 + stripe - 0.02f;
        Vector<Vec3F> corners = { Vec3F(x0, back - 3.8f, height + 0.5f), Vec3F(x1, back - 3.8f, height + 0.5f),
                                  Vec3F(x1, back + 0.3f, height + 1.4f), Vec3F(x0, back + 0.3f, height + 1.4f) };
        int awning = AddSlab(Kind::Wood, M::Boards, corners, 0.12f, 0, 1.0f);
        CastlePieceDef& def = mOut->pieces[awning];
        def.paint = i%2 == 0 ? kRed : kWhite;
        def.look = kPaintTile;
        def.fixed = true;
        def.decor = true;
    }

    int counter = AddPiece(Kind::Wood, M::Planks, Vec3F(width*0.5f, back - 4.0f, 0.5f), Vec3F(width, 0.7f, 1.0f), 1, 1.0f);
    mOut->pieces[counter].fixed = true;
    mOut->pieces[counter].decor = true;
    mOut->pieces[counter].paint = Color4(150, 92, 52, 255);

    // The shelves stand off the back wall: a target tipped back drops behind its shelf
    const float shelves[3] = { 1.2f, 3.75f, 6.3f };
    float shelfY = back - gap - shelfDepth*0.5f;
    int count = Math::Max(2, (int)((width - 0.6f)/pitch));
    float first = (width - pitch*(float)(count - 1))*0.5f;
    for (int s = 0; s < 3; s++)
    {
        float z = shelves[s];
        int shelf = AddPiece(Kind::Wood, M::Planks, Vec3F(width*0.5f, shelfY, z - 0.1f), Vec3F(width - 0.2f, shelfDepth, 0.2f), 1, 1.0f);
        mOut->pieces[shelf].fixed = true;
        mOut->pieces[shelf].decor = true;

        for (int i = 0; i < count; i++)
        {
            float x = first + (float)i*pitch;
            Vec3F foot(x, shelfY - shelfDepth*0.5f + plate.y*0.5f + 0.04f, z);
            int target = AddPiece(Kind::Wood, M::Boards, foot + Vec3F(0.0f, 0.0f, plate.z*0.5f + 0.01f), plate, 0, 0.6f);
            CastlePieceDef& def = mOut->pieces[target];
            def.look = kTargetTile;
            def.cell = Range(0, 19);
            def.paint = Color4(255, 255, 255, 255);
            def.mass = 0.4f;
            def.loot = mPlan.loot*(2 + s)/2;
            AddJoint(target, shelf, foot, 0.25f, JointKind::Tie);
        }
    }

    // The booth stands whatever hits it
    for (int i = firstPiece; i < mOut->pieces.Count(); i++)
    {
        if (mOut->pieces[i].decor)
            mOut->pieces[i].strength = 1000.0f;
    }

    mOwnExplosives = true;
    mOwnChests = true;
}

// Big skittles in a triangle at the end of a lane, a chest balanced on the head of every one: the head pin hit, the
// rest go down after it and drop their chests
void CastleArchitect::EmitBowling()
{
    int rows = Math::Clamp(mPlan.count > 0 ? mPlan.count : 4, 2, 5);
    float scale = Math::Clamp(mHeightScale, 0.8f, 1.5f);
    float spacing = 2.9f*scale;
    float width = spacing*(float)(rows - 1) + 4.0f;
    float cx = width*0.5f;
    float front = 1.6f;
    float depth = spacing*0.87f*(float)(rows - 1);

    // The lane runs up to the skittles from the battery's side, dark gutters along it
    float laneFront = front - 9.0f;
    float laneLength = depth + 2.5f - laneFront;
    int lane = AddPiece(Kind::Wood, M::Planks, Vec3F(cx, laneFront + laneLength*0.5f, 0.06f), Vec3F(width, laneLength, 0.12f), 1, 1.0f);
    mOut->pieces[lane].fixed = true;
    mOut->pieces[lane].decor = true;
    mOut->pieces[lane].paint = Color4(236, 196, 140, 255);
    mOut->pieces[lane].look = kPaintTile;
    for (int side = 0; side < 2; side++)
    {
        float x = side == 0 ? -0.35f : width + 0.35f;
        int gutter = AddPiece(Kind::Wood, M::Planks, Vec3F(x, laneFront + laneLength*0.5f, 0.05f), Vec3F(0.7f, laneLength, 0.1f), 1, 1.0f);
        mOut->pieces[gutter].fixed = true;
        mOut->pieces[gutter].decor = true;
        mOut->pieces[gutter].paint = Color4(70, 64, 72, 255);
        mOut->pieces[gutter].look = kPaintTile;
    }

    // A skittle's profile: radius and height of its rings from the foot up, a red band at the neck
    const float radii[] = { 0.5f, 0.78f, 0.62f, 0.36f, 0.36f, 0.5f, 0.3f };
    const float heights[] = { 0.0f, 1.0f, 1.9f, 2.7f, 3.0f, 3.55f, 4.0f };
    const int bands = 6;
    const Color4 white(255, 255, 255, 255);

    for (int row = 0; row < rows; row++)
    {
        for (int k = 0; k <= row; k++)
        {
            float x = cx + ((float)k - (float)row*0.5f)*spacing;
            float y = front + (float)row*spacing*0.87f;
            float z = 0.13f;

            int below = -1;
            for (int band = 0; band < bands; band++)
            {
                float z0 = heights[band]*scale, z1 = heights[band + 1]*scale;
                Vector<Vec3F> ring;
                AddRing(ring, 16, radii[band]*scale, 0.0f);
                AddRing(ring, 16, radii[band + 1]*scale, z1 - z0);
                int piece = AddPrism(Kind::Wood, M::Planks, Vec3F(x, y, z + z0), ring, 0, 1.0f);
                mOut->pieces[piece].paint = band == 3 ? kRed : white;
                mOut->pieces[piece].look = kPaintTile;
                mOut->pieces[piece].mass = 0.5f;
                if (below >= 0)
                    AddJoint(below, piece, Vec3F(x, y, z + z0), 3.0f);

                below = piece;
            }

            float headTop = z + heights[bands]*scale + 0.02f;
            int chest = AddLoot(Vec3F(x, y, headTop), mPlan.loot*(1 + row)/2 + 5, 0.75f);
            AddJoint(chest, below, Vec3F(x, y, headTop), 0.3f, JointKind::Tie);
        }
    }

    mOwnExplosives = true;
    mOwnChests = true;
}

// Dominoes winding across the view, a chest on every fourth and two on the last; a big starter faces the battery, the rest
// out of the reach of a shot's blow, so a shot knocks it back onto the line
void CastleArchitect::EmitTopple()
{
    static const Color4 colors[] = { Color4(232, 64, 52, 255), Color4(250, 196, 40, 255), Color4(60, 140, 230, 255),
                                     Color4(80, 190, 90, 255), Color4(245, 240, 228, 255) };
    int count = Math::Clamp(mPlan.count > 0 ? mPlan.count : 14, 6, 40);
    float scale = Math::Clamp(mHeightScale, 0.7f, 1.4f);
    float height = 2.6f*scale;
    float spacing = height*0.55f;
    const float starter = 1.7f;
    const int lead = 2;
    const int turn = 6;

    // Headings of the line: away from the battery, a turn to the right, then winding left and right across
    float start = Math::PI()*0.5f + std::atan2((float)(count - turn)*spacing*0.5f, 28.0f);
    auto heading = [&](int i)
    {
        if (i < lead)
            return start;
        if (i < lead + turn)
            return start*(1.0f - (float)(i - lead + 1)/(float)turn);

        return 0.4f*std::sin((float)(i - lead - turn)*Math::PI()*2.0f/12.0f);
    };

    Vec3F at(0.0f, 1.0f, 0.0f);
    for (int i = 0; i < count; i++)
    {
        bool first = i == 0;
        bool last = i == count - 1;
        float angle = heading(i);
        if (i == 1)
            at += Flat(angle, height*starter*0.55f + 0.3f*scale);
        else if (i > 1)
            at += Flat((angle + heading(i - 1))*0.5f, spacing*(last ? 1.15f : 1.0f));

        float size = first ? starter : (last ? 1.35f : 1.0f);
        float h = height*size;
        float w = (first || last ? 1.4f : 1.3f)*scale*size;
        float across = angle - Math::PI()*0.5f;

        int domino = AddPiece(Kind::Wood, M::Planks, at + Vec3F(0.0f, 0.0f, h*0.5f + 0.01f), Vec3F(w, 0.36f*scale*size, h), 0,
                              first ? 6.0f : 1.2f);
        CastlePieceDef& def = mOut->pieces[domino];
        def.rotation = TurnZ(across);
        def.paint = colors[i%5];
        def.look = kPaintTile;
        def.mass = first ? 2.0f : 0.8f;

        if (i%4 == 3 || last)
        {
            int coins = last ? mPlan.loot*2 : mPlan.loot;
            for (int k = 0; k < (last ? 2 : 1); k++)
            {
                Vec3F top = at + Flat(across, (last ? ((float)k - 0.5f)*0.9f : 0.0f)*scale) + Vec3F(0.0f, 0.0f, h + 0.02f);
                int chest = AddLoot(top, coins, 0.6f*scale);
                mOut->pieces[chest].rotation = TurnZ(across);
                AddJoint(chest, domino, top, 0.3f, JointKind::Tie);
            }
        }
    }

    mOwnExplosives = true;
    mOwnChests = true;
}
