#include "o2/stdafx.h"
#include <gtest/gtest.h>

#include "Scene/SceneTestHelpers.h"
#include "UI/UiFactory.h"
#include "o2/Scene/Scene.h"
#include "o2/Scene/UI/Widget.h"

using namespace o2;

TEST(UiFactory, MakesAnEnabledNamedCopyUnderTheParent)
{
    SceneCleanGuard sceneGuard;

    auto root = mmake<Widget>(ActorCreateMode::InScene);
    auto holder = mmake<Widget>();
    auto list = mmake<Widget>();
    root->AddChild(holder);
    root->AddChild(list);

    auto templ = mmake<Widget>();
    templ->SetName("card");
    auto child = mmake<Widget>();
    child->SetName("title");
    templ->AddChild(child);
    holder->AddChild(templ);
    templ->SetEnabled(false);

    auto factory = root->AddComponent<UiFactory>();
    auto copy = factory->Make(templ, list, "card 7");

    ASSERT_TRUE(copy);
    EXPECT_EQ(copy->GetName(), "card 7");
    EXPECT_TRUE(copy->IsEnabled());
    EXPECT_EQ(copy->GetParent().Lock(), list);
    ASSERT_EQ(copy->GetChildren().Count(), 1);
    EXPECT_EQ(copy->GetChildren()[0]->GetName(), "title");
    EXPECT_FALSE(templ->IsEnabled());
    EXPECT_EQ(list->GetChildren().Count(), 1);
}
