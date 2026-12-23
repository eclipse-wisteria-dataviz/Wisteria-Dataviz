/** @addtogroup UI
    @brief User interface classes.
    @date 2005-2026
    @copyright Blake Madden
    @author Blake Madden
    @details This program is free software; you can redistribute it and/or modify
     it under the terms of the 3-Clause BSD License.

     SPDX-License-Identifier: BSD-3-Clause
@{*/

#ifndef RECODE_DLG_H
#define RECODE_DLG_H

#include "../../reporting/reportbuilder.h"
#include "../dialogwithhelp.h"
#include <optional>
#include <vector>
#include <wx/grid.h>
#include <wx/wx.h>

namespace Wisteria::UI
    {
    /// @brief Dialog for recoding the values of a categorical column.
    class RecodeDlg final : public DialogWithHelp
        {
      public:
        /** @brief Constructor.
            @param reportBuilder The report builder containing the project's datasets.
            @param datasetName The dataset to initially select (may be empty).
            @param parent The parent window.
            @param id The window ID.
            @param pos The screen position.
            @param size The window size.
            @param style The window style.*/
        RecodeDlg(const ReportBuilder* reportBuilder, const wxString& datasetName, wxWindow* parent,
                  wxWindowID id = wxID_ANY, const wxPoint& pos = wxDefaultPosition,
                  const wxSize& size = wxDefaultSize,
                  long style = wxDEFAULT_DIALOG_STYLE | wxCLIP_CHILDREN | wxRESIZE_BORDER);

        /** @brief Constructor for editing an existing recode.
            @param reportBuilder The report builder containing the project's datasets.
            @param datasetName The dataset that the recode belongs to.
            @param mutation The recode to edit.
            @param parent The parent window.
            @param id The window ID.
            @param pos The screen position.
            @param size The window size.
            @param style The window style.*/
        RecodeDlg(const ReportBuilder* reportBuilder, const wxString& datasetName,
                  const ReportBuilder::DatasetMutateCategoricalColumn& mutation, wxWindow* parent,
                  wxWindowID id = wxID_ANY, const wxPoint& pos = wxDefaultPosition,
                  const wxSize& size = wxDefaultSize,
                  long style = wxDEFAULT_DIALOG_STYLE | wxCLIP_CHILDREN | wxRESIZE_BORDER);

        /// @private
        RecodeDlg(const RecodeDlg&) = delete;
        /// @private
        RecodeDlg& operator=(const RecodeDlg&) = delete;

        /// @returns The name of the selected dataset.
        [[nodiscard]]
        wxString GetSelectedDatasetName() const;

        /// @returns The recode, as a column mutation to apply to the selected dataset.
        [[nodiscard]]
        ReportBuilder::DatasetMutateCategoricalColumn GetMutation() const;

      private:
        /// @brief Where the recoded values are written.
        enum OutputType
            {
            NewColumn,
            SameColumn
            };

        /// @brief The columns in the values grid.
        enum GridColumn
            {
            OldValue,
            Count,
            NewValue,
            GRID_COLUMN_COUNT
            };

        /// @brief A row in the values grid.
        struct ValueRow
            {
            wxString m_label;
            wxString m_newValue;
            size_t m_count{ 0 };
            };

        void Init(const wxString& datasetName);
        void CreateControls();
        bool Validate() final;
        void PopulateColumns();
        void PopulateValues();
        void UpdateOutputControls();
        /// @brief Closes the dialog with @c wxID_EDIT, so that the caller can show
        ///     the project's recodes.
        void OnEditRecodes();

        /// @returns @c true if the project has any recodes.
        [[nodiscard]]
        bool HasRecodes() const;

        /// @returns The rows for the recode being edited.
        [[nodiscard]]
        std::vector<ValueRow> GetEditedRows() const;
        /// @returns The label that a pattern matches, or @c std::nullopt if the pattern
        ///     isn't for a single label.
        /// @param pattern The regular expression.
        [[nodiscard]]
        static std::optional<wxString> GetLabelFromPattern(const wxString& pattern);
        /// @returns The selected dataset, or null if none.
        [[nodiscard]]
        std::shared_ptr<const Data::Dataset> GetSelectedDataset() const;
        /// @returns The name of the selected column.
        [[nodiscard]]
        wxString GetSelectedColumnName() const;
        /// @returns The new value entered for a row.
        /// @param row The grid row.
        [[nodiscard]]
        wxString GetNewValue(size_t row) const;
        /// @returns @c true if any value has been changed.
        [[nodiscard]]
        bool HasChangedValues() const;
        /// @returns @c true if the project file has other commands for the dataset that
        ///     run after a recode and edit or remove a column.
        /// @param columnName The column to review.
        [[nodiscard]]
        bool IsColumnEditedAfterRecode(const wxString& columnName) const;

        const ReportBuilder* m_reportBuilder{ nullptr };
        std::optional<ReportBuilder::DatasetMutateCategoricalColumn> m_editedMutation;

        wxChoice* m_datasetChoice{ nullptr };
        wxChoice* m_columnChoice{ nullptr };
        wxRadioBox* m_outputRadio{ nullptr };
        wxStaticText* m_newNameLabel{ nullptr };
        wxTextCtrl* m_newNameCtrl{ nullptr };
        wxCheckBox* m_keepUnlistedCheck{ nullptr };
        wxGrid* m_valuesGrid{ nullptr };

        std::vector<wxString> m_datasetNames;
        std::vector<wxString> m_columnNames;
        // the column's labels, in the same order as the grid's rows
        std::vector<wxString> m_labels;

        // DDX
        int m_datasetIndex{ wxNOT_FOUND };
        int m_columnIndex{ wxNOT_FOUND };
        int m_outputType{ OutputType::NewColumn };
        wxString m_newColumnName;
        bool m_keepUnlisted{ true };
        };
    } // namespace Wisteria::UI

/** @}*/

#endif // RECODE_DLG_H
