///////////////////////////////////////////////////////////////////////////////
// Name:        wisteriaview.h
// Author:      Blake Madden
// Copyright:   (c) 2005-2026 Blake Madden
// License:     3-Clause BSD license
// SPDX-License-Identifier: BSD-3-Clause
///////////////////////////////////////////////////////////////////////////////

#ifndef WISTERIA_VIEW_H
#define WISTERIA_VIEW_H

#include "../reporting/reportbuilder.h"
#include "../ui/controls/sidebar.h"
#include "../ui/dialogs/editors/insertgraphdlg.h"
#include "../util/windowcontainer.h"
#include <algorithm>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <vector>
#include <wx/aui/auibar.h>
#include <wx/cmdproc.h>
#include <wx/datetime.h>
#include <wx/docview.h>
#include <wx/grid.h>
#include <wx/menu.h>
#include <wx/ribbon/art.h>
#include <wx/ribbon/bar.h>
#include <wx/ribbon/buttonbar.h>
#include <wx/splitter.h>
#include <wx/timer.h>
#include <wx/wx.h>

namespace Wisteria::UI
    {
    class DatasetGridTable;
    class TellMeCtrl;
    } // namespace Wisteria::UI

class WisteriaDoc;
class AnalysisResultsWindow;

/// @brief View class for Wisteria Dataviz projects.
class WisteriaView final : public wxView
    {
  public:
    WisteriaView() = default;
    WisteriaView(const WisteriaView&) = delete;
    WisteriaView& operator=(const WisteriaView&) = delete;

    /// @brief The sidebar sections that hold lists of items.
    enum class SidebarSection
        {
        Datasets,
        Analyses,
        Graphs,
        Pages
        };

    /// @returns The number of items in a sidebar section.
    /// @param section The section.
    [[nodiscard]]
    size_t GetSidebarItemCount(SidebarSection section) const;

    /// @brief Finds an item in a sidebar section by its label (case insensitively).
    /// @param section The section to search.
    /// @param label The label to look for.
    /// @returns The item's index in the section, or @c std::nullopt if not found.
    [[nodiscard]]
    std::optional<size_t> FindSidebarItem(SidebarSection section, const wxString& label) const;

    /// @brief Selects an item in a sidebar section and shows its window.
    /// @param section The section.
    /// @param index The item's index in the section.
    /// @returns @c true if the item was selected.
    bool SelectSidebarItem(SidebarSection section, size_t index);

    /// @brief Selects the Constants item in the sidebar and shows its grid.
    /// @returns @c true if the item was selected.
    bool SelectConstants();

    /// @brief Shows or hides the sidebar.
    /// @param show @c true to show the sidebar, @c false to hide it.
    void ShowSideBar(bool show = true);

    /// @returns @c true if the sidebar is currently shown.
    [[nodiscard]]
    bool IsSideBarShown() const noexcept
        {
        return m_sidebarShown;
        }

    /// @returns @c true if loading the project changed filtered graphs' values
    ///     to match the other graphs linked to them.
    [[nodiscard]]
    bool HasSyncedFiltersOnLoad() const noexcept
        {
        return m_filtersSyncedOnLoad;
        }

    /// @returns The canvases/pages in the project.
    [[nodiscard]]
    const std::vector<Wisteria::Canvas*>& GetPages() const noexcept
        {
        return m_pages;
        }

    /// @returns The canvases in the Graphs section, each holding one graph (and its legend).
    [[nodiscard]]
    const std::vector<Wisteria::Canvas*>& GetGraphs() const noexcept
        {
        return m_graphs;
        }

    /// @returns The canvas of the graph selected in the Graphs section,
    ///     or @c nullptr if a graph from the Graphs section isn't selected.
    [[nodiscard]]
    Wisteria::Canvas* GetSelectedGraphCanvas() const noexcept;

    /// @returns The results window of the analysis selected in the Analysis section,
    ///     or @c nullptr if an analysis isn't selected.
    [[nodiscard]]
    AnalysisResultsWindow* GetSelectedAnalysisWindow() const noexcept;

    /// @returns The name of the dataset selected in the Data section,
    ///     or @c std::nullopt if a dataset isn't selected.
    [[nodiscard]]
    std::optional<wxString> GetSelectedDatasetName() const;

    /// @brief Finds a page by its GUID.
    /// @param guid The GUID of the page to look for.
    /// @returns The index of the page, or @c std::nullopt if not found.
    [[nodiscard]]
    std::optional<size_t> FindPageById(const wxString& guid) const
        {
        const auto foundPage = std::ranges::find_if(
            m_pages, [&guid](const auto* page)
            { return page != nullptr && page->GetGuid().CmpNoCase(guid) == 0; });
        return foundPage == m_pages.cend() ? std::nullopt :
                                             std::optional<size_t>{ static_cast<size_t>(
                                                 std::distance(m_pages.cbegin(), foundPage)) };
        }

    /// @brief Re-applies the global print settings (orientation, paper size) to all pages
    ///     and refreshes their on-screen aspect ratios.
    void RefreshPagePrintSettings();

    /// @returns The report builder, which stores all data for serialization.
    [[nodiscard]]
    const Wisteria::ReportBuilder& GetReportBuilder() const noexcept
        {
        return m_reportBuilder;
        }

    /// @private
    [[nodiscard]]
    Wisteria::ReportBuilder& GetReportBuilder() noexcept
        {
        return m_reportBuilder;
        }

    /// @brief Exports pages to SVG using the project's saved SVG options.
    /// @param builder The project's report builder.
    /// @param pages The pages to export.
    /// @param filePath The output file path.
    static void ExportSvg(const Wisteria::ReportBuilder& builder,
                          const std::vector<Wisteria::Canvas*>& pages, const wxString& filePath);

    /// @brief Exports pages to an HTML dashboard using the project's saved HTML options.
    /// @param builder The project's report builder.
    /// @param pages The pages to export.
    /// @param filePath The output file path.
    /// @param fallbackTitle The title to use if the project has no name.
    /// @param filterOverrides The choices that filters open on, instead of the choices
    ///     shown on the pages.
    static void ExportHtml(
        const Wisteria::ReportBuilder& builder, const std::vector<Wisteria::Canvas*>& pages,
        const wxString& filePath, const wxString& fallbackTitle,
        const std::vector<Wisteria::HtmlDashboardOptions::FilterOverride>& filterOverrides = {});

    /// @brief Exports pages to PDF using the project's saved PDF options.
    /// @param builder The project's report builder.
    /// @param pages The pages to export.
    /// @param filePath The output file path.
    /// @param fallbackTitle The title to use if the project has no name.
    static void ExportPdf(const Wisteria::ReportBuilder& builder,
                          const std::vector<Wisteria::Canvas*>& pages, const wxString& filePath,
                          const wxString& fallbackTitle);

    /// @brief Exports pages to PowerPoint using the project's saved PowerPoint options.
    /// @param builder The project's report builder.
    /// @param pages The pages to export.
    /// @param filePath The output file path.
    /// @param fallbackTitle The title to use if the project has no name.
    static void ExportPptx(const Wisteria::ReportBuilder& builder,
                           const std::vector<Wisteria::Canvas*>& pages, const wxString& filePath,
                           const wxString& fallbackTitle);

    /// @brief Exports pages to ODP using the project's saved ODP options.
    /// @param builder The project's report builder.
    /// @param pages The pages to export.
    /// @param filePath The output file path.
    /// @param fallbackTitle The title to use if the project has no name.
    static void ExportOdp(const Wisteria::ReportBuilder& builder,
                          const std::vector<Wisteria::Canvas*>& pages, const wxString& filePath,
                          const wxString& fallbackTitle);

    /// @returns The sidebar.
    [[nodiscard]]
    Wisteria::UI::SideBar* GetSideBar() noexcept
        {
        return m_sideBar;
        }

  private:
    /// @brief Asks which pages to include in an export, and saves the choice to the project.
    /// @param format The export format.
    /// @param caption The title of the dialog.
    /// @returns @c false if the user canceled the export.
    [[nodiscard]]
    bool SelectPagesToExport(const Wisteria::ReportBuilder::ExportFormat format,
                             const wxString& caption);

    [[nodiscard]]
    wxSplitterWindow* GetSplitter() noexcept
        {
        return m_splitter;
        }

    [[nodiscard]]
    wxAuiToolBar* GetQuickToolbar() noexcept
        {
        return m_quickToolbar;
        }

    /// @brief Builds the project UI from @p filename.
    /// @param filename The project file to load (empty for a new project).
    /// @param jsonText The project's JSON, which is loaded instead of the file.
    ///     Relative paths in it are resolved against @p filename.
    /// @returns @c true if the project loaded successfully.
    bool LoadProject(const wxString& filename,
                     const std::optional<wxString>& jsonText = std::nullopt);

    bool OnCreate(wxDocument* doc, long flags) final;

    void OnDraw([[maybe_unused]] wxDC* dc) final {}

    bool OnClose(bool deleteWindow) final;
    void OnSidebarClick(const wxCommandEvent& event);
    void OnCopyItem(wxCommandEvent& event);
    void OnPasteItem(wxCommandEvent& event);
    /// @brief Opens a graph's editor from its serialized JSON, to place a copy of it on a page.
    /// @param graphJson The graph's JSON.
    /// @param canvas The page to place the graph on.
    void PasteGraphJson(const wxString& graphJson, Wisteria::Canvas* canvas);
    void OnCopyToPage(wxCommandEvent& event);
    /// @brief Places the analysis results table being shown onto a page as a table
    ///     that is linked to the results.
    void CopyAnalysisResultsToPage();
    /// @returns The page to copy an item to, chosen by the user, or null if canceled.
    [[nodiscard]]
    Wisteria::Canvas* SelectPageToCopyTo();
    /// @brief Places an item onto a page, asking whether to add a row for it
    ///     if the page has no empty cells.
    /// @param page The page to place the item on.
    /// @param caption The caption of the prompt.
    /// @param placeItem The function that shows the item's dialog and places it on @p page.
    void PlaceItemOnPage(Wisteria::Canvas* page, const wxString& caption,
                         const std::function<void()>& placeItem);
    void OnPrintAll(wxCommandEvent& event);
    void OnBackstagePrint(wxCommandEvent& event);
    void PrintAllPages(bool prompt, int copies);

    /// @brief Copies the project's printer headers and footers onto the pages.
    /// @param builder The project's report builder.
    /// @param pages The pages to apply the headers and footers to.
    static void ApplyPrinterHeadersFooters(const Wisteria::ReportBuilder& builder,
                                           const std::vector<Wisteria::Canvas*>& pages);
    void OnOptions(wxCommandEvent& event);
    void OnSvgExport(wxCommandEvent& event);
    void OnHtmlExport(wxCommandEvent& event);
    void OnPdfExport(wxCommandEvent& event);
    void OnPptxExport(wxCommandEvent& event);
    void OnOdpExport(wxCommandEvent& event);
    void OnProjectSettings(wxCommandEvent& event);
    void OnInsertDataset(wxCommandEvent& event);
    void OnEditDataset(wxCommandEvent& event);
    void OnEditDatasetFile(wxCommandEvent& event);
    void OnDeleteDataset(wxCommandEvent& event);
    void OnPivotWider(wxCommandEvent& event);
    void OnPivotLonger(wxCommandEvent& event);
    void OnSubsetDataset(wxCommandEvent& event);
    void OnJoinDataset(wxCommandEvent& event);
    void OnRecodeColumn(wxCommandEvent& event);
    void OnEditRecodes(wxCommandEvent& event);
    void OnRenameColumns(wxCommandEvent& event);
    void OnDescriptiveStatistics(wxCommandEvent& event);
    void OnFrequencies(wxCommandEvent& event);
    void OnCrossTabulation(wxCommandEvent& event);
    void OnCompareMeans(wxCommandEvent& event);
    void OnEditAnalysis(wxCommandEvent& event);
    void OnDeleteAnalysis(wxCommandEvent& event);
    void OnExportAnalysis(wxCommandEvent& event);
    void OnInsertPage(wxCommandEvent& event);
    void OnEditPage(wxCommandEvent& event);
    void OnDeletePage(wxCommandEvent& event);
    void OnRearrangePages(wxCommandEvent& event);
    void OnEditSelection(wxCommandEvent& event);
    void OnDeleteSelection(wxCommandEvent& event);
    void OnConstantEdited(wxGridEvent& event);
    void OnAddConstant(wxCommandEvent& event);
    void OnDeleteConstant(wxCommandEvent& event);
    void OnRibbonAddConstant(wxCommandEvent& event);
    void OnGraphDropdown(wxCommandEvent& event);
    void OnDescriptiveStatisticsDropdown(wxCommandEvent& event);
    void OnInsertChernoffPlot(wxCommandEvent& event);
    void OnInsertScatterPlot(wxCommandEvent& event);
    void OnInsertBubblePlot(wxCommandEvent& event);
    void OnInsertLinePlot(wxCommandEvent& event);
    void OnInsertMultiSeriesLinePlot(wxCommandEvent& event);
    void OnInsertWCurvePlot(wxCommandEvent& event);
    void OnInsertLRRoadmap(wxCommandEvent& event);
    void OnInsertProConRoadmap(wxCommandEvent& event);
    void OnInsertChoroplethMap(wxCommandEvent& event);
    void OnInsertGanttChart(wxCommandEvent& event);
    void OnInsertCandlestickPlot(wxCommandEvent& event);
    void OnInsertSankeyDiagram(wxCommandEvent& event);
    void OnInsertBoxPlot(wxCommandEvent& event);
    void OnInsertLikertChart(wxCommandEvent& event);
    void OnInsertHeatMap(wxCommandEvent& event);
    void OnInsertMatrixHeatMap(wxCommandEvent& event);
    void OnInsertHistogram(wxCommandEvent& event);
    void OnInsertWordCloud(wxCommandEvent& event);
    void OnInsertWLSparkline(wxCommandEvent& event);
    void OnInsertStemAndLeaf(wxCommandEvent& event);
    void OnInsertPieChart(wxCommandEvent& event);
    void OnInsertWaffleChart(wxCommandEvent& event);
    void EditWaffleChart(const Wisteria::Graphs::Graph2D& graph, Wisteria::Canvas* canvas,
                         size_t graphRow, size_t graphCol, bool pasteAsNew = false) const;
    void OnInsertRaceTrackChart(wxCommandEvent& event);
    void EditRaceTrackChart(const Wisteria::Graphs::Graph2D& graph, Wisteria::Canvas* canvas,
                            size_t graphRow, size_t graphCol, bool pasteAsNew = false) const;
    void OnInsertNightingaleRoseChart(wxCommandEvent& event);
    void EditNightingaleRoseChart(const Wisteria::Graphs::Graph2D& graph, Wisteria::Canvas* canvas,
                                  size_t graphRow, size_t graphCol, bool pasteAsNew = false) const;
    void OnInsertDuBoisSpiralChart(wxCommandEvent& event);
    void EditDuBoisSpiralChart(const Wisteria::Graphs::Graph2D& graph, Wisteria::Canvas* canvas,
                               size_t graphRow, size_t graphCol, bool pasteAsNew = false) const;
    void OnInsertDuelingPieChart(wxCommandEvent& event);
    void EditDuelingPieChart(const Wisteria::Graphs::Graph2D& graph, Wisteria::Canvas* canvas,
                             size_t graphRow, size_t graphCol, bool pasteAsNew = false) const;
    void OnInsertPictograph(wxCommandEvent& event);
    void EditPictograph(const Wisteria::Graphs::Graph2D& graph, Wisteria::Canvas* canvas,
                        size_t graphRow, size_t graphCol, bool pasteAsNew = false) const;
    void OnInsertBulletChart(wxCommandEvent& event);
    void EditBulletChart(const Wisteria::Graphs::Graph2D& graph, Wisteria::Canvas* canvas,
                         size_t graphRow, size_t graphCol, bool pasteAsNew = false) const;
    void OnInsertIshikawaDiagram(wxCommandEvent& event);
    void EditIshikawaDiagram(const Wisteria::Graphs::Graph2D& graph, Wisteria::Canvas* canvas,
                             size_t graphRow, size_t graphCol, bool pasteAsNew = false) const;
    void OnInsertRunChart(wxCommandEvent& event);
    void EditRunChart(const Wisteria::Graphs::Graph2D& graph, Wisteria::Canvas* canvas,
                      size_t graphRow, size_t graphCol, bool pasteAsNew = false) const;
    void OnInsertWaterfallChart(wxCommandEvent& event);
    void EditWaterfallChart(const Wisteria::Graphs::Graph2D& graph, Wisteria::Canvas* canvas,
                            size_t graphRow, size_t graphCol, bool pasteAsNew = false) const;
    void OnInsertFunnelChart(wxCommandEvent& event);
    void EditFunnelChart(const Wisteria::Graphs::Graph2D& graph, Wisteria::Canvas* canvas,
                         size_t graphRow, size_t graphCol, bool pasteAsNew = false) const;
    void OnInsertWilmarthBridgePlot(wxCommandEvent& event);
    void EditWilmarthBridgePlot(const Wisteria::Graphs::Graph2D& graph, Wisteria::Canvas* canvas,
                                size_t graphRow, size_t graphCol, bool pasteAsNew = false) const;
    void OnInsertScaleChart(wxCommandEvent& event);
    void EditScaleChart(const Wisteria::Graphs::Graph2D& graph, Wisteria::Canvas* canvas,
                        size_t graphRow, size_t graphCol, bool pasteAsNew = false) const;
    void OnInsertCurriculumMap(wxCommandEvent& event);
    void EditCurriculumMap(const Wisteria::Graphs::Graph2D& graph, Wisteria::Canvas* canvas,
                           size_t graphRow, size_t graphCol, bool pasteAsNew = false) const;
    void OnInsertTable(wxCommandEvent& event);
    void OnInsertCatBarChart(wxCommandEvent& event);
    void EditCatBarChart(Wisteria::Graphs::Graph2D& graph, Wisteria::Canvas* canvas,
                         size_t graphRow, size_t graphCol, bool pasteAsNew = false) const;
    void OnInsertLabel(wxCommandEvent& event);
    void EditLabel(const Wisteria::GraphItems::Label& label, Wisteria::Canvas* canvas,
                   size_t labelRow, size_t labelCol) const;
    void OnInsertKpiCard(wxCommandEvent& event);
    void EditKpiCard(const Wisteria::Graphs::Graph2D& graph, Wisteria::Canvas* canvas,
                     size_t graphRow, size_t graphCol, bool pasteAsNew = false) const;
    void OnInsertSpacer(wxCommandEvent& event);
    void OnDividerDropdown(wxCommandEvent& event);
    void OnInsertDivider(wxCommandEvent& event);
    void OnInsertImage(wxCommandEvent& event);
    void EditImage(Wisteria::GraphItems::Image& image, Wisteria::Canvas* canvas, size_t imageRow,
                   size_t imageCol) const;
    void OnInsertShape(wxCommandEvent& event);
    void EditShape(const Wisteria::GraphItems::Shape& shape, Wisteria::Canvas* canvas,
                   size_t shapeRow, size_t shapeCol) const;
    void EditFillableShape(const Wisteria::GraphItems::FillableShape& shape,
                           Wisteria::Canvas* canvas, size_t shapeRow, size_t shapeCol) const;
    void OnInsertCommonAxis(wxCommandEvent& event);
    void EditCommonAxis(Wisteria::GraphItems::Axis& axis, Wisteria::Canvas* canvas, size_t axisRow,
                        size_t axisCol);
    void OnEditItem(wxCommandEvent& event);
    void OnDeleteItem(wxCommandEvent& event);
    void OnEditGraph(wxCommandEvent& event);
    void OnDeleteGraph(wxCommandEvent& event);
    /// @brief Opens the editor for an item on a canvas.
    /// @param canvas The canvas.
    /// @param selectedOnly @c true to edit the selected item,
    ///     @c false to edit the canvas's graph (skipping its legend) whether or not it is selected.
    void EditCanvasItem(Wisteria::Canvas* canvas, bool selectedOnly);
    void OnGoToDatasource(wxCommandEvent& event);
    void OnFilterDropdown(wxCommandEvent& event);
    void PopulateFilterMenu(wxMenu& menu);
    void OnFilterChoice(wxCommandEvent& event);
    /// @returns The selected filterable graph, or null if one isn't the only item selected.
    [[nodiscard]]
    std::shared_ptr<Wisteria::Graphs::FilterableGraph> GetSelectedFilterableGraph() const;
    void OnCanvasDClick(wxCommandEvent& event);
    void OnCanvasCopyGraph(wxCommandEvent& event);
    void EditGraphByType(Wisteria::Graphs::Graph2D& graph, Wisteria::Canvas* canvas,
                         size_t graphRow, size_t graphCol, bool pasteAsNew = false);
    void EditScatterPlot(const Wisteria::Graphs::Graph2D& graph, Wisteria::Canvas* canvas,
                         size_t graphRow, size_t graphCol, bool pasteAsNew = false) const;
    void EditBubblePlot(const Wisteria::Graphs::Graph2D& graph, Wisteria::Canvas* canvas,
                        size_t graphRow, size_t graphCol, bool pasteAsNew = false) const;
    void EditChernoffPlot(const Wisteria::Graphs::Graph2D& graph, Wisteria::Canvas* canvas,
                          size_t graphRow, size_t graphCol, bool pasteAsNew = false) const;
    void EditLinePlot(const Wisteria::Graphs::Graph2D& graph, Wisteria::Canvas* canvas,
                      size_t graphRow, size_t graphCol, bool pasteAsNew = false) const;
    void EditMultiSeriesLinePlot(const Wisteria::Graphs::Graph2D& graph, Wisteria::Canvas* canvas,
                                 size_t graphRow, size_t graphCol, bool pasteAsNew = false) const;
    void EditWCurvePlot(const Wisteria::Graphs::Graph2D& graph, Wisteria::Canvas* canvas,
                        size_t graphRow, size_t graphCol, bool pasteAsNew = false) const;
    void EditLRRoadmap(const Wisteria::Graphs::Graph2D& graph, Wisteria::Canvas* canvas,
                       size_t graphRow, size_t graphCol, bool pasteAsNew = false) const;
    void EditProConRoadmap(const Wisteria::Graphs::Graph2D& graph, Wisteria::Canvas* canvas,
                           size_t graphRow, size_t graphCol, bool pasteAsNew = false) const;
    void EditBoxPlot(Wisteria::Graphs::Graph2D& graph, Wisteria::Canvas* canvas, size_t graphRow,
                     size_t graphCol, bool pasteAsNew = false) const;
    void EditLikertChart(const Wisteria::Graphs::Graph2D& graph, Wisteria::Canvas* canvas,
                         size_t graphRow, size_t graphCol, bool pasteAsNew = false) const;
    void EditHeatMap(const Wisteria::Graphs::Graph2D& graph, Wisteria::Canvas* canvas,
                     size_t graphRow, size_t graphCol, bool pasteAsNew = false) const;
    void EditMatrixHeatMap(const Wisteria::Graphs::Graph2D& graph, Wisteria::Canvas* canvas,
                           size_t graphRow, size_t graphCol, bool pasteAsNew = false) const;
    void EditHistogram(const Wisteria::Graphs::Graph2D& graph, Wisteria::Canvas* canvas,
                       size_t graphRow, size_t graphCol, bool pasteAsNew = false) const;
    void EditWordCloud(const Wisteria::Graphs::Graph2D& graph, Wisteria::Canvas* canvas,
                       size_t graphRow, size_t graphCol, bool pasteAsNew = false) const;
    void EditChoroplethMap(const Wisteria::Graphs::Graph2D& graph, Wisteria::Canvas* canvas,
                           size_t graphRow, size_t graphCol, bool pasteAsNew = false) const;
    void EditWLSparkline(const Wisteria::Graphs::Graph2D& graph, Wisteria::Canvas* canvas,
                         size_t graphRow, size_t graphCol, bool pasteAsNew = false) const;
    void EditStemAndLeaf(const Wisteria::Graphs::Graph2D& graph, Wisteria::Canvas* canvas,
                         size_t graphRow, size_t graphCol, bool pasteAsNew = false) const;
    void EditPieChart(const Wisteria::Graphs::Graph2D& graph, Wisteria::Canvas* canvas,
                      size_t graphRow, size_t graphCol, bool pasteAsNew = false) const;
    void EditGanttChart(Wisteria::Graphs::Graph2D& graph, Wisteria::Canvas* canvas, size_t graphRow,
                        size_t graphCol, bool pasteAsNew = false) const;
    void EditCandlestickPlot(const Wisteria::Graphs::Graph2D& graph, Wisteria::Canvas* canvas,
                             size_t graphRow, size_t graphCol, bool pasteAsNew = false) const;
    void EditSankeyDiagram(const Wisteria::Graphs::Graph2D& graph, Wisteria::Canvas* canvas,
                           size_t graphRow, size_t graphCol, bool pasteAsNew = false) const;
    void EditTable(Wisteria::Graphs::Graph2D& graph, Wisteria::Canvas* canvas, size_t graphRow,
                   size_t graphCol, bool pasteAsNew = false);
    void OnInsertFilteredGraph(wxCommandEvent& event);
    void EditFilterableGraph(Wisteria::Graphs::FilterableGraph& filterableGraph,
                             Wisteria::Canvas* canvas, size_t graphRow, size_t graphCol);

  public:
    /// @brief An edited graph (and its legend) and the cells that they were in.
    struct FilterableGraphFallback
        {
        /// @brief The graph.
        std::shared_ptr<Wisteria::GraphItems::GraphItemBase> m_graph;
        /// @brief The row and column of the graph.
        std::pair<size_t, size_t> m_graphCell{ 0, 0 };
        /// @brief The graph's legend (may be null).
        std::shared_ptr<Wisteria::GraphItems::GraphItemBase> m_legend;
        /// @brief The row and column of the legend, if there is one.
        std::optional<std::pair<size_t, size_t>> m_legendCell{ std::nullopt };
        };

    /// @brief A graph type that can be inserted as a filterable graph.
    struct FilterableGraphType
        {
        /// @brief The command that inserts the graph type.
        wxWindowID m_commandId{ wxID_ANY };
        /// @brief The graph type's object gallery item.
        Wisteria::GalleryItemType m_galleryType{ Wisteria::GalleryItemType::BarChart };
        /// @brief The graph type's display name.
        wxString m_label;
        /// @brief The graph type's class.
        const wxClassInfo* m_classInfo{ nullptr };
        };

    /// @returns The graph types that can be inserted as filterable graphs.
    [[nodiscard]]
    static const std::vector<FilterableGraphType>& GetFilterableGraphTypes();

    /// @brief Replaces a graph on a canvas with a filterable graph built from it
    ///     (along with its legend).
    /// @param canvas The canvas that the graph was placed on.
    /// @param reportBuilder The report builder that builds the filterable graph.
    /// @param doc The document that serializes the graph.
    /// @param placedGraph The graph to replace.
    /// @param legendPlacement Where the graph's legend was placed.
    /// @param filterColumn The categorical column to filter on.
    /// @param defaultValue The value whose graph is shown initially.
    /// @param allLabel The label for the unfiltered data (empty for the default).
    /// @param fallback The graph and legend to put back in their original cells
    ///     if the filterable graph can't be built. If not set, the placed graph is removed.
    /// @returns An error message if the filterable graph couldn't be built.
    [[nodiscard]]
    static std::optional<wxString> PlaceFilterableGraphInGrid(
        Wisteria::Canvas* canvas, Wisteria::ReportBuilder& reportBuilder, const WisteriaDoc& doc,
        const std::shared_ptr<Wisteria::GraphItems::GraphItemBase>& placedGraph,
        Wisteria::UI::LegendPlacement legendPlacement, const wxString& filterColumn,
        const wxString& defaultValue, const wxString& allLabel,
        const std::optional<FilterableGraphFallback>& fallback = std::nullopt);

  private:
    /// @brief Replaces the graph that the last insert or edit placed on the canvas
    ///     with a filterable graph built from it (along with its legend).
    /// @param canvas The canvas that the graph was placed on.
    /// @param filterColumn The categorical column to filter on.
    /// @param defaultValue The value whose graph is shown initially.
    /// @param allLabel The label for the unfiltered data (empty for the default).
    /// @param fallback The graph and legend to put back in their original cells
    ///     if the filterable graph can't be built. If not set, the placed graph is removed.
    void ReplaceWithFilterableGraph(
        Wisteria::Canvas* canvas, const wxString& filterColumn, const wxString& defaultValue,
        const wxString& allLabel,
        const std::optional<FilterableGraphFallback>& fallback = std::nullopt);

    /// @brief Shows a filtered graph's filter value on the other filtered graphs on pages
    ///     that filter the same dataset and column.
    /// @details A source in the Graphs section isn't synced.
    /// @param source The filtered graph whose filter value was changed.
    /// @returns @c true if any graph's filter value was changed.
    bool SyncLinkedFilters(const Wisteria::Graphs::FilterableGraph& source);

    /// @brief Makes linked filtered graphs show the same filter value, using the
    ///     first graph (in page order) of each dataset and column.
    /// @returns @c true if any graph's filter value was changed.
    bool SyncLinkedFiltersOnLoad();

    /// @brief Applies the filter values of a page's newly added filtered graphs
    ///     to the other filtered graphs linked to them.
    /// @param canvas The page that filtered graphs were added to.
    /// @param previousGraphs The page's filtered graphs before the new ones were added.
    void SyncAddedFilters(
        const Wisteria::Canvas& canvas,
        const std::vector<std::shared_ptr<Wisteria::Graphs::FilterableGraph>>& previousGraphs);

    void PlaceGraphWithLegend(Wisteria::Canvas* canvas,
                              const std::shared_ptr<Wisteria::GraphItems::GraphItemBase>& plot,
                              std::unique_ptr<Wisteria::GraphItems::GraphItemBase> legend,
                              size_t graphRow, size_t graphCol,
                              Wisteria::UI::LegendPlacement legendPlacement) const;

  public:
    /// @brief Places a graph and its optional legend into a canvas's grid, growing the
    ///     grid to make room for the legend if needed.
    /// @details This is the canvas/grid-mutating core of PlaceGraphWithLegend(),
    ///     without the live-view refresh (UpdateCanvas()) or document-modified flagging.
    ///     So it can also be used against a disposable staging canvas (e.g., the object gallery).
    /// @param canvas The canvas whose grid to place into.
    /// @param plot The graph to place.
    /// @param legend The graph's legend, or @c nullptr for none.
    /// @param graphRow The row to place the graph at.
    /// @param graphCol The column to place the graph at.
    /// @param legendPlacement Where the legend goes, relative to the graph.
    static void PlaceGraphAndLegendInGrid(
        Wisteria::Canvas* canvas, const std::shared_ptr<Wisteria::GraphItems::GraphItemBase>& plot,
        std::unique_ptr<Wisteria::GraphItems::GraphItemBase> legend, size_t graphRow,
        size_t graphCol, Wisteria::UI::LegendPlacement legendPlacement);

    /// @returns @c true if @p item is a graph's legend.
    /// @param item The canvas item to review.
    [[nodiscard]]
    static bool IsLegendItem(const Wisteria::GraphItems::GraphItemBase* item);

    /// @brief If a graph is in the given cell, removes it and its legend,
    ///     so that a new item can replace the graph.
    /// @param canvas The canvas to edit.
    /// @param row The row of the cell about to be replaced.
    /// @param column The column of the cell about to be replaced.
    static void ClearGraphBeingReplaced(Wisteria::Canvas* canvas, size_t row, size_t column);

  private:
    /// @brief The kind of item that the shared editing buttons act on.
    enum class EditTarget
        {
        None,
        PageItem,
        Page,
        Graph,
        Analysis,
        Dataset,
        Constant
        };

    /// @returns What the shared editing buttons act on, based on the selection.
    [[nodiscard]]
    EditTarget GetEditTarget() const;
    /// @returns The data grid being shown (a dataset, the constants, or an analysis's results),
    ///     or null if a grid is not shown.
    [[nodiscard]]
    wxGrid* GetShownGrid() const;
    /// @returns @c true if Copy has something to copy.
    /// @param includeFocusedText @c true to also check the focused text control.
    ///     Use @c false for ribbon buttons, since a ribbon click acts on the selection.
    [[nodiscard]]
    bool CanCopy(bool includeFocusedText) const;
    /// @returns @c true if Paste can paste.
    /// @param includeFocusedText @c true to also check the focused text control.
    [[nodiscard]]
    bool CanPaste(bool includeFocusedText) const;
    /// @returns @c true if Undo can undo.
    /// @param includeFocusedText @c true to also check the focused text control.
    [[nodiscard]]
    bool CanUndo(bool includeFocusedText) const;
    /// @returns @c true if Redo can redo.
    /// @param includeFocusedText @c true to also check the focused text control.
    [[nodiscard]]
    bool CanRedo(bool includeFocusedText) const;
    /// @brief Undoes the focused text control's last edit, or else the last project change.
    void OnUndo(wxCommandEvent& event);
    /// @brief Redoes the focused text control's last edit, or else the last undone project change.
    void OnRedo(wxCommandEvent& event);
    /// @returns The focused text control, or null if a text control does not have the focus.
    [[nodiscard]]
    static wxTextEntry* GetFocusedTextEntry();
    /// @brief Copies a grid's selected cells (or its current cell) to the clipboard
    ///     as tab-delimited text.
    /// @param grid The grid to copy from.
    static void CopyGridSelection(const wxGrid* grid);
    void UpdateGraphButtonStates() const;
    void UpdateMenuBarStates() const;
    void UpdateDatasetButtonStates() const;
    void UpdateAnalysisButtonStates() const;
    void UpdateEditingButtonStates() const;
    void AddDatasetToProject(const std::shared_ptr<Wisteria::Data::Dataset>& dataset,
                             const wxString& name,
                             const Wisteria::Data::Dataset::ColumnPreviewInfo& columnInfo,
                             const Wisteria::ReportBuilder::DatasetImportOptions& importOptions);
    // non-imported datasets (e.g., subsets or pivots from imported data)
    void AddDatasetToProject(const std::shared_ptr<Wisteria::Data::Dataset>& dataset,
                             const wxString& name);
    void ApplyGlobalPrintSettings(Wisteria::Canvas* canvas);
    Wisteria::Canvas* AddPageToProject(size_t rows, size_t columns, const wxString& name,
                                       std::optional<size_t> position = std::nullopt);
    void RemovePageFromProject(Wisteria::Canvas* canvas);
    static std::optional<size_t> ParseDefaultPageNumber(const wxString& name);
    static void ApplyColumnHeaderIcons(const wxGrid* grid, Wisteria::UI::DatasetGridTable* table);
    static void AdjustGridColumnsForIcons(wxGrid* grid);
    /// @brief Creates a dataset's work window (a notebook with Data View and
    ///     Variable View tabs), hidden and added to the work area.
    /// @param dataset The dataset to show.
    /// @param windowId The ID for the window (matches its sidebar item).
    /// @param columnInfo The column preview info from the original data file (may be empty).
    /// @param mdCodes The import's missing-data codes (may be empty).
    void CreateDatasetWindow(const std::shared_ptr<Wisteria::Data::Dataset>& dataset,
                             wxWindowID windowId,
                             const Wisteria::Data::Dataset::ColumnPreviewInfo& columnInfo,
                             const std::vector<std::wstring>& mdCodes);
    /// @brief Destroys all work-area windows (canvases, dataset grids, constants grid),
    ///     drops the sidebar tree, and resets the report model.
    void TearDownProject();
    /// @brief Serializes the in-memory project, tears it down, and rebuilds it from
    ///     that serialization, preserving the current sidebar selection and sash position.
    void ReloadProject();
    /// @brief Tears down the project and rebuilds it from @p projectJson,
    ///     preserving the current sidebar selection and sash position.
    /// @param projectJson The project's JSON.
    /// @returns @c true if the project was rebuilt intact.
    bool RebuildFromSnapshot(const wxString& projectJson);

    /// @brief The serialized state of the project, which undo and redo restore.
    struct ProjectSnapshot
        {
        /// @brief The project's JSON.
        wxString m_json;
        /// @brief The project's name (the JSON uses the file's name if this is empty).
        wxString m_name;

        /// @private
        [[nodiscard]]
        bool operator==(const ProjectSnapshot&) const = default;
        };

    /// @brief An undoable edit, which swaps the project between two snapshots.
    class ProjectSnapshotCommand final : public wxCommand
        {
      public:
        /// @brief Constructor.
        /// @param view The view whose project is restored.
        /// @param name The edit's name, shown in the Undo and Redo labels.
        /// @param before The project before the edit.
        /// @param after The project after the edit.
        ProjectSnapshotCommand(WisteriaView* view, const wxString& name,
                               std::shared_ptr<const ProjectSnapshot> before,
                               std::shared_ptr<const ProjectSnapshot> after)
            : wxCommand(true, name), m_view(view), m_before(std::move(before)),
              m_after(std::move(after))
            {
            }

        /// @private
        bool Do() final;
        /// @private
        bool Undo() final;

      private:
        WisteriaView* m_view{ nullptr };
        std::shared_ptr<const ProjectSnapshot> m_before;
        std::shared_ptr<const ProjectSnapshot> m_after;
        // the first Do() is the edit itself, which is already applied
        bool m_applied{ false };
        };

    /// @brief Records the edits made during its lifetime as one undoable command.
    /// @details Nothing is recorded if the project didn't change (e.g., a dialog was
    ///     canceled). Only the outermost scope records if scopes are nested.
    class UndoScope
        {
      public:
        /// @brief Constructor, which takes a snapshot of the project.
        /// @param view The view whose project is being edited.
        /// @param name The edit's name, shown in the Undo and Redo labels.
        UndoScope(WisteriaView* view, wxString name);
        /// @private
        UndoScope(const UndoScope&) = delete;
        /// @private
        UndoScope& operator=(const UndoScope&) = delete;
        /// @private
        ~UndoScope();

      private:
        WisteriaView* m_view{ nullptr };
        wxString m_name;
        std::shared_ptr<const ProjectSnapshot> m_before;
        };

    /// @returns A snapshot of the project, or null if it could not be serialized.
    /// @note If the project hasn't changed since the last snapshot, then that
    ///     snapshot is returned (so that adjacent commands share it).
    [[nodiscard]]
    std::shared_ptr<const ProjectSnapshot> TakeSnapshot();
    /// @brief Rebuilds the project from a snapshot, for undo and redo.
    /// @param snapshot The snapshot to restore.
    /// @returns @c false if a reload is already underway.
    bool RestoreSnapshot(const ProjectSnapshot& snapshot);
    /// @brief Marks the document as modified unless the undo history
    ///     is back at where the project was last saved.
    void SyncModifiedWithUndoHistory();
    /// @brief Removes all undo and redo commands.
    void ClearUndoHistory();

    /// @brief Starts or stops polling the project's local dataset files for changes.
    /// @details The setting is stored in the project, so it is saved with it.
    /// @param enable Whether polling should be active.
    /// @param userInitiated @c true if the user toggled this. This explains why polling can't
    ///     be enabled and marks the project as modified.
    void SetAutoRefresh(bool enable, bool userInitiated = true);
    /// @brief Records the current state of every local dataset file.
    void SnapshotSourceFiles();
    /// @returns The current state of every local dataset file.
    [[nodiscard]]
    std::map<wxString, std::pair<wxDateTime, wxFileOffset>> ReadSourceFileStates() const;
    /// @brief Checks whether an imported dataset's source file can be read.
    /// @param datasetFilePath The path of a dataset's source file.
    /// @returns @c false if the file is missing or another process has it locked
    ///     (e.g., while it is being saved).
    [[nodiscard]]
    static bool IsDatasetFileReadable(const wxString& datasetFilePath);
    /// @returns The resolved path of the selected dataset's source file,
    ///     or empty if it was not imported from a local or network file.
    [[nodiscard]]
    std::optional<wxString> GetSelectedDatasetLocalFilePath() const;
    void OnAutoRefreshTimer(wxTimerEvent& event);

    void PopulateConstantsGrid();
    void BuildGraphMenus();

  public:
    /// @brief Sets an icon (from an SVG) for a dialog.
    /// @param dlg The dialog to set the icon for.
    /// @param svgName The SVG resource name.
    static void SetDialogIcon(wxDialog& dlg, const wxString& svgName);

    /// @brief Connects a dialog's Help button to a topic in the manual.
    /// @param dlg The dialog to set the help topic for.
    /// @param topicPath The topic's path, relative to the help directory.
    static void SetDialogHelpTopic(Wisteria::UI::DialogWithHelp& dlg, const wxString& topicPath);

    /// @brief Helper to get the side and hint for a legend's placement.
    /// @param placement The legend's placement.
    /// @returns The side and hint for the legend's placement.
    [[nodiscard]]
    static std::pair<Wisteria::Side, Wisteria::LegendCanvasPlacementHint>
    GetLegendSideAndHint(Wisteria::UI::LegendPlacement placement);

    /// @brief Builds a graph's legend (via Graph2D::CreateLegend()), based on the
    ///     dialog's legend settings.
    /// @param dlg The graph dialog containing the legend settings.
    /// @param plot The graph to create the legend from.
    /// @param legendPlacement The placement the legend was requested at.
    /// @returns The legend, or @c nullptr if @p legendPlacement is LegendPlacement::None.
    [[nodiscard]]
    static std::unique_ptr<Wisteria::GraphItems::GraphItemBase>
    BuildLegend(const Wisteria::UI::InsertGraphDlg& dlg, Wisteria::Graphs::Graph2D& plot,
                Wisteria::UI::LegendPlacement legendPlacement);

    /// @brief Builds a graph's legend from a caller-supplied factory, based on the
    ///     dialog's legend settings.
    /// @details Use this overload for graphs that offer more than one kind of legend
    ///     (e.g., Chernoff faces' enhanced legend, or a choropleth map's symbol legend),
    ///     where the caller needs to pick which @c Create*Legend() method to call.
    /// @param dlg The graph dialog containing the legend settings.
    /// @param legendPlacement The placement the legend was requested at.
    /// @param createLegend Builds the legend from the resolved legend options.
    /// @returns The legend, or @c nullptr if @p legendPlacement is LegendPlacement::None.
    [[nodiscard]]
    static std::unique_ptr<Wisteria::GraphItems::GraphItemBase>
    BuildLegend(const Wisteria::UI::InsertGraphDlg& dlg,
                Wisteria::UI::LegendPlacement legendPlacement,
                const std::function<std::unique_ptr<Wisteria::GraphItems::GraphItemBase>(
                    const Wisteria::Graphs::LegendOptions&)>& createLegend);

    /// @brief Clears a graph and its legend from a canvas.
    /// @param canvas The canvas to clear from.
    /// @param graph The graph to clear.
    /// @param graphRow The row of the graph.
    /// @param graphCol The column of the graph.
    static void ClearGraphAndLegend(Wisteria::Canvas* canvas,
                                    const Wisteria::Graphs::Graph2D& graph, size_t graphRow,
                                    size_t graphCol);

    /// @returns The IDs of the graphs on @p canvas that a common axis is applied to,
    ///     paired with that axis's type.
    /// @param canvas The canvas to search.
    [[nodiscard]]
    static std::vector<std::pair<long, Wisteria::AxisType>>
    GetCommonAxisChildren(Wisteria::Canvas* canvas);
    /// @brief Rebuilds the graphs that are no longer under a common axis
    ///     so that they show their own axes again.
    /// @param canvas The canvas to update.
    /// @param previousChildren The canvas's common axis children before it was edited.
    void ReleaseCommonAxisChildren(
        Wisteria::Canvas* canvas,
        const std::vector<std::pair<long, Wisteria::AxisType>>& previousChildren);

    /// @brief Carries forward a property template from an old graph to a new one.
    /// @param oldGraph The old graph.
    /// @param newGraph The new graph.
    /// @param prop The property name.
    /// @param newVal The new value for the property.
    /// @param oldExpanded The old expanded value of the property.
    static void CarryForwardProperty(const Wisteria::Graphs::Graph2D& oldGraph,
                                     Wisteria::Graphs::Graph2D& newGraph, const wxString& prop,
                                     const wxString& newVal, const wxString& oldExpanded);

    /// @brief Builds the JSON for an aggregate's start/end position.
    /// @param pos The position (bare name, number, or "last-row"/"last-column").
    /// @param dimension The "row"/"column" prefix to apply to a named position.
    /// @param offset The offset applied to the position (0 = none).
    /// @returns The JSON string for the position.
    [[nodiscard]]
    static wxString BuildAggPosJson(const wxString& pos, const wxString& dimension, int offset = 0);

    /// @returns @c true if @p canvas is in the Graphs section.
    /// @param canvas The canvas to review.
    [[nodiscard]]
    bool IsGraphsSectionCanvas(const Wisteria::Canvas* canvas) const noexcept;

    /// @returns @c true if a Graphs section graph other than @p canvas is listed by @p name.
    /// @param name The name to look for (case insensitive).
    /// @param canvas The graph's own canvas, which is skipped.
    [[nodiscard]]
    bool IsGraphNameTaken(const wxString& name, const Wisteria::Canvas* canvas) const;

    /// @returns @p name, with a number after it if another Graphs section graph
    ///     is listed by it (e.g., "Bar Chart (2)").
    /// @param name The name.
    /// @param canvas The graph's own canvas, which is skipped.
    [[nodiscard]]
    wxString GetUniqueGraphName(const wxString& name, const Wisteria::Canvas* canvas) const;

  private:
    /// @returns The sidebar icon that displays where a dataset comes from
    ///     (i.e., imported vs. a pivot operation).
    [[nodiscard]]
    size_t GetDatasetIconFromName(const wxString& name) const;

    /// @returns The shown canvas (a page or a Graphs section canvas), or @c nullptr.
    [[nodiscard]]
    Wisteria::Canvas* GetActiveCanvas() const noexcept;

    /// @returns The shown page, or @c nullptr if a page isn't shown.
    [[nodiscard]]
    Wisteria::Canvas* GetActivePage() const noexcept;

    /// @returns A new, hidden canvas for the Graphs section that fills its window.
    [[nodiscard]]
    Wisteria::Canvas* CreateGraphCanvas();

    /// @brief Adds a canvas to the Graphs section and shows it.
    /// @param canvas The canvas (from CreateGraphCanvas()) holding the graph.
    void AddGraphToSection(Wisteria::Canvas* canvas);

    /// @brief Removes a canvas from the Graphs section and destroys it.
    /// @param canvas The canvas to remove.
    void RemoveGraphFromSection(Wisteria::Canvas* canvas);

    /// @returns The sidebar label for a Graphs section canvas, based on its name
    ///     (or its graph's title, if it has no name).
    /// @param canvas The Graphs section canvas.
    [[nodiscard]]
    wxString GetGraphDisplayName(const Wisteria::Canvas& canvas) const;

    /// @brief Sets a Graphs section canvas's label from GetGraphDisplayName().
    /// @details A name that was numbered to keep it unique is saved as the canvas's name.
    /// @param canvas The Graphs section canvas.
    void UpdateGraphLabel(Wisteria::Canvas& canvas) const;

    /// @returns A new, hidden results window for an analysis (not yet in the sidebar).
    /// @param analysis The analysis whose results to show.
    [[nodiscard]]
    AnalysisResultsWindow* CreateAnalysisWindow(const Wisteria::Analyses::Analysis& analysis);

    /// @brief Adds an analysis from the report builder to the Analysis section and shows it.
    /// @param index The index of the analysis in the report builder.
    void AddAnalysisToSection(size_t index);

    /// @brief Removes an analysis from the Analysis section and the report builder.
    /// @param window The analysis's results window, which is destroyed.
    void RemoveAnalysisFromSection(AnalysisResultsWindow* window);

    /// @returns A sidebar label for an analysis that no other analysis is using.
    /// @param name The analysis's preferred name.
    /// @param ignoreGuid The GUID of an analysis to skip when checking names
    ///     (e.g., the analysis being renamed).
    [[nodiscard]]
    wxString GetUniqueAnalysisName(const wxString& name, const wxString& ignoreGuid = {}) const;

    /// @brief Runs an analysis and shows its error or warnings (if any).
    /// @param index The index of the analysis in the report builder.
    void RunAnalysisAndReport(size_t index);

    /// @returns The tables on pages that show an analysis's results.
    /// @param guid The GUID of the analysis.
    [[nodiscard]]
    std::vector<Wisteria::Graphs::Table*> GetPageTablesUsingAnalysis(const wxString& guid) const;

    /** @brief Removes the columns that a table lists (in its "variables")
            that are no longer in its dataset.
        @details A table can't be loaded if it lists a column that isn't in its dataset.
            This keeps an analysis's page tables loading after the analysis's
            columns change. Variable selection formulas are left as they are.
            If no listed columns are left, then the table shows all the columns.
        @param table The table to update.
        @param dataset The table's dataset.
        @returns @c true if any columns were removed.*/
    static bool RemoveMissingTableColumns(Wisteria::Graphs::Table& table,
                                          const Wisteria::Data::Dataset& dataset);

    /// @brief Asks for a file path and exports a dataset to it as delimited text.
    /// @param dataset The dataset to export.
    /// @param defaultName The default file name.
    /// @param caption The title of the file dialog and of any error message.
    void ExportDatasetToFile(const Wisteria::Data::Dataset& dataset, const wxString& defaultName,
                             const wxString& caption);

    /// @brief Fills the dialog's destination choice with the Graphs section and the pages.
    /// @param dlg The insert dialog.
    void SetupGraphDestinations(Wisteria::UI::InsertItemDlg& dlg) const;

    /// @brief Owns a Graphs section canvas while a graph is being inserted.
    /// @details The canvas is destroyed unless Commit() is called.
    class StagedGraphCanvas
        {
      public:
        /// @brief Constructor.
        /// @param view The view to add the canvas to.
        explicit StagedGraphCanvas(WisteriaView* view)
            : m_view(view), m_canvas(view->CreateGraphCanvas())
            {
            }

        /// @private
        StagedGraphCanvas(const StagedGraphCanvas&) = delete;
        /// @private
        StagedGraphCanvas& operator=(const StagedGraphCanvas&) = delete;

        /// @private
        ~StagedGraphCanvas()
            {
            if (!m_committed && m_canvas != nullptr)
                {
                m_canvas->Destroy();
                }
            }

        /// @returns The staged canvas.
        [[nodiscard]]
        Wisteria::Canvas* Get() const noexcept
            {
            return m_canvas;
            }

        /// @brief Adds the canvas to the Graphs section if it is @p destination.
        ///     Otherwise, shows the page that is @p destination.
        /// @param destination The canvas that the graph was placed on.
        void Finalize(Wisteria::Canvas* destination);

      private:
        WisteriaView* m_view{ nullptr };
        Wisteria::Canvas* m_canvas{ nullptr };
        bool m_committed{ false };
        };

    /// @brief Shows a page and points page number placeholders at it.
    /// @param canvas The page to show.
    void SelectPage(Wisteria::Canvas* canvas);

    /// @brief Returns the active canvas, or prompts the user to select a page if none is active.
    /// @returns The active canvas, or @c nullptr if no pages exist or the user cancels.
    [[nodiscard]]
    Wisteria::Canvas* EnsureActivePage();

    /// @brief Points the report builder's page number at @c canvas,
    ///     so that page number placeholders expand to that page's number.
    /// @param canvas The page being worked on.
    void SyncPageNumber(const Wisteria::Canvas* canvas);

    [[nodiscard]]
    bool IsPageSelected() const noexcept;

    /// @returns @c true if a Graphs section graph or an analysis's results are shown
    ///     and there is a page to copy it to.
    [[nodiscard]]
    bool CanCopyToPage() const;

    [[nodiscard]]
    bool IsDatasetSelected() const noexcept;

    /// @returns @c true if the selected dataset was imported from a file
    ///     (and so has import settings to edit).
    [[nodiscard]]
    bool IsImportedDatasetSelected() const;

    [[nodiscard]]
    bool IsGraphSelected() const noexcept;

    /// @returns @c true if a graph or an analysis's results are selected.
    [[nodiscard]]
    bool CanGoToDatasource() const noexcept;

    [[nodiscard]]
    bool IsCanvasItemSelected() const noexcept;

    /// @returns @c true if a single item is selected on a page
    ///     (not on a graph from the Graphs section).
    [[nodiscard]]
    bool IsPageItemSelected() const noexcept;

    static void UpdateCanvas(Wisteria::Canvas* canvas);

    wxDocChildFrame* m_frame{ nullptr };
    wxSplitterWindow* m_splitter{ nullptr };
    wxAuiToolBar* m_quickToolbar{ nullptr };
    Wisteria::UI::TellMeCtrl* m_tellMeCtrl{ nullptr };
    Wisteria::UI::SideBar* m_sideBar{ nullptr };
    wxPanel* m_workArea{ nullptr };
    wxRibbonButtonBar* m_datasetButtonBar{ nullptr };
    wxRibbonButtonBar* m_graphButtonBar{ nullptr };
    wxRibbonButtonBar* m_pagesButtonBar{ nullptr };
    wxRibbonButtonBar* m_projectButtonBar{ nullptr };
    wxRibbonButtonBar* m_objectsButtonBar{ nullptr };
    wxRibbonButtonBar* m_sourcesButtonBar{ nullptr };
    wxRibbonButtonBar* m_editingButtonBar{ nullptr };
    wxGrid* m_constantsGrid{ nullptr };
    bool m_sidebarShown{ true };

    constexpr static int AUTO_REFRESH_INTERVAL{ 5000 }; // in milliseconds
    wxTimer m_autoRefreshTimer;
    bool m_autoRefresh{ false };
    // true while a reload is underway, so timer ticks don't re-enter it
    bool m_isProcessing{ false };
    // dataset file states from the last poll
    std::map<wxString, std::pair<wxDateTime, wxFileOffset>> m_sourceFileStates;
    // a change was seen, but the file is still being written or is locked
    bool m_refreshPending{ false };
    // loading the project changed linked filtered graphs' values
    bool m_filtersSyncedOnLoad{ false };
    // how many UndoScopes are open
    size_t m_undoScopeDepth{ 0 };
    // the last snapshot taken, which the next command's "before" can share
    std::shared_ptr<const ProjectSnapshot> m_lastSnapshot;

    Wisteria::ReportBuilder m_reportBuilder;
    std::vector<Wisteria::Canvas*> m_pages;
    std::vector<Wisteria::Canvas*> m_graphs;
    wxWindowID m_graphsFolderId{ wxID_ANY };
    // one results window per analysis in the report builder
    std::vector<AnalysisResultsWindow*> m_analysisWindows;
    wxWindowID m_analysisFolderId{ wxID_ANY };
    WindowContainer m_workWindows;

    // the last graph placed by PlaceGraphWithLegend(), which a filterable graph replaces
    mutable std::weak_ptr<Wisteria::GraphItems::GraphItemBase> m_lastPlacedGraph;
    // the canvas that PlaceGraphWithLegend() last placed a graph on
    mutable Wisteria::Canvas* m_lastPlacedCanvas{ nullptr };
    mutable Wisteria::UI::LegendPlacement m_lastPlacedLegendPlacement{
        Wisteria::UI::LegendPlacement::None
    };

    wxMenu m_dividerMenu;
    wxMenu m_filterMenu;
    wxMenu m_basicGraphMenu;
    wxMenu m_businessGraphMenu;
    wxMenu m_statisticalGraphMenu;
    wxMenu m_spcGraphMenu;
    wxMenu m_surveyGraphMenu;
    wxMenu m_educationGraphMenu;
    wxMenu m_socialGraphMenu;
    wxMenu m_sportsGraphMenu;
    wxMenu m_descriptiveStatisticsMenu;

    constexpr static size_t DATA_ICON_INDEX{ 0 };
    constexpr static size_t PAGE_ICON_INDEX{ 1 };
    constexpr static size_t CONSTANTS_ICON_INDEX{ 2 };
    constexpr static size_t DATA_PIVOT_WIDER_ICON_INDEX{ 3 };
    constexpr static size_t DATA_PIVOT_LONGER_ICON_INDEX{ 4 };
    constexpr static size_t DATA_SUBSET_ICON_INDEX{ 5 };
    constexpr static size_t DATA_JOIN_ICON_INDEX{ 6 };
    constexpr static size_t GRAPHS_ICON_INDEX{ 7 };
    constexpr static size_t ANALYSIS_ICON_INDEX{ 8 };

    /// @returns The sidebar folder holding a section's subitems.
    /// @param section The section (other than pages, which are folders themselves).
    [[nodiscard]]
    static size_t GetSubItemFolderIndex(SidebarSection section) noexcept;

    // sidebar folders: Data, Constants, Analysis, Graphs, then one folder per page
    constexpr static size_t DATA_FOLDER_INDEX{ 0 };
    constexpr static size_t CONSTANTS_FOLDER_INDEX{ 1 };
    constexpr static size_t ANALYSIS_FOLDER_INDEX{ 2 };
    constexpr static size_t GRAPHS_FOLDER_INDEX{ 3 };
    constexpr static size_t FIRST_PAGE_FOLDER_INDEX{ 4 };

    wxDECLARE_DYNAMIC_CLASS(WisteriaView);
    };

#endif // WISTERIA_VIEW_H
