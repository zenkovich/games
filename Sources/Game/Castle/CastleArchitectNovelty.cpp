#include "o2/stdafx.h"
#include "CastleArchitect.h"

#include "o2/Utils/Math/Math.h"

#include <cmath>

// The odd structures of the bonus levels: piles that stand by their balance alone, with their bombs inside. A bomb
// going off lights the fuses of the ones near it, so they go off one after another and the pile comes down in steps

namespace
{
    typedef CastlePieceDef::Kind Kind;
    typedef CastleJointDef::Kind JointKind;
    typedef CastlePieceDef::Shape Shape;
    namespace M = CastleMaterials;

    const int kCardTile = 27;

    Quat TurnZ(float angle)
    {
        return Quat::FromAxisAngle(Vec3F(0.0f, 0.0f, 1.0f), angle);
    }

    Quat TurnY(float angle)
    {
        return Quat::FromAxisAngle(Vec3F(0.0f, 1.0f, 0.0f), angle);
    }

    Vec3F Flat(float angle, float length)
    {
        return Vec3F(std::cos(angle)*length, std::sin(angle)*length, 0.0f);
    }

    // Which bomb the i-th of a plan is: 0 a barrel, 1 a powder crate, 2 dynamite
    int BombKind(const CastleArchitect::StagePlan& plan, int i)
    {
        return i < plan.barrels ? 0 : (i < plan.barrels + plan.crates ? 1 : 2);
    }
}

int CastleArchitect::AddDynamite(const Vec3F& base, float angle)
{
    int index = AddPiece(Kind::Explosive, M::Dynamite, base + Vec3F(0.0f, 0.0f, 0.41f), Vec3F(0.9f, 0.36f, 0.8f), 0, 1.0f);
    mOut->pieces[index].rotation = TurnZ(angle);
    return index;
}

int CastleArchitect::AddGasTank(const Vec3F& base, float radius, float height)
{
    const int sides = radius > 0.6f ? 14 : 10;
    Vector<Vec3F> points;
    for (int ring = 0; ring < 2; ring++)
    {
        for (int k = 0; k < sides; k++)
        {
            float angle = Math::PI()*2.0f*((float)k + 0.5f)/(float)sides;
            points.Add(Vec3F(std::cos(angle)*radius, std::sin(angle)*radius, ring == 0 ? 0.0f : height));
        }
    }

    return AddPrism(Kind::Explosive, M::Gas, base, points, 0, 1.0f);
}

// A tower of bars laid three to a layer, every layer across the one under it; a few bars are pulled out, the middle
// ones of some layers are bombs
void CastleArchitect::EmitJenga()
{
    const float bar = 1.5f;
    const float thick = 1.1f;
    const float gap = 0.04f;
    float length = bar*3.0f + gap*2.0f;
    int layers = Math::Max(7, Math::RoundToInt((float)Range(13, 16)*mHeightScale));
    float cx = length*0.5f;
    float cy = length*0.5f;

    int bombs = Math::Min(mPlan.barrels + mPlan.crates + mPlan.dynamite, layers - 4);
    Vector<int> bombLayers;
    for (int i = 0; i < bombs; i++)
        bombLayers.Add(2 + Math::RoundToInt(((float)i + 0.5f)/(float)Math::Max(bombs, 1)*(float)(layers - 5)));

    int pulled = -10;
    for (int layer = 0; layer < layers; layer++)
    {
        bool alongX = layer%2 == 0;
        float z = (float)layer*(thick + 0.006f) + 0.006f;
        int bomb = bombLayers.IndexOf(layer);

        int skip = -1;
        if (bomb < 0 && bombLayers.IndexOf(layer + 1) < 0 && layer >= 2 && layer < layers - 1 && layer - pulled > 2 && Chance(0.35f))
        {
            skip = Chance(0.4f) ? 1 : (Chance(0.5f) ? 0 : 2);
            pulled = layer;
        }

        for (int b = 0; b < 3; b++)
        {
            float across = ((float)b - 1.0f)*(bar + gap);
            Vec3F center = alongX ? Vec3F(cx, cy + across, z) : Vec3F(cx + across, cy, z);
            if (b == skip)
                continue;

            if (b == 1 && bomb >= 0)
            {
                if (BombKind(mPlan, bomb) == 2)
                    AddDynamite(center, alongX ? 0.0f : Math::PI()*0.5f);
                else
                    AddPiece(Kind::Explosive, M::Powder, center + Vec3F(0.0f, 0.0f, 0.53f), Vec3F(1.05f, 1.05f, 1.05f), 0, 1.0f);

                continue;
            }

            float slide = pulled == layer - 1 ? 0.0f : (Unit() - 0.5f)*0.3f;
            Vec3F size = alongX ? Vec3F(length, bar, thick) : Vec3F(bar, length, thick);
            Vec3F offset = alongX ? Vec3F(slide, 0.0f, thick*0.5f) : Vec3F(0.0f, slide, thick*0.5f);
            AddPiece(Kind::Wood, M::Planks, center + offset, size, Range(0, 2), 1.0f);
        }
    }

    float top = (float)layers*(thick + 0.006f) + 0.006f;
    mTops.Add(Vec3F(cx - 1.0f, cy, top));
    mTops.Add(Vec3F(cx + 1.0f, cy, top));
    mOwnExplosives = true;
}

