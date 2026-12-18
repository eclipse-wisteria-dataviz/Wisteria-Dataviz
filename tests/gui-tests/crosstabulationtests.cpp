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
#include <cmath>
#include <limits>
#include <set>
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

/* Expected values for the chi-square tests and their warnings are from this R code:

library(DescTools)

# prints what the Chi-Square Tests table shows
report <- function(t) {
  pearson <- suppressWarnings(chisq.test(t, correct = FALSE))
  gTest <- GTest(t, correct = "none")
  print(addmargins(t))
  cat(sprintf("expected counts below 5: %.0f%%\n", 100 * mean(pearson$expected < 5)))
  cat(sprintf("Pearson:  %.17g  df %d  p %.17g\n",
              pearson$statistic, pearson$parameter, pearson$p.value))
  cat(sprintf("G2:       %.17g  df %d  p %.17g\n",
              gTest$statistic, gTest$parameter, gTest$p.value))
  cat(sprintf("V:        %.17g\n", CramerV(t)))
  cat(sprintf("N:        %d\n\n", sum(t)))
}

# the tests leave out missing values and empty rows and columns
testTable <- function(t) {
  t[rowSums(t) > 0, colSums(t) > 0, drop = FALSE]
}

# "CrossTabulation: chi-square tests"
sections <- data.frame(
  modality = c("Face-to-Face", "Face-to-Face", "Hybrid", "Hybrid", "Online", "Online",
               NA, "Online", "Online"),
  result = c("Fail", "Pass", "Fail", "Pass", "Fail", "Pass",
             "Pass", NA, "Incomplete"),
  students = c(34, 186, 21, 77, 58, 123, 5, 3, 0))
cat("== chi-square tests (with the missing values) ==\n")
print(addmargins(xtabs(students ~ modality + result, data = sections, addNA = TRUE)))
cat("\n== chi-square tests (what is tested) ==\n")
report(testTable(xtabs(students ~ modality + result, data = sections)))
cat("\n== adjusted residuals ==\n")
print(chisq.test(testTable(xtabs(students ~ modality + result, data = sections)),
                 correct = FALSE)$stdres, digits = 17)
pairwise <- testTable(xtabs(students ~ modality + result, data = sections))
cat("\n== pairwise comparisons: p-value ==\n")
print(pairwise.prop.test(pairwise, correct = FALSE, p.adjust.method = "none")$p.value,
      digits = 17)
cat("\n== pairwise comparisons: Holm-Adjusted p-value ==\n")
print(pairwise.prop.test(pairwise, correct = FALSE, p.adjust.method = "holm")$p.value,
      digits = 17)

# "CrossTabulation: chi-square test warnings"
hs <- c(rep("Central", 3), rep("St. Agnes", 3), rep("West", 2))
college <- c("State U", "State U", "Ivy College",
             rep("Ivy College", 3), "Tech", "State U")
students <- table(hs, college)
cat("== low expected counts ==\n")
report(students)

cat("== fewer than two columns (minimum column total of 4) ==\n")
kept <- testTable(students[, colSums(students) >= 4, drop = FALSE])
print(kept)
cat(sprintf("rows %d, columns %d, N %d\n", nrow(kept), ncol(kept), sum(kept)))
*/
TEST_CASE("CrossTabulation: chi-square tests", "[analyses][cross-tabulation]")
    {
    // modality by result, with a column with how many students each row represents
    const Data::ColumnWithStringTable::StringTableType MODALITIES{
        { 0, L"Face-to-Face" }, { 1, L"Hybrid" }, { 2, L"Online" }, { 9, L"" }
    };
    const Data::ColumnWithStringTable::StringTableType RESULTS{
        { 0, L"Fail" }, { 1, L"Pass" }, { 2, L"Incomplete" }, { 9, L"" }
    };
    Data::Dataset dataset;
    dataset.AddContinuousColumn(L"students");
    dataset.AddCategoricalColumn(L"modality", MODALITIES);
    dataset.AddCategoricalColumn(L"result", RESULTS);
    const std::vector<std::pair<std::pair<Data::GroupIdType, Data::GroupIdType>, double>> rows{
        { { 0, 0 }, 34 },
        { { 0, 1 }, 186 },
        { { 1, 0 }, 21 },
        { { 1, 1 }, 77 },
        { { 2, 0 }, 58 },
        { { 2, 1 }, 123 },
        // a Missing row and column, and an empty Incomplete column,
        // which the tests leave out
        { { 9, 1 }, 5 },
        { { 2, 9 }, 3 },
        { { 2, 2 }, 0 }
    };
    for (const auto& [combination, students] : rows)
        {
        dataset.AddRow(Data::RowInfo{}
                           .Continuous({ students })
                           .Categoricals({ combination.first, combination.second }));
        }

    CrossTabulation analysis;
    analysis.SetName(L"Pass Rates");
    analysis.SetSourceDatasetName(L"Sections");
    analysis.SetRowColumn(L"modality");
    analysis.SetColumnColumn(L"result");
    analysis.SetWeightColumn(L"students");
    std::vector<wxString> warnings;

    SECTION("No tests table by default")
        {
        const auto results = analysis.Run(dataset, warnings);
        CHECK(results.size() == 1);
        }

    SECTION("Tests match R")
        {
        analysis.m_includeTests = true;
        const auto results = analysis.Run(dataset, warnings);
        CHECK(warnings.empty());
        REQUIRE(results.size() == 2);
        CHECK(results[1].m_name == L"Chi-Square Tests");
        const auto& table = *results[1].m_data;
        REQUIRE(table.GetRowCount() == 4);
        CHECK(GetRowLabel(table, L"Statistic", 0) == L"Pearson Chi-Square");
        CHECK(GetRowLabel(table, L"Statistic", 1) == L"Likelihood Ratio");
        CHECK(GetRowLabel(table, L"Statistic", 2) == L"Cramér's V");
        CHECK(GetRowLabel(table, L"Statistic", 3) == L"N of Valid Cases");

        // Pearson
        CHECK_THAT(GetValue(table, L"Value", 0), WithinAbs(15.704579824442229, 1e-9));
        CHECK_THAT(GetValue(table, L"df", 0), WithinAbs(2, 1e-9));
        CHECK_THAT(GetValue(table, L"p-value", 0), WithinAbs(0.00038886049154870185, 1e-12));
        // G2
        CHECK_THAT(GetValue(table, L"Value", 1), WithinAbs(15.574112061537392, 1e-9));
        CHECK_THAT(GetValue(table, L"df", 1), WithinAbs(2, 1e-9));
        CHECK_THAT(GetValue(table, L"p-value", 1), WithinAbs(0.00041507304931887035, 1e-12));
        // V, which has no df or p-value
        CHECK_THAT(GetValue(table, L"Value", 2), WithinAbs(0.17740378760499353, 1e-9));
        CHECK(std::isnan(GetValue(table, L"df", 2)));
        CHECK(std::isnan(GetValue(table, L"p-value", 2)));
        // N, without the missing values
        CHECK_THAT(GetValue(table, L"Value", 3), WithinAbs(499, 1e-9));
        CHECK(std::isnan(GetValue(table, L"df", 3)));
        CHECK(std::isnan(GetValue(table, L"p-value", 3)));

        // the cross tabulation still shows the missing values
        const auto& crossTab = *results[0].m_data;
        CHECK(GetRowLabel(crossTab, L"modality", 3) == L"Missing");
        CHECK(GetContinuousColumnNames(crossTab).size() == 5);
        }

    SECTION("Residuals match R")
        {
        analysis.m_includeResiduals = true;
        const auto results = analysis.Run(dataset, warnings);
        CHECK(warnings.empty());
        // without the tests, the residuals are the second table
        REQUIRE(results.size() == 2);
        CHECK(results[1].m_name == L"Adjusted Residuals");
        CHECK(results[1].m_zScoreColumns == std::set<wxString>{ L"Fail", L"Pass" });
        const auto& table = *results[1].m_data;
        // no Missing row, Missing column, or empty Incomplete column
        REQUIRE(table.GetRowCount() == 3);
        CHECK(GetContinuousColumnNames(table) == std::vector<wxString>{ L"Fail", L"Pass" });
        CHECK(GetRowLabel(table, L"modality", 0) == L"Face-to-Face");
        CHECK(GetRowLabel(table, L"modality", 1) == L"Hybrid");
        CHECK(GetRowLabel(table, L"modality", 2) == L"Online");

        CHECK_THAT(GetValue(table, L"Fail", 0), WithinAbs(-3.40801171316628926, 1e-9));
        CHECK_THAT(GetValue(table, L"Pass", 0), WithinAbs(3.40801171316628748, 1e-9));
        CHECK_THAT(GetValue(table, L"Fail", 1), WithinAbs(-0.32103260312062393, 1e-9));
        CHECK_THAT(GetValue(table, L"Pass", 1), WithinAbs(0.32103260312062293, 1e-9));
        CHECK_THAT(GetValue(table, L"Fail", 2), WithinAbs(3.78460958456585894, 1e-9));
        CHECK_THAT(GetValue(table, L"Pass", 2), WithinAbs(-3.78460958456585583, 1e-9));
        }

    SECTION("Residuals come after the tests")
        {
        analysis.m_includeTests = true;
        analysis.m_includeResiduals = true;
        const auto results = analysis.Run(dataset, warnings);
        REQUIRE(results.size() == 3);
        CHECK(results[1].m_name == L"Chi-Square Tests");
        CHECK(results[2].m_name == L"Adjusted Residuals");
        }

    SECTION("Pairwise comparisons match R")
        {
        analysis.m_includePairwise = true;
        const auto results = analysis.Run(dataset, warnings);
        CHECK(warnings.empty());
        REQUIRE(results.size() == 2);
        CHECK(results[1].m_name == L"Pairwise Comparisons");
        CHECK(results[1].m_pValueColumns ==
              std::set<wxString>{ L"p-value", L"Holm-Adjusted p-value" });
        const auto& table = *results[1].m_data;
        // no Missing row, so three pairs of modalities
        REQUIRE(table.GetRowCount() == 3);
        CHECK(GetRowLabel(table, L"Comparison", 0) == L"Face-to-Face vs. Hybrid");
        CHECK(GetRowLabel(table, L"Comparison", 1) == L"Face-to-Face vs. Online");
        CHECK(GetRowLabel(table, L"Comparison", 2) == L"Hybrid vs. Online");

        CHECK_THAT(GetValue(table, L"p-value", 0), WithinAbs(0.193393277794720903, 1e-12));
        CHECK_THAT(GetValue(table, L"p-value", 1), WithinAbs(0.000084326310700589, 1e-12));
        CHECK_THAT(GetValue(table, L"p-value", 2), WithinAbs(0.0602771246829816, 1e-12));
        CHECK_THAT(GetValue(table, L"Holm-Adjusted p-value", 0),
                   WithinAbs(0.193393277794720903, 1e-12));
        CHECK_THAT(GetValue(table, L"Holm-Adjusted p-value", 1),
                   WithinAbs(0.000252978932101767, 1e-12));
        CHECK_THAT(GetValue(table, L"Holm-Adjusted p-value", 2),
                   WithinAbs(0.120554249365963, 1e-12));
        }

    SECTION("Pairwise comparisons come last")
        {
        analysis.m_includeTests = true;
        analysis.m_includeResiduals = true;
        analysis.m_includePairwise = true;
        const auto results = analysis.Run(dataset, warnings);
        REQUIRE(results.size() == 4);
        CHECK(results[1].m_name == L"Chi-Square Tests");
        CHECK(results[2].m_name == L"Adjusted Residuals");
        CHECK(results[3].m_name == L"Pairwise Comparisons");
        }
    }

