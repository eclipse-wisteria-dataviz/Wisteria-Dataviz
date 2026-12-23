///////////////////////////////////////////////////////////////////////////////
// Name:        recodelistdlg.cpp
// Author:      Blake Madden
// Copyright:   (c) 2005-2026 Blake Madden
// License:     3-Clause BSD license
// SPDX-License-Identifier: BSD-3-Clause
///////////////////////////////////////////////////////////////////////////////

#include "recodelistdlg.h"

namespace Wisteria::UI
    {
    //-------------------------------------------
    RecodeListDlg::RecodeListDlg(const ReportBuilder* reportBuilder, const wxString& datasetName,
                                 wxWindow* parent, const wxWindowID id, const wxPoint& pos,
                                 const wxSize& size, const long style)
        : DialogWithHelp(parent, id, _(L"Edit Recodes"), pos, size, style)
        {
        wxArrayString recodeLabels;
        if (reportBuilder != nullptr)
            {
            for (const auto& [name, options] : reportBuilder->GetDatasetTransformOptions())
                {
                if (!reportBuilder->GetDatasets().contains(name))
                    {
                    continue;
                    }
                for (size_t i = 0; i < options.m_mutateCategoricalColumns.size(); ++i)
                    {
                    if (m_selection == wxNOT_FOUND || (name.CmpNoCase(datasetName) == 0 && i == 0))
                        {
                        m_selection = static_cast<int>(m_recodes.size());
                        }
                    const auto& recode = options.m_mutateCategoricalColumns[i];
                    recodeLabels.Add(name + L": " + recode.m_sourceColumn + L" → " +
                                     recode.m_targetColumn);
                    m_recodes.emplace_back(name, i);
                    }
                }
            }

        CreateControls(recodeLabels);

        SetMinSize(FromDIP(wxSize{ 350, 250 }));
        SetSize(FromDIP(wxSize{ 450, 350 }));
        Centre();
        }

    //-------------------------------------------
    void RecodeListDlg::CreateControls(const wxArrayString& recodeLabels)
        {
        auto* mainSizer = new wxBoxSizer(wxVERTICAL);

        mainSizer->Add(new wxStaticText(this, wxID_ANY, _(L"Recodes:")),
                       wxSizerFlags{}.Border(wxLEFT | wxRIGHT | wxTOP));
        m_recodeList = new wxListBox(this, wxID_ANY, wxDefaultPosition, wxDefaultSize, recodeLabels,
                                     wxLB_SINGLE | wxLB_HSCROLL);
        m_recodeList->SetSelection(m_selection);
        mainSizer->Add(m_recodeList, wxSizerFlags{ 1 }.Expand().Border());

        auto* buttonSizer = new wxBoxSizer(wxHORIZONTAL);
        auto* editButton = new wxButton(this, wxID_EDIT, _(L"Edit..."));
        editButton->SetDefault();
        buttonSizer->Add(editButton, wxSizerFlags{}.Border(wxRIGHT));
        auto* removeButton = new wxButton(this, wxID_DELETE, _(L"Remove"));
        buttonSizer->Add(removeButton);
        buttonSizer->AddStretchSpacer();
        buttonSizer->Add(new wxButton(this, wxID_CANCEL), wxSizerFlags{}.Border(wxRIGHT));
        buttonSizer->Add(new wxButton(this, wxID_HELP));
        mainSizer->Add(buttonSizer, wxSizerFlags{}.Expand().Border());

        SetSizer(mainSizer);

        // bind events
        editButton->Bind(wxEVT_BUTTON,
                         [this]([[maybe_unused]] wxCommandEvent&) { EndWithSelection(wxID_EDIT); });
        removeButton->Bind(wxEVT_BUTTON, [this]([[maybe_unused]] wxCommandEvent&)
                           { EndWithSelection(wxID_DELETE); });
        m_recodeList->Bind(wxEVT_LISTBOX_DCLICK, [this]([[maybe_unused]] wxCommandEvent&)
                           { EndWithSelection(wxID_EDIT); });
        }

    //-------------------------------------------
    void RecodeListDlg::EndWithSelection(const int returnCode)
        {
        m_selection = m_recodeList->GetSelection();
        if (m_selection == wxNOT_FOUND)
            {
            wxMessageBox(_(L"Please select a recode."), _(L"No Selection"), wxOK | wxICON_WARNING,
                         this);
            return;
            }
        EndModal(returnCode);
        }

    //-------------------------------------------
    wxString RecodeListDlg::GetSelectedDatasetName() const
        {
        return (m_selection >= 0 && std::cmp_less(m_selection, m_recodes.size())) ?
                   m_recodes[static_cast<size_t>(m_selection)].first :
                   wxString{};
        }

    //-------------------------------------------
    size_t RecodeListDlg::GetSelectedRecodeIndex() const
        {
        return (m_selection >= 0 && std::cmp_less(m_selection, m_recodes.size())) ?
                   m_recodes[static_cast<size_t>(m_selection)].second :
                   0;
        }
    } // namespace Wisteria::UI
