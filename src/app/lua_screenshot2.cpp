///////////////////////////////////////////////////////////////////////////////
// Name:        lua_screenshot2.cpp
// Author:      Blake Madden
// Copyright:   (c) 2005-2026 Blake Madden
// License:     3-Clause BSD license
// SPDX-License-Identifier: BSD-3-Clause
///////////////////////////////////////////////////////////////////////////////

#include "lua_screenshot2.h"
#include "../lua-scripting/lua_debug.h"
#include "../util/screenshot.h"
#include "wisteriaapp.h"
#include <algorithm>
#include <utility>

// NOLINTBEGIN(readability-identifier-length)

namespace LuaScripting
    {
    //-------------------------------------------------------------
    WisteriaView* ProjectScreenshot::GetActiveView()
        {
        wxDocManager* docManager = wxGetApp().GetDocManager();
        if (docManager == nullptr)
            {
            return nullptr;
            }
        wxDocument* doc = docManager->GetCurrentDocument();
        // the script workbench may have the focus, so fall back to the most recently opened project
        if (const auto& docs = docManager->GetDocuments(); doc == nullptr && !docs.empty())
            {
            doc = dynamic_cast<wxDocument*>(*docs.rbegin());
            }
        return (doc != nullptr) ? dynamic_cast<WisteriaView*>(doc->GetFirstView()) : nullptr;
        }

    //-------------------------------------------------------------
    std::optional<size_t>
    ProjectScreenshot::GetItemIndex(lua_State* L, const int arg, const WisteriaView& view,
                                    const WisteriaView::SidebarSection section)
        {
        if (lua_type(L, arg) == LUA_TNUMBER)
            {
            const lua_Integer itemIndex{ lua_tointeger(L, arg) };
            if (itemIndex < 1 || std::cmp_greater(itemIndex, view.GetSidebarItemCount(section)))
                {
                return std::nullopt;
                }
            // make zero indexed
            return static_cast<size_t>(itemIndex - 1);
            }
        if (lua_type(L, arg) == LUA_TSTRING)
            {
            return view.FindSidebarItem(section, wxString{ lua_tostring(L, arg), wxConvUTF8 });
            }
        return std::nullopt;
        }

    //-------------------------------------------------------------
    int ProjectScreenshot::SelectItem(lua_State* L, const WisteriaView::SidebarSection section,
                                      const wxString& functionName)
        {
        if (!VerifyParameterCount(L, 1, functionName))
            {
            return 0;
            }

        auto* view = GetActiveView();
        if (view == nullptr)
            {
            lua_pushboolean(L, 0);
            return 1;
            }

        const auto itemIndex = GetItemIndex(L, 1, *view, section);
        const bool selected =
            itemIndex.has_value() && view->SelectSidebarItem(section, itemIndex.value());
        wxGetApp().Yield();
        lua_pushboolean(L, static_cast<int>(selected));
        return 1;
        }

    //-------------------------------------------------------------
    int ProjectScreenshot::SnapEditorOfItem(lua_State* L,
                                            const WisteriaView::SidebarSection section,
                                            const wxWindowID commandId,
                                            const wxString& functionName)
        {
        if (!VerifyParameterCount(L, 2, functionName))
            {
            return 0;
            }

        const wxString filePath{ luaL_checkstring(L, 1), wxConvUTF8 };

        auto* view = GetActiveView();
        if (view == nullptr)
            {
            lua_pushboolean(L, 0);
            return 1;
            }

        const auto itemIndex = GetItemIndex(L, 2, *view, section);
        if (!itemIndex.has_value() || !view->SelectSidebarItem(section, itemIndex.value()))
            {
            lua_pushboolean(L, 0);
            return 1;
            }
        // a selected item on the page would be edited instead of the page
        if (section == WisteriaView::SidebarSection::Pages)
            {
            view->GetPages().at(itemIndex.value())->ClearSelections();
            }
        wxGetApp().Yield();

        lua_pushboolean(L, static_cast<int>(CaptureModalDialog(filePath, [commandId]()
                                                               { SendCommand(commandId); })));
        return 1;
        }

    //-------------------------------------------------------------
    bool ProjectScreenshot::SendCommand(const wxWindowID commandId)
        {
        wxCommandEvent event{ wxEVT_MENU, commandId };
        if (auto* view = GetActiveView(); view != nullptr && view->GetFrame() != nullptr)
            {
            event.SetEventObject(view->GetFrame());
            if (view->GetFrame()->ProcessWindowEvent(event))
                {
                return true;
                }
            }
        if (auto* mainFrame = wxGetApp().GetMainFrame(); mainFrame != nullptr)
            {
            event.SetEventObject(mainFrame);
            return mainFrame->ProcessWindowEvent(event);
            }
        return false;
        }

    //-------------------------------------------------------------
    bool ProjectScreenshot::CaptureModalDialog(const wxString& filePath,
                                               const std::function<void()>& showDialog)
        {
        m_captureFilePath = filePath;
        m_captureSaved = false;
        m_isCapturing = true;

        // the dialog's event loop processes this after the dialog is shown
        wxTheApp->CallAfter([]() { OnModalDialogShown(); });
        showDialog();

        // if a dialog was never shown, then the queued call won't do anything
        m_isCapturing = false;
        wxGetApp().Yield();
        return m_captureSaved;
        }

    //-------------------------------------------------------------
    void ProjectScreenshot::OnModalDialogShown()
        {
        if (!m_isCapturing)
            {
            return;
            }

        wxDialog* dialog{ nullptr };
        for (auto topWindow = wxTopLevelWindows.rbegin(); topWindow != wxTopLevelWindows.rend();
             ++topWindow)
            {
            auto* topDialog = dynamic_cast<wxDialog*>(*topWindow);
            if (topDialog != nullptr && topDialog->IsModal() && topDialog->IsShown())
                {
                dialog = topDialog;
                break;
                }
            }

        // a nested event loop ran before the dialog was shown, so check again later
        if (dialog == nullptr)
            {
            constexpr unsigned long RETRY_MILLISECONDS{ 50 };
            wxMilliSleep(RETRY_MILLISECONDS);
            wxTheApp->CallAfter([]() { OnModalDialogShown(); });
            return;
            }

        m_isCapturing = false;

        dialog->Raise();
        m_captureSaved = Screenshot::SaveScreenshotOfWindow(m_captureFilePath, dialog);
        dialog->EndModal(wxID_CANCEL);
        }

    //-------------------------------------------------------------
    int OpenProject(lua_State* L)
        {
        if (!VerifyParameterCount(L, 1, __func__))
            {
            return 0;
            }

        const wxString filePath{ luaL_checkstring(L, 1), wxConvUTF8 };
        wxDocManager* docManager = wxGetApp().GetDocManager();
        if (docManager == nullptr)
            {
            lua_pushboolean(L, 0);
            return 1;
            }
        const wxDocument* doc = docManager->CreateDocument(filePath, wxDOC_SILENT);
        wxGetApp().Yield();
        lua_pushboolean(L, static_cast<int>(doc != nullptr));
        return 1;
        }

    //-------------------------------------------------------------
    int CloseProject([[maybe_unused]] lua_State* L)
        {
        if (auto* view = ProjectScreenshot::GetActiveView(); view != nullptr)
            {
            wxDocument* doc = view->GetDocument();
            // discard any changes so that the user isn't prompted to save them
            doc->Modify(false);
            wxGetApp().GetDocManager()->CloseDocument(doc, true);
            }
        wxGetApp().Yield();
        return 0;
        }

    //-------------------------------------------------------------
    int SelectPage(lua_State* L)
        {
        return ProjectScreenshot::SelectItem(L, WisteriaView::SidebarSection::Pages, __func__);
        }

    //-------------------------------------------------------------
    int SelectGraph(lua_State* L)
        {
        return ProjectScreenshot::SelectItem(L, WisteriaView::SidebarSection::Graphs, __func__);
        }

    //-------------------------------------------------------------
    int SelectAnalysis(lua_State* L)
        {
        return ProjectScreenshot::SelectItem(L, WisteriaView::SidebarSection::Analyses, __func__);
        }

    //-------------------------------------------------------------
    int SelectDataset(lua_State* L)
        {
        return ProjectScreenshot::SelectItem(L, WisteriaView::SidebarSection::Datasets, __func__);
        }

    //-------------------------------------------------------------
    int SelectConstants(lua_State* L)
        {
        auto* view = ProjectScreenshot::GetActiveView();
        const bool selected = (view != nullptr) && view->SelectConstants();
        wxGetApp().Yield();
        lua_pushboolean(L, static_cast<int>(selected));
        return 1;
        }

    //-------------------------------------------------------------
    int SnapScreenshotOfActiveProject(lua_State* L)
        {
        if (!VerifyParameterCount(L, 1, __func__))
            {
            return 0;
            }

        const wxString filePath{ luaL_checkstring(L, 1), wxConvUTF8 };

        // a missing or nil crop mode means no cropping
        const lua_Integer cropModeValue{ luaL_optinteger(
            L, 2, static_cast<lua_Integer>(ProjectScreenshotCropMode::NoCrop)) };
        if (cropModeValue < static_cast<lua_Integer>(ProjectScreenshotCropMode::NoCrop) ||
            cropModeValue >
                static_cast<lua_Integer>(ProjectScreenshotCropMode::CropToSidebarSelectedItem))
            {
            DebugPrint(wxString::Format(_(L"Invalid crop mode: %lld"),
                                        static_cast<long long>(cropModeValue)));
            lua_pushboolean(L, 0);
            return 1;
            }
        const auto cropMode = static_cast<ProjectScreenshotCropMode>(cropModeValue);

        auto* view = ProjectScreenshot::GetActiveView();
        if (view == nullptr || view->GetFrame() == nullptr || view->GetSideBar() == nullptr)
            {
            lua_pushboolean(L, 0);
            return 1;
            }

        view->Activate(true);
        view->GetFrame()->Raise();

        if (!Screenshot::SaveScreenshotOfWindow(filePath, view->GetFrame()))
            {
            lua_pushboolean(L, 0);
            return 1;
            }

        if (cropMode == ProjectScreenshotCropMode::NoCrop)
            {
            lua_pushboolean(L, 1);
            return 1;
            }

        // crop vertically to the last (or selected) item in the sidebar
        const int sidebarTop{ view->GetSideBar()->GetScreenPosition().y -
                              view->GetFrame()->ClientToScreen(wxPoint{ 0, 0 }).y };
        const auto [allItemsHeight, selectedItemHeight] = view->GetSideBar()->CalculateItemRects();
        const auto cropHeight =
            sidebarTop +
            static_cast<int>((cropMode == ProjectScreenshotCropMode::CropToSidebarBottom) ?
                                 allItemsHeight :
                                 selectedItemHeight);
        lua_pushboolean(
            L, static_cast<int>(Screenshot::CropScreenshot(filePath, wxDefaultCoord, cropHeight)));
        return 1;
        }

    //-------------------------------------------------------------
    int SnapEditorOfPageItem(lua_State* L)
        {
        if (!VerifyParameterCount(L, 4, __func__))
            {
            return 0;
            }

        const wxString filePath{ luaL_checkstring(L, 1), wxConvUTF8 };
        const lua_Integer row{ luaL_checkinteger(L, 3) };
        const lua_Integer column{ luaL_checkinteger(L, 4) };

        auto* view = ProjectScreenshot::GetActiveView();
        if (view == nullptr || row < 1 || column < 1)
            {
            lua_pushboolean(L, 0);
            return 1;
            }

        const auto pageIndex =
            ProjectScreenshot::GetItemIndex(L, 2, *view, WisteriaView::SidebarSection::Pages);
        if (!pageIndex.has_value() ||
            !view->SelectSidebarItem(WisteriaView::SidebarSection::Pages, pageIndex.value()))
            {
            lua_pushboolean(L, 0);
            return 1;
            }

        auto* page = view->GetPages().at(pageIndex.value());
        // make zero indexed
        const auto itemRow = static_cast<size_t>(row - 1);
        const auto itemColumn = static_cast<size_t>(column - 1);
        const auto [gridRows, gridColumns] = page->GetFixedObjectsGridSize();
        if (itemRow >= gridRows || itemColumn >= gridColumns)
            {
            lua_pushboolean(L, 0);
            return 1;
            }
        const auto item = page->GetFixedObject(itemRow, itemColumn);
        if (item == nullptr)
            {
            lua_pushboolean(L, 0);
            return 1;
            }

        page->ClearSelections();
        item->SetSelected(true);
        page->Refresh();
        wxGetApp().Yield();

        const bool saved = ProjectScreenshot::CaptureModalDialog(
            filePath, []() { ProjectScreenshot::SendCommand(ID_EDIT_SELECTION); });

        page->ClearSelections();
        page->Refresh();
        wxGetApp().Yield();

        lua_pushboolean(L, static_cast<int>(saved));
        return 1;
        }

    //-------------------------------------------------------------
    int SnapEditorOfPage(lua_State* L)
        {
        return ProjectScreenshot::SnapEditorOfItem(L, WisteriaView::SidebarSection::Pages,
                                                   ID_EDIT_PAGE, __func__);
        }

    //-------------------------------------------------------------
    int SnapEditorOfGraph(lua_State* L)
        {
        return ProjectScreenshot::SnapEditorOfItem(L, WisteriaView::SidebarSection::Graphs,
                                                   ID_EDIT_SELECTION, __func__);
        }

    //-------------------------------------------------------------
    int SnapEditorOfAnalysis(lua_State* L)
        {
        return ProjectScreenshot::SnapEditorOfItem(L, WisteriaView::SidebarSection::Analyses,
                                                   ID_EDIT_SELECTION, __func__);
        }

    //-------------------------------------------------------------
    int SnapEditorOfDataset(lua_State* L)
        {
        return ProjectScreenshot::SnapEditorOfItem(L, WisteriaView::SidebarSection::Datasets,
                                                   ID_EDIT_SELECTION, __func__);
        }

    //-------------------------------------------------------------
    int SnapDialog(lua_State* L)
        {
        if (!VerifyParameterCount(L, 2, __func__))
            {
            return 0;
            }

        const wxString filePath{ luaL_checkstring(L, 1), wxConvUTF8 };
        const wxString commandName{ luaL_checkstring(L, 2), wxConvUTF8 };

        const auto& commandIds = WisteriaApp::GetCommandIdNames();
        const auto command =
            std::ranges::find_if(commandIds, [&commandName](const auto& entry)
                                 { return commandName.CmpNoCase(entry.first) == 0; });
        if (command == commandIds.cend())
            {
            DebugPrint(wxString::Format(_(L"Unknown command: %s"), commandName));
            lua_pushboolean(L, 0);
            return 1;
            }

        const wxWindowID commandId{ command->second };
        lua_pushboolean(
            L, static_cast<int>(ProjectScreenshot::CaptureModalDialog(
                   filePath, [commandId]() { ProjectScreenshot::SendCommand(commandId); })));
        return 1;
        }
    } // namespace LuaScripting

// NOLINTEND(readability-identifier-length)
