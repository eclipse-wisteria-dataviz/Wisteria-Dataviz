#include "../../src/data/dataset.h"
#include "../../src/reporting/reportbuilder.h"
#include "catch2/matchers/catch_matchers_floating_point.hpp"
#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers.hpp>
#include <wx/app.h>
#include <wx/file.h>
#include <wx/filename.h>
#include <wx/log.h>

using namespace Wisteria;
using namespace Wisteria::Data;

TEST_CASE("Data range", "[data]")
    {
    Data::Dataset ds;

    ds.AddRow(Data::RowInfo{}.Continuous({ 5, 6 }).Id(L"label1"));
    ds.AddRow(Data::RowInfo{}.Continuous({ 5, 6 }).Id(L"label2"));
    CHECK(ds.GetIdColumn().GetValue(0) == L"label1");
    CHECK(ds.GetIdColumn().GetValue(1) == L"label2");
    }

TEST_CASE("GetContinuousMedian", "[data]")
    {
    Dataset ds;
    ds.AddContinuousColumn(L"score");
    ds.AddCategoricalColumn(L"group");

    // Insert rows with both continuous and categorical data
    ds.AddRow(RowInfo{}.Continuous({ 10 }).Categoricals({ 0 }).Id(L"id1"));
    ds.AddRow(RowInfo{}.Continuous({ 20 }).Categoricals({ 0 }).Id(L"id2"));
    ds.AddRow(RowInfo{}.Continuous({ 30 }).Categoricals({ 1 }).Id(L"id3"));
    ds.AddRow(RowInfo{}.Continuous({ 40 }).Categoricals({ 1 }).Id(L"id4"));
    ds.AddRow(RowInfo{}.Continuous({ 50 }).Categoricals({ 1 }).Id(L"id5"));

    SECTION("Median of odd number of items")
        {
        CHECK_THAT(ds.GetContinuousMedian(L"score"), Catch::Matchers::WithinAbs(30.0, 0.00001));
        }

    SECTION("Median of even number of items")
        {
        ds.AddRow(RowInfo{}.Continuous({ 60 }).Categoricals({ 1 }).Id(L"id6"));
        CHECK_THAT(ds.GetContinuousMedian(L"score"),
                   Catch::Matchers::WithinAbs((30.0 + 40.0) / 2.0, 0.00001));
        }

    SECTION("Median when some values are NaN")
        {
        ds.AddRow(RowInfo{}
                      .Continuous({ std::numeric_limits<double>::quiet_NaN() })
                      .Categoricals({ 0 })
                      .Id(L"id7"));

        CHECK_THAT(ds.GetContinuousMedian(L"score"), Catch::Matchers::WithinAbs(30.0, 0.00001));
        }

    SECTION("Grouped median")
        {
        // Group 0 contains: 10,20  → median = 15
        CHECK_THAT(ds.GetContinuousMedian(L"score", L"group", 0),
                   Catch::Matchers::WithinAbs(15.0, 0.00001));

        // Group 1 contains: 30,40,50 → median = 40
        CHECK_THAT(ds.GetContinuousMedian(L"score", L"group", 1),
                   Catch::Matchers::WithinAbs(40.0, 0.00001));
        }

    SECTION("Empty dataset returns NaN")
        {
        Dataset empty;
        empty.AddContinuousColumn(L"score");
        CHECK(std::isnan(empty.GetContinuousMedian(L"score")));
        }
    }

TEST_CASE("GetContinuousMinMax", "[data]")
    {
    Dataset ds;
    ds.AddContinuousColumn(L"score");

    ds.AddRow(RowInfo{}.Continuous({ 10 }).Id(L"id1"));
    ds.AddRow(RowInfo{}.Continuous({ 20 }).Id(L"id2"));
    ds.AddRow(RowInfo{}.Continuous({ 30 }).Id(L"id3"));
    ds.AddRow(RowInfo{}.Continuous({ 40 }).Id(L"id4"));
    ds.AddRow(RowInfo{}.Continuous({ 50 }).Id(L"id5"));

    SECTION("Basic min/max")
        {
        auto [minVal, maxVal] = ds.GetContinuousMinMax(L"score");

        CHECK_THAT(minVal, Catch::Matchers::WithinAbs(10.0, 0.00001));
        CHECK_THAT(maxVal, Catch::Matchers::WithinAbs(50.0, 0.00001));
        }

    SECTION("Min/max ignoring NaN")
        {
        ds.AddRow(RowInfo{}.Continuous({ std::numeric_limits<double>::quiet_NaN() }).Id(L"id6"));

        auto [minVal, maxVal] = ds.GetContinuousMinMax(L"score");

        CHECK_THAT(minVal, Catch::Matchers::WithinAbs(10.0, 0.00001));
        CHECK_THAT(maxVal, Catch::Matchers::WithinAbs(50.0, 0.00001));
        }

    SECTION("Grouped min/max")
        {
        Dataset ds2;
        ds2.AddContinuousColumn(L"score");
        ds2.AddCategoricalColumn(L"group");

        ds2.AddRow(RowInfo{}.Continuous({ 10 }).Categoricals({ 0 }).Id(L"id1"));
        ds2.AddRow(RowInfo{}.Continuous({ 20 }).Categoricals({ 0 }).Id(L"id2"));
        ds2.AddRow(RowInfo{}.Continuous({ 30 }).Categoricals({ 1 }).Id(L"id3"));
        ds2.AddRow(RowInfo{}.Continuous({ 40 }).Categoricals({ 1 }).Id(L"id4"));
        ds2.AddRow(RowInfo{}.Continuous({ 50 }).Categoricals({ 1 }).Id(L"id5"));
        ds2.AddRow(RowInfo{}.Continuous({ 15 }).Categoricals({ 0 }).Id(L"id6"));
        ds2.AddRow(RowInfo{}.Continuous({ 45 }).Categoricals({ 1 }).Id(L"id7"));

        auto [gMinA, gMaxA] = ds2.GetContinuousMinMax(L"score", L"group", 0);
        CHECK_THAT(gMinA, Catch::Matchers::WithinAbs(10.0, 0.00001));
        CHECK_THAT(gMaxA, Catch::Matchers::WithinAbs(20.0, 0.00001));

        auto [gMinB, gMaxB] = ds2.GetContinuousMinMax(L"score", L"group", 1);
        CHECK_THAT(gMinB, Catch::Matchers::WithinAbs(30.0, 0.00001));
        CHECK_THAT(gMaxB, Catch::Matchers::WithinAbs(50.0, 0.00001));
        }

    SECTION("Empty dataset returns NaNs")
        {
        Dataset empty;
        empty.AddContinuousColumn(L"score");
        auto [minVal, maxVal] = empty.GetContinuousMinMax(L"score");

        CHECK(std::isnan(minVal));
        CHECK(std::isnan(maxVal));
        }
    }

TEST_CASE("GetContinuousTotal", "[data]")
    {
    Dataset ds;
    ds.AddContinuousColumn(L"score");

    ds.AddRow(RowInfo{}.Continuous({ 10 }).Id(L"id1"));
    ds.AddRow(RowInfo{}.Continuous({ 20 }).Id(L"id2"));
    ds.AddRow(RowInfo{}.Continuous({ 30 }).Id(L"id3"));
    ds.AddRow(RowInfo{}.Continuous({ 40 }).Id(L"id4"));
    ds.AddRow(RowInfo{}.Continuous({ 50 }).Id(L"id5"));

    SECTION("Total of continuous column")
        {
        double total = ds.GetContinuousTotal(L"score");
        CHECK_THAT(total, Catch::Matchers::WithinAbs(150.0, 0.00001));
        }

    SECTION("Total ignoring NaN")
        {
        ds.AddRow(RowInfo{}.Continuous({ std::numeric_limits<double>::quiet_NaN() }).Id(L"id6"));

        double total = ds.GetContinuousTotal(L"score");
        CHECK_THAT(total, Catch::Matchers::WithinAbs(150.0, 0.00001));
        }

    SECTION("Grouped total")
        {
        Dataset ds2;
        ds2.AddContinuousColumn(L"score");
        ds2.AddCategoricalColumn(L"group");

        ds2.AddRow(RowInfo{}.Continuous({ 10 }).Categoricals({ 0 }).Id(L"id1"));
        ds2.AddRow(RowInfo{}.Continuous({ 20 }).Categoricals({ 0 }).Id(L"id2"));
        ds2.AddRow(RowInfo{}.Continuous({ 30 }).Categoricals({ 1 }).Id(L"id3"));
        ds2.AddRow(RowInfo{}.Continuous({ 40 }).Categoricals({ 1 }).Id(L"id4"));
        ds2.AddRow(RowInfo{}.Continuous({ 50 }).Categoricals({ 1 }).Id(L"id5"));
        ds2.AddRow(RowInfo{}.Continuous({ 15 }).Categoricals({ 0 }).Id(L"id6"));
        ds2.AddRow(RowInfo{}.Continuous({ 45 }).Categoricals({ 1 }).Id(L"id7"));

        double totalA = ds2.GetContinuousTotal(L"score", L"group", 0);
        double totalB = ds2.GetContinuousTotal(L"score", L"group", 1);

        CHECK_THAT(totalA, Catch::Matchers::WithinAbs(45.0, 0.00001));  // 10+20+15
        CHECK_THAT(totalB, Catch::Matchers::WithinAbs(165.0, 0.00001)); // 30+40+50+45
        }

    SECTION("Empty dataset returns NaN")
        {
        Dataset empty;
        empty.AddContinuousColumn(L"score");

        double total = empty.GetContinuousTotal(L"score");
        CHECK(std::isnan(total));
        }
    }

