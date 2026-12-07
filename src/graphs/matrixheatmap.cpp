///////////////////////////////////////////////////////////////////////////////
// Name:        matrixheatmap.cpp
// Author:      Blake Madden
// Copyright:   (c) 2005-2026 Blake Madden
// License:     3-Clause BSD license
// SPDX-License-Identifier: BSD-3-Clause
///////////////////////////////////////////////////////////////////////////////

#include "matrixheatmap.h"

wxIMPLEMENT_DYNAMIC_CLASS(Wisteria::Graphs::MatrixHeatMap, Wisteria::Graphs::MatrixGraph2D)

    namespace Wisteria::Graphs
    {
    //----------------------------------------------------------------
    MatrixHeatMap::MatrixHeatMap(
        Canvas * canvas, const std::shared_ptr<Colors::Schemes::ColorScheme>& colors /*= nullptr*/)
        : MatrixGraph2D(canvas)
        {
        SetColorScheme(
            colors != nullptr ?
                colors :
                std::make_unique<Colors::Schemes::ColorScheme>(Colors::Schemes::ColorScheme{
                    Colors::ColorBrewer::GetColor(Colors::Color::White),
                    Colors::ColorBrewer::GetColor(Colors::Color::Black) }));
        }

    //----------------------------------------------------------------
    void MatrixHeatMap::SetData(
        const std::shared_ptr<const Data::Dataset>& data, const wxString& rowColumnName,
        const wxString& columnColumnName,
        const std::optional<wxString>& rowGroupColumnName /*= std::nullopt*/,
        const std::optional<wxString>& columnGroupColumnName
        /*= std::nullopt*/)
        {
        SetDataset(data);
        GetSelectedIds().clear();
        m_rowColumnName = rowColumnName;
        m_columnColumnName = columnColumnName;
        m_rowGroupColumnName = rowGroupColumnName.value_or(wxString{});
        m_columnGroupColumnName = columnGroupColumnName.value_or(wxString{});
        m_crossTab.Clear();
        m_cellColors.clear();

        if (GetDataset() == nullptr)
            {
            return;
            }

        m_crossTab.SetData(*GetDataset(), m_rowColumnName, m_columnColumnName, m_rowGroupColumnName,
                           m_columnGroupColumnName);
        CalcColors();
        }

    //----------------------------------------------------------------
    void MatrixHeatMap::SetCellValues(const CrossTabValue cellValues)
        {
        m_crossTab.SetCellValues(cellValues);
        CalcColors();
        }

    //----------------------------------------------------------------
    void MatrixHeatMap::SetMinimumRowTotal(const size_t minTotal)
        {
        m_crossTab.SetMinimumRowTotal(minTotal);
        CalcColors();
        }

    //----------------------------------------------------------------
    void MatrixHeatMap::SetMinimumColumnTotal(const size_t minTotal)
        {
        m_crossTab.SetMinimumColumnTotal(minTotal);
        CalcColors();
        }

    //----------------------------------------------------------------
    void MatrixHeatMap::CalcColors()
        {
        const size_t rowCount{ m_crossTab.GetRowCount() };
        const size_t columnCount{ m_crossTab.GetColumnCount() };

        // prepare the colors
        m_reversedColorSpectrum = GetColorScheme()->GetColors();
        std::ranges::reverse(m_reversedColorSpectrum);

        // combinations that never occur are left uncolored
        std::vector<double> occurringValues;
        for (size_t row = 0; row < rowCount; ++row)
            {
            for (size_t col = 0; col < columnCount; ++col)
                {
                if (m_crossTab.GetCount(row, col) > 0)
                    {
                    occurringValues.push_back(m_crossTab.GetCellValue(row, col));
                    }
                }
            }
        m_cellColors.assign(rowCount, std::vector<wxColour>(columnCount));
        if (occurringValues.empty())
            {
            return;
            }

        Colors::ColorBrewer colorBrewer;
        colorBrewer.SetColorScale(GetColorScheme()->GetColors().cbegin(),
                                  GetColorScheme()->GetColors().cend());
        const auto brewedColors = colorBrewer.BrewColors(occurringValues);
        size_t colorIndex{ 0 };
        for (size_t row = 0; row < rowCount; ++row)
            {
            for (size_t col = 0; col < columnCount; ++col)
                {
                if (m_crossTab.GetCount(row, col) > 0)
                    {
                    m_cellColors[row][col] = brewedColors[colorIndex++];
                    }
                }
            }
        }

    //----------------------------------------------------------------
    wxString MatrixHeatMap::FormatCellValue(const double value) const
        {
        if (!IsShowingPercentages())
            {
            return wxNumberFormatter::ToString(value, 0, Settings::GetDefaultNumberFormat());
            }
        const auto formatPercent = [this](const double percent)
        {
            return wxNumberFormatter::ToString(percent, m_numericPrecision,
                                               wxNumberFormatter::Style::Style_None);
        };
        // A combination that occurs never shows as 0%. Likewise, only a cell that is
        // the entire row (or column, or table) shows as 100%.
        const double smallestPercent{ std::pow(10.0, -m_numericPrecision) };
        if (value > 0 && value < smallestPercent * math_constants::half)
            {
            return wxString::Format(
                // TRANSLATORS: %s is a formatted number and %% is a literal percent sign.
                // The whole string means "less than this percent."
                _(L"<%s%%"), formatPercent(smallestPercent));
            }
        if (value >= 100 - (smallestPercent * math_constants::half) && value < 100)
            {
            return wxString::Format(
                // TRANSLATORS: %s is a formatted number and %% is a literal percent sign.
                // The whole string means "greater than this percent."
                _(L">%s%%"), formatPercent(100 - smallestPercent));
            }
        return wxString::Format(
            // TRANSLATORS: %s is a formatted number and %% is a literal percent sign
            _(L"%s%%"), formatPercent(value));
        }

    //----------------------------------------------------------------
    void MatrixHeatMap::RecalcSizes(wxDC & dc)
        {
        // if no data, then bail
        if (GetDataset() == nullptr || m_crossTab.GetRowCount() == 0 ||
            m_crossTab.GetColumnCount() == 0)
            {
            return;
            }

        Graph2D::RecalcSizes(dc);

        const size_t rowCount{ m_crossTab.GetRowCount() };
        const size_t columnCount{ m_crossTab.GetColumnCount() };

        // the labels along each axis, with the totals in an extra row and column
        MatrixAxisLabels rowAxis;
        MatrixAxisLabels columnAxis;
        for (size_t row = 0; row < rowCount; ++row)
            {
            rowAxis.m_labels.push_back(m_crossTab.GetRowLabel(row));
            if (m_crossTab.IsRowGrouped())
                {
                rowAxis.m_groupLabels.push_back(m_crossTab.GetRowGroupLabel(row));
                }
            }
        for (size_t col = 0; col < columnCount; ++col)
            {
            columnAxis.m_labels.push_back(m_crossTab.GetColumnLabel(col));
            if (m_crossTab.IsColumnGrouped())
                {
                columnAxis.m_groupLabels.push_back(m_crossTab.GetColumnGroupLabel(col));
                }
            }
        if (m_showTotals)
            {
            const wxString totalLabel{ _(L"Total") };
            rowAxis.m_trailingLabels.push_back(totalLabel);
            columnAxis.m_trailingLabels.push_back(totalLabel);
            }

        const MatrixLayout layout{ CalcMatrixLayout(dc, rowAxis, columnAxis) };
        const double boxSize{ layout.m_boxSize };
        const wxCoord gridRight{ layout.m_gridRight };
        const wxCoord gridBottom{ layout.m_gridBottom };
        const wxFont axisFont{ GetBottomXAxis().GetFont() };

        const auto formatCount = [](const size_t count)
        {
            return wxNumberFormatter::ToString(static_cast<double>(count), 0,
                                               Settings::GetDefaultNumberFormat());
        };
        // The font fits the highest cell value and the grand total (the widest of the totals,
        // which are drawn bold). The right column's totals are three quarters of a cell wide.
        const wxFont valueFont{ FitFont(dc, axisFont,
                                        FormatCellValue(m_crossTab.GetMaxCellValue()), boxSize,
                                        boxSize) };
        const wxFont grandTotalFont{ m_showTotals ?
                                         FitFont(dc, axisFont,
                                                 formatCount(m_crossTab.GetGrandTotal()),
                                                 boxSize * math_constants::three_quarters, boxSize,
                                                 true) :
                                         valueFont };
        const wxFont cellLabelFont{ (grandTotalFont.GetFractionalPointSize() <
                                     valueFont.GetFractionalPointSize()) ?
                                        grandTotalFont :
                                        valueFont };

        // the cells
        for (size_t row = 0; row < rowCount; ++row)
            {
            for (size_t col = 0; col < columnCount; ++col)
                {
                const size_t count{ m_crossTab.GetCount(row, col) };
                const wxColour cellColor{ (count > 0 && m_cellColors[row][col].IsOk()) ?
                                              m_cellColors[row][col] :
                                              wxTransparentColor };
                const wxCoord left{ layout.ColumnStart(col) };
                const wxCoord top{ layout.RowStart(row) };
                const wxCoord right{ layout.ColumnStart(col + 1) };
                const wxCoord bottom{ layout.RowStart(row + 1) };
                const std::array<wxPoint, 4> pts{ wxPoint{ left, top }, wxPoint{ left, bottom },
                                                  wxPoint{ right, bottom }, wxPoint{ right, top } };

                const wxString countStr{ wxNumberFormatter::ToString(
                    static_cast<double>(count), 0, Settings::GetDefaultNumberFormat()) };
                const wxString cellValueStr{ FormatCellValue(m_crossTab.GetCellValue(row, col)) };
                // Grouped values include their group, so same-named values in different
                // groups are told apart. Percentages also show the count that they are from.
                const wxString rowStr{ FormatCategoryLabel(m_crossTab.GetRowLabel(row),
                                                           m_crossTab.GetRowGroupLabel(row)) };
                const wxString columnStr{ FormatCategoryLabel(
                    m_crossTab.GetColumnLabel(col), m_crossTab.GetColumnGroupLabel(col)) };
                const wxString selectionLabel{
                    IsShowingPercentages() ?
                        wxString::Format(L"%s × %s: %s (%s)", rowStr, columnStr, cellValueStr,
                                         countStr) :
                        wxString::Format(L"%s × %s: %s", rowStr, columnStr, countStr)
                };
                // Keep scaling at 1 since this is set to a specific size on the plot.
                // A cell also keeps its fill color in an HTML dashboard's dark mode.
                AddObject(std::make_unique<GraphItems::Polygon>(
                    GraphItems::GraphItemInfo{ selectionLabel }
                        .Pen(GetPen())
                        .Brush(cellColor)
                        .Accessibility(wxSVGAttributes{}.Class(_DT(L"ink-keep heatmap-cell"))),
                    pts));

                if (count > 0)
                    {
                    AddObject(std::make_unique<GraphItems::Label>(
                        GraphItems::GraphItemInfo{ cellValueStr }
                            .Font(cellLabelFont)
                            .Pen(wxNullPen)
                            .Selectable(false)
                            .FontColor(Colors::ColorContrast::BlackOrWhiteContrast(cellColor))
                            .Anchoring(Anchoring::Center)
                            .AnchorPoint(wxPoint{ left + ((right - left) / 2),
                                                  top + ((bottom - top) / 2) })));
                    }
                }
            }

        // the totals, which are bold counts drawn without cells
        if (m_showTotals)
            {
            const wxFont totalFont{ cellLabelFont.Bold() };
            const auto addTotal =
                [this, &totalFont, &formatCount](const wxPoint& center, const size_t count)
            {
                AddObject(std::make_unique<GraphItems::Label>(
                    GraphItems::GraphItemInfo{ formatCount(count) }
                        .Font(totalFont)
                        .Pen(wxNullPen)
                        .Selectable(false)
                        .FontColor(GetLeftYAxis().GetFontColor())
                        .Anchoring(Anchoring::Center)
                        .AnchorPoint(center)));
            };
            // the totals in the right column are right aligned within their cells
            const wxCoord halfBox{ static_cast<wxCoord>(boxSize * math_constants::half) };
            const wxCoord quarterBox{ static_cast<wxCoord>(boxSize * math_constants::quarter) };
            // the right column's totals end where the lines between them end
            const auto addRightAlignedTotal =
                [this, &totalFont, &formatCount, boxSize, halfBox,
                 quarterBox](const wxPoint& topLeft, const size_t count)
            {
                auto rightTotalLabel = std::make_unique<GraphItems::Label>(
                    GraphItems::GraphItemInfo{ formatCount(count) }
                        .Font(totalFont)
                        .Pen(wxNullPen)
                        .Selectable(false)
                        .FontColor(GetLeftYAxis().GetFontColor())
                        .Anchoring(Anchoring::TopLeftCorner)
                        .AnchorPoint(topLeft)
                        .LabelPageHorizontalAlignment(PageHorizontalAlignment::RightAligned)
                        .LabelPageVerticalAlignment(PageVerticalAlignment::Centered));
                rightTotalLabel->SetMinimumUserSizeDIPs(ToLabelDIPs(halfBox + quarterBox),
                                                        ToLabelDIPs(boxSize));
                AddObject(std::move(rightTotalLabel));
            };

            const wxCoord totalsColumnCenter{ gridRight + halfBox };
            const wxCoord totalsRowCenter{ gridBottom + halfBox };
            // each row's total, in the column to the right
            for (size_t row = 0; row < rowCount; ++row)
                {
                addRightAlignedTotal(wxPoint{ gridRight, layout.RowStart(row) },
                                     m_crossTab.GetRowTotal(row));
                }
            // each column's total, in the row below
            for (size_t col = 0; col < columnCount; ++col)
                {
                addTotal(wxPoint{ layout.ColumnStart(col) + halfBox, totalsRowCenter },
                         m_crossTab.GetColumnTotal(col));
                }
            addRightAlignedTotal(wxPoint{ gridRight, gridBottom }, m_crossTab.GetGrandTotal());

            // short lines between each total and the next one
            auto separators = std::make_unique<GraphItems::Lines>(GetPen(), GetScaling());
            for (size_t row = 1; row <= rowCount; ++row)
                {
                const wxCoord lineY{ layout.RowStart(row) };
                separators->AddLine(wxPoint{ totalsColumnCenter - quarterBox, lineY },
                                    wxPoint{ totalsColumnCenter + quarterBox, lineY });
                }
            for (size_t col = 1; col <= columnCount; ++col)
                {
                const wxCoord lineX{ layout.ColumnStart(col) };
                separators->AddLine(wxPoint{ lineX, totalsRowCenter - quarterBox },
                                    wxPoint{ lineX, totalsRowCenter + quarterBox });
                }
            AddObject(std::move(separators));
            }

        AddMatrixLabels(dc, layout);
        }

    //----------------------------------------------------------------
    std::unique_ptr<GraphItems::Label> MatrixHeatMap::CreateLegend(const LegendOptions& options)
        {
        SetLegendInfo(options);
        if (GetDataset() == nullptr || m_crossTab.GetMaxCount() == 0)
            {
            return nullptr;
            }

        auto legend = std::make_unique<GraphItems::Label>(
            GraphItems::GraphItemInfo{
                // add spaces on the empty lines to work around SVG exporting
                // stripping out the blank lines
                wxString::Format(L"%s\n \n \n%s", FormatCellValue(m_crossTab.GetMaxCellValue()),
                                 FormatCellValue(m_crossTab.GetMinCellValue())) }
                .Padding(0, 0, 0, GraphItems::Label::GetMinLegendWidthDIPs() * 1.5)
                .DPIScaling(GetDPIScaleFactor())
                .Anchoring(Anchoring::TopLeftCorner)
                .LabelAlignment(TextAlignment::FlushLeft)
                .FontColor(GetLeftYAxis().GetFontColor()));
        if (options.IsIncludingHeader())
            {
            const auto defaultHeader = [this]()
            {
                switch (m_crossTab.GetCellValues())
                    {
                case CrossTabValue::RowPercentage:
                    return wxString{ _(L"% of Row") };
                case CrossTabValue::ColumnPercentage:
                    return wxString{ _(L"% of Column") };
                case CrossTabValue::TotalPercentage:
                    return wxString{ _(L"% of Total") };
                case CrossTabValue::Count:
                    [[fallthrough]];
                default:
                    return wxString{ _(L"Count") };
                    }
            };
            const wxString headerText{ options.GetTitle().empty() ? defaultHeader() :
                                                                    options.GetTitle() };
            legend->SetText(wxString::Format(L"%s\n", headerText) + legend->GetText());
            legend->GetHeaderInfo()
                .Enable(true)
                .LabelAlignment(TextAlignment::FlushLeft)
                .FontColor(GetLeftYAxis().GetFontColor());
            }
        legend->GetLegendIcons().emplace_back(m_reversedColorSpectrum);

        AddReferenceLinesAndAreasToLegend(*legend);
        AdjustLegendSettings(*legend, options.GetPlacementHint());
        return legend;
        }

    //----------------------------------------------------------------
    void MatrixHeatMap::SetAutoAccessibilityAttributes()
        {
        if (GetDataset() == nullptr || m_crossTab.GetRowCount() == 0 ||
            m_crossTab.GetMaxCount() == 0)
            {
            return;
            }

        wxString label{ _(L"A matrix heatmap") };

        AddAccessibilityAttribute(label, GetTitle().GetText(), L": ");
        AddAccessibilityAttribute(label, GetSubtitle().GetText(), L", ");

        label += L". ";
        label += IsShowingPercentages() ?
                     wxString::Format(
                         /* TRANSLATORS: matrix heatmap accessibility. 1st %s is the variable
                            down the rows, 2nd %s is the variable across the columns. */
                         _(L"Percentages of %s by %s"), m_rowColumnName, m_columnColumnName) :
                     wxString::Format(
                         /* TRANSLATORS: matrix heatmap accessibility. 1st %s is the variable
                            down the rows, 2nd %s is the variable across the columns. */
                         _(L"Counts of %s by %s"), m_rowColumnName, m_columnColumnName);
        label += L". ";
        // counts are written without thousands separators
        const auto formatAccessibleValue = [this](const double value)
        {
            return IsShowingPercentages() ? FormatCellValue(value) :
                                            wxString{ std::to_wstring(static_cast<size_t>(value)) };
        };
        const wxString minStr{ formatAccessibleValue(m_crossTab.GetMinCellValue()) };
        const wxString maxStr{ formatAccessibleValue(m_crossTab.GetMaxCellValue()) };
        switch (m_crossTab.GetCellValues())
            {
        case CrossTabValue::RowPercentage:
            label += wxString::Format(
                /* TRANSLATORS: matrix heatmap accessibility: range of the percentages of each
                   row's total. 1st %s is the minimum, 2nd %s is the maximum. */
                _(L"Percentages of each row's total range from %s to %s"), minStr, maxStr);
            break;
        case CrossTabValue::ColumnPercentage:
            label += wxString::Format(
                /* TRANSLATORS: matrix heatmap accessibility: range of the percentages of each
                   column's total. 1st %s is the minimum, 2nd %s is the maximum. */
                _(L"Percentages of each column's total range from %s to %s"), minStr, maxStr);
            break;
        case CrossTabValue::TotalPercentage:
            label += wxString::Format(
                /* TRANSLATORS: matrix heatmap accessibility: range of the percentages of all
                   observations. 1st %s is the minimum, 2nd %s is the maximum. */
                _(L"Percentages of the total range from %s to %s"), minStr, maxStr);
            break;
        case CrossTabValue::Count:
            [[fallthrough]];
        default:
            label += wxString::Format(
                /* TRANSLATORS: matrix heatmap accessibility: count range.
                   1st %s is the minimum, 2nd %s is the maximum. */
                _(L"Counts range from %s to %s"), minStr, maxStr);
            break;
            }
        label += L": ";

        // only the combinations that occur are listed
        for (size_t row = 0; row < m_crossTab.GetRowCount(); ++row)
            {
            for (size_t col = 0; col < m_crossTab.GetColumnCount(); ++col)
                {
                if (m_crossTab.GetCount(row, col) == 0)
                    {
                    continue;
                    }
                const wxString rowStr{ FormatCategoryLabel(m_crossTab.GetRowLabel(row),
                                                           m_crossTab.GetRowGroupLabel(row)) };
                const wxString columnStr{ FormatCategoryLabel(
                    m_crossTab.GetColumnLabel(col), m_crossTab.GetColumnGroupLabel(col)) };
                label += wxString::Format(L"%s × %s: %s, ", rowStr, columnStr,
                                          formatAccessibleValue(m_crossTab.GetCellValue(row, col)));
                }
            }
        if (label.ends_with(L", "))
            {
            label.RemoveLast(2);
            }

        if (m_showTotals)
            {
            label += L". ";
            label += wxString::Format(
                /* TRANSLATORS: matrix heatmap accessibility: number of observations counted. */
                _(L"Total: %s"), std::to_wstring(m_crossTab.GetGrandTotal()));
            }

        AddAccessibilityAttribute(label, GetCaption().GetText(), L". ");

        if (!label.ends_with(L"."))
            {
            label += L".";
            }

        GetAutoAccessibilityAttributes() = wxSVGAttributes{}.Role(_DT(L"img")).AriaLabel(label);
        }
    } // namespace Wisteria::Graphs
