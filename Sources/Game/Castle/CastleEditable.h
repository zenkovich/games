#pragma once

#include "o2/Utils/Editor/SceneEditableObject.h"
#include "o2/Utils/Types/Ref.h"

#include "Castle/CastleArchitect.h"
#include "Castle/CastleBlueprint.h"

using namespace o2;

class Castle;

#if IS_EDITOR
// An object of a castle shown under its actor in the editor's tree: a stage, a structure, a piece, a joint or a group
// of pieces. Its public fields show the state of the castle and follow it while the game plays; they are read only
class CastleEditable: public SceneEditableObject
{
public:
    // Default constructor
    CastleEditable(RefCounter* refCounter);

    // Returns unique id, new for every object made
    SceneUID GetID() const override;

    // Returns name of object
    const String& GetName() const override;

    // Returns false: the objects of a castle are never prototypes
    bool IsSupportsLinking() const override;

    // Returns the children, made on the first call
    Vector<Ref<SceneEditableObject>> GetEditableChildren() const override;

    // Returns the parent object: another object of the castle, or the castle's actor
    Ref<SceneEditableObject> GetEditableParent() const override;

    // Returns false: the objects of a castle stay where the castle put them
    bool CanBeParentedTo(const Type& parentType) override;

    // Returns false: the objects of a castle are deleted with it only
    bool IsSupportsDeleting() const override;

    // Returns is the object still in play: a broken piece or joint, a taken stage are shown dimmed
    bool IsEnabled() const override;

    // Draws the bounds of the object
    void DrawSelectedGizmos() override;

    // Returns the castle the object belongs to, null after the castle was cleared
    Ref<Castle> GetCastle() const;

    SERIALIZABLE(CastleEditable);

protected:
    WeakRef<Castle>              mCastle; // Cleared when the castle forgets its objects
    WeakRef<SceneEditableObject> mParent;
    SceneUID                     mId = 0;
    String                       mName;
    bool                         mActive = true;
    mutable bool                 mChildrenMade = false;

    mutable Vector<Ref<CastleEditable>> mChildren;

protected:
    // Fills the children; called once, when they are asked first
    virtual void MakeChildren(Castle& castle) const {}

    // Reads the fields from the castle; returns whether the tree shows the object differently now
    virtual bool SyncSelf(Castle& castle) { return false; }

    // Draws the gizmos of the object of the castle
    virtual void DrawGizmos(Castle& castle) {}

    // Reads the fields of the object and of its children made already; returns whether the tree must update
    bool Sync(Castle& castle);

    // Returns does the joint still hold: the castle marks a joint broken only by its physics events, while the joints
    // of a broken piece go with its body
    static bool JointHolds(const Castle& castle, int index);

    // Unties the object and its children from the castle
    void Detach();

    // Adds a child made by the object
    void AddChild(const Ref<CastleEditable>& child, const Ref<Castle>& castle) const;

    // Makes the object a child of the parent in the castle
    void Attach(const Ref<Castle>& castle, const Ref<SceneEditableObject>& parent, const String& name);

    friend class Castle;
    friend class CastleGroupEditable;
    friend class CastlePieceEditable;
    friend class CastleStageEditable;
    friend class CastleStructureEditable;
};

// A stage of play: the structures broken in one go
class CastleStageEditable: public CastleEditable
{
public:
    int    index = 0;             // Stage of play, from the front one
    String layouts;               // Layouts of its structures
    int    structures = 0;
    int    pieces = 0;            // Pieces of the blueprint in it
    int    piecesAlive = 0;
    float  weight = 0.0f;         // Weight of its pieces as built
    float  destroyed = 0.0f;      // Weight of its pieces destroyed
    float  destruction = 0.0f;    // Share of its weight destroyed
    bool   taken = false;
    bool   across = false;        // Runs across the whole field
    float  base = 0.0f;           // Height of the ground under it
    Vec3F  boundsMin;
    Vec3F  boundsMax;
    int    chests = 0;
    int    chestsLeft = 0;

public:
    // Default constructor
    CastleStageEditable(RefCounter* refCounter);

    SERIALIZABLE(CastleStageEditable);

protected:
    void MakeChildren(Castle& castle) const override;
    bool SyncSelf(Castle& castle) override;
    void DrawGizmos(Castle& castle) override;
};