SCENARIO("Add continuous variables", "[data]")
    {
    Data::Dataset ds;
    ds.AddContinuousColumn(L"score");

    GIVEN("continuous 'score' column is already present")
        {
        WHEN("inserting new column with the same name")
            {
            THEN("will be no effect.")
                {
                ds.AddContinuousColumn(L"ScoRe");
                ds.AddCategoricalColumn(L"SCORE");
                CHECK(ds.GetContinuousColumns().size() == 1);
                }
            }
        }
    }

SCENARIO("Add date variables", "[data]")
    {
    Data::Dataset ds;
    ds.AddDateColumn(L"when");

    GIVEN("continuous 'when' column is already present")
        {
        WHEN("inserting new column with the same name")
            {
            THEN("will be no effect.")
                {
                ds.AddDateColumn(L"WHEN");
                ds.AddDateColumn(L"WhEn");
                CHECK(ds.GetDateColumns().size() == 1);
                }
            }
        }
    }

TEST_CASE("GetUniqueColumnName", "[data]")
    {
    Data::Dataset ds;
    ds.GetIdColumn().SetName(L"Name");
    ds.AddCategoricalColumn(L"Group");
    ds.AddContinuousColumn(L"Total");
    ds.AddDateColumn(L"When");

    SECTION("An unused name is unchanged") { CHECK(ds.GetUniqueColumnName(L"Score") == L"Score"); }

    SECTION("A name used by any type of column gets a number")
        {
        CHECK(ds.GetUniqueColumnName(L"Name") == L"Name (2)");
        CHECK(ds.GetUniqueColumnName(L"Group") == L"Group (2)");
        CHECK(ds.GetUniqueColumnName(L"Total") == L"Total (2)");
        CHECK(ds.GetUniqueColumnName(L"When") == L"When (2)");
        }

    SECTION("Names are compared without case")
        {
        CHECK(ds.GetUniqueColumnName(L"TOTAL") == L"TOTAL (2)");
        }

    SECTION("Numbers already used are skipped")
        {
        ds.AddContinuousColumn(L"Total (2)");
        ds.AddContinuousColumn(L"Total (3)");
        CHECK(ds.GetUniqueColumnName(L"Total") == L"Total (4)");
        }

    SECTION("The unique name can be added")
        {
        ds.AddContinuousColumn(ds.GetUniqueColumnName(L"Total"));
        CHECK(ds.GetContinuousColumns().size() == 2);
        CHECK(ds.ContainsColumn(L"Total (2)"));
        }
    }

TEST_CASE("MISSING_DATA_CODE constant", "[data][md]")
    {
    // MISSING_DATA_CODE should be the max value of GroupIdType
    CHECK(ColumnWithStringTable::MISSING_DATA_CODE == std::numeric_limits<GroupIdType>::max());
    // it should not be zero (the old sentinel)
    CHECK(ColumnWithStringTable::MISSING_DATA_CODE != 0);
    }

TEST_CASE("AddCategoricalColumn fills with MISSING_DATA_CODE", "[data][md]")
    {
    Dataset ds;
    ds.AddContinuousColumn(L"score");
    ds.AddRow(RowInfo{}.Continuous({ 1 }).Id(L"r1"));
    ds.AddRow(RowInfo{}.Continuous({ 2 }).Id(L"r2"));
    ds.AddRow(RowInfo{}.Continuous({ 3 }).Id(L"r3"));

    SECTION("No string table — new column backfilled with MD")
        {
        ds.AddCategoricalColumn(L"cat");
        const auto col = ds.GetCategoricalColumn(L"cat");
        REQUIRE(col != ds.GetCategoricalColumns().cend());
        // all 3 existing rows should be MISSING_DATA_CODE, not 0
        for (size_t i = 0; i < ds.GetRowCount(); ++i)
            {
            CHECK(col->GetValue(i) == ColumnWithStringTable::MISSING_DATA_CODE);
            CHECK(col->GetValue(i) != 0);
            }
        // string table should have the MD entry
        const auto mdCode = col->FindMissingDataCode();
        CHECK(mdCode.has_value());
        CHECK(mdCode.value() == ColumnWithStringTable::MISSING_DATA_CODE);
        }

    SECTION("Empty string table — new column backfilled with MD")
        {
        ColumnWithStringTable::StringTableType emptySt;
        ds.AddCategoricalColumn(L"cat", emptySt);
        const auto col = ds.GetCategoricalColumn(L"cat");
        REQUIRE(col != ds.GetCategoricalColumns().cend());
        for (size_t i = 0; i < ds.GetRowCount(); ++i)
            {
            CHECK(col->GetValue(i) == ColumnWithStringTable::MISSING_DATA_CODE);
            }
        const auto mdCode = col->FindMissingDataCode();
        CHECK(mdCode.has_value());
        CHECK(mdCode.value() == ColumnWithStringTable::MISSING_DATA_CODE);
        }

    SECTION("Non-empty string table — rows use that table's values")
        {
        ColumnWithStringTable::StringTableType st{ { 0, L"No" }, { 1, L"Yes" } };
        ds.AddCategoricalColumn(L"cat", st);
        const auto col = ds.GetCategoricalColumn(L"cat");
        REQUIRE(col != ds.GetCategoricalColumns().cend());
        // string table should contain our entries plus the MD backfill entry
        CHECK(col->GetStringTable().size() == 3);
        CHECK(col->GetIDFromLabel(L"No").value() == 0);
        CHECK(col->GetIDFromLabel(L"Yes").value() == 1);
        CHECK(col->FindMissingDataCode().has_value());
        }
    }

TEST_CASE("Zero is a valid categorical group ID", "[data][md]")
    {
    Dataset ds;
    ds.AddContinuousColumn(L"val");
    ColumnWithStringTable::StringTableType st{ { 0, L"GroupA" }, { 1, L"GroupB" } };
    ds.AddCategoricalColumn(L"grp", st);

    // insert rows using group ID 0 — should be treated as real data, not MD
    ds.AddRow(RowInfo{}.Continuous({ 10 }).Categoricals({ 0 }).Id(L"r1"));
    ds.AddRow(RowInfo{}.Continuous({ 20 }).Categoricals({ 0 }).Id(L"r2"));
    ds.AddRow(RowInfo{}.Continuous({ 30 }).Categoricals({ 1 }).Id(L"r3"));

    const auto col = ds.GetCategoricalColumn(L"grp");
    REQUIRE(col != ds.GetCategoricalColumns().cend());

    // group 0 rows should NOT be flagged as missing data
    CHECK_FALSE(col->IsMissingData(0));
    CHECK_FALSE(col->IsMissingData(1));
    CHECK(col->GetValue(0) == 0);
    CHECK(col->GetValue(1) == 0);
    CHECK(col->GetValueAsLabel(0) == L"GroupA");
    CHECK(col->GetValueAsLabel(1) == L"GroupA"); // row 1 also has group 0
    CHECK(col->GetValueAsLabel(2) == L"GroupB"); // row 2 has group 1

    // grouped operations should see group 0 rows
    CHECK_THAT(ds.GetContinuousMedian(L"val", L"grp", 0),
               Catch::Matchers::WithinAbs(15.0, 0.00001));
    CHECK_THAT(ds.GetContinuousMedian(L"val", L"grp", 1),
               Catch::Matchers::WithinAbs(30.0, 0.00001));
    }

TEST_CASE("FillWithMissingData uses MISSING_DATA_CODE", "[data][md]")
    {
    Dataset ds;
    ColumnWithStringTable::StringTableType st{ { 0, L"A" }, { 1, L"B" } };
    ds.AddCategoricalColumn(L"cat", st);
    ds.AddRow(RowInfo{}.Categoricals({ 0 }).Id(L"r1"));
    ds.AddRow(RowInfo{}.Categoricals({ 1 }).Id(L"r2"));

    auto col = ds.GetCategoricalColumn(L"cat");
    REQUIRE(col != ds.GetCategoricalColumns().end());
    col->FillWithMissingData();

    // after fill, all values should be the MD code
    const auto mdCode = col->FindMissingDataCode();
    REQUIRE(mdCode.has_value());
    CHECK(mdCode.value() == ColumnWithStringTable::MISSING_DATA_CODE);
    for (size_t i = 0; i < ds.GetRowCount(); ++i)
        {
        CHECK(col->GetValue(i) == mdCode.value());
        CHECK(col->IsMissingData(i));
        }
    // group 0 data should be gone
    CHECK(col->GetValue(0) != 0);
    CHECK(col->GetValue(1) != 1);
    }

