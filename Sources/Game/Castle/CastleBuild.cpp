#include "o2/stdafx.h"
#include "Castle.h"

#include "Castle/CastleDetail.h"
#include "Physics/PhysicsUtils.h"
#include "Render/SceneLighting.h"
#include "Render/Scenery.h"

#include <algorithm>
#include <cmath>

using namespace CastleDetail;

namespace
{
    const int kChunkVertices = 8000; // Vertices of the pieces drawn by one mesh, about
}

const CastleMaterialInfo& Castle::MaterialOf(int material) const
{
    return materials[Math::Clamp(material, 0, materials.Count() - 1)];
}

Color4 Castle::PieceColor(const CastlePieceDef& def) const
{
    CastleTheme theme;
    if (!themes.IsEmpty())
        theme = themes[mBlueprint.theme%themes.Count()];

    const CastleMaterialInfo& material = MaterialOf(def.material);
    Color4 light = material.light;
    Color4 dark = material.dark;

    if (def.paint.a > 0)
        return CastleGeometry::Shade(def.paint, 1.0f + shadeJitter*0.5f*RandomSigned());

    if (def.kind == Kind::Pole)
        return poleColor;

    // Paints of steel and sheets by the tint: girder red, slate, graphite, rust, white, yellow
    if (def.material == M::Steel || def.material == M::Sheet)
    {
        const Color4 steel[] = { Color4(232, 106, 66, 255), Color4(124, 146, 176, 255), Color4(104, 108, 120, 255),
                                 Color4(214, 150, 112, 255), Color4(232, 234, 238, 255), Color4(240, 190, 64, 255) };
        const Color4 sheet[] = { Color4(204, 214, 224, 255), Color4(212, 92, 76, 255), Color4(106, 164, 118, 255),
                                 Color4(214, 150, 112, 255), Color4(96, 140, 204, 255), Color4(238, 238, 232, 255) };
        Color4 color = def.material == M::Steel ? steel[def.tint%6] : sheet[def.tint%6];
        return CastleGeometry::Shade(color, 1.0f + shadeJitter*0.6f*RandomSigned());
    }

    if (def.material == M::Stone)
    {
        light = theme.stoneLight;
        dark = theme.stoneDark;
    }
    else if (def.material == M::Tiles)
    {
        light = theme.roof;
        dark = CastleGeometry::Shade(theme.roof, 0.86f);
    }

    switch (def.kind)
    {
        case Kind::Brick:
        {
            Color4 color = MixColors(light, dark, (float)Math::Min(def.tint, 3)/3.0f);
            if (def.tint == 4)
                color = CastleGeometry::Shade(light, 1.07f);
            else if (def.tint == 5)
                color = CastleGeometry::Shade(dark, 0.86f);

            return CastleGeometry::Shade(color, 1.0f + shadeJitter*RandomSigned());
        }
        case Kind::Door: return def.material == M::Planks ? CastleGeometry::Shade(dark, 0.8f) : light;
        default: return def.tint%2 == 1 ? dark : (def.tint == 2 ? CastleGeometry::Shade(dark, 0.9f) : light);
    }
}

float Castle::PieceWeight(const CastlePieceDef& def) const
{
    if (def.kind == Kind::Explosive || def.kind == Kind::Chest)
        return 0.0f;

    float cube = unit*unit*unit;
    switch (def.shape)
    {
        case Shape::Box: return def.size.x*def.size.y*def.size.z/cube*(def.kind == Kind::Glass ? 0.5f : 1.0f);
        case Shape::Slab: return def.size.x*def.size.y*def.size.z/cube*2.0f;
        default: break;
    }

    // A block of a polygonal wall weighs as much as it is: its outline from above times its height
    if (def.style == CastlePieceDef::blockStyle)
    {
        int count = def.points.Count()/2;
        float area = 0.0f;
        for (int i = 0; i < count; i++)
        {
            const Vec3F& a = def.points[i];
            const Vec3F& b = def.points[(i + 1)%count];
            area += a.x*b.y - a.y*b.x;
        }

        return Math::Abs(area)*0.5f*def.size.z/cube;
    }

    return def.size.x*def.size.y*def.size.z*0.4f/cube;
}

