/** @addtogroup Graphics
    @brief Graphing classes.
    @date 2005-2026
    @copyright Blake Madden
    @author Blake Madden
    @details This program is free software; you can redistribute it and/or modify
     it under the terms of the 3-Clause BSD License.

     SPDX-License-Identifier: BSD-3-Clause
@{*/

#ifndef WISTERIA_CURRICULUM_MAP_H
#define WISTERIA_CURRICULUM_MAP_H

#include "matrixgraph2d.h"

namespace Wisteria::Graphs
    {
    /** @brief A level of coverage that a course gives a learning outcome
            (e.g., Introduced, Reinforced, or Mastered).*/
    struct CurriculumLevel
        {
        /// @brief The code used in the data and drawn in the cells (e.g., "I").
        wxString m_code;
        /// @brief The level's full name, shown in the legend (e.g., "Introduced").
        wxString m_label;
        /// @brief The cells' color. If invalid, a shade of blue is assigned.
        wxColour m_color;
        };

    /** @brief A curriculum map, which shows which courses address which learning outcomes,
            and how deeply.
        @details Courses run down the rows and learning outcomes run across the columns.
         Each cell shows the level that a course addresses an outcome at
         (by default, Introduced, Reinforced, or Mastered), and a dot marks where
         the outcome is assessed.

         A summary row below the matrix shows each outcome's highest level. Outcomes that
         never reach the highest level are outlined in red, and outcomes that are never
         assessed get a red ring in the corner.

         Optionally, a row can show how many courses address each outcome, and a column can
         show how many outcomes each course addresses.

         Courses can be showcased, which fades the other courses.

         This is commonly used for program review and accreditation, where it shows gaps in
         a program's curriculum.

        @par %Data:
         This plot accepts a Data::Dataset with one row for each course and outcome pair.

         | COURSE  | OUTCOME           | LEVEL | YEAR   |
         | :--     | :--               | :--   | :--    |
         | ENG 101 | Written Comm.     | I     | Year 1 |
         | ENG 101 | Critical Thinking | I     | Year 1 |
         | ENG 201 | Written Comm.     | R/A   | Year 2 |
         | CAP 490 | Written Comm.     | M/A   | Year 4 |

         With the above dataset, `COURSE` will be the rows, `OUTCOME` the columns, and `LEVEL`
         the cells. `YEAR` can optionally group the rows.
         An optional categorical column can also group the outcomes
         (e.g., general education vs. program outcomes).

        @par Levels:
         A level value can contain more than one code, separated by slashes, commas,
         semicolons, plus signs, or spaces (e.g., "R/A"). Codes are matched to the levels'
         codes or full names (case insensitively). The highest matching level is used,
         and the assessed code (by default, "A") marks the cell as assessed.
         Unknown codes are skipped and logged as a warning.

         The level column can be categorical or continuous (with discrete values,
         such as 1, 2, and 3). A continuous value is read as a single code.

         A curriculum map spreadsheet that has a column for each outcome can be made into
         one row for each course and outcome pair with Data::Pivot::PivotLonger().

        @par Sequence:
         If the courses are grouped (e.g., by year), then the groups are read as a sequence.
         A cell is outlined if its level is lower than a level that the outcome reached
         in an earlier group (e.g., Introduced in Year 3 after Mastered in Year 1).
         Courses in the same group are not compared to each other.

        @par Sorting:
         Groups are shown in the order that they first appear in the data,
         as are the courses and outcomes within each group.

        @par Missing Data:
         - Rows missing a course or outcome are skipped.
         - A course and outcome pair that is not in the data (or has no level)
           is shown as an empty cell.
         - Rows missing a group value are placed into an unlabeled group.
         - If a pair appears more than once, its highest level is used, and it is assessed
           if any of its rows are.

        @par Example:
        @code
         auto canvas = new Wisteria::Canvas{ this };
         canvas->SetFixedObjectsGridSize(1, 2);
         auto mapData = std::make_shared<Data::Dataset>();
         try
            {
            mapData->ImportCSV(L"/home/program-evals/data/Curriculum Map.csv",
                ImportInfo().CategoricalColumns(
                    { { L"Course", CategoricalImportMethod::ReadAsStrings },
                      { L"Outcome", CategoricalImportMethod::ReadAsStrings },
                      { L"Level", CategoricalImportMethod::ReadAsStrings },
                      { L"Year", CategoricalImportMethod::ReadAsStrings } }));
            }
         catch (const std::exception& err)
            {
            wxMessageBox(wxString::FromUTF8(err.what()), _(L"Import Error"),
                         wxOK | wxICON_ERROR | wxCENTRE);
            return;
            }

         auto plot = std::make_shared<CurriculumMap>(canvas);
         plot->SetData(mapData, L"Course", L"Outcome", L"Level", L"Year");

         canvas->SetFixedObject(0, 0, plot);
         canvas->SetFixedObject(0, 1,
            plot->CreateLegend(LegendOptions{}.IncludeHeader(true).PlacementHint(
                LegendCanvasPlacementHint::RightOfGraph)));
        @endcode*/
    class CurriculumMap final : public MatrixGraph2D
        {
        wxDECLARE_DYNAMIC_CLASS(CurriculumMap);
        CurriculumMap() = default;

      public:
        /** @brief Constructor.
            @param canvas The canvas that the plot is plotted on.*/
        explicit CurriculumMap(Canvas* canvas);

        /** @brief Sets the data.
            @param data The data.
            @param courseColumnName The categorical column of courses, which run down the rows.
            @param outcomeColumnName The categorical column of learning outcomes,
                which run across the columns.
            @param levelColumnName The categorical or continuous column of levels.
            @param courseGroupColumnName An optional categorical column to group the courses by.
            @param outcomeGroupColumnName An optional categorical column to group
                the outcomes by.
            @note Call SetLevels() and SetAssessedCode() before this, because the data is read
                (and unknown codes are logged) with the current levels.\n
                Call the parent canvas's `CalcAllSizes()` when setting to a new dataset to
                re-plot the data.
            @throws std::runtime_error If any columns can't be found by name,
                throws an exception.\n
                The exception's @c what() message is UTF-8 encoded, so pass it to
                @c wxString::FromUTF8() when formatting it for an error message.*/
        void SetData(const std::shared_ptr<const Data::Dataset>& data,
                     const wxString& courseColumnName, const wxString& outcomeColumnName,
                     const wxString& levelColumnName,
                     const std::optional<wxString>& courseGroupColumnName = std::nullopt,
                     const std::optional<wxString>& outcomeGroupColumnName = std::nullopt);

        /// @brief Sets the levels, ordered from lowest to highest.
        /// @param levels The levels. If empty, the default levels are used.
        /// @details The default levels are Introduced (I), Reinforced (R), and Mastered (M).
        /// @note Call this before SetData().
        void SetLevels(std::vector<CurriculumLevel> levels);

        /// @returns The levels, ordered from lowest to highest.
        [[nodiscard]]
        const std::vector<CurriculumLevel>& GetLevels() const noexcept
            {
            return m_levels;
            }

        /// @returns The default levels: Introduced (I), Reinforced (R), and Mastered (M).
        [[nodiscard]]
        static std::vector<CurriculumLevel> GetDefaultLevels();

        /// @brief Sets the code in a level value that marks a cell as assessed.
        /// @param code The code (the default is "A").
        /// @note Call this before SetData().
        void SetAssessedCode(const wxString& code);

        /// @returns The code in a level value that marks a cell as assessed.
        [[nodiscard]]
        const wxString& GetAssessedCode() const noexcept
            {
            return m_assessedCode;
            }

        /// @brief Sets whether to show a row below the matrix with each outcome's highest level.
        /// @param show @c true to show the summary row.
        void ShowOutcomeSummary(const bool show) noexcept { m_showOutcomeSummary = show; }

        /// @returns Whether a row with each outcome's highest level is shown.
        [[nodiscard]]
        bool IsShowingOutcomeSummary() const noexcept
            {
            return m_showOutcomeSummary;
            }

        /// @brief Sets whether to show how many outcomes each course addresses.
        /// @param show @c true to show the totals.
        void ShowCourseTotals(const bool show) noexcept { m_showCourseTotals = show; }

        /// @returns Whether the number of outcomes that each course addresses is shown.
        [[nodiscard]]
        bool IsShowingCourseTotals() const noexcept
            {
            return m_showCourseTotals;
            }

        /// @brief Sets whether to show a row below the matrix with how many courses
        ///     address each outcome.
        /// @param show @c true to show the totals.
        void ShowOutcomeTotals(const bool show) noexcept { m_showOutcomeTotals = show; }

        /// @returns Whether the number of courses that address each outcome is shown.
        [[nodiscard]]
        bool IsShowingOutcomeTotals() const noexcept
            {
            return m_showOutcomeTotals;
            }

        /// @brief Sets whether to outline cells whose level is lower than a level
        ///     that the outcome reached in an earlier course group.
        /// @param show @c true to outline the cells.
        /// @note This requires the courses to be grouped (e.g., by year).
        void ShowSequenceIssues(const bool show) noexcept { m_showSequenceIssues = show; }

        /// @returns Whether cells that are out of sequence are outlined.
        [[nodiscard]]
        bool IsShowingSequenceIssues() const noexcept
            {
            return m_showSequenceIssues;
            }

        /// @brief Sets the courses (by label) to draw normally, and fades the other courses.
        /// @param courses The courses to showcase. If empty, then no courses are faded.
        void ShowcaseCourses(std::vector<wxString> courses) noexcept
            {
            m_showcasedCourses = std::move(courses);
            }

        /// @returns The showcased courses' labels.
        [[nodiscard]]
        const std::vector<wxString>& GetShowcasedCourses() const noexcept
            {
            return m_showcasedCourses;
            }

        /// @brief Sets the opacity of the courses that are not showcased.
        /// @param opacity The opacity (between @c 0 and @c 255).
        void SetGhostOpacity(const uint8_t opacity) noexcept { m_ghostOpacity = opacity; }

        /// @returns The opacity of the courses that are not showcased.
        [[nodiscard]]
        uint8_t GetGhostOpacity() const noexcept
            {
            return m_ghostOpacity;
            }

        /// @returns The default opacity of the courses that are not showcased.
        [[nodiscard]]
        constexpr static uint8_t GetDefaultGhostOpacity() noexcept
            {
            return 32;
            }

        /// @returns Whether a course is drawn normally, which is when it is showcased
        ///     or no courses are showcased.
        /// @param course The course's index.
        [[nodiscard]]
        bool IsCourseShowcased(size_t course) const;

        /// @returns The column of courses.
        [[nodiscard]]
        const wxString& GetCourseColumnName() const noexcept
            {
            return m_courseColumnName;
            }

        /// @returns The column of learning outcomes.
        [[nodiscard]]
        const wxString& GetOutcomeColumnName() const noexcept
            {
            return m_outcomeColumnName;
            }

        /// @returns The column of levels.
        [[nodiscard]]
        const wxString& GetLevelColumnName() const noexcept
            {
            return m_levelColumnName;
            }

        /// @returns The column grouping the courses, or empty if not grouped.
        [[nodiscard]]
        const wxString& GetCourseGroupColumnName() const noexcept
            {
            return m_courseGroupColumnName;
            }

        /// @returns The column grouping the outcomes, or empty if not grouped.
        [[nodiscard]]
        const wxString& GetOutcomeGroupColumnName() const noexcept
            {
            return m_outcomeGroupColumnName;
            }

        /// @returns The number of courses (rows).
        [[nodiscard]]
        size_t GetCourseCount() const noexcept
            {
            return m_courses.size();
            }

        /// @returns The number of learning outcomes (columns).
        [[nodiscard]]
        size_t GetOutcomeCount() const noexcept
            {
            return m_outcomes.size();
            }

        /// @returns A course's label, or empty if @p course is out of range.
        /// @param course The course's index.
        [[nodiscard]]
        wxString GetCourseLabel(const size_t course) const
            {
            return (course < m_courses.size()) ? m_courses[course].m_label : wxString{};
            }

        /// @returns A course's group, or empty if @p course is out of range or not grouped.
        /// @param course The course's index.
        [[nodiscard]]
        wxString GetCourseGroupLabel(const size_t course) const
            {
            return (course < m_courses.size()) ? m_courses[course].m_groupLabel : wxString{};
            }

        /// @returns An outcome's label, or empty if @p outcome is out of range.
        /// @param outcome The outcome's index.
        [[nodiscard]]
        wxString GetOutcomeLabel(const size_t outcome) const
            {
            return (outcome < m_outcomes.size()) ? m_outcomes[outcome].m_label : wxString{};
            }

        /// @returns An outcome's group, or empty if @p outcome is out of range or not grouped.
        /// @param outcome The outcome's index.
        [[nodiscard]]
        wxString GetOutcomeGroupLabel(const size_t outcome) const
            {
            return (outcome < m_outcomes.size()) ? m_outcomes[outcome].m_groupLabel : wxString{};
            }

        /// @returns The index of the level that a course addresses an outcome at,
        ///     or @c std::nullopt if it doesn't (or either index is out of range).
        /// @param course The course's index.
        /// @param outcome The outcome's index.
        [[nodiscard]]
        std::optional<size_t> GetCellLevel(const size_t course, const size_t outcome) const
            {
            return (course < m_cells.size() && outcome < m_cells[course].size()) ?
                       m_cells[course][outcome].m_level :
                       std::nullopt;
            }

        /// @returns Whether an outcome is assessed in a course.
        /// @param course The course's index.
        /// @param outcome The outcome's index.
        [[nodiscard]]
        bool IsCellAssessed(const size_t course, const size_t outcome) const
            {
            return (course < m_cells.size() && outcome < m_cells[course].size()) ?
                       m_cells[course][outcome].m_assessed :
                       false;
            }

        /// @returns Whether a course addresses an outcome at a lower level than the outcome
        ///     reached in an earlier course group.
        /// @param course The course's index.
        /// @param outcome The outcome's index.
        [[nodiscard]]
        bool IsCellOutOfSequence(const size_t course, const size_t outcome) const
            {
            return (course < m_cells.size() && outcome < m_cells[course].size()) ?
                       m_cells[course][outcome].m_earlierLevel.has_value() :
                       false;
            }

        /// @returns Whether no course addresses an outcome out of sequence.
        /// @param outcome The outcome's index.
        [[nodiscard]]
        bool IsOutcomeInSequence(size_t outcome) const;

        /// @returns The index of the highest level that any course addresses an outcome at,
        ///     or @c std::nullopt if no course addresses it.
        /// @param outcome The outcome's index.
        [[nodiscard]]
        std::optional<size_t> GetHighestLevel(size_t outcome) const;

        /// @returns Whether any course addresses an outcome at the highest level.
        /// @param outcome The outcome's index.
        [[nodiscard]]
        bool IsOutcomeMastered(size_t outcome) const;

        /// @returns Whether any course assesses an outcome.
        /// @param outcome The outcome's index.
        [[nodiscard]]
        bool IsOutcomeAssessed(size_t outcome) const;

        /// @returns How many outcomes a course addresses.
        /// @param course The course's index.
        [[nodiscard]]
        size_t GetCourseOutcomeCount(size_t course) const;

        /// @returns How many courses address an outcome.
        /// @param outcome The outcome's index.
        [[nodiscard]]
        size_t GetOutcomeCourseCount(size_t outcome) const;

        /// @returns Whether any cell is assessed.
        /// @details If not, then outcomes are not flagged for never being assessed.
        [[nodiscard]]
        bool HasAssessmentData() const noexcept
            {
            return m_hasAssessmentData;
            }

        /// @returns Whether an outcome is flagged as a gap
        ///     (never reaching the highest level, or never assessed).
        /// @param outcome The outcome's index.
        [[nodiscard]]
        bool IsOutcomeGap(const size_t outcome) const
            {
            return !IsOutcomeMastered(outcome) ||
                   (HasAssessmentData() && !IsOutcomeAssessed(outcome));
            }

        /** @brief Builds and returns a legend.
            @param options The options for how to build the legend.
            @returns The legend for the chart.*/
        [[nodiscard]]
        std::unique_ptr<GraphItems::Label> CreateLegend(const LegendOptions& options) final;

      private:
        /// @brief A course or outcome along one side of the matrix.
        struct CurriculumCategory
            {
            wxString m_groupLabel;
            wxString m_label;
            };

        /// @brief The level and assessment of a course and outcome pair.
        struct CurriculumCell
            {
            std::optional<size_t> m_level;
            bool m_assessed{ false };
            // the highest level reached in earlier course groups, if above this cell's level
            std::optional<size_t> m_earlierLevel;
            };

        /// @brief Sets the graph's descriptive string for screen readers.
        void SetAutoAccessibilityAttributes() final;

        void RecalcSizes(wxDC& dc) final;

        /// @brief Reads the courses, outcomes, and cells from the data.
        void ProcessData();

        /// @returns The pen that outlines cells that are out of sequence.
        [[nodiscard]]
        static wxPen GetSequenceIssuePen()
            {
            return wxPen{ Colors::ColorBrewer::GetColor(Colors::Color::Red), 2,
                          wxPENSTYLE_SHORT_DASH };
            }

        /// @returns The outline of the dots that mark where outcomes are assessed.
        [[nodiscard]]
        static wxPen GetAssessedPen()
            {
            return wxPen{ *wxBLACK, 1 };
            }

        /// @returns The outline of outcomes that never reach the highest level.
        [[nodiscard]]
        static wxPen GetNotMasteredPen()
            {
            return wxPen{ Colors::ColorBrewer::GetColor(Colors::Color::Red), 2 };
            }

        /// @returns The rings that mark outcomes that are never assessed.
        [[nodiscard]]
        static wxPen GetNotAssessedPen()
            {
            return wxPen{ Colors::ColorBrewer::GetColor(Colors::Color::Red), 2 };
            }

        /// @brief Assigns colors to the levels that don't have one.
        void FillLevelColors();

        /// @returns The level that a token matches, by code or full name.
        /// @param token The token.
        [[nodiscard]]
        std::optional<size_t> FindLevel(const wxString& token) const;

        /// @returns A level's full name, or its code if it has no full name.
        /// @param level The level's index.
        [[nodiscard]]
        const wxString& GetLevelName(const size_t level) const
            {
            return m_levels[level].m_label.empty() ? m_levels[level].m_code :
                                                     m_levels[level].m_label;
            }

        std::vector<CurriculumLevel> m_levels{ GetDefaultLevels() };
        wxString m_assessedCode{ L"A" };
        bool m_showOutcomeSummary{ true };
        bool m_showCourseTotals{ false };
        bool m_showOutcomeTotals{ false };
        std::vector<wxString> m_showcasedCourses;
        uint8_t m_ghostOpacity{ GetDefaultGhostOpacity() };
        bool m_showSequenceIssues{ true };

        std::vector<CurriculumCategory> m_courses;
        std::vector<CurriculumCategory> m_outcomes;
        // the courses are the rows, the outcomes are the columns
        std::vector<std::vector<CurriculumCell>> m_cells;
        bool m_hasAssessmentData{ false };

        wxString m_courseColumnName;
        wxString m_outcomeColumnName;
        wxString m_levelColumnName;
        wxString m_courseGroupColumnName;
        wxString m_outcomeGroupColumnName;
        };
    } // namespace Wisteria::Graphs

/** @}*/

#endif // WISTERIA_CURRICULUM_MAP_H
