#include "o2/stdafx.h"
#include "CastleTheme.h"

bool CastleTheme::operator==(const CastleTheme& other) const
{
    return stoneLight == other.stoneLight && stoneDark == other.stoneDark && roof == other.roof && flag == other.flag;
}

bool CastleMaterialInfo::operator==(const CastleMaterialInfo& other) const
{
    return name == other.name;
}

bool CastleDecor::operator==(const CastleDecor& other) const
{
    return model == other.model && place == other.place;
}
// --- META ---

ENUM_META(CastleDecor::Place, CastleDecor__Place)
{
    ENUM_ENTRY(Bush);
    ENUM_ENTRY(Cliff);
    ENUM_ENTRY(Dressing);
    ENUM_ENTRY(Forest);
    ENUM_ENTRY(Plant);
    ENUM_ENTRY(Rock);
}
END_ENUM_META;

ENUM_META(CastleMaterialInfo::Fracture, CastleMaterialInfo__Fracture)
{
    ENUM_ENTRY(Crumble);
    ENUM_ENTRY(Explode);
    ENUM_ENTRY(Shatter);
    ENUM_ENTRY(Split);
}
END_ENUM_META;

DECLARE_CLASS(CastleTheme, CastleTheme);

DECLARE_CLASS(CastleDecor, CastleDecor);

DECLARE_CLASS(CastleMaterialInfo, CastleMaterialInfo);
// --- END META ---