RectF Castle::TileRect(int tile) const
{
    RectF rect = CastleGeometry::TileRect(tile, kTileColumns, kTileRows, tileMargin);
    RectF part = SceneLighting::GetTextureRect(texture);

    RectF result;
    result.left = Math::Lerp(part.left, part.right, rect.left);
    result.right = Math::Lerp(part.left, part.right, rect.right);
    result.bottom = Math::Lerp(part.bottom, part.top, rect.bottom);
    result.top = Math::Lerp(part.bottom, part.top, rect.top);
    return result;
}

CastleGeometry::Look Castle::LookOfPiece(int material, int tile) const
{
    CastleGeometry::Look look;
    look.tile = mTiles[Math::Clamp(tile, 0, kTiles - 1)];

    bool masonry = material <= M::Granite || material == M::Brick || material == M::Concrete;
    look.rim = masonry ? brickRim : 3.0f;
    look.rimShade = masonry ? brickRimShade : 0.84f;
    look.rimLean = masonry ? brickRimLean : 0.25f;

    if (material == M::Glass || material == M::Powder || material == M::Chest || material == M::Dynamite)
    {
        look.rim = 2.0f;
        look.rimShade = 0.9f;
    }
    else if (material == M::Steel || material == M::Sheet)
    {
        look.rim = 2.0f;
        look.rimShade = 0.78f;
        look.rimLean = 0.5f;
    }
    else if (material == M::Concrete)
        look.rimShade = 0.86f;

    return look;
}

bool Castle::IsWood(int material) const
{
    return material == M::Timber || material == M::Planks || material == M::Boards;
}

b3BodyId Castle::MakeBody(const Vec3F& position, const Quat& rotation, bool fixed)
{
    b3BodyDef bodyDef = b3DefaultBodyDef();
    bodyDef.type = fixed ? b3_staticBody : b3_dynamicBody;
    bodyDef.position = PhysicsUtils::ToPhysics(position);
    bodyDef.rotation = ToPhysics(rotation);
    bodyDef.angularDamping = 0.05f;
    bodyDef.sleepThreshold = sleepSpeed;
    return b3CreateBody(o2Physics3D.GetWorldId(), &bodyDef);
}

void Castle::BuildPieces()
{
    int count = mBlueprint.pieces.Count();

    std::vector<UInt> indexes;
    std::vector<int> firstIndexes;
    indexes.reserve((size_t)count*kBoxTriangles*3);
    firstIndexes.reserve((size_t)count + 1);
    mVertices.reserve((size_t)count*kBoxVertices);
    mPieces.Reserve(count + maxFragments);

    mTiles.clear();
    for (int i = 0; i < kTiles; i++)
        mTiles.push_back(TileRect(i));

    for (int i = 0; i < count; i++)
    {
        firstIndexes.push_back((int)indexes.size());
        BuildPiece(i, mBlueprint.pieces[i], indexes);
    }

    firstIndexes.push_back((int)indexes.size());
    BuildChunks(firstIndexes, indexes);
    BuildPropMesh();

    // A prop whose place is taken by a wall or another prop moves a little aside, off the paths, or is left out
    const Vec2F nudges[] = { Vec2F(0.0f, 0.0f), Vec2F(40.0f, 0.0f), Vec2F(-40.0f, 0.0f), Vec2F(0.0f, 40.0f),
                             Vec2F(0.0f, -40.0f), Vec2F(70.0f, 45.0f), Vec2F(-70.0f, 45.0f), Vec2F(70.0f, -45.0f),
                             Vec2F(-70.0f, -45.0f) };
    for (auto& prop : mPendingProps)
    {
        float sink = prop.position.z - GetGroundHeight(prop.position.x, prop.position.y);
        for (auto& nudge : nudges)
        {
            Vec3F at(prop.position.x + nudge.x, prop.position.y + nudge.y, 0.0f);
            if (nudge.SqrLength() > 0.0f && IsOnGroundWay(Vec2F(at.x, at.y), 20.0f))
                continue;

            at.z = GetGroundHeight(at.x, at.y) + sink;
            if (IsPropSpotFree(prop.model, at, prop.yaw, prop.scale))
            {
                AddLooseProp(prop.model, at, prop.yaw, prop.scale);
                break;
            }
        }
    }

    mPendingProps.clear();

    // A retry of the level builds the castle anew: the props of the land the scenery gave stand where they stood
    for (auto& prop : mSceneryProps)
    {
        if (AddLooseProp(prop.model, prop.position, prop.yaw, prop.scale))
            mPieces.Last().scenery = true;
    }
}