// A structure of a stage: a tower, a house, a wall
class CastleStructureEditable: public CastleEditable
{
public:
    int    index = 0;
    String layout;
    CastleArchitect::Role role = CastleArchitect::Role::Free; // Its place on the site
    int    stage = 0;
    int    pieces = 0;
    int    piecesAlive = 0;
    float  weight = 0.0f;       // Weight of its pieces as built
    float  destroyed = 0.0f;    // Weight of its pieces destroyed
    float  standing = 0.0f;     // Weight of its pieces still in their places
    float  top = 0.0f;          // Height under which nearly all of its pieces stand
    float  goalScale = 1.0f;    // Share of the goal and of the lowered height that take it down; 0 - chests
    bool   topples = false;     // A pile standing by its balance
    bool   taken = false;
    bool   across = false;
    float  base = 0.0f;
    Vec3F  boundsMin;
    Vec3F  boundsMax;

public:
    // Default constructor
    CastleStructureEditable(RefCounter* refCounter);

    SERIALIZABLE(CastleStructureEditable);

protected:
    void MakeChildren(Castle& castle) const override;
    bool SyncSelf(Castle& castle) override;
    void DrawGizmos(Castle& castle) override;
};

// A piece of a castle: a brick, a beam, a pane, a barrel
class CastlePieceEditable: public CastleEditable
{
public:
    int    index = 0;
    CastlePieceDef::Kind  kind = CastlePieceDef::Kind::Brick;
    CastlePieceDef::Shape shape = CastlePieceDef::Shape::Box;
    String material;
    int    stage = 0;
    int    structure = -1;   // -1 for a fragment or a prop
    Vec3F  position;         // Middle of the piece in the world
    Vec3F  home;             // Where it stood when built
    Vec3F  size;
    float  strength = 1.0f;
    float  damage = 0.0f;
    float  weight = 0.0f;
    bool   alive = false;
    bool   awake = false;
    bool   fixed = false;    // A static body that breaks but never falls
    bool   decor = false;    // Only frames the site: nothing damages it
    bool   passing = false;  // Goes to dust once its stage is taken
    bool   loose = false;    // A prop: moved and broken by anything, never counted
    bool   cracked = false;
    bool   burning = false;
    bool   charred = false;
    bool   rubble = false;   // Frozen for good as a heap of a taken stage
    bool   destroyed = false; // Counted destroyed in its stage
    int    loot = 0;         // Coins of a chest
    int    trigger = -1;     // The piece a button sets off
    int    joints = 0;
    int    jointsAlive = 0;

public:
    // Default constructor
    CastlePieceEditable(RefCounter* refCounter);

    SERIALIZABLE(CastlePieceEditable);

protected:
    Vector<int> mJoints; // Of the blueprint, holding this piece

protected:
    void MakeChildren(Castle& castle) const override;
    bool SyncSelf(Castle& castle) override;
    void DrawGizmos(Castle& castle) override;

    friend class CastleStructureEditable;
};

// A joint holding a piece: to another piece or to the ground
class CastleJointEditable: public CastleEditable
{
public:
    int    index = 0;
    CastleJointDef::Kind kind = CastleJointDef::Kind::Weld;
    int    piece = -1;
    int    otherPiece = -1;    // -1 for the ground
    Vec3F  anchor;             // Where it was made, world space
    float  strength = 1.0f;
    float  breakForce = 0.0f;
    float  breakTorque = 0.0f;
    float  bent = 0.0f;        // Degrees a plastic joint has bent by for good
    float  maxBend = 0.0f;     // Degrees
    bool   alive = false;      // Still holds: not broken, and both of its pieces are in place
    bool   yielded = false;
    bool   flowing = false;

public:
    // Default constructor
    CastleJointEditable(RefCounter* refCounter);

    SERIALIZABLE(CastleJointEditable);

protected:
    bool SyncSelf(Castle& castle) override;
    void DrawGizmos(Castle& castle) override;
};

// The pieces made after the castle was built: fragments of broken ones, or the props
class CastleGroupEditable: public CastleEditable
{
public:
    int pieces = 0;
    int piecesAlive = 0;

public:
    // Default constructor
    CastleGroupEditable(RefCounter* refCounter);

    SERIALIZABLE(CastleGroupEditable);

public:
    static constexpr int unassigned = 0; // Pieces of the blueprint out of every structure
    static constexpr int fragments = 1;  // Split off broken pieces
    static constexpr int props = 2;

protected:
    int         mKind = fragments;
    Vector<int> mPieces;      // Its pieces, in the order they were made
    int         mScanned = 0; // Pieces of the castle looked through already

protected:
    void MakeChildren(Castle& castle) const override;
    bool SyncSelf(Castle& castle) override;

    // Returns does the piece belong to the group
    bool Holds(const Castle& castle, int piece) const;

