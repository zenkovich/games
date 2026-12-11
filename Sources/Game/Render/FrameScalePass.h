#pragma once

#include "o2/Render/Pipeline/RenderPass.h"

using namespace o2;

// Lays the frame the scene pass drew smaller over the screen; nothing when it was drawn on the screen
class FrameScalePass: public RenderPass
{
public:
    // Lays the frame over the screen
    void Execute(RenderPassContext& context) override;

    SERIALIZABLE(FrameScalePass);
    CLONEABLE_REF(FrameScalePass);
};
// --- META ---

CLASS_BASES_META(FrameScalePass)
{
    BASE_CLASS(RenderPass);
}
END_META;
CLASS_FIELDS_META(FrameScalePass)
{
}
END_META;
CLASS_METHODS_META(FrameScalePass)
{

    FUNCTION().PUBLIC().SIGNATURE(void, Execute, RenderPassContext&);
}
END_META;
// --- END META ---