TEST_CASE("FindMissingDataCode with various string tables", "[data][md]")
    {
    SECTION("Empty string table returns nullopt")
        {
        const ColumnWithStringTable::StringTableType st;
        CHECK_FALSE(ColumnWithStringTable::FindMissingDataCode(st).has_value());
        }

    SECTION("Table with only non-empty strings returns nullopt")
        {
        const ColumnWithStringTable::StringTableType st{ { 0, L"A" }, { 1, L"B" } };
        CHECK_FALSE(ColumnWithStringTable::FindMissingDataCode(st).has_value());
        }

    SECTION("Table with empty string at MISSING_DATA_CODE key")
        {
        const ColumnWithStringTable::StringTableType st{
            { 0, L"A" }, { ColumnWithStringTable::MISSING_DATA_CODE, wxString{} }
        };
        const auto md = ColumnWithStringTable::FindMissingDataCode(st);
        REQUIRE(md.has_value());
        CHECK(md.value() == ColumnWithStringTable::MISSING_DATA_CODE);
        }

    SECTION("Table with empty string at key 0 finds it at 0")
        {
        // if someone manually puts empty at 0, FindMissingDataCode finds it
        const ColumnWithStringTable::StringTableType st{ { 0, wxString{} }, { 1, L"B" } };
        const auto md = ColumnWithStringTable::FindMissingDataCode(st);
        REQUIRE(md.has_value());
        CHECK(md.value() == 0);
        }
    }

TEST_CASE("GetNextKey starts at 0 for empty tables", "[data][md]")
    {
    const ColumnWithStringTable::StringTableType empty;
    CHECK(ColumnWithStringTable::GetNextKey(empty) == 0);

    // with entries, next key is max key + 1
    const ColumnWithStringTable::StringTableType st{ { 0, L"A" }, { 1, L"B" } };
    CHECK(ColumnWithStringTable::GetNextKey(st) == 2);

    // MISSING_DATA_CODE is ignored
    const ColumnWithStringTable::StringTableType stWithMd{
        { 0, L"A" }, { ColumnWithStringTable::MISSING_DATA_CODE, wxString{} }
    };
    CHECK(ColumnWithStringTable::GetNextKey(stWithMd) == 1);

    const ColumnWithStringTable::StringTableType onlyMd{ { ColumnWithStringTable::MISSING_DATA_CODE,
                                                           wxString{} } };
    CHECK(ColumnWithStringTable::GetNextKey(onlyMd) == 0);
    }

TEST_CASE("HasValidStringTableEntries", "[data][md]")
    {
    SECTION("Column with only MD code (empty string) returns false")
        {
        ColumnWithStringTable col(L"col");
        col.GetStringTable().insert({ 0, wxString{} });
        CHECK_FALSE(col.HasValidStringTableEntries());
        }

    SECTION("Column with MD code at key 0 and valid entries returns true")
        {
        // This is the bug case: { 0:"" } was previously making
        // HasValidStringTableEntries return false because it only
        // checked cbegin(), which was the MD entry.
        ColumnWithStringTable col(L"Gender");
        col.GetStringTable().insert({ 0, wxString{} });
        col.GetStringTable().insert({ 1, L"Female" });
        col.GetStringTable().insert({ 2, L"Male" });
        CHECK(col.HasValidStringTableEntries());
        }

    SECTION("Column with only valid strings returns true")
        {
        ColumnWithStringTable col(L"col");
        col.GetStringTable().insert({ 0, L"A" });
        col.GetStringTable().insert({ 1, L"B" });
        CHECK(col.HasValidStringTableEntries());
        }

    SECTION("Empty table returns false")
        {
        ColumnWithStringTable col(L"col");
        CHECK_FALSE(col.HasValidStringTableEntries());
        }
    }

TEST_CASE("Categorical column with 0 and 1 data values", "[data][md]")
    {
    // this is the original bug scenario: a column with only 0 and 1
    // should work as valid categorical data, not be treated as continuous
    Dataset ds;
    ColumnWithStringTable::StringTableType st{ { 0, L"No" }, { 1, L"Yes" } };
    ds.AddCategoricalColumn(L"flag", st);
    ds.AddContinuousColumn(L"amount");

    ds.AddRow(RowInfo{}.Categoricals({ 0 }).Continuous({ 100 }).Id(L"r1"));
    ds.AddRow(RowInfo{}.Categoricals({ 1 }).Continuous({ 200 }).Id(L"r2"));
    ds.AddRow(RowInfo{}.Categoricals({ 0 }).Continuous({ 150 }).Id(L"r3"));
    ds.AddRow(RowInfo{}.Categoricals({ 1 }).Continuous({ 250 }).Id(L"r4"));

    const auto col = ds.GetCategoricalColumn(L"flag");
    REQUIRE(col != ds.GetCategoricalColumns().cend());

    // 0 should be valid data, not missing
    CHECK_FALSE(col->IsMissingData(0));
    CHECK_FALSE(col->IsMissingData(2));
    CHECK(col->GetValueAsLabel(0) == L"No");
    CHECK(col->GetValueAsLabel(1) == L"Yes");

    // grouped stats should work with group 0
    CHECK_THAT(ds.GetContinuousTotal(L"amount", L"flag", 0),
               Catch::Matchers::WithinAbs(250.0, 0.00001));
    CHECK_THAT(ds.GetContinuousTotal(L"amount", L"flag", 1),
               Catch::Matchers::WithinAbs(450.0, 0.00001));
    }

TEST_CASE("ContainsMissingData with MISSING_DATA_CODE", "[data][md]")
    {
    Dataset ds;
    ColumnWithStringTable::StringTableType st{
        { 0, L"A" }, { 1, L"B" }, { ColumnWithStringTable::MISSING_DATA_CODE, wxString{} }
    };
    ds.AddCategoricalColumn(L"cat", st);

    SECTION("No missing data rows")
        {
        ds.AddRow(RowInfo{}.Categoricals({ 0 }).Id(L"r1"));
        ds.AddRow(RowInfo{}.Categoricals({ 1 }).Id(L"r2"));
        const auto col = ds.GetCategoricalColumn(L"cat");
        CHECK_FALSE(col->ContainsMissingData());
        }

    SECTION("Has missing data rows")
        {
        ds.AddRow(RowInfo{}.Categoricals({ 0 }).Id(L"r1"));
        ds.AddRow(RowInfo{}.Categoricals({ ColumnWithStringTable::MISSING_DATA_CODE }).Id(L"r2"));
        const auto col = ds.GetCategoricalColumn(L"cat");
        CHECK(col->ContainsMissingData());
        CHECK_FALSE(col->IsMissingData(0));
        CHECK(col->IsMissingData(1));
        }
    }

TEST_CASE("String table with ID 0 as real data alongside MD", "[data][md]")
    {
    // the whole point: 0 is real data, UINT64_MAX is MD
    Dataset ds;
    ColumnWithStringTable::StringTableType st{ { 0, L"Zero" },
                                               { 1, L"One" },
                                               { 2, L"Two" },
                                               { ColumnWithStringTable::MISSING_DATA_CODE,
                                                 wxString{} } };
    ds.AddCategoricalColumn(L"cat", st);

    ds.AddRow(RowInfo{}.Categoricals({ 0 }).Id(L"r1"));
    ds.AddRow(RowInfo{}.Categoricals({ 1 }).Id(L"r2"));
    ds.AddRow(RowInfo{}.Categoricals({ 2 }).Id(L"r3"));
    ds.AddRow(RowInfo{}.Categoricals({ ColumnWithStringTable::MISSING_DATA_CODE }).Id(L"r4"));

    const auto col = ds.GetCategoricalColumn(L"cat");
    REQUIRE(col != ds.GetCategoricalColumns().cend());

    // 0, 1, 2 are valid data
    CHECK(col->GetValueAsLabel(0) == L"Zero");
    CHECK(col->GetValueAsLabel(1) == L"One");
    CHECK(col->GetValueAsLabel(2) == L"Two");
    CHECK_FALSE(col->IsMissingData(0));
    CHECK_FALSE(col->IsMissingData(1));
    CHECK_FALSE(col->IsMissingData(2));

    // row 3 is missing data
    CHECK(col->IsMissingData(3));
    CHECK(col->GetValue(3) == ColumnWithStringTable::MISSING_DATA_CODE);
    CHECK(col->ContainsMissingData());
    }

