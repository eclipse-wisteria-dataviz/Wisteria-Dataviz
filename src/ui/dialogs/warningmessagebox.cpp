///////////////////////////////////////////////////////////////////////////////
// Name:        warningmessagebox.cpp
// Author:      Blake Madden
// Copyright:   (c) 2005-2026 Blake Madden
// License:     3-Clause BSD license
// SPDX-License-Identifier: BSD-3-Clause
///////////////////////////////////////////////////////////////////////////////

#include "warningmessagebox.h"
#include "../../util/warningmanager.h"
#include <wx/richmsgdlg.h>

namespace Wisteria::UI
    {
    //---------------------------------------------------
    int WarningMessageBox::Show(const wxString& messageId, wxWindow* parent /*= nullptr*/,
                                const wxString& message /*= wxString{}*/,
                                const wxString& checkBoxLabel /*= wxString{}*/)
        {
        const auto warningIter = WarningManager::GetWarning(messageId);
        if (warningIter == WarningManager::GetWarnings().end())
            {
            return wxID_NONE;
            }
        if (!warningIter->ShouldBeShown())
            {
            return warningIter->GetPreviousResponse();
            }

        // NOLINTBEGIN(cppcoreguidelines-pro-type-static-cast-downcast)
        const wxString title{ !warningIter->GetTitle().empty() ? warningIter->GetTitle() :
                              (wxTheApp != nullptr)            ? wxTheApp->GetAppDisplayName() :
                                                                 wxString{} };
        // NOLINTEND(cppcoreguidelines-pro-type-static-cast-downcast)
        wxRichMessageDialog msg(parent, (!message.empty() ? message : warningIter->GetMessage()),
                                title, warningIter->GetFlags());
        if ((warningIter->GetFlags() & wxYES_NO) != 0 && (warningIter->GetFlags() & wxCANCEL) == 0)
            {
            msg.SetEscapeId(wxID_NO);
            }
        if (!warningIter->ShouldOnlyBeShownOnce())
            {
            msg.ShowCheckBox(!checkBoxLabel.empty() ? checkBoxLabel : _(L"Do not show this again"));
            }

        const int dlgResponse = msg.ShowModal();
        if (warningIter->ShouldOnlyBeShownOnce())
            {
            warningIter->Show(false);
            warningIter->SetPreviousResponse(dlgResponse);
            }
        else if (msg.IsCheckBoxChecked() && dlgResponse != wxID_NO && dlgResponse != wxID_CANCEL)
            {
            warningIter->Show(false);
            warningIter->SetPreviousResponse(dlgResponse);
            }
        return dlgResponse;
        }
    } // namespace Wisteria::UI
