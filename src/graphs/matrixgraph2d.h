/** @addtogroup Graphics
    @brief Graphing classes.
    @date 2005-2026
    @copyright Blake Madden
    @author Blake Madden
    @details This program is free software; you can redistribute it and/or modify
     it under the terms of the 3-Clause BSD License.

     SPDX-License-Identifier: BSD-3-Clause
@{*/

#ifndef WISTERIA_MATRIX_GRAPH2D_H
#define WISTERIA_MATRIX_GRAPH2D_H

#include "graph2d.h"

namespace Wisteria::Graphs
    {
    /** @brief A graph drawn as a grid of square cells, with labeled rows and columns.
        @details This is an abstract base class. It lays out the row and column labels,
            the optional group labels and their brackets, and any trailing rows or columns
            (e.g., totals). Derived classes draw the cells into that layout.*/
    class MatrixGraph2D : public Graph2D
        {
        wxDECLARE_ABSTRACT_CLASS(MatrixGraph2D);
        MatrixGraph2D() = default;

      public:
        /** @brief Constructor.
            @param canvas The canvas that the plot is plotted on.*/
        explicit MatrixGraph2D(Canvas* canvas);

      protected:
        /// @brief The labels along one side of the matrix.
        struct MatrixAxisLabels
            {
            /// @brief The label for each category (row or column).
            std::vector<wxString> m_labels;
            /// @brief Each category's group label, or empty if the categories are not grouped.
            std::vector<wxString> m_groupLabels;
            /// @brief The labels of the trailing rows or columns (e.g., "Total"),
            ///     which are drawn bold after the categories.
            std::vector<wxString> m_trailingLabels;
            };

        /// @brief A run of consecutive categories within the same group.
        struct GroupRun
            {
            /// @brief The group's label.
            wxString m_label;
            /// @brief The first category in the run.
            size_t m_start{ 0 };
            /// @brief The number of categories in the run.
            size_t m_length{ 0 };
            };

        /// @brief Where the parts of the matrix are drawn.
        struct MatrixLayout
            {
            /// @returns Where a row starts, from the top of the grid.
            /// @param row The row's index.
            [[nodiscard]]
            wxCoord RowStart(const size_t row) const noexcept
                {
                return m_gridTop + static_cast<wxCoord>(m_boxSize * row);
                }

            /// @returns Where a column starts, from the left of the grid.
            /// @param column The column's index.
            [[nodiscard]]
            wxCoord ColumnStart(const size_t column) const noexcept
                {
                return m_gridLeft + static_cast<wxCoord>(m_boxSize * column);
                }

            /// @brief The row labels, followed by the trailing rows' labels.
            std::vector<wxString> m_rowLabels;
            /// @brief The column labels, followed by the trailing columns' labels.
            std::vector<wxString> m_columnLabels;
            /// @brief The number of category rows (without the trailing rows).
            size_t m_rowCount{ 0 };
            /// @brief The number of category columns (without the trailing columns).
            size_t m_columnCount{ 0 };
            /// @brief The runs of rows in each group.
            std::vector<GroupRun> m_rowGroupRuns;
            /// @brief The runs of columns in each group.
            std::vector<GroupRun> m_columnGroupRuns;

            /// @brief The width and height of a cell.
            double m_boxSize{ 1 };
            /// @brief The space between labels and what they label.
            wxCoord m_padding{ 0 };
            /// @brief The space between a group's label and the axis labels.
            wxCoord m_bracketGutter{ 0 };
            /// @brief The width of the row labels' area.
            wxCoord m_rowLabelSpace{ 0 };
            /// @brief The width of the row group labels' area.
            wxCoord m_rowGroupSpace{ 0 };
            /// @brief The height of the column labels' area.
            wxCoord m_columnLabelSpace{ 0 };
            /// @brief The height of the column group labels' area.
            wxCoord m_columnGroupSpace{ 0 };

            /// @brief The left of the labels and grid.
            wxCoord m_contentLeft{ 0 };
            /// @brief The top of the labels and grid.
            wxCoord m_contentTop{ 0 };
            /// @brief The left of the grid.
            wxCoord m_gridLeft{ 0 };
            /// @brief The top of the grid.
            wxCoord m_gridTop{ 0 };
            /// @brief The right of the category columns.
            wxCoord m_gridRight{ 0 };
            /// @brief The bottom of the category rows.
            wxCoord m_gridBottom{ 0 };
            /// @brief The right of the grid, including the trailing columns.
            wxCoord m_outerRight{ 0 };
            /// @brief The bottom of the grid, including the trailing rows.
            wxCoord m_outerBottom{ 0 };

            /// @brief The row labels' font.
            wxFont m_rowLabelFont;
            /// @brief The column labels' font.
            wxFont m_columnLabelFont;
            /// @brief The row group labels' font.
            wxFont m_rowGroupFont;
            /// @brief The column group labels' font.
            wxFont m_columnGroupFont;
            };

        /// @brief The padding around the labels, in DIPs.
        constexpr static wxCoord LABEL_PADDING{ 4 };

        /** @brief Lays out the labels and grid within the plot area.
            @param dc The DC to measure with.
            @param rows The labels down the rows.
            @param columns The labels across the columns.
            @returns The layout.*/
        [[nodiscard]]
        MatrixLayout CalcMatrixLayout(wxDC& dc, const MatrixAxisLabels& rows,
                                      const MatrixAxisLabels& columns) const;

        /** @brief Adds the row and column labels, the group labels, their brackets,
                and the lines between the groups.
            @param dc The DC to measure with.
            @param layout The layout from CalcMatrixLayout().*/
        void AddMatrixLabels(wxDC& dc, const MatrixLayout& layout);

        /** @returns A font that fits a string within a width and height,
                no larger than the axis font.
            @param dc The DC to measure with.
            @param baseFont The font to fit.
            @param str The string to fit.
            @param width The width to fit within.
            @param height The height to fit within.
            @param measureBold Whether to measure the string bold.
                The returned font is still based on @p baseFont.*/
        [[nodiscard]]
        wxFont FitFont(wxDC& dc, const wxFont& baseFont, const wxString& str, double width,
                       double height, bool measureBold = false) const;

        /// @returns A size converted from the screen's DPI, for labels that keep
        ///     their scaling at 1.
        /// @param value The size to convert.
        [[nodiscard]]
        wxCoord ToLabelDIPs(const double value) const
            {
            return static_cast<wxCoord>(safe_divide(value, GetDPIScaleFactor()));
            }

        /// @returns A label, followed by its group (if it has one).
        /// @param label The label.
        /// @param groupLabel The label's group, or empty if not grouped.
        [[nodiscard]]
        static wxString FormatCategoryLabel(const wxString& label, const wxString& groupLabel)
            {
            return groupLabel.empty() ? label : wxString::Format(L"%s (%s)", label, groupLabel);
            }

      private:
        /// @returns The runs of consecutive categories in each group.
        /// @param groupLabels Each category's group label, or empty if not grouped.
        [[nodiscard]]
        static std::vector<GroupRun> CollectGroupRuns(const std::vector<wxString>& groupLabels);
        };
    } // namespace Wisteria::Graphs

/** @}*/

#endif // WISTERIA_MATRIX_GRAPH2D_H
