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

#ifndef __FRAME_STATE_HPP_INCLUDED__
#define __FRAME_STATE_HPP_INCLUDED__

#include "irrlicht.h"

struct GUIData;

// Read-only snapshot of frame state exposed to the GUI layer.
// Allows incremental decoupling of GUIMain from mutable SimulationModel internals.
struct FrameState
{
    const GUIData* guiData;
    irr::f32 frameDeltaTime;
    bool paused;
    bool radarOn;
    bool isSecondary;

    FrameState()
        : guiData(nullptr),
          frameDeltaTime(0.0f),
          paused(false),
          radarOn(true),
          isSecondary(false)
    {
    }
};

#endif // __FRAME_STATE_HPP_INCLUDED__
