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

#include "../IniFile.hpp"
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <string>

namespace IniFile { irr::ILogger* irrlichtLogger = 0; }

static int g_failures = 0;

static void check(bool cond, const char* msg)
{
    if (!cond) {
        std::cerr << "FAIL: " << msg << "\n";
        g_failures++;
    }
}

int main()
{
    check(IniFile::enumerate1("Ship", 3) == "Ship(3)", "enumerate1");
    check(IniFile::enumerate2("SpeedN", 2, -4) == "SpeedN(2,-4)", "enumerate2");

    const std::string tmpPath = "bc_test_tmp.ini";
    {
        std::ofstream out(tmpPath.c_str(), std::ios::binary | std::ios::trunc);
        check(out.is_open(), "create temp ini");
        out << "Name=\"TestShip\"\n";
        out << "Count=42\n";
        out << "Offset=-7\n";
        out << "Speed=12.5\n";
    }

    check(IniFile::iniFileToString(tmpPath, "Name") == "TestShip", "iniFileToString quoted");
    check(IniFile::iniFileToString(tmpPath, "Missing", "fallback") == "fallback", "iniFileToString default");
    check(IniFile::iniFileTou32(tmpPath, "Count") == 42u, "iniFileTou32");
    check(IniFile::iniFileTos32(tmpPath, "Offset") == -7, "iniFileTos32");
    check(std::fabs(IniFile::iniFileTof32(tmpPath, "Speed") - 12.5f) < 1e-4f, "iniFileTof32");

    check(IniFile::setIniValue(tmpPath, "Count", "99"), "setIniValue existing");
    check(IniFile::iniFileTou32(tmpPath, "Count") == 99u, "verify updated Count");

    std::remove(tmpPath.c_str());

    if (g_failures > 0) {
        std::cerr << "test_ini: " << g_failures << " failure(s)\n";
        return 1;
    }
    std::cout << "test_ini: OK\n";
    return 0;
}
