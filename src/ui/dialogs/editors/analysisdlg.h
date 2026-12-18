/** @addtogroup UI
    @brief User interface classes.
    @date 2005-2026
    @copyright Blake Madden
    @author Blake Madden
    @details This program is free software; you can redistribute it and/or modify
     it under the terms of the 3-Clause BSD License.

     SPDX-License-Identifier: BSD-3-Clause
@{*/

#ifndef ANALYSIS_DLG_H
#define ANALYSIS_DLG_H

#include "../../controls/dataguidectrl.h"
#include "../../controls/sidebarbook.h"
#include "../../reporting/reportbuilder.h"
#include "../dialogwithhelp.h"
#include "../variableselectdlg.h"
#include <memory>
#include <vector>
#include <wx/wx.h>

namespace Wisteria::UI
    {
    /** @brief Base dialog for setting up an analysis.
        @details Provides a sidebar with a "Data Guide" page and an options page,
            which starts with a dataset selector.
            Derived dialogs call CreateControls(), add their controls to GetOptionsPage(),
            and then call FinalizeControls().*/
    class AnalysisDlg : public DialogWithHelp
        {
      public:
        /** @brief Constructor.
            @param reportBuilder The report builder containing the project's datasets.
            @param sourceDatasetName The dataset of the analysis being edited,
                or empty for a new analysis.
            @param parent The parent window.
            @param caption The title of the dialog.
            @param id The window ID.
            @param pos The screen position.
            @param size The window size.
            @param style The window style.*/
        AnalysisDlg(const ReportBuilder* reportBuilder, const wxString& sourceDatasetName,
                    wxWindow* parent, const wxString& caption, wxWindowID id = wxID_ANY,
                    const wxPoint& pos = wxDefaultPosition, const wxSize& size = wxDefaultSize,
                    long style = wxDEFAULT_DIALOG_STYLE | wxCLIP_CHILDREN | wxRESIZE_BORDER);

        /// @private
        AnalysisDlg(const AnalysisDlg&) = delete;
        /// @private
        AnalysisDlg& operator=(const AnalysisDlg&) = delete;

      protected:
        /** @brief Creates the sidebar, the "Data Guide" page (if GetDataGuide() has content),
                and the options page with the dataset selector.
            @param optionsLabel The label of the options page in the sidebar.*/
        void CreateControls(const wxString& optionsLabel);

        /// @brief Adds the OK/Cancel/Help buttons and finalizes the layout.
        /// @details Call after all controls are added to the options page.
        void FinalizeControls();

        /// @returns The options page, whose sizer is a vertical wxBoxSizer.
        [[nodiscard]]
        wxPanel* GetOptionsPage() const noexcept
            {
            return m_optionsPage;
            }

        /// @returns The description of the data the analysis expects.
        /// @details The "Data Guide" page is not shown when the returned guide is empty.
        [[nodiscard]]
        virtual DataGuide GetDataGuide() const
            {
            return {};
            }

        /// @brief Called after the user selects a different dataset.
        virtual void OnDatasetChanged() {}

        /// @returns The selected dataset, or @c nullptr if none.
        [[nodiscard]]
        std::shared_ptr<const Data::Dataset> GetSelectedDataset() const;

        /// @returns The name of the selected dataset, or empty if none.
        [[nodiscard]]
        wxString GetSelectedDatasetName() const;

        /** @brief Builds a variable list for the variable selection dialog from a
                Data Guide parameter.
            @param param The parameter to build the list from.
            @param defaultVariables The variables to preselect in the list.
            @returns The variable list definition.*/
        [[nodiscard]]
        static VariableSelectDlg::VariableListInfo
        MakeVariableList(const DataGuideParameter& param,
                         const std::vector<wxString>& defaultVariables);

        /// @brief ID for the Data Guide sidebar section.
        constexpr static wxWindowID ID_DATA_GUIDE_SECTION{ wxID_HIGHEST + 1 };
        /// @brief ID for the options sidebar section.
        constexpr static wxWindowID ID_OPTIONS_SECTION{ wxID_HIGHEST + 2 };

      private:
        const ReportBuilder* m_reportBuilder{ nullptr };
        std::vector<wxString> m_datasetNames;

        // DDX values
        int m_datasetIndex{ 0 };

        wxChoice* m_datasetChoice{ nullptr };
        SideBarBook* m_sideBarBook{ nullptr };
        wxPanel* m_optionsPage{ nullptr };
        };
    } // namespace Wisteria::UI

/** @}*/

#endif // ANALYSIS_DLG_H
