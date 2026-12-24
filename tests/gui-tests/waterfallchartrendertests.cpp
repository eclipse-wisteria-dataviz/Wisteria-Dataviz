///////////////////////////////////////////////////////////////////////////////
// Name:        waterfallchartrendertests.cpp
// Purpose:     Tests for WaterfallChart layout output
// Author:      Blake Madden
// Copyright:   (c) 2026 Blake Madden
// License:     3-Clause BSD license
///////////////////////////////////////////////////////////////////////////////

#include "../../src/graphs/waterfallchart.h"
#include "graphrenderharness.h"
#include <catch2/catch_test_macros.hpp>
#include <memory>

using namespace Wisteria;
using namespace Wisteria::Data;
using namespace Wisteria::Graphs;
using namespace wisteria_render_tests;

TEST_CASE("WaterfallChart labels bars with their signed values", "[waterfallchart][render]")
    {
    auto dataset = std::make_shared<Dataset>();
    dataset->AddContinuousColumn(L"Amount");
    dataset->AddContinuousColumn(L"IsTotal");
    dataset->AddRow(RowInfo().Id(L"Revenue").Continuous({ 500, 0 }));
    dataset->AddRow(RowInfo().Id(L"Salaries").Continuous({ -200, 0 }));
    dataset->AddRow(RowInfo().Id(L"Net Income").Continuous({ 0, 1 }));
    dataset->GetIdColumn().SetName(L"Step");

    auto* canvas = MakeCanvas();
    auto chart = std::make_shared<WaterfallChart>(canvas);
    chart->SetData(dataset, L"Step", L"Amount", L"IsTotal");

    SECTION("values are shown at the ends of the bars")
        {
        LayOutOffscreen(canvas, chart);
        REQUIRE(chart->GetBars().size() == 3);
        CHECK(chart->GetBars()[0].GetLabel().GetText() == L"500");
        CHECK(chart->GetBars()[1].GetLabel().GetText() == L"-200");
        CHECK(chart->GetBars()[2].GetLabel().GetText() == L"300");
        }
    SECTION("values can be hidden")
        {
        chart->ShowBarValues(false);
        LayOutOffscreen(canvas, chart);
        REQUIRE(chart->GetBars().size() == 3);
        for (const auto& bar : chart->GetBars())
            {
            CHECK(bar.GetLabel().GetText().empty());
            }
        }
    }
