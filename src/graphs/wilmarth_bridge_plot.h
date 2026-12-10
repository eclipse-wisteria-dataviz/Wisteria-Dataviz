/** @addtogroup Graphics
    @brief Graphing classes.
    @date 2005-2026
    @copyright Blake Madden
    @author Blake Madden
    @details This program is free software; you can redistribute it and/or modify
     it under the terms of the 3-Clause BSD License.

     SPDX-License-Identifier: BSD-3-Clause
@{*/

#ifndef WISTERIA_WILMARTH_BRIDGE_PLOT_H
#define WISTERIA_WILMARTH_BRIDGE_PLOT_H

#include "graph2d.h"

namespace Wisteria::Graphs
    {
    // clang-format off
    /** @brief A grid of observations that fade out of a study over a series of periods,
            drawn as a character-aligned table whose tapering silhouette traces the
            survival curve.
        @details Each column is one observation, drawn in the same character position for
            every period it is under observation. Each row is a period. An observation's
            label stops appearing once it exits the study, so the surviving column count
            for each row is the number at risk at that period, and the shrinking silhouette
            of the grid is the survival curve.
        @image html WilmarthBridgePlot.svg width=90%

        @par %Data:
         This plot accepts a Data::Dataset with one categorical or continuous column for the
         observations' labels (a continuous column works for discrete numeric IDs) and one
         continuous or date column for when each observation exited the study. Optionally, a
         second continuous or date column (of the same type as the exit column) can specify
         when each observation entered, and a column can flag whether an observation's exit
         was an event or a right-censoring. Any number of intermediate event columns can also
         be provided (see below).\n
         \n
         The status flag accepts either a continuous 0/1 column or a categorical column of
         0/1 codes.

         | Letter | Entered | Faded | Status |
         | :--    | --:     | --:   | --:    |
         | F      | 1963    | 1967  |        |
         | O      | 1963    | 1963  |        |
         | R      | 1963    | 1971  | 0      |

        @par Missing Data:
         - A missing exit value results in pairwise deletion: that observation is not drawn
           and is excluded from the survival statistics, although its column position is
           still reserved (a fully missing-data row therefore renders as a blank column,
           which is a convenient way to separate groups of observations visually).
         - A missing entry value defaults to the first period on the chart.
         - A missing label is drawn and counted as an observation, just with blank cells.
         - A missing status value is treated as an event, not a censoring.
         - A missing intermediate event value means the observation never had that event.

        @par Intermediate Events:
         An intermediate event is a non-terminal event that occurs partway through an
         observation's follow-up, such as a patient in a survival trial receiving a transplant
         and later having a rejection episode. Each intermediate event column holds the period
         in which the event occurred (blank if it never did), using the same type as the exit
         column.\n
         \n
         Each observation's cells are colored by its stage. The stage at a given period is
         the last intermediate event (in the order the columns were passed to SetData()) that
         has occurred by that period, or the starting stage if none have. The stage colors come
         from the graph's color scheme (see Graph2D::SetColorScheme()), which should have one
         more color than there are intermediate events, the first being the starting stage.
         Without a color scheme or any intermediate events, the starting stage uses the axis
         font color.

         | Patient | Exit | Status | Transplant | Rejection |
         | :--     | --:  | --:    | --:        | --:       |
         | P01     | 2    | 1      |            |           |
         | P02     | 5    | 0      | 2          |           |
         | P03     | 6    | 1      | 1          | 4         |

        @par End-of-Column Markers:
         An observation's column ends with a marker showing its outcome, drawn in the row
         just below its last cell:
         - An event (status @c 1) is marked with a solid dot. If the last cell is on the
           final period, the dot goes in the padding row beneath it.
         - A censored observation (status @c 0) that exits before the final period is
           marked with a prohibited sign.
         - A censored observation still under observation at the final period (e.g., a
           patient alive when the study ended) is marked with a hollow circle in the
           padding row beneath it.\n
         \n
         These markers are only drawn when a status column is provided.

        @par Censoring:
         The exit column always holds the last period an observation was under
         observation, whether that period was when the event happened or merely the last
         time the observation was known to still be ongoing. The status column says which:
         a value of @c 1 means the event occurred, @c 0 means the observation was
         right-censored (it was still ongoing when observation stopped). This is the
         polarity used by R's `Surv(time, event)`; a dataset using a *censoring* indicator
         (the opposite polarity) needs its status values inverted first.\n
         \n
         A censored observation's cells stop at its exit period, same as any other
         observation, followed by a prohibited sign indicating that its outcome past that
         point is unknown. It is never drawn past its exit period, and it is never dropped
         from the survival statistics. Dropping it would bias the estimate, since it is
         known to have lasted at least that long.

        @par Caveats:
         - The Kaplan-Meier survival percent treats every censoring as uninformative.
           Patients who are lost to follow-up (e.g., withdrawing because they are too sick
           to continue) are often not a random sample, so prefer showing the at-risk count
           when that is a concern.
         - A censored observation that exits on the final period is marked as having
           survived, even if it was lost to follow-up in that period.
           Use SetPeriodRange() so that the final period is the true end of the study,
           not just the largest exit value in the data. A warning is logged if any
           observation is censored and the study end isn't set.
         - Observations are drawn in the order of the dataset's rows. Sort the data by exit
           period beforehand to get a clean tapering shape.
         - Beyond @c MAX_RECOMMENDED_OBS observations or @c MAX_RECOMMENDED_PERIODS periods,
           the grid becomes hard to read. Sample a large cohort down before plotting it.

        @par Example:
        @code
         // "this" will be a parent wxWidgets frame or dialog,
         // "canvas" is a scrolled window derived object
         // that will hold the plot
         auto canvas = new Wisteria::Canvas{ this };

         auto inscriptionData = std::make_shared<Wisteria::Data::Dataset>();
         try
            {
            inscriptionData->ImportCSV(L"/home/kdaly/Documents/Wilmarth Bridge.csv",
                ImportInfo().
                ContinuousColumns({ L"Entered", L"Faded" }).
                CategoricalColumns({ { L"Letter" } }));
            }
         catch (const std::exception& err)
            {
            wxMessageBox(err.what(), _(L"Import Error"), wxOK | wxICON_ERROR| wxCENTRE);
            return;
            }

         auto bridgePlot = std::make_shared<WilmarthBridgePlot>(canvas);
         bridgePlot->SetData(inscriptionData, L"Letter", L"Faded", L"Entered");

         bridgePlot->SetCanvasMargins(5, 5, 5, 5);
         canvas->SetFixedObject(0, 0, bridgePlot);
        @endcode

        @par Citation:
         Susan Wilmarth's inscription to the sculptor Christopher Wilmarth, chalked on the
         Brooklyn Bridge footwalk railing and observed annually from 1963 until it faded
         away entirely by October 1971.\n
         \n
         Tufte, E. R. (1997). <i>Visual Explanations: Images and Quantities, Evidence and
         Narrative</i> (p. 84). Graphics Press.*/
    // clang-format on

    class WilmarthBridgePlot final : public Graph2D
        {
        wxDECLARE_DYNAMIC_CLASS(WilmarthBridgePlot);
        WilmarthBridgePlot() = default;

      public:
        /// @brief Recommended maximum number of observations (columns).
        /// @details Beyond this, the column labels become too cramped to read.
        ///     A warning is logged if exceeded, but the plot is still rendered.
        constexpr static size_t MAX_RECOMMENDED_OBS = 60;

        /// @brief Recommended maximum number of periods (rows).
        /// @details Beyond this, the grid becomes too tall to read comfortably.
        ///     A warning is logged if exceeded, but the plot is still rendered.
        constexpr static size_t MAX_RECOMMENDED_PERIODS = 50;

        /// @brief How an observation's label ink weakens over its lifetime.
        enum class FadeEffect
            {
            None,              /*!< Constant ink, as in the printed plate.*/
            RemainingLifetime, /*!< An observation is palest during the period just before
                                    it exits the study.*/
            ElapsedTime        /*!< Every row is fainter than the one above it, so the whole
                                    grid washes out from top to bottom.*/
            };

        /// @brief What survival statistics to display alongside the grid.
        enum class SurvivalDisplay
            {
            None,            /*!< Do not display any survival statistics.*/
            AtRiskCount,     /*!< The number of observations still at risk at each period.*/
            SurvivalPercent, /*!< The Kaplan-Meier survival estimate at each period.*/
            Both             /*!< Both the at-risk count and the survival percent.*/
            };

        /// @brief How each observation's cells are drawn.
        enum class Anonymize
            {
            None, /*!< Each cell shows the observation's label, as it appears in the
                       label column.*/
            Dots  /*!< Each cell shows a generic dot, which saves space and hides the
                       observations' identities.*/
            };

        /** @brief Constructor.
            @param canvas The canvas to draw the plot on.*/
        explicit WilmarthBridgePlot(Canvas* canvas);

        /** @brief Sets the data for the plot.
            @param data The data to use.
            @param labelColumnName The categorical or continuous column containing the
                observations' labels/IDs (e.g., the letters of the inscription, or a column of
                discrete numeric IDs).
            @param exitColumnName The continuous or date column containing when each
                observation was last under observation.
            @param entryColumnName The continuous or date column (matching the type of
                @p exitColumnName) containing when each observation entered the study.\n
                If not provided, every observation is assumed to enter at the first period.
            @param statusColumnName The continuous or categorical column containing each
                observation's status: @c 1 for an event, @c 0 for a right-censored
                observation.\n
                If not provided, every observation is assumed to have had an event.
            @param intermediateEventColumnNames The continuous or date columns (matching the type of
                @p exitColumnName) holding the period each observation had an intermediate event,
                or blank if it never did. Listed in the order the events occur.
            @note Call the parent canvas's `CalcAllSizes()` when setting to a new dataset to
                re-plot the data.
            @throws std::runtime_error If any columns can't be found by name, or if the
                exit, entry, and intermediate event columns don't resolve to the same column type,
                throws an exception.\n
                The exception's @c what() message is UTF-8 encoded, so pass it to
                @c wxString::FromUTF8() when formatting it for an error message.*/
        void SetData(const std::shared_ptr<const Data::Dataset>& data,
                     const wxString& labelColumnName, const wxString& exitColumnName,
                     const std::optional<wxString>& entryColumnName = std::nullopt,
                     const std::optional<wxString>& statusColumnName = std::nullopt,
                     const std::vector<wxString>& intermediateEventColumnNames = {});

        /// @returns How an observation's label ink weakens over its lifetime.
        [[nodiscard]]
        FadeEffect GetFadeEffect() const noexcept
            {
            return m_fadeEffect;
            }

        /// @brief Sets how an observation's label ink weakens over its lifetime.
        /// @param effect The fade effect to use (default is @c FadeEffect::None,
        ///     matching the constant ink of the printed plate).
        void SetFadeEffect(const FadeEffect effect) noexcept { m_fadeEffect = effect; }

        /// @returns How each observation's cells are drawn.
        [[nodiscard]]
        Anonymize GetAnonymize() const noexcept
            {
            return m_anonymize;
            }

        /// @brief Sets how each observation's cells are drawn.
        /// @param anonymize The observation display to use (default is @c Anonymize::None,
        ///     which shows each observation's label).
        void SetAnonymize(const Anonymize anonymize) noexcept { m_anonymize = anonymize; }

        /// @returns What survival statistics are being displayed alongside the grid.
        [[nodiscard]]
        SurvivalDisplay GetSurvivalDisplay() const noexcept
            {
            return m_survivalDisplay;
            }

        /// @brief Sets what survival statistics to display alongside the grid.
        /// @param display The statistics to display (default is @c SurvivalDisplay::None).
        void SetSurvivalDisplay(const SurvivalDisplay display)
            {
            m_survivalDisplay = display;
            if (GetDataset() != nullptr)
                {
                UpdateAxes();
                }
            }

        /// @returns @c true if a header naming the survival statistics is shown above them.
        [[nodiscard]]
        bool IsShowingSurvivalHeader() const noexcept
            {
            return m_showSurvivalHeader;
            }

        /// @brief Whether to show a header above the survival statistics naming them
        ///     (e.g., "At risk").
        /// @param show @c true to show the header. The default is @c false.
        /// @note Has no effect if the survival statistics aren't shown.
        void ShowSurvivalHeader(const bool show)
            {
            m_showSurvivalHeader = show;
            if (GetDataset() != nullptr)
                {
                UpdateAxes();
                }
            }

        /// @returns The name of the categorical column that the labels came from.
        [[nodiscard]]
        const wxString& GetLabelColumnName() const noexcept
            {
            return m_labelColumnName;
            }

        /// @returns The name of the column that the exit periods came from.
        [[nodiscard]]
        const wxString& GetExitColumnName() const noexcept
            {
            return m_exitColumnName;
            }

        /// @returns The name of the column that the entry periods came from, or an
        ///     empty string if one wasn't provided.
        [[nodiscard]]
        const wxString& GetEntryColumnName() const noexcept
            {
            return m_entryColumnName;
            }

        /// @returns The name of the column that the event/censoring status came from,
        ///     or an empty string if one wasn't provided.
        [[nodiscard]]
        const wxString& GetStatusColumnName() const noexcept
            {
            return m_statusColumnName;
            }

        /// @returns The names of the intermediate event columns, in the order they were passed
        ///     to SetData().
        [[nodiscard]]
        const std::vector<wxString>& GetIntermediateEventColumnNames() const noexcept
            {
            return m_intermediateEventColumnNames;
            }

        /// @returns The legend labels for the intermediate events. An empty (or missing) label
        ///     falls back to the event's column name.
        [[nodiscard]]
        const std::vector<wxString>& GetIntermediateEventLabels() const noexcept
            {
            return m_intermediateEventLabels;
            }

        /// @brief Sets the legend labels for the intermediate events.
        /// @param labels The labels, in the same order as the intermediate event columns.
        void SetIntermediateEventLabels(std::vector<wxString> labels)
            {
            m_intermediateEventLabels = std::move(labels);
            }

        /// @returns The default legend label for the event marker.
        [[nodiscard]]
        static wxString GetDefaultEventLabel()
            {
            return _(L"Event");
            }

        /// @returns The default legend label for the censoring marker.
        [[nodiscard]]
        static wxString GetDefaultCensoredLabel()
            {
            return _(L"Censored");
            }

        /// @returns The default legend label for the survived marker.
        [[nodiscard]]
        static wxString GetDefaultSurvivedLabel()
            {
            return _(L"Survived (censored)");
            }

        /// @returns The legend label for the event marker.
        [[nodiscard]]
        const wxString& GetEventLabel() const noexcept
            {
            return m_eventLabel;
            }

        /// @brief Sets the legend label for the event marker (e.g., "Died").
        /// @param label The label to use.
        void SetEventLabel(const wxString& label) { m_eventLabel = label; }

        /// @returns The legend label for the censoring marker.
        [[nodiscard]]
        const wxString& GetCensoredLabel() const noexcept
            {
            return m_censoredLabel;
            }

        /// @brief Sets the legend label for the censoring marker (e.g., "Lost to follow-up").
        /// @param label The label to use.
        void SetCensoredLabel(const wxString& label) { m_censoredLabel = label; }

        /// @returns The legend label for the marker of a censored observation that
        ///     survived to the final period.
        [[nodiscard]]
        const wxString& GetSurvivedLabel() const noexcept
            {
            return m_survivedLabel;
            }

        /// @brief Sets the legend label for the marker of a censored observation that
        ///     survived to the final period (e.g., "Alive at study end").
        /// @param label The label to use.
        void SetSurvivedLabel(const wxString& label) { m_survivedLabel = label; }

        /// @returns The shape marking an observation that had an event.
        [[nodiscard]]
        Icons::IconShape GetEventMarkerShape() const noexcept
            {
            return m_eventMarkerShape;
            }

        /// @brief Sets the shape marking an observation that had an event.
        /// @param shape The shape (default is a circle).
        void SetEventMarkerShape(const Icons::IconShape shape) noexcept
            {
            m_eventMarkerShape = shape;
            }

        /// @returns The shape marking a censored observation.
        [[nodiscard]]
        Icons::IconShape GetCensoredMarkerShape() const noexcept
            {
            return m_censoredMarkerShape;
            }

        /// @brief Sets the shape marking a censored observation.
        /// @param shape The shape (default is a prohibited sign).
        void SetCensoredMarkerShape(const Icons::IconShape shape) noexcept
            {
            m_censoredMarkerShape = shape;
            }

        /// @returns The shape marking a censored observation that survived to the
        ///     final period.
        [[nodiscard]]
        Icons::IconShape GetSurvivedMarkerShape() const noexcept
            {
            return m_survivedMarkerShape;
            }

        /// @brief Sets the shape marking a censored observation that survived to the
        ///     final period.
        /// @param shape The shape (default is a circle). It is drawn as an outline.
        void SetSurvivedMarkerShape(const Icons::IconShape shape) noexcept
            {
            m_survivedMarkerShape = shape;
            }

        /// @returns @c true if censored observations are marked.
        [[nodiscard]]
        bool IsShowingCensoredMarkers() const noexcept
            {
            return m_showCensoredMarkers;
            }

        /// @brief Whether to mark censored observations that exit before the final period.
        /// @param show @c true to show the markers (the default).
        void ShowCensoredMarkers(const bool show) noexcept { m_showCensoredMarkers = show; }

        /// @returns @c true if censored observations that survived to the final period
        ///     are marked.
        [[nodiscard]]
        bool IsShowingSurvivedMarkers() const noexcept
            {
            return m_showSurvivedMarkers;
            }

        /// @brief Whether to mark censored observations still under observation at the
        ///     final period.
        /// @param show @c true to show the markers (the default).
        void ShowSurvivedMarkers(const bool show)
            {
            m_showSurvivedMarkers = show;
            if (GetDataset() != nullptr)
                {
                UpdateAxes();
                }
            }

        /// @returns @c true if observations that had an event are marked.
        [[nodiscard]]
        bool IsShowingEventMarkers() const noexcept
            {
            return m_showEventMarkers;
            }

        /// @brief Whether to mark observations that had an event past their final cell.
        /// @param show @c true to show the markers (the default).
        /// @note Event markers are only drawn when a status column is provided.
        void ShowEventMarkers(const bool show)
            {
            m_showEventMarkers = show;
            if (GetDataset() != nullptr)
                {
                UpdateAxes();
                }
            }

        /// @returns The forced first and last periods, if set.
        [[nodiscard]]
        const std::optional<std::pair<double, double>>& GetPeriodRange() const noexcept
            {
            return m_periodRange;
            }

        /// @brief Forces every whole period from @c first to @c second onto the chart,
        ///     even ones that no observation entered or exited in.
        /// @details This keeps empty periods from disappearing, and makes the last period
        ///     the true end of the study (rather than the largest exit value in the data).
        ///     Periods in the data outside of this range are still shown.
        /// @param range The first and last periods, or @c std::nullopt to only show the
        ///     periods found in the data (the default). Either value can be NaN to use
        ///     the first or last period in the data.\n
        ///     For date columns, the values are Julian day numbers and only the two
        ///     endpoints are added, not every day between them. Times of day are ignored.
        /// @note Call this before SetData() to avoid its warning about censored observations
        ///     without a study end.
        void SetPeriodRange(const std::optional<std::pair<double, double>>& range);

        /// @returns @c true if the exit (and entry) columns were read as dates.
        [[nodiscard]]
        bool IsUsingDateColumns() const noexcept
            {
            return m_usingDateColumns;
            }

        /// @returns The label for the terminal row appended after the last observed
        ///     period, or an empty string if no terminal row is shown (the default).
        [[nodiscard]]
        const wxString& GetTerminalRowLabel() const noexcept
            {
            return m_terminalRowLabel;
            }

        /// @brief Appends an extra row after the last observed period, labeled with
        ///     @p label, to confirm the study's actual endpoint. For example, the printed
        ///     plate's "Oct 1971" row, added after the last annual observation to
        ///     confirm that the final letters had faded away by then.
        /// @param label The label for the terminal row. An empty label removes it
        ///     (the default).
        /// @note The row is only drawn if every observation had an event (i.e., none
        ///     are right-censored). A censored observation's status past its exit
        ///     period is unknown, so the terminal row would be asserting something
        ///     that was never actually observed.
        void ShowTerminalRow(const wxString& label)
            {
            m_terminalRowLabel = label;
            if (GetDataset() != nullptr)
                {
                UpdateAxes();
                }
            }

        /// @returns The title shown above the period labels, or empty if none (the default).
        [[nodiscard]]
        const wxString& GetPeriodTitle() const noexcept
            {
            return GetLeftYAxis().GetHeader().GetText();
            }

        /// @brief Sets a title shown above the period labels (e.g., "Semester").
        /// @details This is useful when the periods are plain numbers.
        /// @param title The title. An empty string removes it.
        void SetPeriodTitle(const wxString& title)
            {
            GetLeftYAxis()
                .GetHeader()
                .GetGraphItemInfo()
                .Text(title)
                .ChildAlignment(RelativeAlignment::FlushRight)
                .LabelAlignment(TextAlignment::Centered);
            }

        /// @brief Builds and returns a legend for the plot.
        /// @details Includes an entry for each intermediate event's color, the event marker,
        ///     the censoring marker, and the survived marker (the markers only if any
        ///     are drawn).
        /// @param options Options for how to build the legend.
        /// @returns The legend for the plot, or @c nullptr if there is nothing to show.
        [[nodiscard]]
        std::unique_ptr<GraphItems::Label> CreateLegend(const LegendOptions& options) final;

      private:
        /// @brief A single observation, resolved from the dataset into a common
        ///     numeric time scale (continuous values as-is, dates as their modified
        ///     Julian day number).
        struct Observation
            {
            wxString m_label;
            double m_entered{ 0 };
            double m_exit{ 0 };
            bool m_censored{ false };
            // the entry value was missing and is filled in with the first period
            bool m_entryImputed{ false };
            size_t m_gridColumn{ 0 };
            // the period of each intermediate event, in the order of the intermediate event columns
            std::vector<std::optional<double>> m_intermediateEventPeriods;
            };

        void SetAutoAccessibilityAttributes() final;
        void RecalcSizes(wxDC& dc) final;

        /// @returns The distinct period values across all observations (and the forced
        ///     period range, if any), ascending.
        [[nodiscard]]
        std::vector<double> BuildPeriods() const;

        /// @brief Rebuilds the periods, fills in missing entry values, and updates the axes.
        void RefreshPeriods();

        /// @returns The stage of @p obs at @p period: @c 0 for the starting stage,
        ///     otherwise one past the index of the last intermediate event that occurred.
        [[nodiscard]]
        static size_t StageAt(const Observation& obs, double period);

        /// @returns The color for cells in @p stage.
        [[nodiscard]]
        wxColour GetStageColor(size_t stage) const;

        /// @returns @c true if any event markers will be drawn.
        [[nodiscard]]
        bool IsDrawingEventMarkers() const;

        /// @returns @c true if @p obs is censored and still under observation at the
        ///     final period.
        [[nodiscard]]
        bool IsSurvived(const Observation& obs) const;

        /// @returns @c true if any survived markers will be drawn.
        [[nodiscard]]
        bool IsDrawingSurvivedMarkers() const;

        /// @returns @c true if a marker needs the padding row below the last period.
        [[nodiscard]]
        bool NeedsMarkerPaddingRow() const;

        /// @brief Configures the bottom, left, and right axes from the current data
        ///     and display options.
        /// @note Must run before Graph2D::RecalcSizes() assigns physical coordinates
        ///     to the axes.
        void UpdateAxes();

        /// @returns The number of observations at risk just before @p period (i.e.,
        ///     entered at or before it and not yet exited).
        [[nodiscard]]
        size_t AtRiskCount(double period) const;

        /// @returns The number of events (not censorings) occurring at exactly @p period.
        [[nodiscard]]
        size_t EventCount(double period) const;

        /// @returns The Kaplan-Meier survival estimate through @p period, inclusive.
        [[nodiscard]]
        double SurvivalProbability(double period) const;

        /// @returns @p period formatted for display, as a date if the exit column was
        ///     a date column, otherwise as a plain number.
        [[nodiscard]]
        wxString FormatPeriod(double period) const;

        /// @returns The at-risk count and/or survival percent for @p period, formatted
        ///     according to the current survival display setting.
        [[nodiscard]]
        wxString FormatSurvivalStatText(double period) const;

        /// @returns @p baseColor, weakened according to the current fade effect for
        ///     @p obs at @p period.
        [[nodiscard]]
        wxColour FadeColor(const wxColour& baseColor, const Observation& obs, double period) const;

        std::vector<Observation> m_observations;
        std::vector<double> m_periods;
        // total number of grid columns, including blank ones reserved for
        // skipped rows
        size_t m_gridColumnCount{ 0 };

        // whether the exit/entry columns were resolved as dates (for label formatting)
        bool m_usingDateColumns{ false };

        wxString m_labelColumnName;
        wxString m_exitColumnName;
        wxString m_entryColumnName;
        wxString m_statusColumnName;
        std::vector<wxString> m_intermediateEventColumnNames;
        std::vector<wxString> m_intermediateEventLabels;
        wxString m_eventLabel{ GetDefaultEventLabel() };
        wxString m_censoredLabel{ GetDefaultCensoredLabel() };
        wxString m_survivedLabel{ GetDefaultSurvivedLabel() };

        FadeEffect m_fadeEffect{ FadeEffect::None };
        Anonymize m_anonymize{ Anonymize::None };
        SurvivalDisplay m_survivalDisplay{ SurvivalDisplay::None };
        bool m_showSurvivalHeader{ false };
        bool m_showCensoredMarkers{ true };
        bool m_showEventMarkers{ true };
        bool m_showSurvivedMarkers{ true };
        Icons::IconShape m_eventMarkerShape{ Icons::IconShape::Circle };
        Icons::IconShape m_censoredMarkerShape{ Icons::IconShape::ProhibitedSign };
        Icons::IconShape m_survivedMarkerShape{ Icons::IconShape::Circle };
        std::optional<std::pair<double, double>> m_periodRange;
        wxString m_terminalRowLabel;
        };
    } // namespace Wisteria::Graphs

/** @}*/

#endif // WISTERIA_WILMARTH_BRIDGE_PLOT_H