    friend class Castle;
};
#endif
// --- META ---

#if  IS_EDITOR
CLASS_BASES_META(CastleEditable)
{
    BASE_CLASS(SceneEditableObject);
}
END_META;
CLASS_FIELDS_META(CastleEditable)
{
#if  IS_EDITOR
    FIELD().PROTECTED().NAME(mCastle);
    FIELD().PROTECTED().NAME(mParent);
    FIELD().PROTECTED().DEFAULT_VALUE(0).NAME(mId);
    FIELD().PROTECTED().NAME(mName);
    FIELD().PROTECTED().DEFAULT_VALUE(true).NAME(mActive);
    FIELD().PROTECTED().DEFAULT_VALUE(false).NAME(mChildrenMade);
    FIELD().PROTECTED().NAME(mChildren);
#endif
}
END_META;
CLASS_METHODS_META(CastleEditable)
{

#if  IS_EDITOR
    FUNCTION().PUBLIC().CONSTRUCTOR(RefCounter*);
    FUNCTION().PUBLIC().SIGNATURE(SceneUID, GetID);
    FUNCTION().PUBLIC().SIGNATURE(const String&, GetName);
    FUNCTION().PUBLIC().SIGNATURE(bool, IsSupportsLinking);
    FUNCTION().PUBLIC().SIGNATURE(Vector<Ref<SceneEditableObject>>, GetEditableChildren);
    FUNCTION().PUBLIC().SIGNATURE(Ref<SceneEditableObject>, GetEditableParent);
    FUNCTION().PUBLIC().SIGNATURE(bool, CanBeParentedTo, const Type&);
    FUNCTION().PUBLIC().SIGNATURE(bool, IsSupportsDeleting);
    FUNCTION().PUBLIC().SIGNATURE(bool, IsEnabled);
    FUNCTION().PUBLIC().SIGNATURE(void, DrawSelectedGizmos);
    FUNCTION().PUBLIC().SIGNATURE(Ref<Castle>, GetCastle);
    FUNCTION().PROTECTED().SIGNATURE(void, MakeChildren, Castle&);
    FUNCTION().PROTECTED().SIGNATURE(bool, SyncSelf, Castle&);
    FUNCTION().PROTECTED().SIGNATURE(void, DrawGizmos, Castle&);
    FUNCTION().PROTECTED().SIGNATURE(bool, Sync, Castle&);
    FUNCTION().PROTECTED().SIGNATURE_STATIC(bool, JointHolds, const Castle&, int);
    FUNCTION().PROTECTED().SIGNATURE(void, Detach);
    FUNCTION().PROTECTED().SIGNATURE(void, AddChild, const Ref<CastleEditable>&, const Ref<Castle>&);
    FUNCTION().PROTECTED().SIGNATURE(void, Attach, const Ref<Castle>&, const Ref<SceneEditableObject>&, const String&);
#endif
}
END_META;
#endif

#if  IS_EDITOR
CLASS_BASES_META(CastleStageEditable)
{
    BASE_CLASS(CastleEditable);
}
END_META;
CLASS_FIELDS_META(CastleStageEditable)
{
#if  IS_EDITOR
    FIELD().PUBLIC().DEFAULT_VALUE(0).NAME(index);
    FIELD().PUBLIC().NAME(layouts);
    FIELD().PUBLIC().DEFAULT_VALUE(0).NAME(structures);
    FIELD().PUBLIC().DEFAULT_VALUE(0).NAME(pieces);
    FIELD().PUBLIC().DEFAULT_VALUE(0).NAME(piecesAlive);
    FIELD().PUBLIC().DEFAULT_VALUE(0.0f).NAME(weight);
    FIELD().PUBLIC().DEFAULT_VALUE(0.0f).NAME(destroyed);
    FIELD().PUBLIC().DEFAULT_VALUE(0.0f).NAME(destruction);
    FIELD().PUBLIC().DEFAULT_VALUE(false).NAME(taken);
    FIELD().PUBLIC().DEFAULT_VALUE(false).NAME(across);
    FIELD().PUBLIC().DEFAULT_VALUE(0.0f).NAME(base);
    FIELD().PUBLIC().NAME(boundsMin);
    FIELD().PUBLIC().NAME(boundsMax);
    FIELD().PUBLIC().DEFAULT_VALUE(0).NAME(chests);
    FIELD().PUBLIC().DEFAULT_VALUE(0).NAME(chestsLeft);
#endif
}
END_META;
CLASS_METHODS_META(CastleStageEditable)
{

#if  IS_EDITOR
    FUNCTION().PUBLIC().CONSTRUCTOR(RefCounter*);
    FUNCTION().PROTECTED().SIGNATURE(void, MakeChildren, Castle&);
    FUNCTION().PROTECTED().SIGNATURE(bool, SyncSelf, Castle&);
    FUNCTION().PROTECTED().SIGNATURE(void, DrawGizmos, Castle&);
#endif
}
END_META;
#endif