// A house of playing cards: rows of leaning pairs with a card laid flat over every pair, a pair fewer on every next row;
// a pair stands with a foot on either of two flat cards of the row below. The faces are on the pairs, the backs on the
// flat ones, and the house is turned a third to the battery for the faces to show. The cards are held by weak nails at
// their edges; the bombs lie in the tents of the lowest rows, the chests of a bonus house in the tents from the top down
void CastleArchitect::EmitCards()
{
    const float card = 3.0f;
    const float thin = 0.12f;
    const float depth = 2.3f;
    const float lean = 0.34f;
    const float flat = 0.12f;
    const float nail = 0.35f;
    const float yaw = 0.6f;
    const Color4 white(255, 255, 255, 255);
    float spread = card*std::sin(lean);
    float rise = card*std::cos(lean) + thin*std::sin(lean);
    float pitch = spread*2.0f + 0.42f;
    int base = Math::Clamp(Math::RoundToInt((float)mWidth/pitch), 2, 7);
    int rows = Math::Clamp(Math::RoundToInt((float)base*mHeightScale), 1, base);
    float cy = depth*0.5f + 0.2f;
    int firstPiece = mOut->pieces.Count();
    int firstJoint = mOut->joints.Count();
    int firstTop = mTops.Count();

    auto dress = [&](int piece, int cell)
    {
        CastlePieceDef& def = mOut->pieces[piece];
        def.look = kCardTile;
        def.cell = cell;
        def.paint = white;
    };

    Vector<Vec3F> tents;
    Vector<int> tentRows;
    Vector<int> under;
    Vector<float> underX;
    float z = 0.0f;
    for (int row = 0; row < rows; row++)
    {
        int count = base - row;
        float x0 = (float)row*pitch*0.5f + pitch*0.5f;
        float top = z + rise + 0.02f;
        Vector<int> flats;
        Vector<float> flatsX;
        for (int i = 0; i < count; i++)
        {
            float x = x0 + (float)i*pitch;
            int pair[2];
            for (int side = 0; side < 2; side++)
            {
                float sign = side == 0 ? -1.0f : 1.0f;
                Vec3F center(x + sign*(spread + thin)*0.5f, cy, z + rise*0.5f + 0.01f);
                pair[side] = AddPiece(Kind::Wood, M::Boards, center, Vec3F(thin, depth, card), 0, 0.7f);
                mOut->pieces[pair[side]].rotation = TurnY(-sign*lean);
                dress(pair[side], Range(0, 15));

                float foot = x + sign*spread;
                int support = -1;
                for (int k = 0; k < under.Count(); k++)
                {
                    if (support < 0 || std::abs(underX[k] - foot) < std::abs(underX[support] - foot))
                        support = k;
                }

                AddJoint(pair[side], support >= 0 ? under[support] : -1, Vec3F(foot, cy, z + 0.02f), nail);
            }

            AddJoint(pair[0], pair[1], Vec3F(x, cy, z + rise), nail);
            tents.Add(Vec3F(x, cy, z + 0.01f));
            tentRows.Add(row);

            int laid = AddPiece(Kind::Wood, M::Boards, Vec3F(x, cy, top + flat*0.5f), Vec3F(pitch - 0.05f, depth, flat), 0, 0.8f);
            dress(laid, 16 + Range(0, 3));
            AddJoint(laid, pair[0], Vec3F(x, cy, top), nail);
            flats.Add(laid);
            flatsX.Add(x);
        }

        under = flats;
        underX = flatsX;
        z = top + flat + 0.01f;
        if (row == rows - 1)
        {
            mTops.Add(Vec3F(x0 - pitch*0.3f, cy, z - 0.01f));
            mTops.Add(Vec3F(x0 + pitch*0.3f, cy, z - 0.01f));
        }
    }

    // The lowest tents first: a crate fits under a pair only low down
    int bombs = mPlan.barrels + mPlan.crates + mPlan.dynamite;
    for (int i = 0; i < bombs && i < tents.Count(); i++)
    {
        if (BombKind(mPlan, i) == 2 || i >= base)
            AddDynamite(tents[i], Math::PI()*0.5f);
        else
            AddPiece(Kind::Explosive, M::Powder, tents[i] + Vec3F(0.0f, 0.0f, 0.53f), Vec3F(1.0f, 1.0f, 1.0f), 0, 1.0f);
    }

    // The chests from the top row down: high up they fall with the cards and burst
    Vector<int> order;
    for (int row = rows - 1; row >= 0; row--)
    {
        for (int i = bombs; i < tents.Count(); i++)
        {
            if (tentRows[i] == row)
                order.Add(i);
        }
    }

    for (int i = 0; i < mPlan.chests && i < order.Count(); i++)
    {
        int chest = AddLoot(tents[order[i]], mPlan.loot, 0.95f);
        mOut->pieces[chest].mass = 0.3f;
        mOwnChests = true;
    }

    // A third of a turn to the battery: the faces of the cards show
    float left = 1e9f, right = -1e9f;
    for (int i = firstPiece; i < mOut->pieces.Count(); i++)
    {
        left = Math::Min(left, mOut->pieces[i].position.x);
        right = Math::Max(right, mOut->pieces[i].position.x);
    }

    Vec3F pivot((left + right)*0.5f, cy, 0.0f);
    float cs = std::cos(yaw), sn = std::sin(yaw);
    auto turn = [&](const Vec3F& v) { return Vec3F(v.x*cs - v.y*sn, v.x*sn + v.y*cs, v.z); };
    Quat spin = TurnZ(yaw);
    for (int i = firstPiece; i < mOut->pieces.Count(); i++)
    {
        CastlePieceDef& piece = mOut->pieces[i];
        piece.position = pivot + turn(piece.position - pivot);
        if (piece.shape == Shape::Box)
            piece.rotation = spin*piece.rotation;
        else
        {
            for (auto& point : piece.points)
                point = turn(point);
        }
    }

    for (int i = firstJoint; i < mOut->joints.Count(); i++)
        mOut->joints[i].anchor = pivot + turn(mOut->joints[i].anchor - pivot);

    for (int i = firstTop; i < mTops.Count(); i++)
        mTops[i] = pivot + turn(mTops[i] - pivot);

    mOwnExplosives = true;
}