void Castle::AddChest(std::vector<UInt>& indexes, const Vec3F& min, const Vec3F& max, const Color4& color,
                      const CastleGeometry::Look& look)
{
    bool alongX = max.x - min.x >= max.y - min.y;
    float height = max.z - min.z;
    float bodyTop = min.z + height*0.6f;
    CastleGeometry::AddBox(mVertices, indexes, min, Vec3F(max.x, max.y, bodyTop), color, look);

    // The lid: a half of a cylinder lying along the long side, its ends the rings of a prism
    auto lid = [&](float from, float to, float grow, const Color4& tone)
    {
        const int steps = 7;
        float across0 = alongX ? min.y : min.x;
        float across1 = alongX ? max.y : max.x;
        float middle = (across0 + across1)*0.5f;
        float radius = (across1 - across0)*0.5f*grow;
        float rise = (max.z - bodyTop)*grow;
        float base = bodyTop - (grow - 1.0f)*height*0.05f;
        Vector<Vec3F> points;
        for (int ring = 0; ring < 2; ring++)
        {
            float along = ring == 0 ? from : to;
            for (int k = 0; k <= steps; k++)
            {
                // Counter-clockwise seen from the far end: from one side over the top to the other
                float angle = Math::PI()*(float)k/(float)steps;
                float across = middle + std::cos(angle)*radius*(alongX ? 1.0f : -1.0f);
                float up = base + std::sin(angle)*rise;
                points.Add(alongX ? Vec3F(along, across, up) : Vec3F(across, along, up));
            }
        }

        CastleGeometry::AddPrism(mVertices, indexes, points, tone, look, unit);
    };

    float length0 = alongX ? min.x : min.y;
    float length1 = alongX ? max.x : max.y;
    float length = length1 - length0;
    lid(length0, length1, 1.0f, CastleGeometry::Shade(color, 1.05f));

    // The bands of iron round the body and over the lid
    Color4 iron(62, 58, 60, 255);
    float band = Math::Max(length*0.07f, 2.0f);
    float out = Math::Min(max.x - min.x, max.y - min.y)*0.03f;
    for (float at : { 0.22f, 0.78f })
    {
        float a = length0 + length*at - band*0.5f;
        float b = a + band;
        Vec3F bandMin = alongX ? Vec3F(a, min.y - out, min.z) : Vec3F(min.x - out, a, min.z);
        Vec3F bandMax = alongX ? Vec3F(b, max.y + out, bodyTop) : Vec3F(max.x + out, b, bodyTop);
        CastleGeometry::AddBox(mVertices, indexes, bandMin, bandMax, iron, look);
        lid(a, b, 1.06f, iron);
    }

    // The lock on the side that faces the battery, under the lid
    Color4 gold(236, 186, 64, 255);
    float lockHalf = Math::Min(length*0.08f, height*0.16f);
    float lockTop = bodyTop + lockHalf*0.4f;
    float middle = (length0 + length1)*0.5f;
    Vec3F lockMin = alongX ? Vec3F(middle - lockHalf, min.y - out*2.0f, lockTop - lockHalf*2.0f) :
        Vec3F(min.x - out*2.0f, middle - lockHalf, lockTop - lockHalf*2.0f);
    Vec3F lockMax = alongX ? Vec3F(middle + lockHalf, min.y, lockTop) : Vec3F(min.x, middle + lockHalf, lockTop);
    CastleGeometry::AddBox(mVertices, indexes, lockMin, lockMax, gold, look);
}