TEST_CASE("DeduceImportType", "[data][columninfo]")
    {
    constexpr auto MD_CODE{ ColumnWithStringTable::MISSING_DATA_CODE };

    const auto deduce = [](const ColumnWithStringTable::StringTableType& stringTable,
                           const std::vector<GroupIdType>& values)
    {
        Dataset ds;
        ds.AddCategoricalColumn(L"cat", stringTable);
        for (const auto& value : values)
            {
            ds.AddRow(RowInfo{}.Categoricals({ value }));
            }
        return ds.GetCategoricalColumn(L"cat")->DeduceImportType();
    };

    SECTION("Labeled with more than two values is a string")
        {
        CHECK(deduce({ { 0, L"A" }, { 1, L"B" }, { 2, L"C" } }, { 0, 1, 2, 1 }) ==
              ColumnImportType::String);
        }

    SECTION("Labeled with two values is a dichotomous string")
        {
        CHECK(deduce({ { 0, L"No" }, { 1, L"Yes" } }, { 0, 1, 1, 0 }) ==
              ColumnImportType::DichotomousString);
        }

    SECTION("Labeled with one value is a string")
        {
        CHECK(deduce({ { 0, L"No" }, { 1, L"Yes" } }, { 1, 1 }) == ColumnImportType::String);
        }

    SECTION("Unlabeled with more than two values is discrete")
        {
        CHECK(deduce({}, { 1, 2, 3, 4 }) == ColumnImportType::Discrete);
        }

    SECTION("Unlabeled with two values is dichotomous discrete")
        {
        CHECK(deduce({}, { 0, 1, 0, 1 }) == ColumnImportType::DichotomousDiscrete);
        }

    SECTION("Missing data is not counted as a value")
        {
        CHECK(deduce({ { 0, L"No" }, { 1, L"Yes" }, { MD_CODE, wxString{} } },
                     { 0, MD_CODE, 1, MD_CODE }) == ColumnImportType::DichotomousString);
        CHECK(deduce({ { MD_CODE, wxString{} } }, { 0, MD_CODE, 1 }) ==
              ColumnImportType::DichotomousDiscrete);
        }

    SECTION("A custom missing-data code is not counted as a value")
        {
        // code 2 maps to an empty string, so it is missing data
        CHECK(deduce({ { 0, L"No" }, { 1, L"Yes" }, { 2, wxString{} } }, { 0, 1, 2, 2 }) ==
              ColumnImportType::DichotomousString);
        }

    SECTION("Entirely missing data is a string")
        {
        CHECK(deduce({}, { MD_CODE, MD_CODE }) == ColumnImportType::String);
        CHECK(deduce({ { MD_CODE, wxString{} } }, { MD_CODE, MD_CODE }) ==
              ColumnImportType::String);
        }

    SECTION("Empty column is a string") { CHECK(deduce({}, {}) == ColumnImportType::String); }
    }

TEST_CASE("BuildColumnPreviewInfo", "[data][columninfo]")
    {
    Dataset ds;
    ds.GetIdColumn().SetName(L"Student");
    ds.AddContinuousColumn(L"Score");
    ds.AddCategoricalColumn(L"Major", { { 0, L"Art" }, { 1, L"Math" }, { 2, L"History" } });
    ds.AddCategoricalColumn(L"Status");
    ds.AddDateColumn(L"Enrolled");

    const wxDateTime enrolled{ 1, wxDateTime::Sep, 2025 };
    ds.AddRow(RowInfo{}.Id(L"Emma").Continuous({ 88 }).Categoricals({ 0, 1 }).Dates({ enrolled }));
    ds.AddRow(RowInfo{}.Id(L"Luna").Continuous({ 92 }).Categoricals({ 1, 0 }).Dates({ enrolled }));
    ds.AddRow(RowInfo{}.Id(L"Salem").Continuous({ 75 }).Categoricals({ 2, 1 }).Dates({ enrolled }));

    const auto checkColumn =
        [](const Dataset::ColumnPreview& col, const wxString& name, const ColumnImportType type)
    {
        CHECK(col.m_name == name);
        CHECK(col.m_type == type);
        CHECK(col.m_currencySymbol.empty());
    };

    SECTION("Without the ID column")
        {
        const auto info = ds.BuildColumnPreviewInfo(false);
        REQUIRE(info.size() == 4);
        checkColumn(info[0], L"Score", ColumnImportType::Numeric);
        checkColumn(info[1], L"Major", ColumnImportType::String);
        checkColumn(info[2], L"Status", ColumnImportType::DichotomousDiscrete);
        checkColumn(info[3], L"Enrolled", ColumnImportType::Date);
        }

    SECTION("With the ID column")
        {
        const auto info = ds.BuildColumnPreviewInfo(true);
        REQUIRE(info.size() == 5);
        checkColumn(info[0], L"Student", ColumnImportType::String);
        checkColumn(info[1], L"Score", ColumnImportType::Numeric);
        checkColumn(info[2], L"Major", ColumnImportType::String);
        checkColumn(info[3], L"Status", ColumnImportType::DichotomousDiscrete);
        checkColumn(info[4], L"Enrolled", ColumnImportType::Date);
        }

    SECTION("ID column without data is left out")
        {
        Dataset noIds;
        noIds.GetIdColumn().SetName(L"Student");
        noIds.AddContinuousColumn(L"Score");
        noIds.AddRow(RowInfo{}.Continuous({ 88 }));
        const auto info = noIds.BuildColumnPreviewInfo(true);
        REQUIRE(info.size() == 1);
        checkColumn(info[0], L"Score", ColumnImportType::Numeric);
        }
    }

TEST_CASE("Import CSV with empty categorical cells as MD", "[data][md]")
    {
    // write a temp CSV: a string column with some empty cells
    const wxString tempPath = wxFileName::CreateTempFileName(L"md_import_") + L".csv";
        {
        wxFile f(tempPath, wxFile::write);
        REQUIRE(f.IsOpened());
        f.Write(L"Name,Score\n"
                L"Alice,10\n"
                L",20\n"
                L"Charlie,30\n"
                L",40\n");
        }

    SECTION("ReadAsStrings — empty cells become MD")
        {
        Dataset ds;
        ds.ImportCSV(tempPath, ImportInfo()
                                   .ContinuousColumns({ L"Score" })
                                   .CategoricalColumns(
                                       { { L"Name", CategoricalImportMethod::ReadAsStrings } }));

        const auto col = ds.GetCategoricalColumn(L"Name");
        REQUIRE(col != ds.GetCategoricalColumns().cend());

        // rows 0 and 2 should have real data
        CHECK_FALSE(col->IsMissingData(0));
        CHECK_FALSE(col->IsMissingData(2));
        CHECK(col->GetValueAsLabel(0) == L"Alice");
        CHECK(col->GetValueAsLabel(2) == L"Charlie");

        // rows 1 and 3 should be missing data (empty string in CSV)
        CHECK(col->IsMissingData(1));
        CHECK(col->IsMissingData(3));

        // the MD code should map to empty string in the string table
        const auto mdCode = col->FindMissingDataCode();
        REQUIRE(mdCode.has_value());
        CHECK(col->GetLabelFromID(mdCode.value()).empty());
        }

    SECTION("ReadAsIntegers — empty cells become MISSING_DATA_CODE")
        {
            // rewrite CSV with integer codes and empty cells
            {
            wxFile f(tempPath, wxFile::write);
            f.Write(L"Code,Score\n"
                    L"0,10\n"
                    L",20\n"
                    L"1,30\n"
                    L",40\n");
            }

        Dataset ds;
        ds.ImportCSV(tempPath, ImportInfo()
                                   .ContinuousColumns({ L"Score" })
                                   .CategoricalColumns(
                                       { { L"Code", CategoricalImportMethod::ReadAsIntegers } }));

        const auto col = ds.GetCategoricalColumn(L"Code");
        REQUIRE(col != ds.GetCategoricalColumns().cend());

        // row 0 has code 0 — should be valid data, not MD
        CHECK(col->GetValue(0) == 0);

        // rows 1 and 3 should have the MD sentinel
        CHECK(col->GetValue(1) == ColumnWithStringTable::MISSING_DATA_CODE);
        CHECK(col->GetValue(3) == ColumnWithStringTable::MISSING_DATA_CODE);

        // row 2 has code 1
        CHECK(col->GetValue(2) == 1);
        }

    wxRemoveFile(tempPath);
    }

