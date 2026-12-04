/** @addtogroup Analyses
    @brief Statistical analyses that produce tables of results.
    @date 2005-2026
    @copyright Blake Madden
    @author Blake Madden
    @details This program is free software; you can redistribute it and/or modify
     it under the terms of the 3-Clause BSD License.

     SPDX-License-Identifier: BSD-3-Clause
@{*/

#ifndef WISTERIA_FREQUENCIES_H
#define WISTERIA_FREQUENCIES_H

#include "../data/crosstab.h"
#include "analysis.h"

namespace Wisteria::Analyses
    {
    /** @brief Tallies how often each of a column's values occurs.
        @details The results table has a row for each value, with its count (*Frequency*)
            and its percentage of all the counts (*Percent*, from 0 to 100).
            Missing values are counted as a *Missing* row, sorted last.
            The optional Total row has the total count and 100%.*/
    class Frequencies final : public Analysis
        {
      public:
        /// @returns The type name used in project files.
        [[nodiscard]]
        static wxString GetTypeNameStatic()
            {
            return L"frequencies";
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
            return _(L"Frequencies");
            }

        /// @private
        [[nodiscard]]
        std::unique_ptr<Analysis> Clone() const final
            {
            return std::make_unique<Frequencies>(*this);
            }

        /// @private
        [[nodiscard]]
        std::vector<AnalysisResultTable> Run(const Data::Dataset& source,
                                             std::vector<wxString>& warnings) const final;

        /// @private
        void SaveOptions(wxSimpleJSON::Ptr_t& node) const final;

        /// @private
        void LoadOptions(const wxSimpleJSON::Ptr_t& node) final;

        /// @returns The categorical or continuous column whose values are tallied.
        [[nodiscard]]
        const wxString& GetColumn() const noexcept
            {
            return m_column;
            }

        /// @brief Sets the categorical or continuous column whose values are tallied.
        /// @param column The column name.
        void SetColumn(const wxString& column) { m_column = column; }

        /// @brief Whether to include a Total row.
        bool m_showTotals{ true };
        /// @brief The lowest count that a value needs to be kept, or @c 0 to keep all values.
        size_t m_minFrequency{ 0 };
        /// @brief How many decimal places the percentages are shown with.
        int m_numericPrecision{ Data::CrossTabulation::DEFAULT_NUMERIC_PRECISION };

      private:
        wxString m_column;
        };
    } // namespace Wisteria::Analyses

/** @}*/

#endif // WISTERIA_FREQUENCIES_H
