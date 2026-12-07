///////////////////////////////////////////////////////////////////////////////
// Name:        curriculummaptests.cpp
// Purpose:     Tests for CurriculumMap level parsing, ordering, gaps, and layout output
// Author:      Blake Madden
// Copyright:   (c) 2026 Blake Madden
// License:     3-Clause BSD license
///////////////////////////////////////////////////////////////////////////////

#include "../../src/data/pivot.h"
#include "../../src/graphs/curriculummap.h"
#include "../../src/reporting/reportbuilder.h"
#include "graphrenderharness.h"
#include <catch2/catch_test_macros.hpp>
#include <cmath>
#include <limits>
#include <memory>
#include <optional>
#include <stdexcept>
#include <vector>
#include <wx/file.h>
#include <wx/filename.h>

using namespace Wisteria;
using namespace Wisteria::Data;
using namespace Wisteria::Graphs;
using namespace wisteria_render_tests;

namespace
    {
    // string tables shared by the test datasets (an empty label is missing data)
    const ColumnWithStringTable::StringTableType COURSES{
        { 0, L"ENG 101" }, { 1, L"ENG 201" }, { 2, L"CAP 490" }, { 9, L"" }
    };
    const ColumnWithStringTable::StringTableType OUTCOMES{
        { 0, L"PLO 1" }, { 1, L"PLO 2" }, { 2, L"PLO 10" }, { 9, L"" }
    };
    const ColumnWithStringTable::StringTableType LEVELS{
        { 0, L"I" },        { 1, L"R" }, { 2, L"M" },   { 3, L"R/A" }, { 4, L"m" },
        { 5, L"Mastered" }, { 6, L"I/Q" }, { 7, L"A" }, { 9, L"" }
    };
    const ColumnWithStringTable::StringTableType YES_NO{
        { 0, L"N" }, { 1, L"Y" }, { 2, L"yes" }, { 9, L"" }
    };
    const ColumnWithStringTable::StringTableType YEARS{
        { 0, L"Year 1" }, { 1, L"Year 2" }, { 2, L"Year 4" }, { 9, L"" }
    };
    const ColumnWithStringTable::StringTableType DOMAINS{ { 0, L"Program" },
                                                          { 1, L"Gen Ed" },
                                                          { 9, L"" } };

    // course codes: 0 ENG 101, 1 ENG 201, 2 CAP 490
    // outcome codes: 0 PLO 1, 1 PLO 2, 2 PLO 10
    // level codes: 0 I, 1 R, 2 M, 3 R/A, 4 m, 5 Mastered, 6 I/Q, 7 A
    // yes/no codes: 0 N, 1 Y, 2 yes
    // year codes: 0 Year 1, 1 Year 2, 2 Year 4
    // domain codes: 0 Program, 1 Gen Ed
    // 9 is missing in all of them
    struct MapRow
        {
        GroupIdType m_course{ 0 };
        GroupIdType m_outcome{ 0 };
        GroupIdType m_level{ 0 };
        GroupIdType m_assessed{ 0 };
        GroupIdType m_year{ 0 };
        GroupIdType m_domain{ 0 };
        double m_numericLevel{ std::numeric_limits<double>::quiet_NaN() };
        double m_numericAssessed{ 0 };
        };

    // columns: course, outcome, level, assessed, year, domain (categorical),
    // and num_level, num_assessed (continuous)
    [[nodiscard]]
    std::shared_ptr<Dataset> MakeMapDataset(const std::vector<MapRow>& rows)
        {
        auto dataset = std::make_shared<Dataset>();
        dataset->AddContinuousColumn(L"num_level");
        dataset->AddContinuousColumn(L"num_assessed");
        dataset->AddCategoricalColumn(L"course", COURSES);
        dataset->AddCategoricalColumn(L"outcome", OUTCOMES);
        dataset->AddCategoricalColumn(L"level", LEVELS);
        dataset->AddCategoricalColumn(L"assessed", YES_NO);
        dataset->AddCategoricalColumn(L"year", YEARS);
        dataset->AddCategoricalColumn(L"domain", DOMAINS);
        for (const auto& row : rows)
            {
            dataset->AddRow(RowInfo()
                                .Continuous({ row.m_numericLevel, row.m_numericAssessed })
                                .Categoricals({ row.m_course, row.m_outcome, row.m_level,
                                                row.m_assessed, row.m_year, row.m_domain }));
            }
        return dataset;
        }

    // The outcomes appear as PLO 1, PLO 2, PLO 10 (not alphabetical).
    // ENG 101: PLO 1 I, PLO 2 I
    // ENG 201: PLO 1 R/A (assessed), PLO 10 R
    // CAP 490: PLO 1 M (assessed in the assessed column), PLO 2 m
    [[nodiscard]]
    std::vector<MapRow> SampleRows()
        {
        return {
            { 0, 0, 0, 0, 0, 1, 1, 0 }, // ENG 101 x PLO 1: I
            { 0, 1, 0, 0, 0, 0, 1, 0 }, // ENG 101 x PLO 2: I
            { 1, 0, 3, 0, 1, 1, 2, 1 }, // ENG 201 x PLO 1: R/A
            { 1, 2, 1, 0, 1, 0, 2, 0 }, // ENG 201 x PLO 10: R
            { 2, 0, 2, 1, 2, 1, 3, 1 }, // CAP 490 x PLO 1: M, assessed
            { 2, 1, 4, 0, 2, 0, 3, 0 }  // CAP 490 x PLO 2: m
        };
        }

    [[nodiscard]]
    std::shared_ptr<CurriculumMap>
    BuildChart(Canvas* canvas, const std::shared_ptr<Dataset>& dataset,
               const std::optional<wxString>& assessedColumn = std::nullopt,
               const std::optional<wxString>& courseGroupColumn = std::nullopt,
               const std::optional<wxString>& outcomeGroupColumn = std::nullopt)
        {
        auto chart = std::make_shared<CurriculumMap>(canvas);
        chart->SetData(dataset, L"course", L"outcome", L"level", assessedColumn,
                       courseGroupColumn, outcomeGroupColumn);
        return chart;
        }

    // the objects added beyond the map's own (from the base graph's layout),
    // measured from a one-cell map without a summary row:
    // a cell, its code, a row label, and a column label
    [[nodiscard]]
    size_t BaseObjectCount()
        {
        auto* canvas = MakeCanvas();
        auto chart = BuildChart(canvas, MakeMapDataset({ { 0, 0, 0, 0, 0, 0 } }));
        chart->ShowOutcomeSummary(false);
        LayOutOffscreen(canvas, chart);
        return chart->GetObjectCount() - 4;
        }
    } // namespace