TEST_CASE("MutateCategoricalColumn", "[data][mutate]")
    {
    Dataset ds;
    ds.AddCategoricalColumn(L"Class",
                            ColumnWithStringTable::StringTableType{
                                { 0, L"Freshman" },
                                { 1, L"Sophomore" },
                                { 2, L"Junior" },
                                { 3, L"Senior" },
                                { ColumnWithStringTable::MISSING_DATA_CODE, wxString{} } });
    for (const GroupIdType classId : { GroupIdType{ 0 }, GroupIdType{ 1 }, GroupIdType{ 2 },
                                       GroupIdType{ 3 }, ColumnWithStringTable::MISSING_DATA_CODE })
        {
        ds.AddRow(RowInfo{}.Categoricals({ classId }));
        }

    const auto makeRule = [](const wxString& pattern, const wxString& replacement)
    { return std::make_pair(std::make_shared<wxRegEx>(pattern), replacement); };

    const auto getLabels = [&ds](const wxString& columnName)
    {
        const auto col = ds.GetCategoricalColumn(columnName);
        REQUIRE(col != ds.GetCategoricalColumns().cend());
        std::vector<wxString> labels;
        for (size_t i = 0; i < ds.GetRowCount(); ++i)
            {
            labels.push_back(col->GetValueAsLabel(i));
            }
        return labels;
    };

    const std::vector<wxString> originalLabels{ L"Freshman", L"Sophomore", L"Junior", L"Senior",
                                                wxString{} };

    SECTION("Different replacements get different labels")
        {
        ds.MutateCategoricalColumn(L"Class", L"Code",
                                   { makeRule(L"^Freshman$", L"FR"),
                                     makeRule(L"^Sophomore$", L"SO"), makeRule(L"^Junior$", L"JR"),
                                     makeRule(L"^Senior$", L"SR") },
                                   false);
        CHECK(getLabels(L"Code") ==
              std::vector<wxString>{ L"FR", L"SO", L"JR", L"SR", wxString{} });
        // the source is unchanged
        CHECK(getLabels(L"Class") == originalLabels);

        // IDs follow the order of the rules
        const auto col = ds.GetCategoricalColumn(L"Code");
        CHECK(col->GetIDFromLabel(L"FR") < col->GetIDFromLabel(L"SO"));
        CHECK(col->GetIDFromLabel(L"SO") < col->GetIDFromLabel(L"JR"));
        CHECK(col->GetIDFromLabel(L"JR") < col->GetIDFromLabel(L"SR"));
        }

    SECTION("First matching pattern is used")
        {
        ds.MutateCategoricalColumn(L"Class", L"Level",
                                   { makeRule(L"^Freshman$", L"New"), makeRule(L".+", L"Other") },
                                   false);
        CHECK(getLabels(L"Level") ==
              std::vector<wxString>{ L"New", L"Other", L"Other", L"Other", wxString{} });
        }

    SECTION("Patterns can share a replacement")
        {
        ds.MutateCategoricalColumn(
            L"Class", L"Division",
            { makeRule(L"^Freshman$", L"Lower"), makeRule(L"^Sophomore$", L"Lower"),
              makeRule(L"^Junior$", L"Upper"), makeRule(L"^Senior$", L"Upper") },
            false);
        CHECK(getLabels(L"Division") ==
              std::vector<wxString>{ L"Lower", L"Lower", L"Upper", L"Upper", wxString{} });
        // two labels and missing data
        CHECK(ds.GetCategoricalColumn(L"Division")->GetStringTable().size() == 3);
        }

    SECTION("Shared replacements ignore case and use the first spelling")
        {
        ds.MutateCategoricalColumn(
            L"Class", L"Division",
            { makeRule(L"^Freshman$", L"Lower"), makeRule(L"^Sophomore$", L"LOWER") }, false);
        const auto labels = getLabels(L"Division");
        CHECK(labels[0] == L"Lower");
        CHECK(labels[1] == L"Lower");
        CHECK(ds.GetCategoricalColumn(L"Division")->GetStringTable().size() == 2);
        }

    SECTION("Unmatched values are missing data")
        {
        ds.MutateCategoricalColumn(L"Class", L"Level", { makeRule(L"^Freshman$", L"New") }, false);
        const auto col = ds.GetCategoricalColumn(L"Level");
        CHECK(col->GetValueAsLabel(0) == L"New");
        for (size_t i = 1; i < ds.GetRowCount(); ++i)
            {
            CHECK(col->GetValue(i) == ColumnWithStringTable::MISSING_DATA_CODE);
            }
        }

    SECTION("Missing data can be given a label")
        {
        ds.MutateCategoricalColumn(
            L"Class", L"Status", { makeRule(L"^$", L"Unknown"), makeRule(L".+", L"Known") }, false);
        CHECK(getLabels(L"Status") ==
              std::vector<wxString>{ L"Known", L"Known", L"Known", L"Known", L"Unknown" });
        }

    SECTION("Source and target can be the same column")
        {
        ds.MutateCategoricalColumn(
            L"Class", L"Class",
            { makeRule(L"^(Freshman|Sophomore)$", L"Lower"), makeRule(L"^Junior$", L"Upper") },
            false);
        CHECK(ds.GetCategoricalColumns().size() == 1);
        // "Senior" doesn't match any patterns, so it is kept
        CHECK(getLabels(L"Class") ==
              std::vector<wxString>{ L"Lower", L"Lower", L"Upper", L"Senior", wxString{} });
        }

    SECTION("Same column keeps the order of unmatched labels")
        {
        ds.MutateCategoricalColumn(L"Class", L"Class", { makeRule(L"^Freshman$", L"New") }, false);
        CHECK(getLabels(L"Class") ==
              std::vector<wxString>{ L"New", L"Sophomore", L"Junior", L"Senior", wxString{} });

        const auto col = ds.GetCategoricalColumn(L"Class");
        CHECK(col->GetIDFromLabel(L"Sophomore") < col->GetIDFromLabel(L"Junior"));
        CHECK(col->GetIDFromLabel(L"Junior") < col->GetIDFromLabel(L"Senior"));
        // unmatched missing data is still missing data
        CHECK(col->GetValue(4) == ColumnWithStringTable::MISSING_DATA_CODE);
        }

    SECTION("Same column can recode into an unmatched label")
        {
        ds.MutateCategoricalColumn(L"Class", L"Class", { makeRule(L"^Junior$", L"Senior") }, false);
        CHECK(getLabels(L"Class") ==
              std::vector<wxString>{ L"Freshman", L"Sophomore", L"Senior", L"Senior", wxString{} });
        // three labels and missing data
        CHECK(ds.GetCategoricalColumn(L"Class")->GetStringTable().size() == 4);
        }

    SECTION("Same column can blank out all other values")
        {
        ds.MutateCategoricalColumn(
            L"Class", L"Class", { makeRule(L"^Senior$", L"Senior"), makeRule(L".+", wxString{}) },
            false);
        CHECK(getLabels(L"Class") ==
              std::vector<wxString>{ wxString{}, wxString{}, wxString{}, L"Senior", wxString{} });
        }

    SECTION("New column can keep unmatched values")
        {
        ds.MutateCategoricalColumn(L"Class", L"Level", { makeRule(L"^Freshman$", L"New") }, true);
        CHECK(getLabels(L"Level") ==
              std::vector<wxString>{ L"New", L"Sophomore", L"Junior", L"Senior", wxString{} });
        // the source is unchanged
        CHECK(getLabels(L"Class") == originalLabels);

        const auto col = ds.GetCategoricalColumn(L"Level");
        CHECK(col->GetIDFromLabel(L"Sophomore") < col->GetIDFromLabel(L"Junior"));
        CHECK(col->GetIDFromLabel(L"Junior") < col->GetIDFromLabel(L"Senior"));
        // unmatched missing data is still missing data
        CHECK(col->GetValue(4) == ColumnWithStringTable::MISSING_DATA_CODE);
        }

    SECTION("New column can recode into a kept label")
        {
        ds.MutateCategoricalColumn(L"Class", L"Level", { makeRule(L"^Junior$", L"Senior") }, true);
        CHECK(getLabels(L"Level") ==
              std::vector<wxString>{ L"Freshman", L"Sophomore", L"Senior", L"Senior", wxString{} });
        // three labels and missing data
        CHECK(ds.GetCategoricalColumn(L"Level")->GetStringTable().size() == 4);
        }

    SECTION("Blank replacement is missing data")
        {
        ds.MutateCategoricalColumn(
            L"Class", L"Level", { makeRule(L"^Senior$", wxString{}), makeRule(L".+", L"Current") },
            false);
        const auto col = ds.GetCategoricalColumn(L"Level");
        CHECK(col->GetValueAsLabel(0) == L"Current");
        CHECK(col->GetValue(3) == ColumnWithStringTable::MISSING_DATA_CODE);
        // missing data is only in the string table once
        CHECK(col->GetStringTable().size() == 2);
        }

    SECTION("Unknown source column and empty rules throw")
        {
        CHECK_THROWS(
            ds.MutateCategoricalColumn(L"Invalid", L"Level", { makeRule(L".+", L"Other") }, false));
        CHECK_THROWS(ds.MutateCategoricalColumn(L"Class", L"Level", RegExMap{}, false));
        }
    }