#if  IS_EDITOR
CLASS_BASES_META(CastleStructureEditable)
{
    BASE_CLASS(CastleEditable);
}
END_META;
CLASS_FIELDS_META(CastleStructureEditable)
{
#if  IS_EDITOR
    FIELD().PUBLIC().DEFAULT_VALUE(0).NAME(index);
    FIELD().PUBLIC().NAME(layout);
    FIELD().PUBLIC().DEFAULT_VALUE(CastleArchitect::Role::Free).NAME(role);
    FIELD().PUBLIC().DEFAULT_VALUE(0).NAME(stage);
    FIELD().PUBLIC().DEFAULT_VALUE(0).NAME(pieces);
    FIELD().PUBLIC().DEFAULT_VALUE(0).NAME(piecesAlive);
    FIELD().PUBLIC().DEFAULT_VALUE(0.0f).NAME(weight);
    FIELD().PUBLIC().DEFAULT_VALUE(0.0f).NAME(destroyed);
    FIELD().PUBLIC().DEFAULT_VALUE(0.0f).NAME(standing);
    FIELD().PUBLIC().DEFAULT_VALUE(0.0f).NAME(top);
    FIELD().PUBLIC().DEFAULT_VALUE(1.0f).NAME(goalScale);
    FIELD().PUBLIC().DEFAULT_VALUE(false).NAME(topples);
    FIELD().PUBLIC().DEFAULT_VALUE(false).NAME(taken);
    FIELD().PUBLIC().DEFAULT_VALUE(false).NAME(across);
    FIELD().PUBLIC().DEFAULT_VALUE(0.0f).NAME(base);
    FIELD().PUBLIC().NAME(boundsMin);
    FIELD().PUBLIC().NAME(boundsMax);
#endif
}
END_META;
CLASS_METHODS_META(CastleStructureEditable)
{

#if  IS_EDITOR
    FUNCTION().PUBLIC().CONSTRUCTOR(RefCounter*);
    FUNCTION().PROTECTED().SIGNATURE(void, MakeChildren, Castle&);
    FUNCTION().PROTECTED().SIGNATURE(bool, SyncSelf, Castle&);
    FUNCTION().PROTECTED().SIGNATURE(void, DrawGizmos, Castle&);
#endif
}
END_META;
#endif

#if  IS_EDITOR
CLASS_BASES_META(CastlePieceEditable)
{
    BASE_CLASS(CastleEditable);
}
END_META;
CLASS_FIELDS_META(CastlePieceEditable)
{
#if  IS_EDITOR
    FIELD().PUBLIC().DEFAULT_VALUE(0).NAME(index);
    FIELD().PUBLIC().DEFAULT_VALUE(CastlePieceDef::Kind::Brick).NAME(kind);
    FIELD().PUBLIC().DEFAULT_VALUE(CastlePieceDef::Shape::Box).NAME(shape);
    FIELD().PUBLIC().NAME(material);
    FIELD().PUBLIC().DEFAULT_VALUE(0).NAME(stage);
    FIELD().PUBLIC().DEFAULT_VALUE(-1).NAME(structure);
    FIELD().PUBLIC().NAME(position);
    FIELD().PUBLIC().NAME(home);
    FIELD().PUBLIC().NAME(size);
    FIELD().PUBLIC().DEFAULT_VALUE(1.0f).NAME(strength);
    FIELD().PUBLIC().DEFAULT_VALUE(0.0f).NAME(damage);
    FIELD().PUBLIC().DEFAULT_VALUE(0.0f).NAME(weight);
    FIELD().PUBLIC().DEFAULT_VALUE(false).NAME(alive);
    FIELD().PUBLIC().DEFAULT_VALUE(false).NAME(awake);
    FIELD().PUBLIC().DEFAULT_VALUE(false).NAME(fixed);
    FIELD().PUBLIC().DEFAULT_VALUE(false).NAME(decor);
    FIELD().PUBLIC().DEFAULT_VALUE(false).NAME(passing);
    FIELD().PUBLIC().DEFAULT_VALUE(false).NAME(loose);
    FIELD().PUBLIC().DEFAULT_VALUE(false).NAME(cracked);
    FIELD().PUBLIC().DEFAULT_VALUE(false).NAME(burning);
    FIELD().PUBLIC().DEFAULT_VALUE(false).NAME(charred);
    FIELD().PUBLIC().DEFAULT_VALUE(false).NAME(rubble);
    FIELD().PUBLIC().DEFAULT_VALUE(false).NAME(destroyed);
    FIELD().PUBLIC().DEFAULT_VALUE(0).NAME(loot);
    FIELD().PUBLIC().DEFAULT_VALUE(-1).NAME(trigger);
    FIELD().PUBLIC().DEFAULT_VALUE(0).NAME(joints);
    FIELD().PUBLIC().DEFAULT_VALUE(0).NAME(jointsAlive);
    FIELD().PROTECTED().NAME(mJoints);
#endif
}
END_META;
CLASS_METHODS_META(CastlePieceEditable)
{

#if  IS_EDITOR
    FUNCTION().PUBLIC().CONSTRUCTOR(RefCounter*);
    FUNCTION().PROTECTED().SIGNATURE(void, MakeChildren, Castle&);
    FUNCTION().PROTECTED().SIGNATURE(bool, SyncSelf, Castle&);
    FUNCTION().PROTECTED().SIGNATURE(void, DrawGizmos, Castle&);
#endif
}
END_META;
#endif

