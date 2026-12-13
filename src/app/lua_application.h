///////////////////////////////////////////////////////////////////////////////
// Name:        lua_application.h
// Author:      Blake Madden
// Copyright:   (c) 2005-2026 Blake Madden
// License:     3-Clause BSD license
// SPDX-License-Identifier: BSD-3-Clause
///////////////////////////////////////////////////////////////////////////////

#ifndef WISTERIA_LUA_APPLICATION_H
#define WISTERIA_LUA_APPLICATION_H

#include "../lua-scripting/lua.hpp"

// NOLINTBEGIN(readability-identifier-length)
// NOLINTBEGIN(readability-implicit-bool-conversion)
// cppcheck-suppress-begin functionConst

namespace LuaScripting
    {
    // quneiform-suppress-begin
    // clang-format off
    // NOTE: these must all be single-line for the build script to properly create the API files from these.
    int /*string*/ GetLuaConstantsPath(lua_State* L); // Returns the path of the file containing the Lua data types used by the program.
    // clang-format on
    // quneiform-suppress-end

    // NOLINTNEXTLINE(cppcoreguidelines-avoid-c-arrays,hicpp-avoid-c-arrays,modernize-avoid-c-arrays)
    static const luaL_Reg ApplicationLib[] = { { "GetLuaConstantsPath", GetLuaConstantsPath },
                                               { nullptr, nullptr } };
    } // namespace LuaScripting

// cppcheck-suppress-end functionConst
// NOLINTEND(readability-implicit-bool-conversion)
// NOLINTEND(readability-identifier-length)

#endif // WISTERIA_LUA_APPLICATION_H
