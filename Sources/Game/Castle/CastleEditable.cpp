#include "o2/stdafx.h"
#include "CastleEditable.h"

#if IS_EDITOR

#include "Castle/Castle.h"
#include "Castle/CastleDetail.h"
#include "o2/Render/Gizmos.h"
#include "o2/Scene/Scene.h"
#include "o2/Utils/Reflection/Reflection.h"

using namespace CastleDetail;

namespace
{
    const Color4 kStageColor(255, 210, 60, 255);
    const Color4 kStructureColor(80, 200, 255, 255);
    const Color4 kPieceColor(90, 255, 120, 255);
    const Color4 kDeadColor(255, 90, 80, 255);
    const Color4 kJointColor(255, 120, 255, 255);

    void DrawBounds(const Vec3F& low, const Vec3F& high)
    {
        Vec3F half = (high - low)*0.5f;
        o2Gizmos.DrawBox(low + half, Vec3F(half.x, 0, 0), Vec3F(0, half.y, 0), Vec3F(0, 0, half.z));
    }

    template<typename _type>
    bool Assign(_type& field, const _type& value)
    {
        if (field == value)
            return false;

        field = value;
        return true;
    }
}

CastleEditable::CastleEditable(RefCounter* refCounter):
    SceneEditableObject(refCounter)
{
    // The objects of a castle are made anew with every level: their ids only need to differ from the actors'
    static SceneUID nextId = 0xCA57E00000000000ull;
    mId = ++nextId;
}

SceneUID CastleEditable::GetID() const
{
    return mId;
}

const String& CastleEditable::GetName() const
{
    return mName;
}

bool CastleEditable::IsSupportsLinking() const
{
    return false;
}

Vector<Ref<SceneEditableObject>> CastleEditable::GetEditableChildren() const
{
    if (!mChildrenMade)
    {
        if (auto castle = mCastle.Lock())
        {
            mChildrenMade = true;
            MakeChildren(*castle);
        }
    }

    return mChildren.Convert<Ref<SceneEditableObject>>([](auto& x) { return Ref<SceneEditableObject>(x); });
}

Ref<SceneEditableObject> CastleEditable::GetEditableParent() const
{
    return mParent.Lock();
}

bool CastleEditable::CanBeParentedTo(const Type& parentType)
{
    return false;
}

bool CastleEditable::IsSupportsDeleting() const
{
    return false;
}

bool CastleEditable::IsEnabled() const
{
    return mActive;
}

void CastleEditable::DrawSelectedGizmos()
{
    if (auto castle = mCastle.Lock())
        DrawGizmos(*castle);
}

Ref<Castle> CastleEditable::GetCastle() const
{
    return mCastle.Lock();
}

bool CastleEditable::Sync(Castle& castle)
{
    bool wasActive = mActive;
    bool changed = SyncSelf(castle);
    changed = changed || wasActive != mActive;

    for (auto& child : mChildren)
        changed = child->Sync(castle) || changed;

    return changed;
}

bool CastleEditable::JointHolds(const Castle& castle, int index)
{
    if (index < 0 || index >= castle.mJoints.Count() || !castle.mJoints[index].alive)
        return false;

    if (index < castle.mBlueprint.joints.Count())
    {
        auto& def = castle.mBlueprint.joints[index];
        for (int piece : { def.pieceA, def.pieceB })
        {
            if (piece >= 0 && piece < castle.mPieces.Count() && !castle.mPieces[piece].alive)
                return false;
        }
    }

    auto& id = castle.mJoints[index].id;
    return B3_IS_NULL(id) || b3Joint_IsValid(id);
}

void CastleEditable::Detach()
{
    mCastle = WeakRef<Castle>();

    for (auto& child : mChildren)
        child->Detach();
}

void CastleEditable::AddChild(const Ref<CastleEditable>& child, const Ref<Castle>& castle) const
{
    child->mCastle = castle;
    child->mParent = WeakRef<SceneEditableObject>(Ref<SceneEditableObject>(const_cast<CastleEditable*>(this)));
    child->SyncSelf(*castle);
    mChildren.Add(child);
}

