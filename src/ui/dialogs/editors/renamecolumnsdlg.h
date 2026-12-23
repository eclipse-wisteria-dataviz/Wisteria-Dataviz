/** @addtogroup UI
    @brief User interface classes.
    @date 2005-2026
    @copyright Blake Madden
    @author Blake Madden
    @details This program is free software; you can redistribute it and/or modify
     it under the terms of the 3-Clause BSD License.

     SPDX-License-Identifier: BSD-3-Clause
@{*/

#ifndef RENAME_COLUMNS_DLG_H
#define RENAME_COLUMNS_DLG_H

#include "../../reporting/reportbuilder.h"
#include "../dialogwithhelp.h"
#include <memory>
#include <utility>
#include <vector>
#include <wx/grid.h>
#include <wx/wx.h>

namespace Wisteria::UI
    {
    /// @brief Dialog for renaming a dataset's columns from a data dictionary file.
    /// @details The dictionary is loaded only while the dialog is open and is not
    ///     added to the project.
    class RenameColumnsDlg final : public DialogWithHelp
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
        RenameColumnsDlg(const ReportBuilder* reportBuilder, const wxString& datasetName,
                         wxWindow* parent, wxWindowID id = wxID_ANY,
                         const wxPoint& pos = wxDefaultPosition, const wxSize& size = wxDefaultSize,
                         long style = wxDEFAULT_DIALOG_STYLE | wxCLIP_CHILDREN | wxRESIZE_BORDER);

        /// @private
        RenameColumnsDlg(const RenameColumnsDlg&) = delete;
        /// @private
        RenameColumnsDlg& operator=(const RenameColumnsDlg&) = delete;

        /// @returns The name of the selected dataset.
        [[nodiscard]]
        wxString GetSelectedDatasetName() const;

        /// @returns The old and new column names, in the order to apply them.
        [[nodiscard]]
        const std::vector<std::pair<wxString, wxString>>& GetRenames() const noexcept
            {
            return m_renames;
            }

      private:
        /// @brief The columns in the preview grid.
        enum GridColumn
            {
            ColumnName,
            NewName,
            Status,
            GRID_COLUMN_COUNT
            };

        void CreateControls();
        bool Validate() final;
        void OnBrowse();
        void PopulateDictionaryColumns();
        void UpdatePreview();

        /// @returns The selected dataset, or null if none.
        [[nodiscard]]
        std::shared_ptr<const Data::Dataset> GetSelectedDataset() const;
        /// @returns The dataset's column names, in the order that they are renamed.
        [[nodiscard]]
        std::vector<wxString> GetDatasetColumnNames() const;
        /// @returns The dataset's columns that the project's other commands, or the
        ///     subsets, pivots, and joins made from it, refer to. These must keep their names.
        [[nodiscard]]
        std::vector<wxString> GetColumnsUsedByCommands() const;
        /// @returns The name of a selected dictionary column.
        /// @param index The selection.
        [[nodiscard]]
        wxString GetDictionaryColumnName(int index) const;

        const ReportBuilder* m_reportBuilder{ nullptr };
        // the dictionary, which is only kept while the dialog is open
        std::shared_ptr<Data::Dataset> m_dictionary;
        std::vector<std::pair<wxString, wxString>> m_renames;

        wxChoice* m_datasetChoice{ nullptr };
        wxTextCtrl* m_filePathCtrl{ nullptr };
        wxChoice* m_codeChoice{ nullptr };
        wxChoice* m_titleChoice{ nullptr };
        wxGrid* m_previewGrid{ nullptr };

        std::vector<wxString> m_datasetNames;
        std::vector<wxString> m_dictionaryColumns;

        // DDX
        int m_datasetIndex{ wxNOT_FOUND };
        wxString m_dictionaryFilePath;
        int m_codeIndex{ wxNOT_FOUND };
        int m_titleIndex{ wxNOT_FOUND };
        };
    } // namespace Wisteria::UI

/** @}*/

#endif // RENAME_COLUMNS_DLG_H