// Dominoes along a spiral running in to the middle, where the chests stand on a block: a bomb behind the first one
// starts them, more wait between them along the way
void CastleArchitect::EmitDominoes()
{
    const float thick = 0.42f;
    const float wide = 1.7f;
    const float step = 1.5f;
    float tall = Math::Max(2.4f, 3.4f*mHeightScale);
    float outer = Math::Clamp((float)mWidth*0.5f, 4.0f, 8.0f);
    float inner = 2.3f;
    float turns = Math::Clamp((outer - inner)/2.5f, 0.75f, 1.8f);
    float total = Math::PI()*2.0f*turns;
    float c = outer + 1.5f;
    Vec3F center(c, c, 0.0f);
    float start = -Math::PI()*0.5f;

    Vector<float> way;
    for (float t = 0.0f; t < total;)
    {
        way.Add(t);
        t += step/Math::Max(outer - (outer - inner)*t/total, 1.0f);
    }

    auto radius = [&](float t) { return outer - (outer - inner)*t/total; };

    for (float t : way)
    {
        float angle = start + t;
        int piece = AddPiece(Kind::Wood, M::Planks, center + Flat(angle, radius(t)) + Vec3F(0.0f, 0.0f, tall*0.5f + 0.01f),
                             Vec3F(thick, wide, tall), Range(0, 2), 1.0f);
        mOut->pieces[piece].rotation = TurnZ(angle + Math::PI()*0.5f);
    }

    // The first bomb just behind the first domino, the rest in the gaps further on
    int bombs = mPlan.barrels + mPlan.crates + mPlan.dynamite;
    for (int i = 0; i < bombs; i++)
    {
        float t;
        if (i == 0)
            t = -0.62f/outer;
        else
        {
            int after = Math::Clamp(Math::RoundToInt((float)i/(float)bombs*(float)way.Count()), 1, way.Count() - 2);
            t = (way[after] + way[after + 1])*0.5f;
        }

        AddDynamite(center + Flat(start + t, radius(Math::Max(t, 0.0f))), start + t);
    }

    AddPiece(Kind::Wood, M::Timber, center + Vec3F(0.0f, 0.0f, 0.61f), Vec3F(1.8f, 1.8f, 1.2f), 1, 1.5f);
    mTops.Add(center + Vec3F(-0.4f, 0.0f, 1.22f));
    mTops.Add(center + Vec3F(0.4f, 0.0f, 1.22f));
    mOwnExplosives = true;
}

