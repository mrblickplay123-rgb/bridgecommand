/*   Bridge Command 5.0 Ship Simulator
     Copyright (C) 2026 Bridge Command contributors

     This program is free software; you can redistribute it and/or modify
     it under the terms of the GNU General Public License version 2 as
     published by the Free Software Foundation

     This program is distributed in the hope that it will be useful,
     but WITHOUT ANY WARRANTY; without even the implied warranty of
     MERCHANTABILITY Or FITNESS For A PARTICULAR PURPOSE.  See the
     GNU General Public License For more details.

     You should have received a copy of the GNU General Public License along
     with this program; if not, write to the Free Software Foundation, Inc.,
     51 Franklin Street, Fifth Floor, Boston, MA 02110-1301 USA. */

#ifndef __INPUT_COMMAND_HPP_INCLUDED__
#define __INPUT_COMMAND_HPP_INCLUDED__

#include <deque>
#include <cstdint>

// Typed command representation for user input events.
// Provides a stable seam for gradually decoupling MyEventReceiver from direct model mutations.
enum class InputCommandType : uint32_t
{
    None = 0,
    SetPortEngine,
    SetStbdEngine,
    SetRudder,
    SetBowThruster,
    SetSternThruster,
    TogglePause,
    SetAccelerator,
    ToggleRadar,
    ChangeView,
    SoundHorn
};

struct InputCommand
{
    InputCommandType type;
    float value;
    bool flag;

    InputCommand()
        : type(InputCommandType::None), value(0.0f), flag(false)
    {
    }

    explicit InputCommand(InputCommandType t, float v = 0.0f, bool f = false)
        : type(t), value(v), flag(f)
    {
    }
};

class InputCommandQueue
{
public:
    void push(const InputCommand& cmd)
    {
        commands.push_back(cmd);
    }

    bool pop(InputCommand& out)
    {
        if (commands.empty()) {
            return false;
        }
        out = commands.front();
        commands.pop_front();
        return true;
    }

    bool empty() const
    {
        return commands.empty();
    }

    std::size_t size() const
    {
        return commands.size();
    }

    void clear()
    {
        commands.clear();
    }

private:
    std::deque<InputCommand> commands;
};

#endif // __INPUT_COMMAND_HPP_INCLUDED__
