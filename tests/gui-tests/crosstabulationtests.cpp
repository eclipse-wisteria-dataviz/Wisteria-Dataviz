///////////////////////////////////////////////////////////////////////////////
// Name:        crosstabulationtests.cpp
// Purpose:     Tests for the cross tabulation analysis
// Author:      Blake Madden
// Copyright:   (c) 2026 Blake Madden
// License:     3-Clause BSD license
///////////////////////////////////////////////////////////////////////////////

#include "../../src/analyses/crosstabulation.h"
#include "../../src/reporting/reportbuilder.h"
#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>
#include <limits>
#include <stdexcept>
#include <utility>
#include <vector>
#include <wx/file.h>
#include <wx/filename.h>

using Catch::Matchers::WithinAbs;
using namespace Wisteria;
using namespace Wisteria::Analyses;

namespace
    {
    // high school codes: 0 Central, 1 St. Agnes, 2 West
    const Data::ColumnWithStringTable::StringTableType HIGH_SCHOOLS{
        { 0, L"Central" }, { 1, L"St. Agnes" }, { 2, L"West" }, { 9, L"" }
    };
    // college codes: 0 State U, 1 Ivy College, 2 Tech
    const Data::ColumnWithStringTable::StringTableType COLLEGES{
        { 0, L"State U" }, { 1, L"Ivy College" }, { 2, L"Tech" }, { 9, L"" }
    };

    //              Ivy College  State U  Tech | Total
    //   Central              1        2     0 |     3
    //   St. Agnes            3        0     0 |     3
    //   West                 0        1     1 |     2
    //   Total                4        3     1 |     8
    [[nodiscard]]
    Data::Dataset MakeDataset()
        {
        Data::Dataset dataset;
        dataset.AddContinuousColumn(L"year");
        dataset.AddCategoricalColumn(L"hs", HIGH_SCHOOLS);
        dataset.AddCategoricalColumn(L"college", COLLEGES);
        const std::vector<std::pair<Data::GroupIdType, Data::GroupIdType>> students{
            { 0, 0 }, { 0, 0 }, { 0, 1 }, { 1, 1 }, { 1, 1 }, { 1, 1 }, { 2, 2 }, { 2, 0 }
        };
        double year{ 2020 };
        for (const auto& [highSchool, college] : students)
            {
            dataset.AddRow(
                Data::RowInfo{}.Continuous({ year }).Categoricals({ highSchool, college }));
            year = (year == 2022) ? 2020 : year + 1;
            }
        return dataset;
        }

    [[nodiscard]]
    double GetValue(const Data::Dataset& results, const wxString& columnName, const size_t row)
        {
        const auto column = results.GetContinuousColumn(columnName);
        REQUIRE(column != results.GetContinuousColumns().cend());
        return column->GetValue(row);
        }

    [[nodiscard]]
    wxString GetRowLabel(const Data::Dataset& results, const wxString& rowColumnName,
                         const size_t row)
        {
        const auto column = results.GetCategoricalColumn(rowColumnName);
        REQUIRE(column != results.GetCategoricalColumns().cend());
        return column->GetValueAsLabel(row);
        }

    [[nodiscard]]
    std::vector<wxString> GetContinuousColumnNames(const Data::Dataset& results)
        {
        std::vector<wxString> names;
        for (const auto& column : results.GetContinuousColumns())
            {
            names.push_back(column.GetName());
            }
        return names;
        }

    [[nodiscard]]
    CrossTabulation MakeAnalysis()
        {
        CrossTabulation analysis;
        analysis.SetSourceDatasetName(L"Students");
        analysis.SetRowColumn(L"hs");
        analysis.SetColumnColumn(L"college");
        return analysis;
        }
    } // namespace

