///////////////////////////////////////////////////////////////////////////////
// Name:        wisteriaview_analyses.cpp
// Author:      Blake Madden
// Copyright:   (c) 2005-2026 Blake Madden
// License:     3-Clause BSD license
// SPDX-License-Identifier: BSD-3-Clause
///////////////////////////////////////////////////////////////////////////////

#include "../analyses/crosstabulation.h"
#include "../analyses/descriptivestatistics.h"
#include "../analyses/frequencies.h"
#include "../ui/controls/datasetgridtable.h"
#include "../ui/dialogs/editors/comparemeansdlg.h"
#include "../ui/dialogs/editors/crosstabdlg.h"
#include "../ui/dialogs/editors/descriptivestatsdlg.h"
#include "../ui/dialogs/editors/frequenciesdlg.h"
#include "analysisresultswindow.h"
#include "wisteriaapp.h"
#include "wisteriaview.h"

//-------------------------------------------
AnalysisResultsWindow* WisteriaView::GetSelectedAnalysisWindow() const noexcept
    {
    for (auto* window : m_analysisWindows)
        {
        if (window != nullptr && window->IsShown())
            {
            return window;
            }
        }
    return nullptr;
    }

//-------------------------------------------
AnalysisResultsWindow*
WisteriaView::CreateAnalysisWindow(const Wisteria::Analyses::Analysis& analysis)
    {
    auto* window = new AnalysisResultsWindow(m_workArea, wxNewId(), analysis.GetGuid(),
                                             [](wxGrid* grid, Wisteria::UI::DatasetGridTable* table)
                                             {
                                                 ApplyColumnHeaderIcons(grid, table);
                                                 AdjustGridColumnsForIcons(grid);
                                             });
    window->Hide();
    window->SetResults(analysis.GetResults());
    m_workArea->GetSizer()->Add(window, wxSizerFlags{ 1 }.Expand());
    m_workWindows.AddWindow(window);
    return window;
    }

//-------------------------------------------
void WisteriaView::AddAnalysisToSection(const size_t index)
    {
    const auto& analyses = m_reportBuilder.GetAnalyses();
    if (index >= analyses.size() || analyses[index] == nullptr)
        {
        return;
        }
    const auto& analysis = *analyses[index];

    auto* window = CreateAnalysisWindow(analysis);
    m_analysisWindows.push_back(window);
    m_sideBar->InsertSubItemById(m_analysisFolderId, analysis.GetName(), window->GetId(),
                                 ANALYSIS_ICON_INDEX);
    m_sideBar->GetFolder(ANALYSIS_FOLDER_INDEX).Expand();
    m_sideBar->SelectSubItemById(m_analysisFolderId, window->GetId());

    GetDocument()->Modify(true);
    }

//-------------------------------------------
void WisteriaView::RemoveAnalysisFromSection(AnalysisResultsWindow* window)
    {
    const auto foundWindow = std::ranges::find(m_analysisWindows, window);
    if (foundWindow == m_analysisWindows.end())
        {
        wxFAIL_MSG(L"Window not found when removing analysis?!");
        return;
        }

    const wxWindowUpdateLocker noUpdates{ m_frame };

    m_reportBuilder.RemoveAnalysis(window->GetGuid());

    m_sideBar->SelectFolder(ANALYSIS_FOLDER_INDEX, false, false, false);
    m_sideBar->DeleteSubItemById(m_analysisFolderId, window->GetId());
    const auto removedPos =
        static_cast<size_t>(std::distance(m_analysisWindows.begin(), foundWindow));
    m_analysisWindows.erase(foundWindow);
    m_workWindows.RemoveWindowById(window->GetId());
    m_workArea->GetSizer()->Detach(window);
    window->Destroy();

    // show the analysis that took its place (or the one before it), or the data section
    if (!m_analysisWindows.empty())
        {
        const auto* nextWindow =
            m_analysisWindows[std::min(removedPos, m_analysisWindows.size() - 1)];
        m_sideBar->SelectSubItemById(m_analysisFolderId, nextWindow->GetId());
        }
    else
        {
        m_sideBar->SelectFolder(0);
        }
    m_workArea->Layout();

    GetDocument()->Modify(true);
    }