TEST_CASE("GetLabelCounts", "[data]")
    {
    Dataset ds;
    ds.AddCategoricalColumn(L"Class",
                            ColumnWithStringTable::StringTableType{
                                { 0, L"Freshman" },
                                { 1, L"Sophomore" },
                                { 2, L"Junior" },
                                { ColumnWithStringTable::MISSING_DATA_CODE, wxString{} } });
    CHECK(ds.GetCategoricalColumn(L"Class")->GetLabelCounts().empty());

    for (const GroupIdType classId : { GroupIdType{ 2 }, GroupIdType{ 0 },
                                       ColumnWithStringTable::MISSING_DATA_CODE, GroupIdType{ 2 } })
        {
        ds.AddRow(RowInfo{}.Categoricals({ classId }));
        }

    // in ID order, without the unused label
    const auto labelCounts = ds.GetCategoricalColumn(L"Class")->GetLabelCounts();
    REQUIRE(labelCounts.size() == 3);
    CHECK(labelCounts[0].first == L"Freshman");
    CHECK(labelCounts[0].second == 1);
    CHECK(labelCounts[1].first == L"Junior");
    CHECK(labelCounts[1].second == 2);
    CHECK(labelCounts[2].first.empty());
    CHECK(labelCounts[2].second == 1);
    }

TEST_CASE("Collapse categories", "[data][collapse]")
    {
    constexpr auto MD_CODE = ColumnWithStringTable::MISSING_DATA_CODE;

    Dataset ds;
    ds.AddCategoricalColumn(
        L"Class",
        ColumnWithStringTable::StringTableType{
            { 0, L"Freshman" }, { 1, L"Sophomore" }, { 2, L"Junior" }, { MD_CODE, wxString{} } });
    const auto addRow = [&ds](const GroupIdType classId)
    { ds.AddRow(RowInfo{}.Categoricals({ classId })); };
    for (const GroupIdType classId :
         { GroupIdType{ 0 }, GroupIdType{ 0 }, GroupIdType{ 1 }, GroupIdType{ 2 } })
        {
        addRow(classId);
        }

    // the label shown for a given row
    const auto getLabel = [&ds](const size_t row)
    {
        const auto column = ds.GetCategoricalColumn(L"Class");
        return column->GetLabelFromID(column->GetValue(row));
    };

    SECTION("CollapseMin combines rare values")
        {
        ds.CollapseMin(L"Class", 2, L"Other");
        CHECK(getLabel(0) == L"Freshman");
        CHECK(getLabel(1) == L"Freshman");
        CHECK(getLabel(2) == L"Other");
        CHECK(getLabel(3) == L"Other");
        // combined values share an ID
        const auto column = ds.GetCategoricalColumn(L"Class");
        CHECK(column->GetValue(2) == column->GetValue(3));
        }

    SECTION("CollapseMin keeps missing data as missing")
        {
        addRow(MD_CODE);
        ds.CollapseMin(L"Class", 2, L"Other");
        CHECK(getLabel(0) == L"Freshman");
        CHECK(getLabel(2) == L"Other");
        CHECK(getLabel(3) == L"Other");
        CHECK(getLabel(4) == wxString{});
        CHECK(ds.GetCategoricalColumn(L"Class")->GetValue(4) == MD_CODE);
        }

    SECTION("CollapseExcept combines unlisted values")
        {
        ds.CollapseExcept(L"Class", std::vector<wxString>{ L"Freshman" }, L"Other");
        CHECK(getLabel(0) == L"Freshman");
        CHECK(getLabel(1) == L"Freshman");
        CHECK(getLabel(2) == L"Other");
        CHECK(getLabel(3) == L"Other");
        const auto column = ds.GetCategoricalColumn(L"Class");
        CHECK(column->GetValue(2) == column->GetValue(3));
        }

    SECTION("CollapseExcept keeps missing data as missing")
        {
        addRow(MD_CODE);
        ds.CollapseExcept(L"Class", std::vector<wxString>{ L"Freshman" }, L"Other");
        CHECK(getLabel(0) == L"Freshman");
        CHECK(getLabel(2) == L"Other");
        CHECK(getLabel(3) == L"Other");
        CHECK(getLabel(4) == wxString{});
        CHECK(ds.GetCategoricalColumn(L"Class")->GetValue(4) == MD_CODE);
        }
    }

TEST_CASE("Column renames from dictionary", "[data][rename]")
    {
    Dataset data;
    data.GetIdColumn().SetName(L"UNITID");
    data.AddCategoricalColumn(L"XF2A01");
    for (const auto* colName : { L"F2A01", L"F2A19", L"F2A02", L"F2A03" })
        {
        data.AddContinuousColumn(colName);
        }
    data.AddRow(RowInfo{}.Id(L"100654").Categoricals({ 0 }).Continuous({ 1, 2, 3, 4 }));

    // the dictionary, with the codes as its ID column and the titles as a categorical column
    Dataset dictionary;
    dictionary.GetIdColumn().SetName(L"varName");
    dictionary.AddCategoricalColumn(L"varTitle");
    ColumnWithStringTable::StringTableType titles;
    const auto addEntry = [&dictionary, &titles](const wxString& code, const wxString& title)
    {
        GroupIdType titleId{ 0 };
        const auto existing = std::ranges::find_if(titles, [&title](const auto& entry)
                                                   { return entry.second == title; });
        if (existing != titles.cend())
            {
            titleId = existing->first;
            }
        else
            {
            titleId = static_cast<GroupIdType>(titles.size());
            titles.insert({ titleId, title });
            }
        dictionary.AddCategoricalColumn(L"varTitle", titles);
        dictionary.AddRow(RowInfo{}.Id(code).Categoricals({ titleId }));
    };

    // returns the new name for a column, or an empty string if it isn't renamed
    const auto findRename = [](const auto& renames, const wxString& colName)
    {
        const auto found = std::ranges::find_if(renames, [&colName](const auto& rename)
                                                { return rename.first == colName; });
        return (found != renames.cend()) ? found->second : wxString{};
    };

    SECTION("Codes are replaced with titles")
        {
        addEntry(L"UNITID", L"Unique identification number of the institution");
        addEntry(L"F2A01", L"Long-term investments");
        addEntry(L"F2A02", L"Total assets");
        const auto renames =
            data.GetColumnRenamesFromDictionary(dictionary, L"varName", L"varTitle", {}, {});
        CHECK(renames.size() == 3);
        CHECK(findRename(renames, L"UNITID") == L"Unique identification number of the institution");
        CHECK(findRename(renames, L"F2A01") == L"Long-term investments");
        CHECK(findRename(renames, L"F2A02") == L"Total assets");
        // columns not in the dictionary aren't renamed
        CHECK(findRename(renames, L"XF2A01").empty());
        CHECK(findRename(renames, L"F2A19").empty());
        }

    SECTION("Codes and titles are trimmed and codes are matched regardless of case")
        {
        addEntry(L" f2a19 ", L"Property, Plant, and Equipment, net of accumulated depreciation ");
        const auto renames =
            data.GetColumnRenamesFromDictionary(dictionary, L"varName", L"varTitle", {}, {});
        REQUIRE(renames.size() == 1);
        CHECK(renames[0].first == L"F2A19");
        CHECK(renames[0].second ==
              L"Property, Plant, and Equipment, net of accumulated depreciation");
        }

    SECTION("Duplicate titles are made unique")
        {
        addEntry(L"F2A02", L"Total assets");
        addEntry(L"F2A03", L"Total assets");
        const auto renames =
            data.GetColumnRenamesFromDictionary(dictionary, L"varName", L"varTitle", {}, {});
        REQUIRE(renames.size() == 2);
        CHECK(renames[0].second != renames[1].second);
        CHECK((findRename(renames, L"F2A02") == L"Total assets" ||
               findRename(renames, L"F2A03") == L"Total assets"));
        CHECK((findRename(renames, L"F2A02") == L"Total assets (2)" ||
               findRename(renames, L"F2A03") == L"Total assets (2)"));
        }

    SECTION("Titles that match an existing column are made unique")
        {
        addEntry(L"F2A01", L"XF2A01");
        const auto renames =
            data.GetColumnRenamesFromDictionary(dictionary, L"varName", L"varTitle", {}, {});
        REQUIRE(renames.size() == 1);
        CHECK(renames[0].second == L"XF2A01 (2)");
        }

    SECTION("Empty and unchanged titles are skipped")
        {
        addEntry(L"F2A01", wxString{});
        addEntry(L"F2A02", L"F2A02");
        CHECK(data.GetColumnRenamesFromDictionary(dictionary, L"varName", L"varTitle", {}, {})
                  .empty());
        }

    SECTION("The first entry for a code is used")
        {
        addEntry(L"F2A01", L"Long-term investments");
        addEntry(L"F2A01", L"Investments");
        const auto renames =
            data.GetColumnRenamesFromDictionary(dictionary, L"varName", L"varTitle", {}, {});
        REQUIRE(renames.size() == 1);
        CHECK(renames[0].second == L"Long-term investments");
        }

    SECTION("Renames can be applied in order")
        {
        addEntry(L"UNITID", L"Unique identification number of the institution");
        addEntry(L"F2A02", L"Total assets");
        addEntry(L"F2A03", L"Total assets");
        addEntry(L"F2A19", L"Property, Plant, and Equipment");
        for (const auto& [oldName, newName] :
             data.GetColumnRenamesFromDictionary(dictionary, L"varName", L"varTitle", {}, {}))
            {
            CHECK_NOTHROW(data.RenameColumn(oldName, newName));
            }
        CHECK(data.GetIdColumn().GetName() == L"Unique identification number of the institution");
        CHECK(data.ContainsColumn(L"Total assets"));
        CHECK(data.ContainsColumn(L"Total assets (2)"));
        CHECK(data.ContainsColumn(L"Property, Plant, and Equipment"));
        CHECK(data.ContainsColumn(L"F2A01"));
        CHECK_FALSE(data.ContainsColumn(L"F2A02"));
        }

    SECTION("Skipped columns keep their names")
        {
        addEntry(L"F2A02", L"Total assets");
        addEntry(L"F2A03", L"Total assets");
        // takes the name of a skipped column
        addEntry(L"F2A19", L"f2a02");
        const auto renames = data.GetColumnRenamesFromDictionary(dictionary, L"varName",
                                                                 L"varTitle", { L"f2a02" }, {});
        REQUIRE(renames.size() == 2);
        CHECK(findRename(renames, L"F2A02").empty());
        // the skipped column's title doesn't count as taken
        CHECK(findRename(renames, L"F2A03") == L"Total assets");
        CHECK(findRename(renames, L"F2A19") == L"f2a02 (2)");
        for (const auto& [oldName, newName] : renames)
            {
            CHECK_NOTHROW(data.RenameColumn(oldName, newName));
            }
        }

    SECTION("Reserved names count as taken")
        {
        // e.g., a column in the file that wasn't imported
        addEntry(L"F2A02", L"Total assets");
        addEntry(L"F2A03", L"Total liabilities");
        const auto renames = data.GetColumnRenamesFromDictionary(
            dictionary, L"varName", L"varTitle", {}, { L"total ASSETS" });
        REQUIRE(renames.size() == 2);
        CHECK(findRename(renames, L"F2A02") == L"Total assets (2)");
        CHECK(findRename(renames, L"F2A03") == L"Total liabilities");
        }

    SECTION("Missing dictionary columns throw")
        {
        addEntry(L"F2A01", L"Long-term investments");
        CHECK_THROWS(data.GetColumnRenamesFromDictionary(dictionary, L"Code", L"varTitle", {}, {}));
        CHECK_THROWS(data.GetColumnRenamesFromDictionary(dictionary, L"varName", L"Title", {}, {}));
        }
    }

