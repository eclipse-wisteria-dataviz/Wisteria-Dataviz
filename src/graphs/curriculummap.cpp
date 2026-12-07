///////////////////////////////////////////////////////////////////////////////
// Name:        curriculummap.cpp
// Author:      Blake Madden
// Copyright:   (c) 2005-2026 Blake Madden
// License:     3-Clause BSD license
// SPDX-License-Identifier: BSD-3-Clause
///////////////////////////////////////////////////////////////////////////////

#include "curriculummap.h"
#include <map>
#include <set>
#include <wx/tokenzr.h>

wxIMPLEMENT_DYNAMIC_CLASS(Wisteria::Graphs::CurriculumMap, Wisteria::Graphs::MatrixGraph2D);

namespace Wisteria::Graphs
    {
    //----------------------------------------------------------------
    CurriculumMap::CurriculumMap(Canvas* canvas) : MatrixGraph2D(canvas) {}

    //----------------------------------------------------------------
    std::vector<CurriculumLevel> CurriculumMap::GetDefaultLevels()
        {
        return { CurriculumLevel{ L"I", _(L"Introduced"), wxColour{ L"#C6DBEF" } },
                 CurriculumLevel{ L"R", _(L"Reinforced"), wxColour{ L"#6BAED6" } },
                 CurriculumLevel{ L"M", _(L"Mastered"), wxColour{ L"#08519C" } } };
        }

    //----------------------------------------------------------------
    void CurriculumMap::SetData(const std::shared_ptr<const Data::Dataset>& data,
                                const wxString& courseColumnName, const wxString& outcomeColumnName,
                                const wxString& levelColumnName,
                                const std::optional<wxString>& courseGroupColumnName
                                /*= std::nullopt*/,
                                const std::optional<wxString>& outcomeGroupColumnName
                                /*= std::nullopt*/)
        {
        SetDataset(data);
        GetSelectedIds().clear();
        m_courseColumnName = courseColumnName;
        m_outcomeColumnName = outcomeColumnName;
        m_levelColumnName = levelColumnName;
        m_courseGroupColumnName = courseGroupColumnName.value_or(wxString{});
        m_outcomeGroupColumnName = outcomeGroupColumnName.value_or(wxString{});

        ProcessData();
        }

    //----------------------------------------------------------------
    void CurriculumMap::SetLevels(std::vector<CurriculumLevel> levels)
        {
        m_levels = levels.empty() ? GetDefaultLevels() : std::move(levels);
        FillLevelColors();
        ProcessData();
        }

    //----------------------------------------------------------------
    void CurriculumMap::SetAssessedCode(const wxString& code)
        {
        m_assessedCode = code;
        ProcessData();
        }

    //----------------------------------------------------------------
    void CurriculumMap::FillLevelColors()
        {
        // with as many levels as the defaults, levels without a color use the defaults' colors...
        const auto defaultLevels = GetDefaultLevels();
        if (m_levels.size() == defaultLevels.size())
            {
            for (size_t i = 0; i < m_levels.size(); ++i)
                {
                if (!m_levels[i].m_color.IsOk())
                    {
                    m_levels[i].m_color = defaultLevels[i].m_color;
                    }
                }
            return;
            }

        // ...otherwise, they are shaded from light to dark blue
        const wxColour lightColor{ L"#C6DBEF" };
        const wxColour darkColor{ L"#08519C" };
        const auto blend =
            [](const unsigned char start, const unsigned char end, const double fraction)
        {
            return static_cast<unsigned char>(
                std::lround(start + ((static_cast<double>(end) - start) * fraction)));
        };
        for (size_t i = 0; i < m_levels.size(); ++i)
            {
            if (m_levels[i].m_color.IsOk())
                {
                continue;
                }
            const double fraction{ (m_levels.size() > 1) ?
                                       safe_divide<double>(i, m_levels.size() - 1) :
                                       1.0 };
            m_levels[i].m_color = wxColour{ blend(lightColor.Red(), darkColor.Red(), fraction),
                                            blend(lightColor.Green(), darkColor.Green(), fraction),
                                            blend(lightColor.Blue(), darkColor.Blue(), fraction) };
            }
        }

    //----------------------------------------------------------------
    std::optional<size_t> CurriculumMap::FindLevel(const wxString& token) const
        {
        for (size_t i = 0; i < m_levels.size(); ++i)
            {
            if (m_levels[i].m_code.CmpNoCase(token) == 0 ||
                (!m_levels[i].m_label.empty() && m_levels[i].m_label.CmpNoCase(token) == 0))
                {
                return i;
                }
            }
        return std::nullopt;
        }

    //----------------------------------------------------------------
    void CurriculumMap::ProcessData()
        {
        m_courses.clear();
        m_outcomes.clear();
        m_cells.clear();
        m_hasAssessmentData = false;

        if (GetDataset() == nullptr)
            {
            return;
            }
        const Data::Dataset& data{ *GetDataset() };

        const auto findCategorical = [&data](const wxString& columnName)
        {
            const auto column = data.GetCategoricalColumn(columnName);
            if (column == data.GetCategoricalColumns().cend())
                {
                throw std::runtime_error(
                    wxString::Format(_(L"'%s': categorical column not found."), columnName)
                        .ToUTF8());
                }
            return column;
        };

        const auto courseColumn = findCategorical(m_courseColumnName);
        const auto outcomeColumn = findCategorical(m_outcomeColumnName);
        const bool coursesGrouped{ !m_courseGroupColumnName.empty() };
        const bool outcomesGrouped{ !m_outcomeGroupColumnName.empty() };
        const auto courseGroupColumn = coursesGrouped ? findCategorical(m_courseGroupColumnName) :
                                                        data.GetCategoricalColumns().cend();
        const auto outcomeGroupColumn = outcomesGrouped ?
                                            findCategorical(m_outcomeGroupColumnName) :
                                            data.GetCategoricalColumns().cend();

        // the levels can be categorical or continuous
        const auto levelCategorical = data.GetCategoricalColumn(m_levelColumnName);
        const bool levelIsCategorical{ levelCategorical != data.GetCategoricalColumns().cend() };
        const auto levelContinuous = data.GetContinuousColumn(m_levelColumnName);
        if (!levelIsCategorical && levelContinuous == data.GetContinuousColumns().cend())
            {
            throw std::runtime_error(
                wxString::Format(_(L"'%s': categorical or continuous column not found."),
                                 m_levelColumnName)
                    .ToUTF8());
            }

        // Groups are in the order they first appear, as are the values within each group.
        // Returns each row's category index, or nothing if its value is missing.
        const auto buildAxis = [&data](const auto& valueColumn, const auto& groupColumn,
                                       const bool isGrouped,
                                       std::vector<CurriculumCategory>& categories)
        {
            std::vector<wxString> groupOrder;
            std::map<wxString, std::vector<wxString>> groupValues;
            std::set<std::pair<wxString, wxString>> seen;
            for (size_t i = 0; i < data.GetRowCount(); ++i)
                {
                if (valueColumn->IsMissingData(i))
                    {
                    continue;
                    }
                const wxString groupLabel{ isGrouped ? groupColumn->GetValueAsLabel(i) :
                                                       wxString{} };
                const wxString valueLabel{ valueColumn->GetValueAsLabel(i) };
                if (!seen.insert(std::pair{ groupLabel, valueLabel }).second)
                    {
                    continue;
                    }
                auto& values = groupValues[groupLabel];
                if (values.empty())
                    {
                    groupOrder.push_back(groupLabel);
                    }
                values.push_back(valueLabel);
                }

            std::map<std::pair<wxString, wxString>, size_t> positions;
            for (const auto& groupLabel : groupOrder)
                {
                for (const auto& valueLabel : groupValues[groupLabel])
                    {
                    positions[std::pair{ groupLabel, valueLabel }] = categories.size();
                    categories.push_back(CurriculumCategory{ groupLabel, valueLabel });
                    }
                }

            std::vector<std::optional<size_t>> rowPositions(data.GetRowCount());
            for (size_t i = 0; i < data.GetRowCount(); ++i)
                {
                if (valueColumn->IsMissingData(i))
                    {
                    continue;
                    }
                const wxString groupLabel{ isGrouped ? groupColumn->GetValueAsLabel(i) :
                                                       wxString{} };
                rowPositions[i] =
                    positions.at(std::pair{ groupLabel, valueColumn->GetValueAsLabel(i) });
                }
            return rowPositions;
        };

        const auto coursePositions =
            buildAxis(courseColumn, courseGroupColumn, coursesGrouped, m_courses);
        const auto outcomePositions =
            buildAxis(outcomeColumn, outcomeGroupColumn, outcomesGrouped, m_outcomes);

        m_cells.assign(m_courses.size(), std::vector<CurriculumCell>(m_outcomes.size()));

        // a token is read as a level before the assessed code
        if (!m_assessedCode.empty() && FindLevel(m_assessedCode).has_value())
            {
            wxLogWarning(_(L"The assessed code '%s' is also a level's code or name, so values "
                           "with it are read as that level and not as assessed."),
                         m_assessedCode);
            }

        std::set<wxString> unknownCodes;
        for (size_t i = 0; i < data.GetRowCount(); ++i)
            {
            if (!coursePositions[i].has_value() || !outcomePositions[i].has_value())
                {
                continue;
                }
            auto& cell = m_cells[coursePositions[i].value()][outcomePositions[i].value()];

            // a token is a level or the assessed code, returning false if it is neither
            const auto applyToken = [this, &cell](const wxString& token)
            {
                if (const auto level = FindLevel(token); level.has_value())
                    {
                    if (!cell.m_level.has_value() || level.value() > cell.m_level.value())
                        {
                        cell.m_level = level;
                        }
                    return true;
                    }
                if (!m_assessedCode.empty() && token.CmpNoCase(m_assessedCode) == 0)
                    {
                    cell.m_assessed = true;
                    return true;
                    }
                return false;
            };

            // a number is matched whole, since its decimal separator may be a comma
            if (!levelIsCategorical)
                {
                if (std::isfinite(levelContinuous->GetValue(i)))
                    {
                    constexpr int LEVEL_PRECISION{ 6 };
                    const wxString cValue{ wxString::FromCDouble(levelContinuous->GetValue(i)) };
                    const wxString localValue{ wxNumberFormatter::ToString(
                        levelContinuous->GetValue(i), LEVEL_PRECISION,
                        wxNumberFormatter::Style::Style_NoTrailingZeroes) };
                    if (!applyToken(cValue) && !applyToken(localValue))
                        {
                        unknownCodes.insert(localValue);
                        }
                    }
                }
            else if (!levelCategorical->IsMissingData(i))
                {
                // a piece is first tried whole (so that a multi-word name can match),
                // then word by word
                wxStringTokenizer tokenizer{ levelCategorical->GetValueAsLabel(i), L"/,;+",
                                             wxTOKEN_STRTOK };
                while (tokenizer.HasMoreTokens())
                    {
                    wxString piece{ tokenizer.GetNextToken() };
                    piece.Trim(true).Trim(false);
                    if (piece.empty() || applyToken(piece))
                        {
                        continue;
                        }
                    wxStringTokenizer wordTokenizer{ piece, L" \t", wxTOKEN_STRTOK };
                    while (wordTokenizer.HasMoreTokens())
                        {
                        const wxString word{ wordTokenizer.GetNextToken() };
                        if (!applyToken(word))
                            {
                            unknownCodes.insert(word);
                            }
                        }
                    }
                }

            if (cell.m_assessed)
                {
                m_hasAssessmentData = true;
                }
            }

        if (!unknownCodes.empty())
            {
            wxString codeList;
            for (const auto& code : unknownCodes)
                {
                codeList.append(code).append(L", ");
                }
            codeList.RemoveLast(2);
            wxLogWarning(_(L"'%s': unknown level codes were skipped: %s"), m_levelColumnName,
                         codeList);
            }

        // the course groups are steps in a sequence (the courses are stored group by group),
        // so a level is compared to the highest level reached in the groups before it
        if (coursesGrouped)
            {
            for (size_t col = 0; col < m_outcomes.size(); ++col)
                {
                std::optional<size_t> reached;
                std::optional<size_t> reachedBefore;
                for (size_t row = 0; row < m_courses.size(); ++row)
                    {
                    if (row > 0 && m_courses[row].m_groupLabel != m_courses[row - 1].m_groupLabel)
                        {
                        reachedBefore = reached;
                        }
                    auto& cell = m_cells[row][col];
                    if (!cell.m_level.has_value())
                        {
                        continue;
                        }
                    if (reachedBefore.has_value() && cell.m_level.value() < reachedBefore.value())
                        {
                        cell.m_earlierLevel = reachedBefore;
                        }
                    reached = std::max(reached, cell.m_level);
                    }
                }
            }
        }

    //----------------------------------------------------------------
    bool CurriculumMap::IsOutcomeInSequence(const size_t outcome) const
        {
        return std::ranges::none_of(m_cells,
                                    [outcome](const auto& courseCells)
                                    {
                                        return outcome < courseCells.size() &&
                                               courseCells[outcome].m_earlierLevel.has_value();
                                    });
        }

    //----------------------------------------------------------------
    std::optional<size_t> CurriculumMap::GetHighestLevel(const size_t outcome) const
        {
        std::optional<size_t> highest;
        for (const auto& courseCells : m_cells)
            {
            if (outcome < courseCells.size() && courseCells[outcome].m_level.has_value() &&
                (!highest.has_value() || courseCells[outcome].m_level.value() > highest.value()))
                {
                highest = courseCells[outcome].m_level;
                }
            }
        return highest;
        }

    //----------------------------------------------------------------
    bool CurriculumMap::IsOutcomeMastered(const size_t outcome) const
        {
        const auto highest = GetHighestLevel(outcome);
        return highest.has_value() && highest.value() + 1 == m_levels.size();
        }

    //----------------------------------------------------------------
    bool CurriculumMap::IsOutcomeAssessed(const size_t outcome) const
        {
        return std::ranges::any_of(
            m_cells, [outcome](const auto& courseCells)
            { return outcome < courseCells.size() && courseCells[outcome].m_assessed; });
        }

    //----------------------------------------------------------------
    size_t CurriculumMap::GetCourseOutcomeCount(const size_t course) const
        {
        if (course >= m_cells.size())
            {
            return 0;
            }
        return static_cast<size_t>(std::ranges::count_if(m_cells[course], [](const auto& cell)
                                                         { return cell.m_level.has_value(); }));
        }

    //----------------------------------------------------------------
    bool CurriculumMap::IsCourseShowcased(const size_t course) const
        {
        if (m_showcasedCourses.empty())
            {
            return true;
            }
        if (course >= m_courses.size())
            {
            return false;
            }
        return std::ranges::any_of(m_showcasedCourses, [this, course](const auto& label)
                                   { return label.CmpNoCase(m_courses[course].m_label) == 0; });
        }

    //----------------------------------------------------------------
    size_t CurriculumMap::GetOutcomeCourseCount(const size_t outcome) const
        {
        return static_cast<size_t>(std::ranges::count_if(
            m_cells, [outcome](const auto& courseCells)
            { return outcome < courseCells.size() && courseCells[outcome].m_level.has_value(); }));
        }

    //----------------------------------------------------------------
    void CurriculumMap::RecalcSizes(wxDC& dc)
        {
        // if no data, then bail
        if (GetDataset() == nullptr || m_courses.empty() || m_outcomes.empty())
            {
            return;
            }

        Graph2D::RecalcSizes(dc);

        const size_t courseCount{ m_courses.size() };
        const size_t outcomeCount{ m_outcomes.size() };

        // the courses down the rows, the outcomes across the columns,
        // with the outcome summary and totals in extra rows,
        // and the course totals in an extra column
        MatrixAxisLabels rowAxis;
        MatrixAxisLabels columnAxis;
        for (const auto& course : m_courses)
            {
            rowAxis.m_labels.push_back(course.m_label);
            if (!m_courseGroupColumnName.empty())
                {
                rowAxis.m_groupLabels.push_back(course.m_groupLabel);
                }
            }
        for (const auto& outcome : m_outcomes)
            {
            columnAxis.m_labels.push_back(outcome.m_label);
            if (!m_outcomeGroupColumnName.empty())
                {
                columnAxis.m_groupLabels.push_back(outcome.m_groupLabel);
                }
            }
        if (m_showOutcomeSummary)
            {
            rowAxis.m_trailingLabels.push_back(_(L"Highest Level"));
            }
        if (m_showOutcomeTotals)
            {
            rowAxis.m_trailingLabels.push_back(_(L"Courses"));
            }
        if (m_showCourseTotals)
            {
            columnAxis.m_trailingLabels.push_back(_(L"Outcomes"));
            }

        const MatrixLayout layout{ CalcMatrixLayout(dc, rowAxis, columnAxis) };
        const double boxSize{ layout.m_boxSize };
        const wxFont axisFont{ GetBottomXAxis().GetFont() };

        // the codes are fit into the middle of the cells,
        // leaving the corners for the assessment markers
        constexpr double CODE_AREA{ 0.6 };
        wxFont codeFont{ axisFont };
        bool codeFontSet{ false };
        for (const auto& level : m_levels)
            {
            const wxFont fittedFont{ FitFont(dc, axisFont, level.m_code, boxSize * CODE_AREA,
                                             boxSize * CODE_AREA) };
            if (!codeFontSet ||
                fittedFont.GetFractionalPointSize() < codeFont.GetFractionalPointSize())
                {
                codeFont = fittedFont;
                codeFontSet = true;
                }
            }

        const auto cellPoints = [&layout](const size_t row, const size_t col)
        {
            return std::array<wxPoint, 4>{
                wxPoint{ layout.ColumnStart(col), layout.RowStart(row) },
                wxPoint{ layout.ColumnStart(col), layout.RowStart(row + 1) },
                wxPoint{ layout.ColumnStart(col + 1), layout.RowStart(row + 1) },
                wxPoint{ layout.ColumnStart(col + 1), layout.RowStart(row) }
            };
        };
        const auto cellCenter = [&layout](const size_t row, const size_t col)
        {
            return wxPoint{ layout.ColumnStart(col) +
                                ((layout.ColumnStart(col + 1) - layout.ColumnStart(col)) / 2),
                            layout.RowStart(row) +
                                ((layout.RowStart(row + 1) - layout.RowStart(row)) / 2) };
        };
        // a color, faded if it is in a course that isn't showcased
        const auto fadeColor = [this](const wxColour& color, const bool ghosted)
        {
            return (ghosted && color.IsOk() && color.Alpha() != wxALPHA_TRANSPARENT) ?
                       Colors::ColorContrast::ChangeOpacity(color, GetGhostOpacity()) :
                       color;
        };
        const auto fadePen = [&fadeColor](wxPen pen, const bool ghosted)
        {
            pen.SetColour(fadeColor(pen.GetColour(), ghosted));
            return pen;
        };

        // a cell, filled with its level's color and showing its level's code
        const auto addLevelCell = [this, &codeFont, &cellPoints, &cellCenter,
                                   &fadeColor](const size_t row, const size_t col,
                                               const std::optional<size_t>& level,
                                               const wxString& selectionLabel, const bool ghosted)
        {
            const wxColour cellColor{ fadeColor(
                level.has_value() ? m_levels[level.value()].m_color : wxTransparentColor,
                ghosted) };
            // A cell keeps its fill color in an HTML dashboard's dark mode.
            AddObject(std::make_unique<GraphItems::Polygon>(
                GraphItems::GraphItemInfo{ selectionLabel }
                    .Pen(GetPen())
                    .Brush(cellColor)
                    .Accessibility(wxSVGAttributes{}.Class(_DT(L"ink-keep heatmap-cell"))),
                cellPoints(row, col)));
            if (level.has_value())
                {
                AddObject(std::make_unique<GraphItems::Label>(
                    GraphItems::GraphItemInfo{ m_levels[level.value()].m_code }
                        .Font(codeFont)
                        .Pen(wxNullPen)
                        .Selectable(false)
                        .FontColor(fadeColor(Colors::ColorContrast::BlackOrWhiteContrast(cellColor),
                                             ghosted))
                        .Anchoring(Anchoring::Center)
                        .AnchorPoint(cellCenter(row, col))));
                }
        };

        // cells
        //------
        // the assessment markers' radius and distance from the corner, as fractions of a cell
        constexpr double MARKER_RADIUS{ 0.1 };
        constexpr double MARKER_INSET{ 0.2 };
        const size_t markerRadius{ static_cast<size_t>(
            std::max<long>(1, std::lround(safe_divide(boxSize * MARKER_RADIUS,
                                                      GetScaling() * GetDPIScaleFactor())))) };
        const wxCoord markerInset{ static_cast<wxCoord>(boxSize * MARKER_INSET) };
        // a dot in a cell's top right corner where the outcome is assessed,
        // or a red ring where it is never assessed
        const auto addAssessmentMarker =
            [this, &layout, &fadeColor, &fadePen, markerRadius,
             markerInset](const size_t row, const size_t col, const bool hollow, const bool ghosted)
        {
            // the marker keeps its colors in an HTML dashboard's dark mode
            AddObject(std::make_unique<GraphItems::Point2D>(
                GraphItems::GraphItemInfo{}
                    .Scaling(GetScaling())
                    .DPIScaling(GetDPIScaleFactor())
                    .Pen(fadePen(hollow ? GetNotAssessedPen() : GetAssessedPen(), ghosted))
                    .Brush(hollow ? wxColour{ wxTransparentColor } : fadeColor(*wxWHITE, ghosted))
                    .Selectable(false)
                    .Anchoring(Anchoring::Center)
                    .AnchorPoint(wxPoint{ layout.ColumnStart(col + 1) - markerInset,
                                          layout.RowStart(row) + markerInset })
                    .Accessibility(wxSVGAttributes{}.Class(_DT(L"ink-keep"))),
                markerRadius, Icons::IconShape::Circle));
        };
        for (size_t row = 0; row < courseCount; ++row)
            {
            const bool ghosted{ !IsCourseShowcased(row) };
            for (size_t col = 0; col < outcomeCount; ++col)
                {
                const CurriculumCell& cell{ m_cells[row][col] };
                const wxString courseStr{ FormatCategoryLabel(m_courses[row].m_label,
                                                              m_courses[row].m_groupLabel) };
                const wxString outcomeStr{ FormatCategoryLabel(m_outcomes[col].m_label,
                                                               m_outcomes[col].m_groupLabel) };
                wxString levelStr{ cell.m_level.has_value() ? GetLevelName(cell.m_level.value()) :
                                                              wxString{ _(L"Not addressed") } };
                if (cell.m_assessed)
                    {
                    levelStr += wxString::Format(L", %s", _(L"Assessed"));
                    }
                if (m_showSequenceIssues && cell.m_earlierLevel.has_value())
                    {
                    levelStr += L", " + wxString::Format(
                                            /* TRANSLATORS: %s is a level reached in an earlier
                                               course group (e.g., Mastered). */
                                            _(L"out of sequence (after %s)"),
                                            GetLevelName(cell.m_earlierLevel.value()));
                    }
                addLevelCell(row, col, cell.m_level,
                             wxString::Format(L"%s × %s: %s", courseStr, outcomeStr, levelStr),
                             ghosted);

                if (cell.m_assessed)
                    {
                    addAssessmentMarker(row, col, false, ghosted);
                    }
                }
            }

        // cells that are out of sequence are outlined afterward so that their outlines are on top
        if (m_showSequenceIssues)
            {
            for (size_t row = 0; row < courseCount; ++row)
                {
                for (size_t col = 0; col < outcomeCount; ++col)
                    {
                    if (m_cells[row][col].m_earlierLevel.has_value())
                        {
                        AddObject(std::make_unique<GraphItems::Polygon>(
                            GraphItems::GraphItemInfo{}
                                .Pen(fadePen(GetSequenceIssuePen(), !IsCourseShowcased(row)))
                                .Brush(wxTransparentColor)
                                .Selectable(false),
                            cellPoints(row, col)));
                        }
                    }
                }
            }

        // each outcome's highest level, in the row below, with a ring on the outcomes that are
        // never assessed, and the outcomes that are never mastered outlined after the separator
        // so that their outlines are on top
        std::vector<size_t> notMasteredOutcomes;
        if (m_showOutcomeSummary)
            {
            for (size_t col = 0; col < outcomeCount; ++col)
                {
                const auto highest = GetHighestLevel(col);
                const wxString outcomeStr{ FormatCategoryLabel(m_outcomes[col].m_label,
                                                               m_outcomes[col].m_groupLabel) };
                wxString summaryStr{ wxString::Format(L"%s: %s", outcomeStr,
                                                      highest.has_value() ?
                                                          GetLevelName(highest.value()) :
                                                          wxString{ _(L"Not addressed") }) };
                if (HasAssessmentData() && !IsOutcomeAssessed(col))
                    {
                    summaryStr += wxString::Format(L", %s", _(L"Not assessed"));
                    }
                addLevelCell(courseCount, col, highest, summaryStr, false);
                if (HasAssessmentData() && !IsOutcomeAssessed(col))
                    {
                    addAssessmentMarker(courseCount, col, true, false);
                    }
                if (!IsOutcomeMastered(col))
                    {
                    notMasteredOutcomes.push_back(col);
                    }
                }
            }

        // a line between the courses and the rows below them, across their labels
        if (m_showOutcomeSummary || m_showOutcomeTotals)
            {
            wxPen separatorPen{ GetLeftYAxis().GetFontColor(), 3 };
            separatorPen.SetCap(wxCAP_BUTT);
            auto separator = std::make_unique<GraphItems::Lines>(separatorPen, GetScaling());
            separator->AddLine(wxPoint{ layout.m_contentLeft, layout.m_gridBottom },
                               wxPoint{ layout.m_outerRight, layout.m_gridBottom });
            AddObject(std::move(separator));
            }

        for (const auto col : notMasteredOutcomes)
            {
            AddObject(std::make_unique<GraphItems::Polygon>(GraphItems::GraphItemInfo{}
                                                                .Pen(GetNotMasteredPen())
                                                                .Brush(wxTransparentColor)
                                                                .Selectable(false),
                                                            cellPoints(courseCount, col)));
            }

        // a bold count, centered in a cell
        const auto fitTotalFont = [this, &dc, &axisFont, boxSize](const size_t maxTotal)
        {
            return FitFont(dc, axisFont, std::to_wstring(maxTotal),
                           boxSize * math_constants::three_quarters, boxSize, true)
                .Bold();
        };
        const auto addTotal =
            [this, &cellCenter, &fadeColor](const size_t row, const size_t col, const size_t total,
                                            const wxFont& totalFont, const bool ghosted)
        {
            AddObject(std::make_unique<GraphItems::Label>(
                GraphItems::GraphItemInfo{ std::to_wstring(total) }
                    .Font(totalFont)
                    .Pen(wxNullPen)
                    .Selectable(false)
                    .FontColor(fadeColor(GetLeftYAxis().GetFontColor(), ghosted))
                    .Anchoring(Anchoring::Center)
                    .AnchorPoint(cellCenter(row, col))));
        };

        // how many courses address each outcome, in the row below the summary
        if (m_showOutcomeTotals)
            {
            const size_t totalsRow{ courseCount + (m_showOutcomeSummary ? 1 : 0) };
            size_t maxTotal{ 0 };
            for (size_t col = 0; col < outcomeCount; ++col)
                {
                maxTotal = std::max(maxTotal, GetOutcomeCourseCount(col));
                }
            const wxFont totalFont{ fitTotalFont(maxTotal) };
            for (size_t col = 0; col < outcomeCount; ++col)
                {
                addTotal(totalsRow, col, GetOutcomeCourseCount(col), totalFont, false);
                }
            }

        // how many outcomes each course addresses, in the column to the right
        if (m_showCourseTotals)
            {
            size_t maxTotal{ 0 };
            for (size_t row = 0; row < courseCount; ++row)
                {
                maxTotal = std::max(maxTotal, GetCourseOutcomeCount(row));
                }
            const wxFont totalFont{ fitTotalFont(maxTotal) };
            for (size_t row = 0; row < courseCount; ++row)
                {
                addTotal(row, outcomeCount, GetCourseOutcomeCount(row), totalFont,
                         !IsCourseShowcased(row));
                }
            }

        AddMatrixLabels(dc, layout);
        }

    //----------------------------------------------------------------
    std::unique_ptr<GraphItems::Label> CurriculumMap::CreateLegend(const LegendOptions& options)
        {
        SetLegendInfo(options);
        if (GetDataset() == nullptr || m_courses.empty() || m_outcomes.empty())
            {
            return nullptr;
            }

        auto legend = std::make_unique<GraphItems::Label>(
            GraphItems::GraphItemInfo{}
                .Padding(0, 0, 0, GraphItems::Label::GetMinLegendWidthDIPs())
                .DPIScaling(GetDPIScaleFactor())
                .FontColor(GetLeftYAxis().GetFontColor()));

        wxString legendText;
        for (const auto& level : m_levels)
            {
            legendText.append(level.m_label.empty() ?
                                  level.m_code :
                                  wxString::Format(L"%s (%s)", level.m_label, level.m_code));
            legendText.append(L"\n");
            legend->GetLegendIcons().emplace_back(Icons::IconShape::Square, GetPen(),
                                                  wxBrush{ level.m_color });
            }
        if (HasAssessmentData())
            {
            legendText.append(_(L"Assessed")).append(L"\n");
            legend->GetLegendIcons().emplace_back(Icons::IconShape::Circle, GetAssessedPen(),
                                                  *wxWHITE_BRUSH);
            }
        if (m_showOutcomeSummary)
            {
            bool anyNotMastered{ false };
            bool anyNotAssessed{ false };
            for (size_t col = 0; col < m_outcomes.size(); ++col)
                {
                anyNotMastered = anyNotMastered || !IsOutcomeMastered(col);
                anyNotAssessed = anyNotAssessed || (HasAssessmentData() && !IsOutcomeAssessed(col));
                }
            if (anyNotMastered)
                {
                legendText
                    .append(wxString::Format(
                        /* TRANSLATORS: %s is the highest level (e.g., Mastered). */
                        _(L"Never reaching %s"), GetLevelName(m_levels.size() - 1)))
                    .append(L"\n");
                legend->GetLegendIcons().emplace_back(Icons::IconShape::Square, GetNotMasteredPen(),
                                                      *wxTRANSPARENT_BRUSH);
                }
            if (anyNotAssessed)
                {
                legendText.append(_(L"Never assessed")).append(L"\n");
                legend->GetLegendIcons().emplace_back(Icons::IconShape::Circle, GetNotAssessedPen(),
                                                      *wxTRANSPARENT_BRUSH);
                }
            }
        if (m_showSequenceIssues)
            {
            const bool anyOutOfSequence{ [this]()
                                         {
                                             for (size_t col = 0; col < m_outcomes.size(); ++col)
                                                 {
                                                 if (!IsOutcomeInSequence(col))
                                                     {
                                                     return true;
                                                     }
                                                 }
                                             return false;
                                         }() };
            if (anyOutOfSequence)
                {
                legendText.append(_(L"Out of sequence")).append(L"\n");
                legend->GetLegendIcons().emplace_back(Icons::IconShape::Square,
                                                      GetSequenceIssuePen(), *wxTRANSPARENT_BRUSH);
                }
            }
        legendText.append(_(L"Not addressed")).append(L"\n");
        legend->GetLegendIcons().emplace_back(Icons::IconShape::Square, GetPen(),
                                              wxBrush{ GetPlotOrCanvasColor() });

        if (options.IsIncludingHeader())
            {
            const wxString headerText{ options.GetTitle().empty() ? wxString{ _(L"Level") } :
                                                                    options.GetTitle() };
            legendText.Prepend(wxString::Format(L"%s\n", headerText));
            legend->GetHeaderInfo()
                .Enable(true)
                .LabelAlignment(TextAlignment::FlushLeft)
                .FontColor(GetLeftYAxis().GetFontColor());
            }
        legend->SetText(legendText.Trim());

        AddReferenceLinesAndAreasToLegend(*legend);
        AdjustLegendSettings(*legend, options.GetPlacementHint());
        return legend;
        }

    //----------------------------------------------------------------
    void CurriculumMap::SetAutoAccessibilityAttributes()
        {
        if (GetDataset() == nullptr || m_courses.empty() || m_outcomes.empty())
            {
            return;
            }

        wxString label{ _(L"A curriculum map") };

        AddAccessibilityAttribute(label, GetTitle().GetText(), L": ");
        AddAccessibilityAttribute(label, GetSubtitle().GetText(), L", ");

        label += L". ";
        label += wxString::Format(
            /* TRANSLATORS: curriculum map accessibility. 1st %s is the number of courses,
               2nd %s is the number of learning outcomes. Numbers have no thousands separators. */
            _(L"%s courses by %s learning outcomes"), std::to_wstring(m_courses.size()),
            std::to_wstring(m_outcomes.size()));

        wxString notMastered;
        wxString notAssessed;
        wxString outOfSequence;
        for (size_t col = 0; col < m_outcomes.size(); ++col)
            {
            const wxString outcomeStr{ FormatCategoryLabel(m_outcomes[col].m_label,
                                                           m_outcomes[col].m_groupLabel) };
            if (!IsOutcomeMastered(col))
                {
                notMastered.append(outcomeStr).append(L", ");
                }
            if (HasAssessmentData() && !IsOutcomeAssessed(col))
                {
                notAssessed.append(outcomeStr).append(L", ");
                }
            if (m_showSequenceIssues && !IsOutcomeInSequence(col))
                {
                outOfSequence.append(outcomeStr).append(L", ");
                }
            }
        if (!notMastered.empty())
            {
            notMastered.RemoveLast(2);
            label += L". ";
            label += wxString::Format(
                /* TRANSLATORS: curriculum map accessibility. 1st %s is the highest level
                   (e.g., Mastered), 2nd %s is a list of learning outcomes. */
                _(L"Outcomes never reaching %s: %s"), GetLevelName(m_levels.size() - 1),
                notMastered);
            }
        if (!notAssessed.empty())
            {
            notAssessed.RemoveLast(2);
            label += L". ";
            label += wxString::Format(
                /* TRANSLATORS: curriculum map accessibility. %s is a list of learning outcomes. */
                _(L"Outcomes never assessed: %s"), notAssessed);
            }
        if (!outOfSequence.empty())
            {
            outOfSequence.RemoveLast(2);
            label += L". ";
            label += wxString::Format(
                /* TRANSLATORS: curriculum map accessibility. %s is a list of learning outcomes. */
                _(L"Outcomes out of sequence: %s"), outOfSequence);
            }

        AddAccessibilityAttribute(label, GetCaption().GetText(), L". ");

        if (!label.ends_with(L"."))
            {
            label += L".";
            }

        GetAutoAccessibilityAttributes() = wxSVGAttributes{}.Role(_DT(L"img")).AriaLabel(label);
        }
    } // namespace Wisteria::Graphs
