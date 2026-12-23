///////////////////////////////////////////////////////////////////////////////
// Name:        reportbuildermutatetests.cpp
// Purpose:     Tests for loading categorical column mutations from JSON
// Author:      Blake Madden
// Copyright:   (c) 2026 Blake Madden
// License:     3-Clause BSD license
///////////////////////////////////////////////////////////////////////////////

#include "../../src/reporting/reportbuilder.h"
#include <catch2/catch_test_macros.hpp>
#include <vector>
#include <wx/app.h>
#include <wx/file.h>
#include <wx/filename.h>

using namespace Wisteria;
using namespace Wisteria::Data;

TEST_CASE("ReportBuilder loads mutate-categorical-columns", "[reportbuilder][mutate]")
    {
    const wxString tempDir{ wxFileName::GetTempDir() + wxFileName::GetPathSeparator() };
    const wxString csvPath{ tempDir + L"wisteria-mutate-test.csv" };
        {
        wxFile csvFile{ csvPath, wxFile::write };
        REQUIRE(csvFile.IsOpened());
        csvFile.Write(L"Name,Class\nIsabelle,Freshman\nEmma,Sophomore\nLuna,Junior\n");
        }

    // loads a project that recodes "Freshman" to "New" and returns the new column's labels
    const auto loadLabels = [&tempDir, &csvPath](const wxString& extraProperties)
    {
        const wxString config{ LR"({
  "name": "Mutate test",
  "datasets": [
    {
      "name": "Students",
      "path": "wisteria-mutate-test.csv",
      "categorical-columns": [ { "name": "Name" }, { "name": "Class" } ],
      "mutate-categorical-columns": [
        {
          "source-column": "Class",
          "target-column": "Level",
          )" + extraProperties +
                               LR"("replacements": [
            { "pattern": "^Freshman$", "replacement": "New" }
          ]
        }
      ]
    }
  ],
  "pages": []
})" };

        ReportBuilder builder;
        const auto pages = builder.LoadConfiguration(config, tempDir + L"wisteria-mutate-test.json",
                                                     wxTheApp->GetTopWindow());
        wxRemoveFile(csvPath);
        CHECK(pages.empty());

        const auto dataset = builder.GetDatasets().find(L"Students");
        REQUIRE(dataset != builder.GetDatasets().cend());
        const auto col = dataset->second->GetCategoricalColumn(L"Level");
        REQUIRE(col != dataset->second->GetCategoricalColumns().cend());
        std::vector<wxString> labels;
        for (size_t i = 0; i < dataset->second->GetRowCount(); ++i)
            {
            labels.push_back(col->GetValueAsLabel(i));
            }
        return labels;
    };

    SECTION("Unmatched values are missing data by default")
        {
        CHECK(loadLabels(wxString{}) == std::vector<wxString>{ L"New", wxString{}, wxString{} });
        }

    SECTION("Unmatched values are missing data if keep-unmatched is false")
        {
        CHECK(loadLabels(L"\"keep-unmatched\": false, ") ==
              std::vector<wxString>{ L"New", wxString{}, wxString{} });
        }

    SECTION("Unmatched values are kept if keep-unmatched is true")
        {
        CHECK(loadLabels(L"\"keep-unmatched\": true, ") ==
              std::vector<wxString>{ L"New", L"Sophomore", L"Junior" });
        }
    }

TEST_CASE("ReportBuilder records the values from before a mutation", "[reportbuilder][mutate]")
    {
    const wxString tempDir{ wxFileName::GetTempDir() + wxFileName::GetPathSeparator() };
    const wxString csvPath{ tempDir + L"wisteria-mutate-source-test.csv" };
        {
        wxFile csvFile{ csvPath, wxFile::write };
        REQUIRE(csvFile.IsOpened());
        csvFile.Write(L"Name,Class\nIsabelle,Freshman\nEmma,Sophomore\nLuna,Freshman\n");
        }

    // the second recode edits the result of the first one
    const wxString config{ LR"({
  "name": "Mutate test",
  "datasets": [
    {
      "name": "Students",
      "path": "wisteria-mutate-source-test.csv",
      "categorical-columns": [ { "name": "Name" }, { "name": "Class" } ],
      "mutate-categorical-columns": [
        {
          "source-column": "Class",
          "target-column": "Class",
          "replacements": [ { "pattern": "^Freshman$", "replacement": "New" } ]
        },
        {
          "source-column": "Class",
          "target-column": "Class",
          "replacements": [ { "pattern": "^New$", "replacement": "First Year" } ]
        }
      ]
    }
  ],
  "pages": []
})" };

    ReportBuilder builder;
    const auto pages = builder.LoadConfiguration(
        config, tempDir + L"wisteria-mutate-source-test.json", wxTheApp->GetTopWindow());
    wxRemoveFile(csvPath);
    CHECK(pages.empty());

    const auto options = builder.GetDatasetTransformOptions().find(L"Students");
    REQUIRE(options != builder.GetDatasetTransformOptions().cend());
    const auto& mutations = options->second.m_mutateCategoricalColumns;
    REQUIRE(mutations.size() == 2);

    REQUIRE(mutations[0].m_sourceValues.size() == 2);
    CHECK(mutations[0].m_sourceValues[0].first == L"Freshman");
    CHECK(mutations[0].m_sourceValues[0].second == 2);
    CHECK(mutations[0].m_sourceValues[1].first == L"Sophomore");
    CHECK(mutations[0].m_sourceValues[1].second == 1);

    REQUIRE(mutations[1].m_sourceValues.size() == 2);
    CHECK(mutations[1].m_sourceValues[0].first == L"New");
    CHECK(mutations[1].m_sourceValues[0].second == 2);
    CHECK(mutations[1].m_sourceValues[1].first == L"Sophomore");
    }
