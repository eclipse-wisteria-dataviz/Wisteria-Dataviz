///////////////////////////////////////////////////////////////////////////////
// Name:        comparemeansdlg.cpp
// Author:      Blake Madden
// Copyright:   (c) 2005-2026 Blake Madden
// License:     3-Clause BSD license
// SPDX-License-Identifier: BSD-3-Clause
///////////////////////////////////////////////////////////////////////////////

#include "comparemeansdlg.h"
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
        : DialogWithHelp(parent, id, caption, pos, size, style), m_reportBuilder(reportBuilder),
          m_analysis(std::make_unique<Analyses::CompareMeans>(analysis)),
          m_column(analysis.GetColumn()), m_groupColumns(analysis.GetGroupColumns()),
          m_outputName(analysis.GetName()), m_includeN(analysis.m_includeN),
          m_includeMean(analysis.m_includeMean), m_includeStdDev(analysis.m_includeStdDev),
          m_repeatGroupLabels(analysis.m_repeatGroupLabels)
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

        TransferDataToWindow();

        SetMinSize(FromDIP(wxSize{ 450, 350 }));
        Fit();
        Centre();
        }

    //-------------------------------------------
    void CompareMeansDlg::CreateControls()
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

        // column and layer selection
        auto* colButton = new wxButton(this, wxID_ANY, _(L"Select Variables..."));
        mainSizer->Add(colButton, wxSizerFlags{}.Border(wxLEFT | wxRIGHT));
        auto* varsSizer = new wxFlexGridSizer(
            2, wxSize{ wxSizerFlags::GetDefaultBorder(), wxSizerFlags::GetDefaultBorder() });
        varsSizer->AddGrowableCol(1, 1);
        const auto addVarLabel = [this, varsSizer](const wxString& header)
        {
            auto* headerLabel = new wxStaticText(this, wxID_ANY, header);
            headerLabel->SetFont(headerLabel->GetFont().Bold());
            varsSizer->Add(headerLabel);
            auto* valueLabel = new wxStaticText(this, wxID_ANY, wxString{});
            valueLabel->SetForegroundColour(wxColour{ 0, 102, 204 });
            varsSizer->Add(valueLabel, wxSizerFlags{ 1 });
            return valueLabel;
        };
        m_columnLabel = addVarLabel(_(L"Column:"));
        m_groupsLabel = addVarLabel(_(L"Layers:"));
        mainSizer->Add(varsSizer, wxSizerFlags{}.Expand().Border());

        // statistics to include
        auto* statsBox = new wxStaticBoxSizer(wxVERTICAL, this, _(L"Statistics"));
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
        mainSizer->Add(statsBox, wxSizerFlags{}.Expand().Border());

        // layout of the results
        auto* optionsBox = new wxStaticBoxSizer(wxVERTICAL, this, _(L"Options"));
        optionsBox->Add(new wxCheckBox(optionsBox->GetStaticBox(), wxID_ANY,
                                       _(L"Repeat group labels on every row"), wxDefaultPosition,
                                       wxDefaultSize, 0,
                                       wxGenericValidator{ &m_repeatGroupLabels }),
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
        colButton->Bind(wxEVT_BUTTON,
                        [this]([[maybe_unused]] wxCommandEvent&) { OnSelectColumns(); });
        }

    //-------------------------------------------
    std::shared_ptr<const Data::Dataset> CompareMeansDlg::GetSelectedDataset() const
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
    void CompareMeansDlg::OnDatasetChanged()
        {
        m_datasetChoice->GetValidator()->TransferFromWindow();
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

        using VLI = VariableSelectDlg::VariableListInfo;
        std::vector<VLI> variableLists{
            VLI{}
                .Label(_(L"Column"))
                .SingleSelection(true)
                .Required(true)
                .AcceptedTypes({ Data::Dataset::ColumnImportType::Numeric })
                .DefaultVariables(m_column.empty() ? std::vector<wxString>{} :
                                                     std::vector<wxString>{ m_column })
        };
        for (size_t layer = 0; layer < MAX_LAYERS; ++layer)
            {
            variableLists.push_back(
                VLI{} // TRANSLATORS: %zu is the number of a grouping layer (e.g., "Layer 2")
                    .Label(wxString::Format(_(L"Layer %zu"), layer + 1))
                    .SingleSelection(true)
                    .Required(layer == 0)
                    .AcceptedTypes({ Data::Dataset::ColumnImportType::String })
                    .DefaultVariables((layer < m_groupColumns.size()) ?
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
            m_outputName = wxString::Format(_(L"%s (Compare Means)"),
                                            m_datasetNames[static_cast<size_t>(m_datasetIndex)]);
            }
        return true;
        }

    //-------------------------------------------
    std::unique_ptr<Analyses::CompareMeans> CompareMeansDlg::GetAnalysis() const
        {
        auto analysis = std::make_unique<Analyses::CompareMeans>(*m_analysis);
        analysis->SetName(m_outputName);
        if (m_datasetIndex >= 0 && std::cmp_less(m_datasetIndex, m_datasetNames.size()))
            {
            analysis->SetSourceDatasetName(m_datasetNames[static_cast<size_t>(m_datasetIndex)]);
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
