#include "o2/stdafx.h"
#include "ScenarioPlayer.h"

#include "Camera/SlowMotion.h"
#include "Debug/PerfMeter.h"
#include "o2/Application/Input.h"
#include "o2/Render/Render.h"
#include "o2/Scene/Scene.h"
#include "o2/Scripts/ScriptEngine.h"
#include "o2/Utils/Bitmap/Bitmap.h"
#include "o2/Utils/Debug/Debug.h"
#if defined(O2_PROFILER_ENABLED)
#include "o2/Utils/Debug/Profiling/ProfilerOverlay.h"
#endif
#include "o2/Utils/FileSystem/FileSystem.h"

#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <memory>
#include <string>
#include <thread>
#include <vector>

namespace ScenarioPlayer
{
    namespace
    {
        std::atomic<int> savingSnaps{ 0 }; // Frames being written by their threads

        std::vector<std::string> lines;
        size_t next = 0;
        float  waitLeft = 0.0f;
        int    framesLeft = 0;
        bool   active = false;
        bool   pressed = false;
        Vec2F  cursor;
        int    tapRelease = 0; // Frames till a tap lets go

        // The cursor at the middle of the actor under the path: its world rect against the one of the outermost actor
        // above it, which spans the screen (the camera of the HUD)
        bool WidgetPoint(const std::string& path, Vec2F& point, Vec2F shift = Vec2F())
        {
            // The first name of the path is found at any depth, the rest under it
            size_t slash = path.find('/');
            String rootName = String(path.substr(0, slash).c_str());
            Ref<Actor> root;
            for (auto& top : o2Scene.GetRootActors())
            {
                root = top->GetName() == rootName ? top : top->FindChild(rootName);
                if (root)
                    break;
            }

            Ref<Actor> actor = root && slash != std::string::npos ? root->GetChild(String(path.substr(slash + 1).c_str())) : root;
            if (!actor || !root)
                return false;

            // The screen is the outermost of the actors above: the HUD itself keeps to the safe area
            RectF rect = actor->transform->GetWorldRect();
            Ref<Actor> screenActor = root;
            while (auto up = screenActor->GetParent().Lock())
                screenActor = up;

            RectF frame = screenActor->transform->GetWorldRect();
            if (frame.Width() < 1.0f || frame.Height() < 1.0f)
                return false;

            Vec2F screen = (Vec2F)o2Render.GetResolution();
            Vec2F at = rect.Center() + Vec2F(rect.Width()*shift.x, rect.Height()*shift.y);
            point = Vec2F((at.x - frame.Center().x)/frame.Width()*screen.x,
                          (at.y - frame.Center().y)/frame.Height()*screen.y);
            return true;
        }
    }

    // On Android there is no environment to set: the host pushes the scenario into the app's own external files
    // folder, /sdcard/Android/data/<package>/files/cc_scenario.txt; it is taken away once read, so it plays once
    std::string FindScenario()
    {
        const char* path = getenv("CC_SCENARIO");
        if (path && *path)
            return path;

#if defined(PLATFORM_ANDROID) || defined(__ANDROID__)
        std::ifstream cmdline("/proc/self/cmdline");
        std::string package;
        std::getline(cmdline, package, '\0');
        if (!package.empty())
        {
            std::string candidate = "/sdcard/Android/data/" + package + "/files/cc_scenario.txt";
            std::ifstream probe(candidate);
            if (probe.good())
                return candidate;
        }
#elif defined(PLATFORM_IOS)
        // devicectl copies it into the app's Documents
        const char* home = getenv("HOME");
        if (home && *home)
        {
            std::string candidate = std::string(home) + "/Documents/cc_scenario.txt";
            std::ifstream probe(candidate);
            if (probe.good())
                return candidate;
        }
#endif
        return std::string();
    }

    bool Start()
    {
        std::string found = FindScenario();
        if (found.empty())
            return false;

        const char* path = found.c_str();
        std::ifstream file(path);
        std::string line;
        while (std::getline(file, line))
        {
            // "env NAME VALUE": the environment of the run, for a phone that has none to set (CC_FRESH)
            std::istringstream words(line);
            std::string command, name, value;
            words >> command;
            if (command == "env" && words >> name)
            {
                words >> value;
                setenv(name.c_str(), value.empty() ? "1" : value.c_str(), 1);
                continue;
            }

            lines.push_back(line);
        }

        active = !lines.empty();
        PerfMeter::SetEnabled(active);
        o2Debug.Log(String("CC_SCENARIO ") + path + ", lines " + String((int)lines.size()));
#if defined(PLATFORM_ANDROID) || defined(__ANDROID__) || defined(PLATFORM_IOS)
        std::remove(path);
#endif
        return active;
    }