void CastleEditable::Attach(const Ref<Castle>& castle, const Ref<SceneEditableObject>& parent, const String& name)
{
    mCastle = castle;
    mParent = parent;
    mName = name;
    SyncSelf(*castle);
}

CastleStageEditable::CastleStageEditable(RefCounter* refCounter):
    CastleEditable(refCounter)
{}

void CastleStageEditable::MakeChildren(Castle& castle) const
{
    Ref<Castle> castleRef(&castle);
    for (int i = 0; i < castle.mParts.Count(); i++)
    {
        auto& part = castle.mParts[i];
        if (part.stage != index)
            continue;

        auto child = mmake<CastleStructureEditable>();
        child->index = i;
        child->mName = part.name.IsEmpty() ? String::Format("Structure %i", i + 1) : part.name;
        AddChild(child, castleRef);
    }
}

bool CastleStageEditable::SyncSelf(Castle& castle)
{
    if (index < 0 || index >= castle.mStages.Count())
        return Assign(mActive, false);

    auto& stage = castle.mStages[index];
    layouts = stage.name;
    weight = stage.total;
    destroyed = stage.destroyed;
    destruction = castle.GetStageDestruction(index);
    taken = stage.taken;
    across = stage.across;
    base = stage.base;
    boundsMin = stage.min;
    boundsMax = stage.max;
    chests = castle.GetStageChests(index);
    chestsLeft = castle.GetStageChestsLeft(index);
    structures = 0;
    for (auto& part : castle.mParts)
        structures += part.stage == index ? 1 : 0;

    pieces = index < castle.mEditableStagePieces.Count() ? castle.mEditableStagePieces[index] : 0;
    piecesAlive = index < castle.mEditableStageAlive.Count() ? castle.mEditableStageAlive[index] : 0;
    mActive = !taken;
    return false;
}

void CastleStageEditable::DrawGizmos(Castle& castle)
{
    o2Gizmos.SetColor(kStageColor);
    DrawBounds(boundsMin, boundsMax);
}

CastleStructureEditable::CastleStructureEditable(RefCounter* refCounter):
    CastleEditable(refCounter)
{}

void CastleStructureEditable::MakeChildren(Castle& castle) const
{
    Ref<Castle> castleRef(&castle);
    int count = Math::Min(castle.mBlueprint.pieces.Count(), castle.mPieces.Count());

    // Every piece learns its joints in one pass over them, not one pass a piece
    Vector<Ref<CastlePieceEditable>> made;
    std::vector<int> nodes((size_t)count, -1);
    for (int i = 0; i < count; i++)
    {
        if (castle.mBlueprint.pieces[i].part != index)
            continue;

        nodes[(size_t)i] = made.Count();
        auto child = mmake<CastlePieceEditable>();
        child->index = i;
        made.Add(child);
    }

    auto& joints = castle.mBlueprint.joints;
    for (int j = 0; j < joints.Count() && j < castle.mJoints.Count(); j++)
    {
        for (int piece : { joints[j].pieceA, joints[j].pieceB })
        {
            if (piece >= 0 && piece < count && nodes[(size_t)piece] >= 0)
                made[nodes[(size_t)piece]]->mJoints.Add(j);
        }
    }

    for (auto& child : made)
        AddChild(child, castleRef);
}

bool CastleStructureEditable::SyncSelf(Castle& castle)
{
    if (index < 0 || index >= castle.mParts.Count())
        return Assign(mActive, false);

    auto& part = castle.mParts[index];
    layout = part.name;
    if (index < castle.mBlueprint.parts.Count())
        role = (CastleArchitect::Role)castle.mBlueprint.parts[index].role;

    stage = part.stage;
    weight = part.total;
    destroyed = part.destroyed;
    standing = part.standing;
    top = part.top;
    goalScale = part.goalScale;
    topples = part.topples;
    taken = part.taken;
    across = part.across;
    base = part.base;
    boundsMin = part.min;
    boundsMax = part.max;
    pieces = index < castle.mEditablePartPieces.Count() ? castle.mEditablePartPieces[index] : 0;
    piecesAlive = index < castle.mEditablePartAlive.Count() ? castle.mEditablePartAlive[index] : 0;
    mActive = !taken;
    return false;
}

