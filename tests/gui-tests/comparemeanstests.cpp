///////////////////////////////////////////////////////////////////////////////
// Name:        comparemeanstests.cpp
// Purpose:     Tests for the compare means analysis
// Author:      Blake Madden
// Copyright:   (c) 2026 Blake Madden
// License:     3-Clause BSD license
///////////////////////////////////////////////////////////////////////////////

#include "../../src/analyses/comparemeans.h"
#include "../../src/reporting/reportbuilder.h"
#include <array>
#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <vector>
#include <wx/file.h>
#include <wx/filename.h>

using Catch::Matchers::WithinAbs;
using namespace Wisteria;
using namespace Wisteria::Data;
using namespace Wisteria::Analyses;

namespace
    {
    constexpr double NAN_VALUE{ std::numeric_limits<double>::quiet_NaN() };

    // College  Cohort  GPA
    // Arts     2024    3.0
    // Arts     2024    3.5
    // Arts     2024    NaN
    // Arts     2025    2.0
    // Science  2024    4.0
    // Science  2024    3.0
    // Science  2024    2.0
    // Science  (empty) 3.5
    Dataset MakeDataset()
        {
        Dataset dataset;
        dataset.AddCategoricalColumn(L"College", ColumnWithStringTable::StringTableType{
                                                     { 0, L"Science" }, { 1, L"Arts" } });
        dataset.AddCategoricalColumn(L"Cohort", ColumnWithStringTable::StringTableType{
                                                    { 0, L"2025" }, { 1, L"2024" }, { 2, L"" } });
        dataset.AddContinuousColumn(L"GPA");
        const std::vector<GroupIdType> colleges{ 1, 1, 1, 1, 0, 0, 0, 0 };
        const std::vector<GroupIdType> cohorts{ 1, 1, 1, 0, 1, 1, 1, 2 };
        const std::vector<double> gpas{ 3.0, 3.5, NAN_VALUE, 2.0, 4.0, 3.0, 2.0, 3.5 };
        for (size_t i = 0; i < gpas.size(); ++i)
            {
            dataset.AddRow(
                RowInfo{}.Categoricals({ colleges[i], cohorts[i] }).Continuous({ gpas[i] }));
            }
        return dataset;
        }

    double GetStat(const Dataset& results, const wxString& statName, const size_t row)
        {
        const auto column = results.GetContinuousColumn(statName);
        REQUIRE(column != results.GetContinuousColumns().cend());
        return column->GetValue(row);
        }

    wxString GetLabel(const Dataset& results, const wxString& columnName, const size_t row)
        {
        const auto column = results.GetCategoricalColumn(columnName);
        REQUIRE(column != results.GetCategoricalColumns().cend());
        return column->GetValueAsLabel(row);
        }
    } // namespace

