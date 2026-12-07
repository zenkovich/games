#include "o2/stdafx.h"
#include "ScenarioPlayer.h"

#include "Camera/SlowMotion.h"
#include "o2/Application/Input.h"
#include "o2/Scripts/ScriptEngine.h"
#include "o2/Utils/Debug/Debug.h"

#include <cstdlib>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

namespace ScenarioPlayer
{
    namespace
    {
        std::vector<std::string> lines;
        size_t next = 0;
        float  waitLeft = 0.0f;
        int    framesLeft = 0;
        bool   active = false;
        bool   pressed = false;
        Vec2F  cursor;
    }

    bool Start()
    {
        const char* path = getenv("CC_SCENARIO");
        if (!path || !*path)
            return false;

        std::ifstream file(path);
        std::string line;
        while (std::getline(file, line))
            lines.push_back(line);

        active = !lines.empty();
        o2Debug.Log(String("CC_SCENARIO ") + path + ", lines " + String((int)lines.size()));
        return active;
    }

    void Update(float dt)
    {
        if (!active)
            return;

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
            else if (command == "release")
            {
                o2Input.OnCursorReleased(0);
                pressed = false;
                framesLeft = 1;
            }
            else if (command == "snap")
            {
                std::string name;
                words >> name;
                o2Debug.Log(String("CC_SNAP ") + String(name.c_str()));
                waitLeft = 0.6f;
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