TEST_CASE("CurriculumMap reads levels in order of appearance", "[curriculummap]")
    {
    auto* canvas = MakeCanvas();
    auto chart = BuildChart(canvas, MakeMapDataset(SampleRows()));

    REQUIRE(chart->GetCourseCount() == 3);
    CHECK(chart->GetCourseLabel(0) == L"ENG 101");
    CHECK(chart->GetCourseLabel(1) == L"ENG 201");
    CHECK(chart->GetCourseLabel(2) == L"CAP 490");

    // the order that they appear in, not alphabetical
    REQUIRE(chart->GetOutcomeCount() == 3);
    CHECK(chart->GetOutcomeLabel(0) == L"PLO 1");
    CHECK(chart->GetOutcomeLabel(1) == L"PLO 2");
    CHECK(chart->GetOutcomeLabel(2) == L"PLO 10");

    // ENG 101
    CHECK(chart->GetCellLevel(0, 0) == 0);
    CHECK(chart->GetCellLevel(0, 1) == 0);
    CHECK_FALSE(chart->GetCellLevel(0, 2).has_value());
    // ENG 201, where "R/A" is reinforced and assessed
    CHECK(chart->GetCellLevel(1, 0) == 1);
    CHECK(chart->IsCellAssessed(1, 0));
    CHECK_FALSE(chart->GetCellLevel(1, 1).has_value());
    CHECK(chart->GetCellLevel(1, 2) == 1);
    CHECK_FALSE(chart->IsCellAssessed(1, 2));
    // CAP 490, where "m" matches "M" ignoring case
    CHECK(chart->GetCellLevel(2, 0) == 2);
    CHECK(chart->GetCellLevel(2, 1) == 2);
    // without the assessed column, only "R/A" is assessed
    CHECK_FALSE(chart->IsCellAssessed(2, 0));

    CHECK(chart->GetCourseOutcomeCount(0) == 2);
    CHECK(chart->GetCourseOutcomeCount(1) == 2);
    CHECK(chart->GetCourseOutcomeCount(2) == 2);

    // out of range
    CHECK_FALSE(chart->GetCellLevel(99, 0).has_value());
    CHECK_FALSE(chart->IsCellAssessed(0, 99));
    CHECK(chart->GetCourseLabel(99).empty());
    CHECK(chart->GetCourseOutcomeCount(99) == 0);
    }