// A ring of standing stones with lintels laid over them and three great trilithons inside round an altar with the
// chests; the bombs lie at the feet of the trilithons and in the gaps between the stones
void CastleArchitect::EmitHenge()
{
    int count = Math::Clamp(Math::RoundToInt((float)mWidth*0.75f), 7, 12);
    float radius = Math::Clamp((float)mWidth*0.5f, 4.2f, 7.5f);
    float tall = Math::Max(2.6f, 4.0f*mHeightScale);
    float c = radius + 1.5f;
    Vec3F center(c, c, 0.0f);
    float start = -Math::PI()*0.5f + Math::PI()/(float)count;
    float slice = Math::PI()*2.0f/(float)count;

    // The lintels are mortared to the stones, weakly
    const float mortar = 0.6f;
    Vector<int> stones;
    for (int k = 0; k < count; k++)
    {
        float angle = start + slice*(float)k;
        int stone = AddPiece(Kind::Brick, M::Granite, center + Flat(angle, radius) + Vec3F(0.0f, 0.0f, tall*0.5f + 0.01f),
                             Vec3F(1.15f, 0.85f, tall), Range(0, 2), 0.5f);
        mOut->pieces[stone].rotation = TurnZ(angle + Math::PI()*0.5f);
        mOut->pieces[stone].mass = 0.4f;
        stones.Add(stone);
    }

    float chord = 2.0f*radius*std::sin(slice*0.5f);
    for (int k = 0; k < count; k++)
    {
        if (Chance(0.2f))
            continue;

        float angle = start + slice*((float)k + 0.5f);
        int lintel = AddPiece(Kind::Brick, M::Granite, center + Flat(angle, radius*std::cos(slice*0.5f)) + Vec3F(0.0f, 0.0f, tall + 0.36f),
                              Vec3F(chord - 0.8f*std::tan(slice*0.5f) - 0.08f, 0.8f, 0.7f), Range(0, 2), 0.5f);
        mOut->pieces[lintel].rotation = TurnZ(angle + Math::PI()*0.5f);
        mOut->pieces[lintel].mass = 0.4f;
        for (int end = 0; end < 2; end++)
            AddJoint(lintel, stones[(k + end)%count], center + Flat(start + slice*(float)(k + end), radius) + Vec3F(0.0f, 0.0f, tall), mortar);
    }

    float great = tall*1.25f;
    float within = radius*0.5f;
    Vector<Vec3F> feet;
    Vector<float> feetAngles;
    for (float angle : { Math::PI()*0.5f, Math::PI()*0.5f - 1.2f, Math::PI()*0.5f + 1.2f })
    {
        Vec3F at = center + Flat(angle, within);
        Vec3F along = Flat(angle + Math::PI()*0.5f, 1.0f);
        int uprights[2];
        for (int side = 0; side < 2; side++)
        {
            Vec3F foot = at + along*(side == 0 ? -0.78f : 0.78f);
            uprights[side] = AddPiece(Kind::Brick, M::Sandstone, foot + Vec3F(0.0f, 0.0f, great*0.5f + 0.01f), Vec3F(1.0f, 0.9f, great),
                                      Range(0, 3), 1.0f);
            mOut->pieces[uprights[side]].rotation = TurnZ(angle + Math::PI()*0.5f);
            mOut->pieces[uprights[side]].mass = 0.5f;
        }

        int lintel = AddPiece(Kind::Brick, M::Sandstone, at + Vec3F(0.0f, 0.0f, great + 0.37f), Vec3F(2.7f, 0.9f, 0.72f), Range(0, 3), 1.0f);
        mOut->pieces[lintel].rotation = TurnZ(angle + Math::PI()*0.5f);
        mOut->pieces[lintel].mass = 0.5f;
        for (int side = 0; side < 2; side++)
            AddJoint(lintel, uprights[side], at + along*(side == 0 ? -0.78f : 0.78f) + Vec3F(0.0f, 0.0f, great), mortar);
        feet.Add(at - Flat(angle, 1.05f));
        feetAngles.Add(angle);
    }

    AddPiece(Kind::Brick, M::Granite, center + Vec3F(0.0f, -0.9f, 0.36f), Vec3F(2.4f, 1.3f, 0.7f), 0, 1.0f);
    mTops.Add(center + Vec3F(-0.6f, -0.9f, 0.72f));
    mTops.Add(center + Vec3F(0.6f, -0.9f, 0.72f));

    // A bomb at the foot of every trilithon (crates first, then dynamite), the rest of the dynamite in the gaps of the ring
    int bombs = mPlan.barrels + mPlan.crates + mPlan.dynamite;
    int crates = mPlan.barrels + mPlan.crates;
    int feetBombs = Math::Min(bombs, feet.Count());
    for (int f = 0; f < feetBombs; f++)
    {
        if (f < crates)
        {
            int crate = AddPiece(Kind::Explosive, M::Powder, feet[f] + Vec3F(0.0f, 0.0f, 0.53f), Vec3F(1.05f, 1.05f, 1.05f), 0, 1.0f);
            mOut->pieces[crate].rotation = TurnZ(feetAngles[f]);
        }
        else
            AddDynamite(feet[f], feetAngles[f] + Math::PI()*0.5f);
    }

    int ring = bombs - feetBombs;
    for (int i = 0; i < ring; i++)
    {
        int k = Math::RoundToInt((float)i*(float)count/(float)ring)%count;
        float angle = start + slice*((float)k + 0.5f);
        AddDynamite(center + Flat(angle, radius*std::cos(slice*0.5f)), angle + Math::PI()*0.5f);
    }

    mOwnExplosives = true;
}

