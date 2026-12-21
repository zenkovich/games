#include "o2/stdafx.h"
#include "OrchardView.h"
#include "o2/Application/Application.h"
#include "o2/Application/Input.h"
#include "o2/Application/VKCodes.h"
#include "o2/Assets/Assets.h"
#include "o2/Assets/Types/VectorFontAsset.h"
#include "o2/Integration.h"
#include "o2/Render/Sprite.h"
#include "o2/Render/Resources/Material.h"
#include "o2/Render/Resources/Shader.h"
#include "o2/Render/Pipeline/DeferredPasses.h"
#include "o2/Scene/Components/LightComponent.h"
#include "o2/Scene/Actor.h"
#include "o2/Scene/CameraActor.h"
#include "o2/Scene/Scene.h"
#include "o2/Scene/Components/Mesh3DComponent.h"
#include "o2/Scene/Components/ScriptableComponent.h"
#include "o2/Scene/Components/SoundComponent.h"
#include "o2/Scene/UI/Widgets/Button.h"
#include "o2/Scene/UI/Widgets/Label.h"
#include "o2/Scene/UI/Widgets/Image.h"
#include "o2/Scene/UI/WidgetLayer.h"
#include "o2/Scene/UI/WidgetLayout.h"

#include <array>
#include <cmath>
#include <map>

using namespace o2;

namespace
{
    using Node = Ref<Actor>;

    float Number(const ScriptValue& obj, const char* key)
    {
        return obj.GetProperty(key).ToNumber();
    }

    Vec3F Position(const ScriptValue& obj, float height)
    {
        return Vec3F(Number(obj, "x"), Number(obj, "y"), height);
    }

    void Scale(const Node& node, float value)
    {
        node->transform->SetScale(Vec3F(value, value, value));
    }

    Node Group(const Node& parent, const String& name, Vec3F p = Vec3F())
    {
        auto node = parent->AddChild(mmake<Actor>());
        node->SetName(name);
        node->SetLayer("Island");
        node->transform->SetPosition(p);
        return node;
    }

    void Place(const Ref<Widget>& w, float x, float y, float width, float height)
    {
        w->layout->SetAnchorMin(Vec2F(.5f, .5f));
        w->layout->SetAnchorMax(Vec2F(.5f, .5f));
        w->layout->SetOffsetMin(Vec2F(x-width/2, y-height/2));
        w->layout->SetOffsetMax(Vec2F(x+width/2, y+height/2));
    }

    String Path(const String& name) { return "Orchard/" + name + ".png"; }

    // Keep the engine G-buffer, light collection and shadow map. Only the composite differs.
    class OrchardLighting final: public DeferredLightingPass
    {
    public:
        Ref<ShaderParamVec2> observer = mmake<ShaderParamVec2>("u_observer", Vec2F());
        Ref<ShaderParamVec2> player = mmake<ShaderParamVec2>("u_player", Vec2F());

        bool Prepare()
        {
            if (!EnsureResources()) return false;
            static const char* source =
#include "OrchardLighting.inl"
                ;
            auto shader = mmake<Shader>(source, Shader::Type::Fragment);
            if (!shader->IsReady()) return false;
            mMaterial->SetFragmentShader(shader);
            mMaterial->AddParam(observer);
            mMaterial->AddParam(player);
            return mMaterial->Build();
        }
    };

    struct Cargo
    {
        Node node;
        int value = 0;
    };

    struct Effect
    {
        Cargo object;
        Vec3F start;
        Vec3F end;
        float age = 0;
        float duration = .28f;
        int kind = 0;
    };

    struct Upgrade
    {
        Ref<Button> button;
        Ref<Label> price;
        std::array<Ref<WidgetLayer>, 3> faces;
    };
}

