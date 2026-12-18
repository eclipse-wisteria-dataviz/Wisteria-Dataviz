///////////////////////////////////////////////////////////////////////////////
// Name:        crosstabdlg.cpp
// Author:      Blake Madden
// Copyright:   (c) 2005-2026 Blake Madden
// License:     3-Clause BSD license
// SPDX-License-Identifier: BSD-3-Clause
///////////////////////////////////////////////////////////////////////////////

#include "crosstabdlg.h"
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
    CrossTabDlg::CrossTabDlg(const ReportBuilder* reportBuilder,
                             const Analyses::CrossTabulation& analysis, wxWindow* parent,
                             const wxString& caption, const wxWindowID id, const wxPoint& pos,
                             const wxSize& size, const long style)
        : AnalysisDlg(reportBuilder, analysis.GetSourceDatasetName(), parent, caption, id, pos,
                      size, style),
          m_analysis(std::make_unique<Analyses::CrossTabulation>(analysis)),
          m_rowColumn(analysis.GetRowColumn()), m_columnColumn(analysis.GetColumnColumn()),
          m_weightColumn(analysis.GetWeightColumn()), m_layerColumn(analysis.GetLayerColumn()),
          m_outputName(analysis.GetName()),
          m_cellValuesIndex(static_cast<int>(analysis.m_cellValues)),
          m_showTotals(analysis.m_showTotals), m_numericPrecision(analysis.m_numericPrecision),
          m_includeTests(analysis.m_includeTests), m_includeResiduals(analysis.m_includeResiduals),
          m_includePairwise(analysis.m_includePairwise)
        {
        // the spin controls can't go above the largest int
        const auto toSpinValue = [](const size_t minTotal)
        {
            return static_cast<int>(
                std::min<size_t>(minTotal, static_cast<size_t>(std::numeric_limits<int>::max())));
        };
        m_minRowTotal = toSpinValue(analysis.m_minRowTotal);
        m_minColumnTotal = toSpinValue(analysis.m_minColumnTotal);

        CreateControls();
        // drop the columns that are no longer in the dataset
        const auto dataset = GetSelectedDataset();
        if (dataset == nullptr || !IsTabulatable(*dataset, m_rowColumn))
            {
            m_rowColumn.clear();
            }
        if (dataset == nullptr || !IsTabulatable(*dataset, m_columnColumn))
            {
            m_columnColumn.clear();
            }
        if (dataset == nullptr || !IsWeight(*dataset, m_weightColumn))
            {
            m_weightColumn.clear();
            }
        if (dataset == nullptr || !IsLayer(*dataset, m_layerColumn))
            {
            m_layerColumn.clear();
            }
        UpdateVariableLabels();
        FinalizeControls();

        TransferDataToWindow();

        Centre();
        }

    //-------------------------------------------
    bool CrossTabDlg::IsTabulatable(const Data::Dataset& dataset, const wxString& column)
        {
        return dataset.GetCategoricalColumn(column) != dataset.GetCategoricalColumns().cend() ||
               dataset.GetContinuousColumn(column) != dataset.GetContinuousColumns().cend();
        }

    //-------------------------------------------
    bool CrossTabDlg::IsWeight(const Data::Dataset& dataset, const wxString& column)
        {
        return dataset.GetContinuousColumn(column) != dataset.GetContinuousColumns().cend();
        }

    //-------------------------------------------
    bool CrossTabDlg::IsLayer(const Data::Dataset& dataset, const wxString& column)
        {
        return dataset.GetCategoricalColumn(column) != dataset.GetCategoricalColumns().cend();
        }

    //-------------------------------------------
    std::vector<DataGuideParameter> CrossTabDlg::GetParameters()
        {
        const std::vector<Data::Dataset::ColumnImportType> tabulatedTypes{
            Data::Dataset::ColumnImportType::String, Data::Dataset::ColumnImportType::Numeric
        };

        // the order here is the order of the lists in the variable selection dialog
        return { { .m_name = _(L"Rows"),
                   .m_types = tabulatedTypes,
                   .m_requirement = DataGuideRequirement::Required,
                   .m_description = _(L"The values shown down the rows, such as each "
                                      "respondent's age group."),
                   .m_values = {},
                   .m_multiple = false,
                   .m_condition = wxString{},
                   .m_group = wxString{} },
                 { .m_name = _(L"Columns"),
                   .m_types = tabulatedTypes,
                   .m_requirement = DataGuideRequirement::Required,
                   .m_description = _(L"The values shown across the columns, such as each "
                                      "respondent's answer."),
                   .m_values = {},
                   .m_multiple = false,
                   .m_condition = wxString{},
                   .m_group = wxString{} },
                 { .m_name = _(L"Weight"),
                   .m_types = { Data::Dataset::ColumnImportType::Numeric },
                   .m_requirement = DataGuideRequirement::Optional,
                   .m_description = _(L"How many observations each row represents, such as a "
                                      "count of respondents. Without it, each row is counted "
                                      "once."),
                   .m_values = {},
                   .m_multiple = false,
                   .m_condition = wxString{},
                   .m_group = wxString{} },
                 { .m_name = _(L"Layer"),
                   .m_types = { Data::Dataset::ColumnImportType::String },
                   .m_requirement = DataGuideRequirement::Optional,
                   .m_description = _(L"Splits the data into strata, such as regions, for the "
                                      "Cochran–Mantel–Haenszel test. It is only used when the "
                                      "chi-square tests are included."),
                   .m_values = {},
                   .m_multiple = false,
                   .m_condition = wxString{},
                   .m_group = wxString{} } };
        }

    //-------------------------------------------
    DataGuide CrossTabDlg::GetDataGuide() const
        {
        DataGuide guide;
        guide.m_title = _(L"Cross Tabulation");
        guide.m_iconName = L"images/crosstab.svg";
        guide.m_summary = _(L"Counts how often each pairing of two columns' values occurs, "
                            "with optional chi-square tests of whether the two are related.");
        guide.m_requirements =
            _(L"One row per observation, holding its row and column values and, optionally, "
              "how many observations it represents. The order of the rows does not matter.");
        guide.m_shape = DataGuideShape::Long;
        guide.m_parameters = GetParameters();

        DataGuideExample survey;
        survey.m_title = _(L"Example: survey answers by age group");
        survey.m_columns = { { _(L"Age Group"), _(L"Rows") },
                             { _(L"Answer"), _(L"Columns") },
                             { _(L"Respondents"), _(L"Weight") },
                             { _(L"Region"), _(L"Layer") } };
        survey.m_rows = {
            { L"18–34", _(L"Yes"), L"42", _(L"North") }, { L"18–34", _(L"No"), L"17", _(L"North") },
            { L"35+", _(L"Yes"), L"28", _(L"North") },   { L"35+", _(L"No"), L"35", _(L"North") },
            { L"18–34", _(L"Yes"), L"36", _(L"South") }, { L"35+", _(L"No"), L"40", _(L"South") }
        };
        guide.m_examples = { std::move(survey) };

        guide.m_missingData = {
            _(L"Missing row or column values are counted in a Missing row (or column), shown "
              "after the other values. The tests, residuals, and pairwise comparisons leave "
              "them out."),
            _(L"Rows with a missing, negative, or too large weight are left out."),
            _(L"Observations missing their layer are left out of the Cochran–Mantel–Haenszel "
              "test.")
        };
        guide.m_notes = {
            _(L"With a weight, each row is counted as many times as its weight (rounded to a "
              "whole number)."),
            _(L"The adjusted residuals show which cells have more (positive) or fewer "
              "(negative) observations than expected if the rows and columns were unrelated."),
            _(L"The pairwise comparisons test whether each pair of rows has a different "
              "proportion (e.g., pass rate). They need exactly two columns, and their p-values "
              "are adjusted for the number of comparisons with Holm's method.")
        };
        return guide;
        }

    //-------------------------------------------
    void CrossTabDlg::CreateControls()
        {
        AnalysisDlg::CreateControls(_(L"Cross Tabulation"));

        auto* optionsPage = GetOptionsPage();
        auto* optionsSizer = optionsPage->GetSizer();

        // row and column selection
        auto* varButton = new wxButton(optionsPage, wxID_ANY, _(L"Select Variables..."));
        optionsSizer->Add(varButton, wxSizerFlags{}.Border(wxLEFT | wxRIGHT));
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
        m_rowLabel = addVarLabel(_(L"Rows:"));
        m_columnLabel = addVarLabel(_(L"Columns:"));
        m_weightLabel = addVarLabel(_(L"Weight:"));
        m_layerLabel = addVarLabel(_(L"Layer:"));
        optionsSizer->Add(varsSizer, wxSizerFlags{}.Expand().Border());

        // cell values (in the same order as CrossTabValue) and totals
        auto* optionsBox = new wxStaticBoxSizer(wxVERTICAL, optionsPage, _(L"Options"));
        auto* optionsGrid = new wxFlexGridSizer(
            2, wxSize{ wxSizerFlags::GetDefaultBorder() * 2, wxSizerFlags::GetDefaultBorder() });
        optionsGrid->Add(new wxStaticText(optionsBox->GetStaticBox(), wxID_ANY, _(L"Cell values:")),
                         wxSizerFlags{}.CenterVertical());
        const wxArrayString cellValueChoices{ _(L"Counts"), _(L"Percent of each row"),
                                              _(L"Percent of each column"),
                                              _(L"Percent of total") };
        optionsGrid->Add(new wxChoice(optionsBox->GetStaticBox(), wxID_ANY, wxDefaultPosition,
                                      wxDefaultSize, cellValueChoices, 0,
                                      wxGenericValidator{ &m_cellValuesIndex }),
                         wxSizerFlags{}.CenterVertical());

        // minimum totals (0 removes nothing)
        const auto addMinimumTotal =
            [optionsBox, optionsGrid](const wxString& caption, int& minTotal)
        {
            optionsGrid->Add(new wxStaticText(optionsBox->GetStaticBox(), wxID_ANY, caption),
                             wxSizerFlags{}.CenterVertical());
            auto* minTotalSpin = new wxSpinCtrl(optionsBox->GetStaticBox(), wxID_ANY, wxString{},
                                                wxDefaultPosition, wxDefaultSize, wxSP_ARROW_KEYS,
                                                0, std::numeric_limits<int>::max(), 0);
            minTotalSpin->SetValidator(wxGenericValidator{ &minTotal });
            optionsGrid->Add(minTotalSpin, wxSizerFlags{}.CenterVertical());
        };
        addMinimumTotal(_(L"Remove rows with a total below:"), m_minRowTotal);
        addMinimumTotal(_(L"Remove columns with a total below:"), m_minColumnTotal);

        // the decimal places of the cell percentages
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

        optionsBox->Add(new wxCheckBox(optionsBox->GetStaticBox(), wxID_ANY, _(L"Show totals"),
                                       wxDefaultPosition, wxDefaultSize, 0,
                                       wxGenericValidator{ &m_showTotals }),
                        wxSizerFlags{}.Border());
        optionsBox->Add(new wxCheckBox(optionsBox->GetStaticBox(), wxID_ANY,
                                       _(L"Include chi-square tests"), wxDefaultPosition,
                                       wxDefaultSize, 0, wxGenericValidator{ &m_includeTests }),
                        wxSizerFlags{}.Border(wxLEFT | wxRIGHT | wxBOTTOM));
        optionsBox->Add(new wxCheckBox(optionsBox->GetStaticBox(), wxID_ANY,
                                       _(L"Include adjusted residuals"), wxDefaultPosition,
                                       wxDefaultSize, 0, wxGenericValidator{ &m_includeResiduals }),
                        wxSizerFlags{}.Border(wxLEFT | wxRIGHT | wxBOTTOM));
        optionsBox->Add(new wxCheckBox(optionsBox->GetStaticBox(), wxID_ANY,
                                       _(L"Include pairwise comparisons"), wxDefaultPosition,
                                       wxDefaultSize, 0, wxGenericValidator{ &m_includePairwise }),
                        wxSizerFlags{}.Border(wxLEFT | wxRIGHT | wxBOTTOM));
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
                        [this]([[maybe_unused]] wxCommandEvent&) { OnSelectVariables(); });
        }

    //-------------------------------------------
    void CrossTabDlg::OnDatasetChanged()
        {
        m_rowColumn.clear();
        m_columnColumn.clear();
        m_weightColumn.clear();
        m_layerColumn.clear();
        UpdateVariableLabels();
        }

    //-------------------------------------------
    void CrossTabDlg::OnSelectVariables()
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

        const auto asDefaults = [](const wxString& variable)
        { return variable.empty() ? std::vector<wxString>{} : std::vector<wxString>{ variable }; };

        const auto params = GetParameters();
        VariableSelectDlg dlg(this, columnInfo,
                              { MakeVariableList(params[0], asDefaults(m_rowColumn)),
                                MakeVariableList(params[1], asDefaults(m_columnColumn)),
                                MakeVariableList(params[2], asDefaults(m_weightColumn)),
                                MakeVariableList(params[3], asDefaults(m_layerColumn)) });
        if (dlg.ShowModal() != wxID_OK)
            {
            return;
            }

        const auto firstSelected = [&dlg](const size_t list)
        {
            const auto vars = dlg.GetSelectedVariables(list);
            return vars.empty() ? wxString{} : vars.front();
        };
        m_rowColumn = firstSelected(0);
        m_columnColumn = firstSelected(1);
        m_weightColumn = firstSelected(2);
        m_layerColumn = firstSelected(3);
        UpdateVariableLabels();
        }

    //-------------------------------------------
    void CrossTabDlg::UpdateVariableLabels()
        {
        m_rowLabel->SetLabel(m_rowColumn);
        m_columnLabel->SetLabel(m_columnColumn);
        // the weight and layer are optional, so empty ones are shown as such
        m_weightLabel->SetLabel(m_weightColumn.empty() ? _(L"(none)") : m_weightColumn);
        m_layerLabel->SetLabel(m_layerColumn.empty() ? _(L"(none)") : m_layerColumn);
        Layout();
        }

    //-------------------------------------------
    bool CrossTabDlg::TransferDataFromWindow()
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
        if (m_rowColumn.empty() || m_columnColumn.empty())
            {
            wxMessageBox(_(L"Please select a row and a column variable."),
                         _(L"Variable Not Specified"), wxOK | wxICON_WARNING, this);
            return false;
            }
        for (const auto& column : { m_rowColumn, m_columnColumn })
            {
            if (!IsTabulatable(*dataset, column))
                {
                wxMessageBox(
                    wxString::Format(_(L"'%s': column not found in the selected dataset."), column),
                    _(L"Column Not Found"), wxOK | wxICON_WARNING, this);
                return false;
                }
            }
        if (!m_weightColumn.empty() && !IsWeight(*dataset, m_weightColumn))
            {
            wxMessageBox(wxString::Format(_(L"'%s': continuous column not found in the selected "
                                            "dataset."),
                                          m_weightColumn),
                         _(L"Column Not Found"), wxOK | wxICON_WARNING, this);
            return false;
            }
        if (!m_layerColumn.empty() && !IsLayer(*dataset, m_layerColumn))
            {
            wxMessageBox(wxString::Format(_(L"'%s': categorical column not found in the selected "
                                            "dataset."),
                                          m_layerColumn),
                         _(L"Column Not Found"), wxOK | wxICON_WARNING, this);
            return false;
            }

        m_outputName.Trim(true).Trim(false);
        if (m_outputName.empty())
            {
            m_outputName = wxString::Format(_(L"%s (Cross Tabulation)"), GetSelectedDatasetName());
            }
        return true;
        }

    //-------------------------------------------
    std::unique_ptr<Analyses::CrossTabulation> CrossTabDlg::GetAnalysis() const
        {
        auto analysis = std::make_unique<Analyses::CrossTabulation>(*m_analysis);
        analysis->SetName(m_outputName);
        if (const wxString datasetName{ GetSelectedDatasetName() }; !datasetName.empty())
            {
            analysis->SetSourceDatasetName(datasetName);
            }
        analysis->SetRowColumn(m_rowColumn);
        analysis->SetColumnColumn(m_columnColumn);
        analysis->SetWeightColumn(m_weightColumn);
        analysis->SetLayerColumn(m_layerColumn);
        analysis->m_includeTests = m_includeTests;
        analysis->m_includeResiduals = m_includeResiduals;
        analysis->m_includePairwise = m_includePairwise;
        analysis->m_cellValues = static_cast<CrossTabValue>(m_cellValuesIndex);
        analysis->m_showTotals = m_showTotals;
        analysis->m_minRowTotal = static_cast<size_t>(std::max(0, m_minRowTotal));
        analysis->m_minColumnTotal = static_cast<size_t>(std::max(0, m_minColumnTotal));
        analysis->m_numericPrecision =
            std::clamp(m_numericPrecision, 0, Data::CrossTabulation::MAX_NUMERIC_PRECISION);
        return analysis;
        }
    } // namespace Wisteria::UI
