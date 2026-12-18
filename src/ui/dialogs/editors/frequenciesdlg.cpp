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
        : AnalysisDlg(reportBuilder, analysis.GetSourceDatasetName(), parent, caption, id, pos,
                      size, style),
          m_analysis(std::make_unique<Analyses::Frequencies>(analysis)),
          m_column(analysis.GetColumn()), m_outputName(analysis.GetName()),
          m_showTotals(analysis.m_showTotals),
          m_minFrequency(static_cast<int>(std::min<size_t>(
              analysis.m_minFrequency, static_cast<size_t>(std::numeric_limits<int>::max())))),
          m_numericPrecision(analysis.m_numericPrecision)
        {
        CreateControls();
        // drop the column if it is no longer in the dataset
        const auto dataset = GetSelectedDataset();
        if (dataset == nullptr || !IsTabulatable(*dataset, m_column))
            {
            m_column.clear();
            }
        UpdateVariableLabel();
        FinalizeControls();

        TransferDataToWindow();

        Centre();
        }

    //-------------------------------------------
    bool FrequenciesDlg::IsTabulatable(const Data::Dataset& dataset, const wxString& column)
        {
        return dataset.GetCategoricalColumn(column) != dataset.GetCategoricalColumns().cend() ||
               dataset.GetContinuousColumn(column) != dataset.GetContinuousColumns().cend();
        }

    //-------------------------------------------
    std::vector<DataGuideParameter> FrequenciesDlg::GetParameters()
        {
        // the order here is the order of the lists in the variable selection dialog
        return { { .m_name = _(L"Variable"),
                   .m_types = { Data::Dataset::ColumnImportType::String,
                                Data::Dataset::ColumnImportType::Numeric },
                   .m_requirement = DataGuideRequirement::Required,
                   .m_description = _(L"The column whose values are counted. Each unique value "
                                      "gets its own row in the results."),
                   .m_values = {},
                   .m_multiple = false,
                   .m_condition = wxString{},
                   .m_group = wxString{} } };
        }

    //-------------------------------------------
    DataGuide FrequenciesDlg::GetDataGuide() const
        {
        DataGuide guide;
        guide.m_title = _(L"Frequencies");
        guide.m_iconName = L"images/frequencies.svg";
        guide.m_summary = _(L"Counts how often each of a column's values occurs, along with "
                            "each value's percentage of all the counts.");
        guide.m_requirements =
            _(L"One row per observation, holding the value to count. The order of the rows "
              "does not matter.");
        guide.m_shape = DataGuideShape::Long;
        guide.m_parameters = GetParameters();

        DataGuideExample survey;
        survey.m_title = _(L"Example: how survey respondents commute");
        survey.m_columns = { { _(L"Respondent"), wxString{} }, { _(L"Commute"), _(L"Variable") } };
        survey.m_rows = { { L"1", _(L"Car") },  { L"2", _(L"Bus") }, { L"3", _(L"Car") },
                          { L"4", _(L"Bike") }, { L"5", _(L"Car") }, { L"6", L"" },
                          { L"7", _(L"Walk") } };
        guide.m_examples = { std::move(survey) };

        guide.m_missingData = { _(L"Missing values are counted in a Missing row, shown after "
                                  "the other values.") };
        guide.m_notes = {
            _(L"With a continuous column, each unique number is counted separately. To count "
              "ranges of numbers instead, use a histogram."),
            _(L"Values with a count below the minimum are removed from the results.")
        };
        return guide;
        }

    //-------------------------------------------
    void FrequenciesDlg::CreateControls()
        {
        AnalysisDlg::CreateControls(_(L"Frequencies"));

        auto* optionsPage = GetOptionsPage();
        auto* optionsSizer = optionsPage->GetSizer();

        // variable selection
        auto* varButton = new wxButton(optionsPage, wxID_ANY, _(L"Select Variable..."));
        optionsSizer->Add(varButton, wxSizerFlags{}.Border(wxLEFT | wxRIGHT));
        auto* varsSizer = new wxFlexGridSizer(
            2, wxSize{ wxSizerFlags::GetDefaultBorder(), wxSizerFlags::GetDefaultBorder() });
        varsSizer->AddGrowableCol(1, 1);
        auto* headerLabel = new wxStaticText(optionsPage, wxID_ANY, _(L"Variable:"));
        headerLabel->SetFont(headerLabel->GetFont().Bold());
        varsSizer->Add(headerLabel);
        m_variableLabel = new wxStaticText(optionsPage, wxID_ANY, wxString{});
        m_variableLabel->SetForegroundColour(Wisteria::Settings::GetHighlightedLabelColor());
        varsSizer->Add(m_variableLabel, wxSizerFlags{ 1 });
        optionsSizer->Add(varsSizer, wxSizerFlags{}.Expand().Border());

        auto* optionsBox = new wxStaticBoxSizer(wxVERTICAL, optionsPage, _(L"Options"));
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
        optionsSizer->Add(optionsBox, wxSizerFlags{}.Border());

        // output name
        auto* nameSizer = new wxFlexGridSizer(
            2, wxSize{ wxSizerFlags::GetDefaultBorder() * 2, wxSizerFlags::GetDefaultBorder() });
        nameSizer->Add(new wxStaticText(optionsPage, wxID_ANY, _(L"Output name:")),
                       wxSizerFlags{}.CenterVertical());
        nameSizer->Add(new wxTextCtrl(optionsPage, wxID_ANY, wxString{}, wxDefaultPosition,
                                      FromDIP(wxSize{ 300, -1 }), 0,
                                      wxGenericValidator{ &m_outputName }));
        optionsSizer->Add(nameSizer, wxSizerFlags{}.Border());

        varButton->Bind(wxEVT_BUTTON,
                        [this]([[maybe_unused]] wxCommandEvent&) { OnSelectVariable(); });
        }

    //-------------------------------------------
    void FrequenciesDlg::OnDatasetChanged()
        {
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

        VariableSelectDlg dlg(
            this, columnInfo,
            { MakeVariableList(GetParameters()[0], m_column.empty() ?
                                                       std::vector<wxString>{} :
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
        if (!AnalysisDlg::TransferDataFromWindow())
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
            m_outputName = wxString::Format(_(L"%s (Frequencies)"), GetSelectedDatasetName());
            }
        return true;
        }

    //-------------------------------------------
    std::unique_ptr<Analyses::Frequencies> FrequenciesDlg::GetAnalysis() const
        {
        auto analysis = std::make_unique<Analyses::Frequencies>(*m_analysis);
        analysis->SetName(m_outputName);
        if (const wxString datasetName{ GetSelectedDatasetName() }; !datasetName.empty())
            {
            analysis->SetSourceDatasetName(datasetName);
            }
        analysis->SetColumn(m_column);
        analysis->m_showTotals = m_showTotals;
        analysis->m_minFrequency = static_cast<size_t>(std::max(0, m_minFrequency));
        analysis->m_numericPrecision =
            std::clamp(m_numericPrecision, 0, Data::CrossTabulation::MAX_NUMERIC_PRECISION);
        return analysis;
        }
    } // namespace Wisteria::UI
