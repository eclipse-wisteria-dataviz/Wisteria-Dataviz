///////////////////////////////////////////////////////////////////////////////
// Name:        lua_application.cpp
// Author:      Blake Madden
// Copyright:   (c) 2005-2026 Blake Madden
// License:     3-Clause BSD license
// SPDX-License-Identifier: BSD-3-Clause
///////////////////////////////////////////////////////////////////////////////

#include "lua_application.h"
#include "wisteriaapp.h"

// NOLINTBEGIN(readability-identifier-length)

namespace LuaScripting
    {
    //-------------------------------------------------------------
    int GetLuaConstantsPath(lua_State* L)
        {
        lua_pushstring(L, wxGetApp().FindResourceFile(L"wisteria-constants.lua").utf8_str());
        return 1;
        }
    } // namespace LuaScripting

// NOLINTEND(readability-identifier-length)
