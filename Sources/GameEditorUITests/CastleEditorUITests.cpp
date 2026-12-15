#include "o2/stdafx.h"
#include "EditorVectorUIFixture.h"

#include "Castle/Castle.h"
#include "Castle/CastleEditable.h"
#include "o2Editor/Windows/PropertiesWindow/PropertiesWindow.h"
#include "o2Editor/Windows/SceneWindow/SceneEditScreen.h"
#include "o2Editor/Windows/TreeWindow/TreeWindow.h"

using namespace EditorVectorUITest;

namespace
{
    constexpr const char* kPlan =
        "stage=0,layout=palisade,role=outer,width=12,wall=planks|stage=1,layout=house,role=main,width=9,wall=planks";

    void Tick(float dt)
    {
        o2Scene.UpdateAddedEntities();
        o2Scene.UpdateTransforms();
        o2Scene.Update(dt);
        o2Scene.UpdateDestroyingEntities();
    }

    template<typename _type>
    Vector<Ref<_type>> ChildrenOf(const Ref<SceneEditableObject>& object)
    {
        Vector<Ref<_type>> res;
        for (auto& child : object->GetEditableChildren())
        {
            if (auto typed = DynamicCast<_type>(child))
                res.Add(typed);
        }

        return res;
    }


    // Names of the fields the Properties window shows now
    Vector<String> ShownFields()
    {
        Vector<String> res;
        Function<void(const Ref<Widget>&)> collect = [&](const Ref<Widget>& widget)
        {
            if (auto field = DynamicCast<IPropertyField>(widget))
            {
                if (field->IsEnabledInHierarchy())
                    res.Add(field->GetName().SubStr(0, field->GetName().Find(" : ")));
            }

            for (auto& child : widget->GetChildWidgets())
                collect(child);
        };

        collect(o2EditorPropertiesWindow.GetWindow());
        return res;
    }

    String Joined(const Vector<String>& names)
    {
        String res;
        for (auto& name : names)
            res += (res.IsEmpty() ? "" : ", ") + name;

        return res;
    }

    // A castle built from the plan on the scene, as the game builds a level
    struct CastleOnScene
    {
        Ref<Actor>  actor;
        Ref<Castle> castle;

        CastleOnScene()
        {
            ForcePopEditorScopeOnStack scope;

            actor = mmake<Actor>(ActorCreateMode::InScene);
            actor->name = "castle";
            castle = actor->AddComponent<Castle>();
            castle->generateOnStart = false;
            castle->terrainCell = 0.0f;
            castle->decor.Clear();
            Tick(0.016f);
            castle->BuildLevel(5, kPlan);
            Tick(0.016f);
        }

        ~CastleOnScene()
        {
            ForcePopEditorScopeOnStack scope;

            castle->Clear();
            castle = nullptr;
            actor = nullptr;
            o2Scene.Clear(true);
            o2Scene.UpdateDestroyingEntities();
        }
    };
}

struct CastleEditorUI: EditorVectorUIFixture {};

// The tree shows the castle's stages, structures, pieces and joints under its actor; a piece picked there shows its
// state in the Properties, and a broken one turns dim. O2_CASTLE_SHOTS=<folder> saves the frames
TEST_F(CastleEditorUI, TreeAndPropertiesShowTheCastle)
{
    BuildStyle(false);
    EditorShell shell(MakeLayout("scene window", "assets window", "properties window"));
    CastleOnScene site;

    auto actor = DynamicCast<SceneEditableObject>(site.actor);
    auto stages = ChildrenOf<CastleStageEditable>(actor);
    ASSERT_EQ(stages.Count(), 2);
    auto structures = ChildrenOf<CastleStructureEditable>(stages[1]);
    ASSERT_FALSE(structures.IsEmpty());
    auto pieces = ChildrenOf<CastlePieceEditable>(structures[0]);
    ASSERT_GT(pieces.Count(), 5);

    Ref<CastlePieceEditable> piece;
    for (auto& candidate : pieces)
    {
        if (candidate->joints > 1)
        {
            piece = candidate;
            break;
        }
    }

    ASSERT_TRUE(piece);

    auto tree = o2EditorTree.GetSceneTree();
    tree->UpdateNodesView();

    // Picked as by a click in the tree: inside the editor scope, or the Properties' widgets are made on the scene; the
    // editor's frame then initializes the new widgets, which the shell's update does not
    auto select = [&](const Ref<SceneEditableObject>& object)
    {
        {
            PushEditorScopeOnStack scope;
            o2EditorSceneScreen.SelectObjects({ object }, false);
            tree->ScrollToAndHighlight(object);
            if (auto node = tree->GetNode(object))
                node->Expand();
        }

        o2Scene.UpdateAddedEntities();
    };

    select(piece);

    const char* outDir = getenv("O2_CASTLE_SHOTS");
    auto shoot = [&](const String& name)
    {
        auto frame = shell.Settle();
        ASSERT_TRUE(frame.bitmap);
        if (outDir)
            frame.bitmap->Save(String(outDir) + "/" + name + ".png", Bitmap::ImageType::Png);
    };

    shoot("castle_tree_piece");

    EXPECT_TRUE(tree->GetNode(piece));
    EXPECT_TRUE(tree->GetNode(structures[0]));
    ASSERT_EQ(o2EditorPropertiesWindow.GetTargets().Count(), 1);
    EXPECT_EQ(o2EditorPropertiesWindow.GetTargets()[0], dynamic_cast<IObject*>(piece.Get()));
    EXPECT_TRUE(ShownFields().Contains("jointsAlive")) << Joined(ShownFields());

    {
        ForcePopEditorScopeOnStack scope;
        for (int i = 0; i < 3; i++)
            site.castle->BreakPiece(pieces[i]->index);

        for (int i = 0; i < 10; i++)
            Tick(1.0f/60.0f);
    }

    tree->UpdateNodesView();
    shoot("castle_tree_broken");

    EXPECT_FALSE(pieces[0]->IsEnabled());
    EXPECT_TRUE(tree->GetNode(pieces[0]));

    select(structures[0]);
    {
        PushEditorScopeOnStack scope;
        o2EditorSceneScreen.SetView3DMode(true);
        auto& view = o2EditorSceneScreen.GetView3DState();
        auto& bounds = *structures[0];
        Vec3F extent = bounds.boundsMax - bounds.boundsMin;
        view.target = (bounds.boundsMin + bounds.boundsMax)*0.5f;
        view.distance = Math::Max(extent.x, Math::Max(extent.y, extent.z))*1.6f;
        view.pitch = Math::Deg2rad(60.0f);
        view.yaw = Math::Deg2rad(20.0f);
    }

    shoot("castle_tree_structure");

    ASSERT_EQ(o2EditorPropertiesWindow.GetTargets().Count(), 1);
    EXPECT_EQ(o2EditorPropertiesWindow.GetTargets()[0], dynamic_cast<IObject*>(structures[0].Get()));
    EXPECT_TRUE(ShownFields().Contains("piecesAlive")) << Joined(ShownFields());

    PushEditorScopeOnStack scope;
    o2EditorSceneScreen.SetView3DMode(false);
    o2EditorSceneScreen.ClearSelection();
    o2EditorPropertiesWindow.SetTargets({});
}