void Castle::BuildPiece(int index, const CastlePieceDef& def, std::vector<UInt>& indexes)
{
    const CastleMaterialInfo& material = MaterialOf(def.material);

    Piece piece;
    piece.material = def.material;
    piece.kind = def.kind;
    piece.stage = def.stage;
    piece.part = def.part;
    piece.decor = def.decor;
    piece.passing = def.passing;
    piece.color = PieceColor(def);
    piece.tile = material.tile + (material.tileVariants > 1 ? def.tint%material.tileVariants : 0);
    piece.loot = def.loot;

    // Glass of offices and factories, rusty steel and sheets
    if (def.kind == Kind::Glass && def.style == 1)
        piece.tile = 20;
    else if (def.material == M::Steel && def.tint%6 == 3)
        piece.tile = 17;

    if (def.look >= 0)
        piece.tile = def.look;

    piece.trigger = def.trigger;
    piece.thrust = def.thrust;
    piece.lift = def.lift;

    if (piece.loot > 0)
    {
        mLootLeft += piece.loot;
        mChestsLeft++;
        if (piece.stage >= 0)
        {
            while (mStageChests.Count() <= piece.stage)
            {
                mStageChests.Add(0);
                mStageChestsLeft.Add(0);
            }

            mStageChests[piece.stage]++;
            mStageChestsLeft[piece.stage]++;
        }
    }
    piece.home = mOrigin + def.position;
    piece.reach = Math::Max(def.size.x, Math::Max(def.size.y, def.size.z))*0.5f;
    piece.sourceVertex = (int)mVertices.size();
    piece.fixed = def.fixed;
    piece.weight = def.fixed ? 0.0f : PieceWeight(def);

    // A brick-sized piece takes the strength of its material; bigger ones a bit more
    float size = Math::Max(def.size.x, Math::Max(def.size.y, def.size.z))/(unit*2.0f);
    piece.strength = material.strength*def.strength*Math::Clamp(0.6f + 0.4f*size, 0.5f, 2.5f);

    CastleGeometry::Look look = LookOfPiece(def.material, piece.tile);
    piece.body = MakeBody(piece.home, def.rotation, def.fixed);
    b3Vec3 upLocal = b3InvRotateVector(b3Body_GetRotation(piece.body), b3Vec3{ 0.0f, 0.0f, 1.0f });
    piece.upLocal = Vec3F(upLocal.x, upLocal.y, upLocal.z);

    // A plaque shows one cell of its tile: a number of a dart board
    if (def.cell >= 0)
    {
        RectF tile = look.tile;
        int column = def.cell%5;
        int row = def.cell/5%4;
        look.tile.left = Math::Lerp(tile.left, tile.right, (float)column/5.0f);
        look.tile.right = Math::Lerp(tile.left, tile.right, (float)(column + 1)/5.0f);
        look.tile.top = Math::Lerp(tile.top, tile.bottom, (float)row/4.0f);
        look.tile.bottom = Math::Lerp(tile.top, tile.bottom, (float)(row + 1)/4.0f);
    }

    // Dynamite and gas share a tile: the sticks wrap its left half, the cylinder its right one
    if (def.material == M::Dynamite)
        look.tile = SubTile(look.tile, 0.0f, 0.5f);
    else if (def.material == M::Gas)
        look.tile = SubTile(look.tile, 0.5f, 1.0f);

    b3ShapeDef shapeDef = MakeShapeDef(material.density*def.mass, material.friction, material.restitution,
                                       PhysicsLayers::Piece, PhysicsLayers::All, true);
    float toPhysics = 1.0f/PhysicsUtils::Scale();
    piece.along = def.along;

    if (def.shape == Shape::Box)
    {
        Vec3F half = def.size*0.5f;
        Vec3F min = half*-1.0f;
        Vec3F max = half;

        // The face a brick shows outside stands out of the wall; its body stays on the grid
        Vec3F outward = def.outward;
        for (int axis = 0; axis < 3; axis++)
        {
            if (outward.Get(axis) > 0.5f)
                max.Get(axis) += def.relief;
            else if (outward.Get(axis) < -0.5f)
                min.Get(axis) -= def.relief;
        }

        if (def.kind == Kind::Metal && def.style == 1)
        {
            int longAxis = def.along >= 0 ? def.along
                                          : (half.x >= half.y && half.x >= half.z ? 0 : (half.y >= half.z ? 1 : 2));
            CastleGeometry::AddProfile(mVertices, indexes, min, max, longAxis == 2 ? 0 : 2, longAxis, piece.color,
                                       look);
        }
        else if (def.material == M::Dynamite)
        {
            // Three sticks in a band and a fuse out of the middle one
            float radius = Math::Min(half.x/3.0f, half.y);
            for (int i = 0; i < 3; i++)
            {
                Vec3F base(-half.x + radius*(1.0f + 2.0f*(float)i), (i == 1 ? 0.25f : -0.15f)*radius, -half.z);
                CastleGeometry::AddCylinder(mVertices, indexes, base, radius*0.98f, half.z*2.0f, 8, piece.color, look);
            }

            float fuse = radius*0.22f;
            CastleGeometry::AddBox(mVertices, indexes, Vec3F(-fuse, -fuse, half.z),
                                   Vec3F(fuse, fuse, half.z + radius*1.6f),
                                   Color4(70, 60, 52, 255), look);
        }
        else if (def.kind == Kind::Chest)
            AddChest(indexes, min, max, piece.color, look);
        else
            CastleGeometry::AddBox(mVertices, indexes, min, max, piece.color, look);

        if (def.tip > 0.0f)
            CastleGeometry::AddPointedTop(mVertices, indexes, min, max, def.tip, piece.color, look);

        b3BoxHull hull = b3MakeBoxHull(half.x*toPhysics, half.y*toPhysics, half.z*toPhysics);
        b3CreateHullShape(piece.body, &shapeDef, &hull.base);
        piece.half = half;
    }
    else if (def.shape == Shape::Ball)
    {
        float radius = def.size.x*0.5f;
        UInt seed = (UInt)(def.position.x*31.0f + def.position.y*17.0f + def.position.z*7.0f) + (UInt)index*977u;
        CastleGeometry::AddBall(mVertices, indexes, Vec3F(), radius, 20, 0.35f, seed, piece.color, look);

        b3Sphere sphere = { b3Vec3{ 0.0f, 0.0f, 0.0f }, radius*toPhysics };
        b3CreateSphereShape(piece.body, &shapeDef, &sphere);
        piece.half = Vec3F(radius, radius, radius)*0.7f;
    }
    else
    {
        std::vector<b3Vec3> points;
        Vector<Vec3F> hullPoints = def.points;

        if (def.shape == Shape::Slab)
        {
            CastleGeometry::AddSlab(mVertices, indexes, def.points, def.size.z, piece.color, look, roofTileSize);

            Vec3F normal = (def.points[1] - def.points[0]).Cross(def.points[2] - def.points[0]).Normalized();
            for (auto& point : def.points)
                hullPoints.Add(point - normal*def.size.z);
        }
        else if (def.style == CastlePieceDef::blockStyle)
            CastleGeometry::AddBlock(mVertices, indexes, def.points, def.outward, def.relief, piece.color, look);
        else
        {
            bool wrap = def.kind == Kind::Explosive || (def.kind == Kind::Metal && def.style == 2);
            CastleGeometry::AddPrism(mVertices, indexes, def.points, piece.color, look, roofTileSize, wrap);

            // A cylinder of gas wears a valve on its top
            if (def.material == M::Gas)
            {
                float top = -1e9f;
                for (auto& point : def.points)
                    top = Math::Max(top, point.z);

                float valve = def.size.x*0.14f;
                CastleGeometry::AddBox(mVertices, indexes, Vec3F(-valve, -valve, top),
                                       Vec3F(valve, valve, top + valve*2.2f),
                                       Color4(120, 124, 132, 255), look);
            }
        }

        for (auto& point : hullPoints)
        {
            points.push_back(b3Vec3{ point.x*toPhysics, point.y*toPhysics, point.z*toPhysics });
            piece.center += point*(1.0f/(float)hullPoints.Count());
        }

        b3HullData* hull = b3CreateHull(points.data(), (int)points.size(), (int)points.size());
        if (hull)
        {
            b3CreateHullShape(piece.body, &shapeDef, hull);
            b3DestroyHull(hull);
        }
    }

    piece.vertexCount = (int)mVertices.size() - piece.sourceVertex;
    piece.position = piece.home + piece.center;
    piece.alive = true;

    if (piece.body.index1 >= (int)mBodyToPiece.size())
        mBodyToPiece.resize((size_t)piece.body.index1 + 256, 0);

    mBodyToPiece[piece.body.index1] = index + 1;

    if (piece.stage >= 0 && piece.stage < mStages.Count())
        mStages[piece.stage].total += piece.weight;

    if (piece.part >= 0 && piece.part < mParts.Count())
        mParts[piece.part].total += piece.weight;

    mPieces.Add(piece);
}

