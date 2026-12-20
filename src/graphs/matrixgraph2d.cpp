///////////////////////////////////////////////////////////////////////////////
// Name:        matrixgraph2d.cpp
// Author:      Blake Madden
// Copyright:   (c) 2005-2026 Blake Madden
// License:     3-Clause BSD license
// SPDX-License-Identifier: BSD-3-Clause
///////////////////////////////////////////////////////////////////////////////

#include "matrixgraph2d.h"
#include <limits>
#include <tuple>

wxIMPLEMENT_ABSTRACT_CLASS(Wisteria::Graphs::MatrixGraph2D, Wisteria::Graphs::Graph2D);

namespace Wisteria::Graphs
    {
    //----------------------------------------------------------------
    MatrixGraph2D::MatrixGraph2D(Canvas* canvas) : Graph2D(canvas)
        {
        GetBottomXAxis().SetRange(0, 10, 0, 1, 1);
        GetLeftYAxis().SetRange(0, 10, 0, 1, 1);
        GetBottomXAxis().Show(false);
        GetLeftYAxis().Show(false);
        GetTopXAxis().Show(false);
        GetRightYAxis().Show(false);
        GetPen().SetColour(L"#BEBBBB");
        }

    //----------------------------------------------------------------
    std::vector<MatrixGraph2D::GroupRun>
    MatrixGraph2D::CollectGroupRuns(const std::vector<wxString>& groupLabels)
        {
        std::vector<GroupRun> runs;
        for (size_t i = 0; i < groupLabels.size(); ++i)
            {
            if (runs.empty() || runs.back().m_label != groupLabels[i])
                {
                runs.push_back(GroupRun{ groupLabels[i], i, 0 });
                }
            ++runs.back().m_length;
            }
        return runs;
        }

    //----------------------------------------------------------------
    wxFont MatrixGraph2D::FitFont(wxDC& dc, const wxFont& baseFont, const wxString& str,
                                  const double width, const double height,
                                  const bool measureBold /*= false*/) const
        {
        // labels drawn with a fitted font keep their scaling at 1,
        // so the axis font's size is capped at its scaled size
        const double maxFontSize{ GetBottomXAxis().GetFont().GetFractionalPointSize() *
                                  GetScaling() };
        wxFont fittedFont{ baseFont };
        fittedFont.SetFractionalPointSize(std::min(
            maxFontSize, GraphItems::Label::CalcFontSizeToFitBoundingBox(
                             dc, measureBold ? baseFont.Bold() : baseFont,
                             wxRect2DDouble{ 0, 0, std::max(1.0, width), std::max(1.0, height) },
                             str.empty() ? wxString{ L" " } : str)));
        return fittedFont;
        }

    //----------------------------------------------------------------
    MatrixGraph2D::MatrixLayout
    MatrixGraph2D::CalcMatrixLayout(wxDC& dc, const MatrixAxisLabels& rows,
                                    const MatrixAxisLabels& columns) const
        {
        wxASSERT_MSG(rows.m_groupLabels.empty() ||
                         rows.m_groupLabels.size() == rows.m_labels.size(),
                     L"Row group labels must be empty or match the row labels!");
        wxASSERT_MSG(columns.m_groupLabels.empty() ||
                         columns.m_groupLabels.size() == columns.m_labels.size(),
                     L"Column group labels must be empty or match the column labels!");

        MatrixLayout layout;
        layout.m_rowCount = rows.m_labels.size();
        layout.m_columnCount = columns.m_labels.size();
        const size_t displayRowCount{ layout.m_rowCount + rows.m_trailingLabels.size() };
        const size_t displayColumnCount{ layout.m_columnCount + columns.m_trailingLabels.size() };

        layout.m_padding = static_cast<wxCoord>(ScaleToScreenAndCanvas(LABEL_PADDING));
        const wxCoord padding{ layout.m_padding };
        const wxRect drawArea{ GetPlotAreaBoundingBox() };
        const wxFont axisFont{ GetBottomXAxis().GetFont() };

        GraphItems::Label measuringLabel{ GraphItems::GraphItemInfo{}
                                              .Scaling(GetScaling())
                                              .Pen(wxNullPen)
                                              .DPIScaling(GetDPIScaleFactor())
                                              .Font(axisFont) };
        // measures the same way as the drawn labels, which keep their scaling at 1
        GraphItems::Label fittedMeasuringLabel{
            GraphItems::GraphItemInfo{}.Pen(wxNullPen).DPIScaling(GetDPIScaleFactor())
        };
        // Returns the widest string and its measured width, the height of one line, and
        // whether the widest string is bold. The strings from the first bold one onward
        // are measured bold (those are the trailing labels, which are drawn bold).
        const auto measureWidest = [&dc](GraphItems::Label& label,
                                         const std::vector<wxString>& strings,
                                         const size_t firstBold)
        {
            wxString widestStr;
            wxCoord widestWidth{ 0 };
            wxCoord lineHeight{ 0 };
            bool widestIsBold{ false };
            const wxFont regularFont{ label.GetFont() };
            for (size_t i = 0; i < strings.size(); ++i)
                {
                const bool isBold{ i >= firstBold };
                label.GetFont() = isBold ? regularFont.Bold() : regularFont;
                label.SetText(strings[i].empty() ? wxString{ L" " } : strings[i]);
                const wxRect measured{ label.GetBoundingBox(dc) };
                if (measured.GetWidth() > widestWidth)
                    {
                    widestWidth = measured.GetWidth();
                    widestStr = strings[i];
                    widestIsBold = isBold;
                    }
                lineHeight = std::max(lineHeight, measured.GetHeight());
                }
            label.GetFont() = regularFont;
            return std::tuple{ widestStr, widestWidth, lineHeight, widestIsBold };
        };

        const auto collectLabels = [](const MatrixAxisLabels& axisLabels)
        {
            std::vector<wxString> labels{ axisLabels.m_labels };
            labels.insert(labels.cend(), axisLabels.m_trailingLabels.cbegin(),
                          axisLabels.m_trailingLabels.cend());
            return labels;
        };
        const auto collectGroupLabels = [](const std::vector<GroupRun>& runs)
        {
            std::vector<wxString> labels;
            labels.reserve(runs.size());
            for (const auto& run : runs)
                {
                labels.push_back(run.m_label);
                }
            return labels;
        };

        layout.m_rowGroupRuns = CollectGroupRuns(rows.m_groupLabels);
        layout.m_columnGroupRuns = CollectGroupRuns(columns.m_groupLabels);

        layout.m_rowLabels = collectLabels(rows);
        layout.m_columnLabels = collectLabels(columns);
        const std::vector<wxString> rowGroupLabels{ collectGroupLabels(layout.m_rowGroupRuns) };
        const std::vector<wxString> columnGroupLabels{ collectGroupLabels(
            layout.m_columnGroupRuns) };
        constexpr size_t NONE_BOLD{ std::numeric_limits<size_t>::max() };

        [[maybe_unused]] const auto [widestRowStr, widestRowWidth, rowLineHeight, widestRowIsBold] =
            measureWidest(measuringLabel, layout.m_rowLabels, layout.m_rowCount);
        [[maybe_unused]] const auto [widestColumnStr, widestColumnWidth, columnLineHeight,
                                     widestColumnIsBold] =
            measureWidest(measuringLabel, layout.m_columnLabels, layout.m_columnCount);
        // group labels are bold so that they stand out from the axis labels
        const wxFont groupFont{ axisFont.Bold() };
        GraphItems::Label groupMeasuringLabel{ GraphItems::GraphItemInfo{}
                                                   .Scaling(GetScaling())
                                                   .Pen(wxNullPen)
                                                   .DPIScaling(GetDPIScaleFactor())
                                                   .Font(groupFont) };
        [[maybe_unused]] const auto [widestRowGroupStr, widestRowGroupWidth, rowGroupLineHeight,
                                     rowGroupIsBold] =
            measureWidest(groupMeasuringLabel, rowGroupLabels, NONE_BOLD);
        [[maybe_unused]] const auto [widestColumnGroupStr, widestColumnGroupWidth,
                                     columnGroupLineHeight, columnGroupIsBold] =
            measureWidest(groupMeasuringLabel, columnGroupLabels, NONE_BOLD);

        // the space between a group's label and the axis labels, where its bracket is drawn
        layout.m_bracketGutter = padding * 2;
        const wxCoord bracketGutter{ layout.m_bracketGutter };

        // the largest cell that fits in the area, after the labels' space is taken out
        const auto calcBoxSize = [&drawArea, displayRowCount, displayColumnCount](
                                     const wxCoord labelWidth, const wxCoord labelHeight)
        {
            return std::max(
                1.0,
                std::min(safe_divide<double>(drawArea.GetWidth() - labelWidth, displayColumnCount),
                         safe_divide<double>(drawArea.GetHeight() - labelHeight, displayRowCount)));
        };

        // Space is first reserved for the labels at the axis font, so that labels never take
        // more than a third of the area in either direction.
        const wxCoord maxLabelWidth{ drawArea.GetWidth() / 3 };
        const wxCoord maxLabelHeight{ drawArea.GetHeight() / 3 };
        const wxCoord maxRowGroupSpace{ layout.m_rowGroupRuns.empty() ?
                                            0 :
                                            std::min(widestRowGroupWidth + padding + bracketGutter,
                                                     maxLabelWidth) };
        const wxCoord maxRowLabelSpace{ std::min(widestRowWidth + padding,
                                                 maxLabelWidth - maxRowGroupSpace) };
        const wxCoord maxColumnGroupSpace{
            layout.m_columnGroupRuns.empty() ?
                0 :
                std::min(columnGroupLineHeight + padding + bracketGutter, maxLabelHeight)
        };
        const wxCoord maxColumnLabelSpace{ std::min(widestColumnWidth + padding,
                                                    maxLabelHeight - maxColumnGroupSpace) };
        const double maxSpaceBoxSize{ calcBoxSize(maxRowGroupSpace + maxRowLabelSpace,
                                                  maxColumnGroupSpace + maxColumnLabelSpace) };

        layout.m_rowLabelFont = FitFont(dc, axisFont, widestRowStr, maxRowLabelSpace - padding,
                                        maxSpaceBoxSize, widestRowIsBold);
        // column labels are drawn vertically, so the string runs along the height
        layout.m_columnLabelFont =
            FitFont(dc, axisFont, widestColumnStr, maxColumnLabelSpace - padding, maxSpaceBoxSize,
                    widestColumnIsBold);
        layout.m_rowGroupFont =
            FitFont(dc, groupFont, widestRowGroupStr, maxRowGroupSpace - padding - bracketGutter,
                    drawArea.GetHeight());
        layout.m_columnGroupFont = FitFont(dc, groupFont, widestColumnGroupStr, drawArea.GetWidth(),
                                           maxColumnGroupSpace - padding - bracketGutter);

        // the space is what the labels measure with their fitted fonts
        const auto measureFitted =
            [&fittedMeasuringLabel, &measureWidest](
                const wxFont& font, const std::vector<wxString>& strings, const size_t firstBold)
        {
            fittedMeasuringLabel.GetFont() = font;
            [[maybe_unused]] const auto [widestStr, widestWidth, lineHeight, widestIsBold] =
                measureWidest(fittedMeasuringLabel, strings, firstBold);
            return std::pair{ widestWidth, lineHeight };
        };
        layout.m_rowGroupSpace =
            layout.m_rowGroupRuns.empty() ?
                0 :
                measureFitted(layout.m_rowGroupFont, rowGroupLabels, NONE_BOLD).first + padding +
                    bracketGutter;
        layout.m_rowLabelSpace =
            measureFitted(layout.m_rowLabelFont, layout.m_rowLabels, layout.m_rowCount).first +
            padding;
        layout.m_columnGroupSpace =
            layout.m_columnGroupRuns.empty() ?
                0 :
                measureFitted(layout.m_columnGroupFont, columnGroupLabels, NONE_BOLD).second +
                    padding + bracketGutter;
        layout.m_columnLabelSpace =
            measureFitted(layout.m_columnLabelFont, layout.m_columnLabels, layout.m_columnCount)
                .first +
            padding;
        layout.m_boxSize = calcBoxSize(layout.m_rowGroupSpace + layout.m_rowLabelSpace,
                                       layout.m_columnGroupSpace + layout.m_columnLabelSpace);
        const double boxSize{ layout.m_boxSize };

        // center the labels and grid within the area
        const wxCoord contentWidth{ layout.m_rowGroupSpace + layout.m_rowLabelSpace +
                                    static_cast<wxCoord>(boxSize * displayColumnCount) };
        const wxCoord contentHeight{ layout.m_columnGroupSpace + layout.m_columnLabelSpace +
                                     static_cast<wxCoord>(boxSize * displayRowCount) };
        layout.m_contentLeft =
            drawArea.GetLeft() + std::max(0, (drawArea.GetWidth() - contentWidth) / 2);
        layout.m_contentTop =
            drawArea.GetTop() + std::max(0, (drawArea.GetHeight() - contentHeight) / 2);

        layout.m_gridLeft = layout.m_contentLeft + layout.m_rowGroupSpace + layout.m_rowLabelSpace;
        layout.m_gridTop =
            layout.m_contentTop + layout.m_columnGroupSpace + layout.m_columnLabelSpace;
        layout.m_gridRight =
            layout.m_gridLeft + static_cast<wxCoord>(boxSize * layout.m_columnCount);
        layout.m_gridBottom = layout.m_gridTop + static_cast<wxCoord>(boxSize * layout.m_rowCount);
        // the outer edges, including any trailing rows and columns
        layout.m_outerRight =
            layout.m_gridLeft + static_cast<wxCoord>(boxSize * displayColumnCount);
        layout.m_outerBottom = layout.m_gridTop + static_cast<wxCoord>(boxSize * displayRowCount);

        return layout;
        }

    //----------------------------------------------------------------
    void MatrixGraph2D::AddMatrixLabels(wxDC& dc, const MatrixLayout& layout)
        {
        const double boxSize{ layout.m_boxSize };
        const wxCoord padding{ layout.m_padding };
        const wxCoord bracketGutter{ layout.m_bracketGutter };

        // the row labels, right aligned against the grid
        for (size_t row = 0; row < layout.m_rowLabels.size(); ++row)
            {
            auto rowLabel = std::make_unique<GraphItems::Label>(
                GraphItems::GraphItemInfo{ layout.m_rowLabels[row] }
                    // Font is already scaled, so leave its scaling at 1.
                    // The trailing rows' labels are bold.
                    .Font((row < layout.m_rowCount) ? layout.m_rowLabelFont :
                                                      layout.m_rowLabelFont.Bold())
                    .FontColor(GetLeftYAxis().GetFontColor())
                    .Pen(wxNullPen)
                    .Anchoring(Anchoring::TopLeftCorner)
                    .AnchorPoint(
                        wxPoint{ layout.m_gridLeft - layout.m_rowLabelSpace, layout.RowStart(row) })
                    .Padding(0, LABEL_PADDING, 0, 0)
                    .LabelPageHorizontalAlignment(PageHorizontalAlignment::RightAligned)
                    .LabelPageVerticalAlignment(PageVerticalAlignment::Centered));
            rowLabel->SetMinimumUserSizeDIPs(ToLabelDIPs(layout.m_rowLabelSpace),
                                             ToLabelDIPs(boxSize));
            AddObject(std::move(rowLabel));
            }

        // the column labels, drawn vertically and starting against the grid
        for (size_t col = 0; col < layout.m_columnLabels.size(); ++col)
            {
            auto columnLabel = std::make_unique<GraphItems::Label>(
                GraphItems::GraphItemInfo{ layout.m_columnLabels[col] }
                    .Font((col < layout.m_columnCount) ? layout.m_columnLabelFont :
                                                         layout.m_columnLabelFont.Bold())
                    .FontColor(GetBottomXAxis().GetFontColor())
                    .Pen(wxNullPen)
                    // measured below before being added, so it needs its DPI scaling now
                    .DPIScaling(GetDPIScaleFactor())
                    .Orient(Orientation::Vertical)
                    .Anchoring(Anchoring::TopLeftCorner)
                    .AnchorPoint(wxPoint{ layout.ColumnStart(col), layout.m_gridTop - padding }));
            // center the label horizontally over its column
            const wxCoord labelWidth{ columnLabel->GetBoundingBox(dc).GetWidth() };
            columnLabel->Offset((static_cast<wxCoord>(boxSize) - labelWidth) / 2, 0);
            AddObject(std::move(columnLabel));
            }

        // the group labels, the brackets spanning each group,
        // and the lines separating the groups
        // lines match their group labels' colors
        const wxPen rowSeparatorPen{ GetLeftYAxis().GetFontColor(), 1 };
        const wxPen rowBracketPen{ GetLeftYAxis().GetFontColor(), 2 };
        const wxPen columnSeparatorPen{ GetBottomXAxis().GetFontColor(), 1 };
        const wxPen columnBracketPen{ GetBottomXAxis().GetFontColor(), 2 };
        for (const auto& run : layout.m_rowGroupRuns)
            {
            const wxCoord runTop{ layout.RowStart(run.m_start) };
            const wxCoord runBottom{ layout.RowStart(run.m_start + run.m_length) };
            auto groupLabel = std::make_unique<GraphItems::Label>(
                GraphItems::GraphItemInfo{ run.m_label }
                    .Font(layout.m_rowGroupFont)
                    .FontColor(GetLeftYAxis().GetFontColor())
                    .Pen(wxNullPen)
                    .Anchoring(Anchoring::TopLeftCorner)
                    .AnchorPoint(wxPoint{ layout.m_contentLeft, runTop })
                    .Padding(0, LABEL_PADDING, 0, 0)
                    .LabelPageHorizontalAlignment(PageHorizontalAlignment::RightAligned)
                    .LabelPageVerticalAlignment(PageVerticalAlignment::Centered));
            groupLabel->SetMinimumUserSizeDIPs(ToLabelDIPs(layout.m_rowGroupSpace - bracketGutter),
                                               ToLabelDIPs(boxSize * run.m_length));
            AddObject(std::move(groupLabel));

            const wxCoord bracketX{ layout.m_contentLeft + layout.m_rowGroupSpace -
                                    (bracketGutter / 2) };
            auto bracket = std::make_unique<GraphItems::Lines>(rowBracketPen, GetScaling());
            bracket->AddLine(wxPoint{ bracketX, runTop + padding },
                             wxPoint{ bracketX, runBottom - padding });
            AddObject(std::move(bracket));

            if (run.m_start > 0)
                {
                auto separator = std::make_unique<GraphItems::Lines>(rowSeparatorPen, GetScaling());
                separator->AddLine(wxPoint{ layout.m_contentLeft, runTop },
                                   wxPoint{ layout.m_outerRight, runTop });
                AddObject(std::move(separator));
                }
            }
        const wxCoord plotLeft{ GetPlotAreaBoundingBox().GetLeft() };
        for (size_t runIndex = 0; runIndex < layout.m_columnGroupRuns.size(); ++runIndex)
            {
            const auto& run{ layout.m_columnGroupRuns[runIndex] };
            const wxCoord runLeft{ layout.ColumnStart(run.m_start) };
            const wxCoord runRight{ layout.ColumnStart(run.m_start + run.m_length) };
            auto groupLabel = std::make_unique<GraphItems::Label>(
                GraphItems::GraphItemInfo{ run.m_label }
                    .Font(layout.m_columnGroupFont)
                    .FontColor(GetBottomXAxis().GetFontColor())
                    .Pen(wxNullPen)
                    .DPIScaling(GetDPIScaleFactor())
                    .Anchoring(Anchoring::TopLeftCorner)
                    .AnchorPoint(wxPoint{ runLeft, layout.m_contentTop })
                    .Padding(0, 0, LABEL_PADDING, 0)
                    .LabelPageHorizontalAlignment(PageHorizontalAlignment::Centered)
                    .LabelPageVerticalAlignment(PageVerticalAlignment::BottomAligned));
            groupLabel->SetMinimumUserSizeDIPs(
                ToLabelDIPs(boxSize * run.m_length),
                ToLabelDIPs(layout.m_columnGroupSpace - bracketGutter));
            // A label wider than its group would overlap its neighbors. The first group's
            // label ends at the group's right side, and the last group's label starts at the
            // group's left side, so that they extend outward. Any others are centered.
            const wxCoord overflow{ groupLabel->GetBoundingBox(dc).GetWidth() -
                                    (runRight - runLeft) };
            if (overflow > 0 && layout.m_columnGroupRuns.size() > 1)
                {
                if (runIndex == 0)
                    {
                    groupLabel->Offset(-std::min(overflow, runLeft - plotLeft), 0);
                    }
                else if (runIndex < layout.m_columnGroupRuns.size() - 1)
                    {
                    groupLabel->Offset(-overflow / 2, 0);
                    }
                }
            AddObject(std::move(groupLabel));

            const wxCoord bracketY{ layout.m_contentTop + layout.m_columnGroupSpace -
                                    (bracketGutter / 2) };
            auto bracket = std::make_unique<GraphItems::Lines>(columnBracketPen, GetScaling());
            bracket->AddLine(wxPoint{ runLeft + padding, bracketY },
                             wxPoint{ runRight - padding, bracketY });
            AddObject(std::move(bracket));

            if (run.m_start > 0)
                {
                auto separator =
                    std::make_unique<GraphItems::Lines>(columnSeparatorPen, GetScaling());
                separator->AddLine(wxPoint{ runLeft, layout.m_contentTop },
                                   wxPoint{ runLeft, layout.m_outerBottom });
                AddObject(std::move(separator));
                }
            }
        }
    } // namespace Wisteria::Graphs