// Expected values are from R 4.x:
//
//   hs <- c(rep("Central", 3), rep("St. Agnes", 3), rep("West", 2))
//   college <- c("State U", "State U", "Ivy College",
//                rep("Ivy College", 3), "Tech", "State U")
//   t <- table(hs, college)
//   print(addmargins(t))
//   print(prop.table(t, 1) * 100) # row percentages
//   print(prop.table(t, 2) * 100) # column percentages
//   print(prop.table(t) * 100)    # total percentages
TEST_CASE("CrossTabulation: counts", "[analyses][cross-tabulation]")
    {
    const auto dataset = MakeDataset();
    const auto analysis = MakeAnalysis();

    std::vector<wxString> warnings;
    const auto results = analysis.Run(dataset, warnings);
    CHECK(warnings.empty());
    REQUIRE(results.size() == 1);
    REQUIRE(results.front().m_data != nullptr);
    CHECK(results.front().m_name == L"Cross Tabulation");
    const auto& table = *results.front().m_data;

    // the row values, then the Total row
    REQUIRE(table.GetRowCount() == 4);
    REQUIRE(table.GetCategoricalColumns().size() == 1);
    CHECK(table.GetCategoricalColumns().front().GetName() == L"hs");
    CHECK(GetRowLabel(table, L"hs", 0) == L"Central");
    CHECK(GetRowLabel(table, L"hs", 1) == L"St. Agnes");
    CHECK(GetRowLabel(table, L"hs", 2) == L"West");
    CHECK(GetRowLabel(table, L"hs", 3) == L"Total");

    // the column values (sorted), then the Total column
    CHECK(GetContinuousColumnNames(table) ==
          std::vector<wxString>{ L"Ivy College", L"State U", L"Tech", L"Total" });

    CHECK_THAT(GetValue(table, L"Ivy College", 0), WithinAbs(1, 1e-9));
    CHECK_THAT(GetValue(table, L"State U", 0), WithinAbs(2, 1e-9));
    CHECK_THAT(GetValue(table, L"Tech", 0), WithinAbs(0, 1e-9));
    CHECK_THAT(GetValue(table, L"Total", 0), WithinAbs(3, 1e-9));
    CHECK_THAT(GetValue(table, L"Ivy College", 1), WithinAbs(3, 1e-9));
    CHECK_THAT(GetValue(table, L"Total", 1), WithinAbs(3, 1e-9));
    CHECK_THAT(GetValue(table, L"State U", 2), WithinAbs(1, 1e-9));
    CHECK_THAT(GetValue(table, L"Tech", 2), WithinAbs(1, 1e-9));
    CHECK_THAT(GetValue(table, L"Total", 2), WithinAbs(2, 1e-9));

    // the Total row
    CHECK_THAT(GetValue(table, L"Ivy College", 3), WithinAbs(4, 1e-9));
    CHECK_THAT(GetValue(table, L"State U", 3), WithinAbs(3, 1e-9));
    CHECK_THAT(GetValue(table, L"Tech", 3), WithinAbs(1, 1e-9));
    CHECK_THAT(GetValue(table, L"Total", 3), WithinAbs(8, 1e-9));
    }

TEST_CASE("CrossTabulation: without totals", "[analyses][cross-tabulation]")
    {
    const auto dataset = MakeDataset();
    auto analysis = MakeAnalysis();
    analysis.m_showTotals = false;

    std::vector<wxString> warnings;
    const auto results = analysis.Run(dataset, warnings);
    const auto& table = *results.front().m_data;
    REQUIRE(table.GetRowCount() == 3);
    CHECK(GetRowLabel(table, L"hs", 2) == L"West");
    CHECK(GetContinuousColumnNames(table) ==
          std::vector<wxString>{ L"Ivy College", L"State U", L"Tech" });
    }