// A rocket of gas tanks standing on its fins, a gantry of timber beside it with the chests and bombs on its
// platforms: a tank hit vents and drives the rocket off the pad
void CastleArchitect::EmitRocket()
{
    const float radius = 0.95f;
    const float tank = 2.3f;
    const float padTop = 0.0f;
    int tanks = Math::Clamp(Math::RoundToInt(3.0f*mHeightScale), 2, 4);
    float c = 3.0f;

    float z = padTop + 0.02f;
    Vector<int> body;
    for (int i = 0; i < tanks; i++)
    {
        int piece = AddGasTank(Vec3F(c, c, z), radius, tank);
        if (!body.IsEmpty())
            AddJoint(body.Last(), piece, Vec3F(c, c, z), 1.2f);

        body.Add(piece);
        z += tank + 0.02f;
    }

    const int sides = 14;
    Vector<Vec3F> points;
    for (int k = 0; k < sides; k++)
    {
        float angle = Math::PI()*2.0f*((float)k + 0.5f)/(float)sides;
        points.Add(Vec3F(std::cos(angle)*(radius + 0.04f), std::sin(angle)*(radius + 0.04f), 0.0f));
    }

    for (int k = 0; k < sides; k++)
        points.Add(Vec3F(0.0f, 0.0f, 2.3f));

    int nose = AddPrism(Kind::Metal, M::Sheet, Vec3F(c, c, z), points, 1, 1.0f);
    mOut->pieces[nose].style = 2;
    mOut->pieces[nose].mass = 0.4f;
    AddJoint(body.Last(), nose, Vec3F(c, c, z), 1.2f);

    for (int k = 0; k < 4; k++)
    {
        float angle = Math::PI()*0.25f + Math::PI()*0.5f*(float)k;
        Vec3F out = Flat(angle, 1.0f);
        Vec3F foot(c, c, padTop + 0.02f);
        float in = radius + 0.06f;
        Vector<Vec3F> corners = { foot + out*in, foot + out*(in + 1.3f), foot + out*(in + 0.5f) + Vec3F(0.0f, 0.0f, 2.0f),
                                  foot + out*in + Vec3F(0.0f, 0.0f, 2.8f) };
        int fin = AddSlab(Kind::Metal, M::Sheet, corners, 0.12f, 1, 1.0f);
        mOut->pieces[fin].mass = 0.5f;
        AddJoint(body[0], fin, foot + out*radius + Vec3F(0.0f, 0.0f, 1.2f), 1.2f);
    }

    // The gantry: four posts, a platform every storey nailed to them
    const float storey = 2.6f;
    const float half = 1.0f;
    float gx = c + 4.0f;
    float height = z + 1.0f;
    int floors = Math::Max(2, (int)(height/storey));
    Vector<int> posts;
    for (int k = 0; k < 4; k++)
    {
        Vec3F at(gx + (k%2 == 0 ? -1.0f : 1.0f)*(half + 0.25f), c + (k < 2 ? -1.0f : 1.0f)*(half + 0.25f), 0.0f);
        int post = AddPiece(Kind::Wood, M::Timber, at + Vec3F(0.0f, 0.0f, (float)floors*storey*0.5f + 0.01f),
                            Vec3F(0.4f, 0.4f, (float)floors*storey), 0, 1.0f);
        AddJoint(post, -1, at + Vec3F(0.0f, 0.0f, 0.05f), 1.0f);
        posts.Add(post);
    }

    Vector<Vec3F> decks;
    for (int f = 1; f <= floors; f++)
    {
        float top = (float)f*storey;
        int deck = AddPiece(Kind::Wood, M::Planks, Vec3F(gx, c, top - 0.12f), Vec3F(half*2.0f, half*2.0f, 0.24f), Range(0, 2), 1.0f);
        for (int k = 0; k < 4; k++)
        {
            Vec3F corner(gx + (k%2 == 0 ? -half : half), c + (k < 2 ? -half : half), top - 0.12f);
            AddJoint(deck, posts[k], corner, 0.8f);
        }

        decks.Add(Vec3F(gx, c, top));
    }

    mTops.Add(decks.Last() + Vec3F(-0.4f, 0.0f, 0.0f));
    mTops.Add(decks.Last() + Vec3F(0.4f, 0.0f, 0.0f));

    // One bomb on every lower platform, the rest at the foot of the rocket between its fins
    int bombs = mPlan.barrels + mPlan.crates + mPlan.dynamite;
    for (int i = 0; i < bombs; i++)
    {
        int kind = BombKind(mPlan, i);
        Vec3F base = i < decks.Count() - 1 ? decks[i] : Vec3F(c, c, padTop + 0.01f) + Flat(Math::PI()*0.5f*(float)(i - decks.Count() + 1), 1.75f);
        if (kind == 2)
            AddDynamite(base, 0.0f);
        else
            AddBarrel(base, kind == 1);
    }

    mOwnExplosives = true;
}

