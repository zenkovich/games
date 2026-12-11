#pragma once

#include "o2/Events/CursorEventsArea.h"
#include "o2/Scene/ActorLinkRef.h"
#include "o2/Scene/Component.h"

using namespace o2;

// Catches the presses on the battle field; a plain actor in the HUD camera, since a widget does not draw components
class AimArea: public Component
{
public:
    LinkRef<Actor> frame; // Widget over the camera frame: cursor measured against it @SERIALIZABLE @EDITOR_PROPERTY

public:
    AimArea();
    AimArea(const AimArea& other);
    AimArea& operator=(const AimArea& other);

    // Returns true once after a press has begun on the field @SCRIPTABLE
    bool TakePress();

    // Returns true once after the press was released @SCRIPTABLE
    bool TakeRelease();

    // Returns true while the press is held @SCRIPTABLE
    bool IsDown() const;

    // Returns how many presses have begun on the field; a reader keeps the last count it saw @SCRIPTABLE
    int GetPressCount() const;

    // Returns the cursor in the frame: -1..1 from left to right and from bottom to top
    Vec2F GetCursor() const;

    // Returns the cursor across the frame, -1..1 from left to right @SCRIPTABLE
    float GetCursorX() const;

    // Returns the cursor up the frame, -1..1 from bottom to top @SCRIPTABLE
    float GetCursorY() const;

    // Returns the width of the frame in the units of its camera @SCRIPTABLE
    float GetFrameWidth() const;

    // Returns width to height of the frame
    float GetAspect() const;

    SERIALIZABLE(AimArea);
    CLONEABLE_REF(AimArea);

private:
    Ref<CursorEventsArea> mArea; // The listener registered in the camera every frame the widget is drawn

    Vec2F mCursor; // Last cursor position, camera space
    bool  mPressed = false;
    bool  mReleased = false;
    int   mPressCount = 0;

private:
    void OnDraw() override;

    // Every instance listens by itself: a copied listener would report to the original
    void InitArea();
    RectF GetFrame() const;

    REF_COUNTERABLE_IMPL(Component);
};
// --- META ---

CLASS_BASES_META(AimArea)
{
    BASE_CLASS(Component);
}
END_META;
CLASS_FIELDS_META(AimArea)
{
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().NAME(frame);
    FIELD().PRIVATE().NAME(mArea);
    FIELD().PRIVATE().NAME(mCursor);
    FIELD().PRIVATE().DEFAULT_VALUE(false).NAME(mPressed);
    FIELD().PRIVATE().DEFAULT_VALUE(false).NAME(mReleased);
    FIELD().PRIVATE().DEFAULT_VALUE(0).NAME(mPressCount);
}
END_META;
CLASS_METHODS_META(AimArea)
{

    FUNCTION().PUBLIC().CONSTRUCTOR();
    FUNCTION().PUBLIC().CONSTRUCTOR(const AimArea&);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(bool, TakePress);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(bool, TakeRelease);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(bool, IsDown);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(int, GetPressCount);
    FUNCTION().PUBLIC().SIGNATURE(Vec2F, GetCursor);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(float, GetCursorX);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(float, GetCursorY);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(float, GetFrameWidth);
    FUNCTION().PUBLIC().SIGNATURE(float, GetAspect);
    FUNCTION().PRIVATE().SIGNATURE(void, OnDraw);
    FUNCTION().PRIVATE().SIGNATURE(void, InitArea);
    FUNCTION().PRIVATE().SIGNATURE(RectF, GetFrame);
}
END_META;
// --- END META ---