void CastleStructureEditable::DrawGizmos(Castle& castle)
{
    o2Gizmos.SetColor(kStructureColor);
    DrawBounds(boundsMin, boundsMax);
}

CastlePieceEditable::CastlePieceEditable(RefCounter* refCounter):
    CastleEditable(refCounter)
{}

void CastlePieceEditable::MakeChildren(Castle& castle) const
{
    Ref<Castle> castleRef(&castle);
    for (int j : mJoints)
    {
        auto& def = castle.mBlueprint.joints[j];
        auto child = mmake<CastleJointEditable>();
        child->index = j;
        child->piece = def.pieceA == index ? def.pieceA : def.pieceB;
        child->otherPiece = def.pieceA == index ? def.pieceB : def.pieceA;

        String other = child->otherPiece >= 0 ? String::Format(" to #%i", child->otherPiece) : String(" to ground");
        child->mName = Reflection::GetEnumName(def.kind) + other;
        AddChild(child, castleRef);
    }
}

bool CastlePieceEditable::SyncSelf(Castle& castle)
{
    if (index < 0 || index >= castle.mPieces.Count())
        return Assign(mActive, false);

    auto& piece = castle.mPieces[index];
    bool inBlueprint = index < castle.mBlueprint.pieces.Count();

    kind = piece.kind;
    shape = inBlueprint ? castle.mBlueprint.pieces[index].shape : CastlePieceDef::Shape::Box;
    material = castle.MaterialOf(piece.material).name;
    stage = piece.stage;
    structure = piece.part >= 0 && piece.part < castle.mParts.Count() ? piece.part : -1;
    position = piece.position;
    home = piece.home;
    size = piece.half.SqrLength() > 0.0f ? piece.half*2.0f : Vec3F(piece.reach, piece.reach, piece.reach)*2.0f;
    strength = piece.strength;
    damage = piece.damage;
    weight = piece.weight;
    alive = piece.alive;
    awake = piece.awake;
    fixed = piece.fixed;
    decor = piece.decor;
    passing = piece.passing;
    loose = piece.loose;
    cracked = piece.cracked;
    burning = piece.burning;
    charred = piece.charred;
    rubble = piece.rubble;
    destroyed = inBlueprint && piece.counted;
    loot = piece.loot;
    trigger = piece.trigger;

    joints = mJoints.Count();
    jointsAlive = 0;
    for (int j : mJoints)
        jointsAlive += JointHolds(castle, j) ? 1 : 0;

    if (mName.IsEmpty())
        mName = Reflection::GetEnumName(kind) + String::Format(" #%i (", index) + material + ")";

    mActive = alive && !destroyed;
    return false;
}

void CastlePieceEditable::DrawGizmos(Castle& castle)
{
    if (index < 0 || index >= castle.mPieces.Count())
        return;

    auto& piece = castle.mPieces[index];
    o2Gizmos.SetColor(mActive ? kPieceColor : kDeadColor);

    if (piece.alive && piece.half.SqrLength() > 0.0f && !B3_IS_NULL(piece.body) && b3Body_IsValid(piece.body))
    {
        Rotation turn(b3Body_GetTransform(piece.body).q);
        o2Gizmos.DrawBox(piece.position, turn*Vec3F(piece.half.x, 0, 0), turn*Vec3F(0, piece.half.y, 0),
                         turn*Vec3F(0, 0, piece.half.z));
    }
    else
    {
        Vec3F low, high;
        castle.PieceBounds(piece, low, high);
        DrawBounds(low, high);
    }

    o2Gizmos.SetColor(kJointColor);
    for (auto& child : mChildren)
        child->DrawGizmos(castle);
}

CastleJointEditable::CastleJointEditable(RefCounter* refCounter):
    CastleEditable(refCounter)
{}

