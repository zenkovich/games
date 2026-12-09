#include "o2/stdafx.h"
#include "AimArea.h"

#include "o2/Scene/Actor.h"

namespace
{
    // A quick second press is a press too, not a double click that would drop it - the tap that splits a cluster
    // shot right after the shot; in the slow motion the clock of the double clicks runs slow and stretches that window
    class PressArea: public CursorEventsArea
    {
    public:
        void ForgetPress()
        {
            mLastPressedTime = -1000.0f;
        }
    };
}

AimArea::AimArea()
{
    InitArea();
}

AimArea::AimArea(const AimArea& other):
    Component(other), frame(other.frame)
{
    InitArea();
}

AimArea& AimArea::operator=(const AimArea& other)
{
    Component::operator=(other);
    frame = other.frame;
    return *this;
}

// Every instance listens by itself: the callbacks of a copied listener would report to the original
void AimArea::InitArea()
{
    auto area = mmake<PressArea>();
    mArea = area;

    mArea->isUnderPoint = [this](const Vec2F& point) { return GetFrame().IsInside(point); };

    mArea->onCursorPressed = [this](const Input::Cursor& cursor)
    {
        mCursor = cursor.position;
        mPressed = true;
        mPressCount++;
    };

    mArea->onMoved = [this](const Input::Cursor& cursor) { mCursor = cursor.position; };

    mArea->onCursorReleased = [this, area = area.Get()](const Input::Cursor& cursor)
    {
        mCursor = cursor.position;
        mReleased = true;
        area->ForgetPress();
    };
}

int AimArea::GetPressCount() const
{
    return mPressCount;
}

bool AimArea::TakePress()
{
    bool pressed = mPressed;
    mPressed = false;
    return pressed;
}

bool AimArea::TakeRelease()
{
    bool released = mReleased;
    mReleased = false;
    return released;
}

bool AimArea::IsDown() const
{
    return mArea->IsPressed();
}

Vec2F AimArea::GetCursor() const
{
    RectF frame = GetFrame();
    if (frame.Width() < 1.0f || frame.Height() < 1.0f)
        return Vec2F();

    Vec2F center = frame.Center();
    return Vec2F((mCursor.x - center.x)/(frame.Width()*0.5f), (mCursor.y - center.y)/(frame.Height()*0.5f));
}

float AimArea::GetCursorX() const
{
    return GetCursor().x;
}

float AimArea::GetCursorY() const
{
    return GetCursor().y;
}

float AimArea::GetFrameWidth() const
{
    return GetFrame().Width();
}

float AimArea::GetAspect() const
{
    RectF frame = GetFrame();
    return frame.Height() > 1.0f ? frame.Width()/frame.Height() : 0.46f;
}

void AimArea::OnDraw()
{
    mArea->OnDrawn();
}

RectF AimArea::GetFrame() const
{
    if (auto frameActor = frame.Get())
        return frameActor->transform->GetWorldRect();

    auto owner = GetActor();
    return owner ? owner->transform->GetWorldRect() : RectF();
}
DECLARE_TEMPLATE_CLASS(o2::LinkRef<AimArea>);
// --- META ---

DECLARE_CLASS(AimArea, AimArea);
// --- END META ---
