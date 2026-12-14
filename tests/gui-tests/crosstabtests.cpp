///////////////////////////////////////////////////////////////////////////////
// Name:        crosstabtests.cpp
// Purpose:     Tests for CrossTabulation tallying, sorting, totals, and percentages
// Author:      Blake Madden
// Copyright:   (c) 2026 Blake Madden
// License:     3-Clause BSD license
///////////////////////////////////////////////////////////////////////////////

#include "../../src/data/crosstab.h"
#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>
#include <limits>
#include <memory>
#include <stdexcept>
#include <vector>

using namespace Wisteria;
using namespace Wisteria::Data;
using Catch::Matchers::WithinAbs;

namespace
    {
    // string tables shared by the test datasets (an empty label is missing data)
    const ColumnWithStringTable::StringTableType HIGH_SCHOOLS{
        { 0, L"West" }, { 1, L"central" }, { 2, L"St. Agnes" }, { 3, L"Central" }, { 9, L"" }
    };
    const ColumnWithStringTable::StringTableType COLLEGES{
        { 0, L"State U" }, { 1, L"Ivy College" }, { 2, L"Tech" }, { 9, L"" }
    };
    const ColumnWithStringTable::StringTableType SCHOOL_TYPES{ { 0, L"Public" },
                                                               { 1, L"Private" },
                                                               { 9, L"" } };

    struct Student
        {
        GroupIdType m_highSchool{ 0 };
        GroupIdType m_highSchoolType{ 0 };
        GroupIdType m_college{ 0 };
        GroupIdType m_collegeType{ 0 };
        double m_score{ 0 };
        };

    // columns: hs, hs_type, college, college_type (categorical) and score (continuous)
    [[nodiscard]]
    std::shared_ptr<Dataset> MakeStudentDataset(const std::vector<Student>& students)
        {
        auto dataset = std::make_shared<Dataset>();
        dataset->AddContinuousColumn(L"score");
        dataset->AddCategoricalColumn(L"hs", HIGH_SCHOOLS);
        dataset->AddCategoricalColumn(L"hs_type", SCHOOL_TYPES);
        dataset->AddCategoricalColumn(L"college", COLLEGES);
        dataset->AddCategoricalColumn(L"college_type", SCHOOL_TYPES);
        for (const auto& student : students)
            {
            dataset->AddRow(RowInfo()
                                .Continuous({ student.m_score })
                                .Categoricals({ student.m_highSchool, student.m_highSchoolType,
                                                student.m_college, student.m_collegeType }));
            }
        return dataset;
        }

    // high school codes: 0 West, 1 central, 2 St. Agnes, 3 Central
    // college codes: 0 State U, 1 Ivy College, 2 Tech
    // type codes: 0 Public, 1 Private
    //
    //              Ivy College  State U  Tech | Total
    //   Central              1        2     0 |     3
    //   St. Agnes            3        0     0 |     3
    //   West                 0        1     1 |     2
    //   Total                4        3     1 |     8
    [[nodiscard]]
    std::vector<Student> SampleStudents()
        {
        return {
            { 3, 0, 0, 0, 2020 }, // Central (Public) -> State U (Public)
            { 3, 0, 0, 0, 2021 }, // Central (Public) -> State U (Public)
            { 3, 0, 1, 1, 2020 }, // Central (Public) -> Ivy College (Private)
            { 2, 1, 1, 1, 2021 }, // St. Agnes (Private) -> Ivy College (Private)
            { 2, 1, 1, 1, 2022 }, // St. Agnes (Private) -> Ivy College (Private)
            { 2, 1, 1, 1, 2022 }, // St. Agnes (Private) -> Ivy College (Private)
            { 0, 0, 2, 0, 2020 }, // West (Public) -> Tech (Public)
            { 0, 0, 0, 0, 2021 }  // West (Public) -> State U (Public)
        };
        }
    } // namespace