TEST_CASE("Original column names from renames", "[data][rename]")
    {
    std::vector<ReportBuilder::DatasetColumnRename> renames;
    const auto addRename = [&renames](const wxString& oldName, const wxString& newName)
    {
        ReportBuilder::DatasetColumnRename rename;
        rename.m_name = oldName;
        rename.m_newName = newName;
        renames.push_back(rename);
    };

    SECTION("No renames")
        {
        CHECK(ReportBuilder::GetOriginalColumnName(renames, L"F2A01") == L"F2A01");
        }

    SECTION("Single rename")
        {
        addRename(L"F2A01", L"Assets");
        addRename(L"F2A02", L"Liabilities");
        CHECK(ReportBuilder::GetOriginalColumnName(renames, L"Assets") == L"F2A01");
        CHECK(ReportBuilder::GetOriginalColumnName(renames, L"LIABILITIES") == L"F2A02");
        // columns that weren't renamed
        CHECK(ReportBuilder::GetOriginalColumnName(renames, L"F2A03") == L"F2A03");
        }

    SECTION("Column renamed more than once")
        {
        addRename(L"F2A01", L"Assets");
        addRename(L"F2A02", L"Liabilities");
        addRename(L"Assets", L"Total assets");
        CHECK(ReportBuilder::GetOriginalColumnName(renames, L"Total assets") == L"F2A01");
        CHECK(ReportBuilder::GetOriginalColumnName(renames, L"Liabilities") == L"F2A02");
        }

    SECTION("Name reused by another column")
        {
        addRename(L"F2A01", L"Assets");
        addRename(L"Assets", L"Total assets");
        addRename(L"F2A02", L"Assets");
        CHECK(ReportBuilder::GetOriginalColumnName(renames, L"Total assets") == L"F2A01");
        CHECK(ReportBuilder::GetOriginalColumnName(renames, L"Assets") == L"F2A02");
        }

    SECTION("Regex renames are ignored")
        {
        ReportBuilder::DatasetColumnRename regexRename;
        regexRename.m_nameRe = L"^F2A";
        regexRename.m_newNameRe = L"Finance";
        renames.push_back(regexRename);
        addRename(L"F2B01", L"Revenue");
        CHECK(ReportBuilder::GetOriginalColumnName(renames, L"Finance01") == L"Finance01");
        CHECK(ReportBuilder::GetOriginalColumnName(renames, L"Revenue") == L"F2B01");
        }
    }

TEST_CASE("Join with a dataset that is loaded later", "[reportbuilder][merge]")
    {
    const wxString tempDir{ wxFileName::GetTempDir() + wxFileName::GetPathSeparator() };
    const wxString csvPath{ tempDir + L"wisteria-merge-order-test.csv" };
        {
        wxFile csvFile{ csvPath, wxFile::write };
        REQUIRE(csvFile.IsOpened());
        csvFile.Write(L"Name,Class,Score\nIsabelle,Freshman,90\nEmma,Sophomore,85\n"
                      "Luna,Freshman,70\nMizzy,Sophomore,95\n");
        }

    // "Alpha" joins with "Beta," which is listed after it
    const wxString config{ LR"({
  "name": "Merge order test",
  "datasets": [
    {
      "name": "Students",
      "path": "wisteria-merge-order-test.csv",
      "categorical-columns": [ { "name": "Name" }, { "name": "Class" } ],
      "continuous-columns": [ "Score" ],
      "subsets": [
        {
          "name": "Alpha",
          "filter": { "column": "Class", "operator": "=", "values": [ "Freshman" ] },
          "merges": [
            {
              "name": "Joined",
              "other-dataset": "Beta",
              "by": [ { "left-column": "Name", "right-column": "Name" } ],
              "subsets": [
                {
                  "name": "Final",
                  "filter": { "column": "Score", "operator": ">", "values": [ 80 ] }
                }
              ]
            }
          ]
        },
        {
          "name": "Beta",
          "filter": { "column": "Class", "operator": "=", "values": [ "Sophomore" ] }
        }
      ]
    }
  ],
  "pages": []
})" };

    ReportBuilder builder;
    const auto pages = builder.LoadConfiguration(
        config, tempDir + L"wisteria-merge-order-test.json", wxTheApp->GetTopWindow());
    wxRemoveFile(csvPath);
    CHECK(pages.empty());

    const auto& datasets = builder.GetDatasets();
    CHECK(datasets.contains(L"Students"));
    CHECK(datasets.contains(L"Alpha"));
    CHECK(datasets.contains(L"Beta"));
    REQUIRE(datasets.contains(L"Joined"));
    CHECK(datasets.find(L"Joined")->second->GetRowCount() == 2);
    REQUIRE(datasets.contains(L"Final"));
    CHECK(datasets.find(L"Final")->second->GetRowCount() == 1);

    const auto mergeOpts = builder.GetDatasetMergeOptions().find(L"Joined");
    REQUIRE(mergeOpts != builder.GetDatasetMergeOptions().cend());
    CHECK(mergeOpts->second.m_sourceDatasetName == L"Alpha");
    CHECK(mergeOpts->second.m_otherDatasetName == L"Beta");
    }

