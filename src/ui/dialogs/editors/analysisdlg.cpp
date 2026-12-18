///////////////////////////////////////////////////////////////////////////////
// Name:        analysisdlg.cpp
// Author:      Blake Madden
// Copyright:   (c) 2005-2026 Blake Madden
// License:     3-Clause BSD license
// SPDX-License-Identifier: BSD-3-Clause
///////////////////////////////////////////////////////////////////////////////

#include "analysisdlg.h"
#include <utility>
#include <wx/valgen.h>

namespace Wisteria::UI
    {
    //-------------------------------------------
    AnalysisDlg::AnalysisDlg(const ReportBuilder* reportBuilder, const wxString& sourceDatasetName,
                             wxWindow* parent, const wxString& caption, const wxWindowID id,
                             const wxPoint& pos, const wxSize& size, const long style)
        : DialogWithHelp(parent, id, caption, pos, size, style), m_reportBuilder(reportBuilder)
        {
        // a new analysis starts on the first dataset, but an existing analysis whose
        // dataset is gone starts with no dataset selected
        m_datasetIndex = sourceDatasetName.empty() ? 0 : wxNOT_FOUND;
        if (m_reportBuilder != nullptr)
            {
            for (const auto& [name, dataset] : m_reportBuilder->GetDatasets())
                {
                if (name.CmpNoCase(sourceDatasetName) == 0)
                    {
                    m_datasetIndex = static_cast<int>(m_datasetNames.size());
                    }
                m_datasetNames.push_back(name);
                }
            }
        }

    //-------------------------------------------
    void AnalysisDlg::CreateControls(const wxString& optionsLabel)
        {
        auto* mainSizer = new wxBoxSizer(wxVERTICAL);

        m_sideBarBook = new SideBarBook(this, wxID_ANY);
        mainSizer->Add(m_sideBarBook, wxSizerFlags{ 1 }.Expand().Border());

        SetSizer(mainSizer);

        if (const DataGuide guide = GetDataGuide(); !guide.IsEmpty())
            {
            auto* guidePage = new wxPanel(m_sideBarBook);
            auto* guideSizer = new wxBoxSizer(wxVERTICAL);
            auto* guideCtrl = new DataGuideCtrl(guidePage);
            // the sample tables need room, so this page makes the whole dialog wider
            guideCtrl->SetMinSize(FromDIP(wxSize{ 900, 520 }));
            guideCtrl->SetGuide(guide);
            guideSizer->Add(guideCtrl, wxSizerFlags{ 1 }.Expand());
            guidePage->SetSizer(guideSizer);
            m_sideBarBook->AddPage(guidePage, _(L"Data Guide"), ID_DATA_GUIDE_SECTION, false);
            }

        m_optionsPage = new wxPanel(m_sideBarBook);
        auto* optionsSizer = new wxBoxSizer(wxVERTICAL);
        m_optionsPage->SetSizer(optionsSizer);
        m_sideBarBook->AddPage(m_optionsPage, optionsLabel, ID_OPTIONS_SECTION, true);

        // dataset selector
        auto* datasetSizer = new wxFlexGridSizer(
            2, wxSize{ wxSizerFlags::GetDefaultBorder() * 2, wxSizerFlags::GetDefaultBorder() });

        datasetSizer->Add(new wxStaticText(m_optionsPage, wxID_ANY, _(L"Dataset:")),
                          wxSizerFlags{}.CenterVertical());
        m_datasetChoice = new wxChoice(m_optionsPage, wxID_ANY, wxDefaultPosition, wxDefaultSize, 0,
                                       nullptr, 0, wxGenericValidator{ &m_datasetIndex });
        for (const auto& name : m_datasetNames)
            {
            m_datasetChoice->Append(name);
            }
        datasetSizer->Add(m_datasetChoice);
        optionsSizer->Add(datasetSizer, wxSizerFlags{}.Border());

        m_datasetChoice->Bind(wxEVT_CHOICE,
                              [this]([[maybe_unused]] wxCommandEvent&)
                              {
                                  m_datasetChoice->GetValidator()->TransferFromWindow();
                                  OnDatasetChanged();
                              });
        }

    //-------------------------------------------
    void AnalysisDlg::FinalizeControls()
        {
        GetSizer()->Add(CreateSeparatedButtonSizer(wxOK | wxCANCEL | wxHELP),
                        wxSizerFlags{}.Expand().Border());
        GetSizer()->SetSizeHints(this);
        }

    //-------------------------------------------
    std::shared_ptr<const Data::Dataset> AnalysisDlg::GetSelectedDataset() const
        {
        const wxString datasetName{ GetSelectedDatasetName() };
        if (m_reportBuilder == nullptr || datasetName.empty())
            {
            return nullptr;
            }
        const auto& datasets = m_reportBuilder->GetDatasets();
        const auto foundDataset = datasets.find(datasetName);
        return (foundDataset != datasets.cend()) ? foundDataset->second : nullptr;
        }

    //-------------------------------------------
    wxString AnalysisDlg::GetSelectedDatasetName() const
        {
        if (m_datasetIndex < 0 || std::cmp_greater_equal(m_datasetIndex, m_datasetNames.size()))
            {
            return {};
            }
        return m_datasetNames[static_cast<size_t>(m_datasetIndex)];
        }

    //-------------------------------------------
    VariableSelectDlg::VariableListInfo
    AnalysisDlg::MakeVariableList(const DataGuideParameter& param,
                                  const std::vector<wxString>& defaultVariables)
        {
        return VariableSelectDlg::VariableListInfo{}
            .Label(param.m_name)
            .SingleSelection(!param.m_multiple)
            .Required(param.m_requirement == DataGuideRequirement::Required)
            .DefaultVariables(defaultVariables)
            .AcceptedTypes(param.m_types);
        }
    } // namespace Wisteria::UI