TEST_CASE("CrossTabulation tallies combinations", "[data][crosstab]")
    {
    CrossTabulation crossTab;
    crossTab.SetData(*MakeStudentDataset(SampleStudents()), L"hs", L"college");

    // rows and columns sorted alphabetically
    REQUIRE(crossTab.GetRowCount() == 3);
    CHECK(crossTab.GetRowLabel(0) == L"Central");
    CHECK(crossTab.GetRowLabel(1) == L"St. Agnes");
    CHECK(crossTab.GetRowLabel(2) == L"West");
    REQUIRE(crossTab.GetColumnCount() == 3);
    CHECK(crossTab.GetColumnLabel(0) == L"Ivy College");
    CHECK(crossTab.GetColumnLabel(1) == L"State U");
    CHECK(crossTab.GetColumnLabel(2) == L"Tech");
    CHECK_FALSE(crossTab.IsRowGrouped());
    CHECK_FALSE(crossTab.IsColumnGrouped());
    CHECK(crossTab.GetRowGroupLabel(0).empty());

    CHECK(crossTab.GetCount(0, 0) == 1);
    CHECK(crossTab.GetCount(0, 1) == 2);
    CHECK(crossTab.GetCount(0, 2) == 0);
    CHECK(crossTab.GetCount(1, 0) == 3);
    CHECK(crossTab.GetCount(1, 1) == 0);
    CHECK(crossTab.GetCount(1, 2) == 0);
    CHECK(crossTab.GetCount(2, 0) == 0);
    CHECK(crossTab.GetCount(2, 1) == 1);
    CHECK(crossTab.GetCount(2, 2) == 1);

    CHECK(crossTab.GetRowTotal(0) == 3);
    CHECK(crossTab.GetRowTotal(1) == 3);
    CHECK(crossTab.GetRowTotal(2) == 2);
    CHECK(crossTab.GetColumnTotal(0) == 4);
    CHECK(crossTab.GetColumnTotal(1) == 3);
    CHECK(crossTab.GetColumnTotal(2) == 1);
    CHECK(crossTab.GetGrandTotal() == 8);

    // empty cells are not counted toward the lowest count
    CHECK(crossTab.GetMinCount() == 1);
    CHECK(crossTab.GetMaxCount() == 3);

    // counts are the default cell values
    CHECK(crossTab.GetCellValues() == CrossTabValue::Count);
    CHECK_THAT(crossTab.GetCellValue(1, 0), WithinAbs(3, 1e-9));
    CHECK_THAT(crossTab.GetMinCellValue(), WithinAbs(1, 1e-9));
    CHECK_THAT(crossTab.GetMaxCellValue(), WithinAbs(3, 1e-9));
    }

TEST_CASE("CrossTabulation out-of-range indices", "[data][crosstab]")
    {
    CrossTabulation crossTab;
    crossTab.SetData(*MakeStudentDataset(SampleStudents()), L"hs", L"college");

    CHECK(crossTab.GetCount(99, 0) == 0);
    CHECK(crossTab.GetCount(0, 99) == 0);
    CHECK_THAT(crossTab.GetCellValue(99, 0), WithinAbs(0, 1e-9));
    CHECK(crossTab.GetRowTotal(99) == 0);
    CHECK(crossTab.GetColumnTotal(99) == 0);
    CHECK(crossTab.GetRowLabel(99).empty());
    CHECK(crossTab.GetColumnLabel(99).empty());
    CHECK(crossTab.GetRowGroupLabel(99).empty());
    CHECK(crossTab.GetColumnGroupLabel(99).empty());
    }

TEST_CASE("CrossTabulation sorts ignoring case, with ties broken by case", "[data][crosstab]")
    {
    CrossTabulation crossTab;
    crossTab.SetData(*MakeStudentDataset({ { 0, 0, 0, 0, 0 },    // West
                                           { 1, 0, 0, 0, 0 },    // central
                                           { 2, 1, 0, 0, 0 },    // St. Agnes
                                           { 3, 0, 0, 0, 0 },    // Central
                                           { 1, 0, 0, 0, 0 } }), // central
                     L"hs", L"college");

    // "central" and "Central" sort together, ahead of "St. Agnes",
    // with the uppercase spelling first
    REQUIRE(crossTab.GetRowCount() == 4);
    CHECK(crossTab.GetRowLabel(0) == L"Central");
    CHECK(crossTab.GetRowLabel(1) == L"central");
    CHECK(crossTab.GetRowLabel(2) == L"St. Agnes");
    CHECK(crossTab.GetRowLabel(3) == L"West");

    // the two spellings are tallied separately
    CHECK(crossTab.GetCount(0, 0) == 1);
    CHECK(crossTab.GetCount(1, 0) == 2);
    }