TEST_CASE("CurriculumMap flags gaps", "[curriculummap]")
    {
    auto* canvas = MakeCanvas();

    SECTION("with assessment data")
        {
        auto chart = BuildChart(canvas, MakeMapDataset(SampleRows()));
        REQUIRE(chart->HasAssessmentData());

        CHECK(chart->GetHighestLevel(0) == 2);
        CHECK(chart->GetHighestLevel(1) == 2);
        CHECK(chart->GetHighestLevel(2) == 1);

        // PLO 1 is mastered and assessed
        CHECK(chart->IsOutcomeMastered(0));
        CHECK(chart->IsOutcomeAssessed(0));
        CHECK_FALSE(chart->IsOutcomeGap(0));
        // PLO 2 is mastered, but never assessed
        CHECK(chart->IsOutcomeMastered(1));
        CHECK_FALSE(chart->IsOutcomeAssessed(1));
        CHECK(chart->IsOutcomeGap(1));
        // PLO 10 is never mastered
        CHECK_FALSE(chart->IsOutcomeMastered(2));
        CHECK(chart->IsOutcomeGap(2));
        }

    SECTION("without assessment data, unassessed outcomes are not gaps")
        {
        auto rows = SampleRows();
        rows[2].m_level = 1; // "R" instead of "R/A"
        auto chart = BuildChart(canvas, MakeMapDataset(rows));
        REQUIRE_FALSE(chart->HasAssessmentData());

        CHECK_FALSE(chart->IsOutcomeGap(0));
        CHECK_FALSE(chart->IsOutcomeGap(1));
        CHECK(chart->IsOutcomeGap(2));
        }
    }

TEST_CASE("CurriculumMap reads an assessed column", "[curriculummap]")
    {
    auto* canvas = MakeCanvas();

    SECTION("categorical")
        {
        auto rows = SampleRows();
        rows[1].m_assessed = 2; // "yes"
        auto chart = BuildChart(canvas, MakeMapDataset(rows), L"assessed");

        CHECK(chart->IsCellAssessed(2, 0)); // "Y"
        CHECK(chart->IsCellAssessed(0, 1)); // "yes"
        CHECK(chart->IsCellAssessed(1, 0)); // "R/A", with "N" in the assessed column
        CHECK_FALSE(chart->IsCellAssessed(0, 0));
        CHECK(chart->IsOutcomeAssessed(1));
        }

    SECTION("continuous")
        {
        auto chart = BuildChart(canvas, MakeMapDataset(SampleRows()), L"num_assessed");

        CHECK(chart->IsCellAssessed(1, 0));
        CHECK(chart->IsCellAssessed(2, 0));
        CHECK_FALSE(chart->IsCellAssessed(0, 0));
        CHECK_FALSE(chart->IsCellAssessed(1, 2));
        }

    SECTION("the assessed code in the assessed column")
        {
        auto rows = SampleRows();
        rows[0].m_assessed = 9;
        auto dataset = MakeMapDataset(rows);
        auto chart = std::make_shared<CurriculumMap>(canvas);
        chart->SetAssessedCode(L"N");
        chart->SetData(dataset, L"course", L"outcome", L"level", L"assessed");

        // "N" is now the assessed code, so the rows with "N" are assessed
        CHECK(chart->IsCellAssessed(0, 1));
        // missing is not assessed
        CHECK_FALSE(chart->IsCellAssessed(0, 0));
        }
    }