struct OrchardDisplay
{
    WeakRef<Actor> root;
    ScriptValue model;
    std::map<String, Node> prototypes;
    Node scenery, yard, particles, guide, rotor, marker, prop;
    struct Limb { Node arm, forearm, hand, thigh, shin, foot; };
    std::array<Limb,2> limbs;
    Ref<CameraActor> camera;
    Ref<OrchardLighting> lighting;
    std::vector<Ref<Widget>> interface;
    bool opening = true;
    int beats = 0;
    std::array<Node, 4> crew, bodies, clients, plots, patches;
    std::array<Node, 48> plants;
    int varieties[4] = {3,3,0,0};
    std::array<Cargo, 24> shelf;
    std::array<std::array<Cargo, 20>, 4> packs;
    std::array<Effect, 36> effects;
    std::array<Ref<SoundComponent>, 4> sounds;
    std::array<Upgrade, 3> upgrades;
    std::vector<Ref<Widget>> dialog;
    Ref<Label> money, bag, hint, result;
    Ref<Button> more;
    Ref<Image> joystick, thumb, bubble;
    Ref<Label> quip;
    std::array<Ref<Image>,4> chant;
    int lastQuip = -1;
    float replyUntil = 0;
    Vec2F origin;
    bool pressed = false, steering = false, dragged = false;
    int depth = 10, nextEffect = 0;
    float time = 0, lastCash = -1;

    Node Mesh(const Node& parent, const String& name, Vec3F position = Vec3F())
    {
        auto& prototype = prototypes[name];
        if (!prototype)
        {
            prototype = mmake<Actor>(ActorCreateMode::NotInScene);
            prototype->SetName(name);
            auto component = prototype->AddComponent<Mesh3DComponent>();
            component->SetShaded(false);
            component->SetMeshAsset(AssetRef<Mesh3DAsset>("Orchard/" + name + ".obj"));
            String material = "Swatches";
            if (name == "Sahur" || name == "Rose" || name == "Lilac" || name == "Honey" ||
                name == "Ground" || name == "Twilight" || name == "Soil" || name == "Sign") material = name;
            if (name == "Rings" || name == "Upper" || name == "Forearm" || name == "Prop" ||
                name == "LeftHand" || name == "RightHand" || name == "Thigh" || name == "Shin" ||
                name == "LeftFoot" || name == "RightFoot") material = "Timber";
            component->SetTexture(AssetRef<ImageAsset>(Path(material)));
        }
        auto instance = parent->AddChild(prototype->CloneAsRef<Actor>());
        instance->SetLayer("Island");
        instance->transform->SetPosition(position);
        return instance;
    }

    void SetCargo(Cargo& slot, const Node& parent, int value, Vec3F position, float scale)
    {
        if (value != slot.value)
        {
            if (slot.node) slot.node->Destroy();
            slot.node = nullptr;
            if (value)
                slot.node = Mesh(parent, value == 1 ? "Coin" : value == 3 ? "Rose" : value == 5 ? "Lilac" : "Honey");
            slot.value = value;
        }
        if (!value) return;
        slot.node->SetEnabled(true);
        Scale(slot.node, scale);
        slot.node->transform->SetPosition(position);
    }

    void Light(const Node& parent, Vec3F position, Color4 color, float intensity, float range)
    {
        auto lamp = Group(parent,"Glow",position)->AddComponent<LightComponent>();
        lamp->SetLightType(LightComponent::Type::Point);
        lamp->SetColor(color);
        lamp->SetIntensity(intensity);
        lamp->SetRange(range);
    }

    void BuildSahur()
    {
        Mesh(bodies[0], "Rings");
        for (int i=0; i<2; ++i)
        {
            float side = i ? 1 : -1;
            auto& limb = limbs[i];
            limb.arm = Mesh(bodies[0], "Upper", Vec3F(31*side, -5, 75));
            limb.forearm = Mesh(limb.arm, "Forearm", Vec3F(0, 0, -30));
            limb.hand = Mesh(limb.forearm, i ? "RightHand" : "LeftHand", Vec3F(0, 0, -30));
            limb.thigh = Mesh(crew[0], "Thigh");
            limb.shin = Mesh(limb.thigh, "Shin", Vec3F(0, 0, -53));
            limb.foot = Mesh(limb.shin, i ? "RightFoot" : "LeftFoot", Vec3F(0, 0, -45));
        }
        prop = Mesh(limbs[0].hand, "Prop", Vec3F(2,-3,-8));
        Light(crew[0],Vec3F(-118,-158,311),Color4(255,221,185),1.14f,397);
        Light(crew[0],Vec3F(103,78,290),Color4(142,202,255),1.35f,307);
    }