void Castle::BuildChunks(const std::vector<int>& firstIndexes, const std::vector<UInt>& indexes)
{
    TextureRef textureRef;
    if (texture)
        textureRef = texture->GetTextureSource().texture;

    int first = 0;
    while (first < mPieces.Count())
    {
        int last = first;
        int vertices = 0;
        while (last < mPieces.Count() && (vertices == 0 || vertices + mPieces[last].vertexCount <= kChunkVertices))
        {
            vertices += mPieces[last].vertexCount;
            last++;
        }

        int firstVertex = mPieces[first].sourceVertex;
        int firstIndex = firstIndexes[first];
        int indexCount = firstIndexes[last] - firstIndex;

        Chunk chunk;
        chunk.firstVertex = firstVertex;
        for (int i = first; i < last && !chunk.glass; i++)
            chunk.glass = mPieces[i].material == M::Glass;

        mHasGlass = mHasGlass || chunk.glass;
        chunk.mesh = mmake<Mesh>(textureRef, (UInt)vertices, (UInt)(indexCount/3));
        chunk.mesh->vertexCount = (UInt)vertices;
        chunk.mesh->polyCount = (UInt)(indexCount/3);

        VertexIndex* meshIndexes = chunk.mesh->GetIndexes();
        for (int i = 0; i < indexCount; i++)
            meshIndexes[i] = indexes[(size_t)(firstIndex + i)] - (UInt)firstVertex;

        WriteLooks(chunk.mesh->GetVertices<Vertex>(), &mVertices[(size_t)firstVertex], vertices);

        int chunkIndex = mChunks.Count();
        mChunks.Add(chunk);

        EnsurePalette(mPieces.Count());
        Vertex* chunkVertices = chunk.mesh->GetVertices<Vertex>();
        for (int i = first; i < last; i++)
        {
            Piece& piece = mPieces[i];
            piece.chunk = chunkIndex;
            piece.meshOffset = piece.sourceVertex - firstVertex;
            piece.firstIndex = firstIndexes[i] - firstIndex;
            piece.indexCount = firstIndexes[i + 1] - firstIndexes[i];
            WriteLocal(chunkVertices + piece.meshOffset, piece, i);
            WritePiece(piece, b3Body_GetTransform(piece.body));
            WritePaletteLook(i);
        }

        chunk.mesh->SetPersistent(true);
        chunk.mesh->OnChanged();
        first = last;
    }
}

