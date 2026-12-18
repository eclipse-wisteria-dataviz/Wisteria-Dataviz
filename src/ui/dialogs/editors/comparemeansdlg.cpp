///////////////////////////////////////////////////////////////////////////////
// Name:        comparemeansdlg.cpp
// Author:      Blake Madden
// Copyright:   (c) 2005-2026 Blake Madden
// License:     3-Clause BSD license
// SPDX-License-Identifier: BSD-3-Clause
///////////////////////////////////////////////////////////////////////////////

#include "comparemeansdlg.h"
#include "../../../base/settings.h"
#include "../variableselectdlg.h"
#include <utility>
#include <wx/valgen.h>

namespace Wisteria::UI
    {
    //-------------------------------------------
    CompareMeansDlg::CompareMeansDlg(const ReportBuilder* reportBuilder,
                                     const Analyses::CompareMeans& analysis, wxWindow* parent,
                                     const wxString& caption, const wxWindowID id,
                                     const wxPoint& pos, const wxSize& size, const long style)
        : AnalysisDlg(reportBuilder, analysis.GetSourceDatasetName(), parent, caption, id, pos,
                      size, style),
          m_analysis(std::make_unique<Analyses::CompareMeans>(analysis)),
          m_column(analysis.GetColumn()), m_groupColumns(analysis.GetGroupColumns()),
          m_outputName(analysis.GetName()), m_includeN(analysis.m_includeN),
          m_includeMean(analysis.m_includeMean), m_includeStdDev(analysis.m_includeStdDev),
          m_repeatGroupLabels(analysis.m_repeatGroupLabels)
        {
        CreateControls();
        if (const auto dataset = GetSelectedDataset(); dataset != nullptr)
            {
            // drop the columns that are no longer in the dataset
            if (!m_column.empty() &&
                dataset->GetContinuousColumn(m_column) == dataset->GetContinuousColumns().cend())
                {
                m_column.clear();
                }
            std::erase_if(m_groupColumns,
                          [&dataset](const auto& column)
                          {
                              return dataset->GetCategoricalColumn(column) ==
                                     dataset->GetCategoricalColumns().cend();
                          });
            }
        else
            {
            m_column.clear();
            m_groupColumns.clear();
            }
        // the analysis ignores layers past the most allowed (and warns about them)
        if (m_groupColumns.size() > MAX_LAYERS)
            {
            m_groupColumns.resize(MAX_LAYERS);
            }
        UpdateColumnsLabel();
        FinalizeControls();

        TransferDataToWindow();

        Centre();
        }

    //-------------------------------------------
    std::vector<DataGuideParameter> CompareMeansDlg::GetParameters()
        {
        // the order here is the order of the lists in the variable selection dialog
        std::vector<DataGuideParameter> params{
            { .m_name = _(L"Column"),
              .m_types = { Data::Dataset::ColumnImportType::Numeric },
              .m_requirement = DataGuideRequirement::Required,
              .m_description = _(L"The measurement whose mean is compared across the groups."),
              .m_values = {},
              .m_multiple = false,
              .m_condition = wxString{},
              .m_group = wxString{} }
        };
        for (size_t layer = 0; layer < MAX_LAYERS; ++layer)
            {
            params.push_back(
                { // TRANSLATORS: %zu is the number of a grouping layer (e.g., "Layer 2")
                  .m_name = wxString::Format(_(L"Layer %zu"), layer + 1),
                  .m_types = { Data::Dataset::ColumnImportType::String },
                  .m_requirement = (layer == 0) ? DataGuideRequirement::Required :
                                                  DataGuideRequirement::Optional,
                  .m_description =
                      (layer == 0) ?
                          _(L"The outermost groups, such as each school.") :
                          _(L"Splits each group of the layer above it into smaller groups, such "
                            "as each grade within a school."),
                  .m_values = {},
                  .m_multiple = false,
                  .m_condition = wxString{},
                  .m_group = wxString{} });
            }
        return params;
        }

    //-------------------------------------------
    DataGuide CompareMeansDlg::GetDataGuide() const
        {
        DataGuide guide;
        guide.m_title = _(L"Compare Means");
        guide.m_iconName = L"images/means.svg";
        guide.m_summary = _(L"Compares a measurement's mean and standard deviation across "
                            "groups, which can be nested inside each other.");
        guide.m_requirements =
            _(L"One row per observation, holding the measurement and the groups that the "
              "observation belongs to. The order of the rows does not matter.");
        guide.m_shape = DataGuideShape::Long;
        guide.m_parameters = GetParameters();

        // TRANSLATORS: %zu is the nesting level of a grouping column (e.g., "Layer 1")
        const wxString layerLabel{ _(L"Layer %zu") };

        DataGuideExample scores;
        scores.m_title = _(L"Example: reading scores by school and grade");
        scores.m_columns = { { _(L"Score"), _(L"Column") },
                             { _(L"School"), wxString::Format(layerLabel, size_t{ 1 }) },
                             { _(L"Grade"), wxString::Format(layerLabel, size_t{ 2 }) } };
        scores.m_rows = { { L"81", _DT(L"Bayside High"), L"11" },
                          { L"74", _DT(L"Bayside High"), L"11" },
                          { L"88", _DT(L"Bayside High"), L"12" },
                          { L"69", _DT(L"West Beverly High"), L"11" },
                          { L"92", _DT(L"West Beverly High"), L"12" },
                          { L"", _DT(L"West Beverly High"), L"12" } };
        guide.m_examples = { std::move(scores) };

        guide.m_missingData = {
            _(L"A missing value in the measurement is left out of its group's statistics."),
            _(L"Observations missing a group are placed in a Missing group, shown after the "
              "other groups.")
        };
        guide.m_notes = {
            _(L"Each layer adds a Total row for its groups, and a grand Total row is shown last."),
            _(L"The standard deviation is the sample standard deviation (N − 1). A statistic "
              "that cannot be calculated is left empty.")
        };
        return guide;
        }

    //-------------------------------------------
    void CompareMeansDlg::CreateControls()
        {
        AnalysisDlg::CreateControls(_(L"Compare Means"));

        auto* optionsPage = GetOptionsPage();
        auto* optionsSizer = optionsPage->GetSizer();

        // column and layer selection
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
        m_columnLabel = addVarLabel(_(L"Column:"));
        m_groupsLabel = addVarLabel(_(L"Layers:"));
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
        addStatCheckBox(_(L"Mean"), &m_includeMean);
        addStatCheckBox(_(L"Standard deviation"), &m_includeStdDev);
        statsBox->Add(statsGrid, wxSizerFlags{}.Expand().Border());
        optionsSizer->Add(statsBox, wxSizerFlags{}.Border());

        // layout of the results
        auto* optionsBox = new wxStaticBoxSizer(wxVERTICAL, optionsPage, _(L"Options"));
        optionsBox->Add(new wxCheckBox(optionsBox->GetStaticBox(), wxID_ANY,
                                       _(L"Repeat group labels on every row"), wxDefaultPosition,
                                       wxDefaultSize, 0,
                                       wxGenericValidator{ &m_repeatGroupLabels }),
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

        colButton->Bind(wxEVT_BUTTON,
                        [this]([[maybe_unused]] wxCommandEvent&) { OnSelectColumns(); });
        }

    //-------------------------------------------
    void CompareMeansDlg::OnDatasetChanged()
        {
        m_column.clear();
        m_groupColumns.clear();
        UpdateColumnsLabel();
        }

    //-------------------------------------------
    void CompareMeansDlg::OnSelectColumns()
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
        std::vector<VariableSelectDlg::VariableListInfo> variableLists{ MakeVariableList(
            params[0],
            m_column.empty() ? std::vector<wxString>{} : std::vector<wxString>{ m_column }) };
        for (size_t layer = 0; layer < MAX_LAYERS; ++layer)
            {
            variableLists.push_back(MakeVariableList(
                params[layer + 1], (layer < m_groupColumns.size()) ?
                                       std::vector<wxString>{ m_groupColumns[layer] } :
                                       std::vector<wxString>{}));
            }
        VariableSelectDlg dlg(this, columnInfo, variableLists);
        if (dlg.ShowModal() != wxID_OK)
            {
            return;
            }
        const auto columnVars = dlg.GetSelectedVariables(0);
        m_column = columnVars.empty() ? wxString{} : columnVars.front();
        // empty layers are skipped, so the layers stay in order without gaps
        m_groupColumns.clear();
        for (size_t layer = 0; layer < MAX_LAYERS; ++layer)
            {
            const auto layerVars = dlg.GetSelectedVariables(layer + 1);
            if (!layerVars.empty())
                {
                m_groupColumns.push_back(layerVars.front());
                }
            }
        UpdateColumnsLabel();
        }

    //-------------------------------------------
    void CompareMeansDlg::UpdateColumnsLabel()
        {
        m_columnLabel->SetLabel(m_column);
        wxString layers;
        for (const auto& name : m_groupColumns)
            {
            if (!layers.empty())
                {
                layers += L" › ";
                }
            layers += name;
            }
        m_groupsLabel->SetLabel(layers.empty() ? _(L"(none)") : layers);
        m_groupsLabel->Wrap(FromDIP(400));
        Layout();
        }

    //-------------------------------------------
    bool CompareMeansDlg::TransferDataFromWindow()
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
            wxMessageBox(_(L"Please select a column."), _(L"No Column"), wxOK | wxICON_WARNING,
                         this);
            return false;
            }
        if (m_groupColumns.empty())
            {
            wxMessageBox(_(L"Please select at least one layer to group by."), _(L"No Layers"),
                         wxOK | wxICON_WARNING, this);
            return false;
            }
        if (dataset->GetContinuousColumn(m_column) == dataset->GetContinuousColumns().cend())
            {
            wxMessageBox(
                wxString::Format(_(L"'%s': column not found in the selected dataset."), m_column),
                _(L"Column Not Found"), wxOK | wxICON_WARNING, this);
            return false;
            }
        for (const auto& column : m_groupColumns)
            {
            if (dataset->GetCategoricalColumn(column) == dataset->GetCategoricalColumns().cend())
                {
                wxMessageBox(
                    wxString::Format(_(L"'%s': column not found in the selected dataset."), column),
                    _(L"Column Not Found"), wxOK | wxICON_WARNING, this);
                return false;
                }
            }
        if (!(m_includeN || m_includeMean || m_includeStdDev))
            {
            wxMessageBox(_(L"Please select at least one statistic."), _(L"No Statistics"),
                         wxOK | wxICON_WARNING, this);
            return false;
            }

        m_outputName.Trim(true).Trim(false);
        if (m_outputName.empty())
            {
            m_outputName = wxString::Format(_(L"%s (Compare Means)"), GetSelectedDatasetName());
            }
        return true;
        }

    //-------------------------------------------
    std::unique_ptr<Analyses::CompareMeans> CompareMeansDlg::GetAnalysis() const
        {
        auto analysis = std::make_unique<Analyses::CompareMeans>(*m_analysis);
        analysis->SetName(m_outputName);
        if (const wxString datasetName{ GetSelectedDatasetName() }; !datasetName.empty())
            {
            analysis->SetSourceDatasetName(datasetName);
            }
        analysis->SetColumn(m_column);
        analysis->SetGroupColumns(m_groupColumns);
        analysis->m_includeN = m_includeN;
        analysis->m_includeMean = m_includeMean;
        analysis->m_includeStdDev = m_includeStdDev;
        analysis->m_repeatGroupLabels = m_repeatGroupLabels;
        return analysis;
        }
    } // namespace Wisteria::UI