TEST_CASE("CrossTabulation: percentages", "[analyses][cross-tabulation]")
    {
    const auto dataset = MakeDataset();
    auto analysis = MakeAnalysis();
    std::vector<wxString> warnings;

    SECTION("Row percentages")
        {
        analysis.m_cellValues = CrossTabValue::RowPercentage;
        const auto results = analysis.Run(dataset, warnings);
        const auto& table = *results.front().m_data;
        CHECK_THAT(GetValue(table, L"Ivy College", 0), WithinAbs(33.333333, 1e-6));
        CHECK_THAT(GetValue(table, L"State U", 0), WithinAbs(66.666667, 1e-6));
        CHECK_THAT(GetValue(table, L"Ivy College", 1), WithinAbs(100, 1e-9));
        CHECK_THAT(GetValue(table, L"State U", 2), WithinAbs(50, 1e-9));
        CHECK_THAT(GetValue(table, L"Tech", 2), WithinAbs(50, 1e-9));

        // the totals are counts, not sums of the percentages
        CHECK_THAT(GetValue(table, L"Total", 0), WithinAbs(3, 1e-9));
        CHECK_THAT(GetValue(table, L"Total", 2), WithinAbs(2, 1e-9));
        CHECK_THAT(GetValue(table, L"Ivy College", 3), WithinAbs(4, 1e-9));
        CHECK_THAT(GetValue(table, L"Total", 3), WithinAbs(8, 1e-9));
        }

    SECTION("Column percentages")
        {
        analysis.m_cellValues = CrossTabValue::ColumnPercentage;
        const auto results = analysis.Run(dataset, warnings);
        const auto& table = *results.front().m_data;
        CHECK_THAT(GetValue(table, L"Ivy College", 0), WithinAbs(25, 1e-9));
        CHECK_THAT(GetValue(table, L"Ivy College", 1), WithinAbs(75, 1e-9));
        CHECK_THAT(GetValue(table, L"State U", 0), WithinAbs(66.666667, 1e-6));
        CHECK_THAT(GetValue(table, L"Tech", 2), WithinAbs(100, 1e-9));
        CHECK_THAT(GetValue(table, L"Total", 3), WithinAbs(8, 1e-9));
        }

    SECTION("Total percentages")
        {
        analysis.m_cellValues = CrossTabValue::TotalPercentage;
        const auto results = analysis.Run(dataset, warnings);
        const auto& table = *results.front().m_data;
        CHECK_THAT(GetValue(table, L"Ivy College", 1), WithinAbs(37.5, 1e-9));
        CHECK_THAT(GetValue(table, L"State U", 0), WithinAbs(25, 1e-9));
        CHECK_THAT(GetValue(table, L"Tech", 2), WithinAbs(12.5, 1e-9));
        CHECK_THAT(GetValue(table, L"Total", 3), WithinAbs(8, 1e-9));
        }
    }

TEST_CASE("CrossTabulation: minimum totals", "[analyses][cross-tabulation]")
    {
    const auto dataset = MakeDataset();
    auto analysis = MakeAnalysis();
    // West (2) is removed
    analysis.m_minRowTotal = 3;

    std::vector<wxString> warnings;
    const auto results = analysis.Run(dataset, warnings);
    const auto& table = *results.front().m_data;
    REQUIRE(table.GetRowCount() == 3);
    CHECK(GetRowLabel(table, L"hs", 0) == L"Central");
    CHECK(GetRowLabel(table, L"hs", 1) == L"St. Agnes");
    CHECK(GetRowLabel(table, L"hs", 2) == L"Total");
    // Tech is still a column, now with no observations
    CHECK_THAT(GetValue(table, L"State U", 2), WithinAbs(2, 1e-9));
    CHECK_THAT(GetValue(table, L"Tech", 2), WithinAbs(0, 1e-9));
    CHECK_THAT(GetValue(table, L"Total", 2), WithinAbs(6, 1e-9));
    }

