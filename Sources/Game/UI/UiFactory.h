#pragma once

#include "o2/Scene/Component.h"

using namespace o2;

// Makes repeated screen widgets from scene templates; always on, it keeps slow motion and UI state clips in real time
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