    float Knock() const
    {
        float t = time-.40f;
        if (!opening || t<0 || t>1.4f) return 0;
        float phase = std::fmod(t,.45f);
        return std::exp(-phase*10)*std::sin(phase*28);
    }

    void PoseSahur(float walk, float stride, bool moving)
    {
        float tap = Knock(), sway = std::sin(3*time);
        float rise = .42f*sway - 6*tap - 8*walk*walk;
        float lean = opening ? 0 : -.24f;
        bodies[0]->transform->SetPosition(Vec3F(0,0,111+rise));
        bodies[0]->transform->SetEulerAngles(Vec3F(lean+.055f*tap,.035f*walk+.011f*sway,0));
        if (opening)
            crew[0]->transform->SetAngle((-.29f+.43f*std::sin(time*1.62f))*Math::Clamp(3.45f-time,0.f,1.f));
        for (int i=0; i<2; ++i)
        {
            auto& limb = limbs[i];
            float side = i ? 1.f : -1.f;
            float knee = .11f+.54f*std::abs(tap)+(moving ? .64f*Math::Max(0.f,side*std::cos(stride)) : 0.f);
            float hip = -.5f*knee + side*.43f*walk;
            limb.thigh->transform->SetPosition(Vec3F(side*14,0,111+rise));
            limb.thigh->transform->SetEulerAngles(Vec3F(hip,-side*.037f,0));
            limb.shin->transform->SetEulerAngles(Vec3F(knee,0,0));
            limb.foot->transform->SetEulerAngles(Vec3F(-hip-knee*.78f,0,side*.19f));
            float swing = -.33f*side*walk+.044f*sway;
            limb.arm->transform->SetEulerAngles(Vec3F(.14f+swing-lean,-side*.22f,0));
            limb.forearm->transform->SetEulerAngles(Vec3F(-.52f-(i?0:.19f*tap),side*.21f,0));
            limb.hand->transform->SetEulerAngles(Vec3F(.12f,side*.16f,side*.09f));
        }
        prop->transform->SetEulerAngles(Vec3F(-.17f-.18f*tap-.22f*std::abs(walk),.455f,-.12f));
    }

    void FrameCamera()
    {
        if (!opening) return;
        auto ease=[](float t){t=Math::Clamp(t,0.f,1.f); return t*t*(3-2*t);};
        bool touching = false;
        for (const auto& cursor : o2Input.GetCursors()) touching |= cursor.isPressed;
        const bool skip = !o2Input.GetReleasedCursors().IsEmpty() || touching ||
            o2Input.IsKeyDown(VK_A) || o2Input.IsKeyDown(VK_W) || o2Input.IsKeyDown(VK_D) ||
            o2Input.IsKeyDown(VK_S) || o2Input.IsKeyDown(VK_LEFT) || o2Input.IsKeyDown(VK_UP) ||
            o2Input.IsKeyDown(VK_RIGHT) || o2Input.IsKeyDown(VK_DOWN);
        if (skip || time >= 3.55f)
        {
            camera->transform->SetPosition(Vec3F(0,-1710,2353));
            camera->transform->SetEulerAngles(Vec3F(Math::Deg2rad(36.f),0,0));
            for (auto& w : interface) w->SetEnabled(true);
            opening = false;
            return;
        }
        if (beats<3 && time>=.4f+.45f*beats)
        {
            sounds[3]->Play();
            ++beats;
        }
        float full = ease((time-.70f)/1.23f);
        float pull = ease((time-2.37f)/1.18f);
        float angle = 1.595f - .11f*full - .85668f*pull;
        float range = 236 + 412*full + 2261*pull - 16*Knock();
        Vec3F target(-11*full,-122,255-87*full);
        camera->transform->SetPosition(target*(1-pull)+Vec3F(0,-std::sin(angle),std::cos(angle))*range);
        camera->transform->SetEulerAngles(Vec3F(angle,0,0));
    }

