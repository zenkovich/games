#include "o2/stdafx.h"
#include "UiFactory.h"

#include "Camera/SlowMotion.h"
#include "o2/Scene/Actor.h"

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
}
// --- META ---

DECLARE_CLASS(UiFactory, UiFactory);
// --- END META ---