// Expected values are from R 4.x: length(), mean(), and sd() (sample, N - 1).
// The following R code prints the same values that the analysis produces:
//
//   test <- data.frame(College = c(rep("Arts", 4), rep("Science", 4)),
//                      Cohort = c("2024", "2024", "2024", "2025", "2024", "2024", "2024", NA),
//                      GPA = c(3.0, 3.5, NA, 2.0, 4.0, 3.0, 2.0, 3.5))
//   # a missing Cohort is its own group
//   test$Cohort[is.na(test$Cohort)] <- "Missing"
//   stats <- function(v) { v <- v[!is.na(v)]; c(N = length(v), Mean = mean(v), SD = sd(v)) }
//   print(aggregate(GPA ~ College + Cohort, test, stats, na.action = na.pass))
//   print(aggregate(GPA ~ College, test, stats, na.action = na.pass))
//   print(stats(test$GPA))
TEST_CASE("CompareMeans: two layers", "[analyses][compare-means]")
    {
    const auto dataset = MakeDataset();
    CompareMeans analysis;
    analysis.SetSourceDatasetName(L"test");
    analysis.SetColumn(L"GPA");
    analysis.SetGroupColumns({ L"College", L"Cohort" });

    std::vector<wxString> warnings;
    const auto results = analysis.Run(dataset, warnings);
    CHECK(warnings.empty());
    REQUIRE(results.size() == 1);
    // the table is named after the column
    CHECK(results.front().m_name == L"GPA");
    REQUIRE(results.front().m_data != nullptr);
    const auto& table = *results.front().m_data;

    // just the layers, in order
    REQUIRE(table.GetCategoricalColumns().size() == 2);
    CHECK(table.GetCategoricalColumns()[0].GetName() == L"College");
    CHECK(table.GetCategoricalColumns()[1].GetName() == L"Cohort");
    REQUIRE(table.GetContinuousColumns().size() == 3);
    CHECK(table.GetContinuousColumns()[0].GetName() == L"N");
    CHECK(table.GetContinuousColumns()[1].GetName() == L"Mean");
    CHECK(table.GetContinuousColumns()[2].GetName() == L"Std. Dev.");

    SECTION("Groups are sorted by label, with Missing and Total rows last")
        {
        // a label is only shown where its group starts,
        // and a Total row only shows "Total" in the layer that it totals
        REQUIRE(table.GetRowCount() == 7);
        const std::vector<std::array<wxString, 2>> expected{
            { L"Arts", L"2024" }, { L"", L"2025" },  { L"", L"Total" }, { L"Science", L"2024" },
            { L"", L"Missing" },  { L"", L"Total" }, { L"Total", L"" }
        };
        for (size_t row = 0; row < expected.size(); ++row)
            {
            CHECK(GetLabel(table, L"College", row) == expected[row][0]);
            CHECK(GetLabel(table, L"Cohort", row) == expected[row][1]);
            }
        }

    SECTION("Repeated group labels")
        {
        CompareMeans repeating;
        repeating.SetColumn(L"GPA");
        repeating.SetGroupColumns({ L"College", L"Cohort" });
        repeating.m_repeatGroupLabels = true;
        const auto repeatedResults = repeating.Run(dataset, warnings);
        const auto& repeatedTable = *repeatedResults.front().m_data;
        REQUIRE(repeatedTable.GetRowCount() == 7);
        const std::vector<std::array<wxString, 2>> expected{
            { L"Arts", L"2024" },    { L"Arts", L"2025" },       { L"Arts", L"Total" },
            { L"Science", L"2024" }, { L"Science", L"Missing" }, { L"Science", L"Total" },
            { L"Total", L"Total" }
        };
        for (size_t row = 0; row < expected.size(); ++row)
            {
            CHECK(GetLabel(repeatedTable, L"College", row) == expected[row][0]);
            CHECK(GetLabel(repeatedTable, L"Cohort", row) == expected[row][1]);
            }
        }

    SECTION("Inner groups")
        {
        // Arts/2024 (the NaN is excluded)
        CHECK_THAT(GetStat(table, L"N", 0), WithinAbs(2, 1e-9));
        CHECK_THAT(GetStat(table, L"Mean", 0), WithinAbs(3.25, 1e-9));
        CHECK_THAT(GetStat(table, L"Std. Dev.", 0), WithinAbs(0.353553, 1e-6));
        // Arts/2025: one value has no standard deviation
        CHECK_THAT(GetStat(table, L"N", 1), WithinAbs(1, 1e-9));
        CHECK_THAT(GetStat(table, L"Mean", 1), WithinAbs(2, 1e-9));
        CHECK(std::isnan(GetStat(table, L"Std. Dev.", 1)));
        // Science/2024
        CHECK_THAT(GetStat(table, L"N", 3), WithinAbs(3, 1e-9));
        CHECK_THAT(GetStat(table, L"Mean", 3), WithinAbs(3, 1e-9));
        CHECK_THAT(GetStat(table, L"Std. Dev.", 3), WithinAbs(1, 1e-9));
        // Science/Missing
        CHECK_THAT(GetStat(table, L"N", 4), WithinAbs(1, 1e-9));
        CHECK_THAT(GetStat(table, L"Mean", 4), WithinAbs(3.5, 1e-9));
        CHECK(std::isnan(GetStat(table, L"Std. Dev.", 4)));
        }

    SECTION("Totals")
        {
        // Arts
        CHECK_THAT(GetStat(table, L"N", 2), WithinAbs(3, 1e-9));
        CHECK_THAT(GetStat(table, L"Mean", 2), WithinAbs(2.833333, 1e-6));
        CHECK_THAT(GetStat(table, L"Std. Dev.", 2), WithinAbs(0.763763, 1e-6));
        // Science
        CHECK_THAT(GetStat(table, L"N", 5), WithinAbs(4, 1e-9));
        CHECK_THAT(GetStat(table, L"Mean", 5), WithinAbs(3.125, 1e-9));
        CHECK_THAT(GetStat(table, L"Std. Dev.", 5), WithinAbs(0.853913, 1e-6));
        // grand total
        CHECK_THAT(GetStat(table, L"N", 6), WithinAbs(7, 1e-9));
        CHECK_THAT(GetStat(table, L"Mean", 6), WithinAbs(3, 1e-9));
        CHECK_THAT(GetStat(table, L"Std. Dev.", 6), WithinAbs(0.763763, 1e-6));
        }
    }