void Castle::BuildFragmentChunk()
{
    mFreeSlots.clear();
    mFragmentSlotsUsed = 0;
    if (maxFragments <= 0)
        return;

    TextureRef textureRef;
    if (texture)
        textureRef = texture->GetTextureSource().texture;

    Chunk chunk;
    chunk.firstVertex = 0;
    chunk.glass = mHasGlass;
    chunk.mesh = mmake<Mesh>(textureRef, (UInt)(maxFragments*kFragmentVertices),
                             (UInt)(maxFragments*kFragmentTriangles));
    chunk.mesh->vertexCount = 0;
    chunk.mesh->polyCount = 0;
    chunk.mesh->SetPersistent(true);

    VertexIndex* meshIndexes = chunk.mesh->GetIndexes();
    for (int slot = 0; slot < maxFragments; slot++)
    {
        for (int i = 0; i < kFragmentTriangles*3; i++)
            meshIndexes[(size_t)slot*kFragmentTriangles*3 + i] = (UInt)(slot*kFragmentVertices);
    }

    CollapseVertices(chunk.mesh->GetVertices<Vertex>(), maxFragments*kFragmentVertices);

    for (int slot = maxFragments - 1; slot >= 0; slot--)
        mFreeSlots.push_back(slot);

    mFragmentChunk = mChunks.Count();
    mChunks.Add(chunk);

    // The splinter cards of the fragments, slot for slot with them: their own texture, cut out by its alpha
    mSplinterMesh = nullptr;
    if (splinterTexture && splinterCards > 0)
    {
        mSplinterMesh = mmake<Mesh>(splinterTexture->GetTextureSource().texture, (UInt)(maxFragments*kCardVertices),
                                    (UInt)(maxFragments*kCardTriangles));
        mSplinterMesh->vertexCount = 0;
        mSplinterMesh->polyCount = 0;
        mSplinterMesh->SetPersistent(true);
        VertexIndex* cardIndexes = mSplinterMesh->GetIndexes();
        for (int slot = 0; slot < maxFragments; slot++)
        {
            for (int i = 0; i < kCardTriangles*3; i++)
                cardIndexes[(size_t)slot*kCardTriangles*3 + i] = (UInt)(slot*kCardVertices);
        }

        CollapseVertices(mSplinterMesh->GetVertices<Vertex>(), maxFragments*kCardVertices);
    }
}

