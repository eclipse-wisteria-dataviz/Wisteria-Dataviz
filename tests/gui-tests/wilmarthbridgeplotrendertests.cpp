///////////////////////////////////////////////////////////////////////////////
// Name:        wilmarthbridgeplotrendertests.cpp
// Purpose:     Characterization tests for WilmarthBridgePlot layout output
// Author:      Blake Madden
// Copyright:   (c) 2026 Blake Madden
// License:     3-Clause BSD license
///////////////////////////////////////////////////////////////////////////////

// These tests lock in the observable layout output of WilmarthBridgePlot:
// bottom-X, left-Y, and right-Y axis ranges and intervals, axis slot counts,
// and the number of render objects produced. WilmarthBridgePlot derives from
// Graph2D and draws a tapering character-aligned grid whose silhouette traces a
// survival curve, optionally with at-risk / survival-percent statistics down the
// right axis. The assertions are invariance based.

#include "../../src/graphs/wilmarth_bridge_plot.h"
#include "graphrenderharness.h"
#include <catch2/catch_test_macros.hpp>
#include <limits>
#include <memory>
#include <optional>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

using namespace Wisteria;
using namespace Wisteria::Data;
using namespace Wisteria::Graphs;
using namespace Wisteria::GraphItems;
using namespace wisteria_render_tests;

