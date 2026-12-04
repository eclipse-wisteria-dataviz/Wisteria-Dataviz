/** @addtogroup Analyses
    @brief Statistical analyses that produce tables of results.
    @date 2005-2026
    @copyright Blake Madden
    @author Blake Madden
    @details This program is free software; you can redistribute it and/or modify
     it under the terms of the 3-Clause BSD License.

     SPDX-License-Identifier: BSD-3-Clause
@{*/

#ifndef WISTERIA_COMPARE_MEANS_H
#define WISTERIA_COMPARE_MEANS_H

#include "analysis.h"

namespace Wisteria::Analyses
    {
    /** @brief Summarizes a continuous column, split by the nested groups of one or more
            categorical columns (layers).
        @details The results table is named after the column. It has a row for each
            combination of groups, followed by a *Total* row for each layer and a grand
            *Total* row.
            For example, with two layers: `A/x, A/y, A/Total, B/x, B/Total, Total/Total`.
            Unless @c m_repeatGroupLabels is set, a label is only shown on the row where its
            group starts, and is empty on the rows after it.

            Its statistics are:
            - N: the number of valid (finite) values.
            - Mean.
            - Std. Dev.: the sample standard deviation (N − 1).

            Groups are sorted by label, and missing group values are a *Missing* group,
            sorted last. Statistics that cannot be calculated are NaN.*/
    class CompareMeans final : public Analysis
        {
      public:
        /// @returns The type name used in project files.
        [[nodiscard]]
        static wxString GetTypeNameStatic()
            {
            return L"compare-means";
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
            return _(L"Compare Means");
            }

        /// @private
        [[nodiscard]]
        std::unique_ptr<Analysis> Clone() const final
            {
            return std::make_unique<CompareMeans>(*this);
            }

        /// @private
        [[nodiscard]]
        std::vector<AnalysisResultTable> Run(const Data::Dataset& source,
                                             std::vector<wxString>& warnings) const final;

        /// @private
        void SaveOptions(wxSimpleJSON::Ptr_t& node) const final;

        /// @private
        void LoadOptions(const wxSimpleJSON::Ptr_t& node) final;

        /// @returns The continuous column to summarize.
        [[nodiscard]]
        const wxString& GetColumn() const noexcept
            {
            return m_column;
            }

        /// @brief Sets the continuous column to summarize.
        /// @param column The column name.
        void SetColumn(const wxString& column) { m_column = column; }

        /// @returns The categorical columns to group by, from the outermost layer inward.
        [[nodiscard]]
        const std::vector<wxString>& GetGroupColumns() const noexcept
            {
            return m_groupColumns;
            }

        /// @brief Sets the categorical columns to group by.
        /// @param columns The column names, from the outermost layer inward.
        void SetGroupColumns(std::vector<wxString> columns) { m_groupColumns = std::move(columns); }

        /// @brief The most grouping columns (layers) that are used.
        ///     Any after these are ignored (with a warning).
        constexpr static size_t MAX_LAYERS{ 3 };

        /// @brief Whether to include the number of valid values.
        bool m_includeN{ true };
        /// @brief Whether to include the mean.
        bool m_includeMean{ true };
        /// @brief Whether to include the sample standard deviation.
        bool m_includeStdDev{ true };
        /// @brief Whether to show the group labels on every row,
        ///     instead of only where a group starts.
        bool m_repeatGroupLabels{ false };

        /// @returns @c true if any statistic is included.
        [[nodiscard]]
        bool HasStatistics() const noexcept
            {
            return m_includeN || m_includeMean || m_includeStdDev;
            }

      private:
        /// @returns The included statistics for a set of values, in the order of the results.
        [[nodiscard]]
        std::vector<double> CalcStatistics(const std::vector<double>& values) const;

        wxString m_column;
        std::vector<wxString> m_groupColumns;
        };
    } // namespace Wisteria::Analyses

/** @}*/

#endif // WISTERIA_COMPARE_MEANS_H