/* R:
tab <- matrix(c(0, 10, 0, 8, 4, 6), ncol = 2, byrow = TRUE,
              dimnames = list(c("Face-to-Face", "Hybrid", "Online"), c("Fail", "Pass")))
# p-value
print(pairwise.prop.test(tab, correct = FALSE, p.adjust.method = "none")$p.value, digits = 17)
# Holm-Adjusted p-value
print(pairwise.prop.test(tab, correct = FALSE, p.adjust.method = "holm")$p.value, digits = 17)
*/
TEST_CASE("CrossTabulation: pairwise comparison with no p-value", "[analyses][cross-tabulation]")
    {
    const Data::ColumnWithStringTable::StringTableType MODALITIES{
        { 0, L"Face-to-Face" }, { 1, L"Hybrid" }, { 2, L"Online" }
    };
    const Data::ColumnWithStringTable::StringTableType RESULTS{ { 0, L"Fail" }, { 1, L"Pass" } };
    Data::Dataset dataset;
    dataset.AddContinuousColumn(L"students");
    dataset.AddCategoricalColumn(L"modality", MODALITIES);
    dataset.AddCategoricalColumn(L"result", RESULTS);
    // everyone passed face-to-face and hybrid
    const std::vector<std::pair<std::pair<Data::GroupIdType, Data::GroupIdType>, double>> rows{
        { { 0, 1 }, 10 }, { { 1, 1 }, 8 }, { { 2, 0 }, 4 }, { { 2, 1 }, 6 }
    };
    for (const auto& [combination, students] : rows)
        {
        dataset.AddRow(Data::RowInfo{}
                           .Continuous({ students })
                           .Categoricals({ combination.first, combination.second }));
        }

    CrossTabulation analysis;
    analysis.SetSourceDatasetName(L"Sections");
    analysis.SetRowColumn(L"modality");
    analysis.SetColumnColumn(L"result");
    analysis.SetWeightColumn(L"students");
    analysis.m_includePairwise = true;
    std::vector<wxString> warnings;

    const auto results = analysis.Run(dataset, warnings);
    CHECK(warnings.empty());
    REQUIRE(results.size() == 2);
    const auto& table = *results[1].m_data;
    REQUIRE(table.GetRowCount() == 3);
    CHECK(GetRowLabel(table, L"Comparison", 0) == L"Face-to-Face vs. Hybrid");
    CHECK(GetRowLabel(table, L"Comparison", 1) == L"Face-to-Face vs. Online");
    CHECK(GetRowLabel(table, L"Comparison", 2) == L"Hybrid vs. Online");

    // both are 100% pass, so there is nothing to test
    CHECK(std::isnan(GetValue(table, L"p-value", 0)));
    CHECK(std::isnan(GetValue(table, L"Holm-Adjusted p-value", 0)));
    CHECK_THAT(GetValue(table, L"p-value", 1), WithinAbs(0.025347318677468304, 1e-12));
    CHECK_THAT(GetValue(table, L"p-value", 2), WithinAbs(0.042522477998051568, 1e-12));
    // the adjustment counts two tests, not three
    CHECK_THAT(GetValue(table, L"Holm-Adjusted p-value", 1),
               WithinAbs(0.050694637354936609, 1e-12));
    CHECK_THAT(GetValue(table, L"Holm-Adjusted p-value", 2),
               WithinAbs(0.050694637354936609, 1e-12));
    }