TEST_CASE("CrossTabulation continuous columns", "[data][crosstab]")
    {
    CrossTabulation crossTab;
    crossTab.SetData(
        *MakeStudentDataset({ { 0, 0, 0, 0, 100 },
                              { 0, 0, 0, 0, 9 },
                              { 0, 0, 1, 0, 10 },
                              { 0, 0, 1, 0, 0.1 + 0.2 },
                              { 0, 0, 0, 0, 0.3 },
                              { 0, 0, 0, 0, std::numeric_limits<double>::quiet_NaN() } }),
        L"score", L"college");

    // sorted numerically (not as strings), and values that round to the
    // same label are the same row
    REQUIRE(crossTab.GetRowCount() == 4);
    CHECK(crossTab.GetRowLabel(0) == L"0.3");
    CHECK(crossTab.GetRowLabel(1) == L"9");
    CHECK(crossTab.GetRowLabel(2) == L"10");
    CHECK(crossTab.GetRowLabel(3) == L"100");

    // 0.1 + 0.2 (Ivy College) and 0.3 (State U)
    CHECK(crossTab.GetRowTotal(0) == 2);
    CHECK(crossTab.GetCount(0, 0) == 1);
    CHECK(crossTab.GetCount(0, 1) == 1);

    // the NaN is not counted
    CHECK(crossTab.GetGrandTotal() == 5);
    }

TEST_CASE("CrossTabulation without a column variable", "[data][crosstab]")
    {
    CrossTabulation crossTab;
    crossTab.SetData(*MakeStudentDataset(SampleStudents()), L"college", wxString{});

    // one unlabeled column, so each row's total is its value's count
    REQUIRE(crossTab.GetColumnCount() == 1);
    CHECK(crossTab.GetColumnLabel(0).empty());
    REQUIRE(crossTab.GetRowCount() == 3);
    CHECK(crossTab.GetRowLabel(0) == L"Ivy College");
    CHECK(crossTab.GetRowTotal(0) == 4);
    CHECK(crossTab.GetRowLabel(1) == L"State U");
    CHECK(crossTab.GetRowTotal(1) == 3);
    CHECK(crossTab.GetRowLabel(2) == L"Tech");
    CHECK(crossTab.GetRowTotal(2) == 1);
    CHECK(crossTab.GetColumnTotal(0) == 8);
    CHECK(crossTab.GetGrandTotal() == 8);
    }

