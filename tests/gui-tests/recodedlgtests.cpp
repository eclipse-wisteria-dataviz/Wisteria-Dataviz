///////////////////////////////////////////////////////////////////////////////
// Name:        recodedlgtests.cpp
// Purpose:     Tests for loading recodes into the recode dialog and back
// Author:      Blake Madden
// Copyright:   (c) 2026 Blake Madden
// License:     3-Clause BSD license
///////////////////////////////////////////////////////////////////////////////

#include "../../src/ui/dialogs/editors/recodedlg.h"
#include <catch2/catch_test_macros.hpp>
#include <memory>
#include <utility>
#include <vector>
#include <wx/app.h>
#include <wx/checkbox.h>
#include <wx/grid.h>
#include <wx/regex.h>

using namespace Wisteria;
using namespace Wisteria::Data;

namespace
    {
    using Recode = ReportBuilder::DatasetMutateCategoricalColumn;

    constexpr int OLD_VALUE_COLUMN{ 0 };
    constexpr int COUNT_COLUMN{ 1 };
    constexpr int NEW_VALUE_COLUMN{ 2 };

    // finds the first control of a given type in a window
    template<typename T>
    T* FindControl(const wxWindow& parent)
        {
        for (auto* child : parent.GetChildren())
            {
            if (auto* control = dynamic_cast<T*>(child); control != nullptr)
                {
                return control;
                }
            if (auto* control = FindControl<T>(*child); control != nullptr)
                {
                return control;
                }
            }
        return nullptr;
        }

    Recode CreateRecode(std::vector<std::pair<wxString, wxString>> replacements,
                        std::vector<std::pair<wxString, size_t>> sourceValues)
        {
        Recode recode;
        recode.m_sourceColumn = L"Class";
        recode.m_targetColumn = L"Level";
        recode.m_replacements = std::move(replacements);
        recode.m_sourceValues = std::move(sourceValues);
        return recode;
        }

    // runs a recode on a column of labels and returns the new labels
    std::vector<wxString> ApplyRecode(const Recode& recode, const std::vector<wxString>& labels)
        {
        ColumnWithStringTable::StringTableType stringTable;
        for (size_t i = 0; i < labels.size(); ++i)
            {
            stringTable.insert(std::make_pair(static_cast<GroupIdType>(i), labels[i]));
            }
        Dataset ds;
        ds.AddCategoricalColumn(recode.m_sourceColumn, stringTable);
        for (size_t i = 0; i < labels.size(); ++i)
            {
            ds.AddRow(RowInfo().Categoricals({ static_cast<GroupIdType>(i) }));
            }

        RegExMap replacementMap;
        for (const auto& [pattern, replacement] : recode.m_replacements)
            {
            replacementMap.emplace_back(std::make_shared<wxRegEx>(pattern), replacement);
            }
        ds.MutateCategoricalColumn(recode.m_sourceColumn, recode.m_targetColumn, replacementMap,
                                   recode.m_keepUnmatched);

        const auto column = ds.GetCategoricalColumn(recode.m_targetColumn);
        std::vector<wxString> newLabels;
        for (size_t i = 0; i < ds.GetRowCount(); ++i)
            {
            newLabels.push_back(column->GetLabelFromID(column->GetValue(i)));
            }
        return newLabels;
        }
    } // namespace

