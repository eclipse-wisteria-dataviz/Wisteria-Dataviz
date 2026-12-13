///////////////////////////////////////////////////////////////////////////////
// Name:        wisteria_lua_interpreter.cpp
// Author:      Blake Madden
// Copyright:   (c) 2005-2026 Blake Madden
// License:     3-Clause BSD license
// SPDX-License-Identifier: BSD-3-Clause
///////////////////////////////////////////////////////////////////////////////

#include "wisteria_lua_interpreter.h"
#include "lua_application.h"
#include "lua_screenshot2.h"

// NOLINTBEGIN(readability-identifier-length)

//------------------------------------------------------
void WisteriaLuaInterpreter::RegisterLibraries(lua_State* L)
    {
    // NOLINTBEGIN(readability-math-missing-parentheses,cppcoreguidelines-pro-bounds-array-to-pointer-decay,hicpp-no-array-decay)
    luaL_newlib(L, LuaScripting::ApplicationLib);
    lua_setglobal(L, "Application");
    luaL_newlib(L, LuaScripting::ScreenshotLib2);
    lua_setglobal(L, "Screenshot2");
    // NOLINTEND(readability-math-missing-parentheses,cppcoreguidelines-pro-bounds-array-to-pointer-decay,hicpp-no-array-decay)
    }

// NOLINTEND(readability-identifier-length)