TEST_CASE("CrossTabulation missing data", "[data][crosstab]")
    {
    SECTION("Missing row value")
        {
        CrossTabulation crossTab;
        crossTab.SetData(*MakeStudentDataset({ { 0, 0, 0, 0, 0 },    // West -> State U
                                               { 9, 0, 2, 0, 0 } }), // (missing) -> Tech
                         L"hs", L"college");

        // the observation isn't counted, but its college is still a column
        REQUIRE(crossTab.GetRowCount() == 1);
        CHECK(crossTab.GetRowLabel(0) == L"West");
        REQUIRE(crossTab.GetColumnCount() == 2);
        CHECK(crossTab.GetColumnLabel(0) == L"State U");
        CHECK(crossTab.GetColumnLabel(1) == L"Tech");
        CHECK(crossTab.GetCount(0, 1) == 0);
        CHECK(crossTab.GetColumnTotal(1) == 0);
        CHECK(crossTab.GetGrandTotal() == 1);
        }

    SECTION("Missing values included")
        {
        CrossTabulation crossTab;
        CHECK_FALSE(crossTab.IsIncludingMissing());
        crossTab.IncludeMissing(true);
        crossTab.SetData(*MakeStudentDataset({ { 0, 0, 0, 0, 0 },    // West -> State U
                                               { 9, 0, 2, 0, 0 },    // (missing) -> Tech
                                               { 9, 0, 9, 0, 0 },    // (missing) -> (missing)
                                               { 3, 0, 9, 0, 0 } }), // Central -> (missing)
                         L"hs", L"college");

        // Missing goes after the other values
        REQUIRE(crossTab.GetRowCount() == 3);
        CHECK(crossTab.GetRowLabel(0) == L"Central");
        CHECK(crossTab.GetRowLabel(1) == L"West");
        CHECK(crossTab.GetRowLabel(2) == L"Missing");
        CHECK_FALSE(crossTab.IsRowMissing(1));
        CHECK(crossTab.IsRowMissing(2));
        REQUIRE(crossTab.GetColumnCount() == 3);
        CHECK(crossTab.GetColumnLabel(0) == L"State U");
        CHECK(crossTab.GetColumnLabel(1) == L"Tech");
        CHECK(crossTab.GetColumnLabel(2) == L"Missing");
        CHECK(crossTab.IsColumnMissing(2));
        CHECK_FALSE(crossTab.IsColumnMissing(99));

        CHECK(crossTab.GetCount(0, 2) == 1);
        CHECK(crossTab.GetCount(2, 1) == 1);
        CHECK(crossTab.GetCount(2, 2) == 1);
        CHECK(crossTab.GetRowTotal(2) == 2);
        CHECK(crossTab.GetColumnTotal(2) == 2);
        CHECK(crossTab.GetGrandTotal() == 4);
        }

    SECTION("Missing continuous values included")
        {
        CrossTabulation crossTab;
        crossTab.IncludeMissing(true);
        crossTab.SetData(
            *MakeStudentDataset({ { 0, 0, 0, 0, std::numeric_limits<double>::quiet_NaN() },
                                  { 0, 0, 0, 0, 100 },
                                  { 0, 0, 0, 0, 5 } }),
            L"score", L"college");

        // sorted numerically, with Missing last
        REQUIRE(crossTab.GetRowCount() == 3);
        CHECK(crossTab.GetRowLabel(0) == L"5");
        CHECK(crossTab.GetRowLabel(1) == L"100");
        CHECK(crossTab.GetRowLabel(2) == L"Missing");
        CHECK(crossTab.GetGrandTotal() == 3);
        }

    SECTION("Missing values go last within their group")
        {
        CrossTabulation crossTab;
        crossTab.IncludeMissing(true);
        crossTab.SetData(*MakeStudentDataset({ { 9, 0, 0, 0, 0 },    // (missing) (Public)
                                               { 0, 0, 0, 0, 0 },    // West (Public)
                                               { 2, 1, 0, 0, 0 } }), // St. Agnes (Private)
                         L"hs", L"college", L"hs_type");

        REQUIRE(crossTab.GetRowCount() == 3);
        CHECK(crossTab.GetRowGroupLabel(0) == L"Private");
        CHECK(crossTab.GetRowLabel(0) == L"St. Agnes");
        CHECK(crossTab.GetRowGroupLabel(1) == L"Public");
        CHECK(crossTab.GetRowLabel(1) == L"West");
        CHECK(crossTab.GetRowGroupLabel(2) == L"Public");
        CHECK(crossTab.GetRowLabel(2) == L"Missing");
        }

    SECTION("Missing group value goes last")
        {
        CrossTabulation crossTab;
        crossTab.SetData(*MakeStudentDataset({ { 3, 9, 0, 0, 0 },    // Central (no type)
                                               { 0, 0, 0, 0, 0 },    // West (Public)
                                               { 2, 1, 0, 0, 0 } }), // St. Agnes (Private)
                         L"hs", L"college", L"hs_type");

        CHECK(crossTab.IsRowGrouped());
        CHECK_FALSE(crossTab.IsColumnGrouped());
        REQUIRE(crossTab.GetRowCount() == 3);
        CHECK(crossTab.GetRowGroupLabel(0) == L"Private");
        CHECK(crossTab.GetRowLabel(0) == L"St. Agnes");
        CHECK(crossTab.GetRowGroupLabel(1) == L"Public");
        CHECK(crossTab.GetRowLabel(1) == L"West");
        CHECK(crossTab.GetRowGroupLabel(2).empty());
        CHECK(crossTab.GetRowLabel(2) == L"Central");
        CHECK(crossTab.GetGrandTotal() == 3);
        }

    SECTION("No observations")
        {
        CrossTabulation crossTab;
        crossTab.SetData(*MakeStudentDataset({}), L"hs", L"college");
        CHECK(crossTab.GetRowCount() == 0);
        CHECK(crossTab.GetColumnCount() == 0);
        CHECK(crossTab.GetGrandTotal() == 0);
        CHECK(crossTab.GetMinCount() == 0);
        CHECK(crossTab.GetMaxCount() == 0);
        }
    }