TEST_CASE("CompareMeans: one layer", "[analyses][compare-means]")
    {
    const auto dataset = MakeDataset();
    CompareMeans analysis;
    analysis.SetColumn(L"GPA");
    analysis.SetGroupColumns({ L"College" });
    std::vector<wxString> warnings;
    const auto results = analysis.Run(dataset, warnings);
    const auto& table = *results.front().m_data;

    // Arts, Science, and Total
    REQUIRE(table.GetRowCount() == 3);
    CHECK(GetLabel(table, L"College", 0) == L"Arts");
    CHECK_THAT(GetStat(table, L"Mean", 0), WithinAbs(2.833333, 1e-6));
    CHECK(GetLabel(table, L"College", 1) == L"Science");
    CHECK_THAT(GetStat(table, L"Mean", 1), WithinAbs(3.125, 1e-9));
    CHECK(GetLabel(table, L"College", 2) == L"Total");
    CHECK_THAT(GetStat(table, L"N", 2), WithinAbs(7, 1e-9));
    CHECK_THAT(GetStat(table, L"Mean", 2), WithinAbs(3, 1e-9));
    }

TEST_CASE("CompareMeans: options", "[analyses][compare-means]")
    {
    const auto dataset = MakeDataset();
    std::vector<wxString> warnings;

    SECTION("Only the included statistics are columns")
        {
        CompareMeans analysis;
        analysis.SetColumn(L"GPA");
        analysis.SetGroupColumns({ L"College" });
        analysis.m_includeN = false;
        analysis.m_includeStdDev = false;
        const auto results = analysis.Run(dataset, warnings);
        const auto& table = *results.front().m_data;
        REQUIRE(table.GetContinuousColumns().size() == 1);
        CHECK(table.GetContinuousColumns()[0].GetName() == L"Mean");
        }

    SECTION("A layer named like a statistic doesn't clash")
        {
        Dataset renamed;
        renamed.AddCategoricalColumn(L"Mean",
                                     ColumnWithStringTable::StringTableType{ { 0, L"A" } });
        renamed.AddContinuousColumn(L"x");
        renamed.AddRow(RowInfo{}.Categoricals({ 0 }).Continuous({ 1.0 }));
        CompareMeans analysis;
        analysis.SetColumn(L"x");
        analysis.SetGroupColumns({ L"Mean" });
        const auto results = analysis.Run(renamed, warnings);
        const auto& table = *results.front().m_data;
        REQUIRE(table.GetCategoricalColumns().size() == 1);
        CHECK(table.GetCategoricalColumns()[0].GetName() == L"Mean");
        REQUIRE(table.GetContinuousColumns().size() == 3);
        CHECK(table.GetContinuousColumns()[1].GetName() == L"Mean (2)");
        }

    SECTION("A missing column throws")
        {
        CompareMeans analysis;
        analysis.SetColumn(L"nope");
        analysis.SetGroupColumns({ L"College" });
        CHECK_THROWS_AS(analysis.Run(dataset, warnings), std::runtime_error);
        }

    SECTION("No group columns throws")
        {
        CompareMeans analysis;
        analysis.SetColumn(L"GPA");
        CHECK_THROWS_AS(analysis.Run(dataset, warnings), std::runtime_error);
        }

    SECTION("A missing group column throws")
        {
        CompareMeans analysis;
        analysis.SetColumn(L"GPA");
        analysis.SetGroupColumns({ L"College", L"nope" });
        CHECK_THROWS_AS(analysis.Run(dataset, warnings), std::runtime_error);
        }

    SECTION("A group column used twice throws")
        {
        CompareMeans analysis;
        analysis.SetColumn(L"GPA");
        analysis.SetGroupColumns({ L"College", L"college" });
        CHECK_THROWS_AS(analysis.Run(dataset, warnings), std::runtime_error);
        }

    SECTION("Layers past the most allowed are ignored with a warning")
        {
        Dataset layered;
        for (const auto* name : { L"A", L"B", L"C", L"D" })
            {
            layered.AddCategoricalColumn(name,
                                         ColumnWithStringTable::StringTableType{ { 0, L"x" } });
            }
        layered.AddContinuousColumn(L"value");
        layered.AddRow(RowInfo{}.Categoricals({ 0, 0, 0, 0 }).Continuous({ 1.0 }));
        CompareMeans analysis;
        analysis.SetColumn(L"value");
        // the ignored layers aren't validated, so a missing one doesn't throw
        analysis.SetGroupColumns({ L"A", L"B", L"C", L"D", L"nope" });
        const auto results = analysis.Run(layered, warnings);
        CHECK(warnings.size() == 1);
        const auto& table = *results.front().m_data;
        REQUIRE(table.GetCategoricalColumns().size() == CompareMeans::MAX_LAYERS);
        CHECK(table.GetCategoricalColumns()[2].GetName() == L"C");
        // the ignored layers stay in the options
        CHECK(analysis.GetGroupColumns().size() == 5);
        }
    }