// A pile of wooden crates stepped back to its top, powder crates and barrels hidden among them
void CastleArchitect::EmitStack()
{
    const float crate = 1.3f;
    const float gap = 0.03f;
    const int rows = 2;
    int base = Math::Clamp((int)((float)mWidth/(crate + gap)), 3, 8);
    int levels = Math::Clamp(Math::RoundToInt((float)base*mHeightScale), 2, base);

    Vector<Vec3F> cells;
    Vector<int> inside;
    for (int l = 0; l < levels; l++)
    {
        int count = base - l;
        for (int i = 0; i < count; i++)
        {
            for (int j = 0; j < rows; j++)
            {
                cells.Add(Vec3F(((float)l*0.5f + (float)i)*(crate + gap) + crate*0.5f, (float)j*(crate + gap) + crate*0.5f,
                                (float)l*(crate + 0.006f) + 0.006f));
                if (l < levels - 1 && i > 0 && i < count - 1)
                    inside.Add(cells.Count() - 1);
            }
        }
    }

    int bombs = Math::Min(mPlan.barrels + mPlan.crates + mPlan.dynamite, inside.Count());
    Vector<int> bombCells;
    for (int i = 0; i < bombs; i++)
        bombCells.Add(inside[Math::Clamp((int)(((float)i + 0.5f)/(float)bombs*(float)inside.Count()), 0, inside.Count() - 1)]);

    for (int k = 0; k < cells.Count(); k++)
    {
        int bomb = bombCells.IndexOf(k);
        if (bomb >= 0 && BombKind(mPlan, bomb) == 0)
            AddBarrel(cells[k] + Vec3F(0.0f, 0.0f, 0.01f), false);
        else if (bomb >= 0)
            AddPiece(Kind::Explosive, M::Powder, cells[k] + Vec3F(0.0f, 0.0f, crate*0.48f), Vec3F(crate*0.96f, crate*0.96f, crate*0.96f), 0, 1.0f);
        else
            AddPiece(Kind::Wood, M::Planks, cells[k] + Vec3F(0.0f, 0.0f, crate*0.5f), Vec3F(crate, crate, crate), Range(0, 2), 1.0f);
    }

    float top = (float)levels*(crate + 0.006f) + 0.006f;
    float x = ((float)(levels - 1)*0.5f)*(crate + gap) + (float)(base - levels + 1)*(crate + gap)*0.5f;
    mTops.Add(Vec3F(x - 0.3f, crate*0.5f, top));
    mTops.Add(Vec3F(x + 0.3f, crate*1.5f + gap, top));
    mOwnExplosives = true;
}
