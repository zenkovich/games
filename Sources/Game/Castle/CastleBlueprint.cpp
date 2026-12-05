#include "o2/stdafx.h"
#include "CastleBlueprint.h"
// --- META ---

ENUM_META(CastlePieceDef::Kind, CastlePieceDef__Kind)
{
    ENUM_ENTRY(Brick);
    ENUM_ENTRY(Door);
    ENUM_ENTRY(Pole);
    ENUM_ENTRY(Roof);
    ENUM_ENTRY(Wood);
}
END_ENUM_META;

ENUM_META(CastlePieceDef::Shape, CastlePieceDef__Shape)
{
    ENUM_ENTRY(Box);
    ENUM_ENTRY(Prism);
}
END_ENUM_META;
// --- END META ---