TEST_CASE("Join with another join that is loaded later", "[reportbuilder][merge]")
    {
    const wxString tempDir{ wxFileName::GetTempDir() + wxFileName::GetPathSeparator() };
    const wxString csvPath{ tempDir + L"wisteria-merge-chain-test.csv" };
        {
        wxFile csvFile{ csvPath, wxFile::write };
        REQUIRE(csvFile.IsOpened());
        csvFile.Write(L"Name,Class,Score\nIsabelle,Freshman,90\nEmma,Sophomore,85\n"
                      "Luna,Freshman,70\nMizzy,Sophomore,95\n");
        }

    // "Final Join" waits on "Joined," which waits on "Charlie"
    const wxString config{ LR"({
  "name": "Merge chain test",
  "datasets": [
    {
      "name": "Students",
      "path": "wisteria-merge-chain-test.csv",
      "categorical-columns": [ { "name": "Name" }, { "name": "Class" } ],
      "continuous-columns": [ "Score" ],
      "subsets": [
        {
          "name": "Alpha",
          "filter": { "column": "Class", "operator": "=", "values": [ "Freshman" ] },
          "merges": [
            {
              "name": "Final Join",
              "other-dataset": "Joined",
              "by": [ { "left-column": "Name", "right-column": "Name" } ]
            }
          ]
        },
        {
          "name": "Bravo",
          "filter": { "column": "Class", "operator": "=", "values": [ "Freshman" ] },
          "merges": [
            {
              "name": "Joined",
              "other-dataset": "Charlie",
              "by": [ { "left-column": "Name", "right-column": "Name" } ]
            }
          ]
        },
        {
          "name": "Charlie",
          "filter": { "column": "Class", "operator": "=", "values": [ "Sophomore" ] }
        }
      ]
    }
  ],
  "pages": []
})" };

    ReportBuilder builder;
    const auto pages = builder.LoadConfiguration(
        config, tempDir + L"wisteria-merge-chain-test.json", wxTheApp->GetTopWindow());
    wxRemoveFile(csvPath);
    CHECK(pages.empty());
    CHECK(builder.UnloadPendingErrorMessages().empty());

    const auto& datasets = builder.GetDatasets();
    REQUIRE(datasets.contains(L"Joined"));
    CHECK(datasets.find(L"Joined")->second->GetRowCount() == 2);
    REQUIRE(datasets.contains(L"Final Join"));
    CHECK(datasets.find(L"Final Join")->second->GetRowCount() == 2);

    const auto mergeOpts = builder.GetDatasetMergeOptions().find(L"Final Join");
    REQUIRE(mergeOpts != builder.GetDatasetMergeOptions().cend());
    CHECK(mergeOpts->second.m_sourceDatasetName == L"Alpha");
    CHECK(mergeOpts->second.m_otherDatasetName == L"Joined");
    }

TEST_CASE("Join with a dataset that doesn't exist", "[reportbuilder][merge]")
    {
    const wxString tempDir{ wxFileName::GetTempDir() + wxFileName::GetPathSeparator() };
    const wxString csvPath{ tempDir + L"wisteria-merge-missing-test.csv" };
        {
        wxFile csvFile{ csvPath, wxFile::write };
        REQUIRE(csvFile.IsOpened());
        csvFile.Write(L"Name,Class,Score\nIsabelle,Freshman,90\nEmma,Sophomore,85\n");
        }

    const wxString config{ LR"({
  "name": "Merge missing test",
  "datasets": [
    {
      "name": "Students",
      "path": "wisteria-merge-missing-test.csv",
      "categorical-columns": [ { "name": "Name" }, { "name": "Class" } ],
      "continuous-columns": [ "Score" ],
      "merges": [
        {
          "name": "Joined",
          "other-dataset": "Nonexistent",
          "by": [ { "left-column": "Name", "right-column": "Name" } ]
        }
      ]
    }
  ],
  "pages": []
})" };

    const wxLogNull noLog;
    ReportBuilder builder;
    const auto pages = builder.LoadConfiguration(
        config, tempDir + L"wisteria-merge-missing-test.json", wxTheApp->GetTopWindow());
    wxRemoveFile(csvPath);
    CHECK(pages.empty());
    CHECK_FALSE(builder.GetDatasets().contains(L"Joined"));

    const auto errors = builder.UnloadPendingErrorMessages();
    REQUIRE(errors.size() == 1);
    CHECK(errors[0].m_message.Contains(L"Nonexistent"));
    }

TEST_CASE("Section subset labels expand constants", "[reportbuilder][subset]")
    {
    const wxString tempDir{ wxFileName::GetTempDir() + wxFileName::GetPathSeparator() };
    const wxString csvPath{ tempDir + L"wisteria-section-constants-test.csv" };
        {
        wxFile csvFile{ csvPath, wxFile::write };
        REQUIRE(csvFile.IsOpened());
        csvFile.Write(L"Name,Day\nIsabelle,Monday\nEmma,Tuesday\nLuna,Wednesday\n"
                      "Mizzy,Thursday\nSalem,Friday\n");
        }

    const wxString config{ LR"({
  "name": "Section constants test",
  "datasets": [
    {
      "name": "Students",
      "path": "wisteria-section-constants-test.csv",
      "categorical-columns": [ { "name": "Name" }, { "name": "Day" } ],
      "formulas": [
        { "name": "StartDay", "value": "Tuesday" },
        { "name": "EndDay", "value": "Thursday" }
      ],
      "subsets": [
        {
          "name": "Midweek",
          "section": {
            "column": "Day",
            "start-label": "{{StartDay}}",
            "end-label": "{{EndDay}}"
          }
        }
      ]
    }
  ],
  "pages": []
})" };

    const wxLogNull noLog;
    ReportBuilder builder;
    const auto pages = builder.LoadConfiguration(
        config, tempDir + L"wisteria-section-constants-test.json", wxTheApp->GetTopWindow());
    wxRemoveFile(csvPath);
    CHECK(pages.empty());
    CHECK(builder.UnloadPendingErrorMessages().empty());

    const auto& datasets = builder.GetDatasets();
    REQUIRE(datasets.contains(L"Midweek"));
    const auto midweek = datasets.find(L"Midweek")->second;
    REQUIRE(midweek->GetRowCount() == 3);
    const auto dayColumn = midweek->GetCategoricalColumn(L"Day");
    REQUIRE(dayColumn != midweek->GetCategoricalColumns().cend());
    CHECK(dayColumn->GetValueAsLabel(0) == L"Tuesday");
    CHECK(dayColumn->GetValueAsLabel(2) == L"Thursday");

    // the labels are saved as entered, not expanded
    const auto subsetOpts = builder.GetDatasetSubsetOptions().find(L"Midweek");
    REQUIRE(subsetOpts != builder.GetDatasetSubsetOptions().cend());
    CHECK(subsetOpts->second.m_sectionStartLabel == L"{{StartDay}}");
    CHECK(subsetOpts->second.m_sectionEndLabel == L"{{EndDay}}");
    }

SCENARIO("Add categorical variables", "[data]")
    {
    Data::Dataset ds;
    ds.AddCategoricalColumn(L"review");
    ColumnWithStringTable::StringTableType st{ { 0, L"Bad" } };

    GIVEN("categorical 'Review' column is already present")
        {
        WHEN("inserting new column with the same name")
            {
            THEN("will be no effect.")
                {
                ds.AddCategoricalColumn(L"RevIeW");
                ds.AddCategoricalColumn(L"REVIEW");
                CHECK(ds.GetCategoricalColumns().size() == 1);
                CHECK(ds.GetCategoricalColumn(L"REVIEW")->GetStringTable().empty());

                AND_WHEN("the same named column is inserted with a string table")
                    {
                    THEN("the existing column will use that string table.")
                        {
                        ds.AddCategoricalColumn(L"review", st);
                        CHECK(ds.GetCategoricalColumns().size() == 1);
                        CHECK(ds.GetCategoricalColumn(L"REVIEW")->GetStringTable().size() == 1);
                        CHECK(ds.GetCategoricalColumn(L"REVIEW")->GetIDFromLabel(L"bad") == 0);

                        AND_WHEN("the column name (with no string table) is added again")
                            {
                            THEN("there is no effect, and the string table is the same.")
                                {
                                ds.AddCategoricalColumn(L"review");
                                CHECK(ds.GetCategoricalColumns().size() == 1);
                                CHECK(ds.GetCategoricalColumn(L"REVIEW")->GetStringTable().size() ==
                                      1);
                                CHECK(ds.GetCategoricalColumn(L"REVIEW")->GetIDFromLabel(L"bad") ==
                                      0);

                                AND_WHEN("the string table is changed and the column name is added "
                                         "again")
                                    {
                                    st.insert({ 1, L"Good" });
                                    THEN("the existing column's string table is updated.")
                                        {
                                        ds.AddCategoricalColumn(L"review", st);
                                        CHECK(ds.GetCategoricalColumns().size() == 1);
                                        CHECK(ds.GetCategoricalColumn(L"REVIEW")
                                                  ->GetStringTable()
                                                  .size() == 2);
                                        CHECK(ds.GetCategoricalColumn(L"REVIEW")->GetIDFromLabel(
                                                  L"bad") == 0);
                                        CHECK(ds.GetCategoricalColumn(L"REVIEW")->GetIDFromLabel(
                                                  L"good") == 1);
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }
