#include "o2/stdafx.h"
#include "CastleBlueprint.h"
// --- META ---

ENUM_META(CastlePieceDef::Kind, CastlePieceDef__Kind)
{
    ENUM_ENTRY(Brick);
    ENUM_ENTRY(Chest);
    ENUM_ENTRY(Door);
    ENUM_ENTRY(Explosive);
    ENUM_ENTRY(Glass);
    ENUM_ENTRY(Metal);
    ENUM_ENTRY(Pole);
    ENUM_ENTRY(Roof);
    ENUM_ENTRY(Wood);
}
END_ENUM_META;

ENUM_META(CastlePieceDef::Shape, CastlePieceDef__Shape)
{
    ENUM_ENTRY(Ball);
    ENUM_ENTRY(Box);
    ENUM_ENTRY(Prism);
    ENUM_ENTRY(Slab);
}
END_ENUM_META;

ENUM_META(CastleJointDef::Kind, CastleJointDef__Kind)
{
    ENUM_ENTRY(Bend);
    ENUM_ENTRY(Plastic);
    ENUM_ENTRY(Tie);
    ENUM_ENTRY(Weld);
}
END_ENUM_META;
// --- END META ---