TEST_CASE("CrossTabulation: continuous columns", "[analyses][cross-tabulation]")
    {
    const auto dataset = MakeDataset();
    auto analysis = MakeAnalysis();
    analysis.SetRowColumn(L"year");
    analysis.m_showTotals = false;

    std::vector<wxString> warnings;
    const auto results = analysis.Run(dataset, warnings);
    const auto& table = *results.front().m_data;
    REQUIRE(table.GetRowCount() == 3);
    CHECK(GetRowLabel(table, L"year", 0) == L"2020");
    CHECK(GetRowLabel(table, L"year", 1) == L"2021");
    CHECK(GetRowLabel(table, L"year", 2) == L"2022");
    // 2020: Central -> State U, St. Agnes -> Ivy College, West -> Tech
    CHECK_THAT(GetValue(table, L"Ivy College", 0), WithinAbs(1, 1e-9));
    CHECK_THAT(GetValue(table, L"State U", 0), WithinAbs(1, 1e-9));
    CHECK_THAT(GetValue(table, L"Tech", 0), WithinAbs(1, 1e-9));
    }

TEST_CASE("CrossTabulation: clashing column names", "[analyses][cross-tabulation]")
    {
    Data::Dataset dataset;
    dataset.AddCategoricalColumn(L"hs", HIGH_SCHOOLS);
    dataset.AddCategoricalColumn(
        L"college", Data::ColumnWithStringTable::StringTableType{ { 0, L"HS" }, { 1, L"Total" } });
    dataset.AddRow(Data::RowInfo{}.Categoricals({ 0, 0 }));
    dataset.AddRow(Data::RowInfo{}.Categoricals({ 1, 1 }));

    auto analysis = MakeAnalysis();
    std::vector<wxString> warnings;
    const auto results = analysis.Run(dataset, warnings);
    const auto& table = *results.front().m_data;

    // "HS" matches the row column's name, and "Total" matches the Total column's name
    CHECK(GetContinuousColumnNames(table) ==
          std::vector<wxString>{ L"HS (2)", L"Total", L"Total (2)" });
    CHECK_THAT(GetValue(table, L"HS (2)", 0), WithinAbs(1, 1e-9));
    CHECK_THAT(GetValue(table, L"Total", 1), WithinAbs(1, 1e-9));
    CHECK_THAT(GetValue(table, L"Total (2)", 2), WithinAbs(2, 1e-9));
    }

TEST_CASE("CrossTabulation: missing data", "[analyses][cross-tabulation]")
    {
    auto dataset = MakeDataset();
    // a student with no high school, who went to Tech
    dataset.AddRow(Data::RowInfo{}.Continuous({ 2020 }).Categoricals({ 9, 2 }));
    // a student from Central with no college
    dataset.AddRow(Data::RowInfo{}.Continuous({ 2020 }).Categoricals({ 0, 9 }));

    const auto analysis = MakeAnalysis();
    std::vector<wxString> warnings;
    const auto results = analysis.Run(dataset, warnings);
    const auto& table = *results.front().m_data;

    // missing values are a Missing row and column, after the other values
    REQUIRE(table.GetRowCount() == 5);
    CHECK(GetRowLabel(table, L"hs", 3) == L"Missing");
    CHECK(GetRowLabel(table, L"hs", 4) == L"Total");
    CHECK(GetContinuousColumnNames(table) ==
          std::vector<wxString>{ L"Ivy College", L"State U", L"Tech", L"Missing", L"Total" });

    // Central's student with no college
    CHECK_THAT(GetValue(table, L"Missing", 0), WithinAbs(1, 1e-9));
    CHECK_THAT(GetValue(table, L"Total", 0), WithinAbs(4, 1e-9));
    // the student with no high school
    CHECK_THAT(GetValue(table, L"Tech", 3), WithinAbs(1, 1e-9));
    CHECK_THAT(GetValue(table, L"Missing", 3), WithinAbs(0, 1e-9));
    CHECK_THAT(GetValue(table, L"Total", 3), WithinAbs(1, 1e-9));
    // the Total row
    CHECK_THAT(GetValue(table, L"Tech", 4), WithinAbs(2, 1e-9));
    CHECK_THAT(GetValue(table, L"Missing", 4), WithinAbs(1, 1e-9));
    CHECK_THAT(GetValue(table, L"Total", 4), WithinAbs(10, 1e-9));
    }

