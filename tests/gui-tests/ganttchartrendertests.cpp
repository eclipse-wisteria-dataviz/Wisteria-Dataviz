///////////////////////////////////////////////////////////////////////////////
// Name:        ganttchartrendertests.cpp
// Purpose:     Characterization tests for GanttChart layout output
// Author:      Blake Madden
// Copyright:   (c) 2026 Blake Madden
// License:     3-Clause BSD license
///////////////////////////////////////////////////////////////////////////////

// These tests lock in the observable layout output of GanttChart: scaling- (date)
// and bar-axis ranges and intervals, axis slot counts, bar count, and the number
// of render objects produced. GanttChart derives from BarChart; each task is a
// horizontal bar. The assertions are invariance based; a separate exact-value
// guard compares against a recorded baseline.

#include "../../src/graphs/ganttchart.h"
#include "../../src/reporting/reportbuilder.h"
#include "graphrenderharness.h"
#include <catch2/catch_test_macros.hpp>
#include <memory>
#include <optional>
#include <sstream>
#include <string>
#include <utility>
#include <vector>
#include <wx/datetime.h>
#include <wx/file.h>
#include <wx/filename.h>
#include <wx/stdpaths.h>
#include <wx/txtstrm.h>
#include <wx/wfstream.h>

using namespace Wisteria;
using namespace Wisteria::Data;
using namespace Wisteria::Graphs;
using namespace Wisteria::GraphItems;
using namespace wisteria_render_tests;