TEST_CASE("CrossTabulation keeps same-named values in different groups apart", "[data][crosstab]")
    {
    auto students = SampleStudents();
    // a private school also named "Central"
    students.push_back({ 3, 1, 1, 1, 0 });
    students.push_back({ 3, 1, 1, 1, 0 });

    CrossTabulation crossTab;
    crossTab.SetData(*MakeStudentDataset(students), L"hs", L"college", L"hs_type", L"college_type");

    // groups sorted alphabetically, then values within each group
    REQUIRE(crossTab.GetRowCount() == 4);
    CHECK(crossTab.GetRowGroupLabel(0) == L"Private");
    CHECK(crossTab.GetRowLabel(0) == L"Central");
    CHECK(crossTab.GetRowGroupLabel(1) == L"Private");
    CHECK(crossTab.GetRowLabel(1) == L"St. Agnes");
    CHECK(crossTab.GetRowGroupLabel(2) == L"Public");
    CHECK(crossTab.GetRowLabel(2) == L"Central");
    CHECK(crossTab.GetRowGroupLabel(3) == L"Public");
    CHECK(crossTab.GetRowLabel(3) == L"West");

    REQUIRE(crossTab.GetColumnCount() == 3);
    CHECK(crossTab.GetColumnGroupLabel(0) == L"Private");
    CHECK(crossTab.GetColumnLabel(0) == L"Ivy College");
    CHECK(crossTab.GetColumnGroupLabel(1) == L"Public");
    CHECK(crossTab.GetColumnLabel(1) == L"State U");

    // private Central and public Central are tallied separately
    CHECK(crossTab.GetCount(0, 0) == 2);
    CHECK(crossTab.GetCount(2, 0) == 1);
    CHECK(crossTab.GetCount(2, 1) == 2);
    }

TEST_CASE("CrossTabulation percentages", "[data][crosstab]")
    {
    CrossTabulation crossTab;
    crossTab.SetData(*MakeStudentDataset(SampleStudents()), L"hs", L"college");

    SECTION("Row percentages")
        {
        crossTab.SetCellValues(CrossTabValue::RowPercentage);
        // Central: 1 of 3 to Ivy College, 2 of 3 to State U
        CHECK_THAT(crossTab.GetCellValue(0, 0), WithinAbs(100.0 / 3, 1e-9));
        CHECK_THAT(crossTab.GetCellValue(0, 1), WithinAbs(200.0 / 3, 1e-9));
        CHECK_THAT(crossTab.GetCellValue(0, 2), WithinAbs(0, 1e-9));
        // St. Agnes: all to Ivy College
        CHECK_THAT(crossTab.GetCellValue(1, 0), WithinAbs(100, 1e-9));
        // West: 1 of 2 to each
        CHECK_THAT(crossTab.GetCellValue(2, 1), WithinAbs(50, 1e-9));
        CHECK_THAT(crossTab.GetMinCellValue(), WithinAbs(100.0 / 3, 1e-9));
        CHECK_THAT(crossTab.GetMaxCellValue(), WithinAbs(100, 1e-9));
        }

    SECTION("Column percentages")
        {
        crossTab.SetCellValues(CrossTabValue::ColumnPercentage);
        // Ivy College: 1 of 4 from Central, 3 of 4 from St. Agnes
        CHECK_THAT(crossTab.GetCellValue(0, 0), WithinAbs(25, 1e-9));
        CHECK_THAT(crossTab.GetCellValue(1, 0), WithinAbs(75, 1e-9));
        // Tech: all from West
        CHECK_THAT(crossTab.GetCellValue(2, 2), WithinAbs(100, 1e-9));
        }

    SECTION("Total percentages")
        {
        crossTab.SetCellValues(CrossTabValue::TotalPercentage);
        // St. Agnes -> Ivy College is 3 of 8
        CHECK_THAT(crossTab.GetCellValue(1, 0), WithinAbs(37.5, 1e-9));
        CHECK_THAT(crossTab.GetCellValue(2, 2), WithinAbs(12.5, 1e-9));
        }

    // the totals and counts are always counts
    CHECK(crossTab.GetCount(1, 0) == 3);
    CHECK(crossTab.GetRowTotal(0) == 3);
    CHECK(crossTab.GetColumnTotal(0) == 4);
    CHECK(crossTab.GetGrandTotal() == 8);
    CHECK(crossTab.GetMinCount() == 1);
    CHECK(crossTab.GetMaxCount() == 3);
    }