namespace
    {
    struct LayoutFingerprint
        {
        AxisFingerprint m_bottomXAxis;
        AxisFingerprint m_leftYAxis;
        AxisFingerprint m_rightYAxis;
        size_t m_objectCount{ 0 };

        [[nodiscard]]
        bool operator==(const LayoutFingerprint& that) const
            {
            return m_bottomXAxis == that.m_bottomXAxis && m_leftYAxis == that.m_leftYAxis &&
                   m_rightYAxis == that.m_rightYAxis && m_objectCount == that.m_objectCount;
            }

        [[nodiscard]]
        std::string ToString() const
            {
            std::ostringstream text;
            text << "bottomX" << m_bottomXAxis.ToString() << " | leftY" << m_leftYAxis.ToString()
                 << " | rightY" << m_rightYAxis.ToString() << " | objects=" << m_objectCount;
            return text.str();
            }
        };

    struct ChartSpec
        {
        std::vector<wxString> m_labels{ L"F", L"O", L"R", L"S", L"U", L"W", L"A", L"N" };
        std::vector<double> m_entered{ 1963, 1963, 1963, 1963, 1964, 1964, 1965, 1965 };
        std::vector<double> m_faded{ 1967, 1963, 1971, 1968, 1969, 1965, 1971, 1966 };
        std::vector<int> m_status;
        WilmarthBridgePlot::SurvivalDisplay m_survivalDisplay{
            WilmarthBridgePlot::SurvivalDisplay::None
        };
        WilmarthBridgePlot::FadeEffect m_fadeEffect{ WilmarthBridgePlot::FadeEffect::None };
        wxString m_terminalRowLabel;
        };

    [[nodiscard]]
    std::shared_ptr<WilmarthBridgePlot> BuildChart(Canvas* canvas, const ChartSpec& spec)
        {
        ColumnWithStringTable::StringTableType letterTable;
        for (size_t idx = 0; idx < spec.m_labels.size(); ++idx)
            {
            letterTable.insert({ static_cast<GroupIdType>(idx), spec.m_labels[idx] });
            }

        auto dataset = std::make_shared<Dataset>();
        dataset->AddCategoricalColumn(L"letter", letterTable);
        dataset->AddContinuousColumn(L"entered");
        dataset->AddContinuousColumn(L"faded");
        const bool hasStatus{ !spec.m_status.empty() };
        if (hasStatus)
            {
            dataset->AddContinuousColumn(L"status");
            }

        for (size_t idx = 0; idx < spec.m_labels.size(); ++idx)
            {
            std::vector<double> continuous{ spec.m_entered[idx], spec.m_faded[idx] };
            if (hasStatus)
                {
                continuous.push_back(static_cast<double>(spec.m_status[idx]));
                }
            dataset->AddRow(RowInfo()
                                .Categoricals({ static_cast<GroupIdType>(idx) })
                                .Continuous(continuous)
                                .Id(wxString::Format(L"obs%d", static_cast<int>(idx))));
            }

        auto chart = std::make_shared<WilmarthBridgePlot>(canvas);
        chart->SetFadeEffect(spec.m_fadeEffect);
        chart->SetSurvivalDisplay(spec.m_survivalDisplay);
        if (!spec.m_terminalRowLabel.empty())
            {
            chart->ShowTerminalRow(spec.m_terminalRowLabel);
            }
        // censored specs have no study end, which logs a warning
        const wxLogNull noLog;
        chart->SetData(dataset, L"letter", L"faded", std::optional<wxString>{ L"entered" },
                       hasStatus ? std::optional<wxString>{ L"status" } : std::nullopt);
        return chart;
        }

    [[nodiscard]]
    LayoutFingerprint LayOutAndCapture(Canvas* canvas,
                                       const std::shared_ptr<WilmarthBridgePlot>& chart)
        {
        LayOutOffscreen(canvas, chart);

        LayoutFingerprint print;
        print.m_bottomXAxis = CaptureAxis(chart->GetBottomXAxis());
        print.m_leftYAxis = CaptureAxis(chart->GetLeftYAxis());
        print.m_rightYAxis = CaptureAxis(chart->GetRightYAxis());
        print.m_objectCount = chart->GetObjectCount();
        return print;
        }

    [[nodiscard]]
    std::vector<std::pair<std::string, ChartSpec>> AllSpecs()
        {
        std::vector<std::pair<std::string, ChartSpec>> specs;
        specs.push_back({ "letters", ChartSpec{} });
        specs.push_back(
            { "at-risk",
              ChartSpec{ .m_survivalDisplay = WilmarthBridgePlot::SurvivalDisplay::AtRiskCount } });
        specs.push_back({ "survival-percent",
                          ChartSpec{ .m_survivalDisplay =
                                         WilmarthBridgePlot::SurvivalDisplay::SurvivalPercent } });
        specs.push_back({ "with-censoring", ChartSpec{ .m_status = { 1, 1, 0, 1, 1, 0, 1, 1 } } });
        specs.push_back(
            { "faded-ink",
              ChartSpec{ .m_fadeEffect = WilmarthBridgePlot::FadeEffect::ElapsedTime } });
        specs.push_back({ "terminal-row", ChartSpec{ .m_terminalRowLabel = L"Oct 1971" } });
        return specs;
        }

    // A transplant survival trial of six patients, sorted by exit month. Every patient
    // enters at the first period. "Died" is the status (1 = died, 0 = censored), and
    // "Transplant" and "Rejection" are the months each intermediate event occurred.
    //
    //  Patient  Month  Died  Transplant  Rejection
    //  P01      2      1
    //  P02      4      0     2                       (lost to follow-up)
    //  P03      6      1     1           4
    //  P04      9      1     3           7
    //  P05      12     0     5                       (alive at the end of the study)
    //  P06      12     1     2           10          (died in the final month)
    [[nodiscard]]
    std::shared_ptr<Dataset> BuildTransplantTrialData()
        {
        constexpr double NO_VALUE{ std::numeric_limits<double>::quiet_NaN() };
        const std::vector<wxString> patients{ L"P01", L"P02", L"P03", L"P04", L"P05", L"P06" };
        const std::vector<std::vector<double>> rows{
            { 2, 1, NO_VALUE, NO_VALUE }, { 4, 0, 2, NO_VALUE }, { 6, 1, 1, 4 }, { 9, 1, 3, 7 },
            { 12, 0, 5, NO_VALUE },       { 12, 1, 2, 10 }
        };

        ColumnWithStringTable::StringTableType patientTable;
        for (size_t idx = 0; idx < patients.size(); ++idx)
            {
            patientTable.insert({ static_cast<GroupIdType>(idx), patients[idx] });
            }

        auto dataset = std::make_shared<Dataset>();
        dataset->AddCategoricalColumn(L"Patient", patientTable);
        dataset->AddContinuousColumn(L"Month");
        dataset->AddContinuousColumn(L"Died");
        dataset->AddContinuousColumn(L"Transplant");
        dataset->AddContinuousColumn(L"Rejection");
        for (size_t idx = 0; idx < rows.size(); ++idx)
            {
            dataset->AddRow(RowInfo()
                                .Categoricals({ static_cast<GroupIdType>(idx) })
                                .Continuous(rows[idx])
                                .Id(patients[idx]));
            }
        return dataset;
        }

    struct TransplantSpec
        {
        bool m_showEventMarkers{ true };
        bool m_showCensoredMarkers{ true };
        bool m_showSurvivedMarkers{ true };
        bool m_useStatus{ true };
        std::optional<std::pair<double, double>> m_periodRange{ std::make_pair(1.0, 12.0) };
        };

    [[nodiscard]]
    std::shared_ptr<WilmarthBridgePlot> BuildTransplantChart(Canvas* canvas,
                                                             const TransplantSpec& spec)
        {
        auto chart = std::make_shared<WilmarthBridgePlot>(canvas);
        chart->ShowEventMarkers(spec.m_showEventMarkers);
        chart->ShowCensoredMarkers(spec.m_showCensoredMarkers);
        chart->ShowSurvivedMarkers(spec.m_showSurvivedMarkers);
        chart->SetPeriodRange(spec.m_periodRange);
        chart->SetEventLabel(L"Died");
        chart->SetCensoredLabel(L"Lost to follow-up");
        chart->SetData(BuildTransplantTrialData(), L"Patient", L"Month", std::nullopt,
                       spec.m_useStatus ? std::optional<wxString>{ L"Died" } : std::nullopt,
                       { L"Transplant", L"Rejection" });
        return chart;
        }
    } // namespace