void Castle::BuildJoints()
{
    b3WorldId world = o2Physics3D.GetWorldId();

    if (!mHasAnchor)
    {
        b3BodyDef anchorDef = b3DefaultBodyDef();
        mAnchor = b3CreateBody(world, &anchorDef);
        mHasAnchor = true;
    }

    mJoints.Reserve(mBlueprint.joints.Count());

    for (auto& def : mBlueprint.joints)
    {
        Joint joint;
        joint.kind = def.kind;

        bool valid = def.pieceA >= 0 && def.pieceA < mPieces.Count() && def.pieceB < mPieces.Count();
        if (valid && mPieces[def.pieceA].fixed && (def.pieceB < 0 || mPieces[def.pieceB].fixed))
            valid = false;

        if (valid)
        {
            b3BodyId bodyA = mPieces[def.pieceA].body;
            b3BodyId bodyB = def.pieceB >= 0 ? mPieces[def.pieceB].body : mAnchor;
            b3Pos anchor = PhysicsUtils::ToPhysics(mOrigin + def.anchor);

            // Frames of the world's axes: the weld keeps the turn the bodies stand at
            b3WeldJointDef weld = b3DefaultWeldJointDef();
            weld.base.bodyIdA = bodyA;
            weld.base.bodyIdB = bodyB;
            weld.base.localFrameA.p = b3Body_GetLocalPoint(bodyA, anchor);
            weld.base.localFrameA.q = b3Conjugate(b3Body_GetRotation(bodyA));
            weld.base.localFrameB.p = b3Body_GetLocalPoint(bodyB, anchor);
            weld.base.localFrameB.q = b3Conjugate(b3Body_GetRotation(bodyB));
            weld.base.collideConnected = def.kind == JointKind::Tie;
            weld.base.userData = (void*)(size_t)(mJoints.Count() + 1);

            if (def.kind == JointKind::Tie)
            {
                joint.force = tieBreakForce*def.strength;
                joint.torque = tieBreakTorque*def.strength;
                weld.linearHertz = tieHertz;
                weld.angularHertz = tieHertz;
                weld.linearDampingRatio = tieDamping;
                weld.angularDampingRatio = tieDamping;
            }
            else if (def.kind == JointKind::Plastic)
            {
                // The metal of the two decides: concrete on steel bends with the steel
                const CastleMaterialInfo* material = &MaterialOf(mPieces[def.pieceA].material);
                if (def.pieceB >= 0 && MaterialOf(mPieces[def.pieceB].material).plastic > material->plastic)
                    material = &MaterialOf(mPieces[def.pieceB].material);

                float plastic = Math::Max(material->plastic, 0.05f);
                joint.force = plasticTearForce*def.strength*plastic;
                joint.torque = plasticYieldTorque*def.strength*plastic;
                joint.maxBend = material->maxBend*Math::PI()/180.0f;
            }
            else if (def.kind == JointKind::Bend)
            {
                // A beam starts to bend under its yield torque, the joint gets soft and snaps later
                float bend = Math::Max(MaterialOf(mPieces[def.pieceA].material).bend, 0.2f);
                joint.force = bendBreakForce*def.strength*bend;
                joint.torque = bendYieldTorque*def.strength*bend;
                mPieces[def.pieceA].bendJoint = mJoints.Count();
                if (def.pieceB >= 0)
                    mPieces[def.pieceB].bendJoint = mJoints.Count();
            }
            else
            {
                joint.force = jointBreakForce*def.strength;
                joint.torque = jointBreakTorque*def.strength;

                // Wood nailed to wood gives a little and springs back: the frames sway before they break
                if (IsWood(mPieces[def.pieceA].material) && (def.pieceB < 0 || IsWood(mPieces[def.pieceB].material)))
                {
                    weld.linearHertz = woodHertz;
                    weld.angularHertz = woodHertz;
                    weld.linearDampingRatio = woodDamping;
                    weld.angularDampingRatio = woodDamping;
                }
            }

            weld.base.forceThreshold = joint.force;
            weld.base.torqueThreshold = joint.torque;

            PhysicsUtils::OrderWeldBodies(weld);
            joint.id = b3CreateWeldJoint(world, &weld);
            joint.alive = true;

            if (def.kind == JointKind::Plastic)
            {
                joint.rest = b3Joint_GetLocalFrameB(joint.id).q;
                int index = mJoints.Count();
                for (int piece : { def.pieceA, def.pieceB })
                {
                    if (piece < 0)
                        continue;

                    int* slots = mPieces[piece].plastic;
                    if (slots[0] < 0)
                        slots[0] = index;
                    else if (slots[1] < 0)
                        slots[1] = index;
                }

                if (def.pieceB >= 0)
                {
                    BuildSkin(def.pieceA, def.pieceB, index, mOrigin + def.anchor);
                    BuildSkin(def.pieceB, def.pieceA, index, mOrigin + def.anchor);
                }
            }
        }

        mJoints.Add(joint);
    }

    // The skin of a piece is one run of it
    std::stable_sort(mSkin.begin(), mSkin.end(),
                     [](const SkinVertex& a, const SkinVertex& b) { return a.owner < b.owner; });
    for (size_t i = 0; i < mSkin.size(); i++)
    {
        Piece& piece = mPieces[mSkin[i].owner];
        if (piece.skinCount == 0)
            piece.skinFirst = (int)i;

        piece.skinCount++;
    }
}

void Castle::BuildFlags()
{
    Vec3F along = windDirection.Normalized();
    if (along.SqrLength() < 0.5f)
        along = Vec3F(1.0f, 0.0f, 0.0f);

    CastleTheme theme;
    if (!themes.IsEmpty())
        theme = themes[mBlueprint.theme%themes.Count()];

    for (auto& def : mBlueprint.flags)
    {
        if (def.pole < 0 || def.pole >= mPieces.Count())
            continue;

        mFlags.Add(Flag());
        Flag& flag = mFlags.Last();
        flag.pole = def.pole;
        flag.top = def.top - mBlueprint.pieces[def.pole].position;
        flag.cloth.Create(mOrigin + def.top, along, def.width, def.height, def.style, theme.flag,
                          MixColors(theme.flag, Color4(255, 255, 255, 255), 0.72f));
    }

    if (mFlags.IsEmpty())
        return;

    UInt vertices = (UInt)(mFlags.Count()*FlagCloth::GetVertexCount());
    UInt triangles = (UInt)(mFlags.Count()*FlagCloth::GetTrianglesCount());

    TextureRef textureRef;
    if (texture)
        textureRef = texture->GetTextureSource().texture;

    mClothMesh = mmake<Mesh>(textureRef, vertices, triangles);
    FillCloth();
}

void Castle::FillCloth()
{
    if (!mClothMesh || mFlags.IsEmpty())
        return;

    Vertex* vertices = mClothMesh->GetVertices<Vertex>();
    VertexIndex* indexes = mClothMesh->GetIndexes();
    int perFlag = FlagCloth::GetVertexCount();
    int trianglesPerFlag = FlagCloth::GetTrianglesCount();

    for (int i = 0; i < mFlags.Count(); i++)
        mFlags[i].cloth.Fill(vertices + i*perFlag, indexes + i*trianglesPerFlag*3, (UInt)(i*perFlag), mTiles[3]);

    mClothMesh->vertexCount = (UInt)(mFlags.Count()*perFlag);
    mClothMesh->polyCount = (UInt)(mFlags.Count()*trianglesPerFlag);
}

void Castle::RetilePiece(Piece& piece, int tile)
{
    tile = Math::Clamp(tile, 0, kTiles - 1);
    piece.charred = true;
    if (piece.tile == tile || mTiles.empty())
        return;

    float shiftU = mTiles[(size_t)tile].left - mTiles[(size_t)piece.tile].left;
    float shiftV = mTiles[(size_t)tile].bottom - mTiles[(size_t)piece.tile].bottom;
    piece.tile = tile;

    Mesh* mesh = mChunks[piece.chunk].mesh.Get();
    Vertex* vertices = mesh->GetVertices<Vertex>() + piece.meshOffset;
    Vertex* skin = piece.skinMeshOffset >= 0 && mSkinMesh ? mSkinMesh->GetVertices<Vertex>() + piece.skinMeshOffset
                                                          : nullptr;
    for (int i = 0; i < piece.vertexCount; i++)
    {
        PieceVertex& source = mVertices[(size_t)(piece.sourceVertex + i)];
        source.uv.x += shiftU;
        source.uv.y += shiftV;
        vertices[i].tu = source.uv.x;
        vertices[i].tv = source.uv.y;
        if (skin)
        {
            skin[i].tu = source.uv.x;
            skin[i].tv = source.uv.y;
        }
    }

    mesh->OnChanged();
}
