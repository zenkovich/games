#pragma once

#include "o2/Scene/Component.h"
#include <memory>
using o2::Ref;
using o2::RefCounter;
using o2::RefCountersSetter;

struct OrchardDisplay;

class OrchardView final: public o2::Component
{
public:
    SERIALIZABLE(OrchardView);
    CLONEABLE_REF(OrchardView);

private:
    std::shared_ptr<OrchardDisplay> mDisplay;

    void OnStart() override;
    void OnUpdate(float dt) override;

    REF_COUNTERABLE_IMPL(o2::Component);
};

void CreateOrchardScene();
// --- META ---

CLASS_BASES_META(OrchardView)
{
    BASE_CLASS(o2::Component);
}
END_META;
CLASS_FIELDS_META(OrchardView)
{
    FIELD().PRIVATE().NAME(mDisplay);
}
END_META;
CLASS_METHODS_META(OrchardView)
{

    FUNCTION().PRIVATE().SIGNATURE(void, OnStart);
    FUNCTION().PRIVATE().SIGNATURE(void, OnUpdate, float);
}
END_META;
// --- END META ---
