#include "o2/stdafx.h"
#include "FrameScalePass.h"

#include "Render/ForwardScenePass.h"
#include "o2/Render/Pipeline/RenderPipeline.h"

void FrameScalePass::Execute(RenderPassContext& context)
{
    if (auto forward = context.pipeline ? context.pipeline->GetPass<ForwardScenePass>() : nullptr)
        forward->PresentFrame(context);
}
// --- META ---

DECLARE_CLASS(FrameScalePass, FrameScalePass);
// --- END META ---
