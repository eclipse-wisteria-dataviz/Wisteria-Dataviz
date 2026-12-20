/** @addtogroup UI
    @brief User interface classes.
    @date 2005-2026
    @copyright Blake Madden
    @author Blake Madden
    @details This program is free software; you can redistribute it and/or modify
     it under the terms of the 3-Clause BSD License.

     SPDX-License-Identifier: BSD-3-Clause
@{*/

#ifndef WARNING_MESSAGE_BOX_H
#define WARNING_MESSAGE_BOX_H

#include <wx/string.h>
#include <wx/wx.h>

namespace Wisteria::UI
    {
    /// @brief Shows warnings from the global WarningManager in a message box.
    class WarningMessageBox
        {
      public:
        /// @private
        WarningMessageBox() = delete;

        /// @brief Shows a warning in a message box that the user can suppress.
        /// @param messageId The ID of the warning to show.
        /// @param parent The parent window.
        /// @param message The message to show in place of the warning's own message.
        /// @param checkBoxLabel The label of the checkbox that suppresses the warning.
        /// @returns The user's response, the previous response if the warning is suppressed,
        ///     or @c wxID_NONE if the ID is not in the WarningManager.
        static int Show(const wxString& messageId, wxWindow* parent = nullptr,
                        const wxString& message = wxString{},
                        const wxString& checkBoxLabel = wxString{});
        };
    } // namespace Wisteria::UI

/** @}*/

#endif // WARNING_MESSAGE_BOX_H