TEST_CASE("RecodeDlg edits an existing recode", "[recode][dialog]")
    {
    SECTION("Values are shown and saved unchanged")
        {
        const auto recode = CreateRecode({ { L"^Freshman$", L"Lower" }, { L"^Junior$", L"Upper" } },
                                         { { L"Freshman", 12 }, { L"Junior", 7 } });
        const UI::RecodeDlg dlg(nullptr, wxString{}, recode, wxTheApp->GetTopWindow());
        const auto* grid = FindControl<wxGrid>(dlg);
        REQUIRE(grid != nullptr);

        REQUIRE(grid->GetNumberRows() == 2);
        CHECK(grid->GetCellValue(0, OLD_VALUE_COLUMN) == L"Freshman");
        CHECK(grid->GetCellValue(0, COUNT_COLUMN) == L"12");
        CHECK(grid->GetCellValue(0, NEW_VALUE_COLUMN) == L"Lower");
        CHECK(grid->GetCellValue(1, OLD_VALUE_COLUMN) == L"Junior");
        CHECK(grid->GetCellValue(1, COUNT_COLUMN) == L"7");
        CHECK(grid->GetCellValue(1, NEW_VALUE_COLUMN) == L"Upper");

        const auto edited = dlg.GetMutation();
        CHECK(edited.m_sourceColumn == L"Class");
        CHECK(edited.m_targetColumn == L"Level");
        CHECK_FALSE(edited.m_keepUnmatched);
        CHECK((edited.m_replacements == recode.m_replacements));
        }

    SECTION("Changing a value only changes its rule")
        {
        const auto recode = CreateRecode({ { L"^Freshman$", L"Lwoer" }, { L"^Junior$", L"Upper" } },
                                         { { L"Freshman", 12 }, { L"Junior", 7 } });
        const UI::RecodeDlg dlg(nullptr, wxString{}, recode, wxTheApp->GetTopWindow());
        auto* grid = FindControl<wxGrid>(dlg);
        REQUIRE(grid != nullptr);
        grid->SetCellValue(0, NEW_VALUE_COLUMN, L"Lower");

        const auto edited = dlg.GetMutation();
        REQUIRE(edited.m_replacements.size() == 2);
        CHECK(edited.m_replacements[0].first == L"^Freshman$");
        CHECK(edited.m_replacements[0].second == L"Lower");
        CHECK(edited.m_replacements[1].first == L"^Junior$");
        CHECK(edited.m_replacements[1].second == L"Upper");
        }

    SECTION("Unlisted values are blank if they aren't kept")
        {
        const auto recode = CreateRecode({ { L"^Freshman$", L"Lower" } },
                                         { { L"Freshman", 12 }, { L"Junior", 7 } });
        const UI::RecodeDlg dlg(nullptr, wxString{}, recode, wxTheApp->GetTopWindow());
        const auto* grid = FindControl<wxGrid>(dlg);
        REQUIRE(grid != nullptr);
        REQUIRE(grid->GetNumberRows() == 2);
        CHECK(grid->GetCellValue(1, OLD_VALUE_COLUMN) == L"Junior");
        CHECK(grid->GetCellValue(1, NEW_VALUE_COLUMN) == wxString{});

        const auto newLabels = ApplyRecode(dlg.GetMutation(), { L"Freshman", L"Junior" });
        CHECK(newLabels[0] == L"Lower");
        CHECK(newLabels[1] == wxString{});
        }

    SECTION("Unlisted values show their own label if they are kept")
        {
        auto recode = CreateRecode({ { L"^Freshman$", L"Lower" } },
                                   { { L"Freshman", 12 }, { L"Junior", 7 } });
        recode.m_keepUnmatched = true;
        const UI::RecodeDlg dlg(nullptr, wxString{}, recode, wxTheApp->GetTopWindow());
        const auto* grid = FindControl<wxGrid>(dlg);
        REQUIRE(grid != nullptr);
        REQUIRE(grid->GetNumberRows() == 2);
        CHECK(grid->GetCellValue(1, NEW_VALUE_COLUMN) == L"Junior");

        const auto edited = dlg.GetMutation();
        CHECK(edited.m_keepUnmatched);
        CHECK((edited.m_replacements == recode.m_replacements));
        }
    }

TEST_CASE("RecodeDlg edits a same-column recode", "[recode][dialog]")
    {
    auto recode =
        CreateRecode({ { L"^Freshman$", L"New" } }, { { L"Freshman", 12 }, { L"Junior", 7 } });
    recode.m_targetColumn = recode.m_sourceColumn;
    UI::RecodeDlg dlg(nullptr, wxString{}, recode, wxTheApp->GetTopWindow());
    // this is called when the dialog is shown
    dlg.TransferDataToWindow();

    const auto* keepCheck = FindControl<wxCheckBox>(dlg);
    REQUIRE(keepCheck != nullptr);
    CHECK(keepCheck->GetValue());
    CHECK_FALSE(keepCheck->IsThisEnabled());

    const auto* grid = FindControl<wxGrid>(dlg);
    REQUIRE(grid != nullptr);
    REQUIRE(grid->GetNumberRows() == 2);
    CHECK(grid->GetCellValue(0, NEW_VALUE_COLUMN) == L"New");
    CHECK(grid->GetCellValue(1, NEW_VALUE_COLUMN) == L"Junior");

    const auto edited = dlg.GetMutation();
    CHECK(edited.m_targetColumn == L"Class");
    CHECK((edited.m_replacements == recode.m_replacements));
    }

