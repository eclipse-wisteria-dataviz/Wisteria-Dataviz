///////////////////////////////////////////////////////////////////////////////
// Name:        renamecolumnsdlg.cpp
// Author:      Blake Madden
// Copyright:   (c) 2005-2026 Blake Madden
// License:     3-Clause BSD license
// SPDX-License-Identifier: BSD-3-Clause
///////////////////////////////////////////////////////////////////////////////

#include "renamecolumnsdlg.h"
#include "../datasetimportdlg.h"
#include <algorithm>
#include <wx/filedlg.h>
#include <wx/regex.h>
#include <wx/valgen.h>

namespace Wisteria::UI
    {
    //-------------------------------------------
    RenameColumnsDlg::RenameColumnsDlg(const ReportBuilder* reportBuilder,
                                       const wxString& datasetName, wxWindow* parent,
                                       const wxWindowID id, const wxPoint& pos, const wxSize& size,
                                       const long style)
        : DialogWithHelp(parent, id, _(L"Rename Columns from Dictionary"), pos, size, style),
          m_reportBuilder(reportBuilder)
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
        UpdatePreview();

        SetMinSize(FromDIP(wxSize{ 500, 500 }));
        SetSize(FromDIP(wxSize{ 650, 600 }));
        Centre();
        }

    //-------------------------------------------
    void RenameColumnsDlg::CreateControls()
        {
        auto* mainSizer = new wxBoxSizer(wxVERTICAL);

        auto* optionsSizer = new wxFlexGridSizer(
            2, wxSize{ wxSizerFlags::GetDefaultBorder() * 2, wxSizerFlags::GetDefaultBorder() });
        optionsSizer->AddGrowableCol(1, 1);

        optionsSizer->Add(new wxStaticText(this, wxID_ANY, _(L"Dataset:")),
                          wxSizerFlags{}.CenterVertical());
        m_datasetChoice = new wxChoice(this, wxID_ANY, wxDefaultPosition, wxDefaultSize, 0, nullptr,
                                       0, wxGenericValidator(&m_datasetIndex));
        for (const auto& name : m_datasetNames)
            {
            m_datasetChoice->Append(name);
            }
        m_datasetChoice->SetSelection(m_datasetIndex);
        optionsSizer->Add(m_datasetChoice, wxSizerFlags{}.Expand());

        optionsSizer->Add(new wxStaticText(this, wxID_ANY, _(L"Dictionary file:")),
                          wxSizerFlags{}.CenterVertical());
        auto* fileSizer = new wxBoxSizer(wxHORIZONTAL);
        m_filePathCtrl =
            new wxTextCtrl(this, wxID_ANY, wxString{}, wxDefaultPosition, wxDefaultSize,
                           wxTE_READONLY, wxGenericValidator(&m_dictionaryFilePath));
        fileSizer->Add(m_filePathCtrl, wxSizerFlags{ 1 }.CenterVertical());
        auto* browseButton = new wxButton(this, wxID_ANY, _(L"Browse..."));
        fileSizer->Add(browseButton, wxSizerFlags{}.CenterVertical().Border(wxLEFT));
        optionsSizer->Add(fileSizer, wxSizerFlags{}.Expand());

        optionsSizer->Add(new wxStaticText(this, wxID_ANY, _(L"Code column:")),
                          wxSizerFlags{}.CenterVertical());
        m_codeChoice = new wxChoice(this, wxID_ANY, wxDefaultPosition, wxDefaultSize, 0, nullptr, 0,
                                    wxGenericValidator(&m_codeIndex));
        optionsSizer->Add(m_codeChoice, wxSizerFlags{}.Expand());

        optionsSizer->Add(new wxStaticText(this, wxID_ANY, _(L"Title column:")),
                          wxSizerFlags{}.CenterVertical());
        m_titleChoice = new wxChoice(this, wxID_ANY, wxDefaultPosition, wxDefaultSize, 0, nullptr,
                                     0, wxGenericValidator(&m_titleIndex));
        optionsSizer->Add(m_titleChoice, wxSizerFlags{}.Expand());
        mainSizer->Add(optionsSizer, wxSizerFlags{}.Expand().Border());

        // preview
        auto* previewBox = new wxStaticBoxSizer(wxVERTICAL, this, _(L"Preview"));
        m_previewGrid = new wxGrid(previewBox->GetStaticBox(), wxID_ANY);
        m_previewGrid->CreateGrid(0, GridColumn::GRID_COLUMN_COUNT);
        m_previewGrid->SetColLabelValue(GridColumn::ColumnName, _(L"Column"));
        m_previewGrid->SetColLabelValue(GridColumn::NewName, _(L"New Name"));
        m_previewGrid->SetColLabelValue(GridColumn::Status, _(L"Status"));
        m_previewGrid->HideRowLabels();
        m_previewGrid->DisableDragRowSize();
        m_previewGrid->EnableEditing(false);
        m_previewGrid->SetColSize(GridColumn::ColumnName, FromDIP(130));
        m_previewGrid->SetColSize(GridColumn::NewName, FromDIP(280));
        m_previewGrid->SetColSize(GridColumn::Status, FromDIP(170));
        m_previewGrid->SetMinSize(FromDIP(wxSize{ 450, 200 }));
        previewBox->Add(m_previewGrid, wxSizerFlags{ 1 }.Expand().Border());
        auto* previewNote =
            new wxStaticText(previewBox->GetStaticBox(), wxID_ANY,
                             _(L"The dictionary is only used to rename the columns now. "
                               "It is not saved with the project.\n"
                               "Graphs and analyses that use the old column names "
                               "will no longer load."));
        previewNote->SetForegroundColour(wxSystemSettings::GetColour(wxSYS_COLOUR_GRAYTEXT));
        previewBox->Add(previewNote, wxSizerFlags{}.Border(wxLEFT | wxBOTTOM));
        mainSizer->Add(previewBox, wxSizerFlags{ 1 }.Expand().Border());

        mainSizer->Add(CreateStdDialogButtonSizer(wxOK | wxCANCEL | wxHELP),
                       wxSizerFlags{}.Expand().Border());

        SetSizer(mainSizer);

        // bind events
        browseButton->Bind(wxEVT_BUTTON, [this]([[maybe_unused]] wxCommandEvent&) { OnBrowse(); });
        for (auto* choice : { m_datasetChoice, m_codeChoice, m_titleChoice })
            {
            choice->Bind(wxEVT_CHOICE,
                         [this]([[maybe_unused]] wxCommandEvent&)
                         {
                             TransferDataFromWindow();
                             UpdatePreview();
                         });
            }
        }

    //-------------------------------------------
    void RenameColumnsDlg::OnBrowse()
        {
        wxFileDialog fileDlg(this, _(L"Select Dictionary"), wxString{}, wxString{},
                             Data::Dataset::GetDataFileFilter(),
                             wxFD_OPEN | wxFD_FILE_MUST_EXIST | wxFD_PREVIEW);
        if (fileDlg.ShowModal() != wxID_OK)
            {
            return;
            }

        DatasetImportDlg importDlg(this, fileDlg.GetPath(), wxID_ANY, _(L"Import Dictionary"));
        importDlg.SetHelpTopic(GetHelpProjectDirectory(), L"online/dialogs/import-dataset.html");
        if (importDlg.ShowModal() != wxID_OK)
            {
            return;
            }

        try
            {
            auto dictionary = std::make_shared<Data::Dataset>();
            dictionary->Import(importDlg.GetFilePath(), importDlg.GetImportInfo(),
                               importDlg.GetWorksheet());
            m_dictionary = std::move(dictionary);
            m_dictionaryFilePath = importDlg.GetFilePath();
            m_filePathCtrl->ChangeValue(m_dictionaryFilePath);
            }
        catch (const std::exception& exc)
            {
            wxMessageBox(wxString::FromUTF8(exc.what()), _(L"Import Error"), wxOK | wxICON_WARNING,
                         this);
            return;
            }

        PopulateDictionaryColumns();
        UpdatePreview();
        }

    //-------------------------------------------
    void RenameColumnsDlg::PopulateDictionaryColumns()
        {
        m_dictionaryColumns.clear();
        m_codeChoice->Clear();
        m_titleChoice->Clear();
        m_codeIndex = m_titleIndex = wxNOT_FOUND;
        if (m_dictionary == nullptr)
            {
            return;
            }

        if (!m_dictionary->GetIdColumn().GetName().empty())
            {
            m_dictionaryColumns.push_back(m_dictionary->GetIdColumn().GetName());
            }
        for (const auto& colName : m_dictionary->GetCategoricalColumnNames())
            {
            m_dictionaryColumns.push_back(colName);
            }

        // selects the first column whose name contains one of the given words
        const auto findColumn = [this](const std::initializer_list<const wchar_t*> words)
        {
            for (size_t i = 0; i < m_dictionaryColumns.size(); ++i)
                {
                const wxString colName{ m_dictionaryColumns[i].Lower() };
                if (std::ranges::any_of(words, [&colName](const wchar_t* word)
                                        { return colName.find(word) != wxString::npos; }))
                    {
                    return static_cast<int>(i);
                    }
                }
            return static_cast<int>(wxNOT_FOUND);
        };

        for (const auto& colName : m_dictionaryColumns)
            {
            m_codeChoice->Append(colName);
            m_titleChoice->Append(colName);
            }
        m_codeIndex = findColumn({ L"name", L"code", L"var" });
        if (m_codeIndex == wxNOT_FOUND && !m_dictionaryColumns.empty())
            {
            m_codeIndex = 0;
            }
        m_titleIndex = findColumn({ L"title", L"label", L"desc" });
        if (m_titleIndex == wxNOT_FOUND && m_dictionaryColumns.size() > 1)
            {
            m_titleIndex = (m_codeIndex == 0) ? 1 : 0;
            }
        m_codeChoice->SetSelection(m_codeIndex);
        m_titleChoice->SetSelection(m_titleIndex);
        }

    //-------------------------------------------
    void RenameColumnsDlg::UpdatePreview()
        {
        m_renames.clear();
        const auto dataset = GetSelectedDataset();
        const auto codeColumn = GetDictionaryColumnName(m_codeIndex);
        const auto titleColumn = GetDictionaryColumnName(m_titleIndex);
        const auto usedColumns = GetColumnsUsedByCommands();
        if (dataset != nullptr && m_dictionary != nullptr && !codeColumn.empty() &&
            !titleColumn.empty() && codeColumn.CmpNoCase(titleColumn) != 0)
            {
            // columns in the file that weren't imported, which could be imported later
            std::vector<wxString> excludedColumns;
            const auto& allImportOptions = m_reportBuilder->GetDatasetImportOptions();
            if (const auto importOptions = allImportOptions.find(GetSelectedDatasetName());
                importOptions != allImportOptions.cend())
                {
                for (const auto& column : importOptions->second.m_columnPreviewInfo)
                    {
                    if (column.m_excluded)
                        {
                        excludedColumns.push_back(column.m_name);
                        }
                    }
                }
            try
                {
                m_renames = dataset->GetColumnRenamesFromDictionary(
                    *m_dictionary, codeColumn, titleColumn, usedColumns, excludedColumns);
                }
            catch (const std::exception& exc)
                {
                wxMessageBox(wxString::FromUTF8(exc.what()), _(L"Rename Error"),
                             wxOK | wxICON_WARNING, this);
                }
            }

        const wxGridUpdateLocker noUpdates{ m_previewGrid };
        if (m_previewGrid->GetNumberRows() > 0)
            {
            m_previewGrid->DeleteRows(0, m_previewGrid->GetNumberRows());
            }
        const auto columnNames = GetDatasetColumnNames();
        m_previewGrid->AppendRows(static_cast<int>(columnNames.size()));
        int row{ 0 };
        for (const auto& colName : columnNames)
            {
            m_previewGrid->SetCellValue(row, GridColumn::ColumnName, colName);
            const auto rename = std::ranges::find_if(m_renames, [&colName](const auto& entry)
                                                     { return entry.first == colName; });
            if (rename != m_renames.cend())
                {
                m_previewGrid->SetCellValue(row, GridColumn::NewName, rename->second);
                m_previewGrid->SetCellValue(row, GridColumn::Status, _(L"Renamed"));
                }
            else if (m_dictionary != nullptr &&
                     std::ranges::any_of(usedColumns, [&colName](const auto& usedColumn)
                                         { return usedColumn.CmpNoCase(colName) == 0; }))
                {
                m_previewGrid->SetCellValue(row, GridColumn::Status, _(L"Kept (in use)"));
                }
            else if (m_dictionary != nullptr)
                {
                m_previewGrid->SetCellValue(row, GridColumn::Status, _(L"Not renamed"));
                }
            ++row;
            }
        }

    //-------------------------------------------
    std::vector<wxString> RenameColumnsDlg::GetDatasetColumnNames() const
        {
        std::vector<wxString> columnNames;
        const auto dataset = GetSelectedDataset();
        if (dataset == nullptr)
            {
            return columnNames;
            }
        if (!dataset->GetIdColumn().GetName().empty())
            {
            columnNames.push_back(dataset->GetIdColumn().GetName());
            }
        for (const auto& colNames :
             { dataset->GetCategoricalColumnNames(), dataset->GetContinuousColumnNames(),
               dataset->GetDateColumnNames() })
            {
            columnNames.insert(columnNames.end(), colNames.cbegin(), colNames.cend());
            }
        return columnNames;
        }

    //-------------------------------------------
    std::vector<wxString> RenameColumnsDlg::GetColumnsUsedByCommands() const
        {
        std::vector<wxString> usedColumns;
        if (m_reportBuilder == nullptr)
            {
            return usedColumns;
            }

        // the column names, formulas, and column patterns that the commands refer to
        std::vector<wxString> names;
        std::vector<wxString> formulas;
        std::vector<wxString> patterns;
        const auto addTransforms =
            [this, &names, &formulas, &patterns](const wxString& dsName, const bool includeRenames)
        {
            const auto& allOptions = m_reportBuilder->GetDatasetTransformOptions();
            const auto options = allOptions.find(dsName);
            if (options == allOptions.cend())
                {
                return;
                }
            const auto& transforms = options->second;
            // the dataset's own earlier renames run before the new ones
            if (includeRenames)
                {
                for (const auto& rename : transforms.m_columnRenames)
                    {
                    names.push_back(rename.m_name);
                    patterns.push_back(rename.m_nameRe);
                    }
                }
            for (const auto& mutation : transforms.m_mutateCategoricalColumns)
                {
                names.push_back(mutation.m_sourceColumn);
                names.push_back(mutation.m_targetColumn);
                }
            for (const auto& command : transforms.m_recodeREs)
                {
                names.push_back(command.m_column);
                }
            for (const auto& command : transforms.m_collapseMins)
                {
                names.push_back(command.m_column);
                }
            for (const auto& command : transforms.m_collapseExcepts)
                {
                names.push_back(command.m_column);
                }
            for (const auto& formula : transforms.m_formulas)
                {
                formulas.push_back(formula.m_value.Lower());
                }
            patterns.push_back(transforms.m_columnsSelect);
        };

        addTransforms(GetSelectedDatasetName(), false);

        // Subsets, pivots, and joins made from the dataset (or from those datasets) keep
        // its column names, so the columns that they refer to must keep their names.
        std::vector<wxString> sourceNames{ GetSelectedDatasetName() };
        std::vector<wxString> visitedNames{ GetSelectedDatasetName() };
        const auto isSource = [&sourceNames](const wxString& dsName)
        {
            return std::ranges::any_of(sourceNames, [&dsName](const auto& sourceName)
                                       { return sourceName.CmpNoCase(dsName) == 0; });
        };
        const auto visitDependent = [&visitedNames, &addTransforms](const wxString& dsName)
        {
            if (std::ranges::any_of(visitedNames, [&dsName](const auto& visitedName)
                                    { return visitedName.CmpNoCase(dsName) == 0; }))
                {
                return false;
                }
            visitedNames.push_back(dsName);
            addTransforms(dsName, true);
            return true;
        };
        for (bool foundDependent{ true }; foundDependent; /* in loop */)
            {
            foundDependent = false;
            for (const auto& [dsName, subset] : m_reportBuilder->GetDatasetSubsetOptions())
                {
                if (isSource(subset.m_sourceDatasetName) && visitDependent(dsName))
                    {
                    for (const auto& filter : subset.m_filters)
                        {
                        names.push_back(filter.m_column);
                        }
                    names.push_back(subset.m_sectionColumn);
                    sourceNames.push_back(dsName);
                    foundDependent = true;
                    }
                }
            for (const auto& [dsName, pivot] : m_reportBuilder->GetDatasetPivotOptions())
                {
                if (isSource(pivot.m_sourceDatasetName) && visitDependent(dsName))
                    {
                    for (const auto& colNames : { pivot.m_idColumns, pivot.m_valuesFromColumns,
                                                  pivot.m_columnsToKeep, pivot.m_fromColumns })
                        {
                        names.insert(names.end(), colNames.cbegin(), colNames.cend());
                        }
                    names.push_back(pivot.m_namesFromColumn);
                    sourceNames.push_back(dsName);
                    foundDependent = true;
                    }
                }
            for (const auto& [dsName, merge] : m_reportBuilder->GetDatasetMergeOptions())
                {
                if ((isSource(merge.m_sourceDatasetName) || isSource(merge.m_otherDatasetName)) &&
                    visitDependent(dsName))
                    {
                    for (const auto& [leftColumn, rightColumn] : merge.m_byColumns)
                        {
                        names.push_back(leftColumn);
                        names.push_back(rightColumn);
                        }
                    sourceNames.push_back(dsName);
                    foundDependent = true;
                    }
                }
            }

        std::vector<std::unique_ptr<wxRegEx>> patternREs;
        for (const auto& pattern : patterns)
            {
            if (!pattern.empty())
                {
                auto patternRE = std::make_unique<wxRegEx>(pattern);
                if (patternRE->IsValid())
                    {
                    patternREs.push_back(std::move(patternRE));
                    }
                }
            }

        for (const auto& colName : GetDatasetColumnNames())
            {
            // formulas refer to columns by their quoted names (e.g., `Semester`)
            const wxString quotedName{ L"`" + colName.Lower() + L"`" };
            if (std::ranges::any_of(names, [&colName](const auto& name)
                                    { return name.CmpNoCase(colName) == 0; }) ||
                std::ranges::any_of(formulas, [&quotedName](const auto& formula)
                                    { return formula.Contains(quotedName); }) ||
                std::ranges::any_of(patternREs, [&colName](const auto& patternRE)
                                    { return patternRE->Matches(colName); }))
                {
                usedColumns.push_back(colName);
                }
            }
        return usedColumns;
        }

    //-------------------------------------------
    std::shared_ptr<const Data::Dataset> RenameColumnsDlg::GetSelectedDataset() const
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
    wxString RenameColumnsDlg::GetSelectedDatasetName() const
        {
        return (m_datasetIndex >= 0 && std::cmp_less(m_datasetIndex, m_datasetNames.size())) ?
                   m_datasetNames[static_cast<size_t>(m_datasetIndex)] :
                   wxString{};
        }

    //-------------------------------------------
    wxString RenameColumnsDlg::GetDictionaryColumnName(const int index) const
        {
        return (index >= 0 && std::cmp_less(index, m_dictionaryColumns.size())) ?
                   m_dictionaryColumns[static_cast<size_t>(index)] :
                   wxString{};
        }

    //-------------------------------------------
    bool RenameColumnsDlg::Validate()
        {
        if (!TransferDataFromWindow())
            {
            return false;
            }

        if (GetSelectedDataset() == nullptr)
            {
            wxMessageBox(_(L"Please select a dataset."), _(L"No Dataset"), wxOK | wxICON_WARNING,
                         this);
            return false;
            }
        if (m_dictionary == nullptr)
            {
            wxMessageBox(_(L"Please select a dictionary file."), _(L"No Dictionary"),
                         wxOK | wxICON_WARNING, this);
            return false;
            }
        if (GetDictionaryColumnName(m_codeIndex).empty() ||
            GetDictionaryColumnName(m_titleIndex).empty())
            {
            wxMessageBox(_(L"Please select the dictionary's code and title columns."),
                         _(L"Columns Not Specified"), wxOK | wxICON_WARNING, this);
            return false;
            }
        if (m_codeIndex == m_titleIndex)
            {
            wxMessageBox(_(L"The code and title columns must be different."), _(L"Same Column"),
                         wxOK | wxICON_WARNING, this);
            return false;
            }
        if (m_renames.empty())
            {
            wxMessageBox(_(L"None of the dataset's columns can be renamed from this dictionary."),
                         _(L"No Columns Renamed"), wxOK | wxICON_WARNING, this);
            return false;
            }

        return true;
        }
    } // namespace Wisteria::UI
