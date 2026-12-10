///////////////////////////////////////////////////////////////////////////////
// Name:        wilmarth_bridge_plot.cpp
// Author:      Blake Madden
// Copyright:   (c) 2005-2026 Blake Madden
// License:     3-Clause BSD license
// SPDX-License-Identifier: BSD-3-Clause
///////////////////////////////////////////////////////////////////////////////

#include "wilmarth_bridge_plot.h"
#include "../math/safe_math.h"
#include <algorithm>
#include <array>
#include <functional>
#include <set>

wxIMPLEMENT_DYNAMIC_CLASS(Wisteria::Graphs::WilmarthBridgePlot, Wisteria::Graphs::Graph2D)

    namespace Wisteria::Graphs
    {
    //----------------------------------------------------------------
    WilmarthBridgePlot::WilmarthBridgePlot(Canvas * canvas) : Graph2D(canvas)
        {
        GetBottomXAxis().Show(false);
        GetTopXAxis().Show(false);
        GetRightYAxis().Show(false);

        GetLeftYAxis().GetGridlinePen() = wxNullPen;
        GetLeftYAxis().GetAxisLinePen() = wxNullPen;

        // survival statistics are flush right, so that their digits line up
        GetRightYAxis().SetPerpendicularLabelAxisAlignment(AxisLabelAlignment::AlignWithBoundary);
        }

    //----------------------------------------------------------------
    void WilmarthBridgePlot::SetData(
        const std::shared_ptr<const Data::Dataset>& data, const wxString& labelColumnName,
        const wxString& exitColumnName,
        const std::optional<wxString>& entryColumnName /*= std::nullopt*/,
        const std::optional<wxString>& statusColumnName /*= std::nullopt*/,
        const std::vector<wxString>& intermediateEventColumnNames /*= {}*/)
        {
        SetDataset(data);
        GetSelectedIds().clear();
        m_observations.clear();
        m_periods.clear();
        m_gridColumnCount = 0;
        m_usingDateColumns = false;

        if (GetDataset() == nullptr)
            {
            return;
            }

        m_labelColumnName = labelColumnName;
        m_exitColumnName = exitColumnName;
        m_entryColumnName = entryColumnName.value_or(wxString{});
        m_statusColumnName = statusColumnName.value_or(wxString{});
        m_intermediateEventColumnNames = intermediateEventColumnNames;

        // labels/IDs are required, resolved as categorical first and continuous second
        // (e.g., a column of discrete numeric IDs)
        auto labelCategoricalCol = GetDataset()->GetCategoricalColumn(m_labelColumnName);
        auto labelContinuousCol = GetDataset()->GetContinuousColumns().cend();
        bool labelIsContinuous{ false };
        if (labelCategoricalCol == GetDataset()->GetCategoricalColumns().cend())
            {
            labelContinuousCol = GetDataset()->GetContinuousColumn(m_labelColumnName);
            if (labelContinuousCol == GetDataset()->GetContinuousColumns().cend())
                {
                throw std::runtime_error(
                    wxString::Format(_(L"'%s': label column not found for Wilmarth bridge plot."),
                                     m_labelColumnName)
                        .ToUTF8());
                }
            labelIsContinuous = true;
            }

        const auto getLabel =
            [&labelIsContinuous, &labelContinuousCol, &labelCategoricalCol](const size_t i)
        {
            if (labelIsContinuous)
                {
                return labelContinuousCol->IsMissingData(i) ?
                           wxString{} :
                           wxNumberFormatter::ToString(
                               labelContinuousCol->GetValue(i), 0,
                               wxNumberFormatter::Style::Style_NoTrailingZeroes);
                }
            return labelCategoricalCol->GetValueAsLabel(i);
        };

        // exit: required, resolved as continuous first and date second
        auto exitContinuousCol = GetDataset()->GetContinuousColumn(m_exitColumnName);
        auto exitDateCol = GetDataset()->GetDateColumns().cend();
        if (exitContinuousCol == GetDataset()->GetContinuousColumns().cend())
            {
            exitDateCol = GetDataset()->GetDateColumn(m_exitColumnName);
            if (exitDateCol == GetDataset()->GetDateColumns().cend())
                {
                throw std::runtime_error(
                    wxString::Format(_(L"'%s': exit column not found for Wilmarth bridge plot."),
                                     m_exitColumnName)
                        .ToUTF8());
                }
            m_usingDateColumns = true;
            }

        // periods are whole days, so times on the same day share a row
        const auto toAxisValue = [](const wxDateTime& date)
        {
            return date.IsValid() ? date.GetDateOnly().GetJulianDayNumber() :
                                    std::numeric_limits<double>::quiet_NaN();
        };

        // Reads a period column (entry or intermediate event), which must match the exit column's
        // resolved type. The returned accessor yields NaN for missing values.
        const auto resolvePeriodColumn =
            [this, toAxisValue](const wxString& columnName,
                                const wxString& role) -> std::function<double(size_t)>
        {
            if (m_usingDateColumns)
                {
                auto dateCol = GetDataset()->GetDateColumn(columnName);
                if (dateCol == GetDataset()->GetDateColumns().cend())
                    {
                    throw std::runtime_error(
                        wxString::Format(_(L"'%s': %s column not found (expected a date "
                                           "column, matching the exit column) for Wilmarth "
                                           "bridge plot."),
                                         columnName, role)
                            .ToUTF8());
                    }
                return [dateCol, toAxisValue](const size_t i)
                {
                    return dateCol->IsMissingData(i) ? std::numeric_limits<double>::quiet_NaN() :
                                                       toAxisValue(dateCol->GetValue(i));
                };
                }
            auto continuousCol = GetDataset()->GetContinuousColumn(columnName);
            if (continuousCol == GetDataset()->GetContinuousColumns().cend())
                {
                throw std::runtime_error(
                    wxString::Format(_(L"'%s': %s column not found (expected a continuous "
                                       "column, matching the exit column) for Wilmarth "
                                       "bridge plot."),
                                     columnName, role)
                        .ToUTF8());
                }
            return [continuousCol](const size_t i)
            {
                return continuousCol->IsMissingData(i) ? std::numeric_limits<double>::quiet_NaN() :
                                                         continuousCol->GetValue(i);
            };
        };

        // entry: optional
        const bool hasEntryColumn = entryColumnName.has_value() && !entryColumnName->empty();
        const std::function<double(size_t)> getEntry =
            hasEntryColumn ? resolvePeriodColumn(entryColumnName.value(), _(L"entry")) :
                             std::function<double(size_t)>{};

        // intermediate events: optional, in the order they occur
        std::vector<std::function<double(size_t)>> intermediateEventAccessors;
        intermediateEventAccessors.reserve(m_intermediateEventColumnNames.size());
        for (const auto& intermediateEventName : m_intermediateEventColumnNames)
            {
            intermediateEventAccessors.push_back(
                resolvePeriodColumn(intermediateEventName, _(L"intermediate event")));
            }

        // Resolves a 0/1 flag column as continuous first and categorical second.
        // A column with only two distinct integer values (e.g., "0"/"1") is often
        // auto-detected as a dichotomous column on import and stored as
        // categorical rather than continuous.
        struct FlagColumnAccessor
            {
            std::function<bool(size_t)> m_isMissing;
            std::function<bool(size_t)> m_isOne;
            };

        const auto resolveFlagColumn = [this](const wxString& columnName,
                                              const wxString& role) -> FlagColumnAccessor
        {
            auto continuousCol = GetDataset()->GetContinuousColumn(columnName);
            if (continuousCol != GetDataset()->GetContinuousColumns().cend())
                {
                return { [continuousCol](const size_t i)
                         { return continuousCol->IsMissingData(i); },
                         [continuousCol](const size_t i)
                         { return compare_doubles(continuousCol->GetValue(i), 1.0); } };
                }
            auto categoricalCol = GetDataset()->GetCategoricalColumn(columnName);
            if (categoricalCol != GetDataset()->GetCategoricalColumns().cend())
                {
                return { [categoricalCol](const size_t i)
                         { return categoricalCol->IsMissingData(i); },
                         [categoricalCol](const size_t i)
                         {
                             double val{ 0 };
                             return categoricalCol->GetValueAsLabel(i).ToDouble(&val) &&
                                    compare_doubles(val, 1.0);
                         } };
                }
            throw std::runtime_error(
                wxString::Format(_(L"'%s': %s column not found for Wilmarth bridge plot."),
                                 columnName, role)
                    .ToUTF8());
        };

        // status: optional (1 = event, 0 = censored)
        const bool hasStatusColumn = statusColumnName.has_value() && !statusColumnName->empty();
        const std::optional<FlagColumnAccessor> statusAccessor =
            hasStatusColumn ? std::optional<FlagColumnAccessor>(
                                  resolveFlagColumn(statusColumnName.value(), _(L"status"))) :
                              std::nullopt;

        // a skipped row still reserves a column, leaving a blank column rather than
        // closing up against its neighbors
        m_observations.reserve(GetDataset()->GetRowCount());
        size_t gridColumn{ 0 };
        for (size_t i = 0; i < GetDataset()->GetRowCount(); ++i)
            {
            const bool exitMissing = m_usingDateColumns ? exitDateCol->IsMissingData(i) :
                                                          exitContinuousCol->IsMissingData(i);
            if (exitMissing)
                {
                ++gridColumn;
                continue;
                }

            Observation obs;
            obs.m_gridColumn = gridColumn++;
            obs.m_label = getLabel(i);
            obs.m_exit = m_usingDateColumns ? toAxisValue(exitDateCol->GetValue(i)) :
                                              exitContinuousCol->GetValue(i);
            obs.m_entered = hasEntryColumn ? getEntry(i) : std::numeric_limits<double>::quiet_NaN();
            obs.m_entryImputed = !std::isfinite(obs.m_entered);
            // a missing status value defaults to an event, same as no status column
            obs.m_censored =
                hasStatusColumn && !statusAccessor->m_isMissing(i) && !statusAccessor->m_isOne(i);

            obs.m_intermediateEventPeriods.reserve(intermediateEventAccessors.size());
            for (const auto& getIntermediateEvent : intermediateEventAccessors)
                {
                const double intermediateEventPeriod = getIntermediateEvent(i);
                obs.m_intermediateEventPeriods.push_back(
                    std::isfinite(intermediateEventPeriod) ?
                        std::optional<double>{ intermediateEventPeriod } :
                        std::nullopt);
                }

            m_observations.push_back(std::move(obs));
            }
        m_gridColumnCount = gridColumn;

        if (m_observations.empty())
            {
            return;
            }

        if (m_observations.size() > MAX_RECOMMENDED_OBS)
            {
            wxLogWarning(_(L"Wilmarth bridge plot has %zu observations "
                           "(recommended maximum is %zu). "
                           "Consider filtering the dataset to a smaller number of observations."),
                         m_observations.size(), MAX_RECOMMENDED_OBS);
            }

        if ((!m_periodRange.has_value() || !std::isfinite(m_periodRange->second)) &&
            std::ranges::any_of(m_observations, [](const auto& obs) { return obs.m_censored; }))
            {
            wxLogWarning(_(L"Wilmarth bridge plot has censored observations, but no study end "
                           "period. The last exit value in the data will be treated as the end "
                           "of the study."));
            }

        RefreshPeriods();
        }

    //----------------------------------------------------------------
    void WilmarthBridgePlot::SetPeriodRange(const std::optional<std::pair<double, double>>& range)
        {
        m_periodRange = range;
        if (GetDataset() != nullptr && !m_observations.empty())
            {
            RefreshPeriods();
            }
        }

    //----------------------------------------------------------------
    void WilmarthBridgePlot::RefreshPeriods()
        {
        m_periods = BuildPeriods();
        if (m_periods.empty())
            {
            return;
            }

        // a missing entry value defaults to the first period on the chart
        for (auto& obs : m_observations)
            {
            if (obs.m_entryImputed)
                {
                obs.m_entered = m_periods.front();
                }
            }

        if (m_periods.size() > MAX_RECOMMENDED_PERIODS)
            {
            wxLogWarning(_(L"Wilmarth bridge plot has %zu periods "
                           "(recommended maximum is %zu). "
                           "Consider filtering the dataset to a smaller number of periods."),
                         m_periods.size(), MAX_RECOMMENDED_PERIODS);
            }

        UpdateAxes();
        }

    //----------------------------------------------------------------
    std::vector<double> WilmarthBridgePlot::BuildPeriods() const
        {
        std::set<double, double_less> periodSet;
        for (const auto& obs : m_observations)
            {
            if (!obs.m_entryImputed && std::isfinite(obs.m_entered))
                {
                periodSet.insert(obs.m_entered);
                }
            if (std::isfinite(obs.m_exit))
                {
                periodSet.insert(obs.m_exit);
                }
            for (const auto& intermediateEventPeriod : obs.m_intermediateEventPeriods)
                {
                if (intermediateEventPeriod.has_value() &&
                    std::isfinite(intermediateEventPeriod.value()))
                    {
                    periodSet.insert(intermediateEventPeriod.value());
                    }
                }
            }

        if (!m_periodRange.has_value() || periodSet.empty())
            {
            return { periodSet.cbegin(), periodSet.cend() };
            }

        // a missing end of the forced range falls back to the data's own first or last period,
        // and dates are whole days like the data's
        const auto toPeriod = [this](const double value, const double fallback)
        {
            if (!std::isfinite(value))
                {
                return fallback;
                }
            return m_usingDateColumns ? wxDateTime{ value }.GetDateOnly().GetJulianDayNumber() :
                                        value;
        };
        const double rangeStart = toPeriod(m_periodRange->first, *periodSet.cbegin());
        const double rangeEnd = toPeriod(m_periodRange->second, *periodSet.crbegin());
        const double firstPeriod = std::min(rangeStart, rangeEnd);
        const double lastPeriod = std::max(rangeStart, rangeEnd);
        periodSet.insert(firstPeriod);
        periodSet.insert(lastPeriod);

        // fill in every whole period between (continuous periods only)
        constexpr double MAX_FORCED_PERIODS{ 1'000 };
        if (!m_usingDateColumns && lastPeriod - firstPeriod <= MAX_FORCED_PERIODS)
            {
            for (double period = firstPeriod; compare_doubles_less_or_equal(period, lastPeriod);
                 period += 1)
                {
                periodSet.insert(period);
                }
            }
        return { periodSet.cbegin(), periodSet.cend() };
        }

    //----------------------------------------------------------------
    size_t WilmarthBridgePlot::StageAt(const Observation& obs, const double period)
        {
        size_t stage{ 0 };
        for (size_t i = 0; i < obs.m_intermediateEventPeriods.size(); ++i)
            {
            if (obs.m_intermediateEventPeriods[i].has_value() &&
                compare_doubles_less_or_equal(obs.m_intermediateEventPeriods[i].value(), period))
                {
                stage = i + 1;
                }
            }
        return stage;
        }

    //----------------------------------------------------------------
    wxColour WilmarthBridgePlot::GetStageColor(const size_t stage) const
        {
        if (!m_intermediateEventColumnNames.empty() && GetColorScheme() != nullptr &&
            !GetColorScheme()->GetColors().empty())
            {
            return GetColorScheme()->GetRecycledColor(stage);
            }
        if (stage == 0)
            {
            return GetLeftYAxis().GetFontColor();
            }
        const std::array<Colors::Color, 5> STAGE_COLORS{
            Colors::Color::Emerald, Colors::Color::Cerulean, Colors::Color::Goldenrod,
            Colors::Color::Crimson, Colors::Color::Purple
        };
        return Colors::ColorBrewer::GetColor(STAGE_COLORS[(stage - 1) % STAGE_COLORS.size()]);
        }

    //----------------------------------------------------------------
    bool WilmarthBridgePlot::IsDrawingEventMarkers() const
        {
        return m_showEventMarkers && !m_statusColumnName.empty() &&
               std::ranges::any_of(m_observations, [](const auto& obs) { return !obs.m_censored; });
        }

    //----------------------------------------------------------------
    bool WilmarthBridgePlot::IsSurvived(const Observation& obs) const
        {
        return obs.m_censored && !m_periods.empty() &&
               compare_doubles_greater_or_equal(obs.m_exit, m_periods.back());
        }

    //----------------------------------------------------------------
    bool WilmarthBridgePlot::IsDrawingSurvivedMarkers() const
        {
        return m_showSurvivedMarkers && !m_statusColumnName.empty() &&
               std::ranges::any_of(m_observations,
                                   [this](const auto& obs) { return IsSurvived(obs); });
        }

    //----------------------------------------------------------------
    bool WilmarthBridgePlot::NeedsMarkerPaddingRow() const
        {
        if (m_periods.empty())
            {
            return false;
            }
        const double lastPeriod = m_periods.back();
        const bool eventNeedsRow =
            IsDrawingEventMarkers() &&
            std::ranges::any_of(m_observations,
                                [lastPeriod](const auto& obs)
                                {
                                    return !obs.m_censored &&
                                           compare_doubles_greater_or_equal(obs.m_exit, lastPeriod);
                                });
        return eventNeedsRow || IsDrawingSurvivedMarkers();
        }

    //----------------------------------------------------------------
    size_t WilmarthBridgePlot::AtRiskCount(const double period) const
        {
        return static_cast<size_t>(
            std::count_if(m_observations.cbegin(), m_observations.cend(),
                          [period](const auto& obs)
                          {
                              return compare_doubles_less_or_equal(obs.m_entered, period) &&
                                     compare_doubles_greater_or_equal(obs.m_exit, period);
                          }));
        }

    //----------------------------------------------------------------
    size_t WilmarthBridgePlot::EventCount(const double period) const
        {
        return static_cast<size_t>(
            std::count_if(m_observations.cbegin(), m_observations.cend(), [period](const auto& obs)
                          { return !obs.m_censored && compare_doubles(obs.m_exit, period); }));
        }

    //----------------------------------------------------------------
    double WilmarthBridgePlot::SurvivalProbability(const double period) const
        {
        // Kaplan-Meier: product of the surviving fraction at each event period up to this one
        double survival{ 1.0 };
        for (const auto& thisPeriod : m_periods)
            {
            if (compare_doubles_greater(thisPeriod, period))
                {
                break;
                }
            const size_t atRisk = AtRiskCount(thisPeriod);
            const size_t events = EventCount(thisPeriod);
            if (atRisk > 0)
                {
                survival *= (1.0 - safe_divide<double>(events, atRisk));
                }
            }
        return survival;
        }

    //----------------------------------------------------------------
    wxString WilmarthBridgePlot::FormatPeriod(const double period) const
        {
        if (m_usingDateColumns)
            {
            const wxDateTime dateVal{ period };
            return dateVal.IsValid() ? dateVal.FormatDate() : wxString{};
            }
        // keeps a half-day period distinct from a whole one
        return wxNumberFormatter::ToString(period, 2,
                                           wxNumberFormatter::Style::Style_NoTrailingZeroes);
        }

    //----------------------------------------------------------------
    wxColour WilmarthBridgePlot::FadeColor(const wxColour& baseColor, const Observation& obs,
                                           const double period) const
        {
        if (m_fadeEffect == FadeEffect::None || m_periods.empty())
            {
            return baseColor;
            }

        // 1.0 = full ink, 0.0 = the floor below (never fully invisible)
        double lifeFraction{ 1.0 };
        if (m_fadeEffect == FadeEffect::RemainingLifetime)
            {
            const double lifespan = obs.m_exit - obs.m_entered;
            const double remaining = obs.m_exit - period;
            lifeFraction =
                (lifespan > 0) ? std::clamp(safe_divide(remaining, lifespan), 0.0, 1.0) : 1.0;
            }
        else // ElapsedTime
            {
            const auto periodPos = std::ranges::find_if(m_periods, [period](const double val)
                                                        { return compare_doubles(val, period); });
            const auto periodIndex = std::distance(m_periods.cbegin(), periodPos);
            const auto lastIndex = static_cast<std::ptrdiff_t>(m_periods.size()) - 1;
            lifeFraction =
                (lastIndex > 0) ? (1.0 - safe_divide<double>(periodIndex, lastIndex)) : 1.0;
            }

        constexpr uint8_t minOpacity{ 60 };
        const auto opacity = static_cast<uint8_t>(
            minOpacity + std::lround(lifeFraction * (wxALPHA_OPAQUE - minOpacity)));
        return Colors::ColorContrast::ChangeOpacity(baseColor, opacity);
        }

    //----------------------------------------------------------------
    wxString WilmarthBridgePlot::FormatSurvivalStatText(const double period) const
        {
        wxString statText;
        if (m_survivalDisplay == SurvivalDisplay::AtRiskCount ||
            m_survivalDisplay == SurvivalDisplay::Both)
            {
            statText +=
                wxNumberFormatter::ToString(static_cast<double>(AtRiskCount(period)), 0,
                                            wxNumberFormatter::Style::Style_NoTrailingZeroes);
            }
        if (m_survivalDisplay == SurvivalDisplay::SurvivalPercent ||
            m_survivalDisplay == SurvivalDisplay::Both)
            {
            if (!statText.empty())
                {
                statText += L"  ";
                }
            statText += wxString::Format(
                /* TRANSLATORS: a survival percentage; %s is the number, '%%' is a
                   literal percent sign. */
                _(L"%s%%"),
                wxNumberFormatter::ToString(SurvivalProbability(period) * 100, 0,
                                            wxNumberFormatter::Style::Style_NoTrailingZeroes));
            }
        return statText;
        }

    //----------------------------------------------------------------
    void WilmarthBridgePlot::UpdateAxes()
        {
        if (GetDataset() == nullptr || m_periods.empty())
            {
            return;
            }

        // one column per grid column (including blank ones reserved for skipped
        // rows), so that every column is the same width
        GetBottomXAxis().SetRange(0, static_cast<double>(m_gridColumnCount), 0);

        // the terminal row is only drawn if nothing is censored
        const bool showTerminalRow = !m_terminalRowLabel.empty() &&
                                     std::none_of(m_observations.cbegin(), m_observations.cend(),
                                                  [](const auto& obs) { return obs.m_censored; });
        const double terminalPeriod = m_periods.back() + 1;
        // a marker drawn in the padding row needs another row beneath it,
        // so that it doesn't sit on the bottom edge of the plot
        const bool needsMarkerPaddingRow = NeedsMarkerPaddingRow();

        // row axis: one point per period, plus a blank padding point just past the
        // first so the top row doesn't sit flush on the plot edge, and either a blank
        // padding point or the terminal row past the last
        GetLeftYAxis().GetAxisPoints().clear();
        GetLeftYAxis().AddUnevenAxisPoint(m_periods.front() - 1, L" ");
        for (const auto& period : m_periods)
            {
            GetLeftYAxis().AddUnevenAxisPoint(period, FormatPeriod(period));
            }
        GetLeftYAxis().AddUnevenAxisPoint(terminalPeriod,
                                          showTerminalRow ? m_terminalRowLabel : wxString{ L" " });
        if (needsMarkerPaddingRow)
            {
            GetLeftYAxis().AddUnevenAxisPoint(terminalPeriod + 1, L" ");
            }
        GetLeftYAxis().AdjustRangeToLabels();
        GetLeftYAxis().Reverse(true);

        // survival statistics, mirrored onto the right axis, only if requested
        const bool showingStats = (m_survivalDisplay != SurvivalDisplay::None);
        GetRightYAxis().Show(showingStats);
        if (showingStats)
            {
            GetRightYAxis().GetAxisPoints().clear();
            GetRightYAxis().AddUnevenAxisPoint(m_periods.front() - 1, L" ");
            for (const auto& period : m_periods)
                {
                GetRightYAxis().AddUnevenAxisPoint(period, FormatSurvivalStatText(period));
                }
            GetRightYAxis().AddUnevenAxisPoint(
                terminalPeriod,
                showTerminalRow ? FormatSurvivalStatText(terminalPeriod) : wxString{ L" " });
            if (needsMarkerPaddingRow)
                {
                GetRightYAxis().AddUnevenAxisPoint(terminalPeriod + 1, L" ");
                }
            GetRightYAxis().AdjustRangeToLabels();
            GetRightYAxis().Reverse(true);
            }

        // a header naming the statistics, one per line so that it isn't wider than them
        wxString statHeader;
        if (showingStats && m_showSurvivalHeader)
            {
            if (m_survivalDisplay == SurvivalDisplay::AtRiskCount ||
                m_survivalDisplay == SurvivalDisplay::Both)
                {
                statHeader = _(L"At risk");
                }
            if (m_survivalDisplay == SurvivalDisplay::SurvivalPercent ||
                m_survivalDisplay == SurvivalDisplay::Both)
                {
                statHeader += (statHeader.empty() ? wxString{} : wxString{ L" & \n" }) +
                              _(L"Survival probability");
                }
            }
        // relative to a vertical axis, flush left puts the header at the right of its area
        GetRightYAxis()
            .GetHeader()
            .GetGraphItemInfo()
            .Text(statHeader)
            .ChildAlignment(RelativeAlignment::FlushLeft)
            .LabelAlignment(TextAlignment::FlushRight);
        }

    //----------------------------------------------------------------
    void WilmarthBridgePlot::RecalcSizes(wxDC & dc)
        {
        Graph2D::RecalcSizes(dc);

        if (m_observations.empty() || m_periods.empty() || GetDataset() == nullptr)
            {
            return;
            }

        const auto columnCount = m_gridColumnCount;
        // the row axis has a padding point on either side of the periods, so the rows
        // are spread across one more interval than there are periods
        // (or two more, if a marker needs a row beneath the padding row)
        const bool drawEventMarkers = IsDrawingEventMarkers();
        const bool drawSurvivedMarkers = IsDrawingSurvivedMarkers();
        const auto rowCount = m_periods.size() + (NeedsMarkerPaddingRow() ? 2 : 1);

        // one cell box per column/row, used to fit (and, if needed, shrink) each label,
        // inset so that neighboring cells never touch
        const auto plotArea = GetPlotAreaBoundingBox();
        const wxSize cellSize{ static_cast<int>(safe_divide<double>(
                                   plotArea.GetWidth(), std::max<size_t>(columnCount, 1))),
                               static_cast<int>(safe_divide<double>(
                                   plotArea.GetHeight(), std::max<size_t>(rowCount, 1))) };
        // a share of the cell, rather than a fixed amount, so that the gap never eats
        // into a small cell far enough to squeeze out its content
        constexpr double cellFillRatio{ 0.9 };
        const wxSize paddedCellSize{
            std::max(static_cast<int>(cellSize.GetWidth() * cellFillRatio), 1),
            std::max(static_cast<int>(cellSize.GetHeight() * cellFillRatio), 1)
        };
        const wxColour baseFontColor = GetLeftYAxis().GetFontColor();

        // a medium-sized dot, shrunk if needed to fit within its cell
        constexpr size_t mediumDotRadiusDIPs{ 4 };
        const auto dotRadiusDIPs = std::clamp<size_t>(
            static_cast<size_t>(DownscaleFromScreenAndCanvas(
                std::min(paddedCellSize.GetWidth(), paddedCellSize.GetHeight()) / 2)),
            1, mediumDotRadiusDIPs);

        double smallestTextScaling{ std::numeric_limits<double>::max() };
        std::vector<std::unique_ptr<GraphItems::Label>> cellLabels;
        std::vector<wxPoint> censorShapePts;
        std::vector<wxPoint> eventShapePts;
        std::vector<wxPoint> survivedShapePts;

        for (const auto& obs : m_observations)
            {
            std::optional<size_t> lastActivePeriodIndex;
            for (size_t periodIdx = 0; periodIdx < m_periods.size(); ++periodIdx)
                {
                const double period = m_periods[periodIdx];
                if (compare_doubles_less(period, obs.m_entered) ||
                    compare_doubles_greater(period, obs.m_exit))
                    {
                    continue;
                    }

                wxPoint pt;
                if (GetPhysicalCoordinates(static_cast<double>(obs.m_gridColumn) + 0.5, period, pt))
                    {
                    const wxColour cellBaseColor = GetStageColor(StageAt(obs, period));
                    if (m_anonymize == Anonymize::Dots)
                        {
                        const wxColour dotColor = FadeColor(cellBaseColor, obs, period);
                        AddObject(std::make_unique<GraphItems::Point2D>(
                            GraphItems::GraphItemInfo{}
                                .Pen(wxPen{ dotColor })
                                .Brush(wxBrush{ dotColor })
                                .Scaling(GetScaling())
                                .DPIScaling(GetDPIScaleFactor())
                                .AnchorPoint(pt),
                            dotRadiusDIPs, Icons::IconShape::Circle));
                        lastActivePeriodIndex = periodIdx;
                        continue;
                        }
                    auto cellLabel = std::make_unique<GraphItems::Label>(
                        GraphItems::GraphItemInfo{ obs.m_label }
                            .Scaling(GetScaling())
                            .DPIScaling(GetDPIScaleFactor())
                            .Pen(wxNullPen)
                            .Padding(0, 0, 0, 0)
                            .FontColor(FadeColor(cellBaseColor, obs, period))
                            .LabelPageVerticalAlignment(PageVerticalAlignment::Centered)
                            .LabelPageHorizontalAlignment(PageHorizontalAlignment::Centered)
                            .Anchoring(Anchoring::Center)
                            .AnchorPoint(pt));
                    cellLabel->SetBoundingBox(
                        wxRect{ pt - wxPoint{ paddedCellSize.GetWidth() / 2,
                                              paddedCellSize.GetHeight() / 2 },
                                paddedCellSize },
                        dc, GetScaling());
                    smallestTextScaling = std::min(smallestTextScaling, cellLabel->GetScaling());
                    cellLabels.push_back(std::move(cellLabel));
                    }
                lastActivePeriodIndex = periodIdx;
                }

            // a censored observation gets a special shape past its last cell, never extended
            // to the bottom of the chart
            if (obs.m_censored && m_showCensoredMarkers && lastActivePeriodIndex.has_value() &&
                lastActivePeriodIndex.value() + 1 < m_periods.size())
                {
                wxPoint shapePt;
                if (GetPhysicalCoordinates(static_cast<double>(obs.m_gridColumn) + 0.5,
                                           m_periods[lastActivePeriodIndex.value() + 1], shapePt))
                    {
                    censorShapePts.push_back(shapePt);
                    }
                }

            // a censored observation still under observation at the final period gets
            // a marker in the padding row
            if (drawSurvivedMarkers && IsSurvived(obs) && lastActivePeriodIndex.has_value())
                {
                wxPoint shapePt;
                if (GetPhysicalCoordinates(static_cast<double>(obs.m_gridColumn) + 0.5,
                                           m_periods.back() + 1, shapePt))
                    {
                    survivedShapePts.push_back(shapePt);
                    }
                }

            // an event gets a dot in the row below its last cell, which is the padding row
            // if the last cell is on the final period
            if (!obs.m_censored && drawEventMarkers && lastActivePeriodIndex.has_value())
                {
                const double dotPeriod = (lastActivePeriodIndex.value() + 1 < m_periods.size()) ?
                                             m_periods[lastActivePeriodIndex.value() + 1] :
                                             m_periods.back() + 1;
                wxPoint shapePt;
                if (GetPhysicalCoordinates(static_cast<double>(obs.m_gridColumn) + 0.5, dotPeriod,
                                           shapePt))
                    {
                    eventShapePts.push_back(shapePt);
                    }
                }
            }

        // every cell label shares this final scaling: the smallest one needed to fit
        if (smallestTextScaling == std::numeric_limits<double>::max())
            {
            smallestTextScaling = GetScaling();
            }

        for (auto& cellLabel : cellLabels)
            {
            const wxRect cachedBoundBox = cellLabel->GetBoundingBox(dc);
            cellLabel->SetScaling(smallestTextScaling);
            cellLabel->LockBoundingBoxScaling();
            cellLabel->SetBoundingBox(cachedBoundBox, dc, GetScaling());
            cellLabel->UnlockBoundingBoxScaling();
            AddObject(std::move(cellLabel));
            }

        // fit the cell, but no larger than the cell content (sizes in DIPs)
        constexpr double MAX_MARKER_SIDE_DIPS{ 16 };
        const double markerCapDIPs = (m_anonymize == Anonymize::Dots) ?
                                         static_cast<double>(dotRadiusDIPs) * 4 :
                                         MAX_MARKER_SIDE_DIPS;
        const auto censorShapeSideDIPs =
            std::min(DownscaleFromScreenAndCanvas(
                         std::min(paddedCellSize.GetWidth(), paddedCellSize.GetHeight())),
                     markerCapDIPs);
        const wxSize censorShapeSize{ static_cast<int>(censorShapeSideDIPs),
                                      static_cast<int>(censorShapeSideDIPs) };
        for (const auto& shapePt : censorShapePts)
            {
            AddObject(std::make_unique<GraphItems::Shape>(GraphItems::GraphItemInfo{}
                                                              .Pen(wxPen{ baseFontColor })
                                                              .Brush(wxBrush{ baseFontColor })
                                                              .Scaling(GetScaling())
                                                              .DPIScaling(GetDPIScaleFactor())
                                                              .Anchoring(Anchoring::Center)
                                                              .AnchorPoint(shapePt),
                                                          m_censoredMarkerShape, censorShapeSize));
            }
        for (const auto& shapePt : eventShapePts)
            {
            AddObject(std::make_unique<GraphItems::Shape>(GraphItems::GraphItemInfo{}
                                                              .Pen(wxPen{ baseFontColor })
                                                              .Brush(wxBrush{ baseFontColor })
                                                              .Scaling(GetScaling())
                                                              .DPIScaling(GetDPIScaleFactor())
                                                              .Anchoring(Anchoring::Center)
                                                              .AnchorPoint(shapePt),
                                                          m_eventMarkerShape, censorShapeSize));
            }
        // drawn as an outline, so that a circle reads as the hollow counterpart of the event dot
        for (const auto& shapePt : survivedShapePts)
            {
            AddObject(std::make_unique<GraphItems::Shape>(GraphItems::GraphItemInfo{}
                                                              .Pen(wxPen{ baseFontColor, 2 })
                                                              .Brush(*wxTRANSPARENT_BRUSH)
                                                              .Scaling(GetScaling())
                                                              .DPIScaling(GetDPIScaleFactor())
                                                              .Anchoring(Anchoring::Center)
                                                              .AnchorPoint(shapePt),
                                                          m_survivedMarkerShape, censorShapeSize));
            }
        }

    //----------------------------------------------------------------
    std::unique_ptr<GraphItems::Label> WilmarthBridgePlot::CreateLegend(
        const LegendOptions& options)
        {
        const bool showCensored =
            m_showCensoredMarkers &&
            std::ranges::any_of(m_observations, [](const auto& obs) { return obs.m_censored; });
        const bool showEvent = IsDrawingEventMarkers();
        const bool showSurvived = IsDrawingSurvivedMarkers();
        const bool showIntermediateEvents = !m_intermediateEventColumnNames.empty();

        if (!showCensored && !showEvent && !showSurvived && !showIntermediateEvents)
            {
            return nullptr;
            }

        SetLegendInfo(options);

        wxString legendText;
        for (size_t i = 0; i < m_intermediateEventColumnNames.size(); ++i)
            {
            legendText +=
                ((i < m_intermediateEventLabels.size() && !m_intermediateEventLabels[i].empty()) ?
                     m_intermediateEventLabels[i] :
                     m_intermediateEventColumnNames[i]) +
                L"\n";
            }
        if (showEvent)
            {
            legendText += m_eventLabel + L"\n";
            }
        if (showCensored)
            {
            legendText += m_censoredLabel + L"\n";
            }
        if (showSurvived)
            {
            legendText += m_survivedLabel + L"\n";
            }

        // Beneath the graph, the legend's row is fit to its content, so the default label
        // font reads at the same size as the cells. Off to the side, the legend is scaled
        // to the canvas while the cells are shrunk to fit their columns, so start from the
        // smaller axis font there to keep the two closer in size.
        const bool besideGraph =
            (options.GetPlacementHint() == LegendCanvasPlacementHint::LeftOfGraph ||
             options.GetPlacementHint() == LegendCanvasPlacementHint::RightOfGraph);

        auto legend =
            std::make_unique<GraphItems::Label>(GraphItems::GraphItemInfo{ legendText.Trim() }
                                                    .DPIScaling(GetDPIScaleFactor())
                                                    .Anchoring(Anchoring::TopLeftCorner)
                                                    .LabelAlignment(TextAlignment::FlushLeft)
                                                    .FontColor(GetLeftYAxis().GetFontColor()));
        if (besideGraph)
            {
            legend->GetFont() = GetLeftYAxis().GetFont();
            }

        for (size_t i = 0; i < m_intermediateEventColumnNames.size(); ++i)
            {
            const wxColour stageColor = GetStageColor(i + 1);
            legend->GetLegendIcons().emplace_back(Icons::IconShape::Square, stageColor, stageColor);
            }
        if (showEvent)
            {
            legend->GetLegendIcons().emplace_back(m_eventMarkerShape, GetLeftYAxis().GetFontColor(),
                                                  GetLeftYAxis().GetFontColor());
            }
        if (showCensored)
            {
            legend->GetLegendIcons().emplace_back(m_censoredMarkerShape,
                                                  GetLeftYAxis().GetFontColor(),
                                                  GetLeftYAxis().GetFontColor());
            }
        if (showSurvived)
            {
            legend->GetLegendIcons().emplace_back(m_survivedMarkerShape,
                                                  wxPen{ GetLeftYAxis().GetFontColor(), 2 },
                                                  *wxTRANSPARENT_BRUSH);
            }

        AdjustLegendSettings(*legend, options.GetPlacementHint());
        return legend;
        }

    //----------------------------------------------------------------
    void WilmarthBridgePlot::SetAutoAccessibilityAttributes()
        {
        wxString label{ _(L"A Wilmarth bridge plot") };
        AddAccessibilityAttribute(label, GetTitle().GetText(), L": ");
        AddAccessibilityAttribute(label, GetSubtitle().GetText(), L", ");
        AddAccessibilityAttribute(label, GetCaption().GetText(), L". ");

        if (!m_observations.empty() && !m_periods.empty())
            {
            const size_t survivingCount = AtRiskCount(m_periods.back());
            label += L". ";
            label += wxString::Format(
                /* TRANSLATORS: Wilmarth bridge plot accessibility summary.
                   1st %zu is the observation count, 1st %s and 2nd %s are the first and
                   last period, 2nd %zu is how many observations reached the last period. */
                _(L"%zu observations from %s to %s, %zu still active at the final period"),
                m_observations.size(), FormatPeriod(m_periods.front()),
                FormatPeriod(m_periods.back()), survivingCount);
            }

        if (!label.ends_with(L"."))
            {
            label += L".";
            }
        GetAutoAccessibilityAttributes() = wxSVGAttributes{}.Role(_DT(L"img")).AriaLabel(label);
        }
    } // namespace Wisteria::Graphs
