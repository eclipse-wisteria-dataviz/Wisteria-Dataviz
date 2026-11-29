/** @addtogroup UI
    @brief User interface classes.
    @date 2005-2026
    @copyright Blake Madden
    @author Blake Madden
    @details This program is free software; you can redistribute it and/or modify
     it under the terms of the 3-Clause BSD License.

     SPDX-License-Identifier: BSD-3-Clause
@{*/

#ifndef VARIABLE_VIEW_GRID_TABLE_H
#define VARIABLE_VIEW_GRID_TABLE_H

#include "datasetgridtable.h"
#include <algorithm>
#include <cmath>
#include <memory>
#include <utility>
#include <vector>
#include <wx/grid.h>

namespace Wisteria::UI
    {
    /// @brief Cell renderer that draws an icon before the cell's text.
    class IconTextCellRenderer final : public wxGridCellStringRenderer
        {
      public:
        /// @brief Constructor.
        /// @param bmp The icon to draw.
        explicit IconTextCellRenderer(wxBitmap bmp) : m_bitmap(std::move(bmp)) {}

        /// @private
        void Draw(wxGrid& grid, wxGridCellAttr& attr, wxDC& dc, const wxRect& rect, int row,
                  int col, bool isSelected) override
            {
            // background for the whole cell (including behind the icon)
            wxGridCellRenderer::Draw(grid, attr, dc, rect, row, col, isSelected);
            if (!m_bitmap.IsOk())
                {
                wxGridCellStringRenderer::Draw(grid, attr, dc, rect, row, col, isSelected);
                return;
                }
            const int padding{ grid.FromDIP(4) };
            dc.DrawBitmap(m_bitmap, rect.x + padding,
                          rect.y + ((rect.height - m_bitmap.GetHeight()) / 2), true);
            wxRect textRect{ rect };
            textRect.x += m_bitmap.GetWidth() + (padding * 2);
            textRect.width -= m_bitmap.GetWidth() + (padding * 2);
            wxGridCellStringRenderer::Draw(grid, attr, dc, textRect, row, col, isSelected);
            }

        /// @private
        [[nodiscard]]
        wxSize GetBestSize(wxGrid& grid, wxGridCellAttr& attr, wxDC& dc, int row, int col) override
            {
            auto bestSize = wxGridCellStringRenderer::GetBestSize(grid, attr, dc, row, col);
            if (m_bitmap.IsOk())
                {
                bestSize.x += m_bitmap.GetWidth() + (grid.FromDIP(4) * 2);
                bestSize.y = std::max(bestSize.y, m_bitmap.GetHeight());
                }
            return bestSize;
            }

        /// @private
        [[nodiscard]]
        wxGridCellRenderer* Clone() const override
            {
            return new IconTextCellRenderer(m_bitmap);
            }

      private:
        wxBitmap m_bitmap;
        };

    /// @brief Read-only grid data provider that describes the columns of a dataset.
    /// @details Shows one row per dataset column (in the same order as a DatasetGridTable),
    ///     listing its name, type, decimals, value labels, missing-data codes,
    ///     and measurement level.
    class VariableViewGridTable final : public wxGridTableBase
        {
      public:
        /// @brief The columns shown in the variable view.
        enum class VariableViewColumn
            {
            Name,
            Type,
            Decimals,
            Label,
            Values,
            Missing,
            Measure,
            COLUMN_COUNT
            };

        /// @brief The measurement level of a variable.
        enum class MeasurementLevel
            {
            Nominal,
            Ordinal,
            Scale
            };

        /// @private
        VariableViewGridTable() = delete;

        /** @brief Constructor.
            @param dataset The dataset to describe.
            @param dataTable The data view's table, used for the column order.
            @param columnInfo The column preview info from the original data file (may be empty).
            @param mdCodes The import's missing-data codes (may be empty).*/
        VariableViewGridTable(const std::shared_ptr<const Data::Dataset>& dataset,
                              DatasetGridTable& dataTable,
                              const Data::Dataset::ColumnPreviewInfo& columnInfo,
                              const std::vector<std::wstring>& mdCodes)
            {
            BuildRows(dataset, dataTable, columnInfo, mdCodes);
            }

        /// @private
        [[nodiscard]]
        int GetNumberRows() final
            {
            return static_cast<int>(m_rows.size());
            }

        /// @private
        [[nodiscard]]
        int GetNumberCols() final
            {
            return static_cast<int>(VariableViewColumn::COLUMN_COUNT);
            }

        /// @private
        [[nodiscard]]
        wxString GetValue(int row, int col) final
            {
            if (row < 0 || std::cmp_greater_equal(row, m_rows.size()) || col < 0 ||
                col >= GetNumberCols())
                {
                return {};
                }
            const auto& varRow = m_rows[static_cast<size_t>(row)];
            switch (static_cast<VariableViewColumn>(col))
                {
            case VariableViewColumn::Name:
                return varRow.m_name;
            case VariableViewColumn::Type:
                return varRow.m_type;
            case VariableViewColumn::Decimals:
                return varRow.m_decimals;
            case VariableViewColumn::Label:
                return varRow.m_label;
            case VariableViewColumn::Values:
                return varRow.m_values;
            case VariableViewColumn::Missing:
                return varRow.m_missing;
            case VariableViewColumn::Measure:
                return varRow.m_measure;
            case VariableViewColumn::COLUMN_COUNT:
                break;
                }
            return {};
            }

        /// @private
        void SetValue([[maybe_unused]] int row, [[maybe_unused]] int col,
                      [[maybe_unused]] const wxString& s) final
            {
            }

        /// @returns The measurement level of the variable at the given row.
        /// @param row The grid row.
        [[nodiscard]]
        MeasurementLevel GetMeasurementLevel(const int row) const
            {
            return (row >= 0 && std::cmp_less(row, m_rows.size())) ?
                       m_rows[static_cast<size_t>(row)].m_measurementLevel :
                       MeasurementLevel::Nominal;
            }

        /// @private
        [[nodiscard]]
        wxString GetColLabelValue(int col) final
            {
            switch (static_cast<VariableViewColumn>(col))
                {
            case VariableViewColumn::Name:
                return _(L"Name");
            case VariableViewColumn::Type:
                return _(L"Type");
            case VariableViewColumn::Decimals:
                return _(L"Decimals");
            case VariableViewColumn::Label:
                return _(L"Label");
            case VariableViewColumn::Values:
                return _(L"Values");
            case VariableViewColumn::Missing:
                return _(L"Missing");
            case VariableViewColumn::Measure:
                return _(L"Measure");
            case VariableViewColumn::COLUMN_COUNT:
                break;
                }
            return {};
            }

      private:
        /// @brief The display text for one dataset column.
        struct VariableRow
            {
            wxString m_name;
            wxString m_type;
            wxString m_decimals;
            wxString m_label;
            wxString m_values;
            wxString m_missing;
            wxString m_measure;
            MeasurementLevel m_measurementLevel{ MeasurementLevel::Nominal };
            };

        /// @brief Builds the rows from the dataset, in the data view's column order.
        void BuildRows(const std::shared_ptr<const Data::Dataset>& dataset,
                       DatasetGridTable& dataTable,
                       const Data::Dataset::ColumnPreviewInfo& columnInfo,
                       const std::vector<std::wstring>& mdCodes)
            {
            if (dataset == nullptr)
                {
                return;
                }

            wxString missingText;
            for (const auto& mdCode : mdCodes)
                {
                if (!missingText.empty())
                    {
                    missingText += L", ";
                    }
                missingText += mdCode;
                }
            if (missingText.empty())
                {
                missingText = _(L"None");
                }

            const auto findPreview =
                [&columnInfo](const wxString& name) -> const Data::Dataset::ColumnPreview*
            {
                const auto colIt =
                    std::ranges::find_if(columnInfo, [&name](const auto& col)
                                         { return col.m_name.CmpNoCase(name) == 0; });
                return (colIt != columnInfo.cend()) ? &(*colIt) : nullptr;
            };

            const int colCount{ dataTable.GetNumberCols() };
            m_rows.reserve(static_cast<size_t>(colCount));
            for (int col = 0; col < colCount; ++col)
                {
                VariableRow varRow{ .m_name = dataTable.GetColLabelValue(col),
                                    .m_type = wxString{},
                                    .m_decimals = L"0",
                                    .m_label = wxString{},
                                    .m_values = _(L"None"),
                                    .m_missing = missingText,
                                    .m_measure = wxString{} };
                const auto* preview = findPreview(varRow.m_name);

                switch (dataTable.GetColumnType(col))
                    {
                case DatasetGridColumnType::Id:
                    varRow.m_type = _(L"String");
                    varRow.m_measure = _(L"Nominal");
                    break;
                case DatasetGridColumnType::Categorical:
                    {
                    varRow.m_measure = _(L"Nominal");
                    const auto catCol = dataset->GetCategoricalColumn(varRow.m_name);
                    if (catCol == dataset->GetCategoricalColumns().cend())
                        {
                        break;
                        }
                    // integer-coded columns either came from the file that way,
                    // or (without import info) have no labels in their string table
                    const bool isNumeric{
                        (preview != nullptr) ?
                            (preview->m_type == Data::Dataset::ColumnImportType::Discrete ||
                             preview->m_type ==
                                 Data::Dataset::ColumnImportType::DichotomousDiscrete) :
                            !catCol->HasValidStringTableEntries()
                    };
                    varRow.m_type = isNumeric ? _(L"Numeric") : _(L"String");
                    varRow.m_label = FormatValueLabels(*catCol, false);
                    if (const auto valuesText = FormatValueLabels(*catCol, true);
                        !valuesText.empty())
                        {
                        varRow.m_values = valuesText;
                        }
                    break;
                    }
                case DatasetGridColumnType::Date:
                    varRow.m_type = _(L"Date");
                    varRow.m_measure = _(L"Scale");
                    varRow.m_measurementLevel = MeasurementLevel::Scale;
                    break;
                case DatasetGridColumnType::Continuous:
                    {
                    varRow.m_type = (preview != nullptr && !preview->m_currencySymbol.empty()) ?
                                        _(L"Currency") :
                                        _(L"Numeric");
                    varRow.m_measure = _(L"Scale");
                    varRow.m_measurementLevel = MeasurementLevel::Scale;
                    const auto contCol = dataset->GetContinuousColumn(varRow.m_name);
                    if (contCol != dataset->GetContinuousColumns().cend())
                        {
                        varRow.m_decimals = std::to_wstring(GetMaxDecimals(contCol->GetValues()));
                        }
                    break;
                    }
                    }
                m_rows.push_back(std::move(varRow));
                }
            }

        /// @returns The string table as text (skipping the missing-data entry),
        ///     or empty if there are no labels.
        /// @param catCol The categorical column.
        /// @param showCodes @c true to show `{code, label}` pairs,
        ///     @c false to only list the labels.
        [[nodiscard]]
        static wxString FormatValueLabels(const Data::ColumnWithStringTable& catCol,
                                          const bool showCodes)
            {
            wxString valuesText;
            for (const auto& [code, label] : catCol.GetStringTable())
                {
                if (label.empty())
                    {
                    continue;
                    }
                if (!valuesText.empty())
                    {
                    valuesText += L", ";
                    }
                valuesText += showCodes ?
                                  wxString::Format(L"{%llu, %s}",
                                                   static_cast<unsigned long long>(code), label) :
                                  label;
                }
            return valuesText;
            }

        /// @returns The most decimal places used by the values (up to 6).
        /// @param values The values to review.
        [[nodiscard]]
        static int GetMaxDecimals(const std::vector<double>& values)
            {
            constexpr int MAX_DECIMALS{ 6 };
            int maxDecimals{ 0 };
            for (const auto val : values)
                {
                if (!std::isfinite(val))
                    {
                    continue;
                    }
                int decimals{ 0 };
                double scaled{ val };
                while (decimals < MAX_DECIMALS && std::abs(scaled - std::round(scaled)) >
                                                      1e-9 * std::max(1.0, std::abs(scaled)))
                    {
                    scaled *= 10;
                    ++decimals;
                    }
                maxDecimals = std::max(maxDecimals, decimals);
                if (maxDecimals == MAX_DECIMALS)
                    {
                    break;
                    }
                }
            return maxDecimals;
            }

        std::vector<VariableRow> m_rows;
        };
    } // namespace Wisteria::UI

/** @} */

#endif // VARIABLE_VIEW_GRID_TABLE_H
