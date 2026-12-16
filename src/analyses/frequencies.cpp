///////////////////////////////////////////////////////////////////////////////
// Name:        frequencies.cpp
// Author:      Blake Madden
// Copyright:   (c) 2005-2026 Blake Madden
// License:     3-Clause BSD license
// SPDX-License-Identifier: BSD-3-Clause
///////////////////////////////////////////////////////////////////////////////

#include "frequencies.h"
#include <algorithm>
#include <limits>
#include <stdexcept>
#include <utility>

namespace Wisteria::Analyses
    {
    //-------------------------------------------
    std::vector<AnalysisResultTable>
    Frequencies::Run(const Data::Dataset& source,
                     [[maybe_unused]] std::vector<wxString>& warnings) const
        {
        if (m_column.empty())
            {
            throw std::runtime_error(
                wxString::Format(_(L"The '%s' analysis needs a variable."), GetName())
                    .utf8_string());
            }
        if (source.GetCategoricalColumn(m_column) == source.GetCategoricalColumns().cend() &&
            source.GetContinuousColumn(m_column) == source.GetContinuousColumns().cend())
            {
            throw std::runtime_error(
                // TRANSLATORS: %s are a column name and a dataset name
                wxString::Format(_(L"'%s': categorical or continuous column not found in "
                                   "dataset '%s'."),
                                 m_column, GetSourceDatasetName())
                    .utf8_string());
            }

        // a one-way tabulation, so each row's total is its value's count
        Data::CrossTabulation crossTab;
        crossTab.IncludeMissing(true);
        crossTab.SetMinimumRowTotal(m_minFrequency);
        crossTab.SetData(source, m_column, wxString{});

        auto results = std::make_shared<Data::Dataset>();

        // the values, followed by the Total row's label
        Data::ColumnWithStringTable::StringTableType rowLabels;
        for (size_t row = 0; row < crossTab.GetRowCount(); ++row)
            {
            rowLabels.insert(
                std::make_pair(static_cast<Data::GroupIdType>(row), crossTab.GetRowLabel(row)));
            }
        const auto totalRowCode = static_cast<Data::GroupIdType>(crossTab.GetRowCount());
        if (m_showTotals)
            {
            rowLabels.insert(std::make_pair(totalRowCode, _(L"Total")));
            }
        results->AddCategoricalColumn(m_column, rowLabels);

        // a column isn't added if its name is taken, so clashing names get a number
        const auto makeUniqueName = [&results](const wxString& name) -> wxString
        {
            if (!results->ContainsColumn(name))
                {
                return name;
                }
            for (size_t suffix = 2;; ++suffix)
                {
                const wxString candidate{ wxString::Format(L"%s (%zu)", name, suffix) };
                if (!results->ContainsColumn(candidate))
                    {
                    return candidate;
                    }
                }
        };
        AnalysisResultTable resultTable{ .m_name = GetDisplayTypeName(),
                                         .m_data = results,
                                         .m_precision = m_numericPrecision };
        results->AddContinuousColumn(makeUniqueName(_(L"Frequency")));
        const wxString percentColumnName{ makeUniqueName(_(L"Percent")) };
        results->AddContinuousColumn(percentColumnName);
        resultTable.m_percentageColumns.insert(percentColumnName);

        const size_t grandTotal{ crossTab.GetGrandTotal() };
        for (size_t row = 0; row < crossTab.GetRowCount(); ++row)
            {
            const size_t frequency{ crossTab.GetRowTotal(row) };
            results->AddRow(
                Data::RowInfo{}
                    .Categoricals({ static_cast<Data::GroupIdType>(row) })
                    .Continuous(
                        { static_cast<double>(frequency),
                          safe_divide<double>(static_cast<double>(frequency), grandTotal) * 100 }));
            }

        if (m_showTotals)
            {
            results->AddRow(Data::RowInfo{}
                                .Categoricals({ totalRowCode })
                                .Continuous({ static_cast<double>(grandTotal),
                                              (grandTotal > 0) ? 100.0 : 0.0 }));
            resultTable.m_totalRows.insert(crossTab.GetRowCount());
            }

        return { std::move(resultTable) };
        }

    //-------------------------------------------
    void Frequencies::SaveOptions(wxSimpleJSON::Ptr_t& node) const
        {
        node->Add(L"variable", m_column);
        node->Add(L"show-totals", m_showTotals);
        node->Add(L"min-frequency", static_cast<double>(m_minFrequency));
        node->Add(L"numeric-precision", static_cast<double>(m_numericPrecision));
        }

    //-------------------------------------------
    void Frequencies::LoadOptions(const wxSimpleJSON::Ptr_t& node)
        {
        m_column = node->GetProperty(L"variable")->AsString();
        m_showTotals = node->GetProperty(L"show-totals")->AsBool(true);

        // the minimum defaults to 0, which removes nothing
        const double minFrequency{ node->GetProperty(L"min-frequency")->AsDouble(0) };
        m_minFrequency =
            (minFrequency > 0) ?
                static_cast<size_t>(
                    std::min(minFrequency, static_cast<double>(std::numeric_limits<int>::max()))) :
                size_t{ 0 };

        m_numericPrecision = static_cast<int>(
            std::clamp(node->GetProperty(L"numeric-precision")
                           ->AsDouble(Data::CrossTabulation::DEFAULT_NUMERIC_PRECISION),
                       0.0, static_cast<double>(Data::CrossTabulation::MAX_NUMERIC_PRECISION)));
        }
    } // namespace Wisteria::Analyses
