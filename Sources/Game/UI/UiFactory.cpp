#include "o2/stdafx.h"
#include "UiFactory.h"

#include "Camera/SlowMotion.h"
#include "o2/Scene/Actor.h"
#include "o2/Scene/UI/Widget.h"
#include "o2/Scene/UI/WidgetState.h"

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
