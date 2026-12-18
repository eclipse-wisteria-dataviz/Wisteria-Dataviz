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
#include <cmath>
#include <limits>
#include <numeric>
#include <optional>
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
        if (!m_layerColumn.empty() &&
            source.GetCategoricalColumn(m_layerColumn) == source.GetCategoricalColumns().cend())
            {
            throw std::runtime_error(
                // TRANSLATORS: %s are a column name and a dataset name
                wxString::Format(_(L"'%s': categorical column not found in dataset '%s'."),
                                 m_layerColumn, GetSourceDatasetName())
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

        AnalysisResultTable resultTable{ .m_name = GetDisplayTypeName(),
                                         .m_data = results,
                                         .m_precision = m_numericPrecision };
        // the cells are percentages, unless they are counts
        const bool isShowingPercentages{ m_cellValues != CrossTabValue::Count };
        // a column isn't added if its name is taken, so clashing names get a number
        for (size_t col = 0; col < crossTab.GetColumnCount(); ++col)
            {
            const wxString columnName{ results->GetUniqueColumnName(crossTab.GetColumnLabel(col)) };
            results->AddContinuousColumn(columnName);
            if (isShowingPercentages)
                {
                resultTable.m_percentageColumns.insert(columnName);
                }
            }
        if (m_showTotals)
            {
            const wxString totalColumnName{ results->GetUniqueColumnName(_(L"Total")) };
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
            resultTables.push_back(BuildTestsTable(source, crossTab, warnings));
            }
        if (m_includeResiduals)
            {
            resultTables.push_back(BuildResidualsTable(crossTab, warnings));
            }
        if (m_includePairwise)
            {
            resultTables.push_back(BuildPairwiseTable(crossTab, warnings));
            }
        return resultTables;
        }

    //-------------------------------------------
    CrossTabulation::TestedCounts
    CrossTabulation::GetTestedCounts(const Data::CrossTabulation& crossTab)
        {
        TestedCounts tested;
        // the Missing row and column are left out, and so are rows and columns with no counts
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
                tested.m_rows.push_back(row);
                }
            }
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
                tested.m_columns.push_back(col);
                }
            }

        for (const auto row : tested.m_rows)
            {
            std::vector<double> rowCounts;
            rowCounts.reserve(tested.m_columns.size());
            for (const auto col : tested.m_columns)
                {
                rowCounts.push_back(static_cast<double>(crossTab.GetCount(row, col)));
                tested.m_observationCount += rowCounts.back();
                }
            tested.m_counts.push_back(std::move(rowCounts));
            }
        return tested;
        }

    //-------------------------------------------
    AnalysisResultTable CrossTabulation::BuildResidualsTable(const Data::CrossTabulation& crossTab,
                                                             std::vector<wxString>& warnings) const
        {
        const auto tested = GetTestedCounts(crossTab);
        const auto residuals = statistics::adjusted_residuals(tested.m_counts);
        if (residuals.empty())
            {
            warnings.push_back(wxString::Format(
                // TRANSLATORS: %s is an analysis name
                _(L"The '%s' analysis skipped the adjusted residuals because they need at least "
                  "two rows and two columns with observations (excluding missing values)."),
                GetName()));
            }

        Data::ColumnWithStringTable::StringTableType rowLabels;
        for (size_t row = 0; row < tested.m_rows.size(); ++row)
            {
            rowLabels.insert(std::make_pair(static_cast<Data::GroupIdType>(row),
                                            crossTab.GetRowLabel(tested.m_rows[row])));
            }
        auto results = std::make_shared<Data::Dataset>();
        results->AddCategoricalColumn(m_rowColumn, rowLabels);

        constexpr int RESIDUALS_PRECISION{ 2 };
        AnalysisResultTable residualsTable{ .m_name = _(L"Adjusted Residuals"),
                                            .m_data = results,
                                            .m_precision = RESIDUALS_PRECISION };
        for (const auto col : tested.m_columns)
            {
            const wxString columnName{ results->GetUniqueColumnName(crossTab.GetColumnLabel(col)) };
            results->AddContinuousColumn(columnName);
            residualsTable.m_zScoreColumns.insert(columnName);
            }

        for (size_t row = 0; row < tested.m_rows.size(); ++row)
            {
            results->AddRow(
                Data::RowInfo{}
                    .Categoricals({ static_cast<Data::GroupIdType>(row) })
                    .Continuous(residuals.empty() ?
                                    std::vector<double>(tested.m_columns.size(),
                                                        std::numeric_limits<double>::quiet_NaN()) :
                                    residuals[row]));
            }
        return residualsTable;
        }

    //-------------------------------------------
    AnalysisResultTable CrossTabulation::BuildPairwiseTable(const Data::CrossTabulation& crossTab,
                                                            std::vector<wxString>& warnings) const
        {
        const auto tested = GetTestedCounts(crossTab);
        const bool canCompare{ tested.m_rows.size() >= 2 && tested.m_columns.size() == 2 };
        if (!canCompare)
            {
            warnings.push_back(wxString::Format(
                // TRANSLATORS: %s is an analysis name
                _(L"The '%s' analysis skipped the pairwise comparisons because they need at "
                  "least two rows and exactly two columns with observations "
                  "(excluding missing values)."),
                GetName()));
            }

        // each pair of rows, in the same order as R's pairwise.prop.test()
        Data::ColumnWithStringTable::StringTableType comparisonLabels;
        std::vector<double> pValues;
        for (size_t firstRow = 0; firstRow < tested.m_rows.size(); ++firstRow)
            {
            for (size_t secondRow = firstRow + 1; secondRow < tested.m_rows.size(); ++secondRow)
                {
                comparisonLabels.insert(std::make_pair(
                    static_cast<Data::GroupIdType>(pValues.size()),
                    // TRANSLATORS: %s are the two row values being compared
                    wxString::Format(_(L"%s vs. %s"), crossTab.GetRowLabel(tested.m_rows[firstRow]),
                                     crossTab.GetRowLabel(tested.m_rows[secondRow]))));
                if (canCompare)
                    {
                    const auto& firstCounts = tested.m_counts[firstRow];
                    const auto& secondCounts = tested.m_counts[secondRow];
                    pValues.push_back(statistics::two_proportion_p_value(
                        firstCounts[0], firstCounts[0] + firstCounts[1], secondCounts[0],
                        secondCounts[0] + secondCounts[1]));
                    }
                else
                    {
                    pValues.push_back(std::numeric_limits<double>::quiet_NaN());
                    }
                }
            }
        const auto adjustedPValues = statistics::holm_adjusted_p_values(pValues);

        auto results = std::make_shared<Data::Dataset>();
        results->AddCategoricalColumn(_(L"Comparison"), comparisonLabels);
        results->AddContinuousColumn(_(L"p-value"));
        results->AddContinuousColumn(_(L"Holm-Adjusted p-value"));
        for (size_t comparison = 0; comparison < pValues.size(); ++comparison)
            {
            results->AddRow(Data::RowInfo{}
                                .Categoricals({ static_cast<Data::GroupIdType>(comparison) })
                                .Continuous({ pValues[comparison], adjustedPValues[comparison] }));
            }

        constexpr int PAIRWISE_PRECISION{ 4 };
        return AnalysisResultTable{ .m_name = _(L"Pairwise Comparisons"),
                                    .m_data = results,
                                    .m_precision = PAIRWISE_PRECISION,
                                    .m_pValueColumns = { _(L"p-value"),
                                                         _(L"Holm-Adjusted p-value") } };
        }

    //-------------------------------------------
    AnalysisResultTable CrossTabulation::BuildTestsTable(const Data::Dataset& source,
                                                         const Data::CrossTabulation& crossTab,
                                                         std::vector<wxString>& warnings) const
        {
        const auto tested = GetTestedCounts(crossTab);
        const auto& testRows = tested.m_rows;
        const auto& testColumns = tested.m_columns;
        const auto& counts = tested.m_counts;
        const double observationCount{ tested.m_observationCount };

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

        // the stratified tests, which need a layer
        const bool isLayered{ !m_layerColumn.empty() };
        const bool isTwoByTwo{ testRows.size() == 2 && testColumns.size() == 2 };
        double cmh{ std::numeric_limits<double>::quiet_NaN() };
        double oddsRatio{ std::numeric_limits<double>::quiet_NaN() };
        if (isLayered && std::isfinite(degreesOfFreedom))
            {
            const auto strata = BuildStrata(source, crossTab, testRows, testColumns, warnings);
            cmh = statistics::cochran_mantel_haenszel(strata);
            if (isTwoByTwo)
                {
                oddsRatio = statistics::mantel_haenszel_odds_ratio(strata);
                }
            }

        Data::ColumnWithStringTable::StringTableType testLabels{
            { static_cast<Data::GroupIdType>(TestRow::Pearson), _(L"Pearson Chi-Square") },
            { static_cast<Data::GroupIdType>(TestRow::LikelihoodRatio), _(L"Likelihood Ratio") },
            { static_cast<Data::GroupIdType>(TestRow::CramersV), _DT(L"Cramér's V") },
            // TRANSLATORS: the number of observations used in the tests
            { static_cast<Data::GroupIdType>(TestRow::ValidCases), _(L"N of Valid Cases") }
        };
        if (isLayered)
            {
            testLabels.insert(
                std::make_pair(static_cast<Data::GroupIdType>(TestRow::CochranMantelHaenszel),
                               _DT(L"Cochran–Mantel–Haenszel")));
            if (isTwoByTwo)
                {
                testLabels.insert(
                    std::make_pair(static_cast<Data::GroupIdType>(TestRow::MantelHaenszelOddsRatio),
                                   _(L"Mantel–Haenszel Common Odds Ratio")));
                }
            }

        auto results = std::make_shared<Data::Dataset>();
        results->AddCategoricalColumn(_(L"Statistic"), testLabels);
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
        if (isLayered)
            {
            addTestRow(
                TestRow::CochranMantelHaenszel,
                { cmh, degreesOfFreedom, statistics::chi_square_p_value(cmh, degreesOfFreedom) });
            if (isTwoByTwo)
                {
                addTestRow(TestRow::MantelHaenszelOddsRatio,
                           { oddsRatio, std::numeric_limits<double>::quiet_NaN(),
                             std::numeric_limits<double>::quiet_NaN() });
                }
            }
        addTestRow(TestRow::ValidCases,
                   { observationCount, std::numeric_limits<double>::quiet_NaN(),
                     std::numeric_limits<double>::quiet_NaN() });

        constexpr int TESTS_PRECISION{ 4 };
        return AnalysisResultTable{ .m_name = _(L"Chi-Square Tests"),
                                    .m_data = results,
                                    .m_precision = TESTS_PRECISION,
                                    .m_pValueColumns = { _(L"p-value") } };
        }

    //-------------------------------------------
    std::vector<std::vector<std::vector<double>>>
    CrossTabulation::BuildStrata(const Data::Dataset& source, const Data::CrossTabulation& crossTab,
                                 const std::vector<size_t>& testRows,
                                 const std::vector<size_t>& testColumns,
                                 std::vector<wxString>& warnings) const
        {
        // the rows grouped by layer, so each row is a layer value and a row value
        Data::CrossTabulation layeredCrossTab;
        layeredCrossTab.IncludeMissing(true);
        layeredCrossTab.SetData(source, m_rowColumn, m_columnColumn, m_layerColumn, {},
                                m_weightColumn);

        // each tested column's position in the layered tally, matched by label
        std::vector<std::optional<size_t>> layeredColumns;
        layeredColumns.reserve(testColumns.size());
        for (const auto col : testColumns)
            {
            std::optional<size_t> layeredColumn;
            for (size_t layeredCol = 0; layeredCol < layeredCrossTab.GetColumnCount(); ++layeredCol)
                {
                if (!layeredCrossTab.IsColumnMissing(layeredCol) &&
                    layeredCrossTab.GetColumnLabel(layeredCol) == crossTab.GetColumnLabel(col))
                    {
                    layeredColumn = layeredCol;
                    break;
                    }
                }
            layeredColumns.push_back(layeredColumn);
            }

        // the layers are sorted, so each one's rows are together
        std::vector<std::vector<std::vector<double>>> strata;
        wxString currentLayer;
        size_t missingLayerCount{ 0 };
        for (size_t layeredRow = 0; layeredRow < layeredCrossTab.GetRowCount(); ++layeredRow)
            {
            if (layeredCrossTab.IsRowMissing(layeredRow))
                {
                continue;
                }
            const wxString rowLabel{ layeredCrossTab.GetRowLabel(layeredRow) };
            const auto testRow =
                std::ranges::find_if(testRows, [&crossTab, &rowLabel](const size_t row)
                                     { return crossTab.GetRowLabel(row) == rowLabel; });
            if (testRow == testRows.cend())
                {
                continue;
                }
            const auto testRowIndex =
                static_cast<size_t>(std::ranges::distance(testRows.cbegin(), testRow));

            // missing layer values are an unlabeled group
            const wxString layerLabel{ layeredCrossTab.GetRowGroupLabel(layeredRow) };
            if (layerLabel.empty())
                {
                for (const auto& layeredColumn : layeredColumns)
                    {
                    if (layeredColumn)
                        {
                        missingLayerCount +=
                            layeredCrossTab.GetCount(layeredRow, layeredColumn.value());
                        }
                    }
                continue;
                }
            if (strata.empty() || layerLabel != currentLayer)
                {
                currentLayer = layerLabel;
                strata.emplace_back(testRows.size(), std::vector<double>(testColumns.size(), 0.0));
                }
            for (size_t col = 0; col < layeredColumns.size(); ++col)
                {
                if (layeredColumns[col])
                    {
                    strata.back()[testRowIndex][col] = static_cast<double>(
                        layeredCrossTab.GetCount(layeredRow, layeredColumns[col].value()));
                    }
                }
            }

        if (missingLayerCount > 0)
            {
            warnings.push_back(wxString::Format(
                // TRANSLATORS: %s is an analysis name, %zu is a number of observations,
                // and the last %s is a column name
                wxPLURAL(L"The '%s' analysis left %zu observation out of the "
                         "Cochran–Mantel–Haenszel test because its layer ('%s') was missing.",
                         L"The '%s' analysis left %zu observations out of the "
                         "Cochran–Mantel–Haenszel test because their layers ('%s') were missing.",
                         missingLayerCount),
                GetName(), missingLayerCount, m_layerColumn));
            }

        // the test skips strata with fewer than two observations
        const auto skippedStrataCount = static_cast<size_t>(std::ranges::count_if(
            strata,
            [](const auto& stratum)
            {
                double stratumTotal{ 0 };
                for (const auto& row : stratum)
                    {
                    stratumTotal = std::accumulate(row.cbegin(), row.cend(), stratumTotal);
                    }
                return stratumTotal < 2;
            }));
        if (skippedStrataCount > 0)
            {
            warnings.push_back(wxString::Format(
                // TRANSLATORS: %s is an analysis name, %zu is a number of layer values,
                // and the last %s is a column name
                wxPLURAL(L"The '%s' analysis left %zu layer ('%s') out of the "
                         "Cochran–Mantel–Haenszel test because it has fewer than two "
                         "observations.",
                         L"The '%s' analysis left %zu layers ('%s') out of the "
                         "Cochran–Mantel–Haenszel test because they have fewer than two "
                         "observations.",
                         skippedStrataCount),
                GetName(), skippedStrataCount, m_layerColumn));
            }

        return strata;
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
        if (!m_layerColumn.empty())
            {
            variablesNode->Add(L"layer", m_layerColumn);
            }
        node->Add(L"variables", variablesNode);

        node->Add(L"cell-values", CellValuesToString(m_cellValues));
        node->Add(L"show-totals", m_showTotals);
        node->Add(L"min-row-total", static_cast<double>(m_minRowTotal));
        node->Add(L"min-column-total", static_cast<double>(m_minColumnTotal));
        node->Add(L"numeric-precision", static_cast<double>(m_numericPrecision));
        node->Add(L"tests", m_includeTests);
        node->Add(L"residuals", m_includeResiduals);
        node->Add(L"pairwise", m_includePairwise);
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
            m_layerColumn = variablesNode->GetProperty(L"layer")->AsString();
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
        m_includeResiduals = node->GetProperty(L"residuals")->AsBool(false);
        m_includePairwise = node->GetProperty(L"pairwise")->AsBool(false);
        }
    } // namespace Wisteria::Analyses
