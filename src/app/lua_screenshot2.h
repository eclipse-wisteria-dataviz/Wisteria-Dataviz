///////////////////////////////////////////////////////////////////////////////
// Name:        lua_screenshot2.h
// Author:      Blake Madden
// Copyright:   (c) 2005-2026 Blake Madden
// License:     3-Clause BSD license
// SPDX-License-Identifier: BSD-3-Clause
///////////////////////////////////////////////////////////////////////////////

#ifndef WISTERIA_LUA_SCREENSHOT2_H
#define WISTERIA_LUA_SCREENSHOT2_H

#include "../lua-scripting/lua.hpp"
#include "wisteriaview.h"
#include <functional>
#include <optional>
#include <wx/wx.h>

// NOLINTBEGIN(readability-identifier-length)
// NOLINTBEGIN(readability-implicit-bool-conversion)
// cppcheck-suppress-begin functionConst

/// @private
/// @brief How to crop a screenshot of a project.
/// @note These values must match @c ProjectScreenshotCropMode in
///     @c res/scripting/wisteria-constants.lua.
enum class ProjectScreenshotCropMode
    {
    NoCrop,
    CropToSidebarBottom,
    CropToSidebarSelectedItem
    };

/// @private
namespace LuaScripting
    {
    /// @brief Helpers for the @c Screenshot2 library.
    class ProjectScreenshot final
        {
      public:
        /// @returns The active project's view, or @c nullptr if no project is open.
        [[nodiscard]]
        static WisteriaView* GetActiveView();

        /// @brief Reads a sidebar item argument, which is either a 1-based index
        ///     or the item's label.
        /// @param L The Lua state.
        /// @param arg The argument's position on the stack.
        /// @param view The project's view.
        /// @param section The sidebar section that the item is in.
        /// @returns The item's (0-based) index in the section,
        ///     or @c std::nullopt if not found.
        [[nodiscard]]
        static std::optional<size_t> GetItemIndex(lua_State* L, int arg, const WisteriaView& view,
                                                  WisteriaView::SidebarSection section);

        /// @brief Selects an item in the active project's sidebar.
        /// @param L The Lua state, where argument 1 is the item.
        /// @param section The sidebar section that the item is in.
        /// @param functionName The Lua function's name (to display if an error occurs).
        /// @returns The number of return values pushed onto the stack.
        static int SelectItem(lua_State* L, WisteriaView::SidebarSection section,
                              const wxString& functionName);

        /// @brief Selects an item in the active project's sidebar, opens its editor,
        ///     and saves a screenshot of it.
        /// @param L The Lua state, where argument 1 is the file path and 2 is the item.
        /// @param section The sidebar section that the item is in.
        /// @param commandId The command that opens the editor.
        /// @param functionName The Lua function's name (to display if an error occurs).
        /// @returns The number of return values pushed onto the stack.
        static int SnapEditorOfItem(lua_State* L, WisteriaView::SidebarSection section,
                                    wxWindowID commandId, const wxString& functionName);

        /// @brief Sends a command to the active project (or the main frame if the project
        ///     doesn't handle it).
        /// @param commandId The command's ID.
        /// @returns @c true if the command was handled.
        static bool SendCommand(wxWindowID commandId);

        /// @brief Runs a function that shows a modal dialog, saves a screenshot
        ///     of that dialog, and then cancels it.
        /// @param filePath The path to save the screenshot to.
        /// @param showDialog The function that shows the dialog.
        /// @returns @c true if a dialog was shown and its screenshot was saved.
        static bool CaptureModalDialog(const wxString& filePath,
                                       const std::function<void()>& showDialog);

      private:
        /// @brief Called from the modal dialog's event loop to take the screenshot.
        static void OnModalDialogShown();

        inline static wxString m_captureFilePath;
        inline static bool m_isCapturing{ false };
        inline static bool m_captureSaved{ false };
        };

    // quneiform-suppress-begin
    // clang-format off
    // NOTE: these must all be single-line for the build script to properly create the API files from these.
    int /*boolean*/ OpenProject(lua_State* L /*string filePath*/); // Opens a project.
    int CloseProject(lua_State* L); // Closes the active project without saving it.
    int /*boolean*/ SelectPage(lua_State* L /*number pageIndex*/); // Selects a page (by 1-based index or name) in the sidebar.
    int /*boolean*/ SelectGraph(lua_State* L /*number graphIndex*/); // Selects a graph (by 1-based index or name) in the sidebar.
    int /*boolean*/ SelectAnalysis(lua_State* L /*number analysisIndex*/); // Selects an analysis (by 1-based index or name) in the sidebar.
    int /*boolean*/ SelectDataset(lua_State* L /*number datasetIndex*/); // Selects a dataset (by 1-based index or name) in the sidebar.
    int /*boolean*/ SelectConstants(lua_State* L); // Selects the constants in the sidebar.
    int /*boolean*/ SnapScreenshotOfActiveProject(lua_State* L /*string filePath, ProjectScreenshotCropMode cropMode*/); // Saves a screenshot of the active project.
    int /*boolean*/ SnapEditorOfPageItem(lua_State* L /*string filePath, number pageIndex, number row, number column*/); // Saves a screenshot of the editor of an item on a page.
    int /*boolean*/ SnapEditorOfPage(lua_State* L /*string filePath, number pageIndex*/); // Saves a screenshot of a page's editor.
    int /*boolean*/ SnapEditorOfGraph(lua_State* L /*string filePath, number graphIndex*/); // Saves a screenshot of the editor of a graph from the Graphs section.
    int /*boolean*/ SnapEditorOfAnalysis(lua_State* L /*string filePath, number analysisIndex*/); // Saves a screenshot of an analysis's editor.
    int /*boolean*/ SnapEditorOfDataset(lua_State* L /*string filePath, number datasetIndex*/); // Saves a screenshot of a dataset's editor.
    int /*boolean*/ SnapDialog(lua_State* L /*string filePath, string commandName*/); // Saves a screenshot of the dialog shown by a command (e.g., "ID_NEW_BARCHART").
    // clang-format on
    // quneiform-suppress-end

    // NOLINTNEXTLINE(cppcoreguidelines-avoid-c-arrays,hicpp-avoid-c-arrays,modernize-avoid-c-arrays)
    static const luaL_Reg ScreenshotLib2[] = { { "OpenProject", OpenProject },
                                               { "CloseProject", CloseProject },
                                               { "SelectPage", SelectPage },
                                               { "SelectGraph", SelectGraph },
                                               { "SelectAnalysis", SelectAnalysis },
                                               { "SelectDataset", SelectDataset },
                                               { "SelectConstants", SelectConstants },
                                               { "SnapScreenshotOfActiveProject",
                                                 SnapScreenshotOfActiveProject },
                                               { "SnapEditorOfPageItem", SnapEditorOfPageItem },
                                               { "SnapEditorOfPage", SnapEditorOfPage },
                                               { "SnapEditorOfGraph", SnapEditorOfGraph },
                                               { "SnapEditorOfAnalysis", SnapEditorOfAnalysis },
                                               { "SnapEditorOfDataset", SnapEditorOfDataset },
                                               { "SnapDialog", SnapDialog },
                                               { nullptr, nullptr } };
    } // namespace LuaScripting

// cppcheck-suppress-end functionConst
// NOLINTEND(readability-implicit-bool-conversion)
// NOLINTEND(readability-identifier-length)

#endif // WISTERIA_LUA_SCREENSHOT2_H