TEST_CASE("CurriculumMap matches level names and skips unknown codes", "[curriculummap]")
    {
    wxLogNull noLog;
    auto* canvas = MakeCanvas();
    auto chart = BuildChart(canvas, MakeMapDataset({ { 0, 0, 5, 0, 0, 0 },     // Mastered
                                                     { 0, 1, 6, 0, 0, 0 },     // I/Q
                                                     { 0, 2, 7, 0, 0, 0 } })); // A

    CHECK(chart->GetCellLevel(0, 0) == 2);
    // the unknown "Q" is skipped
    CHECK(chart->GetCellLevel(0, 1) == 0);
    // assessed, but at no level
    CHECK_FALSE(chart->GetCellLevel(0, 2).has_value());
    CHECK(chart->IsCellAssessed(0, 2));
    CHECK(chart->GetCourseOutcomeCount(0) == 2);
    }

TEST_CASE("CurriculumMap keeps the highest level of repeated pairs", "[curriculummap]")
    {
    auto* canvas = MakeCanvas();
    auto chart = BuildChart(canvas, MakeMapDataset({ { 0, 0, 2, 0, 0, 0 },     // M
                                                     { 0, 0, 3, 0, 0, 0 },     // R/A
                                                     { 0, 0, 0, 0, 0, 0 } })); // I

    REQUIRE(chart->GetCourseCount() == 1);
    REQUIRE(chart->GetOutcomeCount() == 1);
    CHECK(chart->GetCellLevel(0, 0) == 2);
    CHECK(chart->IsCellAssessed(0, 0));
    }

TEST_CASE("CurriculumMap handles missing data", "[curriculummap]")
    {
    auto* canvas = MakeCanvas();
    auto chart = BuildChart(canvas, MakeMapDataset({ { 0, 0, 0, 0, 0, 0 },
                                                     { 9, 1, 1, 0, 0, 0 },     // no course
                                                     { 1, 9, 1, 0, 0, 0 },     // no outcome
                                                     { 1, 0, 9, 0, 0, 0 } })); // no level

    // the rows missing a course or outcome are skipped,
    // but their other values are still shown
    REQUIRE(chart->GetCourseCount() == 2);
    CHECK(chart->GetCourseLabel(1) == L"ENG 201");
    REQUIRE(chart->GetOutcomeCount() == 2);
    CHECK(chart->GetOutcomeLabel(1) == L"PLO 2");

    // a pair with no level is empty
    CHECK_FALSE(chart->GetCellLevel(1, 0).has_value());
    CHECK_FALSE(chart->GetCellLevel(0, 1).has_value());
    CHECK(chart->GetCourseOutcomeCount(1) == 0);
    }

TEST_CASE("CurriculumMap groups in order of appearance", "[curriculummap]")
    {
    auto rows = SampleRows();
    // ENG 101 is also offered in Year 4, which comes after Year 2
    rows.push_back({ 0, 2, 2, 0, 2, 0 });

    auto* canvas = MakeCanvas();
    auto chart = BuildChart(canvas, MakeMapDataset(rows), std::nullopt, L"year", L"domain");

    // the same course in two groups is two rows
    REQUIRE(chart->GetCourseCount() == 4);
    CHECK(chart->GetCourseLabel(0) == L"ENG 101");
    CHECK(chart->GetCourseGroupLabel(0) == L"Year 1");
    CHECK(chart->GetCourseLabel(1) == L"ENG 201");
    CHECK(chart->GetCourseGroupLabel(1) == L"Year 2");
    CHECK(chart->GetCourseLabel(2) == L"CAP 490");
    CHECK(chart->GetCourseGroupLabel(2) == L"Year 4");
    CHECK(chart->GetCourseLabel(3) == L"ENG 101");
    CHECK(chart->GetCourseGroupLabel(3) == L"Year 4");
    CHECK(chart->GetCellLevel(3, 2) == 2);
    CHECK_FALSE(chart->GetCellLevel(0, 2).has_value());

    // Gen Ed appears first, then Program
    REQUIRE(chart->GetOutcomeCount() == 3);
    CHECK(chart->GetOutcomeLabel(0) == L"PLO 1");
    CHECK(chart->GetOutcomeGroupLabel(0) == L"Gen Ed");
    CHECK(chart->GetOutcomeLabel(1) == L"PLO 2");
    CHECK(chart->GetOutcomeGroupLabel(1) == L"Program");
    CHECK(chart->GetOutcomeLabel(2) == L"PLO 10");
    CHECK(chart->GetOutcomeGroupLabel(2) == L"Program");
    }