//-------------------------------------------
wxString WisteriaView::GetUniqueAnalysisName(const wxString& name, const wxString& ignoreGuid) const
    {
    // Page tables refer to an analysis's results by name, the same as a dataset,
    // so the name can't match a dataset or another analysis's result table.
    // Its own extra tables will be named "<name> - <table>", but aren't known until
    // it runs. So, another analysis named "<name> - ..." also rules the name out.
    const auto isNameTaken = [this, &ignoreGuid](const wxString& label)
    {
        const wxString tablePrefix{ label + L" - " };
        return m_reportBuilder.GetDatasets().contains(label) ||
               std::ranges::any_of(
                   m_reportBuilder.GetAnalyses(),
                   [&ignoreGuid, &label, &tablePrefix](const auto& analysis)
                   {
                       if (analysis == nullptr || analysis->GetGuid() == ignoreGuid)
                           {
                           return false;
                           }
                       if (analysis->GetName().Lower().starts_with(tablePrefix.Lower()))
                           {
                           return true;
                           }
                       const size_t tableCount{ std::max<size_t>(1,
                                                                 analysis->GetResults().size()) };
                       for (size_t i = 0; i < tableCount; ++i)
                           {
                           if (Wisteria::ReportBuilder::GetAnalysisResultName(*analysis, i)
                                   .CmpNoCase(label) == 0)
                               {
                               return true;
                               }
                           }
                       return false;
                   });
    };

    if (!isNameTaken(name))
        {
        return name;
        }
    for (size_t suffix = 2;; ++suffix)
        {
        const wxString candidate = wxString::Format(L"%s (%zu)", name, suffix);
        if (!isNameTaken(candidate))
            {
            return candidate;
            }
        }
    }

//-------------------------------------------
void WisteriaView::RunAnalysisAndReport(const size_t index)
    {
    try
        {
        m_reportBuilder.RunAnalysis(index);
        const auto& warnings = m_reportBuilder.GetAnalyses()[index]->GetWarnings();
        if (!warnings.empty())
            {
            wxString message;
            for (const auto& warning : warnings)
                {
                if (!message.empty())
                    {
                    message += L"\n\n";
                    }
                message += warning;
                }
            wxMessageBox(message, _(L"Analysis Warning"), wxOK | wxICON_WARNING, m_frame);
            }
        }
    catch (const std::exception& exc)
        {
        wxMessageBox(wxString::FromUTF8(exc.what()), _(L"Analysis Error"), wxOK | wxICON_WARNING,
                     m_frame);
        }
    }

//-------------------------------------------
bool WisteriaView::RemoveMissingTableColumns(Wisteria::Graphs::Table& table,
                                             const Wisteria::Data::Dataset& dataset)
    {
    // the template is the raw JSON: a quoted formula string, or an array of
    // column names and formulas
    const auto variablesNode = wxSimpleJSON::Create(table.GetPropertyTemplate(L"variables"), true);
    if (!variablesNode->IsOk() || !variablesNode->IsValueArray())
        {
        return false;
        }

    const auto isFormula = [](const wxString& entry)
    { return entry.starts_with(L"{{") && entry.ends_with(L"}}"); };
    wxArrayString keptEntries;
    bool removedAny{ false };
    for (const auto& entry : variablesNode->AsStrings())
        {
        if (isFormula(entry) || dataset.ContainsColumn(entry))
            {
            keptEntries.Add(entry);
            }
        else
            {
            removedAny = true;
            }
        }
    if (!removedAny)
        {
        return false;
        }

    if (keptEntries.empty())
        {
        table.SetPropertyTemplate(L"variables", L"\"{{Everything()}}\"");
        }
    else
        {
        auto keptNode = wxSimpleJSON::Create(wxSimpleJSON::JSONType::IS_ARRAY, true);
        for (const auto& entry : keptEntries)
            {
            keptNode->ArrayAdd(entry);
            }
        table.SetPropertyTemplate(L"variables", keptNode->Print(false));
        }
    return true;
    }

//-------------------------------------------
std::vector<Wisteria::Graphs::Table*>
WisteriaView::GetPageTablesUsingAnalysis(const wxString& guid) const
    {
    std::vector<Wisteria::Graphs::Table*> tables;
    for (const auto* page : m_pages)
        {
        if (page == nullptr)
            {
            continue;
            }
        const auto [rowCount, colCount] = page->GetFixedObjectsGridSize();
        for (size_t row = 0; row < rowCount; ++row)
            {
            for (size_t col = 0; col < colCount; ++col)
                {
                auto* table =
                    dynamic_cast<Wisteria::Graphs::Table*>(page->GetFixedObject(row, col).get());
                if (table == nullptr)
                    {
                    continue;
                    }
                if (const auto linkedResult =
                        Wisteria::ReportBuilder::GetLinkedAnalysisResult(*table);
                    linkedResult.has_value() && linkedResult->m_guid == guid)
                    {
                    tables.push_back(table);
                    }
                }
            }
        }
    return tables;
    }

