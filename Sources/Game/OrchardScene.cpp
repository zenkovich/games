#include "o2/stdafx.h"
#include "OrchardView.h"

#include "o2/Assets/Assets.h"
#include "o2/Render/Pipeline/DeferredPasses.h"
#include "o2/Render/Pipeline/Pipelines.h"
#include "o2/Scene/CameraActor.h"
#include "o2/Scene/Components/LightComponent.h"
#include "o2/Scene/Components/ScriptableComponent.h"
#include "o2/Scene/Scene.h"

using namespace o2;

void CreateOrchardScene()
{
    o2Scene.AddLayer("Island");
    o2Scene.AddLayer("Overlay");
    auto camera = mmake<CameraActor>();
    camera->SetName("Orchard Camera");
    camera->SetLayer("Island");
    camera->drawLayers.SetLayers(Vector<String>{"Island"});
    camera->SetPerspective(Math::Deg2rad(35.f), 30, 6800);
    camera->transform->SetPosition(Vec3F(0, -1710, 2353));
    camera->transform->SetEulerAngles(Vec3F(Math::Deg2rad(36.f), 0, 0));
    camera->fillColor = Color4(58, 199, 230);
    auto pipeline = mmake<DeferredPipeline>();
    pipeline->GetPass<ShadowMapPass>()->SetShadowMapSize(2048);
    pipeline->GetPass<DeferredLightingPass>()->SetAmbient(.68f);
    camera->SetRenderPipeline(pipeline);

    auto sun = mmake<Actor>(ActorCreateMode::InScene);
    sun->SetLayer("Island");
    sun->SetName("Morning light");
    sun->transform->SetEulerAngles(Vec3F(.48f, -.36f, 0));
    auto light = sun->AddComponent<LightComponent>();
    light->SetIntensity(.43f);
    light->SetLightType(LightComponent::Type::Directional);

    auto overlay = mmake<CameraActor>();
    overlay->SetName("Interface");
    overlay->SetLayer("Overlay");
    overlay->drawLayers.SetLayers(Vector<String>{"Overlay"});
    overlay->SetFittedSize(Vec2F(540, 960));
    overlay->fillBackground = false;

    auto root = mmake<Actor>(ActorCreateMode::InScene);
    root->SetName("Orchard");
    root->SetLayer("Overlay");
    root->transform->SetSize2D(Vec2F(540, 960));
    root->AddComponent<ScriptableComponent>()->SetScript(AssetRef<JavaScriptAsset>("Orchard/Orchard.js"));
    root->AddComponent<OrchardView>();
}
