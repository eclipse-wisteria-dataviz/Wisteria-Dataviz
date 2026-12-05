///////////////////////////////////////////////////////////////////////////////
// Name:        frequenciesdlg.cpp
// Author:      Blake Madden
// Copyright:   (c) 2005-2026 Blake Madden
// License:     3-Clause BSD license
// SPDX-License-Identifier: BSD-3-Clause
///////////////////////////////////////////////////////////////////////////////

#include "frequenciesdlg.h"
#include "../../../base/settings.h"
#include "../variableselectdlg.h"
#include <algorithm>
#include <limits>
#include <utility>
#include <wx/spinctrl.h>
#include <wx/valgen.h>

namespace Wisteria::UI
    {
    //-------------------------------------------
    FrequenciesDlg::FrequenciesDlg(const ReportBuilder* reportBuilder,
                                   const Analyses::Frequencies& analysis, wxWindow* parent,
                                   const wxString& caption, const wxWindowID id, const wxPoint& pos,
                                   const wxSize& size, const long style)
        : DialogWithHelp(parent, id, caption, pos, size, style), m_reportBuilder(reportBuilder),
          m_analysis(std::make_unique<Analyses::Frequencies>(analysis)),
          m_column(analysis.GetColumn()), m_outputName(analysis.GetName()),
          m_showTotals(analysis.m_showTotals),
          m_minFrequency(static_cast<int>(std::min<size_t>(
              analysis.m_minFrequency, static_cast<size_t>(std::numeric_limits<int>::max())))),
          m_numericPrecision(analysis.m_numericPrecision)
        {
        // a new analysis starts on the first dataset, but an existing analysis whose
        // dataset is gone starts with no dataset selected
        m_datasetIndex = analysis.GetSourceDatasetName().empty() ? 0 : wxNOT_FOUND;
        if (m_reportBuilder != nullptr)
            {
            for (const auto& [name, dataset] : m_reportBuilder->GetDatasets())
                {
                if (name.CmpNoCase(analysis.GetSourceDatasetName()) == 0)
                    {
                    m_datasetIndex = static_cast<int>(m_datasetNames.size());
                    }
                m_datasetNames.push_back(name);
                }
            }

        CreateControls();
        // drop the column if it is no longer in the dataset
        const auto dataset = GetSelectedDataset();
        if (dataset == nullptr || !IsTabulatable(*dataset, m_column))
            {
            m_column.clear();
            }
        UpdateVariableLabel();

        TransferDataToWindow();

        SetMinSize(FromDIP(wxSize{ 450, 300 }));
        Fit();
        Centre();
        }

    //-------------------------------------------
    bool FrequenciesDlg::IsTabulatable(const Data::Dataset& dataset, const wxString& column)
        {
        return dataset.GetCategoricalColumn(column) != dataset.GetCategoricalColumns().cend() ||
               dataset.GetContinuousColumn(column) != dataset.GetContinuousColumns().cend();
        }

    //-------------------------------------------
    void FrequenciesDlg::CreateControls()
        {
        auto* mainSizer = new wxBoxSizer(wxVERTICAL);

        // dataset selector
        auto* choicesSizer = new wxFlexGridSizer(
            2, wxSize{ wxSizerFlags::GetDefaultBorder() * 2, wxSizerFlags::GetDefaultBorder() });
        choicesSizer->AddGrowableCol(1, 1);

        choicesSizer->Add(new wxStaticText(this, wxID_ANY, _(L"Dataset:")),
                          wxSizerFlags{}.CenterVertical());
        m_datasetChoice = new wxChoice(this, wxID_ANY, wxDefaultPosition, wxDefaultSize, 0, nullptr,
                                       0, wxGenericValidator{ &m_datasetIndex });
        for (const auto& name : m_datasetNames)
            {
            m_datasetChoice->Append(name);
            }
        choicesSizer->Add(m_datasetChoice, wxSizerFlags{}.Expand());
        mainSizer->Add(choicesSizer, wxSizerFlags{}.Expand().Border());

        // variable selection
        auto* varButton = new wxButton(this, wxID_ANY, _(L"Select Variable..."));
        mainSizer->Add(varButton, wxSizerFlags{}.Border(wxLEFT | wxRIGHT));
        auto* varsSizer = new wxFlexGridSizer(
            2, wxSize{ wxSizerFlags::GetDefaultBorder(), wxSizerFlags::GetDefaultBorder() });
        varsSizer->AddGrowableCol(1, 1);
        auto* headerLabel = new wxStaticText(this, wxID_ANY, _(L"Variable:"));
        headerLabel->SetFont(headerLabel->GetFont().Bold());
        varsSizer->Add(headerLabel);
        m_variableLabel = new wxStaticText(this, wxID_ANY, wxString{});
        m_variableLabel->SetForegroundColour(Wisteria::Settings::GetHighlightedLabelColor());
        varsSizer->Add(m_variableLabel, wxSizerFlags{ 1 });
        mainSizer->Add(varsSizer, wxSizerFlags{}.Expand().Border());

        auto* optionsBox = new wxStaticBoxSizer(wxVERTICAL, this, _(L"Options"));
        auto* optionsGrid = new wxFlexGridSizer(
            2, wxSize{ wxSizerFlags::GetDefaultBorder() * 2, wxSizerFlags::GetDefaultBorder() });

        // minimum frequency (0 removes nothing)
        optionsGrid->Add(new wxStaticText(optionsBox->GetStaticBox(), wxID_ANY,
                                          _(L"Remove values with a count below:")),
                         wxSizerFlags{}.CenterVertical());
        auto* minFrequencySpin =
            new wxSpinCtrl(optionsBox->GetStaticBox(), wxID_ANY, wxString{}, wxDefaultPosition,
                           wxDefaultSize, wxSP_ARROW_KEYS, 0, std::numeric_limits<int>::max(), 0);
        minFrequencySpin->SetValidator(wxGenericValidator{ &m_minFrequency });
        optionsGrid->Add(minFrequencySpin, wxSizerFlags{}.CenterVertical());

        // the decimal places of the percentages
        optionsGrid->Add(
            new wxStaticText(optionsBox->GetStaticBox(), wxID_ANY, _(L"Decimal places:")),
            wxSizerFlags{}.CenterVertical());
        auto* precisionSpin = new wxSpinCtrl(optionsBox->GetStaticBox(), wxID_ANY, wxString{},
                                             wxDefaultPosition, wxDefaultSize, wxSP_ARROW_KEYS, 0,
                                             Data::CrossTabulation::MAX_NUMERIC_PRECISION,
                                             Data::CrossTabulation::DEFAULT_NUMERIC_PRECISION);
        precisionSpin->SetValidator(wxGenericValidator{ &m_numericPrecision });
        optionsGrid->Add(precisionSpin, wxSizerFlags{}.CenterVertical());
        optionsBox->Add(optionsGrid, wxSizerFlags{}.Border());

        optionsBox->Add(new wxCheckBox(optionsBox->GetStaticBox(), wxID_ANY, _(L"Show total"),
                                       wxDefaultPosition, wxDefaultSize, 0,
                                       wxGenericValidator{ &m_showTotals }),
                        wxSizerFlags{}.Border());
        mainSizer->Add(optionsBox, wxSizerFlags{}.Expand().Border());

        // output name
        auto* nameSizer = new wxFlexGridSizer(
            2, wxSize{ wxSizerFlags::GetDefaultBorder() * 2, wxSizerFlags::GetDefaultBorder() });
        nameSizer->AddGrowableCol(1, 1);
        nameSizer->Add(new wxStaticText(this, wxID_ANY, _(L"Output name:")),
                       wxSizerFlags{}.CenterVertical());
        nameSizer->Add(new wxTextCtrl(this, wxID_ANY, wxString{}, wxDefaultPosition, wxDefaultSize,
                                      0, wxGenericValidator{ &m_outputName }),
                       wxSizerFlags{}.Expand());
        mainSizer->Add(nameSizer, wxSizerFlags{}.Expand().Border());

        mainSizer->AddStretchSpacer();
        mainSizer->Add(CreateStdDialogButtonSizer(wxOK | wxCANCEL | wxHELP),
                       wxSizerFlags{}.Expand().Border());

        SetSizer(mainSizer);

        m_datasetChoice->Bind(wxEVT_CHOICE,
                              [this]([[maybe_unused]] wxCommandEvent&) { OnDatasetChanged(); });
        varButton->Bind(wxEVT_BUTTON,
                        [this]([[maybe_unused]] wxCommandEvent&) { OnSelectVariable(); });
        }

    //-------------------------------------------
    std::shared_ptr<const Data::Dataset> FrequenciesDlg::GetSelectedDataset() const
        {
        if (m_reportBuilder == nullptr || m_datasetIndex < 0 ||
            std::cmp_greater_equal(m_datasetIndex, m_datasetNames.size()))
            {
            return nullptr;
            }
        const auto& datasets = m_reportBuilder->GetDatasets();
        const auto foundDataset =
            datasets.find(m_datasetNames[static_cast<size_t>(m_datasetIndex)]);
        return (foundDataset != datasets.cend()) ? foundDataset->second : nullptr;
        }

    //-------------------------------------------
    void FrequenciesDlg::OnDatasetChanged()
        {
        m_datasetChoice->GetValidator()->TransferFromWindow();
        m_column.clear();
        UpdateVariableLabel();
        }

    //-------------------------------------------
    void FrequenciesDlg::OnSelectVariable()
        {
        const auto dataset = GetSelectedDataset();
        if (dataset == nullptr)
            {
            wxMessageBox(_(L"Please select a dataset first."), _(L"No Dataset"),
                         wxOK | wxICON_INFORMATION, this);
            return;
            }

        Data::Dataset::ColumnPreviewInfo columnInfo;
        for (const auto& column : dataset->GetCategoricalColumns())
            {
            columnInfo.emplace_back(column.GetName(), Data::Dataset::ColumnImportType::String,
                                    wxString{});
            }
        for (const auto& column : dataset->GetContinuousColumns())
            {
            columnInfo.emplace_back(column.GetName(), Data::Dataset::ColumnImportType::Numeric,
                                    wxString{});
            }

        using VLI = VariableSelectDlg::VariableListInfo;
        VariableSelectDlg dlg(
            this, columnInfo,
            { VLI{}
                  .Label(_(L"Variable"))
                  .SingleSelection(true)
                  .Required(true)
                  .AcceptedTypes({ Data::Dataset::ColumnImportType::String,
                                   Data::Dataset::ColumnImportType::Numeric })
                  .DefaultVariables(m_column.empty() ? std::vector<wxString>{} :
                                                       std::vector<wxString>{ m_column }) });
        if (dlg.ShowModal() != wxID_OK)
            {
            return;
            }

        const auto vars = dlg.GetSelectedVariables(0);
        m_column = vars.empty() ? wxString{} : vars.front();
        UpdateVariableLabel();
        }

    //-------------------------------------------
    void FrequenciesDlg::UpdateVariableLabel()
        {
        m_variableLabel->SetLabel(m_column);
        Layout();
        }

    //-------------------------------------------
    bool FrequenciesDlg::TransferDataFromWindow()
        {
        if (!DialogWithHelp::TransferDataFromWindow())
            {
            return false;
            }

        const auto dataset = GetSelectedDataset();
        if (dataset == nullptr)
            {
            wxMessageBox(_(L"Please select a dataset."), _(L"No Dataset"), wxOK | wxICON_WARNING,
                         this);
            return false;
            }
        if (m_column.empty())
            {
            wxMessageBox(_(L"Please select a variable."), _(L"Variable Not Specified"),
                         wxOK | wxICON_WARNING, this);
            return false;
            }
        if (!IsTabulatable(*dataset, m_column))
            {
            wxMessageBox(
                wxString::Format(_(L"'%s': column not found in the selected dataset."), m_column),
                _(L"Column Not Found"), wxOK | wxICON_WARNING, this);
            return false;
            }

        m_outputName.Trim(true).Trim(false);
        if (m_outputName.empty())
            {
            m_outputName = wxString::Format(_(L"%s (Frequencies)"),
                                            m_datasetNames[static_cast<size_t>(m_datasetIndex)]);
            }
        return true;
        }

    //-------------------------------------------
    std::unique_ptr<Analyses::Frequencies> FrequenciesDlg::GetAnalysis() const
        {
        auto analysis = std::make_unique<Analyses::Frequencies>(*m_analysis);
        analysis->SetName(m_outputName);
        if (m_datasetIndex >= 0 && std::cmp_less(m_datasetIndex, m_datasetNames.size()))
            {
            analysis->SetSourceDatasetName(m_datasetNames[static_cast<size_t>(m_datasetIndex)]);
            }
        analysis->SetColumn(m_column);
        analysis->m_showTotals = m_showTotals;
        analysis->m_minFrequency = static_cast<size_t>(std::max(0, m_minFrequency));
        analysis->m_numericPrecision =
            std::clamp(m_numericPrecision, 0, Data::CrossTabulation::MAX_NUMERIC_PRECISION);
        return analysis;
        }
    } // namespace Wisteria::UI