TEST_CASE("WilmarthBridgePlot transplant trial end-of-column markers",
          "[wilmarthbridgeplot][render]")
    {
    const auto objectCount = [](const TransplantSpec& spec)
    {
        auto* canvas = MakeCanvas();
        auto chart = BuildTransplantChart(canvas, spec);
        return LayOutAndCapture(canvas, chart).m_objectCount;
    };

    const size_t withMarkers = objectCount(TransplantSpec{});
    const size_t noMarkers = objectCount(TransplantSpec{ .m_showEventMarkers = false,
                                                         .m_showCensoredMarkers = false,
                                                         .m_showSurvivedMarkers = false });
    const size_t censorOnly =
        objectCount(TransplantSpec{ .m_showEventMarkers = false, .m_showSurvivedMarkers = false });
    const size_t survivedOnly =
        objectCount(TransplantSpec{ .m_showEventMarkers = false, .m_showCensoredMarkers = false });

    SECTION("four deaths get dots, one early censoring gets a prohibited sign, "
            "and one survivor gets a hollow circle")
        {
        CHECK(withMarkers - noMarkers == 6);
        CHECK(censorOnly - noMarkers == 1);
        // P05 is censored on the final month, so it survived the study
        CHECK(survivedOnly - noMarkers == 1);
        }

    SECTION("no event dots without a status column")
        {
        CHECK(objectCount(TransplantSpec{ .m_useStatus = false }) == noMarkers);
        }
    }

TEST_CASE("WilmarthBridgePlot transplant trial padding row and period range",
          "[wilmarthbridgeplot][render]")
    {
    SECTION("a death on the final month adds a row beneath the padding row")
        {
        auto* canvas = MakeCanvas();
        auto chart = BuildTransplantChart(canvas, TransplantSpec{});
        const auto print = LayOutAndCapture(canvas, chart);
        INFO("fingerprint: " << print.ToString());
        // months 1-12, a padding row on either side, and the extra row for P06's dot
        CHECK(print.m_leftYAxis.m_rangeStart == 0);
        CHECK(print.m_leftYAxis.m_rangeEnd == 14);
        }

    SECTION("a survivor's marker alone also adds the extra row")
        {
        auto* canvas = MakeCanvas();
        auto chart = BuildTransplantChart(canvas, TransplantSpec{ .m_showEventMarkers = false });
        const auto print = LayOutAndCapture(canvas, chart);
        INFO("fingerprint: " << print.ToString());
        CHECK(print.m_leftYAxis.m_rangeEnd == 14);
        }

    SECTION("without the extra row when event and survived markers are hidden")
        {
        auto* canvas = MakeCanvas();
        auto chart = BuildTransplantChart(
            canvas, TransplantSpec{ .m_showEventMarkers = false, .m_showSurvivedMarkers = false });
        const auto print = LayOutAndCapture(canvas, chart);
        INFO("fingerprint: " << print.ToString());
        CHECK(print.m_leftYAxis.m_rangeEnd == 13);
        }

    SECTION("a missing first period starts the range at the data's first period")
        {
        auto* canvas = MakeCanvas();
        auto chart = BuildTransplantChart(
            canvas, TransplantSpec{ .m_periodRange = std::make_pair(
                                        std::numeric_limits<double>::quiet_NaN(), 15.0) });
        const auto print = LayOutAndCapture(canvas, chart);
        INFO("fingerprint: " << print.ToString());
        // months 1-15 (the first exit or intermediate event is month 1) and a padding row
        // on either side
        CHECK(print.m_leftYAxis.m_rangeStart == 0);
        CHECK(print.m_leftYAxis.m_rangeEnd == 16);
        }

    SECTION("a longer study moves the end past the last exit")
        {
        auto* canvasA = MakeCanvas();
        auto chartA = BuildTransplantChart(canvasA, TransplantSpec{});
        const auto shortStudy = LayOutAndCapture(canvasA, chartA);

        auto* canvasB = MakeCanvas();
        auto chartB = BuildTransplantChart(
            canvasB, TransplantSpec{ .m_periodRange = std::make_pair(1.0, 15.0) });
        const auto longStudy = LayOutAndCapture(canvasB, chartB);

        INFO("short: " << shortStudy.ToString());
        INFO("long:  " << longStudy.ToString());
        // no death on month 15, so no extra row is needed beneath the padding row
        CHECK(longStudy.m_leftYAxis.m_rangeEnd == 16);
        // P05 now exits before the end of the study, so its hollow circle becomes
        // a prohibited sign
        CHECK(longStudy.m_objectCount == shortStudy.m_objectCount);
        }
    }