    void Update(float dt)
    {
        if (!active)
            return;

        if (tapRelease > 0 && --tapRelease == 0)
        {
            o2Input.OnCursorReleased(0);
            pressed = false;
        }

        if (framesLeft > 0)
        {
            framesLeft--;
            return;
        }

        // Waits go by the real time: the pause and the shows slow the game down
        if (waitLeft > 0.0f)
        {
            waitLeft -= SlowMotion::GetRealDelta();
            return;
        }

        while (next < lines.size() && waitLeft <= 0.0f && framesLeft == 0)
        {
            std::istringstream words(lines[next++]);
            std::string command;
            words >> command;
            if (command.empty() || command[0] == '#')
                continue;

            if (command == "level")
            {
                int level = 1;
                words >> level;
                o2Scripts.Eval(String("GameFlow.instance.GoToLevel(") + String(level) + ")");
            }
            else if (command == "js")
            {
                std::string code;
                std::getline(words, code);
                o2Scripts.Eval(String("var flow = GameFlow.instance; ") + String(code.c_str()));
            }
            else if (command == "wait")
                words >> waitLeft;
            else if (command == "enable")
            {
                // "enable 0 castle": switches an actor of the scene by its path, to measure what it costs
                int on = 1;
                std::string path;
                words >> on;
                std::getline(words, path);
                path.erase(0, path.find_first_not_of(' '));
                if (auto actor = o2Scene.FindActor(String(path.c_str())))
                    actor->SetEnabled(on != 0);
                else
                    o2Debug.LogError(String("CC_ENABLE no actor ") + String(path.c_str()));
            }
            else if (command == "census")
            {
                // "census": logs how many actors and components every branch of the scene holds, to see what the
                // updates of the scene walk through
                struct Counts { int actors = 0, enabled = 0, components = 0; };
                Function<void(const Ref<Actor>&, Counts&)> count = [&](const Ref<Actor>& actor, Counts& counts)
                {
                    counts.actors++;
                    counts.enabled += actor->IsEnabledInHierarchy() ? 1 : 0;
                    counts.components += actor->GetComponents().Count();
                    for (auto& child : actor->GetChildren())
                        count(child, counts);
                };

                Counts all;
                for (auto& root : o2Scene.GetRootActors())
                {
                    Vector<Ref<Actor>> branches = root->GetChildren();
                    branches.Insert(root, 0);
                    for (int i = 0; i < branches.Count(); i++)
                    {
                        Counts counts;
                        if (i == 0)
                        {
                            counts.actors = 1;
                            counts.enabled = root->IsEnabledInHierarchy() ? 1 : 0;
                            counts.components = root->GetComponents().Count();
                        }
                        else
                            count(branches[i], counts);

                        all.actors += counts.actors;
                        all.enabled += counts.enabled;
                        all.components += counts.components;
                        if (counts.actors >= 20)
                            o2Debug.Log(String("CC_CENSUS ") + root->GetName() + "/" + branches[i]->GetName() + " actors=" +
                                        String(counts.actors) + " enabled=" + String(counts.enabled) + " components=" +
                                        String(counts.components));
                    }
                }

                o2Debug.Log(String("CC_CENSUS all actors=") + String(all.actors) + " enabled=" + String(all.enabled) +
                            " components=" + String(all.components));
            }
            else if (command == "profiler")
            {
                // "profiler 1": shows the engine's profiler panel, as the long tap in the corner does
                int on = 1;
                words >> on;
#if defined(O2_PROFILER_ENABLED)
                if (auto overlay = ProfilerOverlay::InstancePtr())
                    overlay->SetVisible(on != 0);
#endif
            }
            else if (command == "frames")
                words >> framesLeft;
            else if (command == "press" || command == "move")
            {
                words >> cursor.x >> cursor.y;
                if (command == "press" || !pressed)
                {
                    o2Input.OnCursorPressed(cursor, 0);
                    pressed = true;
                }
                else
                    o2Input.OnCursorMoved(cursor, 0);

                framesLeft = 1;
            }
            else if (command == "fire")
            {
                // A press in the middle of the view: the aim stands a fifth of the half height above the finger,
                // so it lands on the stage the battery frames; a little to either side each time
                Vec2F screen = (Vec2F)o2Render.GetResolution();
                static int shot = 0;
                float side = (float)((shot++ % 5) - 2)*0.06f;
                cursor = Vec2F(screen.x*0.5f*side, -screen.y*0.5f*0.2f);
                o2Input.OnCursorPressed(cursor, 0);
                pressed = true;
                lines.insert(lines.begin() + (long)next, "release");
                framesLeft = 3;
            }
            else if (command == "aimjs")
            {
                // "aimjs CODE": a bot in the script says where to press and for how long - "x y seconds" across the view
                // from its middle, -1..1, y up - or nothing to skip; the finger is lifted after the seconds
                std::string code;
                std::getline(words, code);
                String result = o2Scripts.Eval(String("var flow = GameFlow.instance; ") + String(code.c_str())).ToString();
                std::istringstream values(result.Data());
                float x = 0.0f, y = 0.0f, hold = 0.0f;
                if (values >> x >> y >> hold)
                {
                    Vec2F screen = (Vec2F)o2Render.GetResolution();
                    cursor = Vec2F(screen.x*0.5f*x, screen.y*0.5f*y);
                    o2Input.OnCursorPressed(cursor, 0);
                    pressed = true;
                    lines.insert(lines.begin() + (long)next, "release");
                    waitLeft = Math::Max(hold, 0.05f);
                }
            }
            else if (command == "tap")
            {
                // A finger on the widget under the path, names may have spaces: "hud/menu/list/content/arsenal/row 3/buy"
                // "tap PATH | X Y": off the middle by the shares of the widget's size (-0.5..0.5)
                std::string path;
                std::getline(words, path);
                path.erase(0, path.find_first_not_of(' '));
                Vec2F shift;
                size_t bar = path.find(" | ");
                if (bar != std::string::npos)
                {
                    std::istringstream offsets(path.substr(bar + 3));
                    offsets >> shift.x >> shift.y;
                    path = path.substr(0, bar);
                }

                Vec2F point;
                if (WidgetPoint(path, point, shift))
                {
                    cursor = point;
                    o2Input.OnCursorPressed(cursor, 0);
                    pressed = true;
                    tapRelease = 3;
                    framesLeft = 5;
                    o2Debug.Log(String("CC_TAP ") + String(path.c_str()) + " at " + String(point));
                }
                else
                    o2Debug.LogError(String("CC_TAP no widget ") + String(path.c_str()));
            }
            else if (command == "release")
            {
                o2Input.OnCursorReleased(0);
                pressed = false;
                framesLeft = 1;
            }
            else if (command == "snap")
            {
                // snap <name> [seconds to wait after it, 0.6 by default; 0 - the next frame, for videos]
                std::string name;
                words >> name;
                float after = 0.6f;
                if (!(words >> after))
                    after = 0.6f;

                o2Debug.Log(String("CC_SNAP ") + String(name.c_str()));
                waitLeft = after;

                // Where the host has no screenshot tool of its own (a Mac run with no window to see) the game saves
                // its next frame into CC_SNAP_DIR
                const char* folder = getenv("CC_SNAP_DIR");
                if (folder && *folder)
                {
                    String file = String(folder) + "/" + String(name.c_str()) + ".png";
                    o2FileSystem.FolderCreate(String(folder), true);
                    o2Render.CaptureNextFrame([file](const Ref<Bitmap>& bitmap) {
                        if (!bitmap)
                            return;

                        // A video's frame is written while the next ones play, a few at a time; under a temporary
                        // name, so a run stopped meanwhile leaves no half-written frame
                        while (savingSnaps.load() >= 8)
                            std::this_thread::sleep_for(std::chrono::milliseconds(2));

                        savingSnaps++;
                        std::shared_ptr<Bitmap> copy(new Bitmap(*bitmap));
                        std::thread([copy, file]() {
                            String part = file + ".part";
                            if (copy->Save(part, Bitmap::ImageType::Png))
                                std::rename(part.Data(), file.Data());

                            savingSnaps--;
                        }).detach();
                    });
                }
            }
            else if (command == "log")
            {
                std::string text;
                std::getline(words, text);
                o2Debug.Log(String("CC_LOG") + String(text.c_str()));
            }
        }

        if (next >= lines.size() && waitLeft <= 0.0f && framesLeft == 0)
        {
            o2Debug.Log("CC_SCENARIO_DONE");
            active = false;
        }
    }
}