TEST_CASE("CrossTabulation minimum totals", "[data][crosstab]")
    {
    const auto dataset = MakeStudentDataset(SampleStudents());

    SECTION("Minimum row total")
        {
        CrossTabulation crossTab;
        crossTab.SetData(*dataset, L"hs", L"college");
        crossTab.SetMinimumRowTotal(3);
        CHECK(crossTab.GetMinimumRowTotal() == 3);

        // West (2) is removed, which leaves Tech as an empty column
        REQUIRE(crossTab.GetRowCount() == 2);
        CHECK(crossTab.GetRowLabel(0) == L"Central");
        CHECK(crossTab.GetRowLabel(1) == L"St. Agnes");
        REQUIRE(crossTab.GetColumnCount() == 3);
        CHECK(crossTab.GetColumnTotal(1) == 2);
        CHECK(crossTab.GetColumnTotal(2) == 0);
        CHECK(crossTab.GetGrandTotal() == 6);
        }

    SECTION("Removing rows and columns cascades")
        {
        CrossTabulation crossTab;
        crossTab.SetData(*dataset, L"hs", L"college");
        // 1st pass: West (2) and Tech (1) are removed
        // 2nd pass: State U drops to 2 and is removed
        // 3rd pass: Central drops to 1 and is removed
        crossTab.SetMinimumRowTotal(3);
        crossTab.SetMinimumColumnTotal(3);

        REQUIRE(crossTab.GetRowCount() == 1);
        CHECK(crossTab.GetRowLabel(0) == L"St. Agnes");
        REQUIRE(crossTab.GetColumnCount() == 1);
        CHECK(crossTab.GetColumnLabel(0) == L"Ivy College");
        CHECK(crossTab.GetCount(0, 0) == 3);
        CHECK(crossTab.GetGrandTotal() == 3);
        }

    SECTION("Percentages are of the remaining cells")
        {
        CrossTabulation crossTab;
        crossTab.SetData(*dataset, L"hs", L"college");
        crossTab.SetCellValues(CrossTabValue::TotalPercentage);
        crossTab.SetMinimumRowTotal(3);
        // St. Agnes -> Ivy College is 3 of the remaining 6
        CHECK_THAT(crossTab.GetCellValue(1, 0), WithinAbs(50, 1e-9));
        }

    SECTION("Lowering the minimum brings rows back")
        {
        CrossTabulation crossTab;
        crossTab.SetData(*dataset, L"hs", L"college");
        crossTab.SetMinimumRowTotal(3);
        REQUIRE(crossTab.GetRowCount() == 2);
        crossTab.SetMinimumRowTotal(0);
        CHECK(crossTab.GetRowCount() == 3);
        CHECK(crossTab.GetGrandTotal() == 8);
        }
    }

TEST_CASE("CrossTabulation keeps its options across new data", "[data][crosstab]")
    {
    CrossTabulation crossTab;
    crossTab.SetCellValues(CrossTabValue::RowPercentage);
    crossTab.SetMinimumRowTotal(3);
    crossTab.SetData(*MakeStudentDataset(SampleStudents()), L"hs", L"college");

    CHECK(crossTab.GetRowCount() == 2);
    CHECK_THAT(crossTab.GetCellValue(1, 0), WithinAbs(100, 1e-9));

    crossTab.Clear();
    CHECK(crossTab.GetRowCount() == 0);
    CHECK(crossTab.GetColumnCount() == 0);
    CHECK(crossTab.GetGrandTotal() == 0);
    CHECK(crossTab.GetCellValues() == CrossTabValue::RowPercentage);
    CHECK(crossTab.GetMinimumRowTotal() == 3);
    }

