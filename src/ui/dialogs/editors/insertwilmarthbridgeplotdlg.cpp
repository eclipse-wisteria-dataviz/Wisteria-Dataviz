///////////////////////////////////////////////////////////////////////////////
// Name:        insertwilmarthbridgeplotdlg.cpp
// Author:      Blake Madden
// Copyright:   (c) 2005-2026 Blake Madden
// License:     3-Clause BSD license
// SPDX-License-Identifier: BSD-3-Clause
///////////////////////////////////////////////////////////////////////////////

#include "insertwilmarthbridgeplotdlg.h"
#include "../../app/wisteriaview.h"
#include "../../math/safe_math.h"
#include "../../reporting/reportenumconvert.h"
#include "../variableselectdlg.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <optional>
#include <wx/numformatter.h>
#include <wx/valgen.h>

namespace Wisteria::UI
    {
    //-------------------------------------------
    InsertWilmarthBridgePlotDlg::InsertWilmarthBridgePlotDlg(
        Canvas* canvas, const ReportBuilder* reportBuilder, wxWindow* parent,
        const wxString& caption, const wxWindowID id, const wxPoint& pos, const wxSize& size,
        const long style, EditMode editMode)
        : InsertGraphDlg(canvas, reportBuilder, parent, caption, id, pos, size, style, editMode)
        {
        CreateControls();
        FinalizeControls();

        SetMinSize(GetSize());

        Centre();
        }

    //-------------------------------------------
    std::vector<DataGuideParameter> InsertWilmarthBridgePlotDlg::GetParameters()
        {
        const std::vector<Data::Dataset::ColumnImportType> labelTypes{
            Data::Dataset::ColumnImportType::String, Data::Dataset::ColumnImportType::Discrete,
            Data::Dataset::ColumnImportType::DichotomousString,
            Data::Dataset::ColumnImportType::DichotomousDiscrete,
            Data::Dataset::ColumnImportType::Numeric
        };
        const std::vector<Data::Dataset::ColumnImportType> periodTypes{
            Data::Dataset::ColumnImportType::Numeric, Data::Dataset::ColumnImportType::Date
        };
        const std::vector<Data::Dataset::ColumnImportType> flagTypes{
            Data::Dataset::ColumnImportType::Numeric, Data::Dataset::ColumnImportType::Discrete,
            Data::Dataset::ColumnImportType::DichotomousDiscrete
        };

        // the order here is the order of the lists in the variable selection dialog
        return {
            { .m_name = _(L"Label"),
              .m_types = labelTypes,
              .m_requirement = DataGuideRequirement::Required,
              .m_description =
                  _(L"Identifies each observation, which is drawn as one column of cells."),
              .m_values = {},
              .m_multiple = false,
              .m_condition = wxString{},
              .m_group = wxString{} },
            { .m_name = _(L"Entry"),
              .m_types = periodTypes,
              .m_requirement = DataGuideRequirement::Optional,
              .m_description =
                  _(L"The period the observation entered the study. Defaults to the first period. "
                    "Must be the same type as Exit."),
              .m_values = {},
              .m_multiple = false,
              .m_condition = wxString{},
              .m_group = wxString{} },
            { .m_name = _(L"Exit"),
              .m_types = periodTypes,
              .m_requirement = DataGuideRequirement::Required,
              .m_description =
                  _(L"The last period the observation was under observation, whether its event "
                    "occurred or follow-up simply ended."),
              .m_values = {},
              .m_multiple = false,
              .m_condition = wxString{},
              .m_group = wxString{} },
            { .m_name = _(L"Status"),
              .m_types = flagTypes,
              .m_requirement = DataGuideRequirement::Optional,
              .m_description =
                  _(L"Whether the exit was an event or a censoring. Missing counts as an event."),
              .m_values = { { L"1", _(L"Event occurred") }, { L"0", _(L"Censored") } },
              .m_multiple = false,
              .m_condition = wxString{},
              .m_group = wxString{} },
            { .m_name = _(L"Intermediate Events"),
              .m_types = periodTypes,
              .m_requirement = DataGuideRequirement::Optional,
              .m_description =
                  _(L"The periods when an observation had an intermediate event partway "
                    "through the study (e.g., a transplant), blank if never. Cells change color "
                    "from each event onward. Select them in the order they occur. Must be the "
                    "same type as Exit."),
              .m_values = {},
              .m_multiple = true,
              .m_condition = wxString{},
              .m_group = wxString{} }
        };
        }

    //-------------------------------------------
    DataGuide InsertWilmarthBridgePlotDlg::GetDataGuide() const
        {
        DataGuide guide;
        guide.m_title = _(L"Wilmarth Bridge Plot");
        guide.m_iconName = L"images/wilmarth-bridge.svg";
        guide.m_summary =
            _(L"Shows observations fading out of a study over time as a grid of characters, "
              "where the tapering silhouette traces the survival curve.");
        guide.m_requirements =
            _(L"One row per observation, with the period it entered the study and the period "
              "it exited.");
        guide.m_shape = DataGuideShape::Long;
        guide.m_parameters = GetParameters();

        DataGuideExample inscription;
        inscription.m_title = _(L"Example: fading inscription");
        inscription.m_columns = { { _(L"Letter"), _(L"Label") },
                                  { _(L"Entered"), _(L"Entry") },
                                  { _(L"Faded"), _(L"Exit") },
                                  { _(L"Status"), _(L"Status") } };
        inscription.m_rows = { { L"F", L"1963", L"1967", L"" },
                               { L"O", L"1963", L"1963", L"" },
                               { L"R", L"1963", L"1971", L"0" } };

        DataGuideExample patients;
        patients.m_title = _(L"Example: transplant survival trial");
        patients.m_columns = { { _(L"Patient"), _(L"Label") },
                               { _(L"Month"), _(L"Exit") },
                               { _(L"Died"), _(L"Status") },
                               { _(L"Transplant"), _(L"Intermediate Events") },
                               { _(L"Rejection"), _(L"Intermediate Events") } };
        patients.m_rows = { { L"P01", L"2", L"1", L"", L"" },
                            { L"P02", L"5", L"0", L"2", L"" },
                            { L"P03", L"6", L"1", L"1", L"4" },
                            { L"P04", L"8", L"0", L"3", L"" } };
        guide.m_examples = { std::move(inscription), std::move(patients) };
        guide.m_missingData = {
            _(L"Label: a missing label is still drawn and counted, just with blank cells."),
            _(L"Entry: a missing value defaults to the first period."),
            _(L"Exit: a row with no exit value is left out of the statistics, but its column "
              "is still reserved in the plot. A fully empty row separates groups visually."),
            _(L"Status: a missing value is treated as an event, not a censoring."),
            _(L"Intermediate events: a missing value means the event never occurred.")
        };
        guide.m_notes = {
            _(L"The entry, exit, and intermediate event columns can be dates instead of numbers, "
              "as long as they are all the same type."),
            _(L"Sort the data by exit period first to get a clean, tapering shape."),
            _(L"A study end is required when the status column has censored observations. "
              "A censored observation still under observation at the study end is marked as "
              "having survived, while one censored earlier is marked as lost to follow-up."),
            _(L"The stage colors come from the color scheme: the first color is for before any "
              "intermediate event, followed by one for each intermediate event.")
        };
        return guide;
        }

    //-------------------------------------------
    void InsertWilmarthBridgePlotDlg::CreateControls()
        {
        InsertGraphDlg::CreateControls();

        auto* optionsPage = new wxPanel(GetSideBarBook());
        auto* optionsSizer = new wxBoxSizer(wxVERTICAL);
        optionsPage->SetSizer(optionsSizer);
        GetSideBarBook()->AddPage(optionsPage, _(L"Wilmarth Bridge Plot"), ID_OPTIONS_SECTION,
                                  true);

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

        const auto addVarRow = [varGrid, varsBox](const wxString& caption)
        {
            auto* rowLabel = new wxStaticText(varsBox->GetStaticBox(), wxID_ANY, caption);
            rowLabel->SetFont(rowLabel->GetFont().Bold());
            varGrid->Add(rowLabel, wxSizerFlags{}.CenterVertical());
            auto* valueLabel = new wxStaticText(varsBox->GetStaticBox(), wxID_ANY, wxString{});
            valueLabel->SetForegroundColour(Wisteria::Settings::GetHighlightedLabelColor());
            varGrid->Add(valueLabel, wxSizerFlags{}.CenterVertical());
            return valueLabel;
        };

        m_labelVarLabel = addVarRow(_(L"Label:"));
        m_entryVarLabel = addVarRow(_(L"Entry:"));
        m_exitVarLabel = addVarRow(_(L"Exit:"));
        m_statusVarLabel = addVarRow(_(L"Status:"));
        m_intermediateEventsVarLabel = addVarRow(_(L"Intermediate events:"));

        varsBox->Add(varGrid, wxSizerFlags{}.Border());
        optionsSizer->Add(varsBox, wxSizerFlags{}.Border());

        // study period, entered as numbers or dates to match the exit column
        auto* periodBox = new wxStaticBoxSizer(wxVERTICAL, optionsPage, _(L"Study period"));

        m_numericPeriodPanel = new wxPanel(periodBox->GetStaticBox());
        auto* numericGrid = new wxFlexGridSizer(
            2, wxSize{ wxSizerFlags::GetDefaultBorder() * 2, wxSizerFlags::GetDefaultBorder() });
        numericGrid->Add(new wxStaticText(m_numericPeriodPanel, wxID_ANY, _(L"First period:")),
                         wxSizerFlags{}.CenterVertical());
        numericGrid->Add(new wxTextCtrl(m_numericPeriodPanel, wxID_ANY, wxString{},
                                        wxDefaultPosition, wxDefaultSize, 0,
                                        wxGenericValidator{ &m_firstPeriodText }));
        numericGrid->Add(new wxStaticText(m_numericPeriodPanel, wxID_ANY, _(L"Study end:")),
                         wxSizerFlags{}.CenterVertical());
        numericGrid->Add(new wxTextCtrl(m_numericPeriodPanel, wxID_ANY, wxString{},
                                        wxDefaultPosition, wxDefaultSize, 0,
                                        wxGenericValidator{ &m_studyEndText }));
        m_numericPeriodPanel->SetSizer(numericGrid);
        periodBox->Add(m_numericPeriodPanel, wxSizerFlags{}.Border());

        m_datePeriodPanel = new wxPanel(periodBox->GetStaticBox());
        auto* dateGrid = new wxFlexGridSizer(
            2, wxSize{ wxSizerFlags::GetDefaultBorder() * 2, wxSizerFlags::GetDefaultBorder() });
        dateGrid->Add(new wxStaticText(m_datePeriodPanel, wxID_ANY, _(L"First period:")),
                      wxSizerFlags{}.CenterVertical());
        m_firstPeriodPicker =
            new wxDatePickerCtrl(m_datePeriodPanel, wxID_ANY, wxDefaultDateTime, wxDefaultPosition,
                                 wxDefaultSize, wxDP_DROPDOWN | wxDP_ALLOWNONE | wxDP_SHOWCENTURY);
        dateGrid->Add(m_firstPeriodPicker);
        dateGrid->Add(new wxStaticText(m_datePeriodPanel, wxID_ANY, _(L"Study end:")),
                      wxSizerFlags{}.CenterVertical());
        m_studyEndPicker =
            new wxDatePickerCtrl(m_datePeriodPanel, wxID_ANY, wxDefaultDateTime, wxDefaultPosition,
                                 wxDefaultSize, wxDP_DROPDOWN | wxDP_ALLOWNONE | wxDP_SHOWCENTURY);
        dateGrid->Add(m_studyEndPicker);
        m_datePeriodPanel->SetSizer(dateGrid);
        periodBox->Add(m_datePeriodPanel, wxSizerFlags{}.Border());
        m_datePeriodPanel->Hide();

        m_dataRangeHint = new wxStaticText(periodBox->GetStaticBox(), wxID_ANY, wxString{});
        m_dataRangeHint->SetForegroundColour(Wisteria::Settings::GetHighlightedLabelColor());
        periodBox->Add(m_dataRangeHint, wxSizerFlags{}.Border(wxLEFT | wxRIGHT | wxBOTTOM));
        m_dataRangeHint->Hide();

        optionsSizer->Add(periodBox, wxSizerFlags{}.Border());

        // display options
        auto* displaySizer = new wxFlexGridSizer(
            2, wxSize{ wxSizerFlags::GetDefaultBorder() * 2, wxSizerFlags::GetDefaultBorder() });

        displaySizer->Add(new wxStaticText(optionsPage, wxID_ANY, _(L"Fade effect:")),
                          wxSizerFlags{}.CenterVertical());
        const wxArrayString fadeChoices{ _(L"None"), _(L"Remaining lifetime"), _(L"Elapsed time") };
        displaySizer->Add(new wxChoice(optionsPage, wxID_ANY, wxDefaultPosition, wxDefaultSize,
                                       fadeChoices, 0,
                                       wxGenericValidator{ &m_fadeEffectSelection }));

        displaySizer->Add(new wxStaticText(optionsPage, wxID_ANY, _(L"Observation display:")),
                          wxSizerFlags{}.CenterVertical());
        const wxArrayString anonymizeChoices{ _(L"Labels"), _(L"Dots (anonymized)") };
        displaySizer->Add(new wxChoice(optionsPage, wxID_ANY, wxDefaultPosition, wxDefaultSize,
                                       anonymizeChoices, 0,
                                       wxGenericValidator{ &m_anonymizeSelection }));

        displaySizer->Add(new wxStaticText(optionsPage, wxID_ANY, _(L"Survival statistics:")),
                          wxSizerFlags{}.CenterVertical());
        const wxArrayString survivalChoices{ _(L"None"), _(L"At-risk count"),
                                             _(L"Survival probability"),
                                             _(L"At-risk count and survival probability") };
        auto* survivalChoice =
            new wxChoice(optionsPage, wxID_ANY, wxDefaultPosition, wxDefaultSize, survivalChoices,
                         0, wxGenericValidator{ &m_survivalDisplaySelection });
        displaySizer->Add(survivalChoice);

        displaySizer->AddSpacer(0);
        m_survivalHeaderCheck = new wxCheckBox(
            optionsPage, wxID_ANY, _(L"Show survival statistics header"), wxDefaultPosition,
            wxDefaultSize, 0, wxGenericValidator{ &m_showSurvivalHeader });
        m_survivalHeaderCheck->Enable(false);
        displaySizer->Add(m_survivalHeaderCheck);
        survivalChoice->Bind(wxEVT_CHOICE, [this](const wxCommandEvent& evt)
                             { m_survivalHeaderCheck->Enable(evt.GetSelection() != 0); });

        optionsSizer->Add(displaySizer, wxSizerFlags{}.Border());

        // labels
        auto* labelsBox = new wxStaticBoxSizer(wxVERTICAL, optionsPage, _(L"Labels"));
        auto* labelsParent = labelsBox->GetStaticBox();
        auto* labelsGrid = new wxFlexGridSizer(
            2, wxSize{ wxSizerFlags::GetDefaultBorder() * 2, wxSizerFlags::GetDefaultBorder() });
        // wide enough for labels like "Survived (censored)" or "Lost to follow-up"
        const wxSize labelBoxSize{ FromDIP(wxSize{ 200, -1 }) };

        labelsGrid->Add(new wxStaticText(labelsParent, wxID_ANY, _(L"Period title:")),
                        wxSizerFlags{}.CenterVertical());
        labelsGrid->Add(new wxTextCtrl(labelsParent, wxID_ANY, wxString{}, wxDefaultPosition,
                                       labelBoxSize, 0, wxGenericValidator{ &m_periodTitle }));

        labelsGrid->Add(new wxStaticText(labelsParent, wxID_ANY, _(L"Terminal row:")),
                        wxSizerFlags{}.CenterVertical());
        m_terminalRowText =
            new wxTextCtrl(labelsParent, wxID_ANY, wxString{}, wxDefaultPosition, labelBoxSize, 0,
                           wxGenericValidator{ &m_terminalRowLabel });
        labelsGrid->Add(m_terminalRowText);

        // the legend labels for the markers
        const auto addMarkerLabel = [&](const wxString& caption, wxString* value)
        {
            auto* captionText = new wxStaticText(labelsParent, wxID_ANY, caption);
            auto* labelText = new wxTextCtrl(labelsParent, wxID_ANY, wxString{}, wxDefaultPosition,
                                             labelBoxSize, 0, wxGenericValidator{ value });
            labelsGrid->Add(captionText, wxSizerFlags{}.CenterVertical());
            labelsGrid->Add(labelText);
            m_markerLabelControls.push_back(captionText);
            m_markerLabelControls.push_back(labelText);
        };
        addMarkerLabel(_(L"Event:"), &m_eventLabel);
        addMarkerLabel(_(L"Censored:"), &m_censoredLabel);
        addMarkerLabel(_(L"Survived:"), &m_survivedLabel);

        labelsBox->Add(labelsGrid, wxSizerFlags{}.Border());
        optionsSizer->Add(labelsBox, wxSizerFlags{}.Border());

        // markers
        auto* markersBox = new wxStaticBoxSizer(wxVERTICAL, optionsPage, _(L"Markers"));
        auto* markersParent = markersBox->GetStaticBox();
        m_markersBox = markersParent;
        auto* markersGrid = new wxFlexGridSizer(
            2, wxSize{ wxSizerFlags::GetDefaultBorder() * 2, wxSizerFlags::GetDefaultBorder() });
        const auto shapeNames = GetPointShapeNames();

        markersGrid->Add(new wxStaticText(markersParent, wxID_ANY, _(L"Event:")),
                         wxSizerFlags{}.CenterVertical());
        markersGrid->Add(new wxChoice(markersParent, wxID_ANY, wxDefaultPosition, wxDefaultSize,
                                      shapeNames, 0,
                                      wxGenericValidator{ &m_eventMarkerShapeName }));

        markersGrid->Add(new wxStaticText(markersParent, wxID_ANY, _(L"Censored:")),
                         wxSizerFlags{}.CenterVertical());
        markersGrid->Add(new wxChoice(markersParent, wxID_ANY, wxDefaultPosition, wxDefaultSize,
                                      shapeNames, 0,
                                      wxGenericValidator{ &m_censoredMarkerShapeName }));

        markersGrid->Add(new wxStaticText(markersParent, wxID_ANY, _(L"Survived:")),
                         wxSizerFlags{}.CenterVertical());
        markersGrid->Add(new wxChoice(markersParent, wxID_ANY, wxDefaultPosition, wxDefaultSize,
                                      shapeNames, 0,
                                      wxGenericValidator{ &m_survivedMarkerShapeName }));

        markersBox->Add(markersGrid, wxSizerFlags{}.Border());

        markersBox->Add(new wxCheckBox(markersParent, wxID_ANY, _(L"Show event markers"),
                                       wxDefaultPosition, wxDefaultSize, 0,
                                       wxGenericValidator{ &m_showEventMarkers }),
                        wxSizerFlags{}.Border());

        markersBox->Add(new wxCheckBox(markersParent, wxID_ANY, _(L"Show censored markers"),
                                       wxDefaultPosition, wxDefaultSize, 0,
                                       wxGenericValidator{ &m_showCensoredMarkers }),
                        wxSizerFlags{}.Border());

        markersBox->Add(new wxCheckBox(markersParent, wxID_ANY, _(L"Show survived markers"),
                                       wxDefaultPosition, wxDefaultSize, 0,
                                       wxGenericValidator{ &m_showSurvivedMarkers }),
                        wxSizerFlags{}.Border());

        optionsSizer->Add(markersBox, wxSizerFlags{}.Border());

        // bind events
        datasetChoice->Bind(wxEVT_CHOICE,
                            [this]([[maybe_unused]] wxCommandEvent&) { OnDatasetChanged(); });

        varButton->Bind(wxEVT_BUTTON,
                        [this]([[maybe_unused]] wxCommandEvent&) { OnSelectVariables(); });

        // set the initial enabled states (e.g., no markers until a status column is chosen)
        UpdateVariableLabels();

        CreateLegendOptionsPage(false, 4);
        CreateGraphOptionsPage();
        CreatePageOptionsPage();
        }

    //-------------------------------------------
    void InsertWilmarthBridgePlotDlg::OnDatasetChanged()
        {
        m_labelVariable.clear();
        m_exitVariable.clear();
        m_entryVariable.clear();
        m_statusVariable.clear();
        m_intermediateEventVariables.clear();
        UpdateVariableLabels();
        }

    //-------------------------------------------
    void InsertWilmarthBridgePlotDlg::OnSelectVariables()
        {
        const auto dataset = GetSelectedDataset();
        if (dataset == nullptr)
            {
            wxMessageBox(_(L"Please select a dataset first."), _(L"No Dataset"),
                         wxOK | wxICON_INFORMATION, this);
            return;
            }

        Data::Dataset::ColumnPreviewInfo columnInfo;
        if (GetReportBuilder() != nullptr)
            {
            const auto& importOpts = GetReportBuilder()->GetDatasetImportOptions();
            const auto foundPos = importOpts.find(GetSelectedDatasetName());
            if (foundPos != importOpts.cend())
                {
                columnInfo = foundPos->second.m_columnPreviewInfo;
                }
            }
        if (columnInfo.empty())
            {
            columnInfo = dataset->BuildColumnPreviewInfo(false);
            }

        const auto asList = [](const wxString& variable)
        { return variable.empty() ? std::vector<wxString>{} : std::vector<wxString>{ variable }; };
        const std::array<std::vector<wxString>, 5> currentVariables{
            asList(m_labelVariable), asList(m_entryVariable), asList(m_exitVariable),
            asList(m_statusVariable), m_intermediateEventVariables
        };
        const auto parameters = GetParameters();
        std::vector<VariableSelectDlg::VariableListInfo> variableLists;
        for (size_t paramIndex = 0; paramIndex < parameters.size(); ++paramIndex)
            {
            variableLists.push_back(
                MakeVariableList(parameters[paramIndex], currentVariables[paramIndex]));
            }
        VariableSelectDlg dlg(this, columnInfo, variableLists);

        if (dlg.ShowModal() != wxID_OK)
            {
            return;
            }

        const auto labelVars = dlg.GetSelectedVariables(0);
        m_labelVariable = labelVars.empty() ? wxString{} : labelVars.front();

        const auto entryVars = dlg.GetSelectedVariables(1);
        m_entryVariable = entryVars.empty() ? wxString{} : entryVars.front();

        const auto exitVars = dlg.GetSelectedVariables(2);
        m_exitVariable = exitVars.empty() ? wxString{} : exitVars.front();

        const auto statusVars = dlg.GetSelectedVariables(3);
        m_statusVariable = statusVars.empty() ? wxString{} : statusVars.front();

        m_intermediateEventVariables = dlg.GetSelectedVariables(4);

        UpdateVariableLabels();
        }

    //-------------------------------------------
    void InsertWilmarthBridgePlotDlg::UpdateVariableLabels()
        {
        m_labelVarLabel->SetLabel(m_labelVariable);
        m_exitVarLabel->SetLabel(m_exitVariable);
        m_entryVarLabel->SetLabel(m_entryVariable);
        m_statusVarLabel->SetLabel(m_statusVariable);
        wxString intermediateEventsText;
        for (const auto& eventName : m_intermediateEventVariables)
            {
            if (!intermediateEventsText.empty())
                {
                intermediateEventsText += L", ";
                }
            intermediateEventsText += eventName;
            }
        m_intermediateEventsVarLabel->SetLabel(intermediateEventsText);

        // the plot never draws the terminal row if anything is censored
        m_terminalRowText->Enable(!HasCensoredObservations());

        // the plot only draws markers with a status column
        const bool hasStatus = !m_statusVariable.empty();
        m_markersBox->Enable(hasStatus);
        for (auto* control : m_markerLabelControls)
            {
            control->Enable(hasStatus);
            }

        UpdatePeriodRangeControls();
        }

    //-------------------------------------------
    bool InsertWilmarthBridgePlotDlg::HasCensoredObservations() const
        {
        const auto dataset = GetSelectedDataset();
        if (dataset == nullptr || m_statusVariable.empty())
            {
            return false;
            }

        // a row without an exit value is left out of the plot
        const auto exitContinuousCol = dataset->GetContinuousColumn(m_exitVariable);
        const auto exitDateCol = dataset->GetDateColumn(m_exitVariable);
        const auto isExitMissing = [&](const size_t row)
        {
            if (exitContinuousCol != dataset->GetContinuousColumns().cend())
                {
                return exitContinuousCol->IsMissingData(row);
                }
            if (exitDateCol != dataset->GetDateColumns().cend())
                {
                return exitDateCol->IsMissingData(row);
                }
            return false;
        };

        // same rules as the plot: 1 is an event, a missing value is an event,
        // and any other value is a censoring
        const auto statusContinuousCol = dataset->GetContinuousColumn(m_statusVariable);
        const auto statusCategoricalCol = dataset->GetCategoricalColumn(m_statusVariable);
        for (size_t i = 0; i < dataset->GetRowCount(); ++i)
            {
            if (isExitMissing(i))
                {
                continue;
                }
            if (statusContinuousCol != dataset->GetContinuousColumns().cend())
                {
                if (!statusContinuousCol->IsMissingData(i) &&
                    !compare_doubles(statusContinuousCol->GetValue(i), 1.0))
                    {
                    return true;
                    }
                }
            else if (statusCategoricalCol != dataset->GetCategoricalColumns().cend() &&
                     !statusCategoricalCol->IsMissingData(i))
                {
                double value{ 0 };
                if (!statusCategoricalCol->GetValueAsLabel(i).ToDouble(&value) ||
                    !compare_doubles(value, 1.0))
                    {
                    return true;
                    }
                }
            }
        return false;
        }

    //-------------------------------------------
    bool InsertWilmarthBridgePlotDlg::TransferDataToWindow()
        {
        if (!InsertGraphDlg::TransferDataToWindow())
            {
            return false;
            }
        m_firstPeriodPicker->SetValue(m_firstPeriodDate);
        m_studyEndPicker->SetValue(m_studyEndDate);
        m_survivalHeaderCheck->Enable(m_survivalDisplaySelection != 0);
        return true;
        }

    //-------------------------------------------
    bool InsertWilmarthBridgePlotDlg::TransferDataFromWindow()
        {
        if (!InsertGraphDlg::TransferDataFromWindow())
            {
            return false;
            }
        m_firstPeriodDate = m_firstPeriodPicker->GetValue();
        m_studyEndDate = m_studyEndPicker->GetValue();
        return true;
        }

    //-------------------------------------------
    bool InsertWilmarthBridgePlotDlg::IsExitDateColumn() const
        {
        const auto dataset = GetSelectedDataset();
        return dataset != nullptr && !m_exitVariable.empty() &&
               dataset->GetDateColumn(m_exitVariable) != dataset->GetDateColumns().cend();
        }

    //-------------------------------------------
    void InsertWilmarthBridgePlotDlg::UpdatePeriodRangeControls()
        {
        const bool usingDates = IsExitDateColumn();
        m_numericPeriodPanel->Show(!usingDates);
        m_datePeriodPanel->Show(usingDates);

        const auto dataBounds = GetDataPeriodBounds();
        m_dataRangeHint->SetLabel(dataBounds.has_value() ?
                                      wxString::Format(
                                          /* TRANSLATORS: the 1st %s and 2nd %s are the earliest and
                                             latest periods in the data, as numbers or dates. */
                                          _(L"Data runs from %s to %s"),
                                          FormatPeriodValue(dataBounds->first),
                                          FormatPeriodValue(dataBounds->second)) :
                                      wxString{});
        m_dataRangeHint->Show(dataBounds.has_value());

        // the options page (the study period box's parent), even if it isn't the current page
        m_dataRangeHint->GetGrandParent()->Layout();
        }

    //-------------------------------------------
    std::optional<std::pair<double, double>>
    InsertWilmarthBridgePlotDlg::GetDataPeriodBounds() const
        {
        const auto dataset = GetSelectedDataset();
        if (dataset == nullptr || m_exitVariable.empty())
            {
            return std::nullopt;
            }

        // the same columns that the plot builds its periods from
        std::vector<wxString> periodColumns{ m_exitVariable };
        if (!m_entryVariable.empty())
            {
            periodColumns.push_back(m_entryVariable);
            }
        periodColumns.insert(periodColumns.end(), m_intermediateEventVariables.cbegin(),
                             m_intermediateEventVariables.cend());

        std::optional<std::pair<double, double>> bounds;
        const auto includePeriod = [&bounds](const double period)
        {
            if (!std::isfinite(period))
                {
                return;
                }
            bounds = bounds.has_value() ? std::make_pair(std::min(bounds->first, period),
                                                         std::max(bounds->second, period)) :
                                          std::make_pair(period, period);
        };

        const bool usingDates = IsExitDateColumn();
        for (const auto& columnName : periodColumns)
            {
            if (usingDates)
                {
                if (const auto dateCol = dataset->GetDateColumn(columnName);
                    dateCol != dataset->GetDateColumns().cend())
                    {
                    for (const auto& dateVal : dateCol->GetValues())
                        {
                        if (dateVal.IsValid())
                            {
                            // whole days, like the plot's periods and the date pickers
                            includePeriod(dateVal.GetDateOnly().GetJulianDayNumber());
                            }
                        }
                    }
                }
            else if (const auto continuousCol = dataset->GetContinuousColumn(columnName);
                     continuousCol != dataset->GetContinuousColumns().cend())
                {
                for (const auto& value : continuousCol->GetValues())
                    {
                    includePeriod(value);
                    }
                }
            }
        return bounds;
        }

    //-------------------------------------------
    wxString InsertWilmarthBridgePlotDlg::FormatPeriodValue(const double period) const
        {
        if (IsExitDateColumn())
            {
            const wxDateTime dateVal{ period };
            return dateVal.IsValid() ? dateVal.FormatDate() : wxString{};
            }
        return wxNumberFormatter::ToString(period, 6,
                                           wxNumberFormatter::Style::Style_NoTrailingZeroes);
        }

    //-------------------------------------------
    double InsertWilmarthBridgePlotDlg::ParsePeriod(const wxString& text)
        {
        double period{ std::numeric_limits<double>::quiet_NaN() };
        if (!wxNumberFormatter::FromString(wxString{ text }.Trim(true).Trim(false), &period))
            {
            return std::numeric_limits<double>::quiet_NaN();
            }
        return period;
        }

    //-------------------------------------------
    std::optional<std::pair<double, double>> InsertWilmarthBridgePlotDlg::GetPeriodRange() const
        {
        const auto range =
            IsExitDateColumn() ?
                std::make_pair(
                    m_firstPeriodDate.IsValid() ? m_firstPeriodDate.GetJulianDayNumber() :
                                                  std::numeric_limits<double>::quiet_NaN(),
                    m_studyEndDate.IsValid() ? m_studyEndDate.GetJulianDayNumber() :
                                               std::numeric_limits<double>::quiet_NaN()) :
                std::make_pair(ParsePeriod(m_firstPeriodText), ParsePeriod(m_studyEndText));
        if (!std::isfinite(range.first) && !std::isfinite(range.second))
            {
            return std::nullopt;
            }
        return range;
        }

    //-------------------------------------------
    Icons::IconShape InsertWilmarthBridgePlotDlg::GetEventMarkerShape() const
        {
        return ReportEnumConvert::ConvertIcon(m_eventMarkerShapeName)
            .value_or(Icons::IconShape::Circle);
        }

    //-------------------------------------------
    Icons::IconShape InsertWilmarthBridgePlotDlg::GetCensoredMarkerShape() const
        {
        return ReportEnumConvert::ConvertIcon(m_censoredMarkerShapeName)
            .value_or(Icons::IconShape::ProhibitedSign);
        }

    //-------------------------------------------
    Icons::IconShape InsertWilmarthBridgePlotDlg::GetSurvivedMarkerShape() const
        {
        return ReportEnumConvert::ConvertIcon(m_survivedMarkerShapeName)
            .value_or(Icons::IconShape::Circle);
        }

    //-------------------------------------------
    Graphs::WilmarthBridgePlot::FadeEffect
    InsertWilmarthBridgePlotDlg::GetFadeEffect() const noexcept
        {
        switch (m_fadeEffectSelection)
            {
        case 1:
            return Graphs::WilmarthBridgePlot::FadeEffect::RemainingLifetime;
        case 2:
            return Graphs::WilmarthBridgePlot::FadeEffect::ElapsedTime;
        default:
            return Graphs::WilmarthBridgePlot::FadeEffect::None;
            }
        }

    //-------------------------------------------
    Graphs::WilmarthBridgePlot::Anonymize InsertWilmarthBridgePlotDlg::GetAnonymize() const noexcept
        {
        return (m_anonymizeSelection == 1) ? Graphs::WilmarthBridgePlot::Anonymize::Dots :
                                             Graphs::WilmarthBridgePlot::Anonymize::None;
        }

    //-------------------------------------------
    Graphs::WilmarthBridgePlot::SurvivalDisplay
    InsertWilmarthBridgePlotDlg::GetSurvivalDisplay() const noexcept
        {
        switch (m_survivalDisplaySelection)
            {
        case 1:
            return Graphs::WilmarthBridgePlot::SurvivalDisplay::AtRiskCount;
        case 2:
            return Graphs::WilmarthBridgePlot::SurvivalDisplay::SurvivalPercent;
        case 3:
            return Graphs::WilmarthBridgePlot::SurvivalDisplay::Both;
        default:
            return Graphs::WilmarthBridgePlot::SurvivalDisplay::None;
            }
        }

    //-------------------------------------------
    bool InsertWilmarthBridgePlotDlg::Validate()
        {
        if (GetSelectedDataset() == nullptr)
            {
            wxMessageBox(_(L"Please select a dataset."), _(L"No Dataset"), wxOK | wxICON_WARNING,
                         this);
            return false;
            }

        if (m_labelVariable.empty() || m_exitVariable.empty())
            {
            wxMessageBox(_(L"Please select the label and exit variables."),
                         _(L"Variable Not Specified"), wxOK | wxICON_WARNING, this);
            OnSelectVariables();
            return false;
            }

        if (!IsExitDateColumn())
            {
            const auto isBadNumber = [](const wxString& text)
            {
                return !wxString{ text }.Trim(true).Trim(false).empty() &&
                       !std::isfinite(ParsePeriod(text));
            };
            if (isBadNumber(m_firstPeriodText) || isBadNumber(m_studyEndText))
                {
                wxMessageBox(_(L"The first period and study end must be numbers."),
                             _(L"Invalid Study Period"), wxOK | wxICON_WARNING, this);
                return false;
                }
            }

        // the study period can only widen the data's range, never clip it
        const auto periodRange = GetPeriodRange();
        if (const auto dataBounds = GetDataPeriodBounds();
            periodRange.has_value() && dataBounds.has_value())
            {
            if (std::isfinite(periodRange->first) &&
                compare_doubles_greater(periodRange->first, dataBounds->first))
                {
                wxMessageBox(
                    wxString::Format(_(L"The first period cannot be after the earliest period "
                                       "in the data (%s)."),
                                     FormatPeriodValue(dataBounds->first)),
                    _(L"Invalid Study Period"), wxOK | wxICON_WARNING, this);
                return false;
                }
            if (std::isfinite(periodRange->second) &&
                compare_doubles_less(periodRange->second, dataBounds->second))
                {
                wxMessageBox(wxString::Format(_(L"The study end cannot be before the latest period "
                                                "in the data (%s)."),
                                              FormatPeriodValue(dataBounds->second)),
                             _(L"Invalid Study Period"), wxOK | wxICON_WARNING, this);
                return false;
                }
            }

        // without a study end, a censored observation on the last exit value in the data
        // can't be told apart from one that survived the study
        if ((!periodRange.has_value() || !std::isfinite(periodRange->second)) &&
            HasCensoredObservations())
            {
            wxMessageBox(_(L"Please enter the study end. It is needed to tell observations that "
                           "survived the study apart from ones lost to follow-up."),
                         _(L"Study End Not Specified"), wxOK | wxICON_WARNING, this);
            return false;
            }

        if (!ValidateColorScheme())
            {
            return false;
            }

        return true;
        }

    //-------------------------------------------
    void InsertWilmarthBridgePlotDlg::LoadFromGraph(const Graphs::Graph2D& graph)
        {
        const auto* bridgePlot = dynamic_cast<const Graphs::WilmarthBridgePlot*>(&graph);
        if (bridgePlot == nullptr)
            {
            return;
            }

        // load graph and page options from the base classes
        LoadGraphOptions(graph);

        // select the dataset by name from the property template
        SelectDataset(bridgePlot->GetPropertyTemplate(L"dataset"));

        // load column names from the graph
        m_labelVariable = bridgePlot->GetLabelColumnName();
        m_exitVariable = bridgePlot->GetExitColumnName();
        m_entryVariable = bridgePlot->GetEntryColumnName();
        m_statusVariable = bridgePlot->GetStatusColumnName();
        m_intermediateEventVariables = bridgePlot->GetIntermediateEventColumnNames();
        UpdateVariableLabels();

        // show a label's original text (with its constants) if it had any
        const auto labelOrTemplate = [bridgePlot](const wxString& key, const wxString& label)
        {
            const auto tmpl = bridgePlot->GetPropertyTemplate(key);
            return tmpl.empty() ? label : tmpl;
        };
        m_eventLabel = labelOrTemplate(L"event-label", bridgePlot->GetEventLabel());
        m_censoredLabel = labelOrTemplate(L"censored-label", bridgePlot->GetCensoredLabel());
        m_showEventMarkers = bridgePlot->IsShowingEventMarkers();
        m_eventMarkerShapeName =
            ReportEnumConvert::ConvertIconToString(bridgePlot->GetEventMarkerShape())
                .value_or(m_eventMarkerShapeName);
        m_censoredMarkerShapeName =
            ReportEnumConvert::ConvertIconToString(bridgePlot->GetCensoredMarkerShape())
                .value_or(m_censoredMarkerShapeName);
        m_survivedLabel = labelOrTemplate(L"survived-label", bridgePlot->GetSurvivedLabel());
        m_showSurvivedMarkers = bridgePlot->IsShowingSurvivedMarkers();
        m_survivedMarkerShapeName =
            ReportEnumConvert::ConvertIconToString(bridgePlot->GetSurvivedMarkerShape())
                .value_or(m_survivedMarkerShapeName);

        // study period, as numbers or dates to match the exit column
        m_firstPeriodText.clear();
        m_studyEndText.clear();
        m_firstPeriodDate = wxDefaultDateTime;
        m_studyEndDate = wxDefaultDateTime;
        if (const auto& periodRange = bridgePlot->GetPeriodRange(); periodRange.has_value())
            {
            const auto toText = [](const double period)
            {
                return std::isfinite(period) ?
                           wxNumberFormatter::ToString(
                               period, 6, wxNumberFormatter::Style::Style_NoTrailingZeroes) :
                           wxString{};
            };
            const auto toDate = [](const double period)
            { return std::isfinite(period) ? wxDateTime{ period } : wxDefaultDateTime; };
            if (bridgePlot->IsUsingDateColumns())
                {
                m_firstPeriodDate = toDate(periodRange->first);
                m_studyEndDate = toDate(periodRange->second);
                }
            else
                {
                m_firstPeriodText = toText(periodRange->first);
                m_studyEndText = toText(periodRange->second);
                }
            }

        // display options
        switch (bridgePlot->GetFadeEffect())
            {
        case Graphs::WilmarthBridgePlot::FadeEffect::RemainingLifetime:
            m_fadeEffectSelection = 1;
            break;
        case Graphs::WilmarthBridgePlot::FadeEffect::ElapsedTime:
            m_fadeEffectSelection = 2;
            break;
        case Graphs::WilmarthBridgePlot::FadeEffect::None:
            m_fadeEffectSelection = 0;
            break;
            }

        m_anonymizeSelection =
            (bridgePlot->GetAnonymize() == Graphs::WilmarthBridgePlot::Anonymize::Dots) ? 1 : 0;

        switch (bridgePlot->GetSurvivalDisplay())
            {
        case Graphs::WilmarthBridgePlot::SurvivalDisplay::AtRiskCount:
            m_survivalDisplaySelection = 1;
            break;
        case Graphs::WilmarthBridgePlot::SurvivalDisplay::SurvivalPercent:
            m_survivalDisplaySelection = 2;
            break;
        case Graphs::WilmarthBridgePlot::SurvivalDisplay::Both:
            m_survivalDisplaySelection = 3;
            break;
        case Graphs::WilmarthBridgePlot::SurvivalDisplay::None:
            m_survivalDisplaySelection = 0;
            break;
            }

        m_showSurvivalHeader = bridgePlot->IsShowingSurvivalHeader();
        m_showCensoredMarkers = bridgePlot->IsShowingCensoredMarkers();

        const auto terminalRowTmpl = bridgePlot->GetPropertyTemplate(L"terminal-row-label");
        m_terminalRowLabel =
            terminalRowTmpl.empty() ? bridgePlot->GetTerminalRowLabel() : terminalRowTmpl;

        const auto periodTitleTmpl = bridgePlot->GetPropertyTemplate(L"period-title");
        m_periodTitle = periodTitleTmpl.empty() ? bridgePlot->GetPeriodTitle() : periodTitleTmpl;

        TransferDataToWindow();
        }

    //-------------------------------------------
    std::shared_ptr<Graphs::WilmarthBridgePlot>
    InsertWilmarthBridgePlotDlg::BuildWilmarthBridgePlot(const Graphs::Graph2D* oldGraph)
        {
        auto plot = std::make_shared<Graphs::WilmarthBridgePlot>(GetCanvas());
        if (oldGraph != nullptr)
            {
            plot->SetId(oldGraph->GetId());
            }
        ApplyGraphOptions(*plot);
        ApplyPageOptions(*plot);

        const auto* oldPlot = dynamic_cast<const Graphs::WilmarthBridgePlot*>(oldGraph);
        // the dialog does not edit these, so keep the ones from the plot being edited,
        // matched by column name (a new column falls back to its name in the legend)
        if (oldPlot != nullptr)
            {
            const auto& oldColumns = oldPlot->GetIntermediateEventColumnNames();
            const auto& oldLabels = oldPlot->GetIntermediateEventLabels();
            std::vector<wxString> labels;
            labels.reserve(GetIntermediateEventVariables().size());
            for (const auto& column : GetIntermediateEventVariables())
                {
                const auto oldPos = std::ranges::find(oldColumns, column);
                const auto oldIndex =
                    static_cast<size_t>(std::distance(oldColumns.cbegin(), oldPos));
                if (oldPos == oldColumns.cend() || oldIndex >= oldLabels.size())
                    {
                    labels.emplace_back();
                    continue;
                    }
                // the label's original text (with its constants) moves with it
                const auto labelTmpl = oldPlot->GetPropertyTemplate(
                    wxString::Format(L"intermediate-event-labels[%zu]", oldIndex));
                if (!labelTmpl.empty())
                    {
                    plot->SetPropertyTemplate(
                        wxString::Format(L"intermediate-event-labels[%zu]", labels.size()),
                        labelTmpl);
                    }
                labels.push_back(oldLabels[oldIndex]);
                }
            plot->SetIntermediateEventLabels(std::move(labels));
            }

        // set before the data, so that its study end check sees the range
        plot->SetPeriodRange(GetPeriodRange());

        plot->SetData(GetSelectedDataset(), GetLabelVariable(), GetExitVariable(),
                      (GetEntryVariable().empty() ? std::nullopt :
                                                    std::optional<wxString>(GetEntryVariable())),
                      (GetStatusVariable().empty() ? std::nullopt :
                                                     std::optional<wxString>(GetStatusVariable())),
                      GetIntermediateEventVariables());

        plot->SetFadeEffect(GetFadeEffect());
        plot->SetAnonymize(GetAnonymize());
        plot->SetSurvivalDisplay(GetSurvivalDisplay());
        plot->ShowCensoredMarkers(IsShowingCensoredMarkers());
        plot->ShowEventMarkers(IsShowingEventMarkers());
        plot->SetEventMarkerShape(GetEventMarkerShape());
        plot->SetCensoredMarkerShape(GetCensoredMarkerShape());
        plot->SetSurvivedMarkerShape(GetSurvivedMarkerShape());
        plot->ShowSurvivedMarkers(IsShowingSurvivedMarkers());
        plot->SetEventLabel(ExpandVariable(GetEventLabel()));
        plot->SetCensoredLabel(ExpandVariable(GetCensoredLabel()));
        plot->SetSurvivedLabel(ExpandVariable(GetSurvivedLabel()));
        plot->ShowTerminalRow(ExpandVariable(GetTerminalRowLabel()));
        // keep the labels' original text (with any constants) for saving
        plot->SetPropertyTemplate(L"event-label", GetEventLabel());
        plot->SetPropertyTemplate(L"censored-label", GetCensoredLabel());
        plot->SetPropertyTemplate(L"survived-label", GetSurvivedLabel());

        if (oldGraph != nullptr)
            {
            ApplyAxisOverrides(*plot);

            WisteriaView::CarryForwardProperty(*oldGraph, *plot, L"dataset",
                                               GetSelectedDatasetName(),
                                               oldGraph->GetPropertyTemplate(L"dataset"));
            WisteriaView::CarryForwardProperty(
                *oldGraph, *plot, L"variables.label", GetLabelVariable(),
                oldPlot != nullptr ? oldPlot->GetLabelColumnName() : wxString{});
            WisteriaView::CarryForwardProperty(
                *oldGraph, *plot, L"variables.exit", GetExitVariable(),
                oldPlot != nullptr ? oldPlot->GetExitColumnName() : wxString{});
            if (!GetEntryVariable().empty())
                {
                WisteriaView::CarryForwardProperty(
                    *oldGraph, *plot, L"variables.entered", GetEntryVariable(),
                    oldPlot != nullptr ? oldPlot->GetEntryColumnName() : wxString{});
                }
            if (!GetStatusVariable().empty())
                {
                WisteriaView::CarryForwardProperty(
                    *oldGraph, *plot, L"variables.status", GetStatusVariable(),
                    oldPlot != nullptr ? oldPlot->GetStatusColumnName() : wxString{});
                }
            const auto& intermediateEventVars = GetIntermediateEventVariables();
            const auto oldIntermediateEventName = [oldPlot](const size_t index)
            {
                if (oldPlot == nullptr ||
                    index >= oldPlot->GetIntermediateEventColumnNames().size())
                    {
                    return wxString{};
                    }
                return oldPlot->GetIntermediateEventColumnNames()[index];
            };
            for (size_t i = 0; i < intermediateEventVars.size(); ++i)
                {
                const auto key = wxString::Format(L"variables.intermediate-events[%zu]", i);
                WisteriaView::CarryForwardProperty(*oldGraph, *plot, key, intermediateEventVars[i],
                                                   oldIntermediateEventName(i));
                }
            if (!GetTerminalRowLabel().empty())
                {
                WisteriaView::CarryForwardProperty(
                    *oldGraph, *plot, L"terminal-row-label", GetTerminalRowLabel(),
                    oldPlot != nullptr ? oldPlot->GetTerminalRowLabel() : wxString{});
                }
            }
        else
            {
            plot->SetPropertyTemplate(L"dataset", GetSelectedDatasetName());
            plot->SetPropertyTemplate(L"variables.label", GetLabelVariable());
            plot->SetPropertyTemplate(L"variables.exit", GetExitVariable());
            if (!GetEntryVariable().empty())
                {
                plot->SetPropertyTemplate(L"variables.entered", GetEntryVariable());
                }
            if (!GetStatusVariable().empty())
                {
                plot->SetPropertyTemplate(L"variables.status", GetStatusVariable());
                }
            const auto& intermediateEventVars = GetIntermediateEventVariables();
            for (size_t i = 0; i < intermediateEventVars.size(); ++i)
                {
                plot->SetPropertyTemplate(
                    wxString::Format(L"variables.intermediate-events[%zu]", i),
                    intermediateEventVars[i]);
                }
            if (!GetTerminalRowLabel().empty())
                {
                plot->SetPropertyTemplate(L"terminal-row-label", GetTerminalRowLabel());
                }
            }

        // set after the axis overrides, which carry forward the edited plot's axis headers
        plot->SetPeriodTitle(ExpandVariable(GetPeriodTitle()));
        plot->ShowSurvivalHeader(IsShowingSurvivalHeader());
        if (!GetPeriodTitle().empty())
            {
            plot->SetPropertyTemplate(L"period-title", GetPeriodTitle());
            }

        return plot;
        }
    } // namespace Wisteria::UI
