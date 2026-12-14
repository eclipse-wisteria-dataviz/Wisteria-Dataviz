/** @addtogroup Data
    @brief Data management classes for graphs.
    @date 2005-2026
    @copyright Blake Madden
    @author Blake Madden
    @details This program is free software; you can redistribute it and/or modify
     it under the terms of the 3-Clause BSD License.

     SPDX-License-Identifier: BSD-3-Clause
@{*/

#ifndef WISTERIA_CROSSTAB_H
#define WISTERIA_CROSSTAB_H

#include "../base/enums.h"
#include "dataset.h"
#include <optional>
#include <vector>

namespace Wisteria::Data
    {
    /** @brief Tallies how often each combination of two columns' values occurs.
        @details By default, observations missing either value are not counted, but their
            other value is still a row (or column). With IncludeMissing(), missing values
            are counted as a *Missing* row (or column), sorted last.
            Missing group values form an unlabeled group, sorted last.*/
    class CrossTabulation
        {
      public:
        /// @brief The default number of decimal places that cell percentages are shown with.
        constexpr static int DEFAULT_NUMERIC_PRECISION{ 0 };
        /// @brief The most decimal places that cell percentages can be shown with.
        constexpr static int MAX_NUMERIC_PRECISION{ 6 };

        /** @brief Tallies the data.
            @param data The data.
            @param rowColumnName The categorical or continuous column whose values
                run down the rows.
            @param columnColumnName The categorical or continuous column whose values
                run across the columns.\n
                If empty, then there is one unlabeled column, so each row's total
                is how often its value occurs. @p columnGroupColumnName must then be empty.
            @param rowGroupColumnName A categorical column to group the rows by,
                or empty to not group them.
            @param columnGroupColumnName A categorical column to group the columns by,
                or empty to not group them.
            @param weightColumnName A continuous column with how many observations
                each row represents, or empty to count each row once.\n
                Weights are rounded to whole numbers. Rows with a missing, negative,
                or too large weight are removed, so they add no rows or columns.\n
                Rows with a weight of zero still add their values as rows and columns.
            @throws std::runtime_error If any columns can't be found by name,
                throws an exception.\n
                The exception's @c what() message is UTF-8 encoded, so pass it to
                @c wxString::FromUTF8() when formatting it for an error message.*/
        void SetData(const Dataset& data, const wxString& rowColumnName,
                     const wxString& columnColumnName, const wxString& rowGroupColumnName = {},
                     const wxString& columnGroupColumnName = {},
                     const wxString& weightColumnName = {});

        /// @brief Removes all categories and counts, but keeps the options.
        void Clear();

        /// @returns How many rows of the data were removed because of their weight
        ///     (missing, negative, or too large).
        [[nodiscard]]
        size_t GetRemovedWeightCount() const noexcept
            {
            return m_removedWeightCount;
            }

        /// @brief Sets whether missing values are counted as a *Missing* row or column.
        /// @param include @c true to count missing values.
        /// @note Call this before SetData().
        void IncludeMissing(const bool include) noexcept { m_includeMissing = include; }

        /// @returns Whether missing values are counted as a *Missing* row or column.
        [[nodiscard]]
        bool IsIncludingMissing() const noexcept
            {
            return m_includeMissing;
            }

        /// @returns Whether a row holds the missing values.
        /// @param row The row's index.
        [[nodiscard]]
        bool IsRowMissing(const size_t row) const noexcept
            {
            return (row < m_rowAxis.m_categories.size()) && m_rowAxis.m_categories[row].m_isMissing;
            }

        /// @returns Whether a column holds the missing values.
        /// @param column The column's index.
        [[nodiscard]]
        bool IsColumnMissing(const size_t column) const noexcept
            {
            return (column < m_columnAxis.m_categories.size()) &&
                   m_columnAxis.m_categories[column].m_isMissing;
            }

        /// @brief Sets which value each cell holds.
        /// @param cellValues The value type.
        void SetCellValues(CrossTabValue cellValues);

        /// @returns Which value each cell holds.
        [[nodiscard]]
        CrossTabValue GetCellValues() const noexcept
            {
            return m_cellValueType;
            }

        /// @brief Sets the lowest total that a row needs to be kept.
        /// @param minTotal The minimum total, or @c 0 to keep all rows.
        void SetMinimumRowTotal(size_t minTotal);

        /// @returns The lowest total that a row needs to be kept.
        [[nodiscard]]
        size_t GetMinimumRowTotal() const noexcept
            {
            return m_minRowTotal;
            }

        /// @brief Sets the lowest total that a column needs to be kept.
        /// @param minTotal The minimum total, or @c 0 to keep all columns.
        void SetMinimumColumnTotal(size_t minTotal);

        /// @returns The lowest total that a column needs to be kept.
        [[nodiscard]]
        size_t GetMinimumColumnTotal() const noexcept
            {
            return m_minColumnTotal;
            }

        /// @returns The number of rows.
        [[nodiscard]]
        size_t GetRowCount() const noexcept
            {
            return m_rowAxis.m_categories.size();
            }

        /// @returns The number of columns.
        [[nodiscard]]
        size_t GetColumnCount() const noexcept
            {
            return m_columnAxis.m_categories.size();
            }

        /// @returns Whether the rows are grouped.
        [[nodiscard]]
        bool IsRowGrouped() const noexcept
            {
            return m_rowAxis.m_isGrouped;
            }

        /// @returns Whether the columns are grouped.
        [[nodiscard]]
        bool IsColumnGrouped() const noexcept
            {
            return m_columnAxis.m_isGrouped;
            }

        /// @returns A row's label, or empty if @p row is out of range.
        /// @param row The row's index.
        [[nodiscard]]
        wxString GetRowLabel(const size_t row) const
            {
            return (row < m_rowAxis.m_categories.size()) ? m_rowAxis.m_categories[row].m_label :
                                                           wxString{};
            }

        /// @returns A row's group label, or empty if @p row is out of range or not grouped.
        /// @param row The row's index.
        [[nodiscard]]
        wxString GetRowGroupLabel(const size_t row) const
            {
            return (row < m_rowAxis.m_categories.size()) ?
                       m_rowAxis.m_categories[row].m_groupLabel :
                       wxString{};
            }

        /// @returns A column's label, or empty if @p column is out of range.
        /// @param column The column's index.
        [[nodiscard]]
        wxString GetColumnLabel(const size_t column) const
            {
            return (column < m_columnAxis.m_categories.size()) ?
                       m_columnAxis.m_categories[column].m_label :
                       wxString{};
            }

        /// @returns A column's group label, or empty if @p column is out of range or not grouped.
        /// @param column The column's index.
        [[nodiscard]]
        wxString GetColumnGroupLabel(const size_t column) const
            {
            return (column < m_columnAxis.m_categories.size()) ?
                       m_columnAxis.m_categories[column].m_groupLabel :
                       wxString{};
            }

        /// @returns How many observations have a row's and a column's values,
        ///     or zero if either is out of range.
        /// @param row The row's index.
        /// @param column The column's index.
        [[nodiscard]]
        size_t GetCount(const size_t row, const size_t column) const noexcept
            {
            return (row < m_counts.size() && column < m_counts[row].size()) ?
                       m_counts[row][column] :
                       0;
            }

        /// @returns A cell's value (a count, or a percentage from 0 to 100),
        ///     or zero if either index is out of range.
        /// @param row The row's index.
        /// @param column The column's index.
        [[nodiscard]]
        double GetCellValue(const size_t row, const size_t column) const noexcept
            {
            return (row < m_cellValues.size() && column < m_cellValues[row].size()) ?
                       m_cellValues[row][column] :
                       0;
            }

        /// @returns A row's total count, or zero if @p row is out of range.
        /// @param row The row's index.
        [[nodiscard]]
        size_t GetRowTotal(const size_t row) const noexcept
            {
            return (row < m_rowTotals.size()) ? m_rowTotals[row] : 0;
            }

        /// @returns A column's total count, or zero if @p column is out of range.
        /// @param column The column's index.
        [[nodiscard]]
        size_t GetColumnTotal(const size_t column) const noexcept
            {
            return (column < m_columnTotals.size()) ? m_columnTotals[column] : 0;
            }

        /// @returns The number of observations in the remaining rows and columns.
        [[nodiscard]]
        size_t GetGrandTotal() const noexcept
            {
            return m_grandTotal;
            }

        /// @returns The lowest count among the combinations that occur.
        [[nodiscard]]
        size_t GetMinCount() const noexcept
            {
            return m_minCount;
            }

        /// @returns The highest count among the combinations that occur.
        [[nodiscard]]
        size_t GetMaxCount() const noexcept
            {
            return m_maxCount;
            }

        /// @returns The lowest cell value among the combinations that occur.
        [[nodiscard]]
        double GetMinCellValue() const noexcept
            {
            return m_minCellValue;
            }

        /// @returns The highest cell value among the combinations that occur.
        [[nodiscard]]
        double GetMaxCellValue() const noexcept
            {
            return m_maxCellValue;
            }

      private:
        /// @brief A value along an axis, along with the group it is in.
        struct AxisCategory
            {
            wxString m_groupLabel;
            wxString m_label;
            double m_numericValue{ 0 };
            bool m_isMissing{ false };
            };

        /// @brief The unique categories along an axis, in display order.
        struct AxisCategories
            {
            std::vector<AxisCategory> m_categories;
            bool m_isNumeric{ false };
            bool m_isGrouped{ false };
            };

        /// @returns Each observation's index into an axis's categories
        ///     (or @c std::nullopt if missing).
        /// @param data The data.
        /// @param valueColumnName The column whose values are along the axis.
        /// @param groupColumnName The column grouping the axis, or empty if not grouped.
        /// @param includeMissing Whether missing values are a category.
        /// @param isRowIncluded Whether each observation is used. Observations that
        ///     aren't used add no categories.
        /// @param[out] axis The axis's categories, in display order.
        [[nodiscard]]
        static std::vector<std::optional<size_t>>
        BuildAxis(const Dataset& data, const wxString& valueColumnName,
                  const wxString& groupColumnName, bool includeMissing,
                  const std::vector<bool>& isRowIncluded, AxisCategories& axis);

        /// @brief Removes the rows and columns whose totals are below their minimums,
        ///     then calculates the cells' values.
        void ApplyMinimumTotals();

        /// @brief Calculates the totals and the cells' values from the counts.
        void CalcCellValues();

        // every category and count, before any are removed by the minimum totals
        AxisCategories m_allRowAxis;
        AxisCategories m_allColumnAxis;
        std::vector<std::vector<size_t>> m_allCounts;
        size_t m_removedWeightCount{ 0 };
        size_t m_minRowTotal{ 0 };
        size_t m_minColumnTotal{ 0 };
        bool m_includeMissing{ false };

        // the remaining categories
        AxisCategories m_rowAxis;
        AxisCategories m_columnAxis;
        // the remaining counts, indexed by row and then column
        std::vector<std::vector<size_t>> m_counts;
        // the cells' values, indexed the same as the counts
        std::vector<std::vector<double>> m_cellValues;
        size_t m_minCount{ 0 };
        size_t m_maxCount{ 0 };
        double m_minCellValue{ 0 };
        double m_maxCellValue{ 0 };
        CrossTabValue m_cellValueType{ CrossTabValue::Count };

        std::vector<size_t> m_rowTotals;
        std::vector<size_t> m_columnTotals;
        size_t m_grandTotal{ 0 };
        };
    } // namespace Wisteria::Data

/** @}*/

#endif // WISTERIA_CROSSTAB_H