    void World()
    {
        scenery = Group(root.Lock(), "Island scenery");
        camera = DynamicCast<CameraActor>(o2Scene.FindActor("Orchard Camera"));
        camera->fillColor = Color4(22,31,61);
        auto pipeline = camera->GetRenderPipeline();
        auto composite = pipeline->GetPass<DeferredLightingPass>();
        lighting = mmake<OrchardLighting>();
        if (lighting->Prepare())
        {
            pipeline->RemovePass(composite);
            pipeline->InsertPass(lighting,2);
            composite = lighting;
        }
        composite->SetAmbient(.359f);
        auto sun = o2Scene.FindActor("Morning light")->GetComponent<LightComponent>();
        sun->SetColor(Color4(128,165,255));
        sun->SetIntensity(.52f);
        Light(scenery,Vec3F(-327,337,273),Color4(255,169,92),1.51f,623);
        Light(scenery,Vec3F(350,423,266),Color4(255,183,108),1.45f,629);
        Light(scenery,Vec3F(-380,-445,284),Color4(255,169,92),1.2f,626);
        Light(scenery,Vec3F(380,-445,284),Color4(255,169,92),1.2f,626);
        Light(scenery,Vec3F(115,579,226),Color4(255,197,109),1.32f,439);
        for (auto name : {"Ground", "Grass", "Grove", "Twilight", "Village", "Sign"})
            Mesh(scenery, name);
        yard = Group(root.Lock(), "Market", Vec3F(-60, 474, 0));
        Mesh(yard, "Kiosk");
        Scale(Mesh(yard,"Rose",Vec3F(-225,10,228)),1.56f);
        marker = Mesh(scenery,"Marker");
        Mesh(yard, "Unload", Vec3F(0, -131, 0));
        auto beds = Group(root.Lock(), "Gardens");
        auto crops = model.GetProperty("_crops");
        for (int i=0; i<4; ++i)
        {
            auto pos = Position(model.GetProperty("_beds").GetElement(i), 0);
            patches[i] = Mesh(beds, "Future", pos);
            plots[i] = Group(beds, String("Garden ") + (String)(i+1));
            Mesh(plots[i], "Plot", pos);
            Mesh(plots[i], "Soil", pos);
            for (int j=i*12; j<(i+1)*12; ++j)
            {
                auto p = Position(crops.GetElement(j), 30);
                Mesh(plots[i], "Leaves", p);
                if (i < 2) plants[j] = Mesh(plots[i], "Rose", p + Vec3F(0,0,10));
            }
        }

        auto queue = Group(root.Lock(), "Zombie queue");
        auto staff = Group(root.Lock(), "Farm crew");
        const char* skins[] = {"Sahur", "Helper0", "Helper1", "Combine"};
        for (int i = 0; i < 4; ++i)
        {
            clients[i] = Mesh(queue, String("Customer") + (String)(i%3));
            Scale(clients[i], 1.19f);
            crew[i] = Group(staff, skins[i]);
            bodies[i] = Mesh(crew[i], skins[i]);
        }
        BuildSahur();
        rotor = Mesh(crew[3], "Rotor", Vec3F(0,-100,34));
        guide = Mesh(scenery, "Pointer");
        particles = Group(root.Lock(), "Pickups");
        const char* clips[] = {"Pluck", "Register", "Fanfare", "Tung"};
        for (int i=0; i<4; ++i)
        {
            sounds[i] = Group(scenery, clips[i])->AddComponent<SoundComponent>();
            sounds[i]->SetSound(AssetRef<SoundAsset>(String("Orchard/")+clips[i]+".wav"));
            sounds[i]->SetVolume(.35f);
        }
    }