//-------------------------------------------
void WisteriaView::ExportDatasetToFile(const Wisteria::Data::Dataset& dataset,
                                       const wxString& defaultName, const wxString& caption)
    {
    wxFileDialog fileDlg(m_frame, caption, wxString{}, defaultName,
                         _(L"Comma-separated values (*.csv)|*.csv|"
                           "Tab-delimited text (*.txt)|*.txt"),
                         wxFD_SAVE | wxFD_OVERWRITE_PROMPT);
    if (fileDlg.ShowModal() != wxID_OK)
        {
        return;
        }
    try
        {
        if (fileDlg.GetFilterIndex() == 0)
            {
            dataset.ExportCSV(fileDlg.GetPath());
            }
        else
            {
            dataset.ExportTSV(fileDlg.GetPath());
            }
        }
    catch (const std::exception& exc)
        {
        wxMessageBox(wxString::FromUTF8(exc.what()), caption, wxOK | wxICON_ERROR, m_frame);
        }
    }

//-------------------------------------------
void WisteriaView::UpdateAnalysisButtonStates() const
    {
    UpdateEditingButtonStates();
    UpdateMenuBarStates();
    }

//-------------------------------------------
void WisteriaView::OnDescriptiveStatistics([[maybe_unused]] wxCommandEvent& event)
    {
    const UndoScope undo{ this, _(L"Descriptive Statistics") };
    if (m_reportBuilder.GetDatasets().empty())
        {
        wxMessageBox(_(L"Please import a dataset first."), _(L"No Datasets"),
                     wxOK | wxICON_INFORMATION, m_frame);
        return;
        }

    Wisteria::Analyses::DescriptiveStatistics analysis;
    if (const auto datasetName = GetSelectedDatasetName(); datasetName.has_value())
        {
        analysis.SetSourceDatasetName(datasetName.value());
        analysis.SetName(wxString::Format(_(L"%s (Descriptive Statistics)"), datasetName.value()));
        }

    Wisteria::UI::DescriptiveStatsDlg dlg(&m_reportBuilder, analysis, m_frame,
                                          _(L"Descriptive Statistics"));
    SetDialogHelpTopic(dlg, L"online/dialogs/analyses.html");
    if (dlg.ShowModal() != wxID_OK)
        {
        return;
        }

    auto newAnalysis = dlg.GetAnalysis();
    newAnalysis->SetName(GetUniqueAnalysisName(newAnalysis->GetName()));
    const size_t index = m_reportBuilder.AddAnalysis(std::move(newAnalysis));
    RunAnalysisAndReport(index);
    AddAnalysisToSection(index);
    }

//-------------------------------------------
void WisteriaView::OnFrequencies([[maybe_unused]] wxCommandEvent& event)
    {
    const UndoScope undo{ this, _(L"Frequencies") };
    if (m_reportBuilder.GetDatasets().empty())
        {
        wxMessageBox(_(L"Please import a dataset first."), _(L"No Datasets"),
                     wxOK | wxICON_INFORMATION, m_frame);
        return;
        }

    Wisteria::Analyses::Frequencies analysis;
    if (const auto datasetName = GetSelectedDatasetName(); datasetName.has_value())
        {
        analysis.SetSourceDatasetName(datasetName.value());
        analysis.SetName(wxString::Format(_(L"%s (Frequencies)"), datasetName.value()));
        }

    Wisteria::UI::FrequenciesDlg dlg(&m_reportBuilder, analysis, m_frame, _(L"Frequencies"));
    SetDialogHelpTopic(dlg, L"online/dialogs/analyses.html");
    if (dlg.ShowModal() != wxID_OK)
        {
        return;
        }

    auto newAnalysis = dlg.GetAnalysis();
    newAnalysis->SetName(GetUniqueAnalysisName(newAnalysis->GetName()));
    const size_t index = m_reportBuilder.AddAnalysis(std::move(newAnalysis));
    RunAnalysisAndReport(index);
    AddAnalysisToSection(index);
    }

