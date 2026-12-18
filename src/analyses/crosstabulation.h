/** @addtogroup Analyses
    @brief Statistical analyses that produce tables of results.
    @date 2005-2026
    @copyright Blake Madden
    @author Blake Madden
    @details This program is free software; you can redistribute it and/or modify
     it under the terms of the 3-Clause BSD License.

     SPDX-License-Identifier: BSD-3-Clause
@{*/

#ifndef WISTERIA_CROSS_TABULATION_H
#define WISTERIA_CROSS_TABULATION_H

#include "../base/enums.h"
#include "../data/crosstab.h"
#include "analysis.h"
#include <optional>

namespace Wisteria::Analyses
    {
    /** @brief Tallies how often each combination of two columns' values occurs.
        @details The results table has a row for each value of the row column and a
            column for each value of the column column. Each cell is a count or a percentage
            (from 0 to 100), and the optional Total row and column are always counts.
            Missing values are counted as a *Missing* row (or column), sorted last.

            For grouped rows or columns, use Graphs::MatrixHeatMap.*/
    class CrossTabulation final : public Analysis
        {
      public:
        /// @returns The type name used in project files.
        [[nodiscard]]
        static wxString GetTypeNameStatic()
            {
            return L"cross-tabulation";
            }

        /// @private
        [[nodiscard]]
        wxString GetTypeName() const final
            {
            return GetTypeNameStatic();
            }

        /// @private
        [[nodiscard]]
        wxString GetDisplayTypeName() const final
            {
            return _(L"Cross Tabulation");
            }

        /// @private
        [[nodiscard]]
        std::unique_ptr<Analysis> Clone() const final
            {
            return std::make_unique<CrossTabulation>(*this);
            }

        /// @private
        [[nodiscard]]
        std::vector<AnalysisResultTable> Run(const Data::Dataset& source,
                                             std::vector<wxString>& warnings) const final;

        /// @private
        void SaveOptions(wxSimpleJSON::Ptr_t& node) const final;

        /// @private
        void LoadOptions(const wxSimpleJSON::Ptr_t& node) final;

        /// @returns The categorical or continuous column whose values run down the rows.
        [[nodiscard]]
        const wxString& GetRowColumn() const noexcept
            {
            return m_rowColumn;
            }

        /// @brief Sets the categorical or continuous column whose values run down the rows.
        /// @param column The column name.
        void SetRowColumn(const wxString& column) { m_rowColumn = column; }

        /// @returns The categorical or continuous column whose values run across the columns.
        [[nodiscard]]
        const wxString& GetColumnColumn() const noexcept
            {
            return m_columnColumn;
            }

        /// @brief Sets the categorical or continuous column whose values run across the columns.
        /// @param column The column name.
        void SetColumnColumn(const wxString& column) { m_columnColumn = column; }

        /// @returns The continuous column with how many observations each row represents,
        ///     or empty if each row is counted once.
        [[nodiscard]]
        const wxString& GetWeightColumn() const noexcept
            {
            return m_weightColumn;
            }

        /// @brief Sets the continuous column with how many observations each row represents.
        /// @param column The column name, or empty to count each row once.
        /// @details Weights are rounded to whole numbers. Rows with a missing, negative,
        ///     or too large weight are removed, so they add no rows or columns.
        void SetWeightColumn(const wxString& column) { m_weightColumn = column; }

        /// @returns The categorical column that splits the data into strata for the
        ///     Cochran–Mantel–Haenszel test, or empty if there is no test.
        [[nodiscard]]
        const wxString& GetLayerColumn() const noexcept
            {
            return m_layerColumn;
            }

        /// @brief Sets the categorical column that splits the data into strata for the
        ///     Cochran–Mantel–Haenszel test.
        /// @param column The column name, or empty to not run the test.
        /// @details The test is only included with the other tests (see m_includeTests).
        ///     Observations with a missing layer are left out of it.
        void SetLayerColumn(const wxString& column) { m_layerColumn = column; }

        /// @brief Which value each cell holds.
        CrossTabValue m_cellValues{ CrossTabValue::Count };
        /// @brief Whether to include a Total row and column.
        bool m_showTotals{ true };
        /// @brief The lowest total that a row needs to be kept, or @c 0 to keep all rows.
        size_t m_minRowTotal{ 0 };
        /// @brief The lowest total that a column needs to be kept, or @c 0 to keep all columns.
        size_t m_minColumnTotal{ 0 };
        /// @brief How many decimal places the percentages in the cells are shown with.
        int m_numericPrecision{ Data::CrossTabulation::DEFAULT_NUMERIC_PRECISION };
        /// @brief Whether to add a second table with chi-square tests of independence.
        /// @details The tests leave out missing values and rows or columns with no observations.
        ///     With a layer column, the Cochran–Mantel–Haenszel test is also included.
        bool m_includeTests{ false };
        /// @brief Whether to add a table with the adjusted standardized residuals.
        /// @details These show which cells have more (positive) or fewer (negative) observations
        ///     than expected if the rows and columns were unrelated. Like the tests, they leave
        ///     out missing values and rows or columns with no observations.
        bool m_includeResiduals{ false };
        /// @brief Whether to add a table that compares each pair of rows' proportions.
        /// @details The p-values are adjusted for multiple comparisons with Holm's method.
        ///     This needs exactly two columns (e.g., pass and fail). Like the tests, it leaves
        ///     out missing values and rows or columns with no observations.
        bool m_includePairwise{ false };

      private:
        /// @brief The counts that the tests and residuals use.
        struct TestedCounts
            {
            /// @brief The rows of the cross tabulation that are tested.
            std::vector<size_t> m_rows;
            /// @brief The columns of the cross tabulation that are tested.
            std::vector<size_t> m_columns;
            /// @brief The counts, indexed by tested row and then tested column.
            std::vector<std::vector<double>> m_counts;
            /// @brief The sum of the counts.
            double m_observationCount{ 0 };
            };
        /// @brief The rows of the chi-square tests table, in order.
        enum class TestRow : Data::GroupIdType
            {
            Pearson,
            LikelihoodRatio,
            CramersV,
            CochranMantelHaenszel,
            MantelHaenszelOddsRatio,
            ValidCases
            };

        /// @returns The counts of a cross tabulation without the Missing row and column,
        ///     or rows and columns with no observations.
        /// @param crossTab The tallied cross tabulation.
        [[nodiscard]]
        static TestedCounts GetTestedCounts(const Data::CrossTabulation& crossTab);

        /// @returns The adjusted standardized residuals of a cross tabulation's counts.
        /// @param crossTab The tallied cross tabulation.
        /// @param[out] warnings Problems with the residuals.
        [[nodiscard]]
        AnalysisResultTable BuildResidualsTable(const Data::CrossTabulation& crossTab,
                                                std::vector<wxString>& warnings) const;

        /// @returns The p-values comparing each pair of rows' proportions,
        ///     raw and adjusted with Holm's method.
        /// @param crossTab The tallied cross tabulation.
        /// @param[out] warnings Problems with the comparisons.
        [[nodiscard]]
        AnalysisResultTable BuildPairwiseTable(const Data::CrossTabulation& crossTab,
                                               std::vector<wxString>& warnings) const;

        /// @returns The chi-square tests of a cross tabulation's counts.
        /// @param source The data that was tallied.
        /// @param crossTab The tallied cross tabulation.
        /// @param[out] warnings Problems with the tests.
        [[nodiscard]]
        AnalysisResultTable BuildTestsTable(const Data::Dataset& source,
                                            const Data::CrossTabulation& crossTab,
                                            std::vector<wxString>& warnings) const;

        /// @returns The counts of each layer value, indexed by stratum, row, and then column.
        /// @param source The data that was tallied.
        /// @param crossTab The tallied cross tabulation.
        /// @param testRows The rows of @p crossTab that are tested.
        /// @param testColumns The columns of @p crossTab that are tested.
        /// @param[out] warnings Problems with the strata.
        [[nodiscard]]
        std::vector<std::vector<std::vector<double>>>
        BuildStrata(const Data::Dataset& source, const Data::CrossTabulation& crossTab,
                    const std::vector<size_t>& testRows, const std::vector<size_t>& testColumns,
                    std::vector<wxString>& warnings) const;

        /// @returns The project file string for a cell value type.
        [[nodiscard]]
        static wxString CellValuesToString(CrossTabValue value);

        /// @returns The cell value type for a project file string,
        ///     or @c std::nullopt if not recognized.
        [[nodiscard]]
        static std::optional<CrossTabValue> CellValuesFromString(const wxString& value);

        wxString m_rowColumn;
        wxString m_columnColumn;
        wxString m_weightColumn;
        wxString m_layerColumn;
        };
    } // namespace Wisteria::Analyses

/** @}*/

#endif // WISTERIA_CROSS_TABULATION_H
