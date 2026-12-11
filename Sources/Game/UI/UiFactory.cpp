#include "o2/stdafx.h"
#include "UiFactory.h"

#include "Camera/SlowMotion.h"
#include "o2/Scene/Actor.h"
#include "o2/Scene/UI/Widget.h"
#include "o2/Scene/UI/WidgetState.h"
#include "o2/Scene/UI/Widgets/Label.h"
#include "o2/Render/Text/Text.h"

float UiFactory::MeasureText(const Ref<Actor>& label, const WString& text, int height)
{
    auto widget = DynamicCast<Label>(label);
    if (!widget || !widget->GetFont())
        return 0.0f;

    return Text::GetTextSize(text, widget->GetFont(), height, Vec2F(), HorAlign::Left, VerAlign::Top, false, false,
                             widget->GetSymbolsDistanceCoef(), widget->GetLinesDistanceCoef(),
                             widget->GetFontStyle()).x;
}

Ref<Actor> UiFactory::Make(const Ref<Actor>& source, const Ref<Actor>& parent, const String& name)
{
    if (!source || !parent)
        return nullptr;

    auto copy = source->CloneAsRef<Actor>();
    copy->SetName(name);
    parent->AddChild(copy);
    copy->SetEnabled(true);
    return copy;
}
void UiFactory::OnUpdate(float dt)
{
    SlowMotion::Update();

    float extra = SlowMotion::GetRealDelta() - dt;
    if (extra > 0.0001f)
        StepStates(GetActor(), Math::Min(extra, 0.1f));
}

void UiFactory::StepStates(const Ref<Actor>& actor, float extra)
{
    if (!actor || !actor->IsEnabledInHierarchy())
        return;

    if (auto widget = DynamicCast<Widget>(actor))
    {
        for (auto& state : widget->GetStates())
        {
            if (state && state->GetAnimationPlayer()->IsPlaying())
                state->Update(extra);
        }
    }

    for (auto& child : actor->GetChildren())
        StepStates(child, extra);
}
// --- META ---

DECLARE_CLASS(UiFactory, UiFactory);
// --- END META ---