namespace
    {
    struct LayoutFingerprint
        {
        AxisFingerprint m_scalingAxis;
        AxisFingerprint m_barAxis;
        size_t m_barCount{ 0 };
        size_t m_objectCount{ 0 };

        [[nodiscard]]
        bool operator==(const LayoutFingerprint& that) const
            {
            return m_scalingAxis == that.m_scalingAxis && m_barAxis == that.m_barAxis &&
                   m_barCount == that.m_barCount && m_objectCount == that.m_objectCount;
            }

        [[nodiscard]]
        std::string ToString() const
            {
            std::ostringstream text;
            text << "scaling" << m_scalingAxis.ToString() << " | bar" << m_barAxis.ToString()
                 << " | bars=" << m_barCount << " objects=" << m_objectCount;
            return text.str();
            }
        };

    [[nodiscard]]
    wxDateTime On(const int day, const wxDateTime::Month month, const int year)
        {
        return wxDateTime(day, month, year);
        }

    struct ChartSpec
        {
        std::vector<wxString> m_taskNames{ L"Design", L"Build", L"Ship" };
        std::vector<wxDateTime> m_startDates{ On(1, wxDateTime::Jan, 2024),
                                              On(1, wxDateTime::Mar, 2024),
                                              On(1, wxDateTime::Jun, 2024) };
        std::vector<wxDateTime> m_endDates{ On(1, wxDateTime::Mar, 2024),
                                            On(1, wxDateTime::Jun, 2024),
                                            On(1, wxDateTime::Sep, 2024) };
        DateInterval m_interval{ DateInterval::Monthly };
        };

    [[nodiscard]]
    std::shared_ptr<GanttChart> BuildChart(Canvas* canvas, const ChartSpec& spec)
        {
        auto dataset = std::make_shared<Dataset>();
        ColumnWithStringTable::StringTableType taskLabels;
        for (size_t idx = 0; idx < spec.m_taskNames.size(); ++idx)
            {
            taskLabels.insert({ static_cast<GroupIdType>(idx), spec.m_taskNames[idx] });
            }
        dataset->AddCategoricalColumn(L"task", taskLabels);
        dataset->AddDateColumn(L"start");
        dataset->AddDateColumn(L"end");
        for (size_t idx = 0; idx < spec.m_taskNames.size(); ++idx)
            {
            dataset->AddRow(RowInfo()
                                .Categoricals({ static_cast<GroupIdType>(idx) })
                                .Dates({ spec.m_startDates[idx], spec.m_endDates[idx] })
                                .Id(wxString::Format(L"row%d", static_cast<int>(idx))));
            }

        auto chart = std::make_shared<GanttChart>(canvas);
        chart->SetData(dataset, spec.m_interval, FiscalYear::Education, L"task", L"start", L"end");
        return chart;
        }

    [[nodiscard]]
    LayoutFingerprint LayOutAndCapture(Canvas* canvas, const std::shared_ptr<GanttChart>& chart)
        {
        LayOutOffscreen(canvas, chart);

        LayoutFingerprint print;
        print.m_scalingAxis = CaptureAxis(chart->GetScalingAxis());
        print.m_barAxis = CaptureAxis(chart->GetBarAxis());
        print.m_barCount = chart->GetBars().size();
        print.m_objectCount = chart->GetObjectCount();
        return print;
        }

    [[nodiscard]]
    std::vector<std::pair<std::string, ChartSpec>> AllSpecs()
        {
        std::vector<std::pair<std::string, ChartSpec>> specs;
        specs.push_back({ "three-sequential-monthly", ChartSpec{} });
        specs.push_back(
            { "three-overlapping-weekly",
              ChartSpec{
                  .m_taskNames = { L"A", L"B", L"C" },
                  .m_startDates = { On(1, wxDateTime::Jan, 2024), On(8, wxDateTime::Jan, 2024),
                                    On(15, wxDateTime::Jan, 2024) },
                  .m_endDates = { On(21, wxDateTime::Jan, 2024), On(28, wxDateTime::Jan, 2024),
                                  On(4, wxDateTime::Feb, 2024) },
                  .m_interval = DateInterval::Weekly } });
        specs.push_back(
            { "one-task", ChartSpec{ .m_taskNames = { L"Solo" },
                                     .m_startDates = { On(1, wxDateTime::Jan, 2024) },
                                     .m_endDates = { On(1, wxDateTime::Apr, 2024) } } });
        specs.push_back(
            { "five-tasks-monthly",
              ChartSpec{
                  .m_taskNames = { L"T1", L"T2", L"T3", L"T4", L"T5" },
                  .m_startDates = { On(1, wxDateTime::Jan, 2024), On(1, wxDateTime::Feb, 2024),
                                    On(1, wxDateTime::Mar, 2024), On(1, wxDateTime::Apr, 2024),
                                    On(1, wxDateTime::May, 2024) },
                  .m_endDates = { On(15, wxDateTime::Feb, 2024), On(15, wxDateTime::Mar, 2024),
                                  On(15, wxDateTime::Apr, 2024), On(15, wxDateTime::May, 2024),
                                  On(15, wxDateTime::Jun, 2024) } } });
        return specs;
        }

    // Exact layout output recorded from the [.dump] test, keyed by spec name.
    // Update only for a deliberate, reviewed change to GanttChart layout.
    [[nodiscard]]
    LayoutFingerprint ExpectedFingerprint(const std::string& specName)
        {
        // fields: scaling axis start/end/interval/precision/reversed/points,
        //         bar axis start/end/interval/precision/reversed/points,
        //         bar count, object count
        if (specName == "three-sequential-monthly")
            {
            return LayoutFingerprint{
                { 0, 273, 1, 0, false, 274 }, { -1, 3, 1, 0, true, 5 }, 3, 13
            };
            }
        if (specName == "three-overlapping-weekly")
            {
            return LayoutFingerprint{ { 0, 35, 1, 0, false, 36 }, { -1, 3, 1, 0, true, 5 }, 3, 13 };
            }
        if (specName == "one-task")
            {
            return LayoutFingerprint{
                { 0, 120, 1, 0, false, 121 }, { -1, 1, 1, 0, true, 3 }, 1, 7
            };
            }
        if (specName == "five-tasks-monthly")
            {
            return LayoutFingerprint{
                { 0, 181, 1, 0, false, 182 }, { -1, 5, 1, 0, true, 7 }, 5, 19
            };
            }
        FAIL("no recorded baseline for spec '" << specName << "'");
        return LayoutFingerprint{};
        }
    } // namespace

TEST_CASE("GanttChart layout is deterministic and idempotent", "[ganttchart][render]")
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

TEST_CASE("GanttChart layout matches the recorded baseline", "[ganttchart][render]")
    {
    for (const auto& [name, spec] : AllSpecs())
        {
        SECTION(name)
            {
            auto* canvas = MakeCanvas();
            auto chart = BuildChart(canvas, spec);
            const auto actual = LayOutAndCapture(canvas, chart);
            const auto expected = ExpectedFingerprint(name);

            INFO("expected: " << expected.ToString());
            INFO("actual:   " << actual.ToString());
            CHECK(actual == expected);
            }
        }
    }

TEST_CASE("GanttChart builds one bar per task", "[ganttchart][render]")
    {
    for (const auto& [name, spec] : AllSpecs())
        {
        SECTION(name)
            {
            auto* canvas = MakeCanvas();
            auto chart = BuildChart(canvas, spec);
            const auto print = LayOutAndCapture(canvas, chart);

            INFO("fingerprint: " << print.ToString());
            CHECK(print.m_barCount == spec.m_taskNames.size());
            CHECK(print.m_objectCount > 0);
            CHECK_FALSE(print.m_scalingAxis.m_reversed);
            }
        }
    }