    template<class T>
    Ref<T> WidgetAt(const String& name, float x, float y, float width, float height)
    {
        auto w = mmake<T>();
        interface.push_back(w);
        root.Lock()->AddChild(w);
        w->SetName(name);
        w->SetLayer("Overlay");
        w->SetDrawingDepth((float)++depth);
        Place(w, x, y, width, height);
        return w;
    }

    Ref<Image> Picture(const String& name, float x, float y, float w, float h)
    {
        auto image = WidgetAt<Image>(name, x, y, w, h);
        image->SetImageName(Path(name));
        return image;
    }

    Ref<Label> Caption(const WString& text, float x, float y, int size, Color4 color = Color4::White())
    {
        auto label = WidgetAt<Label>("Caption", x,y,510,60);
        label->SetFontAsset(AssetRef<VectorFontAsset>("Orchard/RussoOne-Regular.ttf"));
        label->SetHeight(size);
        label->SetHorAlign(HorAlign::Middle);
        label->SetVerAlign(VerAlign::Middle);
        label->SetHorOverflow(Label::HorOverflow::None);
        label->SetVerOverflow(Label::VerOverflow::None);
        label->SetColor(color);
        label->SetText(text);
        return label;
    }

    void Hud()
    {
        const Color4 ink(46, 33, 72);
        Picture("Value", -166, 430, 158,62);
        Picture("Token", -216, 433, 55,56);
        money = Caption(L"0", -141, 434, 26);
        Picture("Value", 166,430,158,62);
        Picture("Basket", 116,433,56,54);
        bag = Caption(L"0/12",191,434,22);
        Picture("Ribbon", 0,363,408,53);
        hint = Caption(L"",0,367,16);
        bubble = Picture("Quip",-128,307,201,53);
        quip = Caption(L"", -128,316,14, ink);
        joystick = Picture("Joystick",0,0,120,120);
        thumb = Picture("Thumb",0,0,60,60);

        const wchar_t* names[] = {L"ГРЯДКА",L"РОБОТ",L"КОМБАЙН"};
        for (int i=0; i<3; ++i)
        {
            auto& up = upgrades[i];
            float x = 171.f*(i-1);
            up.button = WidgetAt<Button>(String("Upgrade ")+(String)i,x,-397,158,131);
            int face = 0;
            for (auto state : {"Save", "Buy", "Max"})
                up.faces[face++] = up.button->AddLayer(state, mmake<Sprite>(Path(String(state)+(String)i)));
            up.button->onClick = [this, i] { model.GetProperty("buy").Invoke<void,int>(model, i); };
            Caption(names[i], x,-396,17, ink);
            up.price = Caption(L"", x+13,-430,20);
        }

        for (auto& w : interface) w->SetEnabled(false);
        for (int i=0;i<4;++i)
            chant[i] = Picture(String("Chant")+(String)i,0,-315,480,122);
        dialog.push_back(Picture("Dialog", 0, 10, 460,315));
        dialog.push_back(Picture("Token",0,102,84,86));
        dialog.push_back(Caption(L"Ферма запущена!",0,36,29,ink));
        result = Caption(L"",0,-9,18,ink);
        dialog.push_back(result);
        more = WidgetAt<Button>("Continue",0,-76,280,69);
        more->AddLayer("action", mmake<Sprite>(Path("Action")));
        more->onClick = [this] { model.SetProperty("_won", false); };
        dialog.push_back(more);
        dialog.push_back(Caption(L"Продолжить",0,-72,23,ink));
    }

    void Tap()
    {
        auto pixels = (Vec2F)o2Application.GetContentSize();
        auto camera = DynamicCast<CameraActor>(o2Scene.FindActor("Orchard Camera"))->GetRenderCamera();
        auto inverse = (camera.GetProjectionMatrix(pixels)*camera.GetViewMatrix3D()).Inverted();
        float scale = Math::Min(pixels.x/540.f, pixels.y/960.f);
        Vec3F ndc(2*origin.x*scale/pixels.x, 2*origin.y*scale/pixels.y, .5f);
        auto ray = inverse.TransformPoint(ndc)-camera.GetPosition();
        auto hit = camera.GetPosition() + ray*((35-camera.GetPosition().z)/ray.z);
        model.GetProperty("walkTo").Invoke<void,float,float>(model,hit.x,hit.y);
    }

