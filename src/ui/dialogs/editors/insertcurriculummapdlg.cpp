///////////////////////////////////////////////////////////////////////////////
// Name:        insertcurriculummapdlg.cpp
// Author:      Blake Madden
// Copyright:   (c) 2005-2026 Blake Madden
// License:     3-Clause BSD license
// SPDX-License-Identifier: BSD-3-Clause
///////////////////////////////////////////////////////////////////////////////

#include "insertcurriculummapdlg.h"
#include "../../app/wisteriaview.h"
#include "../variableselectdlg.h"
#include <algorithm>
#include <iterator>
#include <utility>
#include <wx/checklst.h>

namespace Wisteria::UI
    {
    //-------------------------------------------
    InsertCurriculumMapDlg::InsertCurriculumMapDlg(Canvas* canvas,
                                                   const ReportBuilder* reportBuilder,
                                                   wxWindow* parent, const wxString& caption,
                                                   const wxWindowID id, const wxPoint& pos,
                                                   const wxSize& size, const long style,
                                                   EditMode editMode)
        : InsertGraphDlg(canvas, reportBuilder, parent, caption, id, pos, size, style, editMode)
        {
        CreateControls();
        FinalizeControls();

        SetMinSize(GetSize());

        Centre();
        }

    //-------------------------------------------
    std::vector<std::vector<Graphs::CurriculumLevel>> InsertCurriculumMapDlg::GetLevelPresets()
        {
        // the presets share the default levels' colors
        const auto defaultLevels = Graphs::CurriculumMap::GetDefaultLevels();
        const auto withCodes = [&defaultLevels](const std::vector<wxString>& codes,
                                                const std::vector<wxString>& labels)
        {
            std::vector<Graphs::CurriculumLevel> levels;
            for (size_t i = 0; i < defaultLevels.size(); ++i)
                {
                levels.push_back(
                    Graphs::CurriculumLevel{ codes[i], labels[i], defaultLevels[i].m_color });
                }
            return levels;
        };
        return {
            defaultLevels,
            withCodes({ L"I", L"D", L"M" }, { _(L"Introduced"), _(L"Developed"), _(L"Mastered") }),
            withCodes({ L"I", L"P", L"D" },
                      { _(L"Introduced"), _(L"Practiced"), _(L"Demonstrated") }),
            // https://web.uri.edu/atl/curriculum-mapping/
            withCodes({ L"I", L"R", L"E" },
                      { _(L"Introduced"), _(L"Reinforced"), _(L"Emphasized") }),
            // https://www.citadel.edu/assessment/wp-content/uploads/sites/44/Mapping-student-learning-outcomes-through-the-curriculum.pdf
            withCodes({ L"I", L"R", L"D" },
                      { _(L"Introduced"), _(L"Reinforced"), _(L"Demonstrated") }),
            // https://palmbeachstate.smartcatalogiq.com/en/current/academic-management-manual/section-l-learning-outcomes-mapping-and-assessment/part-2-aligning-classroom-teaching-and-learning-to-outcomes/terminology-of-a-curriculum-map
            withCodes({ L"I", L"R", L"P" },
                      { _(L"Introduced"), _(L"Reinforced"), _(L"Proficient") }),
            withCodes({ L"1", L"2", L"3" }, { _(L"Introduced"), _(L"Reinforced"), _(L"Mastered") })
        };
        }

    //-------------------------------------------
    std::vector<Graphs::CurriculumLevel> InsertCurriculumMapDlg::GetLevels() const
        {
        const auto presets = GetLevelPresets();
        if (m_levelsIndex >= 0 && std::cmp_less(m_levelsIndex, presets.size()))
            {
            return presets[static_cast<size_t>(m_levelsIndex)];
            }
        return m_customLevels.empty() ? Graphs::CurriculumMap::GetDefaultLevels() : m_customLevels;
        }

    //-------------------------------------------
    std::vector<DataGuideParameter> InsertCurriculumMapDlg::GetParameters()
        {
        const std::vector<Data::Dataset::ColumnImportType> categoricalTypes{
            Data::Dataset::ColumnImportType::String, Data::Dataset::ColumnImportType::Discrete,
            Data::Dataset::ColumnImportType::DichotomousString,
            Data::Dataset::ColumnImportType::DichotomousDiscrete
        };
        const std::vector<Data::Dataset::ColumnImportType> levelTypes{
            Data::Dataset::ColumnImportType::String, Data::Dataset::ColumnImportType::Discrete,
            Data::Dataset::ColumnImportType::DichotomousString,
            Data::Dataset::ColumnImportType::DichotomousDiscrete,
            Data::Dataset::ColumnImportType::Numeric
        };

        // the order here is the order of the lists in the variable selection dialog
        return { { .m_name = _(L"Course"),
                   .m_types = categoricalTypes,
                   .m_requirement = DataGuideRequirement::Required,
                   .m_description = _(L"The courses, shown down the rows."),
                   .m_values = {},
                   .m_multiple = false,
                   .m_condition = wxString{},
                   .m_group = wxString{} },
                 { .m_name = _(L"Outcome"),
                   .m_types = categoricalTypes,
                   .m_requirement = DataGuideRequirement::Required,
                   .m_description = _(L"The learning outcomes, shown across the columns."),
                   .m_values = {},
                   .m_multiple = false,
                   .m_condition = wxString{},
                   .m_group = wxString{} },
                 { .m_name = _(L"Level"),
                   .m_types = levelTypes,
                   .m_requirement = DataGuideRequirement::Required,
                   .m_description = _(L"How deeply the course addresses the outcome. "
                                      "A value can also include the assessed code (e.g., R/A)."),
                   .m_values = { { L"I", _(L"Introduced") },
                                 { L"R", _(L"Reinforced") },
                                 { L"M", _(L"Mastered") },
                                 { L"R/A", _(L"Reinforced and assessed") } },
                   .m_multiple = false,
                   .m_condition = wxString{},
                   .m_group = wxString{} },
                 { .m_name = _(L"Course group"),
                   .m_types = categoricalTypes,
                   .m_requirement = DataGuideRequirement::Optional,
                   .m_description = _(L"Splits the courses into groups, such as years."),
                   .m_values = {},
                   .m_multiple = false,
                   .m_condition = wxString{},
                   .m_group = wxString{} },
                 { .m_name = _(L"Outcome group"),
                   .m_types = categoricalTypes,
                   .m_requirement = DataGuideRequirement::Optional,
                   .m_description = _(L"Splits the outcomes into groups, such as general "
                                      "education and program outcomes."),
                   .m_values = {},
                   .m_multiple = false,
                   .m_condition = wxString{},
                   .m_group = wxString{} } };
        }

    //-------------------------------------------
    DataGuide InsertCurriculumMapDlg::GetDataGuide() const
        {
        DataGuide guide;
        guide.m_title = _(L"Curriculum Map");
        guide.m_iconName = L"images/curriculum-map.svg";
        guide.m_summary =
            _(L"Shows which courses address which learning outcomes, and how deeply. "
              "Outcomes that never reach the highest level or are never assessed stand out.");
        guide.m_requirements =
            _(L"One row per course and outcome pair, with its level. Optional columns can group "
              "the courses and outcomes.");
        guide.m_shape = DataGuideShape::Long;
        guide.m_parameters = GetParameters();

        DataGuideExample program;
        program.m_title = _(L"Example: a program's courses and learning outcomes");
        program.m_columns = { { _(L"Course"), _(L"Course") },
                              { _(L"Outcome"), _(L"Outcome") },
                              { _(L"Level"), _(L"Level") },
                              { _(L"Year"), _(L"Course group") } };
        program.m_rows = { { _DT(L"ENG 101"), _(L"Written Communication"), L"I", _(L"Year 1") },
                           { _DT(L"ENG 101"), _(L"Critical Thinking"), L"I", _(L"Year 1") },
                           { _DT(L"ENG 201"), _(L"Written Communication"), L"R/A", _(L"Year 2") },
                           { _DT(L"CAP 490"), _(L"Written Communication"), L"M/A", _(L"Year 4") } };
        guide.m_examples = { std::move(program) };

        guide.m_missingData = {
            _(L"A row missing its course or outcome is skipped."),
            _(L"A course and outcome pair that is not in the data (or has no level) is shown as "
              "an empty cell."),
            _(L"A row missing a group is placed into an unlabeled group.")
        };
        guide.m_notes = {
            _(L"Add the assessed code to a level (e.g., R/A) to mark where the outcome is "
              "assessed."),
            _(L"The courses, outcomes, and groups are shown in the order that they first appear "
              "in the data."),
            _(L"If a course and outcome pair appears more than once, its highest level is used."),
            _(L"A spreadsheet with a column for each outcome can be used after pivoting it "
              "longer, so that it has one row for each course and outcome pair.")
        };
        return guide;
        }

    //-------------------------------------------
    void InsertCurriculumMapDlg::CreateControls()
        {
        InsertGraphDlg::CreateControls();

        auto* optionsPage = new wxPanel(GetSideBarBook());
        auto* optionsSizer = new wxBoxSizer(wxVERTICAL);
        optionsPage->SetSizer(optionsSizer);
        GetSideBarBook()->AddPage(optionsPage, _(L"Curriculum Map"), ID_OPTIONS_SECTION, true);

        // dataset selector
        auto* datasetSizer = new wxFlexGridSizer(
            2, wxSize{ wxSizerFlags::GetDefaultBorder() * 2, wxSizerFlags::GetDefaultBorder() });

        datasetSizer->Add(new wxStaticText(optionsPage, wxID_ANY, _(L"Dataset:")),
                          wxSizerFlags{}.CenterVertical());
        auto* datasetChoice = CreateDatasetChoice(optionsPage);
        datasetSizer->Add(datasetChoice);

        optionsSizer->Add(datasetSizer, wxSizerFlags{}.Border());

        // variables button
        auto* varsBox = new wxStaticBoxSizer(wxVERTICAL, optionsPage, _(L"Variables"));
        auto* varButton =
            new wxButton(varsBox->GetStaticBox(), ID_SELECT_VARS_BUTTON, _(L"Select..."));
        varsBox->Add(varButton, wxSizerFlags{}.Border(wxLEFT));

        // variable label grid
        auto* varGrid = new wxFlexGridSizer(2, wxSize{ FromDIP(12), FromDIP(2) });
        const auto addVariableLabel = [&varGrid, &varsBox](const wxString& caption)
        {
            auto* captionLabel = new wxStaticText(varsBox->GetStaticBox(), wxID_ANY, caption);
            captionLabel->SetFont(captionLabel->GetFont().Bold());
            varGrid->Add(captionLabel, wxSizerFlags{}.CenterVertical());
            auto* valueLabel = new wxStaticText(varsBox->GetStaticBox(), wxID_ANY, wxString{});
            valueLabel->SetForegroundColour(Wisteria::Settings::GetHighlightedLabelColor());
            varGrid->Add(valueLabel, wxSizerFlags{}.CenterVertical());
            return valueLabel;
        };
        m_courseVarLabel = addVariableLabel(_(L"Course:"));
        m_outcomeVarLabel = addVariableLabel(_(L"Outcome:"));
        m_levelVarLabel = addVariableLabel(_(L"Level:"));
        m_courseGroupVarLabel = addVariableLabel(_(L"Course group:"));
        m_outcomeGroupVarLabel = addVariableLabel(_(L"Outcome group:"));

        varsBox->Add(varGrid, wxSizerFlags{}.Border());
        optionsSizer->Add(varsBox, wxSizerFlags{}.Border());

        // the levels and assessed code
        auto* levelsSizer = new wxFlexGridSizer(
            2, wxSize{ wxSizerFlags::GetDefaultBorder() * 2, wxSizerFlags::GetDefaultBorder() });
        levelsSizer->Add(new wxStaticText(optionsPage, wxID_ANY, _(L"Levels:")),
                         wxSizerFlags{}.CenterVertical());
        // in the same order as GetLevelPresets()
        const wxArrayString levelChoices{ _(L"I, R, M (Introduced, Reinforced, Mastered)"),
                                          _(L"I, D, M (Introduced, Developed, Mastered)"),
                                          _(L"I, P, D (Introduced, Practiced, Demonstrated)"),
                                          _(L"I, R, E (Introduced, Reinforced, Emphasized)"),
                                          _(L"I, R, D (Introduced, Reinforced, Demonstrated)"),
                                          _(L"I, R, P (Introduced, Reinforced, Proficient)"),
                                          _(L"1, 2, 3 (Introduced, Reinforced, Mastered)") };
        m_levelsChoice = new wxChoice(optionsPage, wxID_ANY, wxDefaultPosition, wxDefaultSize,
                                      levelChoices, 0, wxGenericValidator{ &m_levelsIndex });
        levelsSizer->Add(m_levelsChoice, wxSizerFlags{}.CenterVertical());

        levelsSizer->Add(new wxStaticText(optionsPage, wxID_ANY, _(L"Assessed code:")),
                         wxSizerFlags{}.CenterVertical());
        levelsSizer->Add(new wxTextCtrl(optionsPage, wxID_ANY, wxString{}, wxDefaultPosition,
                                        wxDefaultSize, 0, wxGenericValidator{ &m_assessedCode }),
                         wxSizerFlags{}.CenterVertical());
        optionsSizer->Add(levelsSizer, wxSizerFlags{}.Border());

        optionsSizer->Add(new wxCheckBox(optionsPage, wxID_ANY,
                                         _(L"Show each outcome's highest level"), wxDefaultPosition,
                                         wxDefaultSize, 0,
                                         wxGenericValidator{ &m_showOutcomeSummary }),
                          wxSizerFlags{}.Border());
        optionsSizer->Add(new wxCheckBox(optionsPage, wxID_ANY,
                                         _(L"Show how many courses address each outcome"),
                                         wxDefaultPosition, wxDefaultSize, 0,
                                         wxGenericValidator{ &m_showOutcomeTotals }),
                          wxSizerFlags{}.Border());
        optionsSizer->Add(new wxCheckBox(optionsPage, wxID_ANY,
                                         _(L"Show how many outcomes each course addresses"),
                                         wxDefaultPosition, wxDefaultSize, 0,
                                         wxGenericValidator{ &m_showCourseTotals }),
                          wxSizerFlags{}.Border());
        optionsSizer->Add(new wxCheckBox(optionsPage, wxID_ANY,
                                         _(L"Outline levels that are out of sequence"),
                                         wxDefaultPosition, wxDefaultSize, 0,
                                         wxGenericValidator{ &m_showSequenceIssues }),
                          wxSizerFlags{}.Border());

        // showcasing, with the courses filled in once the course variable is selected
        auto* showcaseBox = new wxStaticBoxSizer(wxVERTICAL, optionsPage, _(L"Showcasing"));
        auto* showcaseCheck = new wxCheckBox(
            showcaseBox->GetStaticBox(), wxID_ANY, _(L"Showcase courses"), wxDefaultPosition,
            wxDefaultSize, 0, wxGenericValidator{ &m_showcaseCourses });
        showcaseBox->Add(showcaseCheck, wxSizerFlags{}.Border());

        auto* ghostOpacitySizer = new wxFlexGridSizer(
            2, wxSize{ wxSizerFlags::GetDefaultBorder() * 2, wxSizerFlags::GetDefaultBorder() });
        ghostOpacitySizer->Add(
            new wxStaticText(showcaseBox->GetStaticBox(), wxID_ANY, _(L"Ghost opacity:")),
            wxSizerFlags{}.CenterVertical());
        m_ghostOpacitySpin = new wxSpinCtrl(showcaseBox->GetStaticBox(), wxID_ANY);
        m_ghostOpacitySpin->SetRange(0, 255);
        m_ghostOpacitySpin->SetValidator(wxGenericValidator{ &m_ghostOpacity });
        ghostOpacitySizer->Add(m_ghostOpacitySpin);
        showcaseBox->Add(ghostOpacitySizer, wxSizerFlags{}.Border());

        m_showcaseList = new wxCheckListBox(
            showcaseBox->GetStaticBox(), wxID_ANY, wxDefaultPosition, FromDIP(wxSize{ 300, 120 }),
            wxArrayString{}, 0, wxGenericValidator{ &m_showcasedCourseIndices });
        showcaseBox->Add(m_showcaseList, wxSizerFlags{ 1 }.Expand().Border());
        optionsSizer->Add(showcaseBox, wxSizerFlags{ 1 }.Expand().Border());

        showcaseCheck->Bind(wxEVT_CHECKBOX,
                            [this](wxCommandEvent& event)
                            {
                                m_showcaseCourses = event.IsChecked();
                                OnShowcaseChanged();
                            });
        OnShowcaseChanged();

        // bind events
        datasetChoice->Bind(wxEVT_CHOICE,
                            [this]([[maybe_unused]] wxCommandEvent&) { OnDatasetChanged(); });

        varButton->Bind(wxEVT_BUTTON,
                        [this]([[maybe_unused]] wxCommandEvent&) { OnSelectVariables(); });

        CreateLegendOptionsPage();
        CreateGraphOptionsPage();
        CreatePageOptionsPage();
        }

    //-------------------------------------------
    void InsertCurriculumMapDlg::OnDatasetChanged()
        {
        m_courseVariable.clear();
        m_outcomeVariable.clear();
        m_levelVariable.clear();
        m_courseGroupVariable.clear();
        m_outcomeGroupVariable.clear();
        UpdateVariableLabels();
        }

    //-------------------------------------------
    void InsertCurriculumMapDlg::OnSelectVariables()
        {
        const auto dataset = GetSelectedDataset();
        if (dataset == nullptr)
            {
            wxMessageBox(_(L"Please select a dataset first."), _(L"No Dataset"),
                         wxOK | wxICON_INFORMATION, this);
            return;
            }

        // prefer the stored column preview info (preserves original file order)
        Data::Dataset::ColumnPreviewInfo columnInfo;
        if (GetReportBuilder() != nullptr)
            {
            const auto& importOpts = GetReportBuilder()->GetDatasetImportOptions();
            const auto foundOpts = importOpts.find(GetSelectedDatasetName());
            if (foundOpts != importOpts.cend())
                {
                columnInfo = foundOpts->second.m_columnPreviewInfo;
                }
            }
        if (columnInfo.empty())
            {
            columnInfo = dataset->BuildColumnPreviewInfo(false);
            }

        // expand any constant placeholders so the variable selection list
        // can match the real dataset columns
        const auto asDefaults = [this](const wxString& variable)
        {
            const auto expanded = ExpandVariable(variable);
            return expanded.empty() ? std::vector<wxString>{} : std::vector<wxString>{ expanded };
        };

        const auto parameters = GetParameters();
        VariableSelectDlg dlg(
            this, columnInfo,
            { MakeVariableList(parameters[0], asDefaults(m_courseVariable)),
              MakeVariableList(parameters[1], asDefaults(m_outcomeVariable)),
              MakeVariableList(parameters[2], asDefaults(m_levelVariable)),
              MakeVariableList(parameters[3], asDefaults(m_courseGroupVariable)),
              MakeVariableList(parameters[4], asDefaults(m_outcomeGroupVariable)) });

        if (dlg.ShowModal() != wxID_OK)
            {
            return;
            }

        const auto firstSelected = [&dlg](const size_t list)
        {
            const auto vars = dlg.GetSelectedVariables(list);
            return vars.empty() ? wxString{} : vars.front();
        };
        m_courseVariable = firstSelected(0);
        m_outcomeVariable = firstSelected(1);
        m_levelVariable = firstSelected(2);
        m_courseGroupVariable = firstSelected(3);
        m_outcomeGroupVariable = firstSelected(4);

        UpdateVariableLabels();
        }

    //-------------------------------------------
    void InsertCurriculumMapDlg::UpdateVariableLabels()
        {
        m_courseVarLabel->SetLabel(m_courseVariable);
        m_outcomeVarLabel->SetLabel(m_outcomeVariable);
        m_levelVarLabel->SetLabel(m_levelVariable);
        m_courseGroupVarLabel->SetLabel(m_courseGroupVariable);
        m_outcomeGroupVarLabel->SetLabel(m_outcomeGroupVariable);
        UpdateCourseList();

        GetSideBarBook()->GetCurrentPage()->Layout();
        }

    //-------------------------------------------
    void InsertCurriculumMapDlg::UpdateCourseList()
        {
        m_showcaseList->GetValidator()->TransferFromWindow();
        const auto previouslyChecked = GetCheckedCourses();

        m_courseChoices.clear();
        const auto dataset = GetSelectedDataset();
        if (dataset != nullptr && !m_courseVariable.empty())
            {
            const auto courseColumn = dataset->GetCategoricalColumn(GetCourseVariable());
            if (courseColumn != dataset->GetCategoricalColumns().cend())
                {
                // in the order that the courses first appear in the data
                for (size_t i = 0; i < dataset->GetRowCount(); ++i)
                    {
                    const wxString course{ courseColumn->GetValueAsLabel(i) };
                    if (!course.empty() && m_courseChoices.Index(course, false) == wxNOT_FOUND)
                        {
                        m_courseChoices.Add(course);
                        }
                    }
                }
            }
        m_showcaseList->Set(m_courseChoices);

        SetShowcasedCourses(previouslyChecked);
        m_showcaseList->GetValidator()->TransferToWindow();
        }

    //-------------------------------------------
    void InsertCurriculumMapDlg::SetShowcasedCourses(const std::vector<wxString>& courses)
        {
        m_showcasedCourseIndices.clear();
        for (const auto& course : courses)
            {
            const int index{ m_courseChoices.Index(course, false) };
            if (index != wxNOT_FOUND)
                {
                m_showcasedCourseIndices.Add(index);
                }
            }
        }

    //-------------------------------------------
    std::vector<wxString> InsertCurriculumMapDlg::GetShowcasedCourses() const
        {
        return m_showcaseCourses ? GetCheckedCourses() : std::vector<wxString>{};
        }

    //-------------------------------------------
    void InsertCurriculumMapDlg::OnShowcaseChanged()
        {
        m_showcaseList->Enable(m_showcaseCourses);
        m_ghostOpacitySpin->Enable(m_showcaseCourses);
        }

    //-------------------------------------------
    std::vector<wxString> InsertCurriculumMapDlg::GetCheckedCourses() const
        {
        std::vector<wxString> courses;
        for (const auto index : m_showcasedCourseIndices)
            {
            if (index >= 0 && std::cmp_less(index, m_courseChoices.size()))
                {
                courses.push_back(m_courseChoices[static_cast<size_t>(index)]);
                }
            }
        return courses;
        }

    //-------------------------------------------
    bool InsertCurriculumMapDlg::Validate()
        {
        if (GetSelectedDataset() == nullptr)
            {
            wxMessageBox(_(L"Please select a dataset."), _(L"No Dataset"), wxOK | wxICON_WARNING,
                         this);
            return false;
            }

        if (m_courseVariable.empty() || m_outcomeVariable.empty() || m_levelVariable.empty())
            {
            wxMessageBox(_(L"Please select a course, an outcome, and a level variable."),
                         _(L"Variable Not Specified"), wxOK | wxICON_WARNING, this);
            OnSelectVariables();
            return false;
            }

        m_showcaseList->GetValidator()->TransferFromWindow();
        if (m_showcaseCourses && GetCheckedCourses().empty())
            {
            wxMessageBox(_(L"Check at least one course to showcase, or turn off showcasing."),
                         _(L"No Courses Showcased"), wxOK | wxICON_WARNING, this);
            return false;
            }

        return true;
        }

    //-------------------------------------------
    void InsertCurriculumMapDlg::LoadFromGraph(const Graphs::Graph2D& graph)
        {
        const auto* curriculumMap = dynamic_cast<const Graphs::CurriculumMap*>(&graph);
        if (curriculumMap == nullptr)
            {
            return;
            }

        LoadGraphOptions(graph);

        SelectDataset(curriculumMap->GetPropertyTemplate(L"dataset"));

        m_courseVariable = curriculumMap->GetPropertyTemplate(L"variables.course");
        m_outcomeVariable = curriculumMap->GetPropertyTemplate(L"variables.outcome");
        m_levelVariable = curriculumMap->GetPropertyTemplate(L"variables.level");
        m_courseGroupVariable = curriculumMap->GetPropertyTemplate(L"variables.course-group");
        m_outcomeGroupVariable = curriculumMap->GetPropertyTemplate(L"variables.outcome-group");
        UpdateVariableLabels();

        // select the matching preset, or keep the graph's own levels
        const auto sameLevels = [](const std::vector<Graphs::CurriculumLevel>& lhs,
                                   const std::vector<Graphs::CurriculumLevel>& rhs)
        {
            return std::ranges::equal(lhs, rhs,
                                      [](const auto& left, const auto& right)
                                      {
                                          return left.m_code == right.m_code &&
                                                 left.m_label == right.m_label &&
                                                 left.m_color == right.m_color;
                                      });
        };
        const auto presets = GetLevelPresets();
        const auto foundPreset =
            std::ranges::find_if(presets, [&sameLevels, curriculumMap](const auto& preset)
                                 { return sameLevels(preset, curriculumMap->GetLevels()); });
        if (foundPreset != presets.cend())
            {
            m_levelsIndex = static_cast<int>(std::distance(presets.cbegin(), foundPreset));
            }
        else
            {
            m_customLevels = curriculumMap->GetLevels();
            wxString customCodes;
            for (const auto& level : m_customLevels)
                {
                customCodes.append(level.m_code).append(L", ");
                }
            customCodes.RemoveLast(2);
            m_levelsChoice->Append(wxString::Format(_(L"%s (custom)"), customCodes));
            m_levelsIndex = static_cast<int>(presets.size());
            }

        m_assessedCode = curriculumMap->GetAssessedCode();
        m_showOutcomeSummary = curriculumMap->IsShowingOutcomeSummary();
        m_showCourseTotals = curriculumMap->IsShowingCourseTotals();
        m_showOutcomeTotals = curriculumMap->IsShowingOutcomeTotals();
        m_showSequenceIssues = curriculumMap->IsShowingSequenceIssues();
        m_ghostOpacity = curriculumMap->GetGhostOpacity();
        // showcased courses that are no longer in the data are dropped
        SetShowcasedCourses(curriculumMap->GetShowcasedCourses());
        m_showcaseCourses = !m_showcasedCourseIndices.empty();

        TransferDataToWindow();
        OnShowcaseChanged();
        }

    //-------------------------------------------
    std::shared_ptr<Graphs::CurriculumMap>
    InsertCurriculumMapDlg::BuildCurriculumMap(const Graphs::Graph2D* oldGraph)
        {
        auto plot = std::make_shared<Graphs::CurriculumMap>(GetCanvas());
        if (oldGraph != nullptr)
            {
            plot->SetId(oldGraph->GetId());
            }
        ApplyGraphOptions(*plot);
        ApplyPageOptions(*plot);

        // the levels and assessed code are applied before the data is read
        plot->SetLevels(GetLevels());
        plot->SetAssessedCode(GetAssessedCode());

        const auto asOptional = [](const wxString& variable)
        { return variable.empty() ? std::nullopt : std::optional<wxString>{ variable }; };
        plot->SetData(GetSelectedDataset(), GetCourseVariable(), GetOutcomeVariable(),
                      GetLevelVariable(), asOptional(GetCourseGroupVariable()),
                      asOptional(GetOutcomeGroupVariable()));
        plot->ShowOutcomeSummary(IsShowingOutcomeSummary());
        plot->ShowCourseTotals(IsShowingCourseTotals());
        plot->ShowOutcomeTotals(IsShowingOutcomeTotals());
        plot->ShowSequenceIssues(IsShowingSequenceIssues());
        plot->ShowcaseCourses(GetShowcasedCourses());
        plot->SetGhostOpacity(GetGhostOpacity());
        ApplyAxisOverrides(*plot);

        if (oldGraph != nullptr)
            {
            const auto* oldMap = dynamic_cast<const Graphs::CurriculumMap*>(oldGraph);
            WisteriaView::CarryForwardProperty(*oldGraph, *plot, L"dataset",
                                               GetSelectedDatasetName(),
                                               oldGraph->GetPropertyTemplate(L"dataset"));
            WisteriaView::CarryForwardProperty(
                *oldGraph, *plot, L"variables.course", GetCourseVariable(),
                oldMap != nullptr ? oldMap->GetCourseColumnName() : wxString{});
            WisteriaView::CarryForwardProperty(
                *oldGraph, *plot, L"variables.outcome", GetOutcomeVariable(),
                oldMap != nullptr ? oldMap->GetOutcomeColumnName() : wxString{});
            WisteriaView::CarryForwardProperty(
                *oldGraph, *plot, L"variables.level", GetLevelVariable(),
                oldMap != nullptr ? oldMap->GetLevelColumnName() : wxString{});
            WisteriaView::CarryForwardProperty(
                *oldGraph, *plot, L"variables.course-group", GetCourseGroupVariable(),
                oldMap != nullptr ? oldMap->GetCourseGroupColumnName() : wxString{});
            WisteriaView::CarryForwardProperty(
                *oldGraph, *plot, L"variables.outcome-group", GetOutcomeGroupVariable(),
                oldMap != nullptr ? oldMap->GetOutcomeGroupColumnName() : wxString{});
            }
        else
            {
            plot->SetPropertyTemplate(L"dataset", GetSelectedDatasetName());
            plot->SetPropertyTemplate(L"variables.course", GetCourseVariable());
            plot->SetPropertyTemplate(L"variables.outcome", GetOutcomeVariable());
            plot->SetPropertyTemplate(L"variables.level", GetLevelVariable());
            const auto setOptionalTemplate =
                [&plot](const wxString& property, const wxString& variable)
            {
                if (!variable.empty())
                    {
                    plot->SetPropertyTemplate(property, variable);
                    }
            };
            setOptionalTemplate(L"variables.course-group", GetCourseGroupVariable());
            setOptionalTemplate(L"variables.outcome-group", GetOutcomeGroupVariable());
            }

        const auto showcasedCourses = GetShowcasedCourses();
        for (size_t i = 0; i < showcasedCourses.size(); ++i)
            {
            plot->SetPropertyTemplate(wxString::Format(_DT(L"showcase-courses[%zu]"), i),
                                      showcasedCourses[i]);
            }

        return plot;
        }
    } // namespace Wisteria::UI
