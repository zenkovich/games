#include "o2/stdafx.h"
#include "AimArea.h"

#include "o2/Scene/Actor.h"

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
    mArea = mmake<CursorEventsArea>();

    mArea->isUnderPoint = [this](const Vec2F& point) { return GetFrame().IsInside(point); };

    mArea->onCursorPressed = [this](const Input::Cursor& cursor)
    {
        mCursor = cursor.position;
        mPressed = true;
    };

    mArea->onMoved = [this](const Input::Cursor& cursor) { mCursor = cursor.position; };

    mArea->onCursorReleased = [this](const Input::Cursor& cursor)
    {
        mCursor = cursor.position;
        mReleased = true;
    };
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
// --- META ---

DECLARE_CLASS(AimArea, AimArea);
// --- END META ---