    void ReadInput()
    {
        Vec2F direction;
        bool down = false;
        for (const auto& cursor : o2Input.GetCursors())
        {
            if (!cursor.isPressed) continue;
            auto size = o2Application.GetContentSize();
            float scale = Math::Min(size.x/540.f, size.y/960.f);
            if (scale <= 0) break;
            auto p = cursor.position/scale;
            down = true;
            if (!pressed)
            {
                origin = p;
                dragged = false;
                steering = p.y > -323 && !model.GetProperty("_won").ToBool();
            }
            if (steering)
            {
                auto delta = p-origin;
                float length = delta.Length();
                dragged |= length > 7;
                if (dragged) direction = delta/Math::Max(54.f, length);
                Place(joystick, origin.x, origin.y, 120,120);
                Place(thumb, origin.x+direction.x*39, origin.y+direction.y*39, 60,60);
            }
            break;
        }
        if (!down && steering && !dragged) Tap();
        // A whole click can land in one input batch before o2 dispatches a press.
        if (!down && !pressed)
        {
            for (auto& cursor : o2Input.GetReleasedCursors())
            {
                if (!cursor.isPressed || cursor.pressedTime > 0) continue;
                auto size = o2Application.GetContentSize();
                float scale = Math::Min(size.x/540.f, size.y/960.f);
                if (scale <= 0) break;
                origin = cursor.position/scale;
                if (model.GetProperty("_won").ToBool())
                {
                    if (more->IsUnderPoint(origin)) more->onClick();
                }
                else if (origin.y > -323) Tap();
                else
                    for (auto& upgrade : upgrades)
                        if (upgrade.button->IsUnderPoint(origin)) upgrade.button->onClick();
                break;
            }
        }
        pressed = down;
        steering &= down;
        joystick->SetEnabled(steering && dragged);
        thumb->SetEnabled(steering && dragged);
        if (!down)
        {
            auto held = [](int key, int arrow) { return int(o2Input.IsKeyDown(key) || o2Input.IsKeyDown(arrow)); };
            direction = Vec2F(held(VK_D,VK_RIGHT)-held(VK_A,VK_LEFT), held(VK_W,VK_UP)-held(VK_S,VK_DOWN));
        }
        model.SetProperty("_x",direction.x);
        model.SetProperty("_y",direction.y);
    }

    void UpdateHud()
    {
        for (int i=0; i<4; ++i)
            chant[i]->SetEnabled(opening && beats>0 && (time<1.64f ? i==beats-1 : i==3) && time<2.05f);
        int sales = (int)Number(model,"_sales");
        int reply = sales ? 1+(sales-1)/24 : 0;
        if (!opening && reply!=lastQuip)
        {
            static const wchar_t* lines[] = { L"МОЗГИ ЕСТЬ?", L"ОЙ, Я ДУМАЮ!", L"ДВА НА ВЫНОС!",
                L"МНЕ БЕЗ МЫСЛЕЙ!", L"ГДЕ МОЙ САХУР?", L"ВСПОМНИЛ ПАРОЛЬ!" };
            quip->SetText(lines[reply%6]);
            lastQuip = reply;
            replyUntil = time+2.05f;
        }
        bool speaking = time<replyUntil && !model.GetProperty("_won").ToBool();
        bubble->SetEnabled(speaking);
        quip->SetEnabled(speaking);
        const int balance = (int)Number(model, "_money");
        money->SetText((WString)balance);
        int count = model.GetProperty("_team").GetElement(0).GetProperty("load").GetLength();
        bag->SetText((WString)count + L"/12");
        bag->SetColor(count == 12 ? Color4(255,220,64) : Color4::White());
        hint->SetText((WString)model.GetProperty("_hint").ToString());
        bool won = model.GetProperty("_won").ToBool();
        for (auto& widget : dialog) widget->SetEnabled(won);
        if (won) result->SetText(L"Продано мозгов: " + (WString)(int)Number(model,"_sales"));
        auto costs = model.GetProperty("_costs");
        if (!costs.IsArray()) return;
        for (int i=0; i<3; ++i)
        {
            auto& up = upgrades[i];
            int cost = (int)costs.GetElement(i).ToNumber();
            int state = !cost ? 2 : balance >= cost ? 1 : 0;
            for (int k=0; k<3; ++k) up.faces[k]->SetEnabled(k == state);
            up.price->SetText(cost ? (WString)cost : WString(L"МАКС"));
            Place(up.price,171.f*(i-1)+(cost ? 14 : 0),-430,120,42);
        }
    }

