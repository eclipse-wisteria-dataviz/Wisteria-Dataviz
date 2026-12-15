///////////////////////////////////////////////////////////////////////////////
// Name:        crosstabulation.cpp
// Author:      Blake Madden
// Copyright:   (c) 2005-2026 Blake Madden
// License:     3-Clause BSD license
// SPDX-License-Identifier: BSD-3-Clause
///////////////////////////////////////////////////////////////////////////////

#include "crosstabulation.h"
#include "../data/crosstab.h"
#include "../math/statistics.h"
#include <algorithm>
#include <array>
#include <limits>
#include <stdexcept>
#include <utility>

namespace Wisteria::Analyses
    {
    //-------------------------------------------
    std::vector<AnalysisResultTable> CrossTabulation::Run(const Data::Dataset& source,
                                                          std::vector<wxString>& warnings) const
        {
        if (m_rowColumn.empty() || m_columnColumn.empty())
            {
            throw std::runtime_error(
                wxString::Format(_(L"The '%s' analysis needs a row and a column variable."),
                                 GetName())
                    .utf8_string());
            }
        for (const auto& colName : { m_rowColumn, m_columnColumn })
            {
            if (source.GetCategoricalColumn(colName) == source.GetCategoricalColumns().cend() &&
                source.GetContinuousColumn(colName) == source.GetContinuousColumns().cend())
                {
                throw std::runtime_error(
                    // TRANSLATORS: %s are a column name and a dataset name
                    wxString::Format(_(L"'%s': categorical or continuous column not found in "
                                       "dataset '%s'."),
                                     colName, GetSourceDatasetName())
                        .utf8_string());
                }
            }
        if (!m_weightColumn.empty() &&
            source.GetContinuousColumn(m_weightColumn) == source.GetContinuousColumns().cend())
            {
            throw std::runtime_error(
                // TRANSLATORS: %s are a column name and a dataset name
                wxString::Format(_(L"'%s': continuous column not found in dataset '%s'."),
                                 m_weightColumn, GetSourceDatasetName())
                    .utf8_string());
            }

        Data::CrossTabulation crossTab;
        crossTab.IncludeMissing(true);
        crossTab.SetCellValues(m_cellValues);
        crossTab.SetMinimumRowTotal(m_minRowTotal);
        crossTab.SetMinimumColumnTotal(m_minColumnTotal);
        crossTab.SetData(source, m_rowColumn, m_columnColumn, {}, {}, m_weightColumn);
        if (crossTab.GetRemovedWeightCount() > 0)
            {
            warnings.push_back(wxString::Format(
                // TRANSLATORS: %s is an analysis name, %zu is a number of rows,
                // and the last %s is a column name
                wxPLURAL(L"The '%s' analysis left out %zu row because its weight ('%s') was "
                         "missing, negative, or too large.",
                         L"The '%s' analysis left out %zu rows because their weights ('%s') were "
                         "missing, negative, or too large.",
                         crossTab.GetRemovedWeightCount()),
                GetName(), crossTab.GetRemovedWeightCount(), m_weightColumn));
            }

        auto results = std::make_shared<Data::Dataset>();

        // the row labels, followed by the Total row's label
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
        results->AddCategoricalColumn(m_rowColumn, rowLabels);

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
        AnalysisResultTable resultTable{ GetDisplayTypeName(), results, {}, {},
                                         m_numericPrecision,   {},      {} };
        // the cells are percentages, unless they are counts
        const bool isShowingPercentages{ m_cellValues != CrossTabValue::Count };
        for (size_t col = 0; col < crossTab.GetColumnCount(); ++col)
            {
            const wxString columnName{ makeUniqueName(crossTab.GetColumnLabel(col)) };
            results->AddContinuousColumn(columnName);
            if (isShowingPercentages)
                {
                resultTable.m_percentageColumns.insert(columnName);
                }
            }
        if (m_showTotals)
            {
            const wxString totalColumnName{ makeUniqueName(_(L"Total")) };
            results->AddContinuousColumn(totalColumnName);
            resultTable.m_totalColumns.insert(totalColumnName);
            }

        // the cells, with each row's total (a count) at the end
        for (size_t row = 0; row < crossTab.GetRowCount(); ++row)
            {
            std::vector<double> values;
            values.reserve(crossTab.GetColumnCount() + 1);
            for (size_t col = 0; col < crossTab.GetColumnCount(); ++col)
                {
                values.push_back(crossTab.GetCellValue(row, col));
                }
            if (m_showTotals)
                {
                values.push_back(static_cast<double>(crossTab.GetRowTotal(row)));
                }
            results->AddRow(Data::RowInfo{}
                                .Categoricals({ static_cast<Data::GroupIdType>(row) })
                                .Continuous(values));
            }

        // each column's total, then the grand total
        if (m_showTotals)
            {
            std::vector<double> totals;
            totals.reserve(crossTab.GetColumnCount() + 1);
            for (size_t col = 0; col < crossTab.GetColumnCount(); ++col)
                {
                totals.push_back(static_cast<double>(crossTab.GetColumnTotal(col)));
                }
            totals.push_back(static_cast<double>(crossTab.GetGrandTotal()));
            results->AddRow(Data::RowInfo{}.Categoricals({ totalRowCode }).Continuous(totals));
            // the Total row is counts
            resultTable.m_nonPercentageRows.insert(crossTab.GetRowCount());
            resultTable.m_totalRows.insert(crossTab.GetRowCount());
            }

        std::vector<AnalysisResultTable> resultTables;
        resultTables.push_back(std::move(resultTable));
        if (m_includeTests)
            {
            resultTables.push_back(BuildTestsTable(crossTab, warnings));
            }
        return resultTables;
        }

    //-------------------------------------------
    AnalysisResultTable CrossTabulation::BuildTestsTable(const Data::CrossTabulation& crossTab,
                                                         std::vector<wxString>& warnings) const
        {
        // the Missing row and column are left out, and so are rows and columns with no counts
        std::vector<size_t> testRows;
        for (size_t row = 0; row < crossTab.GetRowCount(); ++row)
            {
            size_t rowTotal{ 0 };
            for (size_t col = 0; col < crossTab.GetColumnCount(); ++col)
                {
                if (!crossTab.IsColumnMissing(col))
                    {
                    rowTotal += crossTab.GetCount(row, col);
                    }
                }
            if (!crossTab.IsRowMissing(row) && rowTotal > 0)
                {
                testRows.push_back(row);
                }
            }
        std::vector<size_t> testColumns;
        for (size_t col = 0; col < crossTab.GetColumnCount(); ++col)
            {
            size_t columnTotal{ 0 };
            for (size_t row = 0; row < crossTab.GetRowCount(); ++row)
                {
                if (!crossTab.IsRowMissing(row))
                    {
                    columnTotal += crossTab.GetCount(row, col);
                    }
                }
            if (!crossTab.IsColumnMissing(col) && columnTotal > 0)
                {
                testColumns.push_back(col);
                }
            }

        std::vector<std::vector<double>> counts;
        double observationCount{ 0 };
        for (const auto row : testRows)
            {
            std::vector<double> rowCounts;
            rowCounts.reserve(testColumns.size());
            for (const auto col : testColumns)
                {
                rowCounts.push_back(static_cast<double>(crossTab.GetCount(row, col)));
                observationCount += rowCounts.back();
                }
            counts.push_back(std::move(rowCounts));
            }

        double pearson{ std::numeric_limits<double>::quiet_NaN() };
        double gSquare{ std::numeric_limits<double>::quiet_NaN() };
        double degreesOfFreedom{ std::numeric_limits<double>::quiet_NaN() };
        double cramersV{ std::numeric_limits<double>::quiet_NaN() };
        if (testRows.size() < 2 || testColumns.size() < 2)
            {
            warnings.push_back(wxString::Format(
                // TRANSLATORS: %s is an analysis name
                _(L"The '%s' analysis skipped the chi-square tests because they need at least "
                  "two rows and two columns with observations (excluding missing values)."),
                GetName()));
            }
        else
            {
            degreesOfFreedom =
                static_cast<double>((testRows.size() - 1) * (testColumns.size() - 1));
            pearson = statistics::pearson_chi_square(counts);
            gSquare = statistics::likelihood_ratio_chi_square(counts);
            cramersV = statistics::cramers_v(pearson, observationCount, testRows.size(),
                                             testColumns.size());

            // the tests are less accurate if over 20% of the expected counts are below 5
            constexpr double MIN_EXPECTED_COUNT{ 5 };
            constexpr double MAX_LOW_EXPECTED_PERCENT{ 20 };
            size_t lowExpectedCount{ 0 };
            for (const auto& expectedRow : statistics::expected_counts(counts))
                {
                lowExpectedCount += static_cast<size_t>(
                    std::ranges::count_if(expectedRow, [](const double expected)
                                          { return expected < MIN_EXPECTED_COUNT; }));
                }
            const double lowExpectedPercent{ safe_divide<double>(
                static_cast<double>(lowExpectedCount) * 100,
                static_cast<double>(testRows.size() * testColumns.size())) };
            if (lowExpectedPercent > MAX_LOW_EXPECTED_PERCENT)
                {
                warnings.push_back(wxString::Format(
                    // TRANSLATORS: %s is an analysis name, and %.0f%% is a percentage
                    _(L"In the '%s' analysis, %.0f%% of the expected counts are below 5, "
                      "so the chi-square p-values may not be accurate."),
                    GetName(), lowExpectedPercent));
                }
            }

        auto results = std::make_shared<Data::Dataset>();
        results->AddCategoricalColumn(
            _(L"Statistic"),
            Data::ColumnWithStringTable::StringTableType{
                { static_cast<Data::GroupIdType>(TestRow::Pearson), _(L"Pearson Chi-Square") },
                { static_cast<Data::GroupIdType>(TestRow::LikelihoodRatio),
                  _(L"Likelihood Ratio") },
                { static_cast<Data::GroupIdType>(TestRow::CramersV), _(L"Cramér's V") },
                // TRANSLATORS: the number of observations used in the tests
                { static_cast<Data::GroupIdType>(TestRow::ValidCases), _(L"N of Valid Cases") } });
        results->AddContinuousColumn(_(L"Value"));
        // TRANSLATORS: abbreviation for "degrees of freedom"
        results->AddContinuousColumn(_(L"df"));
        results->AddContinuousColumn(_(L"p-value"));

        const auto addTestRow = [&results](const TestRow testRow, std::vector<double> values)
        {
            results->AddRow(Data::RowInfo{}
                                .Categoricals({ static_cast<Data::GroupIdType>(testRow) })
                                .Continuous(std::move(values)));
        };
        addTestRow(TestRow::Pearson, { pearson, degreesOfFreedom,
                                       statistics::chi_square_p_value(pearson, degreesOfFreedom) });
        addTestRow(TestRow::LikelihoodRatio,
                   { gSquare, degreesOfFreedom,
                     statistics::chi_square_p_value(gSquare, degreesOfFreedom) });
        addTestRow(TestRow::CramersV, { cramersV, std::numeric_limits<double>::quiet_NaN(),
                                        std::numeric_limits<double>::quiet_NaN() });
        addTestRow(TestRow::ValidCases,
                   { observationCount, std::numeric_limits<double>::quiet_NaN(),
                     std::numeric_limits<double>::quiet_NaN() });

        constexpr int TESTS_PRECISION{ 4 };
        return AnalysisResultTable{
            _(L"Chi-Square Tests"), results, {}, {}, TESTS_PRECISION, {}, {}
        };
        }

    //-------------------------------------------
    wxString CrossTabulation::CellValuesToString(const CrossTabValue value)
        {
        switch (value)
            {
        case CrossTabValue::RowPercentage:
            return L"row-percent";
        case CrossTabValue::ColumnPercentage:
            return L"column-percent";
        case CrossTabValue::TotalPercentage:
            return L"total-percent";
        case CrossTabValue::Count:
            [[fallthrough]];
        default:
            return L"count";
            }
        }

    //-------------------------------------------
    std::optional<CrossTabValue> CrossTabulation::CellValuesFromString(const wxString& value)
        {
        static const std::array<std::pair<const wchar_t*, CrossTabValue>, 4> VALUES{
            { { L"count", CrossTabValue::Count },
              { L"row-percent", CrossTabValue::RowPercentage },
              { L"column-percent", CrossTabValue::ColumnPercentage },
              { L"total-percent", CrossTabValue::TotalPercentage } }
        };
        const auto foundValue = std::ranges::find_if(VALUES, [&value](const auto& entry)
                                                     { return value.CmpNoCase(entry.first) == 0; });
        return (foundValue != VALUES.cend()) ? std::optional<CrossTabValue>{ foundValue->second } :
                                               std::nullopt;
        }

    //-------------------------------------------
    void CrossTabulation::SaveOptions(wxSimpleJSON::Ptr_t& node) const
        {
        auto variablesNode = wxSimpleJSON::Create(wxSimpleJSON::JSONType::IS_OBJECT);
        variablesNode->Add(L"row", m_rowColumn);
        variablesNode->Add(L"column", m_columnColumn);
        if (!m_weightColumn.empty())
            {
            variablesNode->Add(L"weight", m_weightColumn);
            }
        node->Add(L"variables", variablesNode);

        node->Add(L"cell-values", CellValuesToString(m_cellValues));
        node->Add(L"show-totals", m_showTotals);
        node->Add(L"min-row-total", static_cast<double>(m_minRowTotal));
        node->Add(L"min-column-total", static_cast<double>(m_minColumnTotal));
        node->Add(L"numeric-precision", static_cast<double>(m_numericPrecision));
        node->Add(L"tests", m_includeTests);
        }

    //-------------------------------------------
    void CrossTabulation::LoadOptions(const wxSimpleJSON::Ptr_t& node)
        {
        const auto variablesNode = node->GetProperty(L"variables");
        if (variablesNode->IsOk())
            {
            m_rowColumn = variablesNode->GetProperty(L"row")->AsString();
            m_columnColumn = variablesNode->GetProperty(L"column")->AsString();
            m_weightColumn = variablesNode->GetProperty(L"weight")->AsString();
            }

        m_cellValues = CellValuesFromString(node->GetProperty(L"cell-values")->AsString())
                           .value_or(CrossTabValue::Count);
        m_showTotals = node->GetProperty(L"show-totals")->AsBool(true);

        // the minimum totals default to 0, which removes nothing
        const auto loadMinimumTotal = [&node](const wxString& property)
        {
            const double value{ node->GetProperty(property)->AsDouble(0) };
            return (value > 0) ? static_cast<size_t>(std::min(
                                     value, static_cast<double>(std::numeric_limits<int>::max()))) :
                                 size_t{ 0 };
        };
        m_minRowTotal = loadMinimumTotal(L"min-row-total");
        m_minColumnTotal = loadMinimumTotal(L"min-column-total");

        m_numericPrecision = static_cast<int>(
            std::clamp(node->GetProperty(L"numeric-precision")
                           ->AsDouble(Data::CrossTabulation::DEFAULT_NUMERIC_PRECISION),
                       0.0, static_cast<double>(Data::CrossTabulation::MAX_NUMERIC_PRECISION)));
        m_includeTests = node->GetProperty(L"tests")->AsBool(false);
        }
    } // namespace Wisteria::Analyses
