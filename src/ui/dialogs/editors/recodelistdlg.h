/** @addtogroup UI
    @brief User interface classes.
    @date 2005-2026
    @copyright Blake Madden
    @author Blake Madden
    @details This program is free software; you can redistribute it and/or modify
     it under the terms of the 3-Clause BSD License.

     SPDX-License-Identifier: BSD-3-Clause
@{*/

#ifndef RECODE_LIST_DLG_H
#define RECODE_LIST_DLG_H

#include "../../reporting/reportbuilder.h"
#include "../dialogwithhelp.h"
#include <utility>
#include <vector>
#include <wx/wx.h>

namespace Wisteria::UI
    {
    /// @brief Dialog for selecting one of the project's recodes to edit or remove.
    /// @details @c ShowModal() returns @c wxID_EDIT or @c wxID_DELETE for the
    ///     selected recode, or @c wxID_CANCEL.
    class RecodeListDlg final : public DialogWithHelp
        {
      public:
        /** @brief Constructor.
            @param reportBuilder The report builder containing the project's datasets.
            @param datasetName The dataset whose first recode is initially selected
                (may be empty).
            @param parent The parent window.
            @param id The window ID.
            @param pos The screen position.
            @param size The window size.
            @param style The window style.*/
        RecodeListDlg(const ReportBuilder* reportBuilder, const wxString& datasetName,
                      wxWindow* parent, wxWindowID id = wxID_ANY,
                      const wxPoint& pos = wxDefaultPosition, const wxSize& size = wxDefaultSize,
                      long style = wxDEFAULT_DIALOG_STYLE | wxCLIP_CHILDREN | wxRESIZE_BORDER);

        /// @private
        RecodeListDlg(const RecodeListDlg&) = delete;
        /// @private
        RecodeListDlg& operator=(const RecodeListDlg&) = delete;

        /// @returns @c true if the project has any recodes.
        [[nodiscard]]
        bool HasRecodes() const noexcept
            {
            return !m_recodes.empty();
            }

        /// @returns The name of the dataset that the selected recode belongs to.
        [[nodiscard]]
        wxString GetSelectedDatasetName() const;

        /// @returns The index of the selected recode within its dataset's recodes.
        [[nodiscard]]
        size_t GetSelectedRecodeIndex() const;

      private:
        void CreateControls(const wxArrayString& recodeLabels);
        void EndWithSelection(int returnCode);

        wxListBox* m_recodeList{ nullptr };

        // dataset names and recode indices, in the same order as the list
        std::vector<std::pair<wxString, size_t>> m_recodes;
        int m_selection{ wxNOT_FOUND };
        };
    } // namespace Wisteria::UI

/** @}*/

#endif // RECODE_LIST_DLG_H