TEST_CASE("CrossTabulation: missing continuous values", "[analyses][cross-tabulation]")
    {
    auto dataset = MakeDataset();
    dataset.AddRow(Data::RowInfo{}
                       .Continuous({ std::numeric_limits<double>::quiet_NaN() })
                       .Categoricals({ 0, 0 }));

    auto analysis = MakeAnalysis();
    analysis.SetRowColumn(L"year");
    analysis.m_showTotals = false;
    std::vector<wxString> warnings;
    const auto results = analysis.Run(dataset, warnings);
    const auto& table = *results.front().m_data;

    // 2020, 2021, 2022, then Missing
    REQUIRE(table.GetRowCount() == 4);
    CHECK(GetRowLabel(table, L"year", 3) == L"Missing");
    CHECK_THAT(GetValue(table, L"State U", 3), WithinAbs(1, 1e-9));
    }

TEST_CASE("CrossTabulation: weights", "[analyses][cross-tabulation]")
    {
    // the same students as MakeDataset(), with a row for each combination
    // and a column with how many students it represents
    Data::Dataset dataset;
    dataset.AddContinuousColumn(L"students");
    dataset.AddCategoricalColumn(L"hs", HIGH_SCHOOLS);
    dataset.AddCategoricalColumn(L"college", COLLEGES);
    const std::vector<std::pair<std::pair<Data::GroupIdType, Data::GroupIdType>, double>> rows{
        { { 0, 0 }, 2 }, { { 0, 1 }, 1 }, { { 1, 1 }, 3 }, { { 2, 2 }, 1 }, { { 2, 0 }, 1 }
    };
    for (const auto& [combination, students] : rows)
        {
        dataset.AddRow(Data::RowInfo{}
                           .Continuous({ students })
                           .Categoricals({ combination.first, combination.second }));
        }

    auto analysis = MakeAnalysis();
    analysis.SetName(L"Colleges");
    analysis.SetWeightColumn(L"students");
    std::vector<wxString> warnings;

    SECTION("Aggregated rows match the same data with a row per student")
        {
        const auto results = analysis.Run(dataset, warnings);
        CHECK(warnings.empty());
        const auto& table = *results.front().m_data;

        // the same table as the "counts" test
        REQUIRE(table.GetRowCount() == 4);
        CHECK_THAT(GetValue(table, L"Ivy College", 0), WithinAbs(1, 1e-9));
        CHECK_THAT(GetValue(table, L"State U", 0), WithinAbs(2, 1e-9));
        CHECK_THAT(GetValue(table, L"Total", 0), WithinAbs(3, 1e-9));
        CHECK_THAT(GetValue(table, L"Ivy College", 1), WithinAbs(3, 1e-9));
        CHECK_THAT(GetValue(table, L"Tech", 2), WithinAbs(1, 1e-9));
        CHECK_THAT(GetValue(table, L"Ivy College", 3), WithinAbs(4, 1e-9));
        CHECK_THAT(GetValue(table, L"State U", 3), WithinAbs(3, 1e-9));
        CHECK_THAT(GetValue(table, L"Total", 3), WithinAbs(8, 1e-9));
        }

    SECTION("Rows left out because of their weights are reported")
        {
        dataset.AddRow(Data::RowInfo{}
                           .Continuous({ std::numeric_limits<double>::quiet_NaN() })
                           .Categoricals({ 0, 2 }));
        dataset.AddRow(Data::RowInfo{}.Continuous({ -5 }).Categoricals({ 1, 0 }));
        const auto results = analysis.Run(dataset, warnings);
        REQUIRE(warnings.size() == 1);
        CHECK(warnings.front().Contains(L"Colleges"));
        CHECK(warnings.front().Contains(L"2 rows"));
        CHECK(warnings.front().Contains(L"students"));
        // the totals are unchanged
        const auto& table = *results.front().m_data;
        CHECK_THAT(GetValue(table, L"Total", 3), WithinAbs(8, 1e-9));
        }
    }