TEST_CASE("CrossTabulation: chi-square test warnings", "[analyses][cross-tabulation]")
    {
    const auto dataset = MakeDataset();
    auto analysis = MakeAnalysis();
    analysis.SetName(L"Colleges");
    analysis.m_includeTests = true;
    std::vector<wxString> warnings;

    SECTION("Low expected counts")
        {
        // 8 students in 9 cells, so every expected count is below 5
        const auto results = analysis.Run(dataset, warnings);
        REQUIRE(results.size() == 2);
        REQUIRE(warnings.size() == 1);
        CHECK(warnings.front().Contains(L"Colleges"));
        CHECK(warnings.front().Contains(L"100%"));
        // the tests still run
        const auto& table = *results[1].m_data;
        // Pearson
        CHECK_THAT(GetValue(table, L"Value", 0), WithinAbs(7.5555555555555554, 1e-9));
        CHECK_THAT(GetValue(table, L"df", 0), WithinAbs(4, 1e-9));
        CHECK_THAT(GetValue(table, L"p-value", 0), WithinAbs(0.10928433235369703, 1e-10));
        // G2
        CHECK_THAT(GetValue(table, L"Value", 1), WithinAbs(8.9973623139009327, 1e-9));
        CHECK_THAT(GetValue(table, L"p-value", 1), WithinAbs(0.061165444388075141, 1e-10));
        // V
        CHECK_THAT(GetValue(table, L"Value", 2), WithinAbs(0.68718427093627676, 1e-9));
        // N
        CHECK_THAT(GetValue(table, L"Value", 3), WithinAbs(8, 1e-9));
        }

    SECTION("Fewer than two columns")
        {
        // only Ivy College (4 students) is kept
        analysis.m_minColumnTotal = 4;
        const auto results = analysis.Run(dataset, warnings);
        REQUIRE(results.size() == 2);
        REQUIRE(warnings.size() == 1);
        CHECK(warnings.front().Contains(L"Colleges"));
        CHECK(warnings.front().Contains(L"two rows and two columns"));
        const auto& table = *results[1].m_data;
        CHECK(std::isnan(GetValue(table, L"Value", 0)));
        CHECK(std::isnan(GetValue(table, L"p-value", 0)));
        CHECK(std::isnan(GetValue(table, L"Value", 2)));
        CHECK_THAT(GetValue(table, L"Value", 3), WithinAbs(4, 1e-9));
        }

    SECTION("Residuals with fewer than two columns")
        {
        analysis.m_includeTests = false;
        analysis.m_includeResiduals = true;
        analysis.m_minColumnTotal = 4;
        const auto results = analysis.Run(dataset, warnings);
        REQUIRE(results.size() == 2);
        REQUIRE(warnings.size() == 1);
        CHECK(warnings.front().Contains(L"Colleges"));
        CHECK(warnings.front().Contains(L"adjusted residuals"));
        // the tested rows and column are still shown, without values
        // (West has no Ivy College students, so it isn't tested)
        const auto& table = *results[1].m_data;
        REQUIRE(table.GetRowCount() == 2);
        CHECK(GetRowLabel(table, L"hs", 0) == L"Central");
        CHECK(GetRowLabel(table, L"hs", 1) == L"St. Agnes");
        CHECK(GetContinuousColumnNames(table) == std::vector<wxString>{ L"Ivy College" });
        CHECK(std::isnan(GetValue(table, L"Ivy College", 0)));
        }

    SECTION("Pairwise comparisons with more than two columns")
        {
        analysis.m_includeTests = false;
        analysis.m_includePairwise = true;
        const auto results = analysis.Run(dataset, warnings);
        REQUIRE(results.size() == 2);
        REQUIRE(warnings.size() == 1);
        CHECK(warnings.front().Contains(L"Colleges"));
        CHECK(warnings.front().Contains(L"pairwise comparisons"));
        // the pairs are still shown, without p-values
        const auto& table = *results[1].m_data;
        REQUIRE(table.GetRowCount() == 3);
        CHECK(GetRowLabel(table, L"Comparison", 0) == L"Central vs. St. Agnes");
        CHECK(GetRowLabel(table, L"Comparison", 1) == L"Central vs. West");
        CHECK(GetRowLabel(table, L"Comparison", 2) == L"St. Agnes vs. West");
        CHECK(std::isnan(GetValue(table, L"p-value", 0)));
        CHECK(std::isnan(GetValue(table, L"Holm-Adjusted p-value", 0)));
        }

    SECTION("Pairwise comparisons with fewer than two columns")
        {
        analysis.m_includeTests = false;
        analysis.m_includePairwise = true;
        analysis.m_minColumnTotal = 4;
        const auto results = analysis.Run(dataset, warnings);
        REQUIRE(results.size() == 2);
        REQUIRE(warnings.size() == 1);
        CHECK(warnings.front().Contains(L"pairwise comparisons"));
        // Central and St. Agnes are the only tested rows
        const auto& table = *results[1].m_data;
        REQUIRE(table.GetRowCount() == 1);
        CHECK(GetRowLabel(table, L"Comparison", 0) == L"Central vs. St. Agnes");
        CHECK(std::isnan(GetValue(table, L"p-value", 0)));
        }
    }

