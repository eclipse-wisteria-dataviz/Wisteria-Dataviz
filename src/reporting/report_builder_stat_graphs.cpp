///////////////////////////////////////////////////////////////////////////////
// Name:        reportbuilder_stat_graphs.cpp
// Author:      Blake Madden
// Copyright:   (c) 2005-2026 Blake Madden
// License:     3-Clause BSD license
// SPDX-License-Identifier: BSD-3-Clause
///////////////////////////////////////////////////////////////////////////////

#include "reportbuilder.h"
#include <limits>

namespace Wisteria
    {
    //---------------------------------------------------
    std::shared_ptr<Graphs::Graph2D>
    ReportBuilder::LoadRunChart(const wxSimpleJSON::Ptr_t& graphNode, Canvas* canvas,
                                size_t& currentRow, size_t& currentColumn)
        {
        const wxString dsName = graphNode->GetProperty(_DT(L"dataset"))->AsString();
        const auto foundPos = m_datasets.find(dsName);
        if (foundPos == m_datasets.cend() || foundPos->second == nullptr)
            {
            throw std::runtime_error(
                wxString::Format(_(L"%s: dataset not found for run chart."), dsName).ToUTF8());
            }

        const auto variablesNode = graphNode->GetProperty(_DT(L"variables"));
        if (variablesNode->IsOk())
            {
            auto runChart = std::make_shared<Graphs::RunChart>(
                canvas, LoadGraphColorScheme(graphNode),
                LoadIconScheme(graphNode->GetProperty(_DT(L"icon-scheme"))),
                LoadLineStyleScheme(graphNode->GetProperty(_DT(L"line-scheme"))));

            const wxString valueVar =
                ExpandAndCache(runChart.get(), L"variables.value",
                               variablesNode->GetProperty(_DT(L"value"))->AsString());
            const std::optional<wxString> labelVar =
                variablesNode->HasProperty(_DT(L"label")) ?
                    std::optional<wxString>(
                        ExpandAndCache(runChart.get(), L"variables.label",
                                       variablesNode->GetProperty(_DT(L"label"))->AsString())) :
                    std::nullopt;
            const std::optional<wxString> stageVar =
                variablesNode->HasProperty(_DT(L"stage")) ?
                    std::optional<wxString>(
                        ExpandAndCache(runChart.get(), L"variables.stage",
                                       variablesNode->GetProperty(_DT(L"stage"))->AsString())) :
                    std::nullopt;
            const auto statistic = ReportEnumConvert::ConvertSampleStatistic(
                                       graphNode->GetProperty(_DT(L"sample-statistic"))->AsString())
                                       .value_or(Graphs::SampleStatistic::Mean);

            if (variablesNode->HasProperty(_DT(L"sample")))
                {
                runChart->SetSampleData(
                    foundPos->second, valueVar,
                    ExpandAndCache(runChart.get(), L"variables.sample",
                                   variablesNode->GetProperty(_DT(L"sample"))->AsString()),
                    labelVar, statistic, stageVar);
                }
            else if (graphNode->GetProperty(_DT(L"sample-size"))->IsValueNumber())
                {
                const double sampleSize{ graphNode->GetProperty(_DT(L"sample-size"))->AsDouble(1) };
                constexpr double MAX_SAMPLE_SIZE{ 1'000'000 };
                if (!std::isfinite(sampleSize) || sampleSize < 1 || sampleSize > MAX_SAMPLE_SIZE)
                    {
                    throw std::runtime_error(
                        _(L"Run chart 'sample-size' must be a whole number of at least 1.")
                            .ToUTF8());
                    }
                runChart->SetSampleData(foundPos->second, valueVar, static_cast<size_t>(sampleSize),
                                        labelVar, statistic, stageVar);
                }
            else
                {
                runChart->SetData(foundPos->second, valueVar, labelVar, stageVar);
                }

            runChart->ShowIndividualPoints(
                graphNode->GetProperty(_DT(L"show-individual-points"))->AsBool(false));
            if (graphNode->GetProperty(_DT(L"individual-point-opacity"))->IsValueNumber())
                {
                runChart->SetIndividualPointOpacity(static_cast<uint8_t>(std::clamp(
                    graphNode->GetProperty(_DT(L"individual-point-opacity"))->AsDouble(90), 0.0,
                    255.0)));
                }

            if (graphNode->HasProperty(_DT(L"baseline")))
                {
                if (stageVar.has_value())
                    {
                    throw std::runtime_error(
                        _(L"Run chart 'baseline' cannot be combined with 'variables.stage'.")
                            .ToUTF8());
                    }
                const auto baselineNode = graphNode->GetProperty(_DT(L"baseline"));
                const double baseline{ baselineNode->AsDouble(0) };
                constexpr double MAX_BASELINE{ 1'000'000 };
                if (!baselineNode->IsValueNumber() || !std::isfinite(baseline) || baseline < 1 ||
                    baseline > MAX_BASELINE || baseline != std::trunc(baseline))
                    {
                    throw std::runtime_error(
                        _(L"Run chart 'baseline' must be a whole number of at least 1.").ToUTF8());
                    }
                runChart->SetBaselineLength(static_cast<size_t>(baseline));
                }

            const auto rulesNode = graphNode->GetProperty(_DT(L"rules"));
            if (rulesNode->IsOk())
                {
                const auto readRuleLength =
                    [&rulesNode](const wxString& key,
                                 const size_t smallest) -> std::optional<size_t>
                {
                    if (!rulesNode->HasProperty(key))
                        {
                        return std::nullopt;
                        }
                    const auto lengthNode = rulesNode->GetProperty(key);
                    const double length{ lengthNode->AsDouble(0) };
                    constexpr double MAX_RULE_LENGTH{ 1'000 };
                    if (!lengthNode->IsValueNumber() || !std::isfinite(length) ||
                        length < static_cast<double>(smallest) || length > MAX_RULE_LENGTH ||
                        length != std::trunc(length))
                        {
                        throw std::runtime_error(
                            wxString::Format(
                                _(L"Run chart rule '%s' must be a whole number of at least %zu."),
                                key, smallest)
                                .ToUTF8());
                        }
                    return static_cast<size_t>(length);
                };

                if (const auto length =
                        readRuleLength(_DT(L"shift"), statistics::spc_rules::MIN_SHIFT_LENGTH);
                    length.has_value())
                    {
                    runChart->SetShiftLength(length.value());
                    runChart->EnableRule(statistics::spc_rule::shift, true);
                    }
                if (const auto length =
                        readRuleLength(_DT(L"trend"), statistics::spc_rules::MIN_TREND_LENGTH);
                    length.has_value())
                    {
                    runChart->SetTrendLength(length.value());
                    runChart->EnableRule(statistics::spc_rule::trend, true);
                    }
                if (const auto length = readRuleLength(
                        _DT(L"alternating"), statistics::spc_rules::MIN_ALTERNATING_LENGTH);
                    length.has_value())
                    {
                    runChart->SetAlternatingLength(length.value());
                    runChart->EnableRule(statistics::spc_rule::alternating, true);
                    }
                if (rulesNode->HasProperty(_DT(L"runs")))
                    {
                    const auto runsNode = rulesNode->GetProperty(_DT(L"runs"));
                    if (!runsNode->IsValueBoolean())
                        {
                        throw std::runtime_error(
                            _(L"Run chart rule 'runs' must be true or false.").ToUTF8());
                        }
                    runChart->EnableRule(statistics::spc_rule::runs, runsNode->AsBool(false));
                    }
                if (rulesNode->HasProperty(_DT(L"set")))
                    {
                    const auto ruleSet = ReportEnumConvert::ConvertSpcRuleSet(
                        rulesNode->GetProperty(_DT(L"set"))->AsString());
                    if (!ruleSet.has_value())
                        {
                        throw std::runtime_error(
                            _(L"Run chart rule 'set' must be \"perla\" or \"anhoej\".").ToUTF8());
                        }
                    runChart->SetRuleSet(ruleSet.value());
                    }
                if (rulesNode->HasProperty(_DT(L"colors")))
                    {
                    const auto colorsNode = rulesNode->GetProperty(_DT(L"colors"));
                    for (const auto& [rule, key] :
                         { std::pair{ statistics::spc_rule::shift, _DT(L"shift") },
                           std::pair{ statistics::spc_rule::trend, _DT(L"trend") },
                           std::pair{ statistics::spc_rule::alternating, _DT(L"alternating") } })
                        {
                        if (colorsNode->HasProperty(key))
                            {
                            const wxColour ruleColor{ ConvertColor(colorsNode->GetProperty(key)) };
                            if (ruleColor.IsOk())
                                {
                                runChart->SetRuleColor(rule, ruleColor);
                                }
                            }
                        }
                    }
                }

            LoadGraph(graphNode, canvas, currentRow, currentColumn, runChart);
            LoadLinePlotBaseOptions(graphNode, runChart.get());

            // set after the saved reference lines are loaded,
            // so that a saved copy of the median line is replaced by the current one
            runChart->ShowMedianLine(
                graphNode->GetProperty(_DT(L"show-median-line"))->AsBool(true));

            return runChart;
            }

        throw std::runtime_error(_(L"Variables not defined for run chart.").ToUTF8());
        }

    //---------------------------------------------------
    std::shared_ptr<Graphs::Graph2D>
    ReportBuilder::LoadBubblePlot(const wxSimpleJSON::Ptr_t& graphNode, Canvas* canvas,
                                  size_t& currentRow, size_t& currentColumn)
        {
        const wxString dsName = graphNode->GetProperty(_DT(L"dataset"))->AsString();
        const auto foundPos = m_datasets.find(dsName);
        if (foundPos == m_datasets.cend() || foundPos->second == nullptr)
            {
            throw std::runtime_error(
                wxString::Format(_(L"%s: dataset not found for bubble plot."), dsName).ToUTF8());
            }

        const auto variablesNode = graphNode->GetProperty(_DT(L"variables"));
        if (variablesNode->IsOk())
            {
            const auto groupVarNameRaw = variablesNode->GetProperty(_DT(L"group"))->AsString();
            const auto groupVarName = ExpandConstants(groupVarNameRaw);

            auto bubblePlot = std::make_shared<Graphs::BubblePlot>(
                canvas, LoadGraphColorScheme(graphNode),
                LoadIconScheme(graphNode->GetProperty(L"icon-scheme")),
                LoadLineStyleScheme(graphNode->GetProperty(L"regression-line-scheme")));
            if (!groupVarNameRaw.empty())
                {
                bubblePlot->SetPropertyTemplate(L"variables.group", groupVarNameRaw);
                }
            bubblePlot->SetData(
                foundPos->second,
                ExpandAndCache(bubblePlot.get(), L"variables.y",
                               variablesNode->GetProperty(L"y")->AsString()),
                ExpandAndCache(bubblePlot.get(), L"variables.x",
                               variablesNode->GetProperty(L"x")->AsString()),
                ExpandAndCache(bubblePlot.get(), L"variables.size",
                               variablesNode->GetProperty(_DT(L"size"))->AsString()),
                (!groupVarName.empty() ? std::optional<wxString>(groupVarName) : std::nullopt));
            const auto labelVarNameRaw = variablesNode->GetProperty(L"label")->AsString();
            if (!labelVarNameRaw.empty())
                {
                bubblePlot->SetPropertyTemplate(L"variables.label", labelVarNameRaw);
                }
            bubblePlot->SetObservationLabelColumn(ExpandConstants(labelVarNameRaw));

            // bubble size options
            if (graphNode->HasProperty(L"min-bubble-radius"))
                {
                bubblePlot->SetMinBubbleRadius(
                    static_cast<size_t>(graphNode->GetProperty(L"min-bubble-radius")->AsDouble(4)));
                }
            if (graphNode->HasProperty(L"max-bubble-radius"))
                {
                bubblePlot->SetMaxBubbleRadius(static_cast<size_t>(
                    graphNode->GetProperty(L"max-bubble-radius")->AsDouble(30)));
                }

            // regression line options (inherited from ScatterPlot)
            if (graphNode->HasProperty(L"show-regression-lines"))
                {
                bubblePlot->ShowRegressionLines(
                    graphNode->GetProperty(L"show-regression-lines")->AsBool(true));
                }
            if (graphNode->HasProperty(L"show-confidence-bands"))
                {
                bubblePlot->ShowConfidenceBands(
                    graphNode->GetProperty(L"show-confidence-bands")->AsBool(true));
                }
            if (graphNode->HasProperty(L"confidence-level"))
                {
                bubblePlot->SetConfidenceLevel(
                    graphNode->GetProperty(L"confidence-level")->AsDouble(0.95));
                }

            LoadGraph(graphNode, canvas, currentRow, currentColumn, bubblePlot);
            return bubblePlot;
            }

        throw std::runtime_error(_(L"Variables not defined for bubble plot.").ToUTF8());
        }

    //---------------------------------------------------
    std::shared_ptr<Graphs::Graph2D>
    ReportBuilder::LoadChernoffFaces(const wxSimpleJSON::Ptr_t& graphNode, Canvas* canvas,
                                     size_t& currentRow, size_t& currentColumn)
        {
        const wxString dsName = graphNode->GetProperty(_DT(L"dataset"))->AsString();
        const auto foundPos = m_datasets.find(dsName);
        if (foundPos == m_datasets.cend() || foundPos->second == nullptr)
            {
            throw std::runtime_error(
                wxString::Format(_(L"%s: dataset not found for Chernoff faces."), dsName).ToUTF8());
            }

        const auto variablesNode = graphNode->GetProperty(_DT(L"variables"));
        if (variablesNode->IsOk())
            {
            // chernoffPlot created below; lambda captures pointer after creation
            std::shared_ptr<Graphs::ChernoffFacesPlot> chernoffPlot;
            const auto getOptionalColumn = [this, &variablesNode, &chernoffPlot](
                                               const wxString& propName) -> std::optional<wxString>
            {
                const wxString rawValue = variablesNode->GetProperty(propName)->AsString();
                const wxString colName = ExpandConstants(rawValue);
                if (!rawValue.empty() && chernoffPlot)
                    {
                    chernoffPlot->SetPropertyTemplate(L"variables." + propName, rawValue);
                    }
                return (!colName.empty() ? std::optional<wxString>(colName) : std::nullopt);
            };

            // face color range (optional)
            wxColour faceColor{ 255, 224, 189 }; // default flesh tone
            if (graphNode->HasProperty(L"face-color-2"))
                {
                faceColor = ConvertColor(graphNode->GetProperty(L"face-color-2"));
                }

            chernoffPlot = std::make_shared<Graphs::ChernoffFacesPlot>(canvas, faceColor);
            if (graphNode->HasProperty(L"face-color-1"))
                {
                chernoffPlot->SetSkinColorRange(
                    ConvertColor(graphNode->GetProperty(L"face-color-1")), faceColor);
                }

            chernoffPlot->SetData(
                foundPos->second,
                ExpandAndCache(chernoffPlot.get(), L"variables.face-width",
                               variablesNode->GetProperty(L"face-width")->AsString()),
                getOptionalColumn(L"face-height"), getOptionalColumn(L"eye-size"),
                getOptionalColumn(L"eye-position"), getOptionalColumn(L"eyebrow-slant"),
                getOptionalColumn(L"pupil-position"), getOptionalColumn(L"nose-size"),
                getOptionalColumn(L"mouth-width"), getOptionalColumn(L"mouth-curvature"),
                getOptionalColumn(L"face-saturation"), getOptionalColumn(L"ear-size"),
                getOptionalColumn(L"hair-style"), getOptionalColumn(L"hair-addition"));
            chernoffPlot->SetObservationLabelColumn(
                getOptionalColumn(L"label").value_or(wxString{}));

            // appearance options
            if (graphNode->HasProperty(L"show-labels"))
                {
                chernoffPlot->ShowLabels(graphNode->GetProperty(L"show-labels")->AsBool(true));
                }
            if (graphNode->HasProperty(L"outline-color"))
                {
                chernoffPlot->SetOutlineColor(
                    ConvertColor(graphNode->GetProperty(L"outline-color")));
                }
            if (graphNode->HasProperty(L"gender"))
                {
                const auto gender =
                    ReportEnumConvert::ConvertGender(graphNode->GetProperty(L"gender")->AsString());
                if (gender.has_value())
                    {
                    chernoffPlot->SetGender(gender.value());
                    }
                }
            if (graphNode->HasProperty(L"eye-color"))
                {
                chernoffPlot->SetEyeColor(ConvertColor(graphNode->GetProperty(L"eye-color")));
                }
            if (graphNode->HasProperty(L"hair-color"))
                {
                chernoffPlot->SetHairColor(ConvertColor(graphNode->GetProperty(L"hair-color")));
                }
            if (graphNode->HasProperty(L"lipstick-color"))
                {
                chernoffPlot->SetLipstickColor(
                    ConvertColor(graphNode->GetProperty(L"lipstick-color")));
                }
            if (graphNode->HasProperty(L"hair-style"))
                {
                const auto hairStyleStr = graphNode->GetProperty(L"hair-style")->AsString();
                if (chernoffPlot->GetGender() == Gender::Male)
                    {
                    const auto hairStyle = ReportEnumConvert::ConvertHairStyleMale(hairStyleStr);
                    if (hairStyle.has_value())
                        {
                        chernoffPlot->SetHairStyle(hairStyle.value());
                        }
                    }
                else
                    {
                    const auto hairStyle = ReportEnumConvert::ConvertHairStyleFemale(hairStyleStr);
                    if (hairStyle.has_value())
                        {
                        chernoffPlot->SetHairStyle(hairStyle.value());
                        }
                    }
                }
            chernoffPlot->SetPropertyTemplate(
                L"enhanced-legend",
                graphNode->GetProperty(L"enhanced-legend")->AsBool(true) ? L"true" : L"false");

            LoadGraph(graphNode, canvas, currentRow, currentColumn, chernoffPlot);
            return chernoffPlot;
            }

        throw std::runtime_error(_(L"Variables not defined for Chernoff faces.").ToUTF8());
        }

    //---------------------------------------------------
    std::shared_ptr<Graphs::Graph2D>
    ReportBuilder::LoadScatterPlot(const wxSimpleJSON::Ptr_t& graphNode, Canvas* canvas,
                                   size_t& currentRow, size_t& currentColumn)
        {
        const wxString dsName = graphNode->GetProperty(_DT(L"dataset"))->AsString();
        const auto foundPos = m_datasets.find(dsName);
        if (foundPos == m_datasets.cend() || foundPos->second == nullptr)
            {
            throw std::runtime_error(
                wxString::Format(_(L"%s: dataset not found for scatter plot."), dsName).ToUTF8());
            }

        const auto variablesNode = graphNode->GetProperty(_DT(L"variables"));
        if (variablesNode->IsOk())
            {
            const auto groupVarNameRaw = variablesNode->GetProperty(_DT(L"group"))->AsString();
            const auto groupVarName = ExpandConstants(groupVarNameRaw);

            auto scatterPlot = std::make_shared<Graphs::ScatterPlot>(
                canvas, LoadGraphColorScheme(graphNode),
                LoadIconScheme(graphNode->GetProperty(L"icon-scheme")),
                LoadLineStyleScheme(graphNode->GetProperty(L"regression-line-scheme")));
            if (!groupVarNameRaw.empty())
                {
                scatterPlot->SetPropertyTemplate(L"variables.group", groupVarNameRaw);
                }
            scatterPlot->SetData(
                foundPos->second,
                ExpandAndCache(scatterPlot.get(), L"variables.y",
                               variablesNode->GetProperty(L"y")->AsString()),
                ExpandAndCache(scatterPlot.get(), L"variables.x",
                               variablesNode->GetProperty(L"x")->AsString()),
                (!groupVarName.empty() ? std::optional<wxString>(groupVarName) : std::nullopt));
            const auto labelVarNameRaw = variablesNode->GetProperty(L"label")->AsString();
            if (!labelVarNameRaw.empty())
                {
                scatterPlot->SetPropertyTemplate(L"variables.label", labelVarNameRaw);
                }
            scatterPlot->SetObservationLabelColumn(ExpandConstants(labelVarNameRaw));

            // regression line options
            if (graphNode->HasProperty(L"show-regression-lines"))
                {
                scatterPlot->ShowRegressionLines(
                    graphNode->GetProperty(L"show-regression-lines")->AsBool(true));
                }
            if (graphNode->HasProperty(L"show-confidence-bands"))
                {
                scatterPlot->ShowConfidenceBands(
                    graphNode->GetProperty(L"show-confidence-bands")->AsBool(true));
                }
            if (graphNode->HasProperty(L"confidence-level"))
                {
                scatterPlot->SetConfidenceLevel(
                    graphNode->GetProperty(L"confidence-level")->AsDouble(0.95));
                }

            LoadGraph(graphNode, canvas, currentRow, currentColumn, scatterPlot);
            return scatterPlot;
            }

        throw std::runtime_error(_(L"Variables not defined for scatter plot.").ToUTF8());
        }

    //---------------------------------------------------
    std::shared_ptr<Graphs::Graph2D>
    ReportBuilder::LoadHeatMap(const wxSimpleJSON::Ptr_t& graphNode, Canvas* canvas,
                               size_t& currentRow, size_t& currentColumn)
        {
        const wxString dsName = graphNode->GetProperty(L"dataset")->AsString();
        const auto foundPos = m_datasets.find(dsName);
        if (foundPos == m_datasets.cend() || foundPos->second == nullptr)
            {
            throw std::runtime_error(
                wxString::Format(_(L"%s: dataset not found for heatmap."), dsName).ToUTF8());
            }

        const auto variablesNode = graphNode->GetProperty(L"variables");
        if (variablesNode->IsOk())
            {
            const auto groupVarNameRaw = variablesNode->GetProperty(L"group")->AsString();
            const auto groupVarName = ExpandConstants(groupVarNameRaw);

            auto heatmap =
                std::make_shared<Graphs::HeatMap>(canvas, LoadGraphColorScheme(graphNode));
            if (!groupVarNameRaw.empty())
                {
                heatmap->SetPropertyTemplate(L"variables.group", groupVarNameRaw);
                }
            heatmap->SetData(
                foundPos->second,
                ExpandAndCache(heatmap.get(), L"variables.continuous",
                               variablesNode->GetProperty(L"continuous")->AsString()),
                (!groupVarName.empty() ? std::optional<wxString>(groupVarName) : std::nullopt),
                graphNode->GetProperty(L"group-column-count")->AsDouble(5));
            const auto labelVarNameRaw = variablesNode->GetProperty(L"label")->AsString();
            if (!labelVarNameRaw.empty())
                {
                heatmap->SetPropertyTemplate(L"variables.label", labelVarNameRaw);
                }
            heatmap->SetObservationLabelColumn(ExpandConstants(labelVarNameRaw));

            heatmap->ShowGroupHeaders(graphNode->GetProperty(L"show-group-header")->AsBool(true));
            heatmap->SetGroupHeaderPrefix(
                graphNode->GetProperty(L"group-header-prefix")->AsString());

            LoadGraph(graphNode, canvas, currentRow, currentColumn, heatmap);
            return heatmap;
            }

        throw std::runtime_error(_(L"Variables not defined for heatmap.").ToUTF8());
        }

    //---------------------------------------------------
    std::shared_ptr<Graphs::Graph2D>
    ReportBuilder::LoadMatrixHeatMap(const wxSimpleJSON::Ptr_t& graphNode, Canvas* canvas,
                                     size_t& currentRow, size_t& currentColumn)
        {
        const wxString dsName = graphNode->GetProperty(L"dataset")->AsString();
        const auto foundPos = m_datasets.find(dsName);
        if (foundPos == m_datasets.cend() || foundPos->second == nullptr)
            {
            throw std::runtime_error(
                wxString::Format(_(L"%s: dataset not found for matrix heatmap."), dsName).ToUTF8());
            }

        const auto variablesNode = graphNode->GetProperty(L"variables");
        if (variablesNode->IsOk())
            {
            auto heatmap =
                std::make_shared<Graphs::MatrixHeatMap>(canvas, LoadGraphColorScheme(graphNode));

            // the group and weight variables are optional
            const auto loadOptionalVariable =
                [this, &heatmap,
                 &variablesNode](const wxString& property) -> std::optional<wxString>
            {
                const auto rawName = variablesNode->GetProperty(property)->AsString();
                if (rawName.empty())
                    {
                    return std::nullopt;
                    }
                heatmap->SetPropertyTemplate(L"variables." + property, rawName);
                return ExpandConstants(rawName);
            };
            const auto rowGroupVarName = loadOptionalVariable(L"row-group");
            const auto columnGroupVarName = loadOptionalVariable(L"column-group");
            const auto weightVarName = loadOptionalVariable(L"weight");

            const auto precisionNode = graphNode->GetProperty(L"numeric-precision");
            if (precisionNode->IsOk())
                {
                heatmap->SetNumericPrecision(static_cast<int>(
                    std::clamp(precisionNode->AsDouble(heatmap->GetNumericPrecision()), 0.0,
                               static_cast<double>(Data::CrossTabulation::MAX_NUMERIC_PRECISION))));
                }

            heatmap->SetData(foundPos->second,
                             ExpandAndCache(heatmap.get(), L"variables.row",
                                            variablesNode->GetProperty(L"row")->AsString()),
                             ExpandAndCache(heatmap.get(), L"variables.column",
                                            variablesNode->GetProperty(L"column")->AsString()),
                             rowGroupVarName, columnGroupVarName, weightVarName);

            const auto cellValues = ReportEnumConvert::ConvertCrossTabValue(
                graphNode->GetProperty(L"cell-values")->AsString());
            if (cellValues.has_value())
                {
                heatmap->SetCellValues(cellValues.value());
                }
            heatmap->ShowTotals(graphNode->GetProperty(L"show-totals")->AsBool(false));

            // the minimum totals default to 0, which removes nothing
            const auto loadMinimumTotal = [&graphNode](const wxString& property)
            {
                const double value{ graphNode->GetProperty(property)->AsDouble(0) };
                return (value > 0) ?
                           static_cast<size_t>(std::min(
                               value, static_cast<double>(std::numeric_limits<int>::max()))) :
                           size_t{ 0 };
            };
            heatmap->SetMinimumRowTotal(loadMinimumTotal(L"min-row-total"));
            heatmap->SetMinimumColumnTotal(loadMinimumTotal(L"min-column-total"));

            LoadGraph(graphNode, canvas, currentRow, currentColumn, heatmap);
            return heatmap;
            }

        throw std::runtime_error(_(L"Variables not defined for matrix heatmap.").ToUTF8());
        }

    //---------------------------------------------------
    std::shared_ptr<Graphs::Graph2D>
    ReportBuilder::LoadCurriculumMap(const wxSimpleJSON::Ptr_t& graphNode, Canvas* canvas,
                                     size_t& currentRow, size_t& currentColumn)
        {
        const wxString dsName = graphNode->GetProperty(L"dataset")->AsString();
        const auto foundPos = m_datasets.find(dsName);
        if (foundPos == m_datasets.cend() || foundPos->second == nullptr)
            {
            throw std::runtime_error(
                wxString::Format(_(L"%s: dataset not found for curriculum map."), dsName).ToUTF8());
            }

        const auto variablesNode = graphNode->GetProperty(L"variables");
        if (variablesNode->IsOk())
            {
            auto curriculumMap = std::make_shared<Graphs::CurriculumMap>(canvas);

            // the group variables are optional
            const auto loadOptionalVariable =
                [this, &curriculumMap,
                 &variablesNode](const wxString& property) -> std::optional<wxString>
            {
                const auto rawName = variablesNode->GetProperty(property)->AsString();
                if (rawName.empty())
                    {
                    return std::nullopt;
                    }
                curriculumMap->SetPropertyTemplate(L"variables." + property, rawName);
                return ExpandConstants(rawName);
            };
            const auto courseGroupVarName = loadOptionalVariable(L"course-group");
            const auto outcomeGroupVarName = loadOptionalVariable(L"outcome-group");

            // the levels and assessed code are applied before the data is read
            const auto levelsNode = graphNode->GetProperty(L"levels");
            if (levelsNode->IsOk() && levelsNode->IsValueArray())
                {
                std::vector<Graphs::CurriculumLevel> levels;
                for (const auto& levelNode : levelsNode->AsNodes())
                    {
                    const wxString code{ ExpandConstants(
                        levelNode->GetProperty(L"code")->AsString()) };
                    if (code.empty())
                        {
                        continue;
                        }
                    levels.push_back(Graphs::CurriculumLevel{
                        code, ExpandConstants(levelNode->GetProperty(L"label")->AsString()),
                        ConvertColor(levelNode->GetProperty(L"color")) });
                    }
                curriculumMap->SetLevels(std::move(levels));
                }
            const auto assessedCodeNode = graphNode->GetProperty(L"assessed-code");
            if (assessedCodeNode->IsOk())
                {
                curriculumMap->SetAssessedCode(ExpandConstants(assessedCodeNode->AsString()));
                }

            curriculumMap->SetData(
                foundPos->second,
                ExpandAndCache(curriculumMap.get(), L"variables.course",
                               variablesNode->GetProperty(L"course")->AsString()),
                ExpandAndCache(curriculumMap.get(), L"variables.outcome",
                               variablesNode->GetProperty(L"outcome")->AsString()),
                ExpandAndCache(curriculumMap.get(), L"variables.level",
                               variablesNode->GetProperty(L"level")->AsString()),
                courseGroupVarName, outcomeGroupVarName);

            curriculumMap->ShowOutcomeSummary(
                graphNode->GetProperty(L"show-outcome-summary")->AsBool(true));
            curriculumMap->ShowCourseTotals(
                graphNode->GetProperty(L"show-course-totals")->AsBool(false));
            curriculumMap->ShowOutcomeTotals(
                graphNode->GetProperty(L"show-outcome-totals")->AsBool(false));
            curriculumMap->ShowSequenceIssues(
                graphNode->GetProperty(L"show-sequence-issues")->AsBool(true));
            if (graphNode->HasProperty(L"ghost-opacity"))
                {
                const double ghostOpacity{
                    graphNode->GetProperty(L"ghost-opacity")
                        ->AsDouble(Graphs::CurriculumMap::GetDefaultGhostOpacity())
                };
                curriculumMap->SetGhostOpacity(static_cast<uint8_t>(std::clamp(
                    std::isfinite(ghostOpacity) ?
                        ghostOpacity :
                        static_cast<double>(Graphs::CurriculumMap::GetDefaultGhostOpacity()),
                    0.0, 255.0)));
                }
            if (const auto showcaseNode = graphNode->GetProperty(L"showcase-courses");
                showcaseNode->IsOk() && showcaseNode->IsValueArray())
                {
                curriculumMap->ShowcaseCourses(ExpandAndCache(
                    curriculumMap.get(), L"showcase-courses", showcaseNode->AsStrings()));
                }

            LoadGraph(graphNode, canvas, currentRow, currentColumn, curriculumMap);
            return curriculumMap;
            }

        throw std::runtime_error(_(L"Variables not defined for curriculum map.").ToUTF8());
        }

    //---------------------------------------------------
    std::shared_ptr<Graphs::Graph2D>
    ReportBuilder::LoadBoxPlot(const wxSimpleJSON::Ptr_t& graphNode, Canvas* canvas,
                               size_t& currentRow, size_t& currentColumn)
        {
        const wxString dsName = graphNode->GetProperty(L"dataset")->AsString();
        const auto foundPos = m_datasets.find(dsName);
        if (foundPos == m_datasets.cend() || foundPos->second == nullptr)
            {
            throw std::runtime_error(
                wxString::Format(_(L"%s: dataset not found for box plot."), dsName).ToUTF8());
            }

        const auto variablesNode = graphNode->GetProperty(L"variables");
        if (variablesNode->IsOk())
            {
            const auto aggVarNameRaw = variablesNode->GetProperty(L"aggregate")->AsString();
            const auto aggVarName = ExpandConstants(aggVarNameRaw);
            const auto groupVar1NameRaw = variablesNode->GetProperty(L"group-1")->AsString();
            const auto groupVar1Name = ExpandConstants(groupVar1NameRaw);
            const auto labelVarNameRaw = variablesNode->GetProperty(L"label")->AsString();

            auto boxPlot = std::make_shared<Graphs::BoxPlot>(
                canvas, LoadBrushScheme(graphNode->GetProperty(L"brush-scheme")),
                LoadColorScheme(graphNode->GetProperty(L"color-scheme")),
                LoadIconScheme(graphNode->GetProperty(L"icon-scheme")));
            if (!aggVarNameRaw.empty())
                {
                boxPlot->SetPropertyTemplate(L"variables.aggregate", aggVarNameRaw);
                }
            if (!groupVar1NameRaw.empty())
                {
                boxPlot->SetPropertyTemplate(L"variables.group-1", groupVar1NameRaw);
                }
            if (!labelVarNameRaw.empty())
                {
                boxPlot->SetPropertyTemplate(L"variables.label", labelVarNameRaw);
                }
            boxPlot->SetData(
                foundPos->second, aggVarName,
                (!groupVar1Name.empty() ? std::optional<wxString>(groupVar1Name) : std::nullopt));
            boxPlot->SetObservationLabelColumn(ExpandConstants(labelVarNameRaw));

            const auto boxEffect = ReportEnumConvert::ConvertBoxEffect(
                graphNode->GetProperty(L"box-effect")->AsString());
            if (boxEffect)
                {
                boxPlot->SetBoxEffect(boxEffect.value());
                }

            boxPlot->ShowAllPoints(graphNode->GetProperty(L"show-all-points")->AsBool());
            boxPlot->ShowLabels(graphNode->GetProperty(L"show-labels")->AsBool());
            const auto showMidpointNode = graphNode->GetProperty(L"show-midpoint-connection");
            if (showMidpointNode->IsOk())
                {
                boxPlot->ShowMidpointConnection(showMidpointNode->AsBool());
                }

            LoadGraph(graphNode, canvas, currentRow, currentColumn, boxPlot);
            return boxPlot;
            }
        throw std::runtime_error(_(L"Variables not defined for box plot.").ToUTF8());
        }

    //---------------------------------------------------
    std::shared_ptr<Graphs::Graph2D>
    ReportBuilder::LoadHistogram(const wxSimpleJSON::Ptr_t& graphNode, Canvas* canvas,
                                 size_t& currentRow, size_t& currentColumn)
        {
        const wxString dsName = graphNode->GetProperty(L"dataset")->AsString();
        const auto foundPos = m_datasets.find(dsName);
        if (foundPos == m_datasets.cend() || foundPos->second == nullptr)
            {
            throw std::runtime_error(
                wxString::Format(_(L"%s: dataset not found for histogram."), dsName).ToUTF8());
            }

        const auto variablesNode = graphNode->GetProperty(L"variables");
        if (variablesNode->IsOk())
            {
            const auto contVarNameRaw = variablesNode->GetProperty(L"aggregate")->AsString();
            const auto contVarName = ExpandConstants(contVarNameRaw);
            const auto groupNameRaw = variablesNode->GetProperty(L"group")->AsString();
            const auto groupName = ExpandConstants(groupNameRaw);

            const auto binMethod = ReportEnumConvert::ConvertBinningMethod(
                graphNode->GetProperty(L"binning-method")->AsString());

            const auto binIntervalDisplay = ReportEnumConvert::ConvertIntervalDisplay(
                graphNode->GetProperty(L"interval-display")->AsString());

            const auto binLabel = ReportEnumConvert::ConvertBinLabelDisplay(
                graphNode->GetProperty(L"bar-label-display")->AsString());

            const auto rounding = ReportEnumConvert::ConvertRoundingMethod(
                graphNode->GetProperty(L"rounding")->AsString());

            const std::optional<double> startBinsValue =
                graphNode->HasProperty(L"bins-start") ?
                    std::optional<double>(graphNode->GetProperty(L"bins-start")->AsDouble()) :
                    std::nullopt;
            const std::optional<size_t> suggestedBinCount =
                graphNode->HasProperty(L"suggested-bin-count") ?
                    std::optional<double>(
                        graphNode->GetProperty(L"suggested-bin-count")->AsDouble()) :
                    std::nullopt;
            const std::optional<size_t> maxBinCount =
                graphNode->HasProperty(L"max-bin-count") ?
                    std::optional<double>(graphNode->GetProperty(L"max-bin-count")->AsDouble()) :
                    std::nullopt;

            auto histo = std::make_shared<Graphs::Histogram>(
                canvas, LoadBrushScheme(graphNode->GetProperty(L"brush-scheme")),
                LoadColorScheme(graphNode->GetProperty(L"color-scheme")));
            if (!contVarNameRaw.empty())
                {
                histo->SetPropertyTemplate(L"variables.aggregate", contVarNameRaw);
                }
            if (!groupNameRaw.empty())
                {
                histo->SetPropertyTemplate(L"variables.group", groupNameRaw);
                }
            const auto labelVarNameRaw = variablesNode->GetProperty(L"label")->AsString();
            if (!labelVarNameRaw.empty())
                {
                histo->SetPropertyTemplate(L"variables.label", labelVarNameRaw);
                }

            const auto bOrientation = graphNode->GetProperty(L"bar-orientation")->AsString();
            if (bOrientation.CmpNoCase(L"horizontal") == 0)
                {
                histo->SetBarOrientation(Orientation::Horizontal);
                }
            else if (bOrientation.CmpNoCase(L"vertical") == 0)
                {
                histo->SetBarOrientation(Orientation::Vertical);
                }

            histo->SetData(
                foundPos->second, contVarName,
                (!groupName.empty() ? std::optional<wxString>(groupName) : std::nullopt),
                binMethod.value_or(Graphs::Histogram::BinningMethod::BinByIntegerRange),
                rounding.value_or(RoundingMethod::NoRounding),
                binIntervalDisplay.value_or(Graphs::Histogram::IntervalDisplay::Cutpoints),
                binLabel.value_or(BinLabelDisplay::BinValue),
                graphNode->GetProperty(L"show-full-range")->AsBool(true), startBinsValue,
                std::make_pair(suggestedBinCount, maxBinCount),
                graphNode->GetProperty(L"neat-intervals")->AsBool(false));
            histo->SetObservationLabelColumn(ExpandConstants(labelVarNameRaw));

            LoadBarChart(graphNode, histo);
            LoadGraph(graphNode, canvas, currentRow, currentColumn, histo);
            return histo;
            }

        throw std::runtime_error(_(L"Variables not defined for histogram.").ToUTF8());
        }

    //---------------------------------------------------
    std::shared_ptr<Graphs::Graph2D>
    ReportBuilder::LoadStemAndLeafPlot(const wxSimpleJSON::Ptr_t& graphNode, Canvas* canvas,
                                       size_t& currentRow, size_t& currentColumn)
        {
        const wxString dsName = graphNode->GetProperty(L"dataset")->AsString();
        const auto foundPos = m_datasets.find(dsName);
        if (foundPos == m_datasets.cend() || foundPos->second == nullptr)
            {
            throw std::runtime_error(
                wxString::Format(_(L"%s: dataset not found for stem-and-leaf plot."), dsName)
                    .ToUTF8());
            }

        const auto variablesNode = graphNode->GetProperty(L"variables");
        if (!variablesNode->IsOk())
            {
            throw std::runtime_error(_(L"Variables not defined for stem-and-leaf plot.").ToUTF8());
            }

        const auto contVarNameRaw = variablesNode->GetProperty(L"continuous")->AsString();
        const auto contVarName = ExpandConstants(contVarNameRaw);
        const auto groupVarNameRaw = variablesNode->GetProperty(L"group")->AsString();
        const auto groupVarName = ExpandConstants(groupVarNameRaw);

        auto stemLeafPlot = std::make_shared<Graphs::StemAndLeafPlot>(canvas);
        if (!contVarNameRaw.empty())
            {
            stemLeafPlot->SetPropertyTemplate(L"variables.continuous", contVarNameRaw);
            }
        if (!groupVarNameRaw.empty())
            {
            stemLeafPlot->SetPropertyTemplate(L"variables.group", groupVarNameRaw);
            }

        stemLeafPlot->SetData(
            foundPos->second, contVarName,
            (!groupVarName.empty() ? std::optional<wxString>(groupVarName) : std::nullopt));

        if (graphNode->HasProperty(L"stem-header-color"))
            {
            stemLeafPlot->SetStemHeaderColor(
                ConvertColor(graphNode->GetProperty(L"stem-header-color")));
            }
        if (graphNode->HasProperty(L"leaf-header-color"))
            {
            stemLeafPlot->SetLeafHeaderColor(
                ConvertColor(graphNode->GetProperty(L"leaf-header-color")));
            }
        if (graphNode->HasProperty(L"stem-header-font-color"))
            {
            stemLeafPlot->SetStemHeaderFontColor(
                ConvertColor(graphNode->GetProperty(L"stem-header-font-color")));
            }
        if (graphNode->HasProperty(L"leaf-header-font-color"))
            {
            stemLeafPlot->SetLeafHeaderFontColor(
                ConvertColor(graphNode->GetProperty(L"leaf-header-font-color")));
            }
        if (graphNode->HasProperty(L"stem-value-font-color"))
            {
            stemLeafPlot->SetStemValueFontColor(
                ConvertColor(graphNode->GetProperty(L"stem-value-font-color")));
            }
        if (graphNode->HasProperty(L"leaf-value-font-color"))
            {
            stemLeafPlot->SetLeafValueFontColor(
                ConvertColor(graphNode->GetProperty(L"leaf-value-font-color")));
            }

        LoadGraph(graphNode, canvas, currentRow, currentColumn, stemLeafPlot);
        return stemLeafPlot;
        }

    //---------------------------------------------------
    std::shared_ptr<Graphs::Graph2D>
    ReportBuilder::LoadWilmarthBridgePlot(const wxSimpleJSON::Ptr_t& graphNode, Canvas* canvas,
                                          size_t& currentRow, size_t& currentColumn)
        {
        const wxString dsName = graphNode->GetProperty(L"dataset")->AsString();
        const auto foundPos = m_datasets.find(dsName);
        if (foundPos == m_datasets.cend() || foundPos->second == nullptr)
            {
            throw std::runtime_error(
                wxString::Format(_(L"%s: dataset not found for Wilmarth bridge plot."), dsName)
                    .ToUTF8());
            }

        const auto variablesNode = graphNode->GetProperty(L"variables");
        if (!variablesNode->IsOk())
            {
            throw std::runtime_error(
                _(L"Variables not defined for Wilmarth bridge plot.").ToUTF8());
            }

        auto bridgePlot = std::make_shared<Graphs::WilmarthBridgePlot>(canvas);

        // stage colors (one more than the number of intermediate events)
        bridgePlot->SetColorScheme(LoadGraphColorScheme(graphNode));

        // set before the data, so that its study end check sees the range
        if (const auto periodRangeNode = graphNode->GetProperty(L"period-range");
            periodRangeNode->IsOk())
            {
            // each end is a number, a date string, or null (use the data's own first/last period)
            const auto toPeriod = [](const wxSimpleJSON::Ptr_t& valueNode)
            {
                if (valueNode->IsValueNumber())
                    {
                    return valueNode->AsDouble();
                    }
                if (valueNode->IsValueString())
                    {
                    wxDateTime dateVal;
                    wxString::const_iterator parseEnd;
                    if (dateVal.ParseDate(valueNode->AsString(), &parseEnd) && dateVal.IsValid())
                        {
                        return dateVal.GetJulianDayNumber();
                        }
                    }
                return std::numeric_limits<double>::quiet_NaN();
            };
            const auto rangeNodes = periodRangeNode->AsNodes();
            if (rangeNodes.size() == 2)
                {
                bridgePlot->SetPeriodRange(
                    std::make_pair(toPeriod(rangeNodes[0]), toPeriod(rangeNodes[1])));
                }
            }

        bridgePlot->SetData(
            foundPos->second,
            ExpandAndCache(bridgePlot.get(), L"variables.label",
                           variablesNode->GetProperty(L"label")->AsString()),
            ExpandAndCache(bridgePlot.get(), L"variables.exit",
                           variablesNode->GetProperty(L"exit")->AsString()),
            (variablesNode->HasProperty(L"entered") ?
                 std::optional<wxString>(
                     ExpandAndCache(bridgePlot.get(), L"variables.entered",
                                    variablesNode->GetProperty(L"entered")->AsString())) :
                 std::nullopt),
            (variablesNode->HasProperty(L"status") ?
                 std::optional<wxString>(
                     ExpandAndCache(bridgePlot.get(), L"variables.status",
                                    variablesNode->GetProperty(L"status")->AsString())) :
                 std::nullopt),
            ExpandAndCache(bridgePlot.get(), L"variables.intermediate-events",
                           variablesNode->GetProperty(L"intermediate-events")->AsStrings()));

        if (const auto intermediateEventLabelsNode =
                graphNode->GetProperty(L"intermediate-event-labels");
            intermediateEventLabelsNode->IsOk())
            {
            bridgePlot->SetIntermediateEventLabels(
                ExpandAndCache(bridgePlot.get(), L"intermediate-event-labels",
                               intermediateEventLabelsNode->AsStrings()));
            }

        if (graphNode->HasProperty(L"event-label"))
            {
            bridgePlot->SetEventLabel(
                ExpandAndCache(bridgePlot.get(), L"event-label",
                               graphNode->GetProperty(L"event-label")->AsString()));
            }

        if (graphNode->HasProperty(L"censored-label"))
            {
            bridgePlot->SetCensoredLabel(
                ExpandAndCache(bridgePlot.get(), L"censored-label",
                               graphNode->GetProperty(L"censored-label")->AsString()));
            }

        if (graphNode->HasProperty(L"survived-label"))
            {
            bridgePlot->SetSurvivedLabel(
                ExpandAndCache(bridgePlot.get(), L"survived-label",
                               graphNode->GetProperty(L"survived-label")->AsString()));
            }

        if (const auto shape = ReportEnumConvert::ConvertIcon(
                graphNode->GetProperty(L"survived-marker-shape")->AsString());
            shape.has_value())
            {
            bridgePlot->SetSurvivedMarkerShape(shape.value());
            }

        if (graphNode->HasProperty(L"show-survived-markers"))
            {
            bridgePlot->ShowSurvivedMarkers(
                graphNode->GetProperty(L"show-survived-markers")->AsBool());
            }

        if (const auto shape = ReportEnumConvert::ConvertIcon(
                graphNode->GetProperty(L"event-marker-shape")->AsString());
            shape.has_value())
            {
            bridgePlot->SetEventMarkerShape(shape.value());
            }

        if (const auto shape = ReportEnumConvert::ConvertIcon(
                graphNode->GetProperty(L"censored-marker-shape")->AsString());
            shape.has_value())
            {
            bridgePlot->SetCensoredMarkerShape(shape.value());
            }

        if (graphNode->HasProperty(L"show-event-markers"))
            {
            bridgePlot->ShowEventMarkers(graphNode->GetProperty(L"show-event-markers")->AsBool());
            }

        if (const auto fadeEffect = ReportEnumConvert::ConvertWilmarthBridgeFadeEffect(
                graphNode->GetProperty(L"fade-effect")->AsString());
            fadeEffect.has_value())
            {
            bridgePlot->SetFadeEffect(fadeEffect.value());
            }

        if (const auto anonymize = ReportEnumConvert::ConvertWilmarthBridgeAnonymize(
                graphNode->GetProperty(L"anonymize")->AsString());
            anonymize.has_value())
            {
            bridgePlot->SetAnonymize(anonymize.value());
            }

        if (const auto survivalDisplay = ReportEnumConvert::ConvertWilmarthBridgeSurvivalDisplay(
                graphNode->GetProperty(L"survival-display")->AsString());
            survivalDisplay.has_value())
            {
            bridgePlot->SetSurvivalDisplay(survivalDisplay.value());
            }

        if (graphNode->HasProperty(L"show-survival-header"))
            {
            bridgePlot->ShowSurvivalHeader(
                graphNode->GetProperty(L"show-survival-header")->AsBool());
            }

        if (graphNode->HasProperty(L"show-censored-markers"))
            {
            bridgePlot->ShowCensoredMarkers(
                graphNode->GetProperty(L"show-censored-markers")->AsBool());
            }

        if (graphNode->HasProperty(L"terminal-row-label"))
            {
            bridgePlot->ShowTerminalRow(
                ExpandAndCache(bridgePlot.get(), L"terminal-row-label",
                               graphNode->GetProperty(L"terminal-row-label")->AsString()));
            }

        if (graphNode->HasProperty(L"period-title"))
            {
            bridgePlot->SetPeriodTitle(
                ExpandAndCache(bridgePlot.get(), L"period-title",
                               graphNode->GetProperty(L"period-title")->AsString()));
            }

        LoadGraph(graphNode, canvas, currentRow, currentColumn, bridgePlot);
        return bridgePlot;
        }
    } // namespace Wisteria
