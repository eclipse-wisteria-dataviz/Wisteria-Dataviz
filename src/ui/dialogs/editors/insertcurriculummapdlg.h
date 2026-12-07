/** @addtogroup UI
    @brief User interface classes.
    @date 2005-2026
    @copyright Blake Madden
    @author Blake Madden
    @details This program is free software; you can redistribute it and/or modify
     it under the terms of the 3-Clause BSD License.

     SPDX-License-Identifier: BSD-3-Clause
@{*/

#ifndef INSERT_CURRICULUM_MAP_DIALOG_H
#define INSERT_CURRICULUM_MAP_DIALOG_H

#include "../../graphs/curriculummap.h"
#include "insertgraphdlg.h"
#include <vector>
#include <wx/spinctrl.h>
#include <wx/wx.h>

namespace Wisteria::UI
    {
    /** @brief Dialog for inserting a curriculum map into a canvas cell.
        @details Extends InsertGraphDlg with an "Options" page containing:
            - A dataset selector (from the project's datasets).
            - A "Variables..." button that opens a VariableSelectDlg
              for selecting the course, outcome, and level variables,
              and the optional group variables.
            - Labels showing the current variable selections.
            - A choice of level codes (e.g., I/R/M).
            - The code that marks an outcome as assessed.
            - Options to show the outcome summary row, the outcome and course totals,
              and the cells that are out of sequence.
            - An option to showcase courses, with the courses to showcase
              and the other courses' opacity.*/
    class InsertCurriculumMapDlg final : public InsertGraphDlg
        {
      public:
        /** @brief Constructor.
            @param canvas The canvas whose grid layout is displayed.
            @param reportBuilder The report builder containing the project's datasets.
            @param parent The parent window.
            @param caption The dialog title.
            @param id The window ID.
            @param pos The screen position.
            @param size The window size.
            @param style The window style.
            @param editMode Whether the item is being inserted or edited.*/
        InsertCurriculumMapDlg(Canvas* canvas, const ReportBuilder* reportBuilder, wxWindow* parent,
                               const wxString& caption = _(L"Insert Curriculum Map"),
                               wxWindowID id = wxID_ANY, const wxPoint& pos = wxDefaultPosition,
                               const wxSize& size = wxDefaultSize,
                               long style = wxDEFAULT_DIALOG_STYLE | wxCLIP_CHILDREN |
                                            wxRESIZE_BORDER,
                               EditMode editMode = EditMode::Insert);

        /// @private
        InsertCurriculumMapDlg(const InsertCurriculumMapDlg&) = delete;
        /// @private
        InsertCurriculumMapDlg& operator=(const InsertCurriculumMapDlg&) = delete;

        /// @returns The course variable name (with any constant placeholders expanded).
        [[nodiscard]]
        wxString GetCourseVariable() const
            {
            return ExpandVariable(m_courseVariable);
            }

        /// @returns The outcome variable name (with any constant placeholders expanded).
        [[nodiscard]]
        wxString GetOutcomeVariable() const
            {
            return ExpandVariable(m_outcomeVariable);
            }

        /// @returns The level variable name (with any constant placeholders expanded).
        [[nodiscard]]
        wxString GetLevelVariable() const
            {
            return ExpandVariable(m_levelVariable);
            }

        /// @returns The course grouping variable name (with any constant placeholders
        ///     expanded), or empty if none.
        [[nodiscard]]
        wxString GetCourseGroupVariable() const
            {
            return ExpandVariable(m_courseGroupVariable);
            }

        /// @returns The outcome grouping variable name (with any constant placeholders
        ///     expanded), or empty if none.
        [[nodiscard]]
        wxString GetOutcomeGroupVariable() const
            {
            return ExpandVariable(m_outcomeGroupVariable);
            }

        /// @returns The selected levels.
        [[nodiscard]]
        std::vector<Graphs::CurriculumLevel> GetLevels() const;

        /// @returns The code that marks an outcome as assessed.
        [[nodiscard]]
        const wxString& GetAssessedCode() const noexcept
            {
            return m_assessedCode;
            }

        /// @returns Whether to show each outcome's highest level below the map.
        [[nodiscard]]
        bool IsShowingOutcomeSummary() const noexcept
            {
            return m_showOutcomeSummary;
            }

        /// @returns Whether to show how many outcomes each course addresses.
        [[nodiscard]]
        bool IsShowingCourseTotals() const noexcept
            {
            return m_showCourseTotals;
            }

        /// @returns Whether to show how many courses address each outcome.
        [[nodiscard]]
        bool IsShowingOutcomeTotals() const noexcept
            {
            return m_showOutcomeTotals;
            }

        /// @returns Whether to outline the cells that are out of sequence.
        [[nodiscard]]
        bool IsShowingSequenceIssues() const noexcept
            {
            return m_showSequenceIssues;
            }

        /// @returns The labels of the courses to showcase,
        ///     or empty if showcasing is turned off.
        [[nodiscard]]
        std::vector<wxString> GetShowcasedCourses() const;

        /// @returns The opacity of the courses that are not showcased.
        [[nodiscard]]
        uint8_t GetGhostOpacity() const noexcept
            {
            return static_cast<uint8_t>(m_ghostOpacity);
            }

        /// @brief Populates all dialog controls from an existing curriculum map.
        /// @param graph The graph to read settings from.
        void LoadFromGraph(const Graphs::Graph2D& graph);

        /// @returns A new curriculum map built from the dialog's current settings.
        /// @param oldGraph When editing, the graph being replaced (so its ID and
        ///     any unchanged property templates are carried forward); @c nullptr
        ///     when inserting a new curriculum map.
        /// @note Call after @c ShowModal() returns @c wxID_OK.
        [[nodiscard]]
        std::shared_ptr<Graphs::CurriculumMap>
        BuildCurriculumMap(const Graphs::Graph2D* oldGraph = nullptr);

      protected:
        void CreateControls() override;
        [[nodiscard]]
        DataGuide GetDataGuide() const final;

      private:
        /// @returns The variables of the plot, in the order of the variable selection dialog.
        [[nodiscard]]
        static std::vector<DataGuideParameter> GetParameters();

        /// @returns The preset levels, in the order of the level choice.
        [[nodiscard]]
        static std::vector<std::vector<Graphs::CurriculumLevel>> GetLevelPresets();

        bool Validate() override;
        void OnSelectVariables();
        void OnDatasetChanged();
        void UpdateVariableLabels();
        /// @brief Fills the showcase list with the selected course variable's courses,
        ///     keeping the courses that were checked.
        void UpdateCourseList();
        /// @brief Checks the courses in the showcase list that match the labels.
        /// @param courses The courses' labels.
        void SetShowcasedCourses(const std::vector<wxString>& courses);
        /// @returns The labels of the checked courses in the showcase list.
        [[nodiscard]]
        std::vector<wxString> GetCheckedCourses() const;
        /// @brief Enables the showcase controls if showcasing is turned on.
        void OnShowcaseChanged();

        // starts at +2 to avoid collision with InsertItemDlg::ID_PAGE_SECTION (+1)
        constexpr static wxWindowID ID_OPTIONS_SECTION{ wxID_HIGHEST + 2 };
        constexpr static wxWindowID ID_SELECT_VARS_BUTTON{ wxID_HIGHEST + 4 };

        wxStaticText* m_courseVarLabel{ nullptr };
        wxStaticText* m_outcomeVarLabel{ nullptr };
        wxStaticText* m_levelVarLabel{ nullptr };
        wxStaticText* m_courseGroupVarLabel{ nullptr };
        wxStaticText* m_outcomeGroupVarLabel{ nullptr };
        wxChoice* m_levelsChoice{ nullptr };
        wxCheckListBox* m_showcaseList{ nullptr };
        wxSpinCtrl* m_ghostOpacitySpin{ nullptr };

        wxString m_courseVariable;
        wxString m_outcomeVariable;
        wxString m_levelVariable;
        wxString m_courseGroupVariable;
        wxString m_outcomeGroupVariable;

        // the index of the level preset, or past the presets for the edited graph's own levels
        int m_levelsIndex{ 0 };
        // the edited graph's levels, if they aren't one of the presets
        std::vector<Graphs::CurriculumLevel> m_customLevels;
        wxString m_assessedCode{ L"A" };
        bool m_showOutcomeSummary{ true };
        bool m_showCourseTotals{ false };
        bool m_showOutcomeTotals{ false };
        bool m_showSequenceIssues{ true };
        bool m_showcaseCourses{ false };
        int m_ghostOpacity{ Graphs::CurriculumMap::GetDefaultGhostOpacity() };
        // the courses in the showcase list, and the indices of the checked ones
        wxArrayString m_courseChoices;
        wxArrayInt m_showcasedCourseIndices;
        };
    } // namespace Wisteria::UI

/// @}

#endif // INSERT_CURRICULUM_MAP_DIALOG_H
