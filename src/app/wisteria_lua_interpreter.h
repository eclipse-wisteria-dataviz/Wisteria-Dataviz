///////////////////////////////////////////////////////////////////////////////
// Name:        wisteria_lua_interpreter.h
// Author:      Blake Madden
// Copyright:   (c) 2005-2026 Blake Madden
// License:     3-Clause BSD license
// SPDX-License-Identifier: BSD-3-Clause
///////////////////////////////////////////////////////////////////////////////

#ifndef WISTERIA_LUA_INTERPRETER_H
#define WISTERIA_LUA_INTERPRETER_H

#include "../lua-scripting/lua_interface.h"

/// @brief Lua interpreter with the application's libraries.
class WisteriaLuaInterpreter final : public Wisteria::UI::LuaInterpreter
    {
  protected:
    /// @brief Registers the application's libraries.
    /// @param L The Lua state.
    // NOLINTNEXTLINE(readability-identifier-length)
    void RegisterLibraries(lua_State* L) final;
    };

#endif // WISTERIA_LUA_INTERPRETER_H