/* Expected values for the Cochran–Mantel–Haenszel tests are from this R code:

sections <- data.frame(
  term = c(rep(c("Fall 2023", "Spring 2024", "Fall 2024", "Spring 2025"), each = 6),
           NA, "Summer 2025"),
  modality = c(rep(c("Face-to-Face", "Face-to-Face", "Hybrid", "Hybrid", "Online", "Online"), 4),
               "Face-to-Face", "Online"),
  result = c(rep(c("Fail", "Pass"), 12), "Pass", "Pass"),
  students = c(10, 53, 5, 18, 11, 25,
               9, 51, 6, 20, 13, 26,
               10, 53, 4, 17, 19, 45,
               5, 29, 6, 22, 15, 27,
               7, 1))

report <- function(label, tab) {
  test <- mantelhaen.test(tab, correct = FALSE)
  cat("====", label, "====\n")
  print(sprintf("CMH     = %.17g", test$statistic))
  print(sprintf("df      = %d", as.integer(test$parameter)))
  print(sprintf("p       = %.17g", test$p.value))
  if (!is.null(test$estimate)) {
    print(sprintf("MH OR   = %.17g", test$estimate))
  }
}

# xtabs() drops the missing term, and mantelhaen.test() needs at least 2 per term
tab <- xtabs(students ~ modality + result + term, data = sections)
cat("left out (missing term):", sum(sections$students[is.na(sections$term)]), "\n")
cat("layers with fewer than 2:", names(which(apply(tab, 3, sum) < 2)), "\n")
tab <- tab[, , apply(tab, 3, sum) >= 2]
print(addmargins(xtabs(students ~ modality + result, data = sections)))
report("pass rates by term", tab)
# a minimum row total of 100 removes Hybrid
report("2x2 pass rates by term", tab[c("Face-to-Face", "Online"), , ])
*/
TEST_CASE("CrossTabulation: Cochran-Mantel-Haenszel tests", "[analyses][cross-tabulation]")
    {
    const Data::ColumnWithStringTable::StringTableType TERMS{
        { 0, L"Fall 2023" },   { 1, L"Spring 2024" }, { 2, L"Fall 2024" },
        { 3, L"Spring 2025" }, { 4, L"Summer 2025" }, { 9, L"" }
    };
    const Data::ColumnWithStringTable::StringTableType MODALITIES{
        { 0, L"Face-to-Face" }, { 1, L"Hybrid" }, { 2, L"Online" }, { 9, L"" }
    };
    const Data::ColumnWithStringTable::StringTableType RESULTS{ { 0, L"Fail" },
                                                                { 1, L"Pass" },
                                                                { 9, L"" } };
    Data::Dataset dataset;
    dataset.AddContinuousColumn(L"students");
    dataset.AddCategoricalColumn(L"term", TERMS);
    dataset.AddCategoricalColumn(L"modality", MODALITIES);
    dataset.AddCategoricalColumn(L"result", RESULTS);
    // Face-to-Face, Hybrid, and Online (Fail, then Pass) for each term
    const std::vector<std::vector<double>> termCounts{
        { 10, 53, 5, 18, 11, 25 }, // Fall 2023
        { 9, 51, 6, 20, 13, 26 },  // Spring 2024
        { 10, 53, 4, 17, 19, 45 }, // Fall 2024
        { 5, 29, 6, 22, 15, 27 }   // Spring 2025
    };
    for (size_t term = 0; term < termCounts.size(); ++term)
        {
        for (size_t cell = 0; cell < termCounts[term].size(); ++cell)
            {
            dataset.AddRow(Data::RowInfo{}
                               .Continuous({ termCounts[term][cell] })
                               .Categoricals({ static_cast<Data::GroupIdType>(term),
                                               static_cast<Data::GroupIdType>(cell / 2),
                                               static_cast<Data::GroupIdType>(cell % 2) }));
            }
        }
    // a missing term, and a term with one student, which the test leaves out
    dataset.AddRow(Data::RowInfo{}.Continuous({ 7 }).Categoricals({ 9, 0, 1 }));
    dataset.AddRow(Data::RowInfo{}.Continuous({ 1 }).Categoricals({ 4, 2, 1 }));

    CrossTabulation analysis;
    analysis.SetName(L"Pass Rates");
    analysis.SetSourceDatasetName(L"Sections");
    analysis.SetRowColumn(L"modality");
    analysis.SetColumnColumn(L"result");
    analysis.SetWeightColumn(L"students");
    analysis.SetLayerColumn(L"term");
    analysis.m_includeTests = true;
    std::vector<wxString> warnings;

    const auto checkWarnings = [&warnings]()
    {
        REQUIRE(warnings.size() == 2);
        CHECK(warnings[0].Contains(L"Pass Rates"));
        CHECK(warnings[0].Contains(L"7 observations"));
        CHECK(warnings[0].Contains(L"term"));
        CHECK(warnings[1].Contains(L"Pass Rates"));
        CHECK(warnings[1].Contains(L"1 layer"));
        CHECK(warnings[1].Contains(L"term"));
    };

    SECTION("Pass rates by term")
        {
        const auto results = analysis.Run(dataset, warnings);
        checkWarnings();
        REQUIRE(results.size() == 2);
        const auto& table = *results[1].m_data;
        REQUIRE(table.GetRowCount() == 5);
        CHECK(GetRowLabel(table, L"Statistic", 3) == L"Cochran–Mantel–Haenszel");
        CHECK(GetRowLabel(table, L"Statistic", 4) == L"N of Valid Cases");
        // CMH
        CHECK_THAT(GetValue(table, L"Value", 3), WithinAbs(15.366356829700901, 1e-9));
        CHECK_THAT(GetValue(table, L"df", 3), WithinAbs(2, 1e-9));
        CHECK_THAT(GetValue(table, L"p-value", 3), WithinAbs(0.00046050888194185629, 1e-12));
        // N, which includes the missing and small terms
        CHECK_THAT(GetValue(table, L"Value", 4), WithinAbs(507, 1e-9));
        }

    SECTION("2x2 pass rates by term")
        {
        analysis.m_minRowTotal = 100;
        const auto results = analysis.Run(dataset, warnings);
        checkWarnings();
        REQUIRE(results.size() == 2);
        const auto& table = *results[1].m_data;
        REQUIRE(table.GetRowCount() == 6);
        CHECK(GetRowLabel(table, L"Statistic", 3) == L"Cochran–Mantel–Haenszel");
        CHECK(GetRowLabel(table, L"Statistic", 4) == L"Mantel–Haenszel Common Odds Ratio");
        CHECK(GetRowLabel(table, L"Statistic", 5) == L"N of Valid Cases");
        // CMH
        CHECK_THAT(GetValue(table, L"Value", 3), WithinAbs(14.831881588490468, 1e-9));
        CHECK_THAT(GetValue(table, L"df", 3), WithinAbs(1, 1e-9));
        CHECK_THAT(GetValue(table, L"p-value", 3), WithinAbs(0.00011753172190792367, 1e-12));
        // MH OR, which has no df or p-value
        CHECK_THAT(GetValue(table, L"Value", 4), WithinAbs(0.38906351487686719, 1e-9));
        CHECK(std::isnan(GetValue(table, L"df", 4)));
        CHECK(std::isnan(GetValue(table, L"p-value", 4)));
        // N, without Hybrid
        CHECK_THAT(GetValue(table, L"Value", 5), WithinAbs(409, 1e-9));
        }

    SECTION("No layer rows without a layer")
        {
        analysis.SetLayerColumn(wxString{});
        const auto results = analysis.Run(dataset, warnings);
        REQUIRE(results.size() == 2);
        CHECK(results[1].m_data->GetRowCount() == 4);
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

    SECTION("A missing or continuous layer column throws")
        {
        auto analysis = MakeAnalysis();
        analysis.SetLayerColumn(L"nope");
        CHECK_THROWS_AS(analysis.Run(dataset, warnings), std::runtime_error);
        analysis.SetLayerColumn(L"year");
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
        CHECK_FALSE(analysis.m_includeTests);
        CHECK_FALSE(analysis.m_includeResiduals);
        CHECK_FALSE(analysis.m_includePairwise);
        }

    SECTION("Options are saved and loaded")
        {
        auto analysis = MakeAnalysis();
        analysis.m_cellValues = CrossTabValue::ColumnPercentage;
        analysis.m_showTotals = false;
        analysis.m_minRowTotal = 5;
        analysis.m_minColumnTotal = 2;
        analysis.SetWeightColumn(L"year");
        analysis.SetLayerColumn(L"hs");
        analysis.m_includeTests = true;
        analysis.m_includeResiduals = true;
        analysis.m_includePairwise = true;

        auto node = wxSimpleJSON::Create(wxSimpleJSON::JSONType::IS_OBJECT, true);
        analysis.SaveOptions(node);

        CrossTabulation loaded;
        loaded.LoadOptions(node);
        CHECK(loaded.GetRowColumn() == L"hs");
        CHECK(loaded.GetColumnColumn() == L"college");
        CHECK(loaded.GetWeightColumn() == L"year");
        CHECK(loaded.GetLayerColumn() == L"hs");
        CHECK(loaded.m_cellValues == CrossTabValue::ColumnPercentage);
        CHECK_FALSE(loaded.m_showTotals);
        CHECK(loaded.m_minRowTotal == 5);
        CHECK(loaded.m_minColumnTotal == 2);
        CHECK(loaded.m_includeTests);
        CHECK(loaded.m_includeResiduals);
        CHECK(loaded.m_includePairwise);
        }

    SECTION("Missing and unknown options load as the defaults")
        {
        auto node =
            wxSimpleJSON::Create(LR"({ "cell-values": "nope", "min-row-total": -3 })", true);
        CrossTabulation loaded;
        loaded.LoadOptions(node);
        CHECK(loaded.GetRowColumn().empty());
        CHECK(loaded.GetWeightColumn().empty());
        CHECK(loaded.GetLayerColumn().empty());
        CHECK(loaded.m_cellValues == CrossTabValue::Count);
        CHECK(loaded.m_showTotals);
        CHECK(loaded.m_minRowTotal == 0);
        CHECK(loaded.m_minColumnTotal == 0);
        CHECK_FALSE(loaded.m_includeTests);
        CHECK_FALSE(loaded.m_includeResiduals);
        CHECK_FALSE(loaded.m_includePairwise);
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

TEST_CASE("ReportBuilder page tables show chi-square tests",
          "[reportbuilder][analyses][cross-tabulation]")
    {
    wxLogNull noLog;
    const wxString tempDir{ wxFileName::GetTempDir() + wxFileName::GetPathSeparator() };
    const wxString csvPath{ tempDir + L"wisteria-crosstab-tests-test.csv" };
    const wxString configPath{ tempDir + L"wisteria-crosstab-tests-test.json" };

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
  "name": "Cross tab tests test",
  "datasets": [
    {
      "name": "Students",
      "path": "wisteria-crosstab-tests-test.csv",
      "categorical-columns": [ { "name": "School" }, { "name": "College" } ]
    }
  ],
  "analyses": [
    {
      "type": "cross-tabulation",
      "name": "Colleges by school",
      "dataset": "Students",
      "variables": { "row": "School", "column": "College" },
      "tests": true
    }
  ],
  "pages": [
    {
      "rows": [
        {
          "items": [
            {
              "type": "table",
              "dataset": "Colleges by school - Chi-Square Tests",
              "variables": "{{Everything()}}"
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
    auto* table = dynamic_cast<Graphs::Table*>(pages.front()->GetFixedObject(0, 0).get());
    REQUIRE(table != nullptr);
    // the header row, then Pearson, Likelihood Ratio, Cramér's V, and N
    REQUIRE(table->GetRowCount() == 5);
    // Statistic, Value, df, and p-value
    REQUIRE(table->GetColumnCount() == 4);

    //            State U  Tech
    //   Central        2     1
    //   West           0     2
    // Pearson is 20/9, shown with 4 decimal places
    CHECK(table->GetCell(1, 1).GetDisplayValue() == L"2.2222");
    // whole numbers have no decimal places
    CHECK(table->GetCell(1, 2).GetDisplayValue() == L"1");
    CHECK(table->GetCell(4, 1).GetDisplayValue() == L"5");
    // Cramér's V has no df
    CHECK(table->GetCell(3, 2).GetDisplayValue().empty());
    // Pearson's p-value (about 0.136) isn't significant, so it has no stars
    CHECK(table->GetCell(1, 3).GetDisplayValue() == L"0.1360");
    }

TEST_CASE("ReportBuilder page tables show tiny p-values as a bound",
          "[reportbuilder][analyses][cross-tabulation]")
    {
    wxLogNull noLog;
    const wxString tempDir{ wxFileName::GetTempDir() + wxFileName::GetPathSeparator() };
    const wxString csvPath{ tempDir + L"wisteria-crosstab-tiny-p-test.csv" };
    const wxString configPath{ tempDir + L"wisteria-crosstab-tiny-p-test.json" };

        {
        wxFile csvFile{ csvPath, wxFile::write };
        REQUIRE(csvFile.IsOpened());
        csvFile.Write(L"School,College,Students\nCentral,State U,100\nCentral,Tech,5\n"
                      "West,State U,5\nWest,Tech,100\n");
        }
        {
        wxFile configFile{ configPath, wxFile::write };
        REQUIRE(configFile.IsOpened());
        configFile.Write(LR"({
  "name": "Cross tab tiny p-value test",
  "datasets": [
    {
      "name": "Students",
      "path": "wisteria-crosstab-tiny-p-test.csv",
      "categorical-columns": [ { "name": "School" }, { "name": "College" } ],
      "continuous-columns": [ "Students" ]
    }
  ],
  "analyses": [
    {
      "type": "cross-tabulation",
      "name": "Colleges by school",
      "dataset": "Students",
      "variables": { "row": "School", "column": "College", "weight": "Students" },
      "tests": true
    }
  ],
  "pages": [
    {
      "rows": [
        {
          "items": [
            {
              "type": "table",
              "dataset": "Colleges by school - Chi-Square Tests",
              "variables": "{{Everything()}}"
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
    auto* table = dynamic_cast<Graphs::Table*>(pages.front()->GetFixedObject(0, 0).get());
    REQUIRE(table != nullptr);
    REQUIRE(table->GetRowCount() == 5);
    REQUIRE(table->GetColumnCount() == 4);

    // the p-values (about 1e-39) are below what 4 decimal places can show,
    // and are significant below 0.001
    CHECK(table->GetCell(1, 3).GetDisplayValue() == L"< 0.0001 ***");
    CHECK(table->GetCell(2, 3).GetDisplayValue() == L"< 0.0001 ***");
    // the other values are shown as numbers
    CHECK(table->GetCell(1, 2).GetDisplayValue() == L"1");
    // Cramér's V has no p-value
    CHECK(table->GetCell(3, 3).GetDisplayValue().empty());
    }

TEST_CASE("ReportBuilder page tables show adjusted residuals with stars",
          "[reportbuilder][analyses][cross-tabulation]")
    {
    wxLogNull noLog;
    const wxString tempDir{ wxFileName::GetTempDir() + wxFileName::GetPathSeparator() };
    const wxString csvPath{ tempDir + L"wisteria-crosstab-residuals-test.csv" };
    const wxString configPath{ tempDir + L"wisteria-crosstab-residuals-test.json" };

        {
        // the same counts as the "Residuals match R" section above
        wxFile csvFile{ csvPath, wxFile::write };
        REQUIRE(csvFile.IsOpened());
        csvFile.Write(L"Modality,Result,Students\nFace-to-Face,Fail,34\nFace-to-Face,Pass,186\n"
                      "Hybrid,Fail,21\nHybrid,Pass,77\nOnline,Fail,58\nOnline,Pass,123\n");
        }
        {
        wxFile configFile{ configPath, wxFile::write };
        REQUIRE(configFile.IsOpened());
        configFile.Write(LR"({
  "name": "Cross tab residuals test",
  "datasets": [
    {
      "name": "Sections",
      "path": "wisteria-crosstab-residuals-test.csv",
      "categorical-columns": [ { "name": "Modality" }, { "name": "Result" } ],
      "continuous-columns": [ "Students" ]
    }
  ],
  "analyses": [
    {
      "type": "cross-tabulation",
      "name": "Pass rates",
      "dataset": "Sections",
      "variables": { "row": "Modality", "column": "Result", "weight": "Students" },
      "residuals": true
    }
  ],
  "pages": [
    {
      "rows": [
        {
          "items": [
            {
              "type": "table",
              "dataset": "Pass rates - Adjusted Residuals",
              "variables": "{{Everything()}}"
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
    auto* table = dynamic_cast<Graphs::Table*>(pages.front()->GetFixedObject(0, 0).get());
    REQUIRE(table != nullptr);
    // the header row, then Face-to-Face, Hybrid, and Online
    REQUIRE(table->GetRowCount() == 4);
    // Modality, Fail, and Pass
    REQUIRE(table->GetColumnCount() == 3);

    // significant residuals (beyond ±3.29) are text with stars, using 2 decimal places
    CHECK(table->GetCell(1, 1).GetDisplayValue() == L"-3.41 ***");
    CHECK(table->GetCell(1, 2).GetDisplayValue() == L"3.41 ***");
    CHECK(table->GetCell(3, 1).GetDisplayValue() == L"3.78 ***");
    CHECK(table->GetCell(3, 2).GetDisplayValue() == L"-3.78 ***");
    // Hybrid's residuals aren't significant, so they are numbers without stars
    CHECK(table->GetCell(2, 1).GetDisplayValue() == L"-0.32");
    CHECK(table->GetCell(2, 2).GetDisplayValue() == L"0.32");
    }