TEST_CASE("CrossTabulation: errors", "[analyses][cross-tabulation]")
    {
    const auto dataset = MakeDataset();
    std::vector<wxString> warnings;

    SECTION("A missing row column throws")
        {
        auto analysis = MakeAnalysis();
        analysis.SetRowColumn(L"nope");
        CHECK_THROWS_AS(analysis.Run(dataset, warnings), std::runtime_error);
        }

    SECTION("A missing column column throws")
        {
        auto analysis = MakeAnalysis();
        analysis.SetColumnColumn(L"nope");
        CHECK_THROWS_AS(analysis.Run(dataset, warnings), std::runtime_error);
        }

    SECTION("A missing or categorical weight column throws")
        {
        auto analysis = MakeAnalysis();
        analysis.SetWeightColumn(L"nope");
        CHECK_THROWS_AS(analysis.Run(dataset, warnings), std::runtime_error);
        analysis.SetWeightColumn(L"college");
        CHECK_THROWS_AS(analysis.Run(dataset, warnings), std::runtime_error);
        }

    SECTION("Unset columns throw")
        {
        CrossTabulation analysis;
        CHECK_THROWS_AS(analysis.Run(dataset, warnings), std::runtime_error);
        analysis.SetRowColumn(L"hs");
        CHECK_THROWS_AS(analysis.Run(dataset, warnings), std::runtime_error);
        }

    SECTION("A failed calculation clears the previous results")
        {
        auto analysis = MakeAnalysis();
        analysis.Calculate(dataset);
        CHECK(analysis.GetResults().size() == 1);
        analysis.SetRowColumn(L"nope");
        CHECK_THROWS_AS(analysis.Calculate(dataset), std::runtime_error);
        CHECK(analysis.GetResults().empty());
        }
    }

TEST_CASE("CrossTabulation: factory and options", "[analyses][cross-tabulation]")
    {
    SECTION("Factory")
        {
        const auto analysis = Analysis::Create(L"cross-tabulation");
        REQUIRE(analysis != nullptr);
        CHECK(analysis->GetTypeName() == L"cross-tabulation");
        CHECK(dynamic_cast<const CrossTabulation*>(analysis.get()) != nullptr);
        }

    SECTION("Defaults")
        {
        const CrossTabulation analysis;
        CHECK(analysis.m_cellValues == CrossTabValue::Count);
        CHECK(analysis.m_showTotals);
        CHECK(analysis.m_minRowTotal == 0);
        CHECK(analysis.m_minColumnTotal == 0);
        }

    SECTION("Options are saved and loaded")
        {
        auto analysis = MakeAnalysis();
        analysis.m_cellValues = CrossTabValue::ColumnPercentage;
        analysis.m_showTotals = false;
        analysis.m_minRowTotal = 5;
        analysis.m_minColumnTotal = 2;
        analysis.SetWeightColumn(L"year");

        auto node = wxSimpleJSON::Create(wxSimpleJSON::JSONType::IS_OBJECT, true);
        analysis.SaveOptions(node);

        CrossTabulation loaded;
        loaded.LoadOptions(node);
        CHECK(loaded.GetRowColumn() == L"hs");
        CHECK(loaded.GetColumnColumn() == L"college");
        CHECK(loaded.GetWeightColumn() == L"year");
        CHECK(loaded.m_cellValues == CrossTabValue::ColumnPercentage);
        CHECK_FALSE(loaded.m_showTotals);
        CHECK(loaded.m_minRowTotal == 5);
        CHECK(loaded.m_minColumnTotal == 2);
        }

    SECTION("Missing and unknown options load as the defaults")
        {
        auto node =
            wxSimpleJSON::Create(LR"({ "cell-values": "nope", "min-row-total": -3 })", true);
        CrossTabulation loaded;
        loaded.LoadOptions(node);
        CHECK(loaded.GetRowColumn().empty());
        CHECK(loaded.GetWeightColumn().empty());
        CHECK(loaded.m_cellValues == CrossTabValue::Count);
        CHECK(loaded.m_showTotals);
        CHECK(loaded.m_minRowTotal == 0);
        CHECK(loaded.m_minColumnTotal == 0);
        }

    SECTION("A clone keeps the GUID and options")
        {
        auto analysis = MakeAnalysis();
        analysis.SetName(L"Colleges");
        analysis.m_cellValues = CrossTabValue::RowPercentage;
        const auto clone = analysis.Clone();
        CHECK(clone->GetGuid() == analysis.GetGuid());
        const auto* clonedCrossTab = dynamic_cast<const CrossTabulation*>(clone.get());
        REQUIRE(clonedCrossTab != nullptr);
        CHECK(clonedCrossTab->GetRowColumn() == L"hs");
        CHECK(clonedCrossTab->m_cellValues == CrossTabValue::RowPercentage);
        }
    }

