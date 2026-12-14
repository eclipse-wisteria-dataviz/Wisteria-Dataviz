///////////////////////////////////////////////////////////////////////////////
// Name:        crosstab.cpp
// Author:      Blake Madden
// Copyright:   (c) 2005-2026 Blake Madden
// License:     3-Clause BSD license
// SPDX-License-Identifier: BSD-3-Clause
///////////////////////////////////////////////////////////////////////////////

#include "crosstab.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <wx/numformatter.h>

namespace Wisteria::Data
    {
    //----------------------------------------------------------------
    std::vector<std::optional<size_t>>
    CrossTabulation::BuildAxis(const Dataset& data, const wxString& valueColumnName,
                               const wxString& groupColumnName, const bool includeMissing,
                               const std::vector<bool>& isRowIncluded, AxisCategories& axis)
        {
        axis = AxisCategories{};

        // the values are read as categorical first and continuous second
        const auto categoricalColumn = data.GetCategoricalColumn(valueColumnName);
        const bool isCategorical{ categoricalColumn != data.GetCategoricalColumns().cend() };
        const auto continuousColumn = data.GetContinuousColumn(valueColumnName);
        if (!isCategorical && continuousColumn == data.GetContinuousColumns().cend())
            {
            throw std::runtime_error(
                wxString::Format(_(L"'%s': categorical or continuous column not found."),
                                 valueColumnName)
                    .ToUTF8());
            }
        axis.m_isNumeric = !isCategorical;

        axis.m_isGrouped = !groupColumnName.empty();
        const auto groupColumn = axis.m_isGrouped ? data.GetCategoricalColumn(groupColumnName) :
                                                    data.GetCategoricalColumns().cend();
        if (axis.m_isGrouped && groupColumn == data.GetCategoricalColumns().cend())
            {
            throw std::runtime_error(
                wxString::Format(_(L"'%s': categorical column not found."), groupColumnName)
                    .ToUTF8());
            }

        // each observation's category, or nothing if its value is missing
        // (and missing values aren't included)
        std::vector<std::optional<AxisCategory>> observations(data.GetRowCount());
        for (size_t i = 0; i < observations.size(); ++i)
            {
            if (!isRowIncluded[i])
                {
                continue;
                }
            AxisCategory category;
            const bool isMissing{ isCategorical ? categoricalColumn->IsMissingData(i) :
                                                  !std::isfinite(continuousColumn->GetValue(i)) };
            if (isMissing)
                {
                if (!includeMissing)
                    {
                    continue;
                    }
                category.m_isMissing = true;
                category.m_label = _(L"Missing");
                }
            else if (isCategorical)
                {
                category.m_label = categoricalColumn->GetValueAsLabel(i);
                }
            else
                {
                const double value{ continuousColumn->GetValue(i) };
                // round to the label's precision, so that values shown with the same
                // label are the same category
                constexpr int LABEL_PRECISION{ 6 };
                const double precisionFactor{ std::pow(10.0, LABEL_PRECISION) };
                const double roundedValue{ std::round(value * precisionFactor) / precisionFactor };
                category.m_numericValue = std::isfinite(roundedValue) ? roundedValue : value;
                category.m_label =
                    wxNumberFormatter::ToString(category.m_numericValue, LABEL_PRECISION,
                                                wxNumberFormatter::Style::Style_NoTrailingZeroes);
                }
            if (axis.m_isGrouped)
                {
                category.m_groupLabel = groupColumn->GetValueAsLabel(i);
                }
            observations[i] = std::move(category);
            }

        const bool isNumeric{ axis.m_isNumeric };
        const auto compareStrings = [](const wxString& lhs, const wxString& rhs)
        {
            const int result{ lhs.CmpNoCase(rhs) };
            return (result != 0) ? (result < 0) : (lhs.Cmp(rhs) < 0);
        };
        const auto lessThan =
            [isNumeric, &compareStrings](const AxisCategory& lhs, const AxisCategory& rhs)
        {
            if (lhs.m_groupLabel != rhs.m_groupLabel)
                {
                // the unlabeled group goes last
                if (lhs.m_groupLabel.empty())
                    {
                    return false;
                    }
                if (rhs.m_groupLabel.empty())
                    {
                    return true;
                    }
                return compareStrings(lhs.m_groupLabel, rhs.m_groupLabel);
                }
            // missing values go last
            if (lhs.m_isMissing != rhs.m_isMissing)
                {
                return rhs.m_isMissing;
                }
            if (lhs.m_isMissing)
                {
                return false;
                }
            return isNumeric ? (lhs.m_numericValue < rhs.m_numericValue) :
                               compareStrings(lhs.m_label, rhs.m_label);
        };
        const auto isEquivalent = [&lessThan](const AxisCategory& lhs, const AxisCategory& rhs)
        { return !lessThan(lhs, rhs) && !lessThan(rhs, lhs); };

        // the unique categories, sorted
        for (const auto& observation : observations)
            {
            if (observation)
                {
                axis.m_categories.push_back(observation.value());
                }
            }
        std::ranges::sort(axis.m_categories, lessThan);
        const auto duplicates = std::ranges::unique(axis.m_categories, isEquivalent);
        axis.m_categories.erase(duplicates.begin(), duplicates.end());

        // map each observation to its category's position
        std::vector<std::optional<size_t>> positions(observations.size());
        for (size_t i = 0; i < observations.size(); ++i)
            {
            if (observations[i])
                {
                const auto foundPos =
                    std::ranges::lower_bound(axis.m_categories, observations[i].value(), lessThan);
                positions[i] = static_cast<size_t>(
                    std::ranges::distance(axis.m_categories.cbegin(), foundPos));
                }
            }
        return positions;
        }

    //----------------------------------------------------------------
    void CrossTabulation::Clear()
        {
        m_allRowAxis = AxisCategories{};
        m_allColumnAxis = AxisCategories{};
        m_allCounts.clear();
        m_removedWeightCount = 0;
        m_rowAxis = AxisCategories{};
        m_columnAxis = AxisCategories{};
        m_counts.clear();
        m_cellValues.clear();
        m_rowTotals.clear();
        m_columnTotals.clear();
        m_grandTotal = 0;
        m_minCount = m_maxCount = 0;
        m_minCellValue = m_maxCellValue = 0;
        }

    //----------------------------------------------------------------
    void CrossTabulation::SetData(const Dataset& data, const wxString& rowColumnName,
                                  const wxString& columnColumnName,
                                  const wxString& rowGroupColumnName /*= {}*/,
                                  const wxString& columnGroupColumnName /*= {}*/,
                                  const wxString& weightColumnName /*= {}*/)
        {
        Clear();

        const bool isWeighted{ !weightColumnName.empty() };
        const auto weightColumn = isWeighted ? data.GetContinuousColumn(weightColumnName) :
                                               data.GetContinuousColumns().cend();
        if (isWeighted && weightColumn == data.GetContinuousColumns().cend())
            {
            throw std::runtime_error(
                wxString::Format(_(L"'%s': continuous column not found."), weightColumnName)
                    .ToUTF8());
            }

        // Each observation's weight (rounded), which is 1 if there is no weighting.
        // Observations with a missing, negative, or overflowing weight are removed.
        std::vector<size_t> weights(data.GetRowCount(), 1);
        std::vector<bool> isRowIncluded(data.GetRowCount(), true);
        size_t removedWeightCount{ 0 };
        if (isWeighted)
            {
            // the largest weight that converts to a count without overflowing
            constexpr auto MAX_WEIGHT{ static_cast<double>(std::numeric_limits<size_t>::max() /
                                                           2) };
            for (size_t i = 0; i < weights.size(); ++i)
                {
                const double weightValue{ weightColumn->GetValue(i) };
                const double roundedWeight{ std::round(weightValue) };
                if (!std::isfinite(weightValue) || weightValue < 0 || roundedWeight > MAX_WEIGHT)
                    {
                    isRowIncluded[i] = false;
                    ++removedWeightCount;
                    }
                else
                    {
                    weights[i] = static_cast<size_t>(roundedWeight);
                    }
                }
            }

        // the axes are only stored once both are built, so a missing column leaves no data
        AxisCategories rowAxis;
        AxisCategories columnAxis;
        const auto rowPositions = BuildAxis(data, rowColumnName, rowGroupColumnName,
                                            m_includeMissing, isRowIncluded, rowAxis);
        // without a column variable, every observation is in the same column
        std::vector<std::optional<size_t>> columnPositions;
        if (columnColumnName.empty())
            {
            wxASSERT_MSG(columnGroupColumnName.empty(),
                         L"Column group set without a column variable in CrossTabulation!");
            columnAxis.m_categories.emplace_back();
            columnPositions.assign(data.GetRowCount(), size_t{ 0 });
            }
        else
            {
            columnPositions = BuildAxis(data, columnColumnName, columnGroupColumnName,
                                        m_includeMissing, isRowIncluded, columnAxis);
            }
        m_allRowAxis = std::move(rowAxis);
        m_allColumnAxis = std::move(columnAxis);
        m_removedWeightCount = removedWeightCount;

        // tally each combination (removed observations have no row position)
        m_allCounts.assign(m_allRowAxis.m_categories.size(),
                           std::vector<size_t>(m_allColumnAxis.m_categories.size(), 0));
        for (size_t i = 0; i < rowPositions.size(); ++i)
            {
            if (rowPositions[i] && columnPositions[i])
                {
                m_allCounts[rowPositions[i].value()][columnPositions[i].value()] += weights[i];
                }
            }

        ApplyMinimumTotals();
        }

    //----------------------------------------------------------------
    void CrossTabulation::SetCellValues(const CrossTabValue cellValues)
        {
        m_cellValueType = cellValues;
        CalcCellValues();
        }

    //----------------------------------------------------------------
    void CrossTabulation::SetMinimumRowTotal(const size_t minTotal)
        {
        m_minRowTotal = minTotal;
        ApplyMinimumTotals();
        }

    //----------------------------------------------------------------
    void CrossTabulation::SetMinimumColumnTotal(const size_t minTotal)
        {
        m_minColumnTotal = minTotal;
        ApplyMinimumTotals();
        }

    //----------------------------------------------------------------
    void CrossTabulation::ApplyMinimumTotals()
        {
        const size_t allRowCount{ m_allRowAxis.m_categories.size() };
        const size_t allColumnCount{ m_allColumnAxis.m_categories.size() };

        // Removing a row lowers the column totals (and vice versa), which can put others
        // below their minimums. Rows and columns are removed until all remaining ones
        // meet their minimums.
        std::vector<bool> isRowKept(allRowCount, true);
        std::vector<bool> isColumnKept(allColumnCount, true);
        // removes the rows (or columns) whose totals are below the minimum
        const auto removeBelowMinimum =
            [](const std::vector<size_t>& totals, const size_t minTotal, std::vector<bool>& isKept)
        {
            bool removedAny{ false };
            for (size_t i = 0; i < totals.size(); ++i)
                {
                if (isKept[i] && totals[i] < minTotal)
                    {
                    isKept[i] = false;
                    removedAny = true;
                    }
                }
            return removedAny;
        };
        bool removedAny{ false };
        do
            {
            // the totals of the remaining rows and columns
            std::vector<size_t> rowTotals(allRowCount, 0);
            std::vector<size_t> columnTotals(allColumnCount, 0);
            for (size_t row = 0; row < allRowCount; ++row)
                {
                for (size_t col = 0; col < allColumnCount; ++col)
                    {
                    if (isRowKept[row] && isColumnKept[col])
                        {
                        rowTotals[row] += m_allCounts[row][col];
                        columnTotals[col] += m_allCounts[row][col];
                        }
                    }
                }
            const bool removedRows{ removeBelowMinimum(rowTotals, m_minRowTotal, isRowKept) };
            const bool removedColumns{ removeBelowMinimum(columnTotals, m_minColumnTotal,
                                                          isColumnKept) };
            removedAny = removedRows || removedColumns;
            } while (removedAny);

        // the indices of the remaining rows (or columns)
        const auto collectKept = [](const std::vector<bool>& isKept)
        {
            std::vector<size_t> kept;
            kept.reserve(isKept.size());
            for (size_t i = 0; i < isKept.size(); ++i)
                {
                if (isKept[i])
                    {
                    kept.push_back(i);
                    }
                }
            return kept;
        };
        const std::vector<size_t> keptRows{ collectKept(isRowKept) };
        const std::vector<size_t> keptColumns{ collectKept(isColumnKept) };

        const auto copyKept =
            [](const AxisCategories& allAxis, const std::vector<size_t>& kept, AxisCategories& axis)
        {
            axis = AxisCategories{};
            axis.m_isNumeric = allAxis.m_isNumeric;
            axis.m_isGrouped = allAxis.m_isGrouped;
            axis.m_categories.reserve(kept.size());
            for (const size_t index : kept)
                {
                axis.m_categories.push_back(allAxis.m_categories[index]);
                }
        };
        copyKept(m_allRowAxis, keptRows, m_rowAxis);
        copyKept(m_allColumnAxis, keptColumns, m_columnAxis);

        m_counts.assign(keptRows.size(), std::vector<size_t>(keptColumns.size(), 0));
        for (size_t row = 0; row < keptRows.size(); ++row)
            {
            for (size_t col = 0; col < keptColumns.size(); ++col)
                {
                m_counts[row][col] = m_allCounts[keptRows[row]][keptColumns[col]];
                }
            }

        CalcCellValues();
        }

    //----------------------------------------------------------------
    void CrossTabulation::CalcCellValues()
        {
        const size_t rowCount{ m_counts.size() };
        const size_t columnCount{ m_columnAxis.m_categories.size() };

        // the totals, which the percentages are also of
        m_rowTotals.assign(rowCount, 0);
        m_columnTotals.assign(columnCount, 0);
        m_grandTotal = 0;
        for (size_t row = 0; row < rowCount; ++row)
            {
            for (size_t col = 0; col < columnCount; ++col)
                {
                m_rowTotals[row] += m_counts[row][col];
                m_columnTotals[col] += m_counts[row][col];
                m_grandTotal += m_counts[row][col];
                }
            }

        // converts a count to the value shown, given the totals of its row and column
        const auto calcValue =
            [this](const size_t count, const size_t rowTotal, const size_t columnTotal)
        {
            const auto countValue{ static_cast<double>(count) };
            switch (m_cellValueType)
                {
            case CrossTabValue::RowPercentage:
                return safe_divide<double>(countValue, rowTotal) * 100;
            case CrossTabValue::ColumnPercentage:
                return safe_divide<double>(countValue, columnTotal) * 100;
            case CrossTabValue::TotalPercentage:
                return safe_divide<double>(countValue, m_grandTotal) * 100;
            case CrossTabValue::Count:
                [[fallthrough]];
            default:
                return countValue;
                }
        };

        m_cellValues.assign(rowCount, std::vector<double>(columnCount, 0));
        for (size_t row = 0; row < rowCount; ++row)
            {
            for (size_t col = 0; col < columnCount; ++col)
                {
                m_cellValues[row][col] =
                    calcValue(m_counts[row][col], m_rowTotals[row], m_columnTotals[col]);
                }
            }

        // the ranges of the combinations that occur
        m_minCount = m_maxCount = 0;
        m_minCellValue = m_maxCellValue = 0;
        bool foundAny{ false };
        for (size_t row = 0; row < rowCount; ++row)
            {
            for (size_t col = 0; col < columnCount; ++col)
                {
                if (m_counts[row][col] == 0)
                    {
                    continue;
                    }
                if (!foundAny)
                    {
                    m_minCount = m_maxCount = m_counts[row][col];
                    m_minCellValue = m_maxCellValue = m_cellValues[row][col];
                    foundAny = true;
                    continue;
                    }
                m_minCount = std::min(m_minCount, m_counts[row][col]);
                m_maxCount = std::max(m_maxCount, m_counts[row][col]);
                m_minCellValue = std::min(m_minCellValue, m_cellValues[row][col]);
                m_maxCellValue = std::max(m_maxCellValue, m_cellValues[row][col]);
                }
            }
        }
    } // namespace Wisteria::Data
