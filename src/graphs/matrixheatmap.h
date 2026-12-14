/** @addtogroup Graphics
    @brief Graphing classes.
    @date 2005-2026
    @copyright Blake Madden
    @author Blake Madden
    @details This program is free software; you can redistribute it and/or modify
     it under the terms of the 3-Clause BSD License.

     SPDX-License-Identifier: BSD-3-Clause
@{*/

#ifndef WISTERIA_MATRIX_HEATMAP_H
#define WISTERIA_MATRIX_HEATMAP_H

#include "../data/crosstab.h"
#include "matrixgraph2d.h"
#include <algorithm>

namespace Wisteria::Graphs
    {
    /** @brief A heat map that tallies how often each combination of two variables occurs.
        @details The unique values of one column run down the rows and the unique values of
         another column run across the columns. Each cell shows how many observations have
         that combination, and its color shows that count relative to the other cells.

         This is useful for finding the most common pairings between two variables
         (e.g., which high schools send the most students to which colleges).

        @par %Data:
         This plot accepts a Data::Dataset with two columns to cross tabulate.
         Each can be either categorical or continuous (with discrete values, such as years).
         The order of the data does not matter.

         Each axis can also be split into groups by its own optional categorical column.
         A value is tallied separately within each of its groups, so two schools with the
         same name (e.g., one public and one private) are shown as separate rows.

         | HIGH_SCHOOL  | HS_TYPE | COLLEGE        | COLLEGE_TYPE |
         | :--          | :--     | :--            | :--          |
         | Central      | Public  | State U        | Public       |
         | Central      | Public  | Ivy College    | Private      |
         | St. Agnes    | Private | Ivy College    | Private      |
         | St. Agnes    | Private | Ivy College    | Private      |
         | West         | Public  | State U        | Public       |

         ...

         With the above dataset, `HIGH_SCHOOL` will be the rows and `COLLEGE` the columns.
         `HS_TYPE` can optionally group the rows, and `COLLEGE_TYPE` the columns.

        @par Cell Values:
         By default, each cell shows its count. Call SetCellValues() to show percentages
         of each row's total, each column's total, or all observations instead.
         The colors follow the values shown.

         Row percentages are useful when the rows differ in size. For example, a large high
         school would otherwise darken its whole row, just from having more students.

         Call ShowTotals() to add a total for each row and column, along with the grand total.
         The totals are always counts and are not colored.

        @par Removing Sparse Rows and Columns:
         Call SetMinimumRowTotal() or SetMinimumColumnTotal() to remove the rows or columns
         with too few observations (e.g., high schools that sent fewer than five students).
         Removing a row lowers the column totals (and vice versa), so rows and columns are
         removed until all remaining ones meet their minimums.
         The totals and percentages shown are then of the remaining cells.

        @par Sorting:
         Groups are sorted alphabetically, and the values within each group are sorted
         alphabetically (or numerically, for continuous columns). Rows run top to bottom
         and columns run left to right.

        @par Missing Data:
         - Observations missing either the row or column value are not counted.
           Their other value is still shown, though. For example, a high school whose
           students have no college listed is shown as a row of empty cells.
         - Observations missing a group value are placed into an unlabeled group,
           shown after the other groups.
         - Combinations that never occur are shown as empty cells.

        @par Example:
         This example uses a home physical therapist's log of sessions around Seattle,
         with one row per session. It shows which therapies are most often given in each
         neighborhood. The neighborhoods are grouped by area of the city (e.g., North Seattle),
         and the therapies are grouped by their goal (e.g., mobility or strength).
        @code
         auto canvas = new Wisteria::Canvas{ this };
         canvas->SetFixedObjectsGridSize(1, 2);
         auto sessionData = std::make_shared<Data::Dataset>();
         try
            {
            sessionData->ImportCSV(L"/home/daphne/data/Therapy Sessions.csv",
                ImportInfo().CategoricalColumns(
                    { { L"Neighborhood", CategoricalImportMethod::ReadAsStrings },
                      { L"Area", CategoricalImportMethod::ReadAsStrings },
                      { L"Therapy", CategoricalImportMethod::ReadAsStrings },
                      { L"Goal", CategoricalImportMethod::ReadAsStrings } }));
            }
         catch (const std::exception& err)
            {
            wxMessageBox(wxString::FromUTF8(err.what()), _(L"Import Error"),
                         wxOK | wxICON_ERROR | wxCENTRE);
            return;
            }

         auto plot = std::make_shared<MatrixHeatMap>(canvas);
         plot->SetData(sessionData, L"Neighborhood", L"Therapy", L"Area", L"Goal");
         // show the share of each neighborhood's sessions for each therapy
         plot->SetCellValues(CrossTabValue::RowPercentage);
         plot->ShowTotals(true);

         canvas->SetFixedObject(0, 0, plot);
         canvas->SetFixedObject(0, 1,
            plot->CreateLegend(LegendOptions{}.IncludeHeader(true).PlacementHint(
                LegendCanvasPlacementHint::RightOfGraph)));
        @endcode*/
    class MatrixHeatMap final : public MatrixGraph2D
        {
        wxDECLARE_DYNAMIC_CLASS(MatrixHeatMap);
        MatrixHeatMap() = default;

      public:
        /** @brief Constructor.
            @param canvas The canvas that the plot is plotted on.
            @param colors The color scheme to apply to the cells.\n
                Leave as @c nullptr to use white (low counts) to black (high counts).
            @note The first colors map to the lower counts, the last colors to the higher.*/
        explicit MatrixHeatMap(
            Canvas* canvas, const std::shared_ptr<Colors::Schemes::ColorScheme>& colors = nullptr);

        /** @brief Sets the data to cross tabulate.
            @param data The data.
            @param rowColumnName The categorical or continuous column whose values
                run down the rows.
            @param columnColumnName The categorical or continuous column whose values
                run across the columns.
            @param rowGroupColumnName An optional categorical column to group the rows by.
            @param columnGroupColumnName An optional categorical column to group the columns by.
            @param weightColumnName An optional continuous column with how many observations
                each row represents.\n
                Weights are rounded to whole numbers. Rows with a missing, negative,
                or too large weight are removed, so they add no rows or columns.
            @note Call the parent canvas's `CalcAllSizes()` when setting to a new dataset to
                re-plot the data.
            @throws std::runtime_error If any columns can't be found by name,
                throws an exception.\n
                The exception's @c what() message is UTF-8 encoded, so pass it to
                @c wxString::FromUTF8() when formatting it for an error message.*/
        void SetData(const std::shared_ptr<const Data::Dataset>& data,
                     const wxString& rowColumnName, const wxString& columnColumnName,
                     const std::optional<wxString>& rowGroupColumnName = std::nullopt,
                     const std::optional<wxString>& columnGroupColumnName = std::nullopt,
                     const std::optional<wxString>& weightColumnName = std::nullopt);

        /// @brief Sets which value each cell shows (and is colored by).
        /// @param cellValues The value to show.
        void SetCellValues(CrossTabValue cellValues);

        /// @returns Which value each cell shows.
        [[nodiscard]]
        CrossTabValue GetCellValues() const noexcept
            {
            return m_crossTab.GetCellValues();
            }

        /// @brief Sets whether to show a total for each row and column,
        ///     along with the grand total.
        /// @param show @c true to show the totals.
        /// @details The totals are shown in a row below the matrix and a column to its right.
        ///     They are always counts, so with percentages they show what each
        ///     percentage is out of.
        void ShowTotals(const bool show) noexcept { m_showTotals = show; }

        /// @returns Whether a total is shown for each row and column.
        [[nodiscard]]
        bool IsShowingTotals() const noexcept
            {
            return m_showTotals;
            }

        /// @brief Sets the lowest total that a row needs to be shown.
        /// @param minTotal The minimum total, or @c 0 to show all rows.
        void SetMinimumRowTotal(size_t minTotal);

        /// @returns The lowest total that a row needs to be shown,
        ///     or @c 0 if all rows are shown.
        [[nodiscard]]
        size_t GetMinimumRowTotal() const noexcept
            {
            return m_crossTab.GetMinimumRowTotal();
            }

        /// @brief Sets the lowest total that a column needs to be shown.
        /// @param minTotal The minimum total, or @c 0 to show all columns.
        void SetMinimumColumnTotal(size_t minTotal);

        /// @returns The lowest total that a column needs to be shown,
        ///     or @c 0 if all columns are shown.
        [[nodiscard]]
        size_t GetMinimumColumnTotal() const noexcept
            {
            return m_crossTab.GetMinimumColumnTotal();
            }

        /// @brief Sets how many decimal places the percentages in the cells are shown with.
        /// @param precision The number of decimal places.
        void SetNumericPrecision(const int precision) noexcept
            {
            m_numericPrecision =
                std::clamp(precision, 0, Data::CrossTabulation::MAX_NUMERIC_PRECISION);
            }

        /// @returns How many decimal places the percentages in the cells are shown with.
        [[nodiscard]]
        int GetNumericPrecision() const noexcept
            {
            return m_numericPrecision;
            }

        /// @returns A row's total count, or zero if @p row is out of range.
        /// @param row The row's index.
        [[nodiscard]]
        size_t GetRowTotal(const size_t row) const noexcept
            {
            return m_crossTab.GetRowTotal(row);
            }

        /// @returns A column's total count, or zero if @p column is out of range.
        /// @param column The column's index.
        [[nodiscard]]
        size_t GetColumnTotal(const size_t column) const noexcept
            {
            return m_crossTab.GetColumnTotal(column);
            }

        /// @returns The number of observations with both a row and a column value.
        [[nodiscard]]
        size_t GetGrandTotal() const noexcept
            {
            return m_crossTab.GetGrandTotal();
            }

        /// @returns The column whose values run down the rows.
        [[nodiscard]]
        const wxString& GetRowColumnName() const noexcept
            {
            return m_rowColumnName;
            }

        /// @returns The column whose values run across the columns.
        [[nodiscard]]
        const wxString& GetColumnColumnName() const noexcept
            {
            return m_columnColumnName;
            }

        /// @returns The column grouping the rows, or empty if not grouped.
        [[nodiscard]]
        const wxString& GetRowGroupColumnName() const noexcept
            {
            return m_rowGroupColumnName;
            }

        /// @returns The column grouping the columns, or empty if not grouped.
        [[nodiscard]]
        const wxString& GetColumnGroupColumnName() const noexcept
            {
            return m_columnGroupColumnName;
            }

        /// @returns The column with how many observations each row represents,
        ///     or empty if each row is counted once.
        [[nodiscard]]
        const wxString& GetWeightColumnName() const noexcept
            {
            return m_weightColumnName;
            }

        /// @returns The lowest count among the combinations that occur.
        [[nodiscard]]
        size_t GetMinCount() const noexcept
            {
            return m_crossTab.GetMinCount();
            }

        /// @returns The highest count among the combinations that occur.
        [[nodiscard]]
        size_t GetMaxCount() const noexcept
            {
            return m_crossTab.GetMaxCount();
            }

        /// @returns The number of rows.
        [[nodiscard]]
        size_t GetRowCategoryCount() const noexcept
            {
            return m_crossTab.GetRowCount();
            }

        /// @returns The number of columns.
        [[nodiscard]]
        size_t GetColumnCategoryCount() const noexcept
            {
            return m_crossTab.GetColumnCount();
            }

        /// @returns A row's label, or empty if @p row is out of range.
        /// @param row The row's index.
        [[nodiscard]]
        wxString GetRowLabel(const size_t row) const
            {
            return m_crossTab.GetRowLabel(row);
            }

        /// @returns A row's group label, or empty if @p row is out of range or not grouped.
        /// @param row The row's index.
        [[nodiscard]]
        wxString GetRowGroupLabel(const size_t row) const
            {
            return m_crossTab.GetRowGroupLabel(row);
            }

        /// @returns A column's label, or empty if @p column is out of range.
        /// @param column The column's index.
        [[nodiscard]]
        wxString GetColumnLabel(const size_t column) const
            {
            return m_crossTab.GetColumnLabel(column);
            }

        /// @returns A column's group label, or empty if @p column is out of range or not grouped.
        /// @param column The column's index.
        [[nodiscard]]
        wxString GetColumnGroupLabel(const size_t column) const
            {
            return m_crossTab.GetColumnGroupLabel(column);
            }

        /// @returns How many observations have a row's and a column's values,
        ///     or zero if either is out of range.
        /// @param row The row's index.
        /// @param column The column's index.
        [[nodiscard]]
        size_t GetCount(const size_t row, const size_t column) const noexcept
            {
            return m_crossTab.GetCount(row, column);
            }

        /// @returns The value shown in a cell (a count, or a percentage from 0 to 100),
        ///     or zero if either index is out of range.
        /// @param row The row's index.
        /// @param column The column's index.
        [[nodiscard]]
        double GetCellValue(const size_t row, const size_t column) const noexcept
            {
            return m_crossTab.GetCellValue(row, column);
            }

        /** @brief Builds and returns a legend.
            @param options The options for how to build the legend.
            @returns The legend for the chart.*/
        [[nodiscard]]
        std::unique_ptr<GraphItems::Label> CreateLegend(const LegendOptions& options) final;

      private:
        /// @brief Sets the graph's descriptive string for screen readers.
        void SetAutoAccessibilityAttributes() final;

        void RecalcSizes(wxDC& dc) final;

        /// @brief Colors the cells by their values.
        void CalcColors();

        /// @returns A cell value, formatted for display.
        /// @param value The value to format.
        [[nodiscard]]
        wxString FormatCellValue(double value) const;

        /// @returns Whether the cells show percentages instead of counts.
        [[nodiscard]]
        bool IsShowingPercentages() const noexcept
            {
            return m_crossTab.GetCellValues() != CrossTabValue::Count;
            }

        // the categories, counts, totals, and cell values
        Data::CrossTabulation m_crossTab;
        std::vector<std::vector<wxColour>> m_cellColors;
        std::vector<wxColour> m_reversedColorSpectrum; // used for the legend
        bool m_showTotals{ false };
        int m_numericPrecision{ Data::CrossTabulation::DEFAULT_NUMERIC_PRECISION };

        wxString m_rowColumnName;
        wxString m_columnColumnName;
        wxString m_rowGroupColumnName;
        wxString m_columnGroupColumnName;
        wxString m_weightColumnName;
        };
    } // namespace Wisteria::Graphs

/** @}*/

#endif // WISTERIA_MATRIX_HEATMAP_H