TEST_CASE("WilmarthBridgePlot transplant trial legend", "[wilmarthbridgeplot][render]")
    {
    SECTION("intermediate events, then the event, censoring, and survived markers")
        {
        auto* canvas = MakeCanvas();
        auto chart = BuildTransplantChart(canvas, TransplantSpec{});
        const auto legend = chart->CreateLegend(LegendOptions{});
        REQUIRE(legend != nullptr);
        CHECK(legend->GetText() ==
              L"Transplant\nRejection\nDied\nLost to follow-up\nSurvived (censored)");
        CHECK(legend->GetLegendIcons().size() == 5);
        }

    SECTION("no survived entry when no one is censored on the study end")
        {
        auto* canvas = MakeCanvas();
        auto chart = BuildTransplantChart(
            canvas, TransplantSpec{ .m_periodRange = std::make_pair(1.0, 15.0) });
        const auto legend = chart->CreateLegend(LegendOptions{});
        REQUIRE(legend != nullptr);
        CHECK(legend->GetText() == L"Transplant\nRejection\nDied\nLost to follow-up");
        }

    SECTION("custom intermediate event labels")
        {
        auto* canvas = MakeCanvas();
        auto chart = BuildTransplantChart(canvas, TransplantSpec{});
        chart->SetIntermediateEventLabels({ L"Received transplant", L"Rejection episode" });
        const auto legend = chart->CreateLegend(LegendOptions{});
        REQUIRE(legend != nullptr);
        CHECK(legend->GetText() == L"Received transplant\nRejection episode\nDied\nLost to "
                                   L"follow-up\nSurvived (censored)");
        }

    SECTION("only intermediate events without a status column")
        {
        auto* canvas = MakeCanvas();
        auto chart = BuildTransplantChart(canvas, TransplantSpec{ .m_useStatus = false });
        const auto legend = chart->CreateLegend(LegendOptions{});
        REQUIRE(legend != nullptr);
        CHECK(legend->GetText() == L"Transplant\nRejection");
        }
    }

TEST_CASE("WilmarthBridgePlot intermediate event column errors", "[wilmarthbridgeplot][render]")
    {
    auto* canvas = MakeCanvas();
    auto chart = std::make_shared<WilmarthBridgePlot>(canvas);
    CHECK_THROWS(chart->SetData(BuildTransplantTrialData(), L"Patient", L"Month", std::nullopt,
                                std::optional<wxString>{ L"Died" }, { L"NoSuchColumn" }));
    }

TEST_CASE("WilmarthBridgePlot layout is deterministic and idempotent",
          "[wilmarthbridgeplot][render]")
    {
    for (const auto& [name, spec] : AllSpecs())
        {
        SECTION(name)
            {
            auto* canvasA = MakeCanvas();
            auto chartA = BuildChart(canvasA, spec);
            const auto firstPass = LayOutAndCapture(canvasA, chartA);
            const auto secondPass = LayOutAndCapture(canvasA, chartA);

            auto* canvasB = MakeCanvas();
            auto chartB = BuildChart(canvasB, spec);
            const auto freshPass = LayOutAndCapture(canvasB, chartB);

            INFO("fingerprint: " << firstPass.ToString());
            CHECK(secondPass == firstPass);
            CHECK(freshPass == firstPass);
            }
        }
    }

TEST_CASE("WilmarthBridgePlot draws a non-reversed period axis and render objects",
          "[wilmarthbridgeplot][render]")
    {
    for (const auto& [name, spec] : AllSpecs())
        {
        SECTION(name)
            {
            auto* canvas = MakeCanvas();
            auto chart = BuildChart(canvas, spec);
            const auto print = LayOutAndCapture(canvas, chart);

            INFO("fingerprint: " << print.ToString());
            CHECK(print.m_objectCount > 0);
            CHECK_FALSE(print.m_bottomXAxis.m_reversed);
            }
        }
    }