TEST_CASE("CurriculumMap custom levels", "[curriculummap]")
    {
    auto* canvas = MakeCanvas();

    SECTION("continuous levels")
        {
        auto chart = std::make_shared<CurriculumMap>(canvas);
        chart->SetLevels({ { L"1", L"Introduced", wxColour{} },
                           { L"2", L"Developed", wxColour{} },
                           { L"3", L"Mastered", wxColour{} } });
        chart->SetData(MakeMapDataset(SampleRows()), L"course", L"outcome", L"num_level");

        CHECK(chart->GetCellLevel(0, 0) == 0);
        CHECK(chart->GetCellLevel(1, 2) == 1);
        CHECK(chart->GetCellLevel(2, 1) == 2);
        // the missing colors are filled in
        for (const auto& level : chart->GetLevels())
            {
            CHECK(level.m_color.IsOk());
            }
        CHECK(chart->GetLevels().front().m_color != chart->GetLevels().back().m_color);
        }

    SECTION("changing the levels rereads the data")
        {
        wxLogNull noLog;
        auto chart = BuildChart(canvas, MakeMapDataset(SampleRows()));
        CHECK(chart->GetCellLevel(0, 0) == 0);
        chart->SetLevels({ { L"X", L"Something else", wxColour{} } });
        CHECK_FALSE(chart->GetCellLevel(0, 0).has_value());
        CHECK_FALSE(chart->IsOutcomeMastered(0));
        }

    SECTION("empty levels are the defaults")
        {
        auto chart = BuildChart(canvas, MakeMapDataset(SampleRows()));
        chart->SetLevels({});
        REQUIRE(chart->GetLevels().size() == CurriculumMap::GetDefaultLevels().size());
        CHECK(chart->GetLevels()[0].m_code == L"I");
        CHECK(chart->GetCellLevel(2, 0) == 2);
        }
    }

TEST_CASE("CurriculumMap reads a wide map pivoted longer", "[curriculummap]")
    {
    // one row per course, one column per outcome, with numeric levels (NaN is not addressed)
    const double NO_LEVEL{ std::numeric_limits<double>::quiet_NaN() };
    auto wideData = std::make_shared<Dataset>();
    wideData->AddCategoricalColumn(L"course", COURSES);
    wideData->AddContinuousColumn(L"PLO 1");
    wideData->AddContinuousColumn(L"PLO 2");
    wideData->AddContinuousColumn(L"PLO 10");
    wideData->AddRow(RowInfo().Categoricals({ 0 }).Continuous({ 1, 1, NO_LEVEL }));
    wideData->AddRow(RowInfo().Categoricals({ 1 }).Continuous({ 2, NO_LEVEL, 2 }));
    wideData->AddRow(RowInfo().Categoricals({ 2 }).Continuous({ 3, 3, NO_LEVEL }));

    const auto longData = Pivot::PivotLonger(wideData, { L"course" },
                                             { L"PLO 1", L"PLO 2", L"PLO 10" }, { L"outcome" },
                                             L"level");

    auto* canvas = MakeCanvas();
    auto chart = std::make_shared<CurriculumMap>(canvas);
    chart->SetLevels({ { L"1", L"Introduced", wxColour{} },
                       { L"2", L"Reinforced", wxColour{} },
                       { L"3", L"Mastered", wxColour{} } });
    chart->SetData(longData, L"course", L"outcome", L"level");

    REQUIRE(chart->GetCourseCount() == 3);
    REQUIRE(chart->GetOutcomeCount() == 3);
    // the same cells as the long sample
    for (size_t course = 0; course < chart->GetCourseCount(); ++course)
        {
        for (size_t outcome = 0; outcome < chart->GetOutcomeCount(); ++outcome)
            {
            const auto wideLevel = wideData->GetContinuousColumn(chart->GetOutcomeLabel(outcome))
                                       ->GetValue(course);
            INFO(chart->GetCourseLabel(course).utf8_string()
                 << " x " << chart->GetOutcomeLabel(outcome).utf8_string());
            if (std::isfinite(wideLevel))
                {
                CHECK(chart->GetCellLevel(course, outcome) ==
                      static_cast<size_t>(wideLevel) - 1);
                }
            else
                {
                CHECK_FALSE(chart->GetCellLevel(course, outcome).has_value());
                }
            }
        }
    }