TEST_CASE("GanttChart showcases bars", "[ganttchart][render][showcase]")
    {
    constexpr uint8_t GHOST_OPACITY{ 40 };
    const std::vector<wxString> showcasedTasks{ L"Build" };

    auto* canvas = MakeCanvas();
    auto chart = BuildChart(canvas, ChartSpec{});
    chart->SetGhostOpacity(GHOST_OPACITY);

    const auto checkBars = [&chart](const bool hidesGhostedLabels)
    {
        REQUIRE(chart->GetBars().size() == 3);
        for (auto& bar : chart->GetBars())
            {
            const wxString taskName{ bar.GetAxisLabel().GetText() };
            const bool isShowcased{ taskName == L"Build" };
            INFO("task: " << taskName.ToStdString());
            CHECK(bar.GetOpacity() == (isShowcased ? wxALPHA_OPAQUE : GHOST_OPACITY));
            CHECK(bar.GetLabel().IsShown() == (isShowcased || !hidesGhostedLabels));
            for (const auto& block : bar.GetBlocks())
                {
                CHECK(block.IsGhosted() == !isShowcased);
                }
            }
    };

    SECTION("showcased before layout")
        {
        chart->ShowcaseBars(showcasedTasks, true);
        LayOutOffscreen(canvas, chart);
        checkBars(true);
        CHECK(chart->GetShowcasedLabels() == showcasedTasks);
        }
    SECTION("showcasing survives another layout")
        {
        LayOutOffscreen(canvas, chart);
        chart->ShowcaseBars(showcasedTasks, true);
        LayOutOffscreen(canvas, chart);
        checkBars(true);
        CHECK(chart->GetShowcasedLabels() == showcasedTasks);
        }
    SECTION("labels on ghosted bars can be kept")
        {
        chart->ShowcaseBars(showcasedTasks, false);
        LayOutOffscreen(canvas, chart);
        checkBars(false);
        CHECK_FALSE(chart->IsHidingGhostedLabels());
        }
    }

TEST_CASE("GanttChart ghosts nothing without showcasing", "[ganttchart][render][showcase]")
    {
    auto* canvas = MakeCanvas();
    auto chart = BuildChart(canvas, ChartSpec{});
    LayOutOffscreen(canvas, chart);

    REQUIRE(chart->GetBars().size() == 3);
    for (const auto& bar : chart->GetBars())
        {
        CHECK(bar.GetOpacity() == wxALPHA_OPAQUE);
        for (const auto& block : bar.GetBlocks())
            {
            CHECK_FALSE(block.IsGhosted());
            }
        }
    }

TEST_CASE("GanttChart labels bars with their progress", "[ganttchart][render][progress]")
    {
    auto dataset = std::make_shared<Dataset>();
    const ColumnWithStringTable::StringTableType taskLabels{
        { 0, L"Partial" }, { 1, L"Finished" }, { 2, L"Not started" }, { 3, L"Open" }
    };
    dataset->AddCategoricalColumn(L"task", taskLabels);
    dataset->AddDateColumn(L"start");
    dataset->AddDateColumn(L"end");
    dataset->AddContinuousColumn(L"completion");

    const auto addTask =
        [&dataset](const GroupIdType taskId, const wxDateTime& endDate, const double completion)
    {
        dataset->AddRow(RowInfo()
                            .Categoricals({ taskId })
                            .Dates({ On(1, wxDateTime::Jan, 2024), endDate })
                            .Continuous({ completion }));
    };
    addTask(0, On(1, wxDateTime::Mar, 2024), 50);
    addTask(1, On(1, wxDateTime::Mar, 2024), 100);
    addTask(2, On(1, wxDateTime::Mar, 2024), 0);
    addTask(3, wxInvalidDateTime, 0);

    auto* canvas = MakeCanvas();
    auto chart = std::make_shared<GanttChart>(canvas);
    chart->SetData(dataset, DateInterval::Monthly, FiscalYear::Education, L"task", L"start", L"end",
                   std::nullopt, std::nullopt, L"completion");

    SECTION("progress is shown after the bars")
        {
        LayOutOffscreen(canvas, chart);
        REQUIRE(chart->GetBars().size() == 4);
        CHECK(chart->GetBars()[0].GetLabel().GetText() == L"50% complete");
        CHECK(chart->GetBars()[1].GetLabel().GetText() == L"✓ Complete");
        CHECK(chart->GetBars()[2].GetLabel().GetText().empty());
        CHECK(chart->GetBars()[3].GetLabel().GetText().empty());
        }
    SECTION("progress can be hidden")
        {
        chart->SetBinLabelDisplay(BinLabelDisplay::NoDisplay);
        LayOutOffscreen(canvas, chart);
        REQUIRE(chart->GetBars().size() == 4);
        for (const auto& bar : chart->GetBars())
            {
            CHECK(bar.GetLabel().GetText().empty());
            }
        }
    }