TEST_CASE("CompareMeans: factory and options round trip", "[analyses][compare-means]")
    {
    SECTION("Factory")
        {
        const auto analysis = Analysis::Create(L"compare-means");
        REQUIRE(analysis != nullptr);
        CHECK(analysis->GetTypeName() == L"compare-means");
        CHECK(dynamic_cast<const CompareMeans*>(analysis.get()) != nullptr);
        }

    SECTION("Options are saved and loaded")
        {
        CompareMeans analysis;
        analysis.SetColumn(L"GPA");
        analysis.SetGroupColumns({ L"College", L"Cohort" });
        analysis.m_includeStdDev = false;

        auto node = wxSimpleJSON::Create(wxSimpleJSON::JSONType::IS_OBJECT, true);
        analysis.SaveOptions(node);

        CompareMeans loaded;
        loaded.LoadOptions(node);
        CHECK(loaded.GetColumn() == L"GPA");
        CHECK(loaded.GetGroupColumns() == std::vector<wxString>{ L"College", L"Cohort" });
        CHECK(loaded.m_includeN);
        CHECK(loaded.m_includeMean);
        CHECK_FALSE(loaded.m_includeStdDev);
        CHECK_FALSE(loaded.m_repeatGroupLabels);

        analysis.m_repeatGroupLabels = true;
        auto repeatNode = wxSimpleJSON::Create(wxSimpleJSON::JSONType::IS_OBJECT, true);
        analysis.SaveOptions(repeatNode);
        CompareMeans loadedRepeat;
        loadedRepeat.LoadOptions(repeatNode);
        CHECK(loadedRepeat.m_repeatGroupLabels);
        }

    SECTION("A clone keeps the GUID and options")
        {
        CompareMeans analysis;
        analysis.SetColumn(L"GPA");
        analysis.SetGroupColumns({ L"College" });
        const auto clone = analysis.Clone();
        CHECK(clone->GetGuid() == analysis.GetGuid());
        const auto* clonedMeans = dynamic_cast<const CompareMeans*>(clone.get());
        REQUIRE(clonedMeans != nullptr);
        CHECK(clonedMeans->GetGroupColumns() == std::vector<wxString>{ L"College" });
        }
    }

TEST_CASE("ReportBuilder loads compare means", "[reportbuilder][analyses][compare-means]")
    {
    wxLogNull noLog;
    const wxString tempDir{ wxFileName::GetTempDir() + wxFileName::GetPathSeparator() };
    const wxString csvPath{ tempDir + L"wisteria-compare-means-test.csv" };
    const wxString configPath{ tempDir + L"wisteria-compare-means-test.json" };

        {
        wxFile csvFile{ csvPath, wxFile::write };
        REQUIRE(csvFile.IsOpened());
        csvFile.Write(L"Region,Sales\nEast,1\nEast,2\nEast,3\nWest,4\nWest,5\n");
        }
        {
        wxFile configFile{ configPath, wxFile::write };
        REQUIRE(configFile.IsOpened());
        configFile.Write(LR"({
  "name": "Compare means test",
  "datasets": [
    {
      "name": "Sales",
      "path": "wisteria-compare-means-test.csv",
      "categorical-columns": [ { "name": "Region" } ],
      "continuous-columns": [ "Sales" ]
    }
  ],
  "analyses": [
    {
      "type": "compare-means",
      "name": "Sales by region",
      "dataset": "Sales",
      "variable": "Sales",
      "groups": [ "Region" ],
      "statistics": { "sd": false }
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
    CHECK(analysis.GetName() == L"Sales by region");
    REQUIRE(analysis.GetResults().size() == 1);
    const auto& table = *analysis.GetResults().front().m_data;
    // East, West, and Total
    REQUIRE(table.GetRowCount() == 3);
    CHECK(table.GetContinuousColumn(wxString{ L"Std. Dev." }) ==
          table.GetContinuousColumns().cend());
    CHECK(GetLabel(table, L"Region", 0) == L"East");
    CHECK_THAT(GetStat(table, L"Mean", 0), WithinAbs(2, 1e-9));
    CHECK(GetLabel(table, L"Region", 1) == L"West");
    CHECK_THAT(GetStat(table, L"Mean", 1), WithinAbs(4.5, 1e-9));
    CHECK(GetLabel(table, L"Region", 2) == L"Total");
    CHECK_THAT(GetStat(table, L"N", 2), WithinAbs(5, 1e-9));
    CHECK_THAT(GetStat(table, L"Mean", 2), WithinAbs(3, 1e-9));
    }
