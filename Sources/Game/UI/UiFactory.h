#pragma once

#include "o2/Scene/Component.h"

using namespace o2;

// Makes the repeated widgets of the screens - the cards of the castles, the rows of the arsenal, the weapon
// buttons - from their templates in the scene, so the screens follow the config and the battery. Being always on,
// it also keeps the slow motion going while the 3D camera is off under the menu, and keeps the clips of the states of
// the interface under it in the real time: the pause and the slow motion slow the world, not the windows
class UiFactory: public Component
{
public:
    // Copies the template with its children under the parent, enabled and named @SCRIPTABLE
    Ref<Actor> Make(const Ref<Actor>& source, const Ref<Actor>& parent, const String& name);

    // Returns the width the label draws the text at the height with its font and style, 0 for no label @SCRIPTABLE
    float MeasureText(const Ref<Actor>& label, const WString& text, int height);

    SERIALIZABLE(UiFactory);
    CLONEABLE_REF(UiFactory);

private:
    void OnUpdate(float dt) override;

    // Gives the playing state clips of the enabled widgets under the actor the time the slow motion took
    void StepStates(const Ref<Actor>& actor, float extra);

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
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(float, MeasureText, const Ref<Actor>&, const WString&, int);
    FUNCTION().PRIVATE().SIGNATURE(void, OnUpdate, float);
    FUNCTION().PRIVATE().SIGNATURE(void, StepStates, const Ref<Actor>&, float);
}
END_META;
// --- END META ---
