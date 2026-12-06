#pragma once

#include "o2/Scene/Component.h"

using namespace o2;

// Makes the repeated widgets of the screens - the cards of the castles, the rows of the arsenal, the weapon
// buttons - from their templates in the scene, so the screens follow the config and the battery. Being always on,
// it also keeps the slow motion going while the 3D camera is off under the menu
class UiFactory: public Component
{
public:
    // Copies the template with its children under the parent, enabled and named @SCRIPTABLE
    Ref<Actor> Make(const Ref<Actor>& source, const Ref<Actor>& parent, const String& name);

    SERIALIZABLE(UiFactory);
    CLONEABLE_REF(UiFactory);

private:
    void OnUpdate(float dt) override;

public:

    REF_COUNTERABLE_IMPL(Component);
};
// --- META ---

CLASS_BASES_META(UiFactory)
{
    BASE_CLASS(Component);
}
END_META;
CLASS_FIELDS_META(UiFactory)
{
}
END_META;
CLASS_METHODS_META(UiFactory)
{

    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(Ref<Actor>, Make, const Ref<Actor>&, const Ref<Actor>&, const String&);
    FUNCTION().PRIVATE().SIGNATURE(void, OnUpdate, float);
}
END_META;
// --- END META ---