//-------------------------------------------
void WisteriaView::OnCrossTabulation([[maybe_unused]] wxCommandEvent& event)
    {
    const UndoScope undo{ this, _(L"Cross Tabulation") };
    if (m_reportBuilder.GetDatasets().empty())
        {
        wxMessageBox(_(L"Please import a dataset first."), _(L"No Datasets"),
                     wxOK | wxICON_INFORMATION, m_frame);
        return;
        }

    Wisteria::Analyses::CrossTabulation analysis;
    if (const auto datasetName = GetSelectedDatasetName(); datasetName.has_value())
        {
        analysis.SetSourceDatasetName(datasetName.value());
        analysis.SetName(wxString::Format(_(L"%s (Cross Tabulation)"), datasetName.value()));
        }

    Wisteria::UI::CrossTabDlg dlg(&m_reportBuilder, analysis, m_frame, _(L"Cross Tabulation"));
    SetDialogHelpTopic(dlg, L"online/dialogs/analyses.html");
    if (dlg.ShowModal() != wxID_OK)
        {
        return;
        }

    auto newAnalysis = dlg.GetAnalysis();
    newAnalysis->SetName(GetUniqueAnalysisName(newAnalysis->GetName()));
    const size_t index = m_reportBuilder.AddAnalysis(std::move(newAnalysis));
    RunAnalysisAndReport(index);
    AddAnalysisToSection(index);
    }

//-------------------------------------------
void WisteriaView::OnCompareMeans([[maybe_unused]] wxCommandEvent& event)
    {
    const UndoScope undo{ this, _(L"Compare Means") };
    if (m_reportBuilder.GetDatasets().empty())
        {
        wxMessageBox(_(L"Please import a dataset first."), _(L"No Datasets"),
                     wxOK | wxICON_INFORMATION, m_frame);
        return;
        }

    Wisteria::Analyses::CompareMeans analysis;
    if (const auto datasetName = GetSelectedDatasetName(); datasetName.has_value())
        {
        analysis.SetSourceDatasetName(datasetName.value());
        analysis.SetName(wxString::Format(_(L"%s (Compare Means)"), datasetName.value()));
        }

    Wisteria::UI::CompareMeansDlg dlg(&m_reportBuilder, analysis, m_frame, _(L"Compare Means"));
    SetDialogHelpTopic(dlg, L"online/dialogs/analyses.html");
    if (dlg.ShowModal() != wxID_OK)
        {
        return;
        }

    auto newAnalysis = dlg.GetAnalysis();
    newAnalysis->SetName(GetUniqueAnalysisName(newAnalysis->GetName()));
    const size_t index = m_reportBuilder.AddAnalysis(std::move(newAnalysis));
    RunAnalysisAndReport(index);
    AddAnalysisToSection(index);
    }

//-------------------------------------------
void WisteriaView::OnEditAnalysis([[maybe_unused]] wxCommandEvent& event)
    {
    const UndoScope undo{ this, _(L"Edit Analysis") };
    auto* window = GetSelectedAnalysisWindow();
    if (window == nullptr)
        {
        return;
        }
    const auto index = m_reportBuilder.FindAnalysis(window->GetGuid());
    if (!index.has_value())
        {
        return;
        }
    auto& analysis = m_reportBuilder.GetAnalyses()[index.value()];

    // each type of analysis has its own dialog
    std::unique_ptr<Wisteria::Analyses::Analysis> editedAnalysis;
    if (const auto* descriptiveStats =
            dynamic_cast<const Wisteria::Analyses::DescriptiveStatistics*>(analysis.get());
        descriptiveStats != nullptr)
        {
        Wisteria::UI::DescriptiveStatsDlg dlg(&m_reportBuilder, *descriptiveStats, m_frame,
                                              _(L"Edit Descriptive Statistics"));
        SetDialogHelpTopic(dlg, L"online/dialogs/analyses.html");
        if (dlg.ShowModal() != wxID_OK)
            {
            return;
            }
        editedAnalysis = dlg.GetAnalysis();
        }
    else if (const auto* frequencies =
                 dynamic_cast<const Wisteria::Analyses::Frequencies*>(analysis.get());
             frequencies != nullptr)
        {
        Wisteria::UI::FrequenciesDlg dlg(&m_reportBuilder, *frequencies, m_frame,
                                         _(L"Edit Frequencies"));
        SetDialogHelpTopic(dlg, L"online/dialogs/analyses.html");
        if (dlg.ShowModal() != wxID_OK)
            {
            return;
            }
        editedAnalysis = dlg.GetAnalysis();
        }
    else if (const auto* crossTab =
                 dynamic_cast<const Wisteria::Analyses::CrossTabulation*>(analysis.get());
             crossTab != nullptr)
        {
        Wisteria::UI::CrossTabDlg dlg(&m_reportBuilder, *crossTab, m_frame,
                                      _(L"Edit Cross Tabulation"));
        SetDialogHelpTopic(dlg, L"online/dialogs/analyses.html");
        if (dlg.ShowModal() != wxID_OK)
            {
            return;
            }
        editedAnalysis = dlg.GetAnalysis();
        }
    else if (const auto* compareMeans =
                 dynamic_cast<const Wisteria::Analyses::CompareMeans*>(analysis.get());
             compareMeans != nullptr)
        {
        Wisteria::UI::CompareMeansDlg dlg(&m_reportBuilder, *compareMeans, m_frame,
                                          _(L"Edit Compare Means"));
        SetDialogHelpTopic(dlg, L"online/dialogs/analyses.html");
        if (dlg.ShowModal() != wxID_OK)
            {
            return;
            }
        editedAnalysis = dlg.GetAnalysis();
        }
    else
        {
        return;
        }

    editedAnalysis->SetName(
        GetUniqueAnalysisName(editedAnalysis->GetName(), editedAnalysis->GetGuid()));
    analysis = std::move(editedAnalysis);
    RunAnalysisAndReport(index.value());

    window->SetResults(analysis->GetResults());
    m_sideBar->SetSubItemLabel(m_analysisFolderId, window->GetId(), analysis->GetName());
    m_workArea->Layout();

    GetDocument()->Modify(true);

    // Rebuild the page tables from the new results. They are linked by the analysis's GUID,
    // so saving them (which the reload does) writes the analysis's new name if it was renamed.
    // This recreates the windows, so nothing here can be used afterward.
    const auto pageTables = GetPageTablesUsingAnalysis(analysis->GetGuid());
    if (pageTables.empty())
        {
        return;
        }
    // a table that lists a column that the results no longer have wouldn't load
    size_t changedTables{ 0 };
    for (auto* table : pageTables)
        {
        const auto linkedResult = Wisteria::ReportBuilder::GetLinkedAnalysisResult(*table);
        const auto& results = analysis->GetResults();
        if (linkedResult.has_value() && linkedResult->m_tableIndex < results.size() &&
            results[linkedResult->m_tableIndex].m_data != nullptr &&
            RemoveMissingTableColumns(*table, *results[linkedResult->m_tableIndex].m_data))
            {
            ++changedTables;
            }
        }
    if (changedTables > 0)
        {
        wxMessageBox(
            wxString::Format(wxPLURAL(L"%zu table on a page listed columns that are no longer in "
                                      "this analysis's results. They were removed from the table.",
                                      L"%zu tables on pages listed columns that are no longer in "
                                      "this analysis's results. They were removed from the tables.",
                                      changedTables),
                             changedTables),
            _(L"Edit Analysis"), wxOK | wxICON_INFORMATION, m_frame);
        }
    ReloadProject();
    }

