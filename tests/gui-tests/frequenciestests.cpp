///////////////////////////////////////////////////////////////////////////////
// Name:        frequenciestests.cpp
// Purpose:     Tests for the frequencies analysis
// Author:      Blake Madden
// Copyright:   (c) 2026 Blake Madden
// License:     3-Clause BSD license
///////////////////////////////////////////////////////////////////////////////

#include "../../src/analyses/frequencies.h"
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
    // college codes: 0 State U, 1 Ivy College, 2 Tech, 9 (missing)
    const Data::ColumnWithStringTable::StringTableType COLLEGES{
        { 0, L"State U" }, { 1, L"Ivy College" }, { 2, L"Tech" }, { 9, L"" }
    };

    //   Ivy College  4
    //   State U      3
    //   Tech         1
    //   Missing      1
    //   Total        9
    [[nodiscard]]
    Data::Dataset MakeDataset()
        {
        Data::Dataset dataset;
        dataset.AddContinuousColumn(L"year");
        dataset.AddCategoricalColumn(L"college", COLLEGES);
        const std::vector<std::pair<double, Data::GroupIdType>> students{
            { 2020, 0 }, { 2021, 0 }, { 2022, 1 }, { 2020, 1 }, { 2021, 1 },
            { 2022, 1 }, { 2020, 2 }, { 2021, 0 }, { 2020, 9 }
        };
        for (const auto& [year, college] : students)
            {
            dataset.AddRow(Data::RowInfo{}.Continuous({ year }).Categoricals({ college }));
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
    wxString GetRowLabel(const Data::Dataset& results, const wxString& columnName, const size_t row)
        {
        const auto column = results.GetCategoricalColumn(columnName);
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
    Frequencies MakeAnalysis()
        {
        Frequencies analysis;
        analysis.SetSourceDatasetName(L"Students");
        analysis.SetColumn(L"college");
        return analysis;
        }
    } // namespace

// Expected values are from R:
//
//   college <- c("State U", "State U", "Ivy College", "Ivy College", "Ivy College",
//                "Ivy College", "Tech", "State U", NA)
//   t <- table(college, useNA = "ifany")
//   print(t)
//   print(prop.table(t) * 100)
TEST_CASE("Frequencies: counts and percentages", "[analyses][frequencies]")
    {
    const auto dataset = MakeDataset();
    const auto analysis = MakeAnalysis();

    std::vector<wxString> warnings;
    const auto results = analysis.Run(dataset, warnings);
    CHECK(warnings.empty());
    REQUIRE(results.size() == 1);
    REQUIRE(results.front().m_data != nullptr);
    CHECK(results.front().m_name == L"Frequencies");
    CHECK(results.front().m_percentageColumns.contains(L"Percent"));
    CHECK_FALSE(results.front().m_percentageColumns.contains(L"Frequency"));
    const auto& table = *results.front().m_data;

    // the values (sorted), then Missing, then Total
    REQUIRE(table.GetRowCount() == 5);
    REQUIRE(table.GetCategoricalColumns().size() == 1);
    CHECK(table.GetCategoricalColumns().front().GetName() == L"college");
    CHECK(GetRowLabel(table, L"college", 0) == L"Ivy College");
    CHECK(GetRowLabel(table, L"college", 1) == L"State U");
    CHECK(GetRowLabel(table, L"college", 2) == L"Tech");
    CHECK(GetRowLabel(table, L"college", 3) == L"Missing");
    CHECK(GetRowLabel(table, L"college", 4) == L"Total");
    CHECK(GetContinuousColumnNames(table) == std::vector<wxString>{ L"Frequency", L"Percent" });

    CHECK_THAT(GetValue(table, L"Frequency", 0), WithinAbs(4, 1e-9));
    CHECK_THAT(GetValue(table, L"Frequency", 1), WithinAbs(3, 1e-9));
    CHECK_THAT(GetValue(table, L"Frequency", 2), WithinAbs(1, 1e-9));
    CHECK_THAT(GetValue(table, L"Frequency", 3), WithinAbs(1, 1e-9));
    CHECK_THAT(GetValue(table, L"Frequency", 4), WithinAbs(9, 1e-9));

    CHECK_THAT(GetValue(table, L"Percent", 0), WithinAbs(44.444444, 1e-6));
    CHECK_THAT(GetValue(table, L"Percent", 1), WithinAbs(33.333333, 1e-6));
    CHECK_THAT(GetValue(table, L"Percent", 2), WithinAbs(11.111111, 1e-6));
    CHECK_THAT(GetValue(table, L"Percent", 3), WithinAbs(11.111111, 1e-6));
    CHECK_THAT(GetValue(table, L"Percent", 4), WithinAbs(100, 1e-9));
    }

TEST_CASE("Frequencies: without totals", "[analyses][frequencies]")
    {
    const auto dataset = MakeDataset();
    auto analysis = MakeAnalysis();
    analysis.m_showTotals = false;

    std::vector<wxString> warnings;
    const auto results = analysis.Run(dataset, warnings);
    const auto& table = *results.front().m_data;
    REQUIRE(table.GetRowCount() == 4);
    CHECK(GetRowLabel(table, L"college", 3) == L"Missing");
    }

TEST_CASE("Frequencies: minimum frequency", "[analyses][frequencies]")
    {
    const auto dataset = MakeDataset();
    auto analysis = MakeAnalysis();
    // Tech (1) and Missing (1) are removed
    analysis.m_minFrequency = 2;

    std::vector<wxString> warnings;
    const auto results = analysis.Run(dataset, warnings);
    const auto& table = *results.front().m_data;
    REQUIRE(table.GetRowCount() == 3);
    CHECK(GetRowLabel(table, L"college", 0) == L"Ivy College");
    CHECK(GetRowLabel(table, L"college", 1) == L"State U");
    CHECK(GetRowLabel(table, L"college", 2) == L"Total");
    // the percentages are of the remaining values
    CHECK_THAT(GetValue(table, L"Percent", 0), WithinAbs(57.142857, 1e-6));
    CHECK_THAT(GetValue(table, L"Frequency", 2), WithinAbs(7, 1e-9));
    }

TEST_CASE("Frequencies: continuous column", "[analyses][frequencies]")
    {
    auto dataset = MakeDataset();
    dataset.AddRow(Data::RowInfo{}
                       .Continuous({ std::numeric_limits<double>::quiet_NaN() })
                       .Categoricals({ 0 }));
    auto analysis = MakeAnalysis();
    analysis.SetColumn(L"year");
    analysis.m_showTotals = false;

    std::vector<wxString> warnings;
    const auto results = analysis.Run(dataset, warnings);
    const auto& table = *results.front().m_data;
    REQUIRE(table.GetRowCount() == 4);
    CHECK(GetRowLabel(table, L"year", 0) == L"2020");
    CHECK(GetRowLabel(table, L"year", 1) == L"2021");
    CHECK(GetRowLabel(table, L"year", 2) == L"2022");
    CHECK(GetRowLabel(table, L"year", 3) == L"Missing");
    CHECK_THAT(GetValue(table, L"Frequency", 0), WithinAbs(4, 1e-9));
    CHECK_THAT(GetValue(table, L"Frequency", 3), WithinAbs(1, 1e-9));
    }

TEST_CASE("Frequencies: clashing column names", "[analyses][frequencies]")
    {
    Data::Dataset dataset;
    dataset.AddCategoricalColumn(L"Percent", COLLEGES);
    dataset.AddRow(Data::RowInfo{}.Categoricals({ 0 }));

    Frequencies analysis;
    analysis.SetColumn(L"Percent");
    std::vector<wxString> warnings;
    const auto results = analysis.Run(dataset, warnings);
    const auto& table = *results.front().m_data;
    CHECK(GetContinuousColumnNames(table) == std::vector<wxString>{ L"Frequency", L"Percent (2)" });
    CHECK(results.front().m_percentageColumns.contains(L"Percent (2)"));
    }

TEST_CASE("Frequencies: errors", "[analyses][frequencies]")
    {
    const auto dataset = MakeDataset();
    std::vector<wxString> warnings;

    SECTION("A missing column throws")
        {
        auto analysis = MakeAnalysis();
        analysis.SetColumn(L"nope");
        CHECK_THROWS_AS(analysis.Run(dataset, warnings), std::runtime_error);
        }

    SECTION("An unset column throws")
        {
        const Frequencies analysis;
        CHECK_THROWS_AS(analysis.Run(dataset, warnings), std::runtime_error);
        }
    }

TEST_CASE("Frequencies: factory and options", "[analyses][frequencies]")
    {
    SECTION("Factory")
        {
        const auto analysis = Analysis::Create(L"frequencies");
        REQUIRE(analysis != nullptr);
        CHECK(analysis->GetTypeName() == L"frequencies");
        CHECK(dynamic_cast<const Frequencies*>(analysis.get()) != nullptr);
        }

    SECTION("Options are saved and loaded")
        {
        auto analysis = MakeAnalysis();
        analysis.m_showTotals = false;
        analysis.m_minFrequency = 5;
        analysis.m_numericPrecision = 2;

        auto node = wxSimpleJSON::Create(wxSimpleJSON::JSONType::IS_OBJECT, true);
        analysis.SaveOptions(node);

        Frequencies loaded;
        loaded.LoadOptions(node);
        CHECK(loaded.GetColumn() == L"college");
        CHECK_FALSE(loaded.m_showTotals);
        CHECK(loaded.m_minFrequency == 5);
        CHECK(loaded.m_numericPrecision == 2);
        }

    SECTION("Missing and invalid options load as the defaults")
        {
        auto node = wxSimpleJSON::Create(LR"({ "min-frequency": -3 })", true);
        Frequencies loaded;
        loaded.LoadOptions(node);
        CHECK(loaded.GetColumn().empty());
        CHECK(loaded.m_showTotals);
        CHECK(loaded.m_minFrequency == 0);
        CHECK(loaded.m_numericPrecision == Data::CrossTabulation::DEFAULT_NUMERIC_PRECISION);
        }

    SECTION("A clone keeps the GUID and options")
        {
        auto analysis = MakeAnalysis();
        analysis.m_minFrequency = 3;
        const auto clone = analysis.Clone();
        CHECK(clone->GetGuid() == analysis.GetGuid());
        const auto* clonedFrequencies = dynamic_cast<const Frequencies*>(clone.get());
        REQUIRE(clonedFrequencies != nullptr);
        CHECK(clonedFrequencies->GetColumn() == L"college");
        CHECK(clonedFrequencies->m_minFrequency == 3);
        }
    }

TEST_CASE("ReportBuilder loads frequencies", "[reportbuilder][analyses][frequencies]")
    {
    wxLogNull noLog;
    const wxString tempDir{ wxFileName::GetTempDir() + wxFileName::GetPathSeparator() };
    const wxString csvPath{ tempDir + L"wisteria-frequencies-test.csv" };
    const wxString configPath{ tempDir + L"wisteria-frequencies-test.json" };

        {
        wxFile csvFile{ csvPath, wxFile::write };
        REQUIRE(csvFile.IsOpened());
        csvFile.Write(L"School,College\nCentral,State U\nCentral,State U\nCentral,Tech\n"
                      "West,\n");
        }
        {
        wxFile configFile{ configPath, wxFile::write };
        REQUIRE(configFile.IsOpened());
        configFile.Write(LR"({
  "name": "Frequencies test",
  "datasets": [
    {
      "name": "Students",
      "path": "wisteria-frequencies-test.csv",
      "categorical-columns": [ { "name": "School" }, { "name": "College" } ]
    }
  ],
  "analyses": [
    {
      "type": "frequencies",
      "name": "Colleges",
      "dataset": "Students",
      "variable": "College"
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
    CHECK(analysis.GetName() == L"Colleges");
    REQUIRE(analysis.GetResults().size() == 1);
    const auto& table = *analysis.GetResults().front().m_data;

    // State U, Tech, Missing, and Total
    REQUIRE(table.GetRowCount() == 4);
    CHECK(GetRowLabel(table, L"College", 0) == L"State U");
    CHECK_THAT(GetValue(table, L"Frequency", 0), WithinAbs(2, 1e-9));
    CHECK_THAT(GetValue(table, L"Percent", 0), WithinAbs(50, 1e-9));
    CHECK(GetRowLabel(table, L"College", 2) == L"Missing");
    CHECK_THAT(GetValue(table, L"Frequency", 2), WithinAbs(1, 1e-9));
    CHECK_THAT(GetValue(table, L"Frequency", 3), WithinAbs(4, 1e-9));
    }
