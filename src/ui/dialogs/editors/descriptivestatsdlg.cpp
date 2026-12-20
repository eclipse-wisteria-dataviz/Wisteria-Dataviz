///////////////////////////////////////////////////////////////////////////////
// Name:        descriptivestatsdlg.cpp
// Author:      Blake Madden
// Copyright:   (c) 2005-2026 Blake Madden
// License:     3-Clause BSD license
// SPDX-License-Identifier: BSD-3-Clause
///////////////////////////////////////////////////////////////////////////////

#include "descriptivestatsdlg.h"
#include "../../../base/settings.h"
#include "../variableselectdlg.h"
#include <utility>
#include <wx/valgen.h>

namespace Wisteria::UI
    {
    //-------------------------------------------
    DescriptiveStatsDlg::DescriptiveStatsDlg(const ReportBuilder* reportBuilder,
                                             const Analyses::DescriptiveStatistics& analysis,
                                             wxWindow* parent, const wxString& caption,
                                             const wxWindowID id, const wxPoint& pos,
                                             const wxSize& size, const long style)
        : AnalysisDlg(reportBuilder, analysis.GetSourceDatasetName(), parent, caption, id, pos,
                      size, style),
          m_analysis(std::make_unique<Analyses::DescriptiveStatistics>(analysis)),
          m_columns(analysis.GetColumns()), m_groupColumn(analysis.GetGroupColumn()),
          m_outputName(analysis.GetName()), m_includeN(analysis.m_includeN),
          m_includeMissing(analysis.m_includeMissing), m_includeMean(analysis.m_includeMean),
          m_includeStdDev(analysis.m_includeStdDev), m_includeMin(analysis.m_includeMin),
          m_includeQuartiles(analysis.m_includeQuartiles), m_includeMax(analysis.m_includeMax),
          m_includeSkewness(analysis.m_includeSkewness),
          m_includeKurtosis(analysis.m_includeKurtosis)
        {
        CreateControls();
        if (const auto dataset = GetSelectedDataset(); dataset != nullptr)
            {
            // drop the columns that are no longer continuous columns in the dataset
            std::erase_if(m_columns,
                          [&dataset](const auto& column)
                          {
                              return dataset->GetContinuousColumn(column) ==
                                     dataset->GetContinuousColumns().cend();
                          });
            if (!m_groupColumn.empty() && dataset->GetCategoricalColumn(m_groupColumn) ==
                                              dataset->GetCategoricalColumns().cend())
                {
                m_groupColumn.clear();
                }
            }
        else
            {
            m_groupColumn.clear();
            }
        UpdateColumnsLabel();
        FinalizeControls();

        TransferDataToWindow();

        Centre();
        }

    //-------------------------------------------
    std::vector<DataGuideParameter> DescriptiveStatsDlg::GetParameters()
        {
        // the order here is the order of the lists in the variable selection dialog
        return { { .m_name = _(L"Columns"),
                   .m_types = { Data::Dataset::ColumnImportType::Numeric },
                   .m_requirement = DataGuideRequirement::Required,
                   .m_description = _(L"The measurements to summarize. Each one gets its own row "
                                      "(or rows, when grouped) in the results."),
                   .m_values = {},
                   .m_multiple = true,
                   .m_condition = wxString{},
                   .m_group = wxString{} },
                 { .m_name = _(L"Group by"),
                   .m_types = { Data::Dataset::ColumnImportType::String },
                   .m_requirement = DataGuideRequirement::Optional,
                   .m_description = _(L"Summarizes each measurement separately for each group, "
                                      "such as each class section."),
                   .m_values = {},
                   .m_multiple = false,
                   .m_condition = wxString{},
                   .m_group = wxString{} } };
        }

    //-------------------------------------------
    DataGuide DescriptiveStatsDlg::GetDataGuide() const
        {
        DataGuide guide;
        guide.m_title = _(L"Descriptive Statistics");
        guide.m_iconName = L"images/descriptives.svg";
        guide.m_summary =
            _(L"Summarizes continuous columns with statistics such as the mean, standard "
              "deviation, and quartiles, optionally split by group.");
        guide.m_requirements =
            _(L"One row per observation, holding its measurements and, optionally, the group "
              "that the observation belongs to. The order of the rows does not matter.");
        guide.m_shape = DataGuideShape::Long;
        guide.m_parameters = GetParameters();

        DataGuideExample scores;
        scores.m_title = _(L"Example: exam scores for two sections");
        scores.m_columns = { { _(L"Midterm"), _(L"Columns") },
                             { _(L"Final"), _(L"Columns") },
                             { _(L"Section"), _(L"Group by") } };
        scores.m_rows = { { L"72", L"78", L"A" }, { L"85", L"88", L"A" }, { L"91", L"94", L"A" },
                          { L"64", L"70", L"B" }, { L"77", L"81", L"B" }, { L"88", L"", L"B" } };
        guide.m_examples = { std::move(scores) };

        guide.m_missingData = {
            _(L"A missing value in a measurement is left out of its statistics and counted "
              "in the Missing column."),
            _(L"Observations missing their group are summarized together in an unlabeled group.")
        };
        guide.m_notes = {
            _(L"The standard deviation is the sample standard deviation (N − 1). The quartiles "
              "are calculated with Tukey's hinges."),
            _(L"A statistic that cannot be calculated, such as the standard deviation of fewer "
              "than two values, is left empty.")
        };
        return guide;
        }

    //-------------------------------------------
    void DescriptiveStatsDlg::CreateControls()
        {
        AnalysisDlg::CreateControls(_(L"Descriptive Statistics"));

        auto* optionsPage = GetOptionsPage();
        auto* optionsSizer = optionsPage->GetSizer();

        // column and group selection
        auto* colButton = new wxButton(optionsPage, wxID_ANY, _(L"Select Variables..."));
        optionsSizer->Add(colButton, wxSizerFlags{}.Border(wxLEFT | wxRIGHT));
        auto* varsSizer = new wxFlexGridSizer(
            2, wxSize{ wxSizerFlags::GetDefaultBorder(), wxSizerFlags::GetDefaultBorder() });
        varsSizer->AddGrowableCol(1, 1);
        const auto addVarLabel = [optionsPage, varsSizer](const wxString& header)
        {
            auto* headerLabel = new wxStaticText(optionsPage, wxID_ANY, header);
            headerLabel->SetFont(headerLabel->GetFont().Bold());
            varsSizer->Add(headerLabel);
            auto* valueLabel = new wxStaticText(optionsPage, wxID_ANY, wxString{});
            valueLabel->SetForegroundColour(Wisteria::Settings::GetHighlightedLabelColor());
            varsSizer->Add(valueLabel, wxSizerFlags{ 1 });
            return valueLabel;
        };
        m_columnsLabel = addVarLabel(_(L"Columns:"));
        m_groupLabel = addVarLabel(_(L"Group by:"));
        optionsSizer->Add(varsSizer, wxSizerFlags{}.Expand().Border());

        // statistics to include
        auto* statsBox = new wxStaticBoxSizer(wxVERTICAL, optionsPage, _(L"Statistics"));
        auto* statsGrid = new wxGridSizer(
            2, wxSize{ wxSizerFlags::GetDefaultBorder() * 2, wxSizerFlags::GetDefaultBorder() });
        const auto addStatCheckBox = [statsBox, statsGrid](const wxString& label, bool* value)
        {
            statsGrid->Add(new wxCheckBox(statsBox->GetStaticBox(), wxID_ANY, label,
                                          wxDefaultPosition, wxDefaultSize, 0,
                                          wxGenericValidator{ value }));
        };
        addStatCheckBox(_(L"N (valid observations)"), &m_includeN);
        addStatCheckBox(_(L"Missing"), &m_includeMissing);
        addStatCheckBox(_(L"Mean"), &m_includeMean);
        addStatCheckBox(_(L"Standard deviation"), &m_includeStdDev);
        addStatCheckBox(_(L"Minimum"), &m_includeMin);
        addStatCheckBox(_(L"Quartiles (Q1, median, Q3)"), &m_includeQuartiles);
        addStatCheckBox(_(L"Maximum"), &m_includeMax);
        statsBox->Add(statsGrid, wxSizerFlags{}.Expand().Border());
        optionsSizer->Add(statsBox, wxSizerFlags{}.Border());

        // distribution shape
        auto* distributionBox = new wxStaticBoxSizer(wxVERTICAL, optionsPage, _(L"Distribution"));
        auto* distributionGrid = new wxGridSizer(
            2, wxSize{ wxSizerFlags::GetDefaultBorder() * 2, wxSizerFlags::GetDefaultBorder() });
        distributionGrid->Add(new wxCheckBox(distributionBox->GetStaticBox(), wxID_ANY,
                                             _(L"Skewness"), wxDefaultPosition, wxDefaultSize, 0,
                                             wxGenericValidator{ &m_includeSkewness }));
        distributionGrid->Add(new wxCheckBox(distributionBox->GetStaticBox(), wxID_ANY,
                                             _(L"Kurtosis"), wxDefaultPosition, wxDefaultSize, 0,
                                             wxGenericValidator{ &m_includeKurtosis }));
        distributionBox->Add(distributionGrid, wxSizerFlags{}.Expand().Border());
        optionsSizer->Add(distributionBox, wxSizerFlags{}.Border());

        // output name
        auto* nameSizer = new wxFlexGridSizer(
            2, wxSize{ wxSizerFlags::GetDefaultBorder() * 2, wxSizerFlags::GetDefaultBorder() });
        nameSizer->Add(new wxStaticText(optionsPage, wxID_ANY, _(L"Output name:")),
                       wxSizerFlags{}.CenterVertical());
        nameSizer->Add(new wxTextCtrl(optionsPage, wxID_ANY, wxString{}, wxDefaultPosition,
                                      FromDIP(wxSize{ 300, -1 }), 0,
                                      wxGenericValidator{ &m_outputName }));
        optionsSizer->Add(nameSizer, wxSizerFlags{}.Border());

        colButton->Bind(wxEVT_BUTTON,
                        [this]([[maybe_unused]] wxCommandEvent&) { OnSelectColumns(); });
        }

    //-------------------------------------------
    void DescriptiveStatsDlg::OnDatasetChanged()
        {
        m_columns.clear();
        m_groupColumn.clear();
        UpdateColumnsLabel();
        }

    //-------------------------------------------
    void DescriptiveStatsDlg::OnSelectColumns()
        {
        const auto dataset = GetSelectedDataset();
        if (dataset == nullptr)
            {
            wxMessageBox(_(L"Please select a dataset first."), _(L"No Dataset"),
                         wxOK | wxICON_INFORMATION, this);
            return;
            }

        Data::Dataset::ColumnPreviewInfo columnInfo;
        for (const auto& column : dataset->GetContinuousColumns())
            {
            columnInfo.emplace_back(column.GetName(), Data::Dataset::ColumnImportType::Numeric,
                                    wxString{});
            }
        for (const auto& column : dataset->GetCategoricalColumns())
            {
            columnInfo.emplace_back(column.GetName(), Data::Dataset::ColumnImportType::String,
                                    wxString{});
            }

        const auto params = GetParameters();
        VariableSelectDlg dlg(
            this, columnInfo,
            { MakeVariableList(params[0], m_columns),
              MakeVariableList(params[1], m_groupColumn.empty() ?
                                              std::vector<wxString>{} :
                                              std::vector<wxString>{ m_groupColumn }) });
        if (dlg.ShowModal() != wxID_OK)
            {
            return;
            }
        m_columns = dlg.GetSelectedVariables(0);
        const auto groupVars = dlg.GetSelectedVariables(1);
        m_groupColumn = groupVars.empty() ? wxString{} : groupVars.front();
        UpdateColumnsLabel();
        }

    //-------------------------------------------
    void DescriptiveStatsDlg::UpdateColumnsLabel()
        {
        wxString columnsStr;
        for (const auto& column : m_columns)
            {
            if (!columnsStr.empty())
                {
                columnsStr += L", ";
                }
            columnsStr += column;
            }
        m_columnsLabel->SetLabel(columnsStr);
        m_columnsLabel->Wrap(FromDIP(400));
        m_groupLabel->SetLabel(m_groupColumn.empty() ? _(L"(none)") : m_groupColumn);
        Layout();
        }

    //-------------------------------------------
    bool DescriptiveStatsDlg::TransferDataFromWindow()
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
        if (m_columns.empty())
            {
            wxMessageBox(_(L"Please select at least one column."), _(L"No Columns"),
                         wxOK | wxICON_WARNING, this);
            return false;
            }
        for (const auto& column : m_columns)
            {
            if (dataset->GetContinuousColumn(column) == dataset->GetContinuousColumns().cend())
                {
                wxMessageBox(
                    wxString::Format(_(L"'%s': column not found in the selected dataset."), column),
                    _(L"Column Not Found"), wxOK | wxICON_WARNING, this);
                return false;
                }
            }
        if (!(m_includeN || m_includeMissing || m_includeMean || m_includeStdDev || m_includeMin ||
              m_includeQuartiles || m_includeMax || m_includeSkewness || m_includeKurtosis))
            {
            wxMessageBox(_(L"Please select at least one statistic."), _(L"No Statistics"),
                         wxOK | wxICON_WARNING, this);
            return false;
            }

        m_outputName.Trim(true).Trim(false);
        if (m_outputName.empty())
            {
            m_outputName =
                wxString::Format(_(L"%s (Descriptive Statistics)"), GetSelectedDatasetName());
            }
        return true;
        }

    //-------------------------------------------
    std::unique_ptr<Analyses::DescriptiveStatistics> DescriptiveStatsDlg::GetAnalysis() const
        {
        auto analysis = std::make_unique<Analyses::DescriptiveStatistics>(*m_analysis);
        analysis->SetName(m_outputName);
        if (const wxString datasetName{ GetSelectedDatasetName() }; !datasetName.empty())
            {
            analysis->SetSourceDatasetName(datasetName);
            }
        analysis->SetColumns(m_columns);
        analysis->SetGroupColumn(m_groupColumn);
        analysis->m_includeN = m_includeN;
        analysis->m_includeMissing = m_includeMissing;
        analysis->m_includeMean = m_includeMean;
        analysis->m_includeStdDev = m_includeStdDev;
        analysis->m_includeMin = m_includeMin;
        analysis->m_includeQuartiles = m_includeQuartiles;
        analysis->m_includeMax = m_includeMax;
        analysis->m_includeSkewness = m_includeSkewness;
        analysis->m_includeKurtosis = m_includeKurtosis;
        return analysis;
        }
    } // namespace Wisteria::UI