    void Animate()
    {
        auto team = model.GetProperty("_team");
        const auto eye = camera->transform->GetPosition();
        const auto player = Position(team.GetElement(0),0);
        lighting->observer->SetValue(Vec2F(eye.y,eye.z));
        lighting->player->SetValue(Vec2F(player.x,player.y));
        auto queue = model.GetProperty("_customers");
        auto harvest = model.GetProperty("_crops");
        auto beds = model.GetProperty("_open");
        for (int i=0; i<4; ++i)
        {
            plots[i]->SetEnabled(beds.GetElement(i).ToBool());
            patches[i]->SetEnabled(!plots[i]->IsEnabled());
            if (plots[i]->IsEnabled() && !varieties[i])
            {
                varieties[i] = (int)Number(harvest.GetElement(i*12), "value");
                for (int j=i*12; j<(i+1)*12; ++j)
                    plants[j] = Mesh(plots[i], varieties[i] == 5 ? "Lilac" : "Honey", Position(harvest.GetElement(j),40));
            }
            auto client = queue.GetElement(i);
            float x = Number(client, "x");
            float bob = std::sin(time*6+i*2);
            clients[i]->transform->SetPosition(Vec3F(x,646,3+std::abs(bob)*3));
            clients[i]->transform->SetEulerAngles(Vec3F(-.29f,0,(x <= -63 || x > 350 ? -1.34f : -.19f) + bob*.07f));

            auto unit = team.GetElement(i);
            bool active = unit.GetProperty("active").ToBool();
            crew[i]->SetEnabled(active);
            if (!active) continue;
            float walk = Number(unit,"speed") > 2 ? std::sin(Number(unit,"stride")) : 0;
            float lift = i == 3 ? 0 : 4*std::abs(walk)+2*std::sin(time*4+i);
            crew[i]->transform->SetPosition(Position(unit, i==0 ? 3.8f : 9.f));
            crew[i]->transform->SetAngle(Number(unit,"facing"));
            if (i == 0)
                PoseSahur(walk,Number(unit,"stride"),Number(unit,"speed")>2);
            else
            {
                bodies[i]->transform->SetPosition(Vec3F(0,0,lift));
                bodies[i]->transform->SetEulerAngles(Vec3F(i==3 ? 0.f : -.21f,.06f*walk,0));
            }
            if (i == 3) rotor->transform->SetEulerAngles(Vec3F(-time*7,0,0));
            auto load = unit.GetProperty("load");
            for (int k=0; k<(int)packs[i].size(); ++k)
            {
                int value = k<load.GetLength() ? (int)load.GetElement(k).ToNumber() : 0;
                if (!value && !packs[i][k].value) continue;
                int cols = i == 3 ? 3 : i == 0 ? 2 : 1;
                Vec3F offset((k%cols-(cols-1)*.5f)*33, i==0 ? 82 : 44,
                             (i==3 ? 108 : 64)+27*(k/cols)+lift);
                SetCargo(packs[i][k],crew[i],value,offset,.54f);
            }
        }
        for (int i=0; i<48; ++i)
        {
            if (!plots[i/12]->IsEnabled()) continue;
            float left = Number(harvest.GetElement(i),"ready")-time;
            float size = left<=0 ? 1.f : Math::Clamp(1.f-left/5.2f,.06f,.88f);
            if (std::abs(plants[i]->transform->GetScale().x-size) > .002f) Scale(plants[i],size);
        }
        auto stock = model.GetProperty("_stock");
        for (int j=0; j<24; ++j)
        {
            int value = j<stock.GetLength() ? (int)stock.GetElement(j).ToNumber() : 0;
            if (shelf[j].value != value)
                SetCargo(shelf[j],yard,value,Vec3F(-105+(j%6)*42,-30+(j/6%2)*35,104+j/12*28),.58f);
        }
        auto dest = model.GetProperty("_destination");
        marker->SetEnabled(dest.IsObject());
        if (dest.IsObject()) marker->transform->SetPosition(Position(dest,47));
        bool sell = model.GetProperty("_showDrop").ToBool();
        bool intro = Number(model,"_picked")==0;
        guide->SetEnabled(!opening && (sell || intro));
        guide->transform->SetPosition(Vec3F(sell?-60:-189,sell?326:-12, (sell?64:150)+std::sin(time*5)*15));
        guide->transform->SetEulerAngles(Vec3F(.65f,0,0));
        Scale(guide,1.5f);
    }