bool CastleJointEditable::SyncSelf(Castle& castle)
{
    if (index < 0 || index >= castle.mJoints.Count() || index >= castle.mBlueprint.joints.Count())
        return Assign(mActive, false);

    auto& joint = castle.mJoints[index];
    auto& def = castle.mBlueprint.joints[index];
    kind = joint.kind;
    anchor = castle.mOrigin + def.anchor;
    strength = def.strength;
    breakForce = joint.force;
    breakTorque = joint.torque;
    bent = Math::Rad2deg(joint.bent);
    maxBend = Math::Rad2deg(joint.maxBend);
    alive = JointHolds(castle, index);
    yielded = joint.yielded;
    flowing = joint.flowing;
    mActive = alive;
    return false;
}

void CastleJointEditable::DrawGizmos(Castle& castle)
{
    o2Gizmos.SetColor(mActive ? kJointColor : kDeadColor);
    o2Gizmos.DrawPoint(anchor, 8.0f);

    if (piece >= 0 && piece < castle.mPieces.Count())
    {
        Vec3F other = otherPiece >= 0 && otherPiece < castle.mPieces.Count() ? castle.mPieces[otherPiece].position
                                                                            : anchor;
        o2Gizmos.DrawLine(castle.mPieces[piece].position, other);
    }
}

CastleGroupEditable::CastleGroupEditable(RefCounter* refCounter):
    CastleEditable(refCounter)
{}

bool CastleGroupEditable::Holds(const Castle& castle, int piece) const
{
    int built = castle.mBlueprint.pieces.Count();
    if (mKind == unassigned)
    {
        if (piece >= built)
            return false;

        int part = castle.mBlueprint.pieces[piece].part;
        return part < 0 || part >= castle.mParts.Count();
    }

    return piece >= built && castle.mPieces[piece].loose == (mKind == props);
}

void CastleGroupEditable::MakeChildren(Castle& castle) const
{
    Ref<Castle> castleRef(&castle);
    for (int index : mPieces)
    {
        auto child = mmake<CastlePieceEditable>();
        child->index = index;
        AddChild(child, castleRef);
    }
}

bool CastleGroupEditable::SyncSelf(Castle& castle)
{
    int count = mKind == unassigned ? Math::Min(castle.mBlueprint.pieces.Count(), castle.mPieces.Count())
                                    : castle.mPieces.Count();

    bool changed = false;
    Ref<Castle> castleRef(&castle);
    for (; mScanned < count; mScanned++)
    {
        if (!Holds(castle, mScanned))
            continue;

        mPieces.Add(mScanned);
        if (mChildrenMade)
        {
            auto child = mmake<CastlePieceEditable>();
            child->index = mScanned;
            AddChild(child, castleRef);
            changed = true;
        }
    }

    pieces = mPieces.Count();
    piecesAlive = 0;
    for (int index : mPieces)
        piecesAlive += castle.mPieces[index].alive ? 1 : 0;

    return changed;
}

Vector<Ref<SceneEditableObject>> Castle::GetEditableChildren() const
{
    mEditablesAsked = true;
    if (!CanShowEditables())
        return {};

    if (mEditables.IsEmpty())
        MakeEditables();

    auto res = mEditables.Convert<Ref<SceneEditableObject>>([](auto& x) { return Ref<SceneEditableObject>(x); });
    for (auto& group : mEditableGroups)
    {
        if (!group->mPieces.IsEmpty())
            res.Add(group);
    }

    return res;
}

bool Castle::CanShowEditables() const
{
    return mSelf == this && !IsBuilding() && !mStages.IsEmpty() && !mPieces.IsEmpty();
}

void Castle::MakeEditables() const
{
    auto self = const_cast<Castle*>(this);
    Ref<Castle> castle(self);
    auto actor = DynamicCast<SceneEditableObject>(GetActor());

    self->CountEditablePieces();

    for (int i = 0; i < mStages.Count(); i++)
    {
        auto stage = mmake<CastleStageEditable>();
        stage->index = i;
        stage->Attach(castle, actor, String::Format("Stage %i: ", i + 1) + mStages[i].name);
        mEditables.Add(stage);
    }

    const char* names[] = { "Unassigned pieces", "Fragments", "Props" };
    for (int kind : { CastleGroupEditable::unassigned, CastleGroupEditable::fragments, CastleGroupEditable::props })
    {
        auto group = mmake<CastleGroupEditable>();
        group->mKind = kind;
        group->mScanned = kind == CastleGroupEditable::unassigned ? 0 : mBlueprint.pieces.Count();
        group->Attach(castle, actor, names[kind]);
        mEditableGroups.Add(group);
    }
}

