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
        : DialogWithHelp(parent, id, caption, pos, size, style), m_reportBuilder(reportBuilder),
          m_analysis(std::make_unique<Analyses::CrossTabulation>(analysis)),
          m_rowColumn(analysis.GetRowColumn()), m_columnColumn(analysis.GetColumnColumn()),
          m_weightColumn(analysis.GetWeightColumn()), m_layerColumn(analysis.GetLayerColumn()),
          m_outputName(analysis.GetName()),
          m_cellValuesIndex(static_cast<int>(analysis.m_cellValues)),
          m_showTotals(analysis.m_showTotals), m_numericPrecision(analysis.m_numericPrecision),
          m_includeTests(analysis.m_includeTests), m_includeResiduals(analysis.m_includeResiduals)
        {
        // the spin controls can't go above the largest int
        const auto toSpinValue = [](const size_t minTotal)
        {
            return static_cast<int>(
                std::min<size_t>(minTotal, static_cast<size_t>(std::numeric_limits<int>::max())));
        };
        m_minRowTotal = toSpinValue(analysis.m_minRowTotal);
        m_minColumnTotal = toSpinValue(analysis.m_minColumnTotal);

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

        TransferDataToWindow();

        SetMinSize(FromDIP(wxSize{ 450, 300 }));
        Fit();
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
    void CrossTabDlg::CreateControls()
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

        // row and column selection
        auto* varButton = new wxButton(this, wxID_ANY, _(L"Select Variables..."));
        mainSizer->Add(varButton, wxSizerFlags{}.Border(wxLEFT | wxRIGHT));
        auto* varsSizer = new wxFlexGridSizer(
            2, wxSize{ wxSizerFlags::GetDefaultBorder(), wxSizerFlags::GetDefaultBorder() });
        varsSizer->AddGrowableCol(1, 1);
        const auto addVarLabel = [this, varsSizer](const wxString& header)
        {
            auto* headerLabel = new wxStaticText(this, wxID_ANY, header);
            headerLabel->SetFont(headerLabel->GetFont().Bold());
            varsSizer->Add(headerLabel);
            auto* valueLabel = new wxStaticText(this, wxID_ANY, wxString{});
            valueLabel->SetForegroundColour(Wisteria::Settings::GetHighlightedLabelColor());
            varsSizer->Add(valueLabel, wxSizerFlags{ 1 });
            return valueLabel;
        };
        m_rowLabel = addVarLabel(_(L"Rows:"));
        m_columnLabel = addVarLabel(_(L"Columns:"));
        m_weightLabel = addVarLabel(_(L"Weight:"));
        m_layerLabel = addVarLabel(_(L"Layer:"));
        mainSizer->Add(varsSizer, wxSizerFlags{}.Expand().Border());

        // cell values (in the same order as CrossTabValue) and totals
        auto* optionsBox = new wxStaticBoxSizer(wxVERTICAL, this, _(L"Options"));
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
                        [this]([[maybe_unused]] wxCommandEvent&) { OnSelectVariables(); });
        }

    //-------------------------------------------
    std::shared_ptr<const Data::Dataset> CrossTabDlg::GetSelectedDataset() const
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
    void CrossTabDlg::OnDatasetChanged()
        {
        m_datasetChoice->GetValidator()->TransferFromWindow();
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

        using VLI = VariableSelectDlg::VariableListInfo;
        const std::vector<Data::Dataset::ColumnImportType> acceptedTypes{
            Data::Dataset::ColumnImportType::String, Data::Dataset::ColumnImportType::Numeric
        };
        VariableSelectDlg dlg(this, columnInfo,
                              { VLI{}
                                    .Label(_(L"Rows"))
                                    .SingleSelection(true)
                                    .Required(true)
                                    .AcceptedTypes(acceptedTypes)
                                    .DefaultVariables(asDefaults(m_rowColumn)),
                                VLI{}
                                    .Label(_(L"Columns"))
                                    .SingleSelection(true)
                                    .Required(true)
                                    .AcceptedTypes(acceptedTypes)
                                    .DefaultVariables(asDefaults(m_columnColumn)),
                                VLI{}
                                    .Label(_(L"Weight"))
                                    .SingleSelection(true)
                                    .Required(false)
                                    .AcceptedTypes({ Data::Dataset::ColumnImportType::Numeric })
                                    .DefaultVariables(asDefaults(m_weightColumn)),
                                VLI{}
                                    .Label(_(L"Layer"))
                                    .SingleSelection(true)
                                    .Required(false)
                                    .AcceptedTypes({ Data::Dataset::ColumnImportType::String })
                                    .DefaultVariables(asDefaults(m_layerColumn)) });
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
            m_outputName = wxString::Format(_(L"%s (Cross Tabulation)"),
                                            m_datasetNames[static_cast<size_t>(m_datasetIndex)]);
            }
        return true;
        }

    //-------------------------------------------
    std::unique_ptr<Analyses::CrossTabulation> CrossTabDlg::GetAnalysis() const
        {
        auto analysis = std::make_unique<Analyses::CrossTabulation>(*m_analysis);
        analysis->SetName(m_outputName);
        if (m_datasetIndex >= 0 && std::cmp_less(m_datasetIndex, m_datasetNames.size()))
            {
            analysis->SetSourceDatasetName(m_datasetNames[static_cast<size_t>(m_datasetIndex)]);
            }
        analysis->SetRowColumn(m_rowColumn);
        analysis->SetColumnColumn(m_columnColumn);
        analysis->SetWeightColumn(m_weightColumn);
        analysis->SetLayerColumn(m_layerColumn);
        analysis->m_includeTests = m_includeTests;
        analysis->m_includeResiduals = m_includeResiduals;
        analysis->m_cellValues = static_cast<CrossTabValue>(m_cellValuesIndex);
        analysis->m_showTotals = m_showTotals;
        analysis->m_minRowTotal = static_cast<size_t>(std::max(0, m_minRowTotal));
        analysis->m_minColumnTotal = static_cast<size_t>(std::max(0, m_minColumnTotal));
        analysis->m_numericPrecision =
            std::clamp(m_numericPrecision, 0, Data::CrossTabulation::MAX_NUMERIC_PRECISION);
        return analysis;
        }
    } // namespace Wisteria::UI
