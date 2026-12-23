///////////////////////////////////////////////////////////////////////////////
// Name:        recodedlg.cpp
// Author:      Blake Madden
// Copyright:   (c) 2005-2026 Blake Madden
// License:     3-Clause BSD license
// SPDX-License-Identifier: BSD-3-Clause
///////////////////////////////////////////////////////////////////////////////

#include "recodedlg.h"
#include <algorithm>
#include <memory>
#include <utility>
#include <wx/numformatter.h>
#include <wx/regex.h>
#include <wx/valgen.h>

namespace Wisteria::UI
    {
    //-------------------------------------------
    RecodeDlg::RecodeDlg(const ReportBuilder* reportBuilder, const wxString& datasetName,
                         wxWindow* parent, const wxWindowID id, const wxPoint& pos,
                         const wxSize& size, const long style)
        : DialogWithHelp(parent, id, _(L"Recode Column"), pos, size, style),
          m_reportBuilder(reportBuilder)
        {
        Init(datasetName);
        }

    //-------------------------------------------
    RecodeDlg::RecodeDlg(const ReportBuilder* reportBuilder, const wxString& datasetName,
                         const ReportBuilder::DatasetMutateCategoricalColumn& mutation,
                         wxWindow* parent, const wxWindowID id, const wxPoint& pos,
                         const wxSize& size, const long style)
        : DialogWithHelp(parent, id, _(L"Edit Recode"), pos, size, style),
          m_reportBuilder(reportBuilder), m_editedMutation(mutation),
          m_outputType(mutation.m_sourceColumn.CmpNoCase(mutation.m_targetColumn) == 0 ?
                           OutputType::SameColumn :
                           OutputType::NewColumn),
          m_keepUnlisted(mutation.m_keepUnmatched)
        {
        Init(datasetName);
        }

    //-------------------------------------------
    void RecodeDlg::Init(const wxString& datasetName)
        {
        if (m_reportBuilder != nullptr)
            {
            for (const auto& [name, dataset] : m_reportBuilder->GetDatasets())
                {
                if (m_datasetIndex == wxNOT_FOUND || name.CmpNoCase(datasetName) == 0)
                    {
                    m_datasetIndex = static_cast<int>(m_datasetNames.size());
                    }
                m_datasetNames.push_back(name);
                }
            }

        CreateControls();
        PopulateColumns();
        UpdateOutputControls();

        SetMinSize(FromDIP(wxSize{ 450, 500 }));
        SetSize(FromDIP(wxSize{ 550, 600 }));
        Centre();
        }

    //-------------------------------------------
    void RecodeDlg::CreateControls()
        {
        auto* mainSizer = new wxBoxSizer(wxVERTICAL);

        auto* sourceSizer = new wxFlexGridSizer(
            2, wxSize{ wxSizerFlags::GetDefaultBorder() * 2, wxSizerFlags::GetDefaultBorder() });
        sourceSizer->AddGrowableCol(1, 1);

        sourceSizer->Add(new wxStaticText(this, wxID_ANY, _(L"Dataset:")),
                         wxSizerFlags{}.CenterVertical());
        m_datasetChoice = new wxChoice(this, wxID_ANY, wxDefaultPosition, wxDefaultSize, 0, nullptr,
                                       0, wxGenericValidator(&m_datasetIndex));
        for (const auto& name : m_datasetNames)
            {
            m_datasetChoice->Append(name);
            }
        m_datasetChoice->SetSelection(m_datasetIndex);
        sourceSizer->Add(m_datasetChoice, wxSizerFlags{}.Expand());

        sourceSizer->Add(new wxStaticText(this, wxID_ANY, _(L"Column:")),
                         wxSizerFlags{}.CenterVertical());
        m_columnChoice = new wxChoice(this, wxID_ANY, wxDefaultPosition, wxDefaultSize, 0, nullptr,
                                      0, wxGenericValidator(&m_columnIndex));
        sourceSizer->Add(m_columnChoice, wxSizerFlags{}.Expand());
        mainSizer->Add(sourceSizer, wxSizerFlags{}.Expand().Border());

        // values
        auto* valuesBox = new wxStaticBoxSizer(wxVERTICAL, this, _(L"Values"));
        m_valuesGrid = new wxGrid(valuesBox->GetStaticBox(), wxID_ANY);
        m_valuesGrid->CreateGrid(0, GridColumn::GRID_COLUMN_COUNT);
        m_valuesGrid->SetColLabelValue(GridColumn::OldValue, _(L"Old Value"));
        m_valuesGrid->SetColLabelValue(GridColumn::Count, _(L"Count"));
        m_valuesGrid->SetColLabelValue(GridColumn::NewValue, _(L"New Value"));
        m_valuesGrid->HideRowLabels();
        m_valuesGrid->DisableDragRowSize();
        m_valuesGrid->SetColSize(GridColumn::OldValue, FromDIP(190));
        m_valuesGrid->SetColSize(GridColumn::Count, FromDIP(70));
        m_valuesGrid->SetColSize(GridColumn::NewValue, FromDIP(190));
        for (const auto col : { GridColumn::OldValue, GridColumn::Count })
            {
            auto* attr = new wxGridCellAttr;
            attr->SetReadOnly();
            if (col == GridColumn::Count)
                {
                attr->SetAlignment(wxALIGN_RIGHT, wxALIGN_CENTRE);
                }
            m_valuesGrid->SetColAttr(col, attr);
            }
        m_valuesGrid->SetMinSize(FromDIP(wxSize{ 400, 200 }));
        valuesBox->Add(m_valuesGrid, wxSizerFlags{ 1 }.Expand().Border());
        auto* valuesNote =
            new wxStaticText(valuesBox->GetStaticBox(), wxID_ANY,
                             _(L"Enter the same new value for multiple rows to combine them.\n"
                               "Clear a new value to set it to missing data."));
        valuesNote->SetForegroundColour(wxSystemSettings::GetColour(wxSYS_COLOUR_GRAYTEXT));
        valuesBox->Add(valuesNote, wxSizerFlags{}.Border(wxLEFT | wxBOTTOM));
        mainSizer->Add(valuesBox, wxSizerFlags{ 1 }.Expand().Border());

        // output
        wxArrayString outputChoices;
        outputChoices.Add(_(L"New column"));
        outputChoices.Add(_(L"Same column"));
        m_outputRadio =
            new wxRadioBox(this, wxID_ANY, _(L"Recode Into"), wxDefaultPosition, wxDefaultSize,
                           outputChoices, 0, wxRA_SPECIFY_COLS, wxGenericValidator(&m_outputType));
        mainSizer->Add(m_outputRadio, wxSizerFlags{}.Expand().Border());

        auto* nameSizer = new wxFlexGridSizer(
            2, wxSize{ wxSizerFlags::GetDefaultBorder() * 2, wxSizerFlags::GetDefaultBorder() });
        nameSizer->AddGrowableCol(1, 1);
        m_newNameLabel = new wxStaticText(this, wxID_ANY, _(L"New column name:"));
        nameSizer->Add(m_newNameLabel, wxSizerFlags{}.CenterVertical());
        m_newNameCtrl = new wxTextCtrl(this, wxID_ANY, wxString{}, wxDefaultPosition, wxDefaultSize,
                                       0, wxGenericValidator(&m_newColumnName));
        nameSizer->Add(m_newNameCtrl, wxSizerFlags{}.Expand());
        mainSizer->Add(nameSizer, wxSizerFlags{}.Expand().Border());

        m_keepUnlistedCheck =
            new wxCheckBox(this, wxID_ANY, _(L"Keep values that aren't listed"), wxDefaultPosition,
                           wxDefaultSize, 0, wxGenericValidator(&m_keepUnlisted));
        mainSizer->Add(m_keepUnlistedCheck, wxSizerFlags{}.Border());

        auto* buttonSizer = new wxBoxSizer(wxHORIZONTAL);
        if (!m_editedMutation.has_value())
            {
            auto* editRecodesButton = new wxButton(this, wxID_EDIT, _(L"Edit Recodes..."));
            editRecodesButton->Enable(HasRecodes());
            editRecodesButton->Bind(wxEVT_BUTTON,
                                    [this]([[maybe_unused]] wxCommandEvent&) { OnEditRecodes(); });
            buttonSizer->Add(editRecodesButton, wxSizerFlags{}.CenterVertical());
            }
        buttonSizer->Add(CreateStdDialogButtonSizer(wxOK | wxCANCEL | wxHELP),
                         wxSizerFlags{ 1 }.CenterVertical());
        mainSizer->Add(buttonSizer, wxSizerFlags{}.Expand().Border());

        SetSizer(mainSizer);

        // bind events
        m_datasetChoice->Bind(wxEVT_CHOICE,
                              [this]([[maybe_unused]] wxCommandEvent&)
                              {
                                  TransferDataFromWindow();
                                  PopulateColumns();
                              });
        m_columnChoice->Bind(wxEVT_CHOICE,
                             [this]([[maybe_unused]] wxCommandEvent&)
                             {
                                 TransferDataFromWindow();
                                 PopulateValues();
                             });
        m_outputRadio->Bind(wxEVT_RADIOBOX,
                            [this]([[maybe_unused]] wxCommandEvent&)
                            {
                                TransferDataFromWindow();
                                UpdateOutputControls();
                            });
        }

    //-------------------------------------------
    void RecodeDlg::OnEditRecodes()
        {
        // commit any value still being edited
        m_valuesGrid->DisableCellEditControl();
        if (HasChangedValues() &&
            wxMessageBox(_(L"The new values that you entered will be discarded. "
                           "Do you wish to continue?"),
                         _(L"Discard Changes"), wxYES_NO | wxICON_WARNING, this) != wxYES)
            {
            return;
            }
        EndModal(wxID_EDIT);
        }

    //-------------------------------------------
    bool RecodeDlg::HasRecodes() const
        {
        return m_reportBuilder != nullptr &&
               std::ranges::any_of(m_reportBuilder->GetDatasetTransformOptions(),
                                   [this](const auto& options)
                                   {
                                       return !options.second.m_mutateCategoricalColumns.empty() &&
                                              m_reportBuilder->GetDatasets().contains(
                                                  options.first);
                                   });
        }

    //-------------------------------------------
    void RecodeDlg::PopulateColumns()
        {
        m_columnNames.clear();
        m_columnChoice->Clear();
        if (m_editedMutation.has_value())
            {
            m_columnNames.push_back(m_editedMutation->m_sourceColumn);
            m_columnChoice->Append(m_editedMutation->m_sourceColumn);
            }
        else if (const auto dataset = GetSelectedDataset(); dataset != nullptr)
            {
            for (const auto& column : dataset->GetCategoricalColumns())
                {
                m_columnNames.push_back(column.GetName());
                m_columnChoice->Append(column.GetName());
                }
            }
        m_columnIndex = m_columnNames.empty() ? wxNOT_FOUND : 0;
        m_columnChoice->SetSelection(m_columnIndex);

        PopulateValues();
        }

    //-------------------------------------------
    void RecodeDlg::PopulateValues()
        {
        const wxGridUpdateLocker noUpdates{ m_valuesGrid };
        m_valuesGrid->DisableCellEditControl();
        if (m_valuesGrid->GetNumberRows() > 0)
            {
            m_valuesGrid->DeleteRows(0, m_valuesGrid->GetNumberRows());
            }
        m_labels.clear();
        m_newColumnName.clear();

        const auto dataset = GetSelectedDataset();
        const auto columnName = GetSelectedColumnName();
        std::vector<ValueRow> valueRows;
        if (m_editedMutation.has_value())
            {
            valueRows = GetEditedRows();
            m_newColumnName = m_editedMutation->m_targetColumn;
            }
        else if (dataset != nullptr && !columnName.empty())
            {
            const auto column = dataset->GetCategoricalColumn(columnName);
            if (column != dataset->GetCategoricalColumns().cend())
                {
                for (const auto& [label, count] : column->GetLabelCounts())
                    {
                    valueRows.push_back({ label, label, count });
                    }
                }
            // TRANSLATORS: %s is the name of the column being recoded
            m_newColumnName =
                dataset->GetUniqueColumnName(wxString::Format(_(L"%s (Recoded)"), columnName));
            }
        m_newNameCtrl->ChangeValue(m_newColumnName);

        m_valuesGrid->AppendRows(static_cast<int>(valueRows.size()));
        int row{ 0 };
        for (const auto& valueRow : valueRows)
            {
            m_labels.push_back(valueRow.m_label);
            m_valuesGrid->SetCellValue(row, GridColumn::OldValue,
                                       valueRow.m_label.empty() ? _(L"[missing data]") :
                                                                  valueRow.m_label);
            m_valuesGrid->SetCellValue(
                row, GridColumn::Count,
                wxNumberFormatter::ToString(static_cast<double>(valueRow.m_count), 0));
            m_valuesGrid->SetCellValue(row, GridColumn::NewValue, valueRow.m_newValue);
            ++row;
            }
        }

    //-------------------------------------------
    std::vector<RecodeDlg::ValueRow> RecodeDlg::GetEditedRows() const
        {
        std::vector<ValueRow> valueRows;
        if (!m_editedMutation.has_value())
            {
            return valueRows;
            }

        const bool keepUnmatched{ m_editedMutation->m_keepUnmatched ||
                                  m_outputType == OutputType::SameColumn };
        std::vector<std::pair<std::unique_ptr<wxRegEx>, wxString>> rules;
        for (const auto& [pattern, replacement] : m_editedMutation->m_replacements)
            {
            rules.emplace_back(std::make_unique<wxRegEx>(pattern), replacement);
            }
        for (const auto& [label, count] : m_editedMutation->m_sourceValues)
            {
            ValueRow valueRow{ label, keepUnmatched ? label : wxString{}, count };
            for (const auto& rule : rules)
                {
                if (rule.first->IsValid() && rule.first->Matches(label))
                    {
                    valueRow.m_newValue = rule.second;
                    break;
                    }
                }
            valueRows.push_back(std::move(valueRow));
            }

        // include values that are no longer in the data so that they aren't lost
        for (const auto& [pattern, replacement] : m_editedMutation->m_replacements)
            {
            const auto label = GetLabelFromPattern(pattern);
            if (label.has_value() &&
                std::ranges::none_of(valueRows, [&label](const auto& valueRow)
                                     { return valueRow.m_label == label.value(); }))
                {
                valueRows.push_back({ label.value(), replacement, 0 });
                }
            }
        return valueRows;
        }

    //-------------------------------------------
    std::optional<wxString> RecodeDlg::GetLabelFromPattern(const wxString& pattern)
        {
        if (pattern.length() < 2 || !pattern.StartsWith(L"^") || !pattern.EndsWith(L"$"))
            {
            return std::nullopt;
            }
        const auto quotedLabel = pattern.substr(1, pattern.length() - 2);
        wxString label;
        for (size_t i = 0; i < quotedLabel.length(); ++i)
            {
            if (quotedLabel[i] == L'\\' && i + 1 < quotedLabel.length())
                {
                ++i;
                }
            label += quotedLabel[i];
            }
        return (wxRegEx::QuoteMeta(label) == quotedLabel) ? std::optional<wxString>{ label } :
                                                            std::nullopt;
        }

    //-------------------------------------------
    void RecodeDlg::UpdateOutputControls()
        {
        // the columns can't be changed once created, as other items may be using them
        const bool isEditing{ m_editedMutation.has_value() };
        const bool isNewColumn{ m_outputType == OutputType::NewColumn };
        m_datasetChoice->Enable(!isEditing);
        m_columnChoice->Enable(!isEditing);
        m_outputRadio->Enable(!isEditing);
        m_newNameLabel->Enable(isNewColumn && !isEditing);
        m_newNameCtrl->Enable(isNewColumn && !isEditing);
        m_keepUnlistedCheck->Enable(isNewColumn);
        // unlisted values are always kept when recoding into the same column
        if (!isNewColumn)
            {
            m_keepUnlisted = true;
            m_keepUnlistedCheck->SetValue(m_keepUnlisted);
            }
        }

    //-------------------------------------------
    std::shared_ptr<const Data::Dataset> RecodeDlg::GetSelectedDataset() const
        {
        if (m_reportBuilder == nullptr)
            {
            return nullptr;
            }
        const auto& datasets = m_reportBuilder->GetDatasets();
        const auto foundDataset = datasets.find(GetSelectedDatasetName());
        return (foundDataset != datasets.cend()) ? foundDataset->second : nullptr;
        }

    //-------------------------------------------
    wxString RecodeDlg::GetSelectedDatasetName() const
        {
        return (m_datasetIndex >= 0 && std::cmp_less(m_datasetIndex, m_datasetNames.size())) ?
                   m_datasetNames[static_cast<size_t>(m_datasetIndex)] :
                   wxString{};
        }

    //-------------------------------------------
    wxString RecodeDlg::GetSelectedColumnName() const
        {
        return (m_columnIndex >= 0 && std::cmp_less(m_columnIndex, m_columnNames.size())) ?
                   m_columnNames[static_cast<size_t>(m_columnIndex)] :
                   wxString{};
        }

    //-------------------------------------------
    wxString RecodeDlg::GetNewValue(const size_t row) const
        {
        const auto newValue =
            m_valuesGrid->GetCellValue(static_cast<int>(row), GridColumn::NewValue);
        // an unedited value is used as-is
        return (newValue == m_labels[row]) ? newValue : newValue.Strip(wxString::both);
        }

    //-------------------------------------------
    bool RecodeDlg::HasChangedValues() const
        {
        for (size_t i = 0; i < m_labels.size(); ++i)
            {
            if (GetNewValue(i) != m_labels[i])
                {
                return true;
                }
            }
        return false;
        }

    //-------------------------------------------
    bool RecodeDlg::IsColumnEditedAfterRecode(const wxString& columnName) const
        {
        if (m_reportBuilder == nullptr)
            {
            return false;
            }
        const auto& allOptions = m_reportBuilder->GetDatasetTransformOptions();
        const auto options = allOptions.find(GetSelectedDatasetName());
        if (options == allOptions.cend())
            {
            return false;
            }
        const auto isColumn = [&columnName](const auto& command)
        { return command.m_column.CmpNoCase(columnName) == 0; };
        if (std::ranges::any_of(options->second.m_recodeREs, isColumn) ||
            std::ranges::any_of(options->second.m_collapseMins, isColumn) ||
            std::ranges::any_of(options->second.m_collapseExcepts, isColumn))
            {
            return true;
            }
        if (options->second.m_columnsSelect.empty())
            {
            return false;
            }
        const wxRegEx selectRE{ options->second.m_columnsSelect };
        return selectRE.IsValid() && !selectRE.Matches(columnName);
        }

    //-------------------------------------------
    ReportBuilder::DatasetMutateCategoricalColumn RecodeDlg::GetMutation() const
        {
        const bool isNewColumn{ m_outputType == OutputType::NewColumn };

        ReportBuilder::DatasetMutateCategoricalColumn mutation;
        mutation.m_sourceColumn = GetSelectedColumnName();
        mutation.m_targetColumn = m_editedMutation.has_value() ? m_editedMutation->m_targetColumn :
                                  isNewColumn                  ? m_newColumnName :
                                                                 mutation.m_sourceColumn;
        mutation.m_keepUnmatched = isNewColumn && m_keepUnlisted;

        // If unlisted values are kept, then nothing is needed after the last changed value.
        // The unchanged values before it are included to preserve the labels' order.
        size_t ruleCount{ m_labels.size() };
        if (!isNewColumn || m_keepUnlisted)
            {
            while (ruleCount > 0 && GetNewValue(ruleCount - 1) == m_labels[ruleCount - 1])
                {
                --ruleCount;
                }
            }
        for (size_t i = 0; i < ruleCount; ++i)
            {
            const auto newValue = GetNewValue(i);
            // missing data is already left as missing data
            if (m_labels[i].empty() && newValue.empty())
                {
                continue;
                }
            mutation.m_replacements.emplace_back(L"^" + wxRegEx::QuoteMeta(m_labels[i]) + L"$",
                                                 newValue);
            }
        return mutation;
        }

    //-------------------------------------------
    bool RecodeDlg::Validate()
        {
        // commit any value still being edited
        m_valuesGrid->DisableCellEditControl();
        if (!TransferDataFromWindow())
            {
            return false;
            }
        m_newColumnName.Trim(true).Trim(false);
        m_newNameCtrl->ChangeValue(m_newColumnName);

        const auto dataset = GetSelectedDataset();
        if (dataset == nullptr)
            {
            wxMessageBox(_(L"Please select a dataset."), _(L"No Dataset"), wxOK | wxICON_WARNING,
                         this);
            return false;
            }

        const auto columnName = GetSelectedColumnName();
        if (columnName.empty())
            {
            wxMessageBox(_(L"Please select a categorical column to recode."),
                         _(L"Column Not Specified"), wxOK | wxICON_WARNING, this);
            return false;
            }

        if (!HasChangedValues())
            {
            wxMessageBox(_(L"Please change at least one value."), _(L"No Changes"),
                         wxOK | wxICON_WARNING, this);
            return false;
            }

        if (m_editedMutation.has_value())
            {
            const bool hasCustomPatterns{ std::ranges::any_of(
                m_editedMutation->m_replacements, [](const auto& replacement)
                { return !GetLabelFromPattern(replacement.first).has_value(); }) };
            return !hasCustomPatterns ||
                   wxMessageBox(_(L"This recode uses regular expressions, which will be replaced "
                                  "with the values listed here. Do you wish to continue?"),
                                _(L"Replace Expressions"), wxYES_NO | wxICON_WARNING,
                                this) == wxYES;
            }

        const bool isNewColumn{ m_outputType == OutputType::NewColumn };
        if (isNewColumn && m_newColumnName.empty())
            {
            wxMessageBox(_(L"Please specify a name for the new column."), _(L"Name Required"),
                         wxOK | wxICON_WARNING, this);
            return false;
            }
        if (isNewColumn && dataset->ContainsColumn(m_newColumnName))
            {
            wxMessageBox(_(L"A column with this name already exists. "
                           "Please choose a different name."),
                         _(L"Duplicate Name"), wxOK | wxICON_WARNING, this);
            return false;
            }

        if (IsColumnEditedAfterRecode(columnName) ||
            (isNewColumn && IsColumnEditedAfterRecode(m_newColumnName)))
            {
            wxMessageBox(_(L"The project file has other commands which edit or remove this column "
                           "after it is recoded. Please edit the project file to recode it."),
                         _(L"Unable to Recode"), wxOK | wxICON_WARNING, this);
            return false;
            }

        return true;
        }
    } // namespace Wisteria::UI