TEST_CASE("ReportBuilder loads cross tabulations", "[reportbuilder][analyses][cross-tabulation]")
    {
    wxLogNull noLog;
    const wxString tempDir{ wxFileName::GetTempDir() + wxFileName::GetPathSeparator() };
    const wxString csvPath{ tempDir + L"wisteria-crosstab-test.csv" };
    const wxString configPath{ tempDir + L"wisteria-crosstab-test.json" };

        {
        wxFile csvFile{ csvPath, wxFile::write };
        REQUIRE(csvFile.IsOpened());
        csvFile.Write(L"School,College\nCentral,State U\nCentral,State U\nCentral,Tech\n"
                      "West,Tech\nWest,Tech\n");
        }
        {
        wxFile configFile{ configPath, wxFile::write };
        REQUIRE(configFile.IsOpened());
        configFile.Write(LR"({
  "name": "Cross tab test",
  "datasets": [
    {
      "name": "Students",
      "path": "wisteria-crosstab-test.csv",
      "categorical-columns": [ { "name": "School" }, { "name": "College" } ]
    }
  ],
  "analyses": [
    {
      "type": "cross-tabulation",
      "name": "Colleges by school",
      "dataset": "Students",
      "variables": { "row": "School", "column": "College" },
      "cell-values": "row-percent"
    }
  ]
})");
        }

    ReportBuilder builder;
    [[maybe_unused]]
    const auto pages = builder.LoadConfigurationFile(configPath, wxTheApp->GetTopWindow());
    wxRemoveFile(csvPath);
    wxRemoveFile(configPath);

    REQUIRE(builder.GetAnalyses().size() == 1);
    const auto& analysis = *builder.GetAnalyses().front();
    CHECK(analysis.GetName() == L"Colleges by school");
    REQUIRE(analysis.GetResults().size() == 1);
    const auto& table = *analysis.GetResults().front().m_data;

    // Central, West, and Total
    REQUIRE(table.GetRowCount() == 3);
    CHECK(GetRowLabel(table, L"School", 0) == L"Central");
    CHECK_THAT(GetValue(table, L"State U", 0), WithinAbs(66.666667, 1e-6));
    CHECK_THAT(GetValue(table, L"Tech", 0), WithinAbs(33.333333, 1e-6));
    CHECK_THAT(GetValue(table, L"Tech", 1), WithinAbs(100, 1e-9));
    CHECK_THAT(GetValue(table, L"Total", 2), WithinAbs(5, 1e-9));
    }
