///////////////////////////////////////////////////////////////////////////////
// Name:        wisteriaview_undo.cpp
// Author:      Blake Madden
// Copyright:   (c) 2005-2026 Blake Madden
// License:     3-Clause BSD license
// SPDX-License-Identifier: BSD-3-Clause
///////////////////////////////////////////////////////////////////////////////

#include "wisteriadoc.h"
#include "wisteriaview.h"
#include <wx/scopeguard.h>

//-------------------------------------------
bool WisteriaView::ProjectSnapshotCommand::Do()
    {
    if (!m_applied)
        {
        m_applied = true;
        return true;
        }
    return m_view->RestoreSnapshot(*m_after);
    }

//-------------------------------------------
bool WisteriaView::ProjectSnapshotCommand::Undo() { return m_view->RestoreSnapshot(*m_before); }

//-------------------------------------------
WisteriaView::UndoScope::UndoScope(WisteriaView* view, wxString name)
    : m_view(view), m_name(std::move(name))
    {
    if (m_view->m_undoScopeDepth++ == 0 && !m_view->m_isProcessing)
        {
        m_before = m_view->TakeSnapshot();
        }
    }

//-------------------------------------------
WisteriaView::UndoScope::~UndoScope()
    {
    --m_view->m_undoScopeDepth;
    if (m_before == nullptr)
        {
        return;
        }

    auto after = m_view->TakeSnapshot();
    if (after == nullptr || after == m_before)
        {
        return;
        }

    auto* processor = m_view->GetDocument()->GetCommandProcessor();
    if (processor != nullptr)
        {
        processor->Submit(
            new ProjectSnapshotCommand{ m_view, m_name, std::move(m_before), std::move(after) });
        m_view->UpdateGraphButtonStates();
        }
    }

//-------------------------------------------
bool WisteriaView::CanUndo(const bool includeFocusedText) const
    {
    if (includeFocusedText)
        {
        if (const auto* textEntry = GetFocusedTextEntry(); textEntry != nullptr)
            {
            return textEntry->CanUndo();
            }
        }
    const auto* processor =
        (GetDocument() != nullptr) ? GetDocument()->GetCommandProcessor() : nullptr;
    return !m_isProcessing && processor != nullptr && processor->CanUndo();
    }

//-------------------------------------------
bool WisteriaView::CanRedo(const bool includeFocusedText) const
    {
    if (includeFocusedText)
        {
        if (const auto* textEntry = GetFocusedTextEntry(); textEntry != nullptr)
            {
            return textEntry->CanRedo();
            }
        }
    const auto* processor =
        (GetDocument() != nullptr) ? GetDocument()->GetCommandProcessor() : nullptr;
    return !m_isProcessing && processor != nullptr && processor->CanRedo();
    }

//-------------------------------------------
void WisteriaView::OnUndo(wxCommandEvent& event)
    {
    // Ctrl+Z in a text control (e.g., Tell Me or a cell being edited) undoes its text
    if (event.GetEventType() == wxEVT_MENU)
        {
        if (auto* textEntry = GetFocusedTextEntry(); textEntry != nullptr)
            {
            if (textEntry->CanUndo())
                {
                textEntry->Undo();
                }
            return;
            }
        }

    if (!CanUndo(false))
        {
        return;
        }
    GetDocument()->GetCommandProcessor()->Undo();
    UpdateGraphButtonStates();
    }

//-------------------------------------------
void WisteriaView::OnRedo(wxCommandEvent& event)
    {
    // Ctrl+Y in a text control (e.g., Tell Me or a cell being edited) redoes its text
    if (event.GetEventType() == wxEVT_MENU)
        {
        if (auto* textEntry = GetFocusedTextEntry(); textEntry != nullptr)
            {
            if (textEntry->CanRedo())
                {
                textEntry->Redo();
                }
            return;
            }
        }

    if (!CanRedo(false))
        {
        return;
        }
    GetDocument()->GetCommandProcessor()->Redo();
    UpdateGraphButtonStates();
    }

//-------------------------------------------
std::shared_ptr<const WisteriaView::ProjectSnapshot> WisteriaView::TakeSnapshot()
    {
    const auto* doc = dynamic_cast<const WisteriaDoc*>(GetDocument());
    if (doc == nullptr)
        {
        return nullptr;
        }

    std::optional<wxString> projectJson;
    try
        {
        // absolute paths, so that the snapshot still loads if the project is saved elsewhere
        projectJson = doc->SerializeProject(wxString{});
        }
    catch (const std::exception& exc)
        {
        wxLogWarning(_(L"Unable to record the change for undo: %s"),
                     wxString::FromUTF8(exc.what()));
        return nullptr;
        }
    if (!projectJson.has_value())
        {
        return nullptr;
        }

    ProjectSnapshot snapshot{ std::move(projectJson.value()), m_reportBuilder.GetName() };
    if (m_lastSnapshot == nullptr || *m_lastSnapshot != snapshot)
        {
        m_lastSnapshot = std::make_shared<const ProjectSnapshot>(std::move(snapshot));
        }
    return m_lastSnapshot;
    }

//-------------------------------------------
bool WisteriaView::RestoreSnapshot(const ProjectSnapshot& snapshot)
    {
    if (GetDocument() == nullptr || m_isProcessing)
        {
        return false;
        }

    m_isProcessing = true;
    wxON_BLOCK_EXIT_SET(m_isProcessing, false);

    const bool rebuiltClean{ RebuildFromSnapshot(snapshot.m_json) };
    m_reportBuilder.SetName(snapshot.m_name);

    if (rebuiltClean)
        {
        // the command processor moves its position after this returns
        CallAfter([this]() { SyncModifiedWithUndoHistory(); });
        }
    else
        {
        wxMessageBox(_(L"The project could not be fully restored.\n\n"
                       "The undo history has been cleared."),
                     _(L"Undo Incomplete"), wxOK | wxICON_WARNING, m_frame);
        // the command processor is still using the command
        CallAfter([this]() { ClearUndoHistory(); });
        }

    // the processor's position moves even if the project is incomplete,
    // and the history is cleared afterward
    return true;
    }

//-------------------------------------------
void WisteriaView::SyncModifiedWithUndoHistory()
    {
    auto* doc = GetDocument();
    if (doc == nullptr)
        {
        return;
        }
    const auto* processor = doc->GetCommandProcessor();
    doc->Modify(!doc->GetDocumentSaved() || (processor != nullptr && processor->IsDirty()));
    }

//-------------------------------------------
void WisteriaView::ClearUndoHistory()
    {
    if (auto* doc = GetDocument(); doc != nullptr && doc->GetCommandProcessor() != nullptr)
        {
        doc->GetCommandProcessor()->ClearCommands();
        doc->GetCommandProcessor()->SetMenuStrings();
        }
    m_lastSnapshot.reset();
    UpdateGraphButtonStates();
    }