TEST_CASE("CurriculumMap reads a wide letter-coded map pivoted longer", "[curriculummap]")
    {
    // one row per course, one column per outcome, each column with its own string table
    // (an empty label is not addressed)
    auto wideData = std::make_shared<Dataset>();
    wideData->AddCategoricalColumn(L"course", COURSES);
    wideData->AddCategoricalColumn(L"PLO 1", { { 0, L"I" }, { 1, L"R/A" }, { 2, L"M/A" } });
    wideData->AddCategoricalColumn(L"PLO 2", { { 0, L"" }, { 1, L"I" }, { 2, L"M" } });
    wideData->AddRow(RowInfo().Categoricals({ 0, 0, 1 }));
    wideData->AddRow(RowInfo().Categoricals({ 1, 1, 0 }));
    wideData->AddRow(RowInfo().Categoricals({ 2, 2, 2 }));

    const auto longData = Pivot::PivotLonger(wideData, { L"course" }, { L"PLO 1", L"PLO 2" },
                                             { L"outcome" }, L"level");

    auto* canvas = MakeCanvas();
    auto chart = std::make_shared<CurriculumMap>(canvas);
    chart->SetData(longData, L"course", L"outcome", L"level");

    REQUIRE(chart->GetCourseCount() == 3);
    REQUIRE(chart->GetOutcomeCount() == 2);
    // ENG 101: PLO 1 I, PLO 2 I
    CHECK(chart->GetCellLevel(0, 0) == 0);
    CHECK(chart->GetCellLevel(0, 1) == 0);
    CHECK_FALSE(chart->IsCellAssessed(0, 0));
    // ENG 201: PLO 1 R/A, PLO 2 not addressed
    CHECK(chart->GetCellLevel(1, 0) == 1);
    CHECK(chart->IsCellAssessed(1, 0));
    CHECK_FALSE(chart->GetCellLevel(1, 1).has_value());
    // CAP 490: PLO 1 M/A, PLO 2 M
    CHECK(chart->GetCellLevel(2, 0) == 2);
    CHECK(chart->IsCellAssessed(2, 0));
    CHECK(chart->GetCellLevel(2, 1) == 2);
    CHECK_FALSE(chart->IsCellAssessed(2, 1));

    CHECK(chart->IsOutcomeMastered(0));
    CHECK(chart->IsOutcomeAssessed(0));
    CHECK(chart->IsOutcomeMastered(1));
    CHECK_FALSE(chart->IsOutcomeAssessed(1));
    }

TEST_CASE("CurriculumMap throws on unknown columns", "[curriculummap]")
    {
    auto* canvas = MakeCanvas();
    auto chart = std::make_shared<CurriculumMap>(canvas);
    auto dataset = MakeMapDataset(SampleRows());
    CHECK_THROWS_AS(chart->SetData(dataset, L"nope", L"outcome", L"level"), std::runtime_error);
    CHECK_THROWS_AS(chart->SetData(dataset, L"course", L"nope", L"level"), std::runtime_error);
    CHECK_THROWS_AS(chart->SetData(dataset, L"course", L"outcome", L"nope"), std::runtime_error);
    CHECK_THROWS_AS(chart->SetData(dataset, L"course", L"outcome", L"level", L"nope"),
                    std::runtime_error);
    CHECK_THROWS_AS(
        chart->SetData(dataset, L"course", L"outcome", L"level", std::nullopt, L"nope"),
        std::runtime_error);
    CHECK_THROWS_AS(chart->SetData(dataset, L"course", L"outcome", L"level", std::nullopt,
                                   std::nullopt, L"nope"),
                    std::runtime_error);
    // courses and groups must be categorical
    CHECK_THROWS_AS(chart->SetData(dataset, L"num_level", L"outcome", L"level"),
                    std::runtime_error);
    CHECK_THROWS_AS(
        chart->SetData(dataset, L"course", L"outcome", L"level", std::nullopt, L"num_level"),
        std::runtime_error);
    }