TEST_CASE("CrossTabulation missing columns throw", "[data][crosstab]")
    {
    const auto dataset = MakeStudentDataset(SampleStudents());
    CrossTabulation crossTab;
    CHECK_THROWS_AS(crossTab.SetData(*dataset, L"nope", L"college"), std::runtime_error);
    CHECK_THROWS_AS(crossTab.SetData(*dataset, L"hs", L"nope"), std::runtime_error);
    CHECK_THROWS_AS(crossTab.SetData(*dataset, L"hs", L"college", L"nope"), std::runtime_error);
    CHECK_THROWS_AS(crossTab.SetData(*dataset, L"hs", L"college", {}, L"nope"), std::runtime_error);
    // a group column must be categorical
    CHECK_THROWS_AS(crossTab.SetData(*dataset, L"hs", L"college", L"score"), std::runtime_error);
    // a weight column must be continuous
    CHECK_THROWS_AS(crossTab.SetData(*dataset, L"hs", L"college", {}, {}, L"nope"),
                    std::runtime_error);
    CHECK_THROWS_AS(crossTab.SetData(*dataset, L"hs", L"college", {}, {}, L"hs_type"),
                    std::runtime_error);
    }

TEST_CASE("CrossTabulation weights", "[data][crosstab]")
    {
    SECTION("Weights are added instead of counting each row once")
        {
        // the score column is the weight
        //              Ivy College  State U  Tech | Total
        //   Central              3       12     0 |    15
        //   St. Agnes            5        0     0 |     5
        //   Total                8       12     0 |    20
        CrossTabulation crossTab;
        crossTab.SetData(
            *MakeStudentDataset({
                { 3, 0, 0, 0, 10 },                                       // Central -> State U
                { 3, 0, 0, 0, 2.4 },                                      // Central -> State U
                { 3, 0, 1, 1, 3 },                                        // Central -> Ivy College
                { 2, 1, 1, 1, 5 },                                        // St. Agnes -> Ivy College
                { 2, 1, 0, 0, 0 },                                        // St. Agnes -> State U
                { 2, 1, 2, 0, 0 },                                        // St. Agnes -> Tech
                { 0, 0, 2, 0, std::numeric_limits<double>::quiet_NaN() }, // West -> Tech
                { 0, 0, 0, 0, -0.4 },                                     // West -> State U
                { 0, 0, 1, 1, 1e30 }                                      // West -> Ivy College
            }),
            L"hs", L"college", {}, {}, L"score");

        // West's rows have a missing, a negative, and a too large weight, so West is left out
        CHECK(crossTab.GetRemovedWeightCount() == 3);
        REQUIRE(crossTab.GetRowCount() == 2);
        CHECK(crossTab.GetRowLabel(0) == L"Central");
        CHECK(crossTab.GetRowLabel(1) == L"St. Agnes");
        // Tech is still a column, from a row with a weight of zero
        REQUIRE(crossTab.GetColumnCount() == 3);
        CHECK(crossTab.GetColumnLabel(2) == L"Tech");

        // 2.4 is rounded to 2
        CHECK(crossTab.GetCount(0, 0) == 3);
        CHECK(crossTab.GetCount(0, 1) == 12);
        CHECK(crossTab.GetCount(0, 2) == 0);
        CHECK(crossTab.GetCount(1, 0) == 5);
        CHECK(crossTab.GetCount(1, 1) == 0);
        CHECK(crossTab.GetCount(1, 2) == 0);

        CHECK(crossTab.GetRowTotal(0) == 15);
        CHECK(crossTab.GetRowTotal(1) == 5);
        CHECK(crossTab.GetColumnTotal(0) == 8);
        CHECK(crossTab.GetColumnTotal(1) == 12);
        CHECK(crossTab.GetColumnTotal(2) == 0);
        CHECK(crossTab.GetGrandTotal() == 20);
        CHECK(crossTab.GetMinCount() == 3);
        CHECK(crossTab.GetMaxCount() == 12);
        }

    SECTION("Aggregated rows match the same data with a row per observation")
        {
        // Central -> State U twice, Central -> Ivy College once,
        // St. Agnes -> Ivy College three times, West -> Tech once, West -> State U once
        CrossTabulation weighted;
        weighted.SetData(*MakeStudentDataset({ { 3, 0, 0, 0, 2 },
                                               { 3, 0, 1, 1, 1 },
                                               { 2, 1, 1, 1, 3 },
                                               { 0, 0, 2, 0, 1 },
                                               { 0, 0, 0, 0, 1 } }),
                         L"hs", L"college", {}, {}, L"score");
        CrossTabulation unweighted;
        unweighted.SetData(*MakeStudentDataset(SampleStudents()), L"hs", L"college");
        CHECK(weighted.GetRemovedWeightCount() == 0);
        CHECK(unweighted.GetRemovedWeightCount() == 0);

        REQUIRE(weighted.GetRowCount() == unweighted.GetRowCount());
        REQUIRE(weighted.GetColumnCount() == unweighted.GetColumnCount());
        for (size_t row = 0; row < weighted.GetRowCount(); ++row)
            {
            CHECK(weighted.GetRowLabel(row) == unweighted.GetRowLabel(row));
            for (size_t col = 0; col < weighted.GetColumnCount(); ++col)
                {
                CHECK(weighted.GetCount(row, col) == unweighted.GetCount(row, col));
                }
            }
        CHECK(weighted.GetGrandTotal() == 8);
        }

    SECTION("Weights work with the minimum totals")
        {
        CrossTabulation crossTab;
        // West's total (1) is below the minimum
        crossTab.SetMinimumRowTotal(2);
        crossTab.SetData(*MakeStudentDataset({ { 3, 0, 0, 0, 4 }, { 0, 0, 2, 0, 1 } }), L"hs",
                         L"college", {}, {}, L"score");
        REQUIRE(crossTab.GetRowCount() == 1);
        CHECK(crossTab.GetRowLabel(0) == L"Central");
        CHECK(crossTab.GetGrandTotal() == 4);
        }

    SECTION("Weights work with missing values")
        {
        CrossTabulation crossTab;
        crossTab.IncludeMissing(true);
        // a Central student with no college, representing 6 students
        crossTab.SetData(*MakeStudentDataset({ { 3, 0, 0, 0, 2 }, { 3, 0, 9, 0, 6 } }), L"hs",
                         L"college", {}, {}, L"score");
        REQUIRE(crossTab.GetColumnCount() == 2);
        CHECK(crossTab.IsColumnMissing(1));
        CHECK(crossTab.GetCount(0, 0) == 2);
        CHECK(crossTab.GetCount(0, 1) == 6);
        CHECK(crossTab.GetGrandTotal() == 8);
        }
    }

