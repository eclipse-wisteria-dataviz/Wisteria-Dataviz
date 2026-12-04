/** @addtogroup UI
    @brief User interface classes.
    @date 2005-2026
    @copyright Blake Madden
    @author Blake Madden
    @details This program is free software; you can redistribute it and/or modify
     it under the terms of the 3-Clause BSD License.

     SPDX-License-Identifier: BSD-3-Clause
@{*/

#ifndef COMPARE_MEANS_DLG_H
#define COMPARE_MEANS_DLG_H

#include "../../analyses/comparemeans.h"
#include "../../reporting/reportbuilder.h"
#include "../dialogwithhelp.h"
#include <memory>
#include <vector>
#include <wx/wx.h>

namespace Wisteria::UI
    {
    /// @brief Dialog for setting up a compare means analysis.
    class CompareMeansDlg final : public DialogWithHelp
        {
      public:
        /** @brief Constructor.
            @param reportBuilder The report builder containing the project's datasets.
            @param analysis The analysis to edit (or a new one with default options).
            @param parent The parent window.
            @param caption The title of the dialog.
            @param id The window ID.
            @param pos The screen position.
            @param size The window size.
            @param style The window style.*/
        CompareMeansDlg(const ReportBuilder* reportBuilder, const Analyses::CompareMeans& analysis,
                        wxWindow* parent, const wxString& caption, wxWindowID id = wxID_ANY,
                        const wxPoint& pos = wxDefaultPosition, const wxSize& size = wxDefaultSize,
                        long style = wxDEFAULT_DIALOG_STYLE | wxCLIP_CHILDREN | wxRESIZE_BORDER);

        /// @private
        CompareMeansDlg(const CompareMeansDlg&) = delete;
        /// @private
        CompareMeansDlg& operator=(const CompareMeansDlg&) = delete;

        /// @returns A copy of the analysis passed to the constructor,
        ///     with the options from the dialog.
        [[nodiscard]]
        std::unique_ptr<Analyses::CompareMeans> GetAnalysis() const;

      private:
        void CreateControls();
        bool TransferDataFromWindow() final;
        void OnDatasetChanged();
        void OnSelectColumns();
        void UpdateColumnsLabel();
        [[nodiscard]]
        std::shared_ptr<const Data::Dataset> GetSelectedDataset() const;

        /// @brief The most grouping columns (layers) that can be selected.
        constexpr static size_t MAX_LAYERS{ Analyses::CompareMeans::MAX_LAYERS };

        const ReportBuilder* m_reportBuilder{ nullptr };
        std::unique_ptr<Analyses::CompareMeans> m_analysis;

        std::vector<wxString> m_datasetNames;
        wxString m_column;
        std::vector<wxString> m_groupColumns;

        // DDX values
        int m_datasetIndex{ 0 };
        wxString m_outputName;
        bool m_includeN{ true };
        bool m_includeMean{ true };
        bool m_includeStdDev{ true };
        bool m_repeatGroupLabels{ false };

        wxChoice* m_datasetChoice{ nullptr };
        wxStaticText* m_columnLabel{ nullptr };
        wxStaticText* m_groupsLabel{ nullptr };
        };
    } // namespace Wisteria::UI

/** @}*/

#endif // COMPARE_MEANS_DLG_H