TEST_CASE("CurriculumMap legend", "[curriculummap]")
    {
    auto* canvas = MakeCanvas();

    SECTION("levels, not addressed, assessed, and gaps")
        {
        auto chart = BuildChart(canvas, MakeMapDataset(SampleRows()));
        const auto legend = chart->CreateLegend(LegendOptions{}.IncludeHeader(true));
        REQUIRE(legend != nullptr);
        CHECK(legend->GetLegendIcons().size() == 3 + 1 + 1 + 1);
        }

    SECTION("no gap icon without the summary row")
        {
        auto chart = BuildChart(canvas, MakeMapDataset(SampleRows()));
        chart->ShowOutcomeSummary(false);
        const auto legend = chart->CreateLegend(LegendOptions{});
        REQUIRE(legend != nullptr);
        CHECK(legend->GetLegendIcons().size() == 3 + 1 + 1);
        }

    SECTION("no data")
        {
        auto chart = std::make_shared<CurriculumMap>(canvas);
        CHECK(chart->CreateLegend(LegendOptions{}) == nullptr);
        CHECK_NOTHROW(LayOutOffscreen(canvas, chart));
        }
    }

TEST_CASE("CurriculumMap layout is deterministic and complete", "[curriculummap][render]")
    {
    const size_t baseObjects{ BaseObjectCount() };

    SECTION("without the summary row")
        {
        auto* canvas = MakeCanvas();
        auto chart = BuildChart(canvas, MakeMapDataset(SampleRows()));
        chart->ShowOutcomeSummary(false);
        LayOutOffscreen(canvas, chart);
        const size_t firstPass{ chart->GetObjectCount() };
        LayOutOffscreen(canvas, chart);
        CHECK(chart->GetObjectCount() == firstPass);

        // 9 cells, 6 codes, 3 row labels, 3 column labels, 1 assessment marker
        CHECK(firstPass == baseObjects + 9 + 6 + 3 + 3 + 1);
        }

    SECTION("with the summary row")
        {
        auto* canvas = MakeCanvas();
        auto chart = BuildChart(canvas, MakeMapDataset(SampleRows()));
        LayOutOffscreen(canvas, chart);
        const size_t firstPass{ chart->GetObjectCount() };
        LayOutOffscreen(canvas, chart);
        CHECK(chart->GetObjectCount() == firstPass);

        // the above, plus 3 summary cells, 3 summary codes, the summary row's label,
        // and the outlines of the 2 gaps (PLO 2 and PLO 10)
        CHECK(firstPass == baseObjects + 9 + 6 + 3 + 3 + 1 + 3 + 3 + 1 + 2);
        }

    SECTION("with course totals")
        {
        auto* canvas = MakeCanvas();
        auto chart = BuildChart(canvas, MakeMapDataset(SampleRows()));
        chart->ShowCourseTotals(true);
        LayOutOffscreen(canvas, chart);

        // the above, plus the totals column's label and 3 totals
        CHECK(chart->GetObjectCount() == baseObjects + 9 + 6 + 3 + 3 + 1 + 3 + 3 + 1 + 2 + 1 + 3);
        }

    SECTION("grouped")
        {
        auto* canvas = MakeCanvas();
        auto chart =
            BuildChart(canvas, MakeMapDataset(SampleRows()), std::nullopt, L"year", L"domain");
        chart->ShowOutcomeSummary(false);
        LayOutOffscreen(canvas, chart);

        // 9 cells, 6 codes, 3 row labels, 3 column labels, 1 assessment marker,
        // 3 row groups (3 labels, 3 brackets, 2 separators),
        // and 2 column groups (2 labels, 2 brackets, 1 separator)
        CHECK(chart->GetObjectCount() ==
              baseObjects + 9 + 6 + 3 + 3 + 1 + (3 + 3 + 2) + (2 + 2 + 1));
        }
    }