TEST_CASE("RecodeDlg edits a recode of missing data", "[recode][dialog]")
    {
    const std::vector<std::pair<wxString, wxString>> replacements{ { L"^Freshman$", L"Lower" },
                                                                   { L"^$", L"Unknown" } };

    SECTION("Missing data is in the data")
        {
        const auto recode = CreateRecode(replacements, { { L"Freshman", 12 }, { wxString{}, 3 } });
        const UI::RecodeDlg dlg(nullptr, wxString{}, recode, wxTheApp->GetTopWindow());
        const auto* grid = FindControl<wxGrid>(dlg);
        REQUIRE(grid != nullptr);
        REQUIRE(grid->GetNumberRows() == 2);
        CHECK(grid->GetCellValue(1, OLD_VALUE_COLUMN) == _(L"[missing data]"));
        CHECK(grid->GetCellValue(1, COUNT_COLUMN) == L"3");
        CHECK(grid->GetCellValue(1, NEW_VALUE_COLUMN) == L"Unknown");

        const auto edited = dlg.GetMutation();
        CHECK((edited.m_replacements == replacements));
        const auto newLabels = ApplyRecode(edited, { L"Freshman", wxString{} });
        CHECK(newLabels[0] == L"Lower");
        CHECK(newLabels[1] == L"Unknown");
        }

    SECTION("Missing data is no longer in the data")
        {
        const auto recode = CreateRecode(replacements, { { L"Freshman", 12 } });
        const UI::RecodeDlg dlg(nullptr, wxString{}, recode, wxTheApp->GetTopWindow());
        const auto* grid = FindControl<wxGrid>(dlg);
        REQUIRE(grid != nullptr);
        CHECK(grid->GetNumberRows() == 2);
        CHECK((dlg.GetMutation().m_replacements == replacements));
        }

    SECTION("Missing data stays missing if it isn't recoded")
        {
        const auto recode = CreateRecode({ { L"^Freshman$", L"Lower" } },
                                         { { L"Freshman", 12 }, { wxString{}, 3 } });
        const UI::RecodeDlg dlg(nullptr, wxString{}, recode, wxTheApp->GetTopWindow());
        CHECK((dlg.GetMutation().m_replacements == recode.m_replacements));
        }
    }

TEST_CASE("RecodeDlg keeps rules for values no longer in the data", "[recode][dialog]")
    {
    const auto recode = CreateRecode({ { L"^Freshman$", L"Lower" }, { L"^Sophomore$", L"Lower" } },
                                     { { L"Freshman", 12 } });
    const UI::RecodeDlg dlg(nullptr, wxString{}, recode, wxTheApp->GetTopWindow());
    const auto* grid = FindControl<wxGrid>(dlg);
    REQUIRE(grid != nullptr);
    REQUIRE(grid->GetNumberRows() == 2);
    CHECK(grid->GetCellValue(1, OLD_VALUE_COLUMN) == L"Sophomore");
    CHECK(grid->GetCellValue(1, COUNT_COLUMN) == L"0");
    CHECK(grid->GetCellValue(1, NEW_VALUE_COLUMN) == L"Lower");
    CHECK((dlg.GetMutation().m_replacements == recode.m_replacements));
    }

TEST_CASE("RecodeDlg handles labels with regex characters", "[recode][dialog]")
    {
    const std::vector<wxString> labels{ L"C++ (Intro)", L"C (Intro)", L"A\\B [1.5]", L"$5|^x*?" };
    std::vector<std::pair<wxString, wxString>> replacements;
    std::vector<std::pair<wxString, size_t>> sourceValues;
    for (size_t i = 0; i < labels.size(); ++i)
        {
        replacements.emplace_back(L"^" + wxRegEx::QuoteMeta(labels[i]) + L"$",
                                  wxString::Format(L"New %zu", i));
        sourceValues.emplace_back(labels[i], 1);
        }
    CHECK(replacements[0].first == LR"(^C\+\+ \(Intro\)$)");

    SECTION("In the data")
        {
        const auto recode = CreateRecode(replacements, sourceValues);
        const UI::RecodeDlg dlg(nullptr, wxString{}, recode, wxTheApp->GetTopWindow());
        const auto* grid = FindControl<wxGrid>(dlg);
        REQUIRE(grid != nullptr);
        REQUIRE(grid->GetNumberRows() == 4);

        const auto edited = dlg.GetMutation();
        CHECK((edited.m_replacements == replacements));
        const auto newLabels = ApplyRecode(edited, labels);
        for (size_t i = 0; i < labels.size(); ++i)
            {
            CHECK(grid->GetCellValue(static_cast<int>(i), OLD_VALUE_COLUMN) == labels[i]);
            CHECK(grid->GetCellValue(static_cast<int>(i), NEW_VALUE_COLUMN) ==
                  replacements[i].second);
            CHECK(newLabels[i] == replacements[i].second);
            }
        }

    SECTION("No longer in the data")
        {
        // the labels can only be read from the patterns
        const auto recode = CreateRecode(replacements, {});
        const UI::RecodeDlg dlg(nullptr, wxString{}, recode, wxTheApp->GetTopWindow());
        const auto* grid = FindControl<wxGrid>(dlg);
        REQUIRE(grid != nullptr);
        REQUIRE(grid->GetNumberRows() == 4);
        for (size_t i = 0; i < labels.size(); ++i)
            {
            CHECK(grid->GetCellValue(static_cast<int>(i), OLD_VALUE_COLUMN) == labels[i]);
            CHECK(grid->GetCellValue(static_cast<int>(i), COUNT_COLUMN) == L"0");
            }
        CHECK((dlg.GetMutation().m_replacements == replacements));
        }
    }
