/** @addtogroup UI
    @brief User interface classes.
    @date 2005-2026
    @copyright Blake Madden
    @author Blake Madden
    @details This program is free software; you can redistribute it and/or modify
     it under the terms of the 3-Clause BSD License.

     SPDX-License-Identifier: BSD-3-Clause
@{*/

#ifndef FREQUENCIES_DLG_H
#define FREQUENCIES_DLG_H

#include "../../analyses/frequencies.h"
#include "analysisdlg.h"
#include <memory>
#include <vector>
#include <wx/wx.h>

namespace Wisteria::UI
    {
    /// @brief Dialog for setting up a frequencies analysis.
    class FrequenciesDlg final : public AnalysisDlg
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
        FrequenciesDlg(const ReportBuilder* reportBuilder, const Analyses::Frequencies& analysis,
                       wxWindow* parent, const wxString& caption, wxWindowID id = wxID_ANY,
                       const wxPoint& pos = wxDefaultPosition, const wxSize& size = wxDefaultSize,
                       long style = wxDEFAULT_DIALOG_STYLE | wxCLIP_CHILDREN | wxRESIZE_BORDER);

        /// @private
        FrequenciesDlg(const FrequenciesDlg&) = delete;
        /// @private
        FrequenciesDlg& operator=(const FrequenciesDlg&) = delete;

        /// @returns A copy of the analysis passed to the constructor,
        ///     with the options from the dialog.
        [[nodiscard]]
        std::unique_ptr<Analyses::Frequencies> GetAnalysis() const;

      private:
        void CreateControls();
        bool TransferDataFromWindow() final;
        void OnDatasetChanged() final;
        void OnSelectVariable();
        void UpdateVariableLabel();
        [[nodiscard]]
        DataGuide GetDataGuide() const final;
        /// @returns The variables of the analysis, in the order of the variable selection lists.
        [[nodiscard]]
        static std::vector<DataGuideParameter> GetParameters();
        [[nodiscard]]
        static bool IsTabulatable(const Data::Dataset& dataset, const wxString& column);

        std::unique_ptr<Analyses::Frequencies> m_analysis;

        wxString m_column;

        // DDX values
        wxString m_outputName;
        bool m_showTotals{ true };
        int m_minFrequency{ 0 };
        int m_numericPrecision{ Data::CrossTabulation::DEFAULT_NUMERIC_PRECISION };

        wxStaticText* m_variableLabel{ nullptr };
        };
    } // namespace Wisteria::UI

/** @}*/

#endif // FREQUENCIES_DLG_H