TEST_CASE("CurriculumMap from a report configuration", "[curriculummap][reportbuilder]")
    {
    wxLogNull noLog;
    const wxString tempDir{ wxFileName::GetTempDir() + wxFileName::GetPathSeparator() };
    const wxString csvPath{ tempDir + L"wisteria-curriculum-map-test.csv" };
    const wxString configPath{ tempDir + L"wisteria-curriculum-map-test.json" };

        {
        wxFile csvFile{ csvPath, wxFile::write };
        REQUIRE(csvFile.IsOpened());
        csvFile.Write(L"Course,Outcome,Level,Year\n"
                      "ENG 101,PLO 1,1,Year 1\n"
                      "ENG 201,PLO 1,2/X,Year 2\n"
                      "ENG 201,PLO 2,2,Year 2\n"
                      "CAP 490,PLO 1,3/X,Year 4\n");
        }
        {
        wxFile configFile{ configPath, wxFile::write };
        REQUIRE(configFile.IsOpened());
        configFile.Write(LR"({
  "name": "Curriculum map test",
  "datasets": [
    {
      "name": "Program",
      "path": "wisteria-curriculum-map-test.csv",
      "categorical-columns": [
        { "name": "Course" }, { "name": "Outcome" }, { "name": "Level" }, { "name": "Year" }
      ]
    }
  ],
  "pages": [
    {
      "rows": [
        {
          "items": [
            {
              "type": "curriculum-map",
              "dataset": "Program",
              "variables": {
                "course": "Course",
                "outcome": "Outcome",
                "level": "Level",
                "course-group": "Year"
              },
              "levels": [
                { "code": "1", "label": "Introduced", "color": "#C6DBEF" },
                { "code": "2", "label": "Reinforced", "color": "#6BAED6" },
                { "code": "3", "label": "Mastered", "color": "#08519C" }
              ],
              "assessed-code": "X",
              "show-outcome-summary": false,
              "show-course-totals": true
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
    const auto* chart = dynamic_cast<const CurriculumMap*>(pages.front()->GetFixedObject(0, 0).get());
    REQUIRE(chart != nullptr);

    REQUIRE(chart->GetLevels().size() == 3);
    CHECK(chart->GetLevels()[0].m_code == L"1");
    CHECK(chart->GetLevels()[2].m_label == L"Mastered");
    CHECK(chart->GetLevels()[2].m_color == wxColour{ L"#08519C" });
    CHECK(chart->GetAssessedCode() == L"X");
    CHECK_FALSE(chart->IsShowingOutcomeSummary());
    CHECK(chart->IsShowingCourseTotals());

    // the data is read with the custom levels and assessed code
    REQUIRE(chart->GetCourseCount() == 3);
    REQUIRE(chart->GetOutcomeCount() == 2);
    CHECK(chart->GetCourseLabel(1) == L"ENG 201");
    CHECK(chart->GetCourseGroupLabel(2) == L"Year 4");
    CHECK(chart->GetCellLevel(1, 0) == std::optional<size_t>{ 1 });
    CHECK(chart->IsCellAssessed(1, 0));
    CHECK_FALSE(chart->IsCellAssessed(1, 1));
    CHECK(chart->GetCellLevel(2, 0) == std::optional<size_t>{ 2 });
    CHECK_FALSE(chart->GetCellLevel(0, 1).has_value());

    // the variables are kept for saving, and the unused ones are left out
    CHECK(chart->GetPropertyTemplate(L"dataset") == L"Program");
    CHECK(chart->GetPropertyTemplate(L"variables.course") == L"Course");
    CHECK(chart->GetPropertyTemplate(L"variables.outcome") == L"Outcome");
    CHECK(chart->GetPropertyTemplate(L"variables.level") == L"Level");
    CHECK(chart->GetPropertyTemplate(L"variables.course-group") == L"Year");
    CHECK(chart->GetPropertyTemplate(L"variables.assessed").empty());
    CHECK(chart->GetPropertyTemplate(L"variables.outcome-group").empty());
    }
