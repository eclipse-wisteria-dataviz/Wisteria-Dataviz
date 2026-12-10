/** @addtogroup UI
    @brief User interface classes.
    @date 2005-2026
    @copyright Blake Madden
    @author Blake Madden
    @details This program is free software; you can redistribute it and/or modify
     it under the terms of the 3-Clause BSD License.

     SPDX-License-Identifier: BSD-3-Clause
@{*/

#ifndef INSERT_WILMARTH_BRIDGE_PLOT_DIALOG_H
#define INSERT_WILMARTH_BRIDGE_PLOT_DIALOG_H

#include "../../graphs/wilmarth_bridge_plot.h"
#include "insertgraphdlg.h"
#include <vector>
#include <wx/datectrl.h>
#include <wx/wx.h>

namespace Wisteria::UI
    {
    /** @brief Dialog for inserting a Wilmarth bridge plot into a canvas cell.
        @details Extends InsertGraphDlg with an "Options" page containing:
            - A dataset selector (from the project's datasets).
            - A "Variables..." button that opens a VariableSelectDlg
              for selecting the label, exit, entry, status, and intermediate event columns.
            - Labels showing the current variable selections.
            - The study period (first period and study end), as numbers or dates
              depending on the exit column's type.
            - Display options (fade effect, observation display, survival statistics,
              event, censored, and survived markers and their legend labels).*/
    class InsertWilmarthBridgePlotDlg final : public InsertGraphDlg
        {
      public:
        /** @brief Constructor.
            @param canvas The canvas whose grid layout is displayed.
            @param reportBuilder The report builder containing the project's datasets.
            @param parent The parent window.
            @param caption The dialog title.
            @param id The window ID.
            @param pos The screen position.
            @param size The window size.
            @param style The window style.
            @param editMode Whether the item is being inserted or edited.*/
        InsertWilmarthBridgePlotDlg(
            Canvas* canvas, const ReportBuilder* reportBuilder, wxWindow* parent,
            const wxString& caption = _(L"Insert Wilmarth Bridge Plot"), wxWindowID id = wxID_ANY,
            const wxPoint& pos = wxDefaultPosition, const wxSize& size = wxDefaultSize,
            long style = wxDEFAULT_DIALOG_STYLE | wxCLIP_CHILDREN | wxRESIZE_BORDER,
            EditMode editMode = EditMode::Insert);

        /// @private
        InsertWilmarthBridgePlotDlg(const InsertWilmarthBridgePlotDlg&) = delete;
        /// @private
        InsertWilmarthBridgePlotDlg& operator=(const InsertWilmarthBridgePlotDlg&) = delete;

        /// @returns The label variable name (categorical column).
        [[nodiscard]]
        const wxString& GetLabelVariable() const noexcept
            {
            return m_labelVariable;
            }

        /// @returns The exit variable name (continuous or date column).
        [[nodiscard]]
        const wxString& GetExitVariable() const noexcept
            {
            return m_exitVariable;
            }

        /// @returns The entry variable name, or empty if not selected.
        [[nodiscard]]
        const wxString& GetEntryVariable() const noexcept
            {
            return m_entryVariable;
            }

        /// @returns The status variable name, or empty if not selected.
        [[nodiscard]]
        const wxString& GetStatusVariable() const noexcept
            {
            return m_statusVariable;
            }

        /// @returns The intermediate event variable names, in the order they occur.
        [[nodiscard]]
        const std::vector<wxString>& GetIntermediateEventVariables() const noexcept
            {
            return m_intermediateEventVariables;
            }

        /// @returns The legend label for the event marker.
        [[nodiscard]]
        const wxString& GetEventLabel() const noexcept
            {
            return m_eventLabel;
            }

        /// @returns The legend label for the censoring marker.
        [[nodiscard]]
        const wxString& GetCensoredLabel() const noexcept
            {
            return m_censoredLabel;
            }

        /// @returns The shape marking an observation that had an event.
        [[nodiscard]]
        Icons::IconShape GetEventMarkerShape() const;

        /// @returns The legend label for the survived marker.
        [[nodiscard]]
        const wxString& GetSurvivedLabel() const noexcept
            {
            return m_survivedLabel;
            }

        /// @returns The shape marking a censored observation.
        [[nodiscard]]
        Icons::IconShape GetCensoredMarkerShape() const;

        /// @returns The shape marking a censored observation that survived to the
        ///     final period.
        [[nodiscard]]
        Icons::IconShape GetSurvivedMarkerShape() const;

        /// @returns Whether censored observations that survived to the final period
        ///     are marked.
        [[nodiscard]]
        bool IsShowingSurvivedMarkers() const noexcept
            {
            return m_showSurvivedMarkers;
            }

        /// @returns The first period and study end (either can be NaN if not entered),
        ///     or @c std::nullopt if neither was entered.
        /// @note Date periods are returned as Julian day numbers.
        [[nodiscard]]
        std::optional<std::pair<double, double>> GetPeriodRange() const;

        /// @returns Whether observations that had an event are marked with a dot.
        [[nodiscard]]
        bool IsShowingEventMarkers() const noexcept
            {
            return m_showEventMarkers;
            }

        /// @returns How an observation's label ink weakens over its lifetime.
        [[nodiscard]]
        Graphs::WilmarthBridgePlot::FadeEffect GetFadeEffect() const noexcept;

        /// @returns How each observation's cells are drawn.
        [[nodiscard]]
        Graphs::WilmarthBridgePlot::Anonymize GetAnonymize() const noexcept;

        /// @returns What survival statistics to display alongside the grid.
        [[nodiscard]]
        Graphs::WilmarthBridgePlot::SurvivalDisplay GetSurvivalDisplay() const noexcept;

        /// @returns Whether a header naming the survival statistics is shown above them.
        [[nodiscard]]
        bool IsShowingSurvivalHeader() const noexcept
            {
            return m_showSurvivalHeader;
            }

        /// @returns Whether censored observations are marked with a prohibited sign.
        [[nodiscard]]
        bool IsShowingCensoredMarkers() const noexcept
            {
            return m_showCensoredMarkers;
            }

        /// @returns The label for the terminal row appended after the last observed
        ///     period, or empty if no terminal row is being shown.
        [[nodiscard]]
        const wxString& GetTerminalRowLabel() const noexcept
            {
            return m_terminalRowLabel;
            }

        /// @returns The title shown above the period labels, or empty for no title.
        [[nodiscard]]
        const wxString& GetPeriodTitle() const noexcept
            {
            return m_periodTitle;
            }

        /// @brief Populates all dialog controls from an existing Wilmarth bridge plot.
        /// @param graph The graph to read settings from.
        void LoadFromGraph(const Graphs::Graph2D& graph);

        /// @returns A new Wilmarth bridge plot built from the dialog's current settings.
        /// @param oldGraph When editing, the graph being replaced (so its ID and
        ///     any unchanged property templates are carried forward); @c nullptr
        ///     when inserting a new plot.
        /// @note Call after @c ShowModal() returns @c wxID_OK.
        [[nodiscard]]
        std::shared_ptr<Graphs::WilmarthBridgePlot>
        BuildWilmarthBridgePlot(const Graphs::Graph2D* oldGraph = nullptr);

      protected:
        void CreateControls() override;
        [[nodiscard]]
        DataGuide GetDataGuide() const final;

      private:
        /// @returns The variables of the plot, shared by the Data Guide
        ///     and the variable selection dialog.
        [[nodiscard]]
        static std::vector<DataGuideParameter> GetParameters();

      private:
        bool Validate() override;
        bool TransferDataToWindow() override;
        bool TransferDataFromWindow() override;
        void OnSelectVariables();
        void OnDatasetChanged();
        void UpdateVariableLabels();
        /// @brief Shows the date or numeric study period controls, based on the
        ///     exit column's type, and the data's period range as a hint.
        void UpdatePeriodRangeControls();

        /// @returns The earliest and latest periods across the exit, entry, and
        ///     intermediate event columns (dates as Julian day numbers), or
        ///     @c std::nullopt if there are none.
        [[nodiscard]]
        std::optional<std::pair<double, double>> GetDataPeriodBounds() const;

        /// @returns @p period formatted for display, as a date if the exit column
        ///     is a date column, otherwise as a number.
        [[nodiscard]]
        wxString FormatPeriodValue(double period) const;

        /// @returns @c true if any plotted observation in the selected status column
        ///     is censored, which hides the terminal row.
        [[nodiscard]]
        bool HasCensoredObservations() const;

        /// @returns @c true if the selected exit column is a date column.
        [[nodiscard]]
        bool IsExitDateColumn() const;

        /// @returns @p text as a number, or NaN if it is empty or not a number.
        [[nodiscard]]
        static double ParsePeriod(const wxString& text);

        // starts at +2 to avoid collision with InsertItemDlg::ID_PAGE_SECTION (+1)
        constexpr static wxWindowID ID_OPTIONS_SECTION{ wxID_HIGHEST + 2 };
        constexpr static wxWindowID ID_SELECT_VARS_BUTTON{ wxID_HIGHEST + 4 };

        wxStaticText* m_labelVarLabel{ nullptr };
        wxStaticText* m_exitVarLabel{ nullptr };
        wxStaticText* m_entryVarLabel{ nullptr };
        wxStaticText* m_statusVarLabel{ nullptr };
        wxStaticText* m_intermediateEventsVarLabel{ nullptr };
        wxPanel* m_numericPeriodPanel{ nullptr };
        wxPanel* m_datePeriodPanel{ nullptr };
        wxStaticText* m_dataRangeHint{ nullptr };
        wxTextCtrl* m_terminalRowText{ nullptr };
        // the markers and their legend labels, which only apply with a status column
        wxStaticBox* m_markersBox{ nullptr };
        std::vector<wxWindow*> m_markerLabelControls;
        // wxGenericValidator doesn't support date pickers, so these are transferred manually
        wxDatePickerCtrl* m_firstPeriodPicker{ nullptr };
        wxDatePickerCtrl* m_studyEndPicker{ nullptr };

        // DDX data members
        wxString m_labelVariable;
        wxString m_exitVariable;
        wxString m_entryVariable;
        wxString m_statusVariable;
        std::vector<wxString> m_intermediateEventVariables;
        wxString m_eventLabel{ Graphs::WilmarthBridgePlot::GetDefaultEventLabel() };
        wxString m_censoredLabel{ Graphs::WilmarthBridgePlot::GetDefaultCensoredLabel() };
        wxString m_survivedLabel{ Graphs::WilmarthBridgePlot::GetDefaultSurvivedLabel() };
        bool m_showEventMarkers{ true };
        bool m_showSurvivedMarkers{ true };
        // shape names, as ReportEnumConvert::ConvertIcon() reads them
        wxString m_eventMarkerShapeName{ L"circle" };
        wxString m_censoredMarkerShapeName{ L"prohibited-sign" };
        wxString m_survivedMarkerShapeName{ L"circle" };
        // study period, as numbers or dates (an empty value or invalid date uses the data's own)
        wxString m_firstPeriodText;
        wxString m_studyEndText;
        wxDateTime m_firstPeriodDate;
        wxDateTime m_studyEndDate;
        int m_fadeEffectSelection{ 0 }; // 0 = None, 1 = RemainingLifetime, 2 = ElapsedTime
        int m_anonymizeSelection{ 0 };  // 0 = None, 1 = Dots
        int m_survivalDisplaySelection{
            0
        }; // 0 = None, 1 = AtRiskCount, 2 = SurvivalPercent, 3 = Both
        bool m_showSurvivalHeader{ false };
        // enabled only when survival statistics are shown
        wxCheckBox* m_survivalHeaderCheck{ nullptr };
        bool m_showCensoredMarkers{ true };
        wxString m_terminalRowLabel;
        wxString m_periodTitle;
        };
    } // namespace Wisteria::UI

/// @}

#endif // INSERT_WILMARTH_BRIDGE_PLOT_DIALOG_H
