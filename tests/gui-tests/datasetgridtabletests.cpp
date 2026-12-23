///////////////////////////////////////////////////////////////////////////////
// Name:        datasetgridtabletests.cpp
// Purpose:     Tests for the columns shown in a dataset's grid
// Author:      Blake Madden
// Copyright:   (c) 2026 Blake Madden
// License:     3-Clause BSD license
///////////////////////////////////////////////////////////////////////////////

#include "../../src/ui/controls/datasetgridtable.h"
#include <catch2/catch_test_macros.hpp>
#include <memory>

using namespace Wisteria;
using namespace Wisteria::Data;

TEST_CASE("DatasetGridTable column order", "[datasetgridtable]")
    {
    const auto dataset = std::make_shared<Dataset>();
    dataset->AddCategoricalColumn(
        L"Class", ColumnWithStringTable::StringTableType{ { 0, L"Freshman" }, { 1, L"Junior" } });
    dataset->AddContinuousColumn(L"GPA");
    dataset->AddRow(RowInfo().Categoricals({ 0 }).Continuous({ 3.5 }));
    dataset->AddRow(RowInfo().Categoricals({ 1 }).Continuous({ 2.5 }));

    // the order of the columns in the original file
    const Dataset::ColumnPreviewInfo columnInfo{ { L"GPA", Dataset::ColumnImportType::Numeric },
                                                 { L"Class", Dataset::ColumnImportType::String } };

    SECTION("Uses the file's order")
        {
        UI::DatasetGridTable table{ dataset, columnInfo };
        REQUIRE(table.GetNumberCols() == 2);
        CHECK(table.GetColLabelValue(0) == L"GPA");
        CHECK(table.GetColLabelValue(1) == L"Class");
        }

    SECTION("Columns added after importing are shown last")
        {
        RegExMap replacementMap;
        replacementMap.emplace_back(std::make_shared<wxRegEx>(L"^Freshman$"), L"Lower");
        replacementMap.emplace_back(std::make_shared<wxRegEx>(L"^Junior$"), L"Upper");
        dataset->MutateCategoricalColumn(L"Class", L"Level", replacementMap, false);

        UI::DatasetGridTable table{ dataset, columnInfo };
        REQUIRE(table.GetNumberCols() == 3);
        CHECK(table.GetColLabelValue(0) == L"GPA");
        CHECK(table.GetColLabelValue(1) == L"Class");
        CHECK(table.GetColLabelValue(2) == L"Level");
        CHECK(table.GetColumnType(2) == UI::DatasetGridColumnType::Categorical);
        CHECK(table.GetValue(0, 2) == L"Lower");
        CHECK(table.GetValue(1, 2) == L"Upper");
        }
    }