void Castle::UpdateEditables(float dt)
{
    if (!mEditablesAsked || mSelf != this)
        return;

    bool shown = CanShowEditables();
    bool changed = shown != mEditablesShown;
    mEditablesShown = shown;

    const float syncPeriod = 0.1f;
    mEditablesSyncDelay -= dt;
    if (shown && !mEditables.IsEmpty() && mEditablesSyncDelay <= 0.0f)
    {
        mEditablesSyncDelay = syncPeriod;
        CountEditablePieces();

        for (auto& stage : mEditables)
            changed = stage->Sync(*this) || changed;

        for (auto& group : mEditableGroups)
        {
            bool wasEmpty = group->mPieces.IsEmpty();
            changed = group->Sync(*this) || changed;
            changed = changed || wasEmpty != group->mPieces.IsEmpty();
        }
    }

    if (changed)
        NotifyEditablesChanged();
}

void Castle::CountEditablePieces()
{
    auto zeros = [](Vector<int>& counts, int count) {
        counts.Clear();
        for (int i = 0; i < count; i++)
            counts.Add(0);
    };

    zeros(mEditableStagePieces, mStages.Count());
    zeros(mEditableStageAlive, mStages.Count());
    zeros(mEditablePartPieces, mParts.Count());
    zeros(mEditablePartAlive, mParts.Count());

    int count = Math::Min(mBlueprint.pieces.Count(), mPieces.Count());
    for (int i = 0; i < count; i++)
    {
        auto& piece = mPieces[i];
        int alive = piece.alive && !piece.counted ? 1 : 0;
        if (piece.stage >= 0 && piece.stage < mStages.Count())
        {
            mEditableStagePieces[piece.stage]++;
            mEditableStageAlive[piece.stage] += alive;
        }

        if (piece.part >= 0 && piece.part < mParts.Count())
        {
            mEditablePartPieces[piece.part]++;
            mEditablePartAlive[piece.part] += alive;
        }
    }
}

void Castle::ForgetEditables()
{
    bool shown = !mEditables.IsEmpty() || mEditablesShown;

    for (auto& stage : mEditables)
        stage->Detach();

    for (auto& group : mEditableGroups)
        group->Detach();

    mEditables.Clear();
    mEditableGroups.Clear();
    mEditablesShown = false;

    if (shown)
        NotifyEditablesChanged();
}

void Castle::NotifyEditablesChanged()
{
    if (!Scene::IsSingletonInitialzed())
        return;

    if (auto actor = GetActor())
        o2Scene.OnEditableChildrenChanged(DynamicCast<SceneEditableObject>(actor));
}

#else

// The editor's registration of the classes above is generated for every build, they exist in the editor only
void __RegisterClass__CastleEditable() {}
void __RegisterClass__CastleStageEditable() {}
void __RegisterClass__CastleStructureEditable() {}
void __RegisterClass__CastlePieceEditable() {}
void __RegisterClass__CastleJointEditable() {}
void __RegisterClass__CastleGroupEditable() {}

#endif
// --- META ---

#if  IS_EDITOR
DECLARE_CLASS(CastleEditable, CastleEditable);
#endif

#if  IS_EDITOR
DECLARE_CLASS(CastleStageEditable, CastleStageEditable);
#endif

#if  IS_EDITOR
DECLARE_CLASS(CastleStructureEditable, CastleStructureEditable);
#endif

#if  IS_EDITOR
DECLARE_CLASS(CastlePieceEditable, CastlePieceEditable);
#endif

#if  IS_EDITOR
DECLARE_CLASS(CastleJointEditable, CastleJointEditable);
#endif

#if  IS_EDITOR
DECLARE_CLASS(CastleGroupEditable, CastleGroupEditable);
#endif
// --- END META ---