TEST_CASE("GanttChart bar shapes and decals from a report configuration",
          "[ganttchart][reportbuilder]")
    {
    wxLogNull noLog;
    const wxString tempDir{ wxFileName::GetTempDir() + wxFileName::GetPathSeparator() };
    const wxString csvPath{ tempDir + L"wisteria-gantt-bars-test.csv" };
    const wxString configPath{ tempDir + L"wisteria-gantt-bars-test.json" };

    // loads a chart with the given bar properties and lays it out
    const auto loadChart = [&csvPath, &configPath](const wxString& barProperties)
    {
        {
        wxFile csvFile{ csvPath, wxFile::write };
        REQUIRE(csvFile.IsOpened());
        csvFile.Write(L"Task,Start,End\n"
                      "Design,2024-01-01,2024-03-01\n"
                      "Build,2024-03-01,2024-06-01\n"
                      "Ship,2024-06-01,2024-09-01\n");
        }
        {
        wxFile configFile{ configPath, wxFile::write };
        REQUIRE(configFile.IsOpened());
        configFile.Write(wxString{ LR"({
  "name": "Gantt bars test",
  "datasets": [
    {
      "name": "Tasks",
      "path": "wisteria-gantt-bars-test.csv",
      "date-columns": [
        { "name": "Start", "parser": "iso-date" },
        { "name": "End", "parser": "iso-date" }
      ],
      "categorical-columns": [ { "name": "Task" } ]
    }
  ],
  "pages": [
    {
      "rows": [
        {
          "items": [
            {
              "type": "gantt-chart",
              "dataset": "Tasks",
              "date-interval": "monthly",
              "variables": { "task": "Task", "start-date": "Start", "end-date": "End" },
              )" } + barProperties +
                         LR"(
            }
          ]
        }
      ]
    }
  ]
})");
        }

    ReportBuilder builder;
    const auto pages = builder.LoadConfigurationFile(configPath, wxTheApp->GetTopWindow());
    wxRemoveFile(csvPath);
    wxRemoveFile(configPath);

    REQUIRE(pages.size() == 1);
    auto chart = std::dynamic_pointer_cast<GanttChart>(pages.front()->GetFixedObject(0, 0));
    REQUIRE(chart != nullptr);
    LayOutOffscreen(pages.front(), chart);
    REQUIRE(chart->GetBars().size() == 3);
    return chart;
    };

    SECTION("shape for one task")
        {
        const auto chart =
            loadChart(LR"("bar-shapes": [ { "axis-label": "Build", "shape": "arrow" } ])");
        CHECK(chart->GetBars()[0].GetShape() == BarChart::BarShape::Rectangle);
        CHECK(chart->GetBars()[1].GetShape() == BarChart::BarShape::Arrow);
        CHECK(chart->GetBars()[2].GetShape() == BarChart::BarShape::Rectangle);
        }
    SECTION("one shape for every task")
        {
        const auto chart = loadChart(LR"("bar-shapes": "arrow")");
        for (const auto& bar : chart->GetBars())
            {
            CHECK(bar.GetShape() == BarChart::BarShape::Arrow);
            }
        }
    SECTION("decal for one task")
        {
        const auto chart = loadChart(
            LR"("decals": [ { "bar": "Build", "decal": { "text": "Behind schedule" } } ])");
        CHECK(chart->GetBars()[1].GetBlocks().at(0).GetDecal().GetText() == L"Behind schedule");
        // the other tasks keep their default decals
        for (const size_t barIndex : { size_t{ 0 }, size_t{ 2 } })
            {
            const wxString decalText{
                chart->GetBars()[barIndex].GetBlocks().at(0).GetDecal().GetText()
            };
            CHECK_FALSE(decalText.empty());
            CHECK(decalText != L"Behind schedule");
            }
        }
    }

// Best-effort human-readable dump of every fingerprint, written next to the test
// executable.
TEST_CASE("GanttChart characterization dump", "[ganttchart][render][.dump]")
    {
    const wxString outPath{ wxFileName(wxStandardPaths::Get().GetExecutablePath()).GetPath() +
                            L"/ganttchart_characterization.txt" };
    wxFileOutputStream fileStream{ outPath };
    if (!fileStream.IsOk())
        {
        WARN("could not open " << outPath.ToStdString());
        return;
        }
    wxTextOutputStream textStream{ fileStream };

    for (const auto& [name, spec] : AllSpecs())
        {
        auto* canvas = MakeCanvas();
        auto chart = BuildChart(canvas, spec);
        const auto print = LayOutAndCapture(canvas, chart);
        textStream << wxString::Format(L"%s\t%s\n", wxString::FromUTF8(name),
                                       wxString::FromUTF8(print.ToString()));
        }
    SUCCEED("wrote " << outPath.ToStdString());
    }
