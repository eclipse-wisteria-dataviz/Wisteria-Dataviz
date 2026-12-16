/** @addtogroup UI
    @brief User interface classes.
    @date 2005-2026
    @copyright Blake Madden
    @author Blake Madden
    @details This program is free software; you can redistribute it and/or modify
     it under the terms of the 3-Clause BSD License.

     SPDX-License-Identifier: BSD-3-Clause
@{*/

#ifndef CROSS_TAB_DLG_H
#define CROSS_TAB_DLG_H

#include "../../analyses/crosstabulation.h"
#include "../../reporting/reportbuilder.h"
#include "../dialogwithhelp.h"
#include <memory>
#include <vector>
#include <wx/wx.h>

namespace Wisteria::UI
    {
    /// @brief Dialog for setting up a cross tabulation analysis.
    class CrossTabDlg final : public DialogWithHelp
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
        CrossTabDlg(const ReportBuilder* reportBuilder, const Analyses::CrossTabulation& analysis,
                    wxWindow* parent, const wxString& caption, wxWindowID id = wxID_ANY,
                    const wxPoint& pos = wxDefaultPosition, const wxSize& size = wxDefaultSize,
                    long style = wxDEFAULT_DIALOG_STYLE | wxCLIP_CHILDREN | wxRESIZE_BORDER);

        /// @private
        CrossTabDlg(const CrossTabDlg&) = delete;
        /// @private
        CrossTabDlg& operator=(const CrossTabDlg&) = delete;

        /// @returns A copy of the analysis passed to the constructor,
        ///     with the options from the dialog.
        [[nodiscard]]
        std::unique_ptr<Analyses::CrossTabulation> GetAnalysis() const;

      private:
        void CreateControls();
        bool TransferDataFromWindow() final;
        void OnDatasetChanged();
        void OnSelectVariables();
        void UpdateVariableLabels();
        [[nodiscard]]
        std::shared_ptr<const Data::Dataset> GetSelectedDataset() const;
        [[nodiscard]]
        static bool IsTabulatable(const Data::Dataset& dataset, const wxString& column);
        [[nodiscard]]
        static bool IsWeight(const Data::Dataset& dataset, const wxString& column);
        [[nodiscard]]
        static bool IsLayer(const Data::Dataset& dataset, const wxString& column);

        const ReportBuilder* m_reportBuilder{ nullptr };
        std::unique_ptr<Analyses::CrossTabulation> m_analysis;

        std::vector<wxString> m_datasetNames;
        wxString m_rowColumn;
        wxString m_columnColumn;
        // empty if each row is counted once
        wxString m_weightColumn;
        // empty if there is no Cochran–Mantel–Haenszel test
        wxString m_layerColumn;

        // DDX values
        int m_datasetIndex{ 0 };
        wxString m_outputName;
        // the index of the CrossTabValue in the cells
        int m_cellValuesIndex{ 0 };
        bool m_showTotals{ true };
        int m_minRowTotal{ 0 };
        int m_minColumnTotal{ 0 };
        int m_numericPrecision{ Data::CrossTabulation::DEFAULT_NUMERIC_PRECISION };
        bool m_includeTests{ false };
        bool m_includeResiduals{ false };

        wxChoice* m_datasetChoice{ nullptr };
        wxStaticText* m_rowLabel{ nullptr };
        wxStaticText* m_columnLabel{ nullptr };
        wxStaticText* m_weightLabel{ nullptr };
        wxStaticText* m_layerLabel{ nullptr };
        };
    } // namespace Wisteria::UI

/** @}*/

#endif // CROSS_TAB_DLG_H