//-------------------------------------------
void WisteriaView::OnDeleteAnalysis([[maybe_unused]] wxCommandEvent& event)
    {
    const UndoScope undo{ this, _(L"Delete Analysis") };
    auto* window = GetSelectedAnalysisWindow();
    if (window == nullptr)
        {
        return;
        }
    wxString message{ _(L"Are you sure you want to delete this analysis?") };
    if (const auto tableCount = GetPageTablesUsingAnalysis(window->GetGuid()).size();
        tableCount > 0)
        {
        message = wxString::Format(
            wxPLURAL(L"%zu table on a page shows this analysis's results. It will not "
                     "load once the analysis is deleted.\n\nAre you sure you want to "
                     "delete this analysis?",
                     L"%zu tables on pages show this analysis's results. They will not "
                     "load once the analysis is deleted.\n\nAre you sure you want to "
                     "delete this analysis?",
                     tableCount),
            tableCount);
        }
    if (wxMessageBox(message, _(L"Delete Analysis"), wxYES_NO | wxICON_QUESTION, m_frame) == wxYES)
        {
        RemoveAnalysisFromSection(window);
        }
    }

//-------------------------------------------
void WisteriaView::OnExportAnalysis([[maybe_unused]] wxCommandEvent& event)
    {
    const auto* window = GetSelectedAnalysisWindow();
    if (window == nullptr)
        {
        return;
        }
    const auto index = m_reportBuilder.FindAnalysis(window->GetGuid());
    if (!index.has_value())
        {
        return;
        }
    const auto& analysis = *m_reportBuilder.GetAnalyses()[index.value()];
    const auto& results = analysis.GetResults();
    const size_t tableIndex = window->GetCurrentTableIndex();
    if (tableIndex >= results.size() || results[tableIndex].m_data == nullptr)
        {
        wxMessageBox(_(L"No results are available for this analysis."), _(L"Export Results"),
                     wxOK | wxICON_INFORMATION, m_frame);
        return;
        }

    const auto& table = results[tableIndex];
    const wxString defaultName =
        (results.size() > 1) ? wxString::Format(L"%s - %s", analysis.GetName(), table.m_name) :
                               analysis.GetName();
    ExportDatasetToFile(*table.m_data, defaultName, _(L"Export Results"));
    }
