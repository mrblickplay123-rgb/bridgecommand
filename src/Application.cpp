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

#include "Application.hpp"

#include <cstring>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

void Application::ensureDpiAwareness()
{
#ifdef _WIN32
    typedef BOOL (WINAPI *SetProcessDPIAwareFunc)();
    HMODULE user32 = GetModuleHandleA("user32.dll");
    if (user32) {
        SetProcessDPIAwareFunc setDpiAware =
            reinterpret_cast<SetProcessDPIAwareFunc>(GetProcAddress(user32, "SetProcessDPIAware"));
        if (setDpiAware) {
            setDpiAware();
        }
    }
#endif
}

ApplicationConfig Application::parseArgs(int argc, const char* const* argv, const std::string& defaultIniPath)
{
    ApplicationConfig config;
    config.iniFilename = defaultIniPath;
    config.overrideIniFromCli = false;

    if (argc > 2 && argv != nullptr && argv[1] != nullptr && argv[2] != nullptr &&
        std::strcmp(argv[1], "-c") == 0) {
        config.iniFilename = std::string(argv[2]);
        config.overrideIniFromCli = true;
    }

    return config;
}