    void Effects(float dt)
    {
        auto events = model.GetProperty("_events");
        for (int i=0; i<events.GetLength(); ++i)
        {
            auto event = events.GetElement(i);
            int kind = (int)Number(event, "kind");
            if (kind == 2) sounds[2]->Play();
            if (kind == 3 && time > lastCash+.26f)
            {
                lastCash = time;
                sounds[1]->Play();
            }
            if (!kind && !Number(event,"id")) sounds[0]->Play();
            for (int j=0; j<(kind==2 ? 14 : 1); ++j)
            {
                auto& fx = effects[nextEffect++%effects.size()];
                fx.kind = kind;
                fx.age = 0;
                fx.start = Position(event,kind==0 ? 55 : 130);
                fx.duration = kind >= 2 ? .6f : .22f;
                if (!kind)
                    fx.end = Position(model.GetProperty("_team").GetElement((int)Number(event,"id")),132);
                if (kind == 1) fx.end = Vec3F(-60,430,120);
                if (kind == 2) fx.end = Vec3F(300*std::cos(j*2.4f),-100+300*std::sin(j*2.4f),50);
                if (kind == 3) fx.end = Vec3F(-350,900,265);
                SetCargo(fx.object, particles, kind >= 2 ? 1 : (int)Number(event,"value"), fx.start, .75f);
            }
        }
        if (events.GetLength()) model.SetProperty("_events", ScriptValue::EmptyArray());
        for (auto& fx : effects)
        {
            auto a = fx.object.node;
            if (!a || !a->IsEnabled()) continue;
            fx.age += dt;
            float t = fx.age/fx.duration;
            if (t >= 1) { a->SetEnabled(false); continue; }
            auto p = fx.start*(1-t)+fx.end*t;
            p.z += (fx.kind == 2 ? 285.f : 90.f)*4*t*(1-t);
            a->transform->SetPosition(p);
            a->transform->SetEulerAngles(Vec3F(.6f,t*6.28f,0));
            Scale(a,fx.kind >= 2 ? 1.1f : .65f);
        }
    }
};

void OrchardView::OnStart()
{
    if (Integration::IsHeadless()) return;
    auto display = std::make_shared<OrchardDisplay>();
    display->root = GetActor();
    display->model = GetActor()->GetComponent<ScriptableComponent>()->GetInstance();
    display->World();
    display->Hud();
    mDisplay = display;
}

void OrchardView::OnUpdate(float dt)
{
    if (!mDisplay) return;
    mDisplay->time = Number(mDisplay->model,"_time");
    mDisplay->FrameCamera();
    mDisplay->ReadInput();
    mDisplay->Animate();
    mDisplay->Effects(dt);
    mDisplay->UpdateHud();
}
// --- META ---

DECLARE_CLASS(OrchardView, OrchardView);
// --- END META ---