TEST_CASE("CrossTabulation leaves no partial data after a missing column", "[data][crosstab]")
    {
    const auto dataset = MakeStudentDataset(SampleStudents());
    CrossTabulation crossTab;
    crossTab.SetData(*dataset, L"hs", L"college");
    REQUIRE(crossTab.GetRowCount() == 3);

    // the row column is found, but the column column isn't
    CHECK_THROWS_AS(crossTab.SetData(*dataset, L"hs", L"nope"), std::runtime_error);
    CHECK(crossTab.GetRowCount() == 0);
    CHECK(crossTab.GetColumnCount() == 0);

    // the weights are read, but the column column isn't found
    const auto weightedDataset =
        MakeStudentDataset({ { 3, 0, 0, 0, std::numeric_limits<double>::quiet_NaN() } });
    CHECK_THROWS_AS(crossTab.SetData(*weightedDataset, L"hs", L"nope", {}, {}, L"score"),
                    std::runtime_error);
    CHECK(crossTab.GetRemovedWeightCount() == 0);

    // reapplying the minimums doesn't bring back the rows from the failed call
    crossTab.SetMinimumRowTotal(0);
    CHECK(crossTab.GetRowCount() == 0);
    CHECK(crossTab.GetColumnCount() == 0);
    CHECK(crossTab.GetGrandTotal() == 0);
    }
