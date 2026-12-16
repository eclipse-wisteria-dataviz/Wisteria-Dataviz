///////////////////////////////////////////////////////////////////////////////
// Name:        comparemeans.cpp
// Author:      Blake Madden
// Copyright:   (c) 2005-2026 Blake Madden
// License:     3-Clause BSD license
// SPDX-License-Identifier: BSD-3-Clause
///////////////////////////////////////////////////////////////////////////////

#include "comparemeans.h"
#include "../math/statistics.h"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <iterator>
#include <limits>
#include <map>
#include <stdexcept>
#include <utility>

namespace Wisteria::Analyses
    {
    //-------------------------------------------
    std::vector<double> CompareMeans::CalcStatistics(const std::vector<double>& values) const
        {
        constexpr auto NAN_VALUE = std::numeric_limits<double>::quiet_NaN();
        std::vector<double> validValues;
        validValues.reserve(values.size());
        std::ranges::copy_if(values, std::back_inserter(validValues),
                             [](const double val) { return std::isfinite(val); });
        const size_t validN{ validValues.size() };

        std::vector<double> stats;
        if (m_includeN)
            {
            stats.push_back(static_cast<double>(validN));
            }
        if (m_includeMean)
            {
            stats.push_back((validN > 0) ? statistics::mean(validValues) : NAN_VALUE);
            }
        if (m_includeStdDev)
            {
            stats.push_back((validN > 1) ? statistics::standard_deviation(validValues, true) :
                                           NAN_VALUE);
            }
        return stats;
        }

    //-------------------------------------------
    std::vector<AnalysisResultTable> CompareMeans::Run(const Data::Dataset& source,
                                                       std::vector<wxString>& warnings) const
        {
        const auto column = source.GetContinuousColumn(m_column);
        if (column == source.GetContinuousColumns().cend())
            {
            throw std::runtime_error(
                wxString::Format(_(L"'%s': continuous column not found in dataset '%s'."), m_column,
                                 GetSourceDatasetName())
                    .utf8_string());
            }
        if (m_groupColumns.empty())
            {
            throw std::runtime_error(
                wxString::Format(_(L"The '%s' analysis needs at least one grouping variable."),
                                 GetName())
                    .utf8_string());
            }
        // layers past the most allowed are ignored, but stay in the options
        const size_t layerCount{ std::min(m_groupColumns.size(), MAX_LAYERS) };
        if (m_groupColumns.size() > MAX_LAYERS)
            {
            wxString ignoredLayers;
            for (auto groupName =
                     std::next(m_groupColumns.cbegin(), static_cast<std::ptrdiff_t>(MAX_LAYERS));
                 groupName != m_groupColumns.cend(); ++groupName)
                {
                if (!ignoredLayers.empty())
                    {
                    ignoredLayers += L", ";
                    }
                ignoredLayers += *groupName;
                }
            warnings.push_back(
                // TRANSLATORS: %zu is the most layers, and %s are an analysis name and column names
                wxString::Format(_(L"Only %zu grouping variables can be used, so the '%s' "
                                   "analysis ignored the following: %s."),
                                 MAX_LAYERS, GetName(), ignoredLayers));
            }
        const auto usedGroupsEnd =
            std::next(m_groupColumns.cbegin(), static_cast<std::ptrdiff_t>(layerCount));
        for (auto groupName = m_groupColumns.cbegin(); groupName != usedGroupsEnd; ++groupName)
            {
            if (source.GetCategoricalColumn(*groupName) == source.GetCategoricalColumns().cend())
                {
                throw std::runtime_error(
                    wxString::Format(_(L"'%s': categorical column not found in dataset '%s'."),
                                     *groupName, GetSourceDatasetName())
                        .utf8_string());
                }
            if (std::ranges::any_of(m_groupColumns.cbegin(), groupName,
                                    [&groupName](const auto& name)
                                    { return name.CmpNoCase(*groupName) == 0; }))
                {
                throw std::runtime_error(
                    // TRANSLATORS: %s are a column name and an analysis name
                    wxString::Format(_(L"'%s': grouping variable is used more than once in "
                                       "the '%s' analysis."),
                                     *groupName, GetName())
                        .utf8_string());
                }
            }

        const size_t rowCount{ source.GetRowCount() };
        const auto compareStrings = [](const wxString& lhs, const wxString& rhs)
        {
            const int result{ lhs.CmpNoCase(rhs) };
            return (result != 0) ? (result < 0) : (lhs.Cmp(rhs) < 0);
        };

        // each layer's labels (sorted, with Missing and then Total last),
        // and each source row's group code in every layer
        std::vector<Data::ColumnWithStringTable::StringTableType> layerLabels(layerCount);
        std::vector<Data::GroupIdType> totalCodes(layerCount);
        std::vector<std::vector<Data::GroupIdType>> rowKeys(rowCount);
        for (size_t layer = 0; layer < layerCount; ++layer)
            {
            const auto groupColumn = source.GetCategoricalColumn(m_groupColumns[layer]);
            std::vector<wxString> labels;
            bool hasMissing{ false };
            for (size_t i = 0; i < rowCount; ++i)
                {
                if (groupColumn->IsMissingData(i))
                    {
                    hasMissing = true;
                    }
                else
                    {
                    labels.push_back(groupColumn->GetValueAsLabel(i));
                    }
                }
            std::ranges::sort(labels, compareStrings);
            const auto duplicates = std::ranges::unique(labels);
            labels.erase(duplicates.begin(), duplicates.end());

            for (size_t labelIndex = 0; labelIndex < labels.size(); ++labelIndex)
                {
                layerLabels[layer].insert(
                    std::make_pair(static_cast<Data::GroupIdType>(labelIndex), labels[labelIndex]));
                }
            const auto missingCode = static_cast<Data::GroupIdType>(labels.size());
            if (hasMissing)
                {
                layerLabels[layer].insert(std::make_pair(missingCode, _(L"Missing")));
                }
            totalCodes[layer] = static_cast<Data::GroupIdType>(layerLabels[layer].size());
            layerLabels[layer].insert(std::make_pair(totalCodes[layer], _(L"Total")));

            for (size_t i = 0; i < rowCount; ++i)
                {
                if (groupColumn->IsMissingData(i))
                    {
                    rowKeys[i].push_back(missingCode);
                    }
                else
                    {
                    const auto foundPos = std::ranges::lower_bound(
                        labels, groupColumn->GetValueAsLabel(i), compareStrings);
                    rowKeys[i].push_back(static_cast<Data::GroupIdType>(
                        std::ranges::distance(labels.cbegin(), foundPos)));
                    }
                }
            }

        auto results = std::make_shared<Data::Dataset>();
        // each layer's code for an empty label, used for a label repeated from the row above
        std::vector<Data::GroupIdType> blankCodes;
        for (size_t layer = 0; layer < layerCount; ++layer)
            {
            blankCodes.push_back(totalCodes[layer] + 1);
            layerLabels[layer].insert(std::make_pair(blankCodes.back(), wxString{}));
            results->AddCategoricalColumn(
                source.GetCategoricalColumn(m_groupColumns[layer])->GetName(), layerLabels[layer]);
            }
        // a statistic's name can match a layer's name, so clashing names get a number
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
        if (m_includeN)
            {
            // TRANSLATORS: Column header for the number of observations (sample size)
            results->AddContinuousColumn(makeUniqueName(_(L"N")));
            }
        if (m_includeMean)
            {
            results->AddContinuousColumn(makeUniqueName(_(L"Mean")));
            }
        if (m_includeStdDev)
            {
            // TRANSLATORS: Abbreviation for "Standard Deviation."
            results->AddContinuousColumn(makeUniqueName(_(L"Std. Dev.")));
            }

        // Adds a row, showing a label only where a new group starts (i.e., it or a label to
        // its left differs from the row above). A Total row shows "Total" once, in the
        // layer that it totals.
        std::vector<Data::GroupIdType> previousCodes;
        const auto addResultRow =
            [this, &results, &previousCodes, &blankCodes,
             &totalCodes](std::vector<Data::GroupIdType> codes, std::vector<double> stats)
        {
            if (m_repeatGroupLabels)
                {
                results->AddRow(
                    Data::RowInfo{}.Categoricals(std::move(codes)).Continuous(std::move(stats)));
                return;
                }
            std::vector<Data::GroupIdType> shownCodes{ codes };
            bool isNewGroup{ previousCodes.empty() };
            bool isPastTotal{ false };
            for (size_t col = 0; col < codes.size(); ++col)
                {
                isNewGroup = isNewGroup || codes[col] != previousCodes[col];
                if (!isNewGroup || isPastTotal)
                    {
                    shownCodes[col] = blankCodes[col];
                    }
                if (codes[col] == totalCodes[col])
                    {
                    isPastTotal = true;
                    }
                }
            previousCodes = std::move(codes);
            results->AddRow(
                Data::RowInfo{}.Categoricals(std::move(shownCodes)).Continuous(std::move(stats)));
        };

        // the values of each combination of groups, sorted by the groups' codes
        using GroupValues = std::map<std::vector<Data::GroupIdType>, std::vector<double>>;

        // adds the rows for a range of groups that share their first (level) codes,
        // then that range's Total row, and returns all of the range's values
        const auto addGroupRows = [this, &addResultRow, &totalCodes, layerCount](
                                      const auto& self, const GroupValues::const_iterator first,
                                      const GroupValues::const_iterator last, const size_t level,
                                      std::vector<Data::GroupIdType>& prefix) -> std::vector<double>
        {
            if (level == layerCount)
                {
                addResultRow(prefix, CalcStatistics(first->second));
                return first->second;
                }

            std::vector<double> allValues;
            auto groupStart = first;
            while (groupStart != last)
                {
                const auto groupCode = groupStart->first[level];
                const auto groupEnd =
                    std::ranges::find_if(groupStart, last, [groupCode, level](const auto& entry)
                                         { return entry.first[level] != groupCode; });
                prefix.push_back(groupCode);
                const auto groupValues = self(self, groupStart, groupEnd, level + 1, prefix);
                prefix.pop_back();
                allValues.insert(allValues.end(), groupValues.cbegin(), groupValues.cend());
                groupStart = groupEnd;
                }

            std::vector<Data::GroupIdType> codes{ prefix };
            codes.insert(codes.end(),
                         std::next(totalCodes.cbegin(), static_cast<std::ptrdiff_t>(level)),
                         totalCodes.cend());
            addResultRow(std::move(codes), CalcStatistics(allValues));
            return allValues;
        };

        GroupValues valuesByGroup;
        for (size_t i = 0; i < rowCount; ++i)
            {
            valuesByGroup[rowKeys[i]].push_back(column->GetValue(i));
            }
        std::vector<Data::GroupIdType> prefix;
        addGroupRows(addGroupRows, valuesByGroup.cbegin(), valuesByGroup.cend(), 0, prefix);

        AnalysisResultTable resultTable{ column->GetName(), results, {}, {},
                                         std::nullopt,      {},      {}, {} };
        // the Total rows (subtotals and the grand total) are the ones
        // with "Total" in a layer column
        const auto& layerColumns = results->GetCategoricalColumns();
        for (size_t row = 0; row < results->GetRowCount(); ++row)
            {
            for (size_t layer = 0; layer < layerCount; ++layer)
                {
                if (layerColumns[layer].GetValue(row) == totalCodes[layer])
                    {
                    resultTable.m_totalRows.insert(row);
                    break;
                    }
                }
            }
        return { std::move(resultTable) };
        }

    //-------------------------------------------
    void CompareMeans::SaveOptions(wxSimpleJSON::Ptr_t& node) const
        {
        node->Add(L"variable", m_column);

        wxArrayString groups;
        for (const auto& colName : m_groupColumns)
            {
            groups.Add(colName);
            }
        node->Add(L"groups", groups);
        node->Add(L"repeat-group-labels", m_repeatGroupLabels);

        auto statsNode = wxSimpleJSON::Create(wxSimpleJSON::JSONType::IS_OBJECT);
        statsNode->Add(L"n", m_includeN);
        statsNode->Add(L"mean", m_includeMean);
        statsNode->Add(L"sd", m_includeStdDev);
        node->Add(_DT(L"statistics"), statsNode);
        }

    //-------------------------------------------
    void CompareMeans::LoadOptions(const wxSimpleJSON::Ptr_t& node)
        {
        m_column = node->GetProperty(L"variable")->AsString();
        m_groupColumns = node->GetProperty(L"groups")->AsStrings();
        m_repeatGroupLabels = node->GetProperty(L"repeat-group-labels")->AsBool(false);

        const auto statsNode = node->GetProperty(L"statistics");
        if (statsNode->IsOk())
            {
            m_includeN = statsNode->GetProperty(L"n")->AsBool(true);
            m_includeMean = statsNode->GetProperty(L"mean")->AsBool(true);
            m_includeStdDev = statsNode->GetProperty(L"sd")->AsBool(true);
            }
        }
    } // namespace Wisteria::Analyses