#if  IS_EDITOR
CLASS_BASES_META(CastleJointEditable)
{
    BASE_CLASS(CastleEditable);
}
END_META;
CLASS_FIELDS_META(CastleJointEditable)
{
#if  IS_EDITOR
    FIELD().PUBLIC().DEFAULT_VALUE(0).NAME(index);
    FIELD().PUBLIC().DEFAULT_VALUE(CastleJointDef::Kind::Weld).NAME(kind);
    FIELD().PUBLIC().DEFAULT_VALUE(-1).NAME(piece);
    FIELD().PUBLIC().DEFAULT_VALUE(-1).NAME(otherPiece);
    FIELD().PUBLIC().NAME(anchor);
    FIELD().PUBLIC().DEFAULT_VALUE(1.0f).NAME(strength);
    FIELD().PUBLIC().DEFAULT_VALUE(0.0f).NAME(breakForce);
    FIELD().PUBLIC().DEFAULT_VALUE(0.0f).NAME(breakTorque);
    FIELD().PUBLIC().DEFAULT_VALUE(0.0f).NAME(bent);
    FIELD().PUBLIC().DEFAULT_VALUE(0.0f).NAME(maxBend);
    FIELD().PUBLIC().DEFAULT_VALUE(false).NAME(alive);
    FIELD().PUBLIC().DEFAULT_VALUE(false).NAME(yielded);
    FIELD().PUBLIC().DEFAULT_VALUE(false).NAME(flowing);
#endif
}
END_META;
CLASS_METHODS_META(CastleJointEditable)
{

#if  IS_EDITOR
    FUNCTION().PUBLIC().CONSTRUCTOR(RefCounter*);
    FUNCTION().PROTECTED().SIGNATURE(bool, SyncSelf, Castle&);
    FUNCTION().PROTECTED().SIGNATURE(void, DrawGizmos, Castle&);
#endif
}
END_META;
#endif

#if  IS_EDITOR
CLASS_BASES_META(CastleGroupEditable)
{
    BASE_CLASS(CastleEditable);
}
END_META;
CLASS_FIELDS_META(CastleGroupEditable)
{
#if  IS_EDITOR
    FIELD().PUBLIC().DEFAULT_VALUE(0).NAME(pieces);
    FIELD().PUBLIC().DEFAULT_VALUE(0).NAME(piecesAlive);
    FIELD().PROTECTED().DEFAULT_VALUE(fragments).NAME(mKind);
    FIELD().PROTECTED().NAME(mPieces);
    FIELD().PROTECTED().DEFAULT_VALUE(0).NAME(mScanned);
#endif
}
END_META;
CLASS_METHODS_META(CastleGroupEditable)
{

#if  IS_EDITOR
    FUNCTION().PUBLIC().CONSTRUCTOR(RefCounter*);
    FUNCTION().PROTECTED().SIGNATURE(void, MakeChildren, Castle&);
    FUNCTION().PROTECTED().SIGNATURE(bool, SyncSelf, Castle&);
    FUNCTION().PROTECTED().SIGNATURE(bool, Holds, const Castle&, int);
#endif
}
END_META;
#endif
// --- END META ---
