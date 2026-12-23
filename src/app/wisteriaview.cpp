///////////////////////////////////////////////////////////////////////////////
// Name:        wisteriaview.cpp
// Author:      Blake Madden
// Copyright:   (c) 2005-2026 Blake Madden
// License:     3-Clause BSD license
// SPDX-License-Identifier: BSD-3-Clause
///////////////////////////////////////////////////////////////////////////////

#include "wisteriaview.h"
#include "../reporting/htmldashboardprintout.h"
#include "../reporting/pdfreportprintout.h"
#include "../reporting/reportprintout.h"
#include "../reporting/svgreportprintout.h"
#include "../ui/controls/datasetgridtable.h"
#include "../ui/controls/tellmectrl.h"
#include "../ui/controls/variableviewgridtable.h"
#include "../ui/dialogs/datasetimportdlg.h"
#include "../ui/dialogs/editors/filterablegraphdlg.h"
#include "../ui/dialogs/editors/insert_bullet_chart_dlg.h"
#include "../ui/dialogs/editors/insert_ishikawa_diagram_dlg.h"
#include "../ui/dialogs/editors/insert_nightingale_rose_chart_dlg.h"
#include "../ui/dialogs/editors/insert_run_chart_dlg.h"
#include "../ui/dialogs/editors/insert_waterfallchart_dlg.h"
#include "../ui/dialogs/editors/insertboxplotdlg.h"
#include "../ui/dialogs/editors/insertbubbleplotdlg.h"
#include "../ui/dialogs/editors/insertcandlestickplotdlg.h"
#include "../ui/dialogs/editors/insertcatbarchartdlg.h"
#include "../ui/dialogs/editors/insertchernoffdlg.h"
#include "../ui/dialogs/editors/insertchoroplethmapdlg.h"
#include "../ui/dialogs/editors/insertcommonaxisdlg.h"
#include "../ui/dialogs/editors/insertcurriculummapdlg.h"
#include "../ui/dialogs/editors/insertduboisspiralchartdlg.h"
#include "../ui/dialogs/editors/insertduelingpiechartdlg.h"
#include "../ui/dialogs/editors/insertfunnelchartdlg.h"
#include "../ui/dialogs/editors/insertganttchartdlg.h"
#include "../ui/dialogs/editors/insertheatmapdlg.h"
#include "../ui/dialogs/editors/inserthistogramdlg.h"
#include "../ui/dialogs/editors/insertimgdlg.h"
#include "../ui/dialogs/editors/insertitemdlg.h"
#include "../ui/dialogs/editors/insertkpicarddlg.h"
#include "../ui/dialogs/editors/insertlabeldlg.h"
#include "../ui/dialogs/editors/insertlikertdlg.h"
#include "../ui/dialogs/editors/insertlineplotdlg.h"
#include "../ui/dialogs/editors/insertlrroadmapdlg.h"
#include "../ui/dialogs/editors/insertmatrixheatmapdlg.h"
#include "../ui/dialogs/editors/insertmultiserieslineplotdlg.h"
#include "../ui/dialogs/editors/insertpagedlg.h"
#include "../ui/dialogs/editors/insertpictographdlg.h"
#include "../ui/dialogs/editors/insertpiechartdlg.h"
#include "../ui/dialogs/editors/insertproconroadmapdlg.h"
#include "../ui/dialogs/editors/insertracetrackchartdlg.h"
#include "../ui/dialogs/editors/insertsankeydiagramdlg.h"
#include "../ui/dialogs/editors/insertscalechartdlg.h"
#include "../ui/dialogs/editors/insertscatterplotdlg.h"
#include "../ui/dialogs/editors/insertshapedlg.h"
#include "../ui/dialogs/editors/insertstemandleafdlg.h"
#include "../ui/dialogs/editors/inserttabledlg.h"
#include "../ui/dialogs/editors/insertwafflechartdlg.h"
#include "../ui/dialogs/editors/insertwcurvedlg.h"
#include "../ui/dialogs/editors/insertwilmarthbridgeplotdlg.h"
#include "../ui/dialogs/editors/insertwlsparklinedlg.h"
#include "../ui/dialogs/editors/insertwordclouddlg.h"
#include "../ui/dialogs/editors/joindlg.h"
#include "../ui/dialogs/editors/pivotlongerdlg.h"
#include "../ui/dialogs/editors/pivotwiderrdlg.h"
#include "../ui/dialogs/editors/subsetdlg.h"
#include "../ui/dialogs/htmldashboarddlg.h"
#include "../ui/dialogs/odpexportdlg.h"
#include "../ui/dialogs/pageselectiondlg.h"
#include "../ui/dialogs/pdfexportdlg.h"
#include "../ui/dialogs/pptxexportdlg.h"
#include "../ui/dialogs/projectsettingsdlg.h"
#include "../ui/dialogs/svgexportdlg.h"
#include "../ui/dialogs/warningmessagebox.h"
#include "../util/fileutil.h"
#include "analysisresultswindow.h"
#include "wisteriaapp.h"
#include "wisteriadoc.h"
#include <algorithm>
#include <array>
#include <map>
#include <wx/clipbrd.h>
#include <wx/dir.h>
#include <wx/ffile.h>
#include <wx/file.h>
#include <wx/filename.h>
#include <wx/notebook.h>
#include <wx/rearrangectrl.h>
#include <wx/regex.h>
#include <wx/scopeguard.h>
#include <wx/tokenzr.h>
#include <wx/wupdlock.h>

wxIMPLEMENT_DYNAMIC_CLASS(WisteriaView, wxView);

class PastePlacementDlg final : public Wisteria::UI::InsertItemDlg
    {
  public:
    PastePlacementDlg(Wisteria::Canvas* canvas, wxWindow* parent)
        : Wisteria::UI::InsertItemDlg(canvas, nullptr, parent, _(L"Paste Item"), wxID_ANY,
                                      wxDefaultPosition, wxDefaultSize,
                                      wxDEFAULT_DIALOG_STYLE | wxCLIP_CHILDREN | wxRESIZE_BORDER,
                                      Wisteria::UI::InsertItemDlg::EditMode::Insert,
                                      Wisteria::UI::ItemDlgIncludeCanvasPlacement)
        {
        CreateControls();
        CreatePageOptionsPage();
        FinalizeControls();
        TransferDataToWindow();
        SetMinSize(GetSize());
        Centre();
        }
    };

//-------------------------------------------
static wxString ReadTextFile(wxString path)
    {
    wxString content;
    if (!wxFileName::FileExists(path) ||
        !Wisteria::TextStream::ReadFile(
            path, content, wxString{},
            Wisteria::TextStream::ReadFileInteractivityMode::NoInteractivity))
        {
        return wxString{};
        }
    return content;
    }

//-------------------------------------------
static wxArrayString FindThemeNames(const wxString& themesFolder)
    {
    wxArrayString themePaths;
    if (!themesFolder.empty() && wxDir::Exists(themesFolder))
        {
        wxDir::GetAllFiles(themesFolder, &themePaths, L"*.css", wxDIR_FILES);
        }
    wxArrayString themes;
    for (const auto& themePath : themePaths)
        {
        themes.Add(wxFileName{ themePath }.GetName());
        }
    themes.Sort();
    if (const auto defaultIndex = themes.Index(L"default"); defaultIndex != wxNOT_FOUND)
        {
        themes.RemoveAt(static_cast<size_t>(defaultIndex));
        themes.Insert(L"default", 0);
        }
    return themes;
    }

//-------------------------------------------
static wxColour GetThemeAccentColor(const wxString& themeCss)
    {
    const wxColour fallback{ 103, 58, 183 };

    const wxRegEx accentRegex{ L"--accent[[:space:]]*:[[:space:]]*([^;]+);" };
    if (!accentRegex.IsValid() || !accentRegex.Matches(themeCss))
        {
        return fallback;
        }
    wxString value{ accentRegex.GetMatch(themeCss, 1) };
    value.Trim().Trim(false);

    // the main color is the light-mode one, the first argument of light-dark()
    const wxString lightDark{ _DT(L"light-dark(") };
    if (value.StartsWith(lightDark))
        {
        int depth{ 0 };
        size_t comma{ wxString::npos };
        for (size_t i = lightDark.length(); i < value.length(); ++i)
            {
            if (value[i] == L'(')
                {
                ++depth;
                }
            else if (value[i] == L')')
                {
                --depth;
                }
            else if (value[i] == L',' && depth == 0)
                {
                comma = i;
                break;
                }
            }
        if (comma == wxString::npos)
            {
            return fallback;
            }
        value = value.substr(lightDark.length(), comma - lightDark.length());
        value.Trim().Trim(false);
        }

    const wxColour color{ value };
    return color.IsOk() ? color : fallback;
    }

//-------------------------------------------
bool WisteriaView::OnCreate(wxDocument* doc, long flags)
    {
    if (!wxView::OnCreate(doc, flags))
        {
        return false;
        }

    const wxSize windowSize{ std::max(wxGetApp().GetMainFrame()->GetClientSize().GetWidth(),
                                      wxGetApp().GetMainFrame()->FromDIP(800)),
                             std::max(wxGetApp().GetMainFrame()->GetClientSize().GetHeight(),
                                      wxGetApp().GetMainFrame()->FromDIP(600)) };

    const wxFileName fn(doc->GetFilename());
    const wxString title =
        !fn.GetName().empty() ? fn.GetName() : wxFileName::StripExtension(doc->GetTitle());
    doc->SetTitle(title);

    m_frame = new wxDocChildFrame(doc, this, wxGetApp().GetMainFrame(), wxID_ANY, title,
                                  wxDefaultPosition, windowSize, wxDEFAULT_FRAME_STYLE);

    std::vector<wxAcceleratorEntry> entries{
        wxAcceleratorEntry(wxACCEL_NORMAL, WXK_F1, wxID_HELP),
        wxAcceleratorEntry(wxACCEL_CTRL, L'O', wxID_OPEN),
        wxAcceleratorEntry(wxACCEL_CTRL, L'S', ID_SAVE_PROJECT),
        wxAcceleratorEntry(wxACCEL_CTRL, L'P', wxID_PRINT),
        wxAcceleratorEntry(wxACCEL_CTRL, L'C', wxID_COPY),
        wxAcceleratorEntry(wxACCEL_CTRL, L'V', wxID_PASTE),
        wxAcceleratorEntry(wxACCEL_CTRL, L'Z', wxID_UNDO),
        wxAcceleratorEntry(wxACCEL_CTRL, L'Y', wxID_REDO),
        wxAcceleratorEntry(wxACCEL_CTRL | wxACCEL_SHIFT, L'Z', wxID_REDO),
        wxAcceleratorEntry(wxACCEL_NORMAL, WXK_F5, ID_REFRESH_ALL)
    };
#if defined(__WXOSX__)
    // Option+Q types a character on macOS, so use Control+Option+Q
    entries.emplace_back(wxACCEL_RAW_CTRL | wxACCEL_ALT, L'Q', ID_TELL_ME);
#else
    entries.emplace_back(wxACCEL_ALT, L'Q', ID_TELL_ME);
#endif
    m_frame->SetAcceleratorTable(wxAcceleratorTable(entries.size(), entries.data()));
    m_frame->Bind(
        wxEVT_MENU,
        [this]([[maybe_unused]]
               wxCommandEvent& event)
        {
            if (m_tellMeCtrl != nullptr)
                {
                m_tellMeCtrl->SetFocus();
                m_tellMeCtrl->SelectAll();
                m_tellMeCtrl->ShowResults();
                }
        },
        ID_TELL_ME);

    // enabled states for commands sent from outside the ribbon (e.g., Tell Me),
    // matching UpdateDatasetButtonStates() and UpdateGraphButtonStates()
    const std::initializer_list<std::pair<wxWindowID, std::function<bool()>>> commandStates{
        { ID_EDIT_DATASET_FILE, [this]()
          { return IsDatasetSelected() && GetSelectedDatasetLocalFilePath().has_value(); } },
        { ID_EDIT_DATASET_IMPORT,
          [this]() { return IsDatasetSelected() && IsImportedDatasetSelected(); } },
        { ID_EDIT_PAGE, [this]() { return IsPageSelected(); } },
        { ID_REARRANGE_PAGES, [this]() { return m_pages.size() >= 2; } },
        { ID_COPY_GRAPH_TO_PAGE, [this]() { return CanCopyToPage(); } },
        { ID_GOTO_DATASOURCE, [this]() { return CanGoToDatasource(); } },
        { ID_FILTER_CHOICES, [this]() { return GetSelectedFilterableGraph() != nullptr; } },
        { ID_EXPORT_ANALYSIS, [this]() { return GetSelectedAnalysisWindow() != nullptr; } },
        { ID_EDIT_SELECTION,
          [this]()
          {
              const auto target = GetEditTarget();
              return target != EditTarget::None && target != EditTarget::Constant;
          } },
        { ID_DELETE_SELECTION, [this]() { return GetEditTarget() != EditTarget::None; } }
    };
    for (const auto& [commandId, isEnabled] : commandStates)
        {
        m_frame->Bind(
            wxEVT_UPDATE_UI, [isEnabled](wxUpdateUIEvent& event) { event.Enable(isEnabled()); },
            commandId);
        }

    // A ribbon button click (including one from Tell Me) acts on the selection,
    // whereas the menu bar and keyboard shortcuts act on the focused text control first.
    // Ribbon button bars (and Tell Me) send their update events from the button bar.
    const auto isFromRibbon = [](const wxUpdateUIEvent& event)
    { return dynamic_cast<const wxRibbonButtonBar*>(event.GetEventObject()) != nullptr; };
    m_frame->Bind(
        wxEVT_UPDATE_UI, [this, isFromRibbon](wxUpdateUIEvent& event)
        { event.Enable(CanCopy(!isFromRibbon(event))); }, wxID_COPY);
    m_frame->Bind(
        wxEVT_UPDATE_UI, [this, isFromRibbon](wxUpdateUIEvent& event)
        { event.Enable(CanPaste(!isFromRibbon(event))); }, wxID_PASTE);

    // Undo and Redo are bound to the view, which receives events before the
    // document manager's own Undo and Redo handlers
    Bind(
        wxEVT_UPDATE_UI, [this, isFromRibbon](wxUpdateUIEvent& event)
        { event.Enable(CanUndo(!isFromRibbon(event))); }, wxID_UNDO);
    Bind(
        wxEVT_UPDATE_UI, [this, isFromRibbon](wxUpdateUIEvent& event)
        { event.Enable(CanRedo(!isFromRibbon(event))); }, wxID_REDO);
    Bind(wxEVT_MENU, &WisteriaView::OnUndo, this, wxID_UNDO);
    Bind(wxEVT_MENU, &WisteriaView::OnRedo, this, wxID_REDO);
    Bind(wxEVT_RIBBONBUTTONBAR_CLICKED, &WisteriaView::OnUndo, this, wxID_UNDO);
    Bind(wxEVT_RIBBONBUTTONBAR_CLICKED, &WisteriaView::OnRedo, this, wxID_REDO);

#if defined(__WXOSX__)
    // macOS always shows a native menu bar, which mirrors the project's ribbon
    if (auto* menuBar = wxGetApp().CreateMenuBar(L"project_menubar"); menuBar != nullptr)
        {
        m_frame->SetMenuBar(menuBar);
        // show the name of the change in the Undo and Redo labels
        if (const auto* undoItem = menuBar->FindItem(wxID_UNDO);
            undoItem != nullptr && doc->GetCommandProcessor() != nullptr)
            {
            doc->GetCommandProcessor()->SetEditMenu(undoItem->GetMenu());
            doc->GetCommandProcessor()->SetRedoAccelerator(L"\tCtrl+Y");
            doc->GetCommandProcessor()->SetMenuStrings();
            }
        // the filter menu's choices depend on the selected graph, so build them
        // when the menu is opened
        if (const auto* filterItem = menuBar->FindItem(ID_FILTER_CHOICES);
            filterItem != nullptr && filterItem->GetSubMenu() != nullptr)
            {
            wxMenu* const filterMenu = filterItem->GetSubMenu();
            m_frame->Bind(wxEVT_MENU_OPEN,
                          [this, filterMenu](wxMenuEvent& event)
                          {
                              if (event.GetMenu() == filterMenu)
                                  {
                                  PopulateFilterMenu(*filterMenu);
                                  }
                              event.Skip();
                          });
            }
        }
#endif

    // set the icon
    const auto appSvg = wxGetApp().GetResourceManager().GetSVG(L"images/wisteria.svg");
    if (appSvg.IsOk())
        {
        wxIcon appIcon;
        appIcon.CopyFromBitmap(appSvg.GetBitmap(m_frame->FromDIP(wxSize{ 32, 32 })));
        m_frame->SetIcon(appIcon);
        }

    // host all controls in a panel so that tab navigation works
    auto* panel = new wxPanel(m_frame);

    // create the ribbon
    auto* sizer = new wxBoxSizer(wxVERTICAL);

    // quick access toolbar
    m_quickToolbar = new wxAuiToolBar(panel, wxID_ANY);
    m_quickToolbar->AddTool(ID_SAVE_PROJECT, _(L"Save the project"),
                            wxArtProvider::GetBitmapBundle(wxART_FILE_SAVE, wxART_BUTTON));
    m_quickToolbar->AddTool(wxID_UNDO, _(L"Undo the last change"),
                            wxArtProvider::GetBitmapBundle(wxART_UNDO, wxART_BUTTON));
    m_quickToolbar->AddTool(wxID_REDO, _(L"Redo the last undone change"),
                            wxArtProvider::GetBitmapBundle(wxART_REDO, wxART_BUTTON));
    m_quickToolbar->AddTool(wxID_COPY, _(L"Copy selection"),
                            wxArtProvider::GetBitmapBundle(wxART_COPY, wxART_BUTTON));
    m_quickToolbar->AddTool(wxID_PRINT, _(L"Print the selected window"),
                            wxArtProvider::GetBitmapBundle(wxART_PRINT, wxART_BUTTON));
    m_quickToolbar->Realize();

    // quick access toolbar and Tell Me share the row above the ribbon
    auto* quickAccessSizer = new wxBoxSizer(wxHORIZONTAL);
    quickAccessSizer->Add(m_quickToolbar, wxSizerFlags{ 1 }.Expand());
    m_tellMeCtrl =
        new Wisteria::UI::TellMeCtrl(panel, wxID_ANY, nullptr, m_frame->FromDIP(wxSize{ 300, -1 }));
    quickAccessSizer->Add(m_tellMeCtrl, wxSizerFlags{}.CentreVertical().Border(wxRIGHT));
    sizer->Add(quickAccessSizer, wxSizerFlags{}.Expand());

    auto* ribbon = wxGetApp().CreateRibbon(panel, doc);
    sizer->Add(ribbon, wxSizerFlags{}.Expand());

    // create the splitter with sidebar and work area
    m_splitter = new wxSplitterWindow(panel, wxID_ANY, wxDefaultPosition, wxDefaultSize,
                                      wxSP_3D | wxSP_LIVE_UPDATE);
    m_splitter->SetMinimumPaneSize(m_frame->FromDIP(150));

    m_sideBar = new Wisteria::UI::SideBar(m_splitter);
    m_workArea = new wxPanel(m_splitter, wxID_ANY);
    m_workArea->SetSizer(new wxBoxSizer(wxVERTICAL));

    m_splitter->SplitVertically(m_sideBar, m_workArea, m_frame->FromDIP(200));

    sizer->Add(m_splitter, wxSizerFlags{ 1 }.Expand());

    // backstage (File tab), which temporarily replaces the splitter
    sizer->Add(wxGetApp().CreateBackstage(panel, ribbon, m_splitter, doc),
               wxSizerFlags{ 1 }.Expand());
    panel->SetSizer(sizer);

    auto* frameSizer = new wxBoxSizer(wxVERTICAL);
    frameSizer->Add(panel, wxSizerFlags{ 1 }.Expand());
    m_frame->SetSizer(frameSizer);

    // find button bars for enabling/disabling
    m_datasetButtonBar =
        dynamic_cast<wxRibbonButtonBar*>(wxDocChildFrame::FindWindowById(ID_DATASET_BUTTONBAR));
    m_graphButtonBar =
        dynamic_cast<wxRibbonButtonBar*>(wxDocChildFrame::FindWindowById(ID_GRAPH_BUTTONBAR));
    m_pagesButtonBar =
        dynamic_cast<wxRibbonButtonBar*>(wxDocChildFrame::FindWindowById(ID_PAGES_BUTTONBAR));
    m_objectsButtonBar =
        dynamic_cast<wxRibbonButtonBar*>(wxDocChildFrame::FindWindowById(ID_OBJECTS_BUTTONBAR));
    m_sourcesButtonBar =
        dynamic_cast<wxRibbonButtonBar*>(wxDocChildFrame::FindWindowById(ID_SOURCES_BUTTONBAR));
    m_editingButtonBar =
        dynamic_cast<wxRibbonButtonBar*>(wxDocChildFrame::FindWindowById(ID_EDITING_BUTTONBAR));
    m_projectButtonBar =
        dynamic_cast<wxRibbonButtonBar*>(wxDocChildFrame::FindWindowById(ID_PROJECT_BUTTONBAR));

    // build the graph dropdown menus
    BuildGraphMenus();

    // bind sidebar click event
    m_sideBar->Bind(Wisteria::UI::wxEVT_SIDEBAR_CLICK, &WisteriaView::OnSidebarClick, this);

    // log button: show main frame and activate its embedded log tab
    const auto viewLog = []([[maybe_unused]]
                            wxCommandEvent& event)
    { wxGetApp().GetMainFrameEx()->ActivateLogTab(); };
    m_frame->Bind(wxEVT_RIBBONBUTTONBAR_CLICKED, viewLog, ID_VIEW_LOG_REPORT);
    m_frame->Bind(wxEVT_MENU, viewLog, ID_VIEW_LOG_REPORT);

    // developer button: show main frame and activate its script workbench
    const auto viewScriptWorkbench = []([[maybe_unused]]
                                        wxCommandEvent& event)
    { wxGetApp().GetMainFrameEx()->ActivateScriptWorkbench(); };
    m_frame->Bind(wxEVT_RIBBONBUTTONBAR_CLICKED, viewScriptWorkbench, ID_SCRIPT_WINDOW);
    m_frame->Bind(wxEVT_MENU, viewScriptWorkbench, ID_SCRIPT_WINDOW);

    // bind copy/paste (route accelerator events to the active canvas)
    m_frame->Bind(wxEVT_MENU, &WisteriaView::OnCopyItem, this, wxID_COPY);
    m_frame->Bind(wxEVT_MENU, &WisteriaView::OnPasteItem, this, wxID_PASTE);
    m_frame->Bind(wxEVT_RIBBONBUTTONBAR_CLICKED, &WisteriaView::OnCopyItem, this, wxID_COPY);
    m_frame->Bind(wxEVT_RIBBONBUTTONBAR_CLICKED, &WisteriaView::OnPasteItem, this, wxID_PASTE);

    // bind print button
    m_frame->Bind(wxEVT_RIBBONBUTTONBAR_CLICKED, &WisteriaView::OnPrintAll, this, wxID_PRINT);
    m_frame->Bind(wxEVT_MENU, &WisteriaView::OnPrintAll, this, wxID_PRINT);
    m_frame->Bind(wxEVT_MENU, &WisteriaView::OnBackstagePrint, this, ID_BACKSTAGE_PRINT_NOW);
    m_frame->Bind(wxEVT_RIBBONBUTTONBAR_CLICKED, &WisteriaView::OnOptions, this, ID_OPTIONS);
    m_frame->Bind(wxEVT_MENU, &WisteriaView::OnOptions, this, ID_OPTIONS);
    // the application menu's Preferences item
    m_frame->Bind(wxEVT_MENU, &WisteriaView::OnOptions, this, wxID_PREFERENCES);

    // bind SVG export button
    m_frame->Bind(wxEVT_RIBBONBUTTONBAR_CLICKED, &WisteriaView::OnSvgExport, this, ID_SVG_EXPORT);
    m_frame->Bind(wxEVT_MENU, &WisteriaView::OnSvgExport, this, ID_SVG_EXPORT);

    // bind HTML dashboard export button
    m_frame->Bind(wxEVT_RIBBONBUTTONBAR_CLICKED, &WisteriaView::OnHtmlExport, this, ID_HTML_EXPORT);
    m_frame->Bind(wxEVT_MENU, &WisteriaView::OnHtmlExport, this, ID_HTML_EXPORT);

    // bind PDF export button
    m_frame->Bind(wxEVT_RIBBONBUTTONBAR_CLICKED, &WisteriaView::OnPdfExport, this, ID_PDF_EXPORT);
    m_frame->Bind(wxEVT_MENU, &WisteriaView::OnPdfExport, this, ID_PDF_EXPORT);

    // bind PowerPoint export button
    m_frame->Bind(wxEVT_RIBBONBUTTONBAR_CLICKED, &WisteriaView::OnPptxExport, this, ID_PPTX_EXPORT);
    m_frame->Bind(wxEVT_MENU, &WisteriaView::OnPptxExport, this, ID_PPTX_EXPORT);

    // bind ODP export button
    m_frame->Bind(wxEVT_RIBBONBUTTONBAR_CLICKED, &WisteriaView::OnOdpExport, this, ID_ODP_EXPORT);
    m_frame->Bind(wxEVT_MENU, &WisteriaView::OnOdpExport, this, ID_ODP_EXPORT);

    // the backstage's graph export, which the graph's canvas saves as an image
    m_frame->Bind(
        wxEVT_MENU,
        [this]([[maybe_unused]]
               wxCommandEvent& event)
        {
            if (auto* canvas = GetSelectedGraphCanvas(); canvas != nullptr)
                {
                wxCommandEvent saveEvent(wxEVT_MENU, wxID_SAVE);
                canvas->ProcessWindowEvent(saveEvent);
                }
        },
        ID_BACKSTAGE_EXPORT_GRAPH);

    // the backstage's dataset export, which saves the dataset as delimited text
    m_frame->Bind(
        wxEVT_MENU,
        [this]([[maybe_unused]]
               wxCommandEvent& event)
        {
            const auto datasetName = GetSelectedDatasetName();
            if (!datasetName)
                {
                return;
                }
            const auto& dataset = m_reportBuilder.GetDatasets().find(datasetName.value())->second;
            ExportDatasetToFile(*dataset, datasetName.value(), _(L"Export Dataset"));
        },
        ID_BACKSTAGE_EXPORT_DATASET);

    // the backstage's analysis export, which saves the shown results table as delimited text
    m_frame->Bind(wxEVT_MENU, &WisteriaView::OnExportAnalysis, this, ID_BACKSTAGE_EXPORT_ANALYSIS);

    // bind project settings button
    m_frame->Bind(wxEVT_RIBBONBUTTONBAR_CLICKED, &WisteriaView::OnProjectSettings, this,
                  ID_PROJECT_SETTINGS);
    m_frame->Bind(wxEVT_MENU, &WisteriaView::OnProjectSettings, this, ID_PROJECT_SETTINGS);

    // bind save button
    m_frame->Bind(
        wxEVT_RIBBONBUTTONBAR_CLICKED,
        [this]([[maybe_unused]]
               wxCommandEvent& event) { GetDocument()->Save(); },
        ID_SAVE_PROJECT);
    m_frame->Bind(
        wxEVT_MENU,
        [this]([[maybe_unused]]
               wxCommandEvent& event) { GetDocument()->Save(); },
        ID_SAVE_PROJECT);

    // bind refresh-all button
    m_frame->Bind(
        wxEVT_RIBBONBUTTONBAR_CLICKED,
        [this]([[maybe_unused]]
               wxCommandEvent& event) { ReloadProject(); },
        ID_REFRESH_ALL);
    m_frame->Bind(
        wxEVT_MENU,
        [this]([[maybe_unused]]
               wxCommandEvent& event) { ReloadProject(); },
        ID_REFRESH_ALL);

    // bind the auto-refresh toggle and its polling timer
    m_autoRefreshTimer.SetOwner(this);
    Bind(wxEVT_TIMER, &WisteriaView::OnAutoRefreshTimer, this, m_autoRefreshTimer.GetId());
    const auto toggleAutoRefresh = [this]([[maybe_unused]]
                                          wxCommandEvent& event)
    {
        const UndoScope undo{ this, _(L"Auto Refresh") };
        SetAutoRefresh(!m_autoRefresh);
    };
    m_frame->Bind(wxEVT_RIBBONBUTTONBAR_CLICKED, toggleAutoRefresh, ID_AUTO_REFRESH);
    m_frame->Bind(wxEVT_MENU, toggleAutoRefresh, ID_AUTO_REFRESH);

    // bind dataset buttons
    m_frame->Bind(wxEVT_RIBBONBUTTONBAR_CLICKED, &WisteriaView::OnInsertDataset, this,
                  ID_INSERT_DATASET);
    m_frame->Bind(wxEVT_RIBBONBUTTONBAR_CLICKED, &WisteriaView::OnEditDatasetFile, this,
                  ID_EDIT_DATASET_FILE);
    m_frame->Bind(wxEVT_RIBBONBUTTONBAR_CLICKED, &WisteriaView::OnEditDataset, this,
                  ID_EDIT_DATASET_IMPORT);

    // bind pivot and subset buttons
    m_frame->Bind(wxEVT_RIBBONBUTTONBAR_CLICKED, &WisteriaView::OnPivotWider, this, ID_PIVOT_WIDER);
    m_frame->Bind(wxEVT_RIBBONBUTTONBAR_CLICKED, &WisteriaView::OnPivotLonger, this,
                  ID_PIVOT_LONGER);
    m_frame->Bind(wxEVT_RIBBONBUTTONBAR_CLICKED, &WisteriaView::OnSubsetDataset, this,
                  ID_SUBSET_DATASET);
    m_frame->Bind(wxEVT_RIBBONBUTTONBAR_CLICKED, &WisteriaView::OnJoinDataset, this,
                  ID_JOIN_DATASET);
    m_frame->Bind(wxEVT_RIBBONBUTTONBAR_CLICKED, &WisteriaView::OnRecodeColumn, this,
                  ID_RECODE_COLUMN);
    m_frame->Bind(wxEVT_RIBBONBUTTONBAR_CLICKED, &WisteriaView::OnRenameColumns, this,
                  ID_RENAME_COLUMNS);

    // bind analysis buttons
    m_frame->Bind(wxEVT_RIBBONBUTTONBAR_DROPDOWN_CLICKED,
                  &WisteriaView::OnDescriptiveStatisticsDropdown, this,
                  ID_DESCRIPTIVE_STATISTICS_MENU);
    m_frame->Bind(wxEVT_RIBBONBUTTONBAR_CLICKED, &WisteriaView::OnCompareMeans, this,
                  ID_COMPARE_MEANS);

    // bind add constant button
    m_frame->Bind(wxEVT_RIBBONBUTTONBAR_CLICKED, &WisteriaView::OnRibbonAddConstant, this,
                  ID_ADD_CONSTANT);
    m_frame->Bind(wxEVT_MENU, &WisteriaView::OnRibbonAddConstant, this, ID_ADD_CONSTANT);

    // bind the shared Edit and Delete buttons
    m_frame->Bind(wxEVT_RIBBONBUTTONBAR_CLICKED, &WisteriaView::OnEditSelection, this,
                  ID_EDIT_SELECTION);
    m_frame->Bind(wxEVT_RIBBONBUTTONBAR_CLICKED, &WisteriaView::OnDeleteSelection, this,
                  ID_DELETE_SELECTION);
    m_frame->Bind(wxEVT_MENU, &WisteriaView::OnEditSelection, this, ID_EDIT_SELECTION);
    m_frame->Bind(wxEVT_MENU, &WisteriaView::OnDeleteSelection, this, ID_DELETE_SELECTION);

    // bind page buttons
    m_frame->Bind(wxEVT_RIBBONBUTTONBAR_CLICKED, &WisteriaView::OnInsertPage, this, ID_INSERT_PAGE);
    m_frame->Bind(wxEVT_RIBBONBUTTONBAR_CLICKED, &WisteriaView::OnEditPage, this, ID_EDIT_PAGE);
    m_frame->Bind(wxEVT_RIBBONBUTTONBAR_CLICKED, &WisteriaView::OnRearrangePages, this,
                  ID_REARRANGE_PAGES);

    // bind graph category dropdown buttons
    m_frame->Bind(wxEVT_RIBBONBUTTONBAR_DROPDOWN_CLICKED, &WisteriaView::OnGraphDropdown, this,
                  ID_INSERT_GRAPH_BASIC);
    m_frame->Bind(wxEVT_RIBBONBUTTONBAR_DROPDOWN_CLICKED, &WisteriaView::OnGraphDropdown, this,
                  ID_INSERT_GRAPH_BUSINESS);
    m_frame->Bind(wxEVT_RIBBONBUTTONBAR_DROPDOWN_CLICKED, &WisteriaView::OnGraphDropdown, this,
                  ID_INSERT_GRAPH_STATISTICAL);
    m_frame->Bind(wxEVT_RIBBONBUTTONBAR_DROPDOWN_CLICKED, &WisteriaView::OnGraphDropdown, this,
                  ID_INSERT_GRAPH_SPC);
    m_frame->Bind(wxEVT_RIBBONBUTTONBAR_DROPDOWN_CLICKED, &WisteriaView::OnGraphDropdown, this,
                  ID_INSERT_GRAPH_SURVEY);
    m_frame->Bind(wxEVT_RIBBONBUTTONBAR_DROPDOWN_CLICKED, &WisteriaView::OnGraphDropdown, this,
                  ID_INSERT_GRAPH_EDUCATION);
    m_frame->Bind(wxEVT_RIBBONBUTTONBAR_DROPDOWN_CLICKED, &WisteriaView::OnGraphDropdown, this,
                  ID_INSERT_GRAPH_SOCIAL);
    m_frame->Bind(wxEVT_RIBBONBUTTONBAR_DROPDOWN_CLICKED, &WisteriaView::OnGraphDropdown, this,
                  ID_INSERT_GRAPH_SPORTS);

    m_frame->Bind(
        wxEVT_MENU,
        [this]([[maybe_unused]]
               wxCommandEvent& event) { GetDocument()->SaveAs(); },
        ID_SAVE_PROJECT_AS);

    // bind individual graph menu items
    m_frame->Bind(wxEVT_MENU, &WisteriaView::OnInsertChernoffPlot, this, ID_NEW_CHERNOFFPLOT);
    m_frame->Bind(wxEVT_MENU, &WisteriaView::OnInsertScatterPlot, this, ID_NEW_SCATTERPLOT);
    m_frame->Bind(wxEVT_MENU, &WisteriaView::OnInsertBubblePlot, this, ID_NEW_BUBBLEPLOT);
    m_frame->Bind(wxEVT_MENU, &WisteriaView::OnInsertLinePlot, this, ID_NEW_LINEPLOT);
    m_frame->Bind(wxEVT_MENU, &WisteriaView::OnInsertMultiSeriesLinePlot, this,
                  ID_NEW_MULTI_SERIES_LINEPLOT);
    m_frame->Bind(wxEVT_MENU, &WisteriaView::OnInsertWCurvePlot, this, ID_NEW_WCURVE);
    m_frame->Bind(wxEVT_MENU, &WisteriaView::OnInsertLRRoadmap, this, ID_NEW_LR_ROADMAP);
    m_frame->Bind(wxEVT_MENU, &WisteriaView::OnInsertProConRoadmap, this, ID_NEW_PROCON_ROADMAP);
    m_frame->Bind(wxEVT_MENU, &WisteriaView::OnInsertGanttChart, this, ID_NEW_GANTT);
    m_frame->Bind(wxEVT_MENU, &WisteriaView::OnInsertCandlestickPlot, this, ID_NEW_CANDLESTICK);
    m_frame->Bind(wxEVT_MENU, &WisteriaView::OnInsertSankeyDiagram, this, ID_NEW_SANKEY_DIAGRAM);
    m_frame->Bind(wxEVT_MENU, &WisteriaView::OnInsertBoxPlot, this, ID_NEW_BOXPLOT);
    m_frame->Bind(wxEVT_MENU, &WisteriaView::OnInsertLikertChart, this, ID_NEW_LIKERT);
    m_frame->Bind(wxEVT_MENU, &WisteriaView::OnInsertHeatMap, this, ID_NEW_HEATMAP);
    m_frame->Bind(wxEVT_MENU, &WisteriaView::OnInsertMatrixHeatMap, this, ID_NEW_MATRIX_HEATMAP);
    m_frame->Bind(wxEVT_MENU, &WisteriaView::OnInsertHistogram, this, ID_NEW_HISTOGRAM);
    m_frame->Bind(wxEVT_MENU, &WisteriaView::OnInsertWordCloud, this, ID_NEW_WORD_CLOUD);
    m_frame->Bind(wxEVT_MENU, &WisteriaView::OnInsertChoroplethMap, this, ID_NEW_CHOROPLETH_MAP);
    m_frame->Bind(wxEVT_MENU, &WisteriaView::OnInsertWLSparkline, this, ID_NEW_WIN_LOSS_SPARKLINE);
    m_frame->Bind(wxEVT_MENU, &WisteriaView::OnInsertStemAndLeaf, this, ID_NEW_STEMANDLEAF);
    m_frame->Bind(wxEVT_MENU, &WisteriaView::OnInsertPieChart, this, ID_NEW_PIECHART);
    m_frame->Bind(wxEVT_MENU, &WisteriaView::OnInsertWaffleChart, this, ID_NEW_WAFFLE_CHART);
    m_frame->Bind(wxEVT_MENU, &WisteriaView::OnInsertRaceTrackChart, this, ID_NEW_RACETRACK_CHART);
    m_frame->Bind(wxEVT_MENU, &WisteriaView::OnInsertNightingaleRoseChart, this,
                  ID_NEW_NIGHTINGALE_ROSE_CHART);
    m_frame->Bind(wxEVT_MENU, &WisteriaView::OnInsertDuBoisSpiralChart, this,
                  ID_NEW_DUBOIS_SPIRAL_CHART);
    m_frame->Bind(wxEVT_MENU, &WisteriaView::OnInsertDuelingPieChart, this,
                  ID_NEW_DUELING_PIE_CHART);
    m_frame->Bind(wxEVT_MENU, &WisteriaView::OnInsertPictograph, this, ID_NEW_PICTOGRAPH);
    m_frame->Bind(wxEVT_MENU, &WisteriaView::OnInsertBulletChart, this, ID_NEW_BULLET_CHART);
    m_frame->Bind(wxEVT_MENU, &WisteriaView::OnInsertIshikawaDiagram, this,
                  ID_NEW_ISHIKAWA_DIAGRAM);
    m_frame->Bind(wxEVT_MENU, &WisteriaView::OnInsertRunChart, this, ID_NEW_RUN_CHART);
    m_frame->Bind(wxEVT_MENU, &WisteriaView::OnInsertWaterfallChart, this, ID_NEW_WATERFALL_CHART);
    m_frame->Bind(wxEVT_MENU, &WisteriaView::OnInsertFunnelChart, this, ID_NEW_FUNNEL_CHART);
    m_frame->Bind(wxEVT_MENU, &WisteriaView::OnInsertWilmarthBridgePlot, this,
                  ID_NEW_WILMARTH_BRIDGE_PLOT);
    m_frame->Bind(wxEVT_MENU, &WisteriaView::OnInsertCatBarChart, this, ID_NEW_BARCHART);
    m_frame->Bind(wxEVT_MENU, &WisteriaView::OnInsertScaleChart, this, ID_NEW_SCALE_CHART);
    m_frame->Bind(wxEVT_MENU, &WisteriaView::OnInsertCurriculumMap, this, ID_NEW_CURRICULUM_MAP);
    m_frame->Bind(wxEVT_MENU, &WisteriaView::OnInsertTable, this, ID_NEW_TABLE);
    m_frame->Bind(wxEVT_RIBBONBUTTONBAR_CLICKED, &WisteriaView::OnInsertFilteredGraph, this,
                  ID_NEW_FILTERED_GRAPH);
    m_frame->Bind(wxEVT_RIBBONBUTTONBAR_CLICKED, &WisteriaView::OnInsertLabel, this, ID_NEW_LABEL);
    m_frame->Bind(wxEVT_RIBBONBUTTONBAR_CLICKED, &WisteriaView::OnInsertKpiCard, this,
                  ID_NEW_KPI_CARD);
    m_frame->Bind(wxEVT_RIBBONBUTTONBAR_CLICKED, &WisteriaView::OnInsertImage, this, ID_NEW_IMAGE);
    m_frame->Bind(wxEVT_RIBBONBUTTONBAR_CLICKED, &WisteriaView::OnInsertShape, this, ID_NEW_SHAPE);
    m_frame->Bind(wxEVT_RIBBONBUTTONBAR_CLICKED, &WisteriaView::OnInsertCommonAxis, this,
                  ID_NEW_COMMON_AXIS);
    m_frame->Bind(wxEVT_RIBBONBUTTONBAR_CLICKED, &WisteriaView::OnInsertSpacer, this,
                  ID_NEW_SPACER);
    m_frame->Bind(wxEVT_RIBBONBUTTONBAR_DROPDOWN_CLICKED, &WisteriaView::OnDividerDropdown, this,
                  ID_NEW_DIVIDER);
    m_frame->Bind(wxEVT_MENU, &WisteriaView::OnInsertDivider, this,
                  ID_NEW_DIVIDER_HORIZONTAL_SINGLE);
    m_frame->Bind(wxEVT_MENU, &WisteriaView::OnInsertDivider, this,
                  ID_NEW_DIVIDER_HORIZONTAL_DOUBLE);
    m_frame->Bind(wxEVT_MENU, &WisteriaView::OnInsertDivider, this, ID_NEW_DIVIDER_VERTICAL_SINGLE);
    m_frame->Bind(wxEVT_MENU, &WisteriaView::OnInsertDivider, this, ID_NEW_DIVIDER_VERTICAL_DOUBLE);

    // bind graph and source buttons
    m_frame->Bind(wxEVT_RIBBONBUTTONBAR_CLICKED, &WisteriaView::OnCopyToPage, this,
                  ID_COPY_GRAPH_TO_PAGE);
    m_frame->Bind(wxEVT_RIBBONBUTTONBAR_CLICKED, &WisteriaView::OnGoToDatasource, this,
                  ID_GOTO_DATASOURCE);
    m_frame->Bind(wxEVT_RIBBONBUTTONBAR_DROPDOWN_CLICKED, &WisteriaView::OnFilterDropdown, this,
                  ID_FILTER_CHOICES);
    m_frame->Bind(wxEVT_MENU, &WisteriaView::OnFilterChoice, this, ID_FILTER_CHOICE_FIRST,
                  ID_FILTER_CHOICE_LAST);

    // commands that the ribbon handles as ribbon events but the menu bar sends
    // as menu events
    m_frame->Bind(wxEVT_MENU, &WisteriaView::OnInsertDataset, this, ID_INSERT_DATASET);
    m_frame->Bind(wxEVT_MENU, &WisteriaView::OnEditDatasetFile, this, ID_EDIT_DATASET_FILE);
    m_frame->Bind(wxEVT_MENU, &WisteriaView::OnEditDataset, this, ID_EDIT_DATASET_IMPORT);
    m_frame->Bind(wxEVT_MENU, &WisteriaView::OnPivotWider, this, ID_PIVOT_WIDER);
    m_frame->Bind(wxEVT_MENU, &WisteriaView::OnPivotLonger, this, ID_PIVOT_LONGER);
    m_frame->Bind(wxEVT_MENU, &WisteriaView::OnSubsetDataset, this, ID_SUBSET_DATASET);
    m_frame->Bind(wxEVT_MENU, &WisteriaView::OnJoinDataset, this, ID_JOIN_DATASET);
    m_frame->Bind(wxEVT_MENU, &WisteriaView::OnRecodeColumn, this, ID_RECODE_COLUMN);
    m_frame->Bind(wxEVT_MENU, &WisteriaView::OnEditRecodes, this, ID_EDIT_RECODES);
    m_frame->Bind(wxEVT_MENU, &WisteriaView::OnRenameColumns, this, ID_RENAME_COLUMNS);
    m_frame->Bind(wxEVT_MENU, &WisteriaView::OnDescriptiveStatistics, this,
                  ID_DESCRIPTIVE_STATISTICS);
    m_frame->Bind(wxEVT_MENU, &WisteriaView::OnFrequencies, this, ID_FREQUENCIES);
    m_frame->Bind(wxEVT_MENU, &WisteriaView::OnCrossTabulation, this, ID_CROSS_TABULATION);
    m_frame->Bind(wxEVT_MENU, &WisteriaView::OnCompareMeans, this, ID_COMPARE_MEANS);
    m_frame->Bind(wxEVT_MENU, &WisteriaView::OnExportAnalysis, this, ID_EXPORT_ANALYSIS);
    m_frame->Bind(wxEVT_MENU, &WisteriaView::OnInsertPage, this, ID_INSERT_PAGE);
    m_frame->Bind(wxEVT_MENU, &WisteriaView::OnEditPage, this, ID_EDIT_PAGE);
    m_frame->Bind(wxEVT_MENU, &WisteriaView::OnRearrangePages, this, ID_REARRANGE_PAGES);
    m_frame->Bind(wxEVT_MENU, &WisteriaView::OnInsertFilteredGraph, this, ID_NEW_FILTERED_GRAPH);
    m_frame->Bind(wxEVT_MENU, &WisteriaView::OnInsertLabel, this, ID_NEW_LABEL);
    m_frame->Bind(wxEVT_MENU, &WisteriaView::OnInsertKpiCard, this, ID_NEW_KPI_CARD);
    m_frame->Bind(wxEVT_MENU, &WisteriaView::OnInsertImage, this, ID_NEW_IMAGE);
    m_frame->Bind(wxEVT_MENU, &WisteriaView::OnInsertShape, this, ID_NEW_SHAPE);
    m_frame->Bind(wxEVT_MENU, &WisteriaView::OnInsertCommonAxis, this, ID_NEW_COMMON_AXIS);
    m_frame->Bind(wxEVT_MENU, &WisteriaView::OnInsertSpacer, this, ID_NEW_SPACER);
    m_frame->Bind(wxEVT_MENU, &WisteriaView::OnCopyToPage, this, ID_COPY_GRAPH_TO_PAGE);
    m_frame->Bind(wxEVT_MENU, &WisteriaView::OnGoToDatasource, this, ID_GOTO_DATASOURCE);
    m_frame->Bind(
        wxEVT_MENU,
        [this]([[maybe_unused]]
               wxCommandEvent& event) { wxGetApp().ShowAboutDialog(m_frame); },
        wxID_ABOUT);

    // help buttons, which are handled by the main frame
    const auto showHelp = []([[maybe_unused]]
                             wxCommandEvent&)
    {
        wxCommandEvent event;
        wxGetApp().GetMainFrameEx()->OnHelpContents(event);
    };
    m_frame->Bind(wxEVT_RIBBONBUTTONBAR_CLICKED, showHelp, wxID_HELP);
    m_frame->Bind(wxEVT_MENU, showHelp, wxID_HELP);

    const auto showManual = []([[maybe_unused]]
                               wxCommandEvent&)
    {
        wxRibbonButtonBarEvent event;
        wxGetApp().GetMainFrameEx()->OnHelpManual(event);
    };
    m_frame->Bind(wxEVT_RIBBONBUTTONBAR_CLICKED, showManual, ID_HELP_MANUAL);
    m_frame->Bind(wxEVT_MENU, showManual, ID_HELP_MANUAL);

    const auto showReleaseNotes = []([[maybe_unused]]
                                     wxCommandEvent&)
    {
        const wxString manualPath{ wxGetApp().GetMainFrame()->GetHelpDirectory() +
                                   wxFileName::GetPathSeparator() + _DT(L"release-notes.pdf") };
        wxLaunchDefaultApplication(manualPath);
    };
    m_frame->Bind(wxEVT_RIBBONBUTTONBAR_CLICKED, showReleaseNotes, ID_RELEASE_NOTES);
    m_frame->Bind(wxEVT_MENU, showReleaseNotes, ID_RELEASE_NOTES);

    m_frame->Bind(wxEVT_RIBBONBUTTONBAR_DROPDOWN_CLICKED, &WisteriaApp::OnExampleDatasetsDropdown,
                  &wxGetApp(), ID_EXAMPLE_DATASETS);

    // bind DELETE key to delete selected item
    m_frame->Bind(wxEVT_CHAR_HOOK,
                  [this](wxKeyEvent& evt)
                  {
                      if (evt.GetKeyCode() == WXK_DELETE || evt.GetKeyCode() == WXK_NUMPAD_DELETE ||
                          evt.GetKeyCode() == WXK_BACK)
                          {
                          if (GetActivePage() != nullptr)
                              {
                              wxCommandEvent cmd;
                              OnDeleteItem(cmd);
                              return;
                              }
                          if (GetSelectedGraphCanvas() != nullptr && IsCanvasItemSelected())
                              {
                              wxCommandEvent cmd;
                              OnDeleteGraph(cmd);
                              return;
                              }
                          }
                      evt.Skip();
                  });

    // bind canvas double-click to edit the selected item
    m_frame->Bind(wxEVT_WISTERIA_CANVAS_DCLICK, &WisteriaView::OnCanvasDClick, this);

    // bind canvas graph copy to save the graph's settings to the clipboard
    m_frame->Bind(wxEVT_WISTERIA_CANVAS_COPY_GRAPH, &WisteriaView::OnCanvasCopyGraph, this);

    // refresh ribbon button states whenever the canvas selection changes
    m_frame->Bind(wxEVT_WISTERIA_CANVAS_SELECTION_CHANGED,
                  [this]([[maybe_unused]]
                         wxCommandEvent& evt) { UpdateGraphButtonStates(); });

    m_frame->CenterOnScreen();
    if (wxGetApp().GetMainFrame()->IsMaximized())
        {
        m_frame->Maximize();
        m_frame->SetSize(m_frame->GetSize());
        }

    // for new projects, prompt for an initial dataset before continuing
    std::shared_ptr<Wisteria::Data::Dataset> initialDataset;
    wxString initialDatasetName;
    wxString initialFilePath;
    Wisteria::Data::Dataset::ColumnPreviewInfo initialColumnInfo;
    Wisteria::Data::Dataset::ColumnPreviewInfo initialFullColumnInfo;
    Wisteria::Data::ImportInfo initialImportInfo;
    std::variant<wxString, size_t> initialWorksheet{ static_cast<size_t>(1) };
    if (doc->GetFilename().empty())
        {
        // when Open was used to pick a data file, that path seeds the import;
        // otherwise prompt for one here
        wxString filePath = wxGetApp().GetPendingDatasetImportPath();
        if (filePath.empty())
            {
            wxFileDialog fileDlg(wxGetApp().GetMainFrame(), _(L"Select Dataset"), wxString{},
                                 wxString{}, Wisteria::Data::Dataset::GetDataFileFilter(),
                                 wxFD_OPEN | wxFD_FILE_MUST_EXIST | wxFD_PREVIEW);

            if (fileDlg.ShowModal() != wxID_OK)
                {
                m_frame->Destroy();
                m_frame = nullptr;
                return false;
                }

            filePath = fileDlg.GetPath();
            }

        Wisteria::UI::DatasetImportDlg importDlg(wxGetApp().GetMainFrame(), filePath);
        SetDialogHelpTopic(importDlg, L"online/dialogs/import-dataset.html");
        if (importDlg.ShowModal() != wxID_OK)
            {
            m_frame->Destroy();
            m_frame = nullptr;
            return false;
            }

        try
            {
            // the user may have browsed to a different file from within the import dialog
            initialFilePath = importDlg.GetFilePath();
            initialColumnInfo = importDlg.GetColumnPreviewInfo();
            initialImportInfo = importDlg.GetImportInfo();
            initialWorksheet = importDlg.GetWorksheet();
            initialDataset = std::make_shared<Wisteria::Data::Dataset>();
            initialDataset->Import(initialFilePath, initialImportInfo, initialWorksheet);
            initialDatasetName = wxFileName{ initialFilePath }.GetName();
            initialFullColumnInfo = importDlg.GetFullColumnPreviewInfo();
            }
        catch (const std::exception& exc)
            {
            wxMessageBox(wxString::FromUTF8(exc.what()), _(L"Import Error"), wxOK | wxICON_ERROR,
                         wxGetApp().GetMainFrame());
            m_frame->Destroy();
            m_frame = nullptr;
            return false;
            }
        }

    LoadProject(GetDocument()->GetFilename());

    // seed the export paper settings from the global print settings when the
    // project file did not carry its own
    wxGetApp().ApplyDefaultExportOptions(GetReportBuilder());

    if (initialDataset != nullptr)
        {
        AddDatasetToProject(initialDataset, initialDatasetName, initialColumnInfo,
                            { initialFilePath, wxString{}, initialWorksheet, initialFullColumnInfo,
                              initialImportInfo });
        m_reportBuilder.GetDatasetTransformOptions()[initialDatasetName].m_columnNamesSort =
            initialImportInfo.GetColumnNamesSort();
        m_sideBar->SelectSubItem(0, 0);

        SetAutoRefresh(wxGetApp().GetAppSettings()->IsProjectAutoRefresh(), false);
        }

    UpdateDatasetButtonStates();
    UpdateGraphButtonStates();
    UpdateAnalysisButtonStates();

    // hide the main frame when a document window is opened
    wxGetApp().GetMainFrame()->Hide();

    m_frame->Show(true);
    Activate(true);

    return true;
    }

//-------------------------------------------
bool WisteriaView::OnClose(bool deleteWindow)
    {
    if (!wxView::OnClose(deleteWindow))
        {
        return false;
        }

    m_autoRefreshTimer.Stop();
    Activate(false);

    if (deleteWindow)
        {
        m_frame->Destroy();
        m_frame = nullptr;
        }

    // show the main frame when the last document is being closed
    if (wxGetApp().GetDocumentCount() == 1)
        {
        // show the empty mainframe when the last document is being closed
        wxArrayString mruFiles;
        for (size_t i = 0; i < wxGetApp().GetDocManager()->GetFileHistory()->GetCount(); ++i)
            {
            mruFiles.Add(wxGetApp().GetDocManager()->GetFileHistory()->GetHistoryFile(i));
            }
        wxGetApp().GetStartPage()->SetMRUList(mruFiles);
        wxGetApp().GetMainFrame()->CenterOnScreen();
        wxGetApp().GetMainFrame()->Show();
        }

    return true;
    }

//-------------------------------------------
void WisteriaView::ShowSideBar(const bool show)
    {
    m_sidebarShown = show;
    if (m_splitter != nullptr && m_sideBar != nullptr && m_workArea != nullptr)
        {
        if (show)
            {
            if (!m_splitter->IsSplit())
                {
                m_splitter->SplitVertically(m_sideBar, m_workArea, m_frame->FromDIP(200));
                }
            }
        else
            {
            m_splitter->Unsplit(m_sideBar);
            }
        }
    }

//-------------------------------------------
bool WisteriaView::LoadProject(const wxString& filename,
                               const std::optional<wxString>& jsonText /*= std::nullopt*/)
    {
    m_filtersSyncedOnLoad = false;

    const bool hasProject{ !filename.empty() || jsonText.has_value() };

    // set up sidebar image list from the app's persistent list
    m_sideBar->SetImageList(wxGetApp().GetProjectSideBarImageList());

    // helper uses member function ApplyColumnHeaderIcons()

    // IDs for sidebar items
    const wxWindowID dataFolderId = wxNewId();
    wxWindowID nextId = wxNewId();

    bool loadedClean = true;

    if (hasProject)
        {
        // offer to locate any datasets that are no longer where the project expects
        m_reportBuilder.SetMissingDatasetResolver(
            [this](const wxString& missingPath) -> std::optional<wxString>
            {
                if (wxMessageBox(wxString::Format(_(L"Dataset not found.\n\n"
                                                    "'%s' could not be found.\n\n"
                                                    "Do you wish to look for it?"),
                                                  missingPath),
                                 _(L"Dataset Not Found"), wxYES_NO | wxICON_QUESTION | wxCENTRE,
                                 m_workArea) != wxYES)
                    {
                    return std::nullopt;
                    }
                wxFileDialog fileDlg(m_workArea, _(L"Locate Dataset"),
                                     wxFileName{ GetDocument()->GetFilename() }.GetPath(),
                                     wxFileName{ missingPath }.GetFullName(),
                                     Wisteria::Data::Dataset::GetDataFileFilter(),
                                     wxFD_OPEN | wxFD_FILE_MUST_EXIST | wxFD_PREVIEW);
                if (fileDlg.ShowModal() != wxID_OK)
                    {
                    return std::nullopt;
                    }
                return fileDlg.GetPath();
            });

            {
            const wxBusyCursor busyCursor;
            // load the JSON configuration file
            m_pages =
                jsonText.has_value() ?
                    m_reportBuilder.LoadConfiguration(jsonText.value(), filename, m_workArea) :
                    m_reportBuilder.LoadConfigurationFile(filename, m_workArea);
            m_reportBuilder.SetMissingDatasetResolver({});
            for (auto* page : m_pages)
                {
                ApplyGlobalPrintSettings(page);
                page->FitToPageWhenPrinting(true);
                page->SetSizeFromPaperSize();
                page->MaintainAspectRatio(true);
                }
            m_graphs = m_reportBuilder.ReleaseGraphCanvases();
            for (auto* graphCanvas : m_graphs)
                {
                ApplyGlobalPrintSettings(graphCanvas);
                }
            }

        const auto pendingErrors = m_reportBuilder.UnloadPendingErrorMessages();
        // warnings that the user can suppress are combined into one message per warning ID
        std::map<wxString, wxString> suppressibleWarnings;
        for (const auto& errMsg : pendingErrors)
            {
            if (!errMsg.m_warningId.empty())
                {
                auto& combinedMessage = suppressibleWarnings[errMsg.m_warningId];
                if (!combinedMessage.empty())
                    {
                    combinedMessage += L"\n\n";
                    }
                combinedMessage += errMsg.m_message;
                continue;
                }
            loadedClean = false;
            wxMessageBox(errMsg.m_message, errMsg.m_title, wxOK | wxICON_WARNING | wxCENTRE,
                         m_workArea);
            }
        for (const auto& [warningId, message] : suppressibleWarnings)
            {
            Wisteria::UI::WarningMessageBox::Show(warningId, m_workArea, message);
            }

        // deferred so that the document's filename is set when relative dataset paths are resolved
        CallAfter([this]() { SetAutoRefresh(m_reportBuilder.IsAutoRefresh(), false); });
        }

    // add the "Data" folder
    m_sideBar->InsertItem(0, _(L"Data"), dataFolderId, DATA_ICON_INDEX);

    // add the "Constants" item (grid is shown when this sidebar item is clicked)
    const wxWindowID constantsId = nextId;
    nextId = wxNewId();
    m_sideBar->InsertItem(1, _(L"Constants"), constantsId, CONSTANTS_ICON_INDEX);

    // add the "Analysis" folder (its analyses are added as subitems below)
    m_analysisFolderId = nextId;
    nextId = wxNewId();
    m_sideBar->InsertItem(ANALYSIS_FOLDER_INDEX, _(L"Analyses"), m_analysisFolderId,
                          ANALYSIS_ICON_INDEX);

    // add the "Graphs" folder (its graphs are added as subitems below)
    m_graphsFolderId = nextId;
    nextId = wxNewId();
    m_sideBar->InsertItem(GRAPHS_FOLDER_INDEX, _(L"Graphs"), m_graphsFolderId, GRAPHS_ICON_INDEX);
    // separate the pages from the project's other items
    m_sideBar->AddDividerAfterFolder(m_graphsFolderId);

    m_constantsGrid = new wxGrid(m_workArea, constantsId);
    m_constantsGrid->SetDoubleBuffered(true);
    m_constantsGrid->GetGridWindow()->SetDoubleBuffered(true);
    m_constantsGrid->CreateGrid(0, 4);
    m_constantsGrid->SetColLabelValue(0, _(L"Dataset"));
    m_constantsGrid->SetColLabelValue(1, _(L"Name"));
    m_constantsGrid->SetColLabelValue(2, _(L"Value"));
    m_constantsGrid->SetColLabelValue(3, _(L"Calculated"));
    m_constantsGrid->SetDefaultCellFitMode(wxGridFitMode::Ellipsize());
    m_constantsGrid->EnableEditing(true);
    // Calculated column is read-only (computed)
    auto* readOnlyAttr = new wxGridCellAttr();
    readOnlyAttr->SetReadOnly();
    m_constantsGrid->SetColAttr(3, readOnlyAttr);
        // add icons to column headers
        {
        const wxSize iconSize{ 16, 16 };
        auto* constAttrProvider = new Wisteria::UI::DatasetGridAttrProvider();
        const std::array<wxString, 4> iconNames = { L"images/data.svg", L"images/label.svg",
                                                    L"images/constants.svg", L"images/equals.svg" };
        for (size_t col = 0; col < iconNames.size(); ++col)
            {
            const auto bmp = wxGetApp().ReadSvgIcon(iconNames[col], iconSize);
            if (bmp.IsOk())
                {
                constAttrProvider->SetColumnHeaderRenderer(
                    static_cast<int>(col), Wisteria::UI::DatasetColumnHeaderRenderer(bmp));
                }
            }
        m_constantsGrid->GetTable()->SetAttrProvider(constAttrProvider);
        }

    m_constantsGrid->Hide();
    m_workArea->GetSizer()->Add(m_constantsGrid, wxSizerFlags{ 1 }.Expand());
    m_workWindows.AddWindow(m_constantsGrid);

    m_constantsGrid->Bind(wxEVT_GRID_CELL_CHANGED, &WisteriaView::OnConstantEdited, this);
    m_constantsGrid->GetGridWindow()->Bind(
        wxEVT_KEY_DOWN,
        [this](wxKeyEvent& evt)
        {
            if (evt.GetKeyCode() == WXK_DELETE || evt.GetKeyCode() == WXK_NUMPAD_DELETE ||
                evt.GetKeyCode() == WXK_BACK)
                {
                const int row = m_constantsGrid->GetGridCursorRow();
                const int col = m_constantsGrid->GetGridCursorCol();
                if (row >= 0 && col >= 0 && !m_constantsGrid->IsReadOnly(row, col))
                    {
                    const wxString oldValue = m_constantsGrid->GetCellValue(row, col);
                    m_constantsGrid->SetCellValue(row, col, wxString{});
                    wxGridEvent gridEvt(m_constantsGrid->GetId(), wxEVT_GRID_CELL_CHANGED,
                                        m_constantsGrid, row, col);
                    gridEvt.SetString(oldValue);
                    m_constantsGrid->ProcessWindowEvent(gridEvt);
                    }
                }
            else if (evt.GetKeyCode() == WXK_INSERT && evt.ControlDown())
                {
                wxCommandEvent addEvt(wxEVT_MENU, wxID_ADD);
                OnAddConstant(addEvt);
                }
            else
                {
                evt.Skip();
                }
        });

    if (hasProject)
        {
        // add datasets as subitems under "Data" in the order they were loaded
        const auto& importOpts = m_reportBuilder.GetDatasetImportOptions();
        const auto& allDatasets = m_reportBuilder.GetDatasets();
        for (const auto& dsName : m_reportBuilder.GetDatasetInsertionOrder())
            {
            if (dsName.empty())
                {
                continue;
                }
            const auto dsIt = allDatasets.find(dsName);
            if (dsIt == allDatasets.cend())
                {
                continue;
                }
            const auto& dataset = dsIt->second;
            const wxWindowID dsId = nextId;
            nextId = wxNewId();

            const auto optIt = importOpts.find(dsName);
            if (optIt != importOpts.cend())
                {
                CreateDatasetWindow(dataset, dsId, optIt->second.m_columnPreviewInfo,
                                    optIt->second.m_importInfo.GetMDCodes());
                }
            else
                {
                CreateDatasetWindow(dataset, dsId, {}, {});
                }

            m_sideBar->InsertSubItemById(dataFolderId, dsName, dsId,
                                         GetDatasetIconFromName(dsName));
            }

        // populate constants grid with data from the loaded project
        PopulateConstantsGrid();

        // add analyses as subitems under "Analysis"
        for (const auto& analysis : m_reportBuilder.GetAnalyses())
            {
            if (analysis == nullptr)
                {
                continue;
                }
            auto* analysisWindow = CreateAnalysisWindow(*analysis);
            m_analysisWindows.push_back(analysisWindow);
            m_sideBar->InsertSubItemById(m_analysisFolderId, analysis->GetName(),
                                         analysisWindow->GetId(), ANALYSIS_ICON_INDEX);
            }

        // add standalone graphs as subitems under "Graphs"
        for (auto* graphCanvas : m_graphs)
            {
            const wxWindowID graphId = nextId;
            nextId = wxNewId();

            graphCanvas->SetId(graphId);
            graphCanvas->Hide();
            m_workArea->GetSizer()->Add(graphCanvas, wxSizerFlags{ 1 }.Expand());
            m_workWindows.AddWindow(graphCanvas);

            if (graphCanvas->GetLabel().empty())
                {
                graphCanvas->SetLabel(GetGraphDisplayName(*graphCanvas));
                }
            m_sideBar->InsertSubItemById(m_graphsFolderId, graphCanvas->GetLabel(), graphId,
                                         GRAPHS_ICON_INDEX);
            }

        // add pages as top-level folders
        size_t pageNum{ 1 };
        for (auto* canvas : m_pages)
            {
            const wxWindowID pageId = nextId;
            nextId = wxNewId();

            canvas->SetId(pageId);
            canvas->Hide();
            m_workArea->GetSizer()->Add(canvas, wxSizerFlags{ 1 }.Expand());
            m_workWindows.AddWindow(canvas);

            const wxString displayName = !canvas->GetNameTemplate().empty() ?
                                             canvas->GetNameTemplate() :
                                             wxString::Format(_(L"Page %zu"), pageNum);
            canvas->SetLabel(displayName);
            m_sideBar->InsertItem(m_sideBar->GetFolderCount(), displayName, pageId,
                                  PAGE_ICON_INDEX);
            ++pageNum;
            }

        m_filtersSyncedOnLoad = SyncLinkedFiltersOnLoad();
        }

    // expand the Data, Analysis, and Graphs folders
    if (m_sideBar->GetFolderCount() > 0)
        {
        m_sideBar->GetFolder(0).Expand();
        }
    if (m_sideBar->GetFolderCount() > ANALYSIS_FOLDER_INDEX)
        {
        m_sideBar->GetFolder(ANALYSIS_FOLDER_INDEX).Expand();
        }
    if (m_sideBar->GetFolderCount() > GRAPHS_FOLDER_INDEX)
        {
        m_sideBar->GetFolder(GRAPHS_FOLDER_INDEX).Expand();
        }

    // select and show the dataset area
    m_sideBar->SelectFolder(0, true);

    m_workArea->Layout();
    m_sideBar->Refresh();

    return loadedClean;
    }

//-------------------------------------------
void WisteriaView::TearDownProject()
    {
    if (m_constantsGrid != nullptr)
        {
        m_constantsGrid->Unbind(wxEVT_GRID_CELL_CHANGED, &WisteriaView::OnConstantEdited, this);
        }

    // detach the work-area children from the sizer, then destroy them
    if (auto* sizer = m_workArea->GetSizer(); sizer != nullptr)
        {
        sizer->Clear(false);
        }
    for (auto* window : m_workWindows.GetWindows())
        {
        if (window != nullptr)
            {
            window->Destroy();
            }
        }
    m_workWindows.Clear();
    m_constantsGrid = nullptr;
    m_pages.clear();
    m_graphs.clear();
    m_graphsFolderId = wxID_ANY;
    m_analysisWindows.clear();
    m_analysisFolderId = wxID_ANY;

    m_sideBar->DeleteAllFolders();

    // replace the builder with a fresh one
    m_reportBuilder = Wisteria::ReportBuilder{};
    }

//-------------------------------------------
void WisteriaView::ReloadProject()
    {
    auto* doc = dynamic_cast<WisteriaDoc*>(GetDocument());
    if (doc == nullptr || m_isProcessing)
        {
        return;
        }

    m_isProcessing = true;
    wxON_BLOCK_EXIT_SET(m_isProcessing, false);

    std::optional<wxString> projectJson;
    wxString saveError;
    try
        {
        projectJson = doc->SerializeProject(doc->GetFilename());
        }
    catch (const std::exception& exc)
        {
        saveError = wxString::FromUTF8(exc.what());
        }
    if (!projectJson.has_value())
        {
        wxMessageBox(saveError.empty() ?
                         _(L"Unable to reload the project after the change.") :
                         wxString::Format(
                             _(L"Unable to reload the project after the change.\n\n%s"), saveError),
                     _(L"Reload Error"), wxOK | wxICON_ERROR, m_frame);
        return;
        }

    // an unnamed project is serialized with its file's name
    const wxString projectName = m_reportBuilder.GetName();
    const bool reloadedClean{ RebuildFromSnapshot(projectJson.value()) };
    m_reportBuilder.SetName(projectName);

    // Only mark the document as modified if the rebuild is intact. If part of the
    // project failed to load, then it isn't marked so that the user isn't prompted
    // to save the incomplete project over the file.
    if (reloadedClean)
        {
        doc->Modify(true);
        }
    else
        {
        wxMessageBox(_(L"The project could not be fully reloaded after the change.\n\n"
                       "It has not been marked as modified, so the project is unchanged. "
                       "Close the project without saving to keep that version."),
                     _(L"Reload Incomplete"), wxOK | wxICON_WARNING, m_frame);
        }
    }

//-------------------------------------------
bool WisteriaView::RebuildFromSnapshot(const wxString& projectJson)
    {
    const auto* doc = dynamic_cast<const WisteriaDoc*>(GetDocument());
    if (doc == nullptr)
        {
        return false;
        }

    // remember what the user was looking at
    const wxString selectedLabel = m_sideBar->GetSelectedLabel();
    const auto selectedFolder = m_sideBar->GetSelectedFolder();
    const int sashPos = (m_splitter != nullptr) ? m_splitter->GetSashPosition() : 0;

    bool reloadedClean{ false };
        {
        wxWindowUpdateLocker noUpdate{ m_frame };

        TearDownProject();
        reloadedClean = LoadProject(doc->GetFilename(), projectJson);

        // restore the previous selection
        if (const auto [folderIdx, subIdx] = m_sideBar->FindSubItem(selectedLabel);
            folderIdx.has_value() && subIdx.has_value())
            {
            m_sideBar->SelectSubItem(folderIdx.value(), subIdx.value());
            }
        else if (selectedFolder.has_value() && selectedFolder.value() < m_sideBar->GetFolderCount())
            {
            m_sideBar->SelectFolder(selectedFolder.value());
            }

        if (m_splitter != nullptr && sashPos > 0)
            {
            m_splitter->SetSashPosition(sashPos);
            }
        }

    SnapshotSourceFiles();

    return reloadedClean;
    }

//-------------------------------------------
std::map<wxString, std::pair<wxDateTime, wxFileOffset>> WisteriaView::ReadSourceFileStates() const
    {
    const auto* doc = dynamic_cast<const WisteriaDoc*>(GetDocument());
    if (doc == nullptr)
        {
        return {};
        }

    std::map<wxString, std::pair<wxDateTime, wxFileOffset>> states;
    for (const auto& [name, importOptions] : m_reportBuilder.GetDatasetImportOptions())
        {
        if (importOptions.m_filePath.empty())
            {
            continue;
            }
        FilePathResolverBase resolver;
        resolver.ResolvePath(doc->ResolveFilePath(importOptions.m_filePath));
        // only local files can be polled, so any web-based dataset disables the feature
        if (!resolver.IsLocalOrNetworkFile())
            {
            return {};
            }
        const wxFileName fileName{ resolver.GetResolvedPath() };
        if (fileName.FileExists())
            {
            states[fileName.GetFullPath()] = { fileName.GetModificationTime(),
                                               static_cast<wxFileOffset>(
                                                   fileName.GetSize().GetValue()) };
            }
        else
            {
            states[fileName.GetFullPath()] = { wxDateTime{}, wxInvalidOffset };
            }
        }
    return states;
    }

//-------------------------------------------
void WisteriaView::SnapshotSourceFiles() { m_sourceFileStates = ReadSourceFileStates(); }

//-------------------------------------------
bool WisteriaView::IsDatasetFileReadable(const wxString& datasetFilePath)
    {
    const wxLogNull noLog;
    wxFile file;
    return file.Open(datasetFilePath, wxFile::read);
    }

//-------------------------------------------
std::optional<wxString> WisteriaView::GetSelectedDatasetName() const
    {
    if (m_sideBar == nullptr || m_sideBar->GetSelectedFolder() != 0 ||
        !m_sideBar->GetSelectedSubItemId().second)
        {
        return std::nullopt;
        }
    const wxString datasetName{ m_sideBar->GetSelectedLabel() };
    return m_reportBuilder.GetDatasets().contains(datasetName) ?
               std::optional<wxString>{ datasetName } :
               std::nullopt;
    }

//-------------------------------------------
std::optional<wxString> WisteriaView::GetSelectedDatasetLocalFilePath() const
    {
    const auto* doc = dynamic_cast<const WisteriaDoc*>(GetDocument());
    if (doc == nullptr || m_sideBar == nullptr || m_sideBar->GetSelectedFolder() != 0 ||
        !m_sideBar->GetSelectedSubItemId().second)
        {
        return std::nullopt;
        }

    const auto foundOptions =
        m_reportBuilder.GetDatasetImportOptions().find(m_sideBar->GetSelectedLabel());
    if (foundOptions == m_reportBuilder.GetDatasetImportOptions().cend() ||
        foundOptions->second.m_filePath.empty())
        {
        return std::nullopt;
        }

    FilePathResolverBase resolver;
    resolver.ResolvePath(doc->ResolveFilePath(foundOptions->second.m_filePath));
    if (!resolver.IsLocalOrNetworkFile())
        {
        return std::nullopt;
        }
    return resolver.GetResolvedPath();
    }

//-------------------------------------------
void WisteriaView::SetAutoRefresh(bool enable, const bool userInitiated)
    {
    if (enable)
        {
        SnapshotSourceFiles();
        if (m_sourceFileStates.empty())
            {
            if (userInitiated)
                {
                wxMessageBox(_(L"Auto refresh is only available when the project has datasets, "
                               "and all of them are imported from local files."),
                             _(L"Auto Refresh"), wxOK | wxICON_INFORMATION, m_frame);
                }
            enable = false;
            }
        }

    const bool changed = (m_reportBuilder.IsAutoRefresh() != enable);
    m_reportBuilder.SetAutoRefresh(enable);
    if (changed && userInitiated)
        {
        if (auto* doc = GetDocument(); doc != nullptr)
            {
            doc->Modify(true);
            }
        }

    m_autoRefresh = enable;
    m_refreshPending = false;
    if (m_autoRefresh)
        {
        m_autoRefreshTimer.Start(AUTO_REFRESH_INTERVAL);
        }
    else
        {
        m_autoRefreshTimer.Stop();
        }

    if (m_projectButtonBar != nullptr)
        {
        m_projectButtonBar->ToggleButton(ID_AUTO_REFRESH, m_autoRefresh);
        }
    if (wxMenuBar* const menuBar = (m_frame != nullptr) ? m_frame->GetMenuBar() : nullptr;
        menuBar != nullptr)
        {
        menuBar->Check(ID_AUTO_REFRESH, m_autoRefresh);
        }
    }

//-------------------------------------------
void WisteriaView::OnAutoRefreshTimer([[maybe_unused]] wxTimerEvent& event)
    {
    // wait while the user is working in a dialog
    if (!m_autoRefresh || m_isProcessing || Wisteria::UI::BaseApp::IsModalDialogOpen())
        {
        return;
        }

    const auto currentStates = ReadSourceFileStates();
    if (currentStates.empty())
        {
        return;
        }

    // a file that changed since the last poll may still be getting written
    bool changedSincePoll{ false };
    for (const auto& [path, state] : currentStates)
        {
        const auto previous = m_sourceFileStates.find(path);
        if (previous == m_sourceFileStates.cend())
            {
            // a newly added dataset
            m_sourceFileStates.insert({ path, state });
            }
        else if (previous->second != state)
            {
            previous->second = state;
            changedSincePoll = true;
            }
        }

    if (changedSincePoll)
        {
        m_refreshPending = true;
        return;
        }
    if (!m_refreshPending)
        {
        return;
        }

    // the dataset files have settled, but another process may still have one open
    if (std::ranges::any_of(currentStates,
                            [](const auto& item) { return !IsDatasetFileReadable(item.first); }))
        {
        return;
        }

    m_refreshPending = false;
    ReloadProject();
    }

//-------------------------------------------
void WisteriaView::OnSidebarClick(const wxCommandEvent& event)
    {
    // hide all work windows
    for (auto* window : m_workWindows.GetWindows())
        {
        if (window != nullptr)
            {
            window->Hide();
            }
        }

    // show the window matching the selected sidebar item
    const wxWindowID selectedId = event.GetInt();
    if (selectedId != wxID_ANY)
        {
        if (auto* window = m_workWindows.FindWindowById(selectedId); window != nullptr)
            {
            if (window->IsKindOf(wxCLASSINFO(Wisteria::Canvas)))
                {
                dynamic_cast<Wisteria::Canvas*>(window)->ResetResizeDelay();
                }
            window->Show();
            }
        }

    m_workArea->Layout();
    m_sideBar->Refresh();
    UpdateDatasetButtonStates();
    UpdateGraphButtonStates();
    UpdateAnalysisButtonStates();
    }

//-------------------------------------------
void WisteriaView::OnOptions([[maybe_unused]] wxCommandEvent& event)
    {
    wxGetApp().ShowOptionsDialog(m_frame);
    }

//-------------------------------------------
void WisteriaView::OnCopyItem(wxCommandEvent& event)
    {
    // Ctrl+C in a text control (e.g., Tell Me or a cell being edited) copies its text
    if (event.GetEventType() == wxEVT_MENU)
        {
        if (auto* textEntry = GetFocusedTextEntry(); textEntry != nullptr)
            {
            if (textEntry->CanCopy())
                {
                textEntry->Copy();
                }
            return;
            }
        }

    if (const auto* grid = GetShownGrid(); grid != nullptr)
        {
        CopyGridSelection(grid);
        return;
        }

    auto* canvas = GetActiveCanvas();
    if (canvas == nullptr)
        {
        return;
        }
    wxCommandEvent copyEvent(wxEVT_MENU, wxID_COPY);
    canvas->GetEventHandler()->ProcessEvent(copyEvent);
    }

//-------------------------------------------
wxTextEntry* WisteriaView::GetFocusedTextEntry()
    {
    return dynamic_cast<wxTextEntry*>(wxWindow::FindFocus());
    }

//-------------------------------------------
wxGrid* WisteriaView::GetShownGrid() const
    {
    if (const auto* analysisWindow = GetSelectedAnalysisWindow(); analysisWindow != nullptr)
        {
        return analysisWindow->GetCurrentGrid();
        }
    if (m_workArea == nullptr)
        {
        return nullptr;
        }
    // the constants grid, and dataset notebooks (data view or variable view)
    for (auto* child : m_workArea->GetChildren())
        {
        if (!child->IsShown())
            {
            continue;
            }
        if (auto* grid = dynamic_cast<wxGrid*>(child); grid != nullptr)
            {
            return grid;
            }
        if (const auto* notebook = dynamic_cast<wxNotebook*>(child); notebook != nullptr)
            {
            return dynamic_cast<wxGrid*>(notebook->GetCurrentPage());
            }
        }
    return nullptr;
    }

//-------------------------------------------
bool WisteriaView::CanCopy(const bool includeFocusedText) const
    {
    if (includeFocusedText)
        {
        if (const auto* textEntry = GetFocusedTextEntry(); textEntry != nullptr)
            {
            return textEntry->CanCopy();
            }
        }
    if (const auto* grid = GetShownGrid(); grid != nullptr)
        {
        return grid->GetNumberRows() > 0 && grid->GetNumberCols() > 0;
        }
    return IsCanvasItemSelected();
    }

//-------------------------------------------
bool WisteriaView::CanPaste(const bool includeFocusedText) const
    {
    if (includeFocusedText)
        {
        if (const auto* textEntry = GetFocusedTextEntry(); textEntry != nullptr)
            {
            return textEntry->CanPaste();
            }
        }
    return IsPageSelected();
    }

//-------------------------------------------
void WisteriaView::CopyGridSelection(const wxGrid* grid)
    {
    if (grid == nullptr || grid->GetNumberRows() == 0 || grid->GetNumberCols() == 0)
        {
        return;
        }

    // the area to copy (the bounds of all the selected blocks, or else the current cell)
    int topRow{ grid->GetGridCursorRow() };
    int bottomRow{ topRow };
    int leftCol{ grid->GetGridCursorCol() };
    int rightCol{ leftCol };
    bool hasSelection{ false };
    for (const auto& block : grid->GetSelectedBlocks())
        {
        if (!hasSelection)
            {
            topRow = block.GetTopRow();
            bottomRow = block.GetBottomRow();
            leftCol = block.GetLeftCol();
            rightCol = block.GetRightCol();
            hasSelection = true;
            }
        else
            {
            topRow = std::min(topRow, block.GetTopRow());
            bottomRow = std::max(bottomRow, block.GetBottomRow());
            leftCol = std::min(leftCol, block.GetLeftCol());
            rightCol = std::max(rightCol, block.GetRightCol());
            }
        }
    if (topRow < 0 || leftCol < 0)
        {
        return;
        }

    wxString text;
    // include the column names when entire columns are selected
    // (e.g., by clicking a column header, or selecting all)
    if (hasSelection && !grid->GetSelectedCols().empty())
        {
        for (int col = leftCol; col <= rightCol; ++col)
            {
            text += grid->GetColLabelValue(col);
            text += (col < rightCol) ? L"\t" : L"\n";
            }
        }
    for (int row = topRow; row <= bottomRow; ++row)
        {
        for (int col = leftCol; col <= rightCol; ++col)
            {
            // cells between separate selected blocks are left empty
            if (!hasSelection || grid->IsInSelection(row, col))
                {
                text += grid->GetCellValue(row, col);
                }
            text += (col < rightCol) ? L"\t" : L"\n";
            }
        }

    if (wxTheClipboard->Open())
        {
        wxTheClipboard->Clear();
        wxTheClipboard->SetData(new wxTextDataObject(text));
        wxTheClipboard->Close();
        }
    }

//-------------------------------------------
void WisteriaView::OnPasteItem(wxCommandEvent& event)
    {
    // Ctrl+V in a text control pastes into it
    if (event.GetEventType() == wxEVT_MENU)
        {
        if (auto* textEntry = GetFocusedTextEntry(); textEntry != nullptr)
            {
            if (textEntry->CanPaste())
                {
                textEntry->Paste();
                }
            return;
            }
        }

    const UndoScope undo{ this, _(L"Paste") };

    auto* canvas = GetActivePage();
    if (canvas == nullptr)
        {
        return;
        }

    // a copied graph's settings reopen the matching Insert dialog
    if (const auto& graphJson = Wisteria::Canvas::GetGraphClipboard(); !graphJson.empty())
        {
        SyncPageNumber(canvas);
        PlaceItemOnPage(canvas, _(L"Paste"),
                        [this, &graphJson, canvas]() { PasteGraphJson(graphJson, canvas); });
        return;
        }

    // paste a fresh copy so that repeated pastes are independent objects
    std::shared_ptr<Wisteria::GraphItems::GraphItemBase> canvasItem;
    if (const auto& label = Wisteria::Canvas::GetLabelClipboard(); label != nullptr)
        {
        canvasItem = std::make_shared<Wisteria::GraphItems::Label>(*label);
        }
    else if (const auto& image = Wisteria::Canvas::GetImageClipboard(); image != nullptr)
        {
        canvasItem = std::make_shared<Wisteria::GraphItems::Image>(*image);
        }
    else if (const auto& shape = Wisteria::Canvas::GetShapeClipboard(); shape != nullptr)
        {
        if (shape->IsKindOf(wxCLASSINFO(Wisteria::GraphItems::FillableShape)))
            {
            canvasItem = std::make_shared<Wisteria::GraphItems::FillableShape>(
                *std::static_pointer_cast<Wisteria::GraphItems::FillableShape>(shape));
            }
        else
            {
            canvasItem = std::make_shared<Wisteria::GraphItems::Shape>(*shape);
            }
        }
    if (canvasItem == nullptr)
        {
        wxMessageBox(_(L"No item on the clipboard."), _(L"Paste"), wxOK | wxICON_INFORMATION,
                     m_frame);
        return;
        }

    PlaceItemOnPage(
        canvas, _(L"Paste"),
        [this, &canvasItem, canvas]()
        {
            PastePlacementDlg dlg(canvas, canvas);
            SetDialogHelpTopic(dlg, L"online/dialogs/editor-common-pages.html");
            if (dlg.ShowModal() != wxID_OK)
                {
                return;
                }

            canvasItem->SetScaling(1.0);
            ClearGraphBeingReplaced(canvas, dlg.GetSelectedRow(), dlg.GetSelectedColumn());
            canvas->SetFixedObject(dlg.GetSelectedRow(), dlg.GetSelectedColumn(), canvasItem);

            // re-compute row proportions now that the destination row has content
            // (an empty row would otherwise be collapsed to zero height by CalcRowDimensions)
            canvas->ZoomReset();
            canvas->CalcRowDimensions();
            wxGCDC gdc{ canvas };
            canvas->CalcAllSizes(gdc);
            canvas->ResetResizeDelay();
            canvas->SendSizeEvent();
            canvas->Refresh();
            canvas->Update();

            GetDocument()->Modify(true);
        });
    }

//-------------------------------------------
void WisteriaView::PasteGraphJson(const wxString& graphJson, Wisteria::Canvas* canvas)
    {
    std::shared_ptr<Wisteria::Graphs::Graph2D> graph;
    try
        {
        graph = m_reportBuilder.LoadGraphDetached(graphJson, canvas);
        }
    catch (const std::exception& exc)
        {
        wxMessageBox(wxString::FromUTF8(exc.what()), _(L"Paste"), wxOK | wxICON_ERROR, m_frame);
        return;
        }
    if (graph == nullptr)
        {
        wxMessageBox(_(L"This type of graph cannot be pasted."), _(L"Paste"),
                     wxOK | wxICON_INFORMATION, m_frame);
        return;
        }
    graph->SetId(wxID_ANY);
    EditGraphByType(*graph, canvas, 0, 0, true);
    }

//-------------------------------------------
Wisteria::Canvas* WisteriaView::SelectPageToCopyTo()
    {
    if (m_pages.empty())
        {
        wxMessageBox(_(L"Please add a page to copy to."), _(L"Copy to Page"),
                     wxOK | wxICON_INFORMATION, m_frame);
        return nullptr;
        }

    wxArrayString pageNames;
    for (const auto* page : m_pages)
        {
        pageNames.Add(page->GetLabel());
        }
    const int sel = wxGetSingleChoiceIndex(_(L"Select the page to copy to:"), _(L"Copy to Page"),
                                           pageNames, m_frame);
    if (sel == wxNOT_FOUND)
        {
        return nullptr;
        }
    auto* page = m_pages[static_cast<size_t>(sel)];
    SelectPage(page);
    return page;
    }

//-------------------------------------------
void WisteriaView::PlaceItemOnPage(Wisteria::Canvas* page, const wxString& caption,
                                   const std::function<void()>& placeItem)
    {
    if (page == nullptr)
        {
        return;
        }

    const auto [rowCount, colCount] = page->GetFixedObjectsGridSize();
    bool hasEmptyCell{ rowCount == 0 || colCount == 0 };
    for (size_t row = 0; row < rowCount && !hasEmptyCell; ++row)
        {
        for (size_t col = 0; col < colCount && !hasEmptyCell; ++col)
            {
            hasEmptyCell = (page->GetFixedObject(row, col) == nullptr);
            }
        }

    if (hasEmptyCell)
        {
        placeItem();
        return;
        }

    const int response =
        wxMessageBox(wxString::Format(_(L"'%s' has no empty spaces. "
                                        "Do you want to add a new row to the page for this item?"),
                                      page->GetLabel()),
                     caption, wxYES_NO | wxCANCEL | wxICON_QUESTION, m_frame);
    if (response == wxCANCEL)
        {
        return;
        }
    if (response == wxNO)
        {
        placeItem();
        return;
        }

    // adding or removing a row resets the row heights, so keep them to restore later
    std::vector<Wisteria::Canvas::CanvasRowInfo> rowsInfo;
    rowsInfo.reserve(rowCount);
    for (size_t row = 0; row < rowCount; ++row)
        {
        rowsInfo.push_back(page->GetRowInfo(row));
        }
    page->SetFixedObjectsGridSize(rowCount + 1, colCount);

    placeItem();

    // Remove the new row if the item was canceled or placed somewhere else.
    // Placing a graph may have already trimmed the empty row, which also resets the heights.
    const auto [newRowCount, newColCount] = page->GetFixedObjectsGridSize();
    if (newRowCount == rowCount + 1)
        {
        bool isNewRowUsed{ false };
        for (size_t col = 0; col < newColCount && !isNewRowUsed; ++col)
            {
            isNewRowUsed = (page->GetFixedObject(rowCount, col) != nullptr);
            }
        if (isNewRowUsed)
            {
            // make room for the new row by shrinking the unlocked rows proportionally
            size_t unlockedRows{ 0 };
            double unlockedHeight{ 0.0 };
            for (const auto& rowInfo : rowsInfo)
                {
                if (!rowInfo.IsProportionLocked())
                    {
                    ++unlockedRows;
                    unlockedHeight += rowInfo.GetHeightProportion();
                    }
                }
            if (unlockedRows == 0)
                {
                return;
                }
            const double shrinkScale{ safe_divide<double>(unlockedRows, unlockedRows + 1) };
            for (size_t row = 0; row < rowCount; ++row)
                {
                auto& rowInfo = page->GetRowInfo(row);
                rowInfo = rowsInfo[row];
                if (!rowInfo.IsProportionLocked())
                    {
                    rowInfo.HeightProportion(rowInfo.GetHeightProportion() * shrinkScale);
                    }
                }
            page->GetRowInfo(rowCount).HeightProportion(
                safe_divide<double>(unlockedHeight, unlockedRows + 1));
            UpdateCanvas(page);
            return;
            }
        page->SetFixedObjectsGridSize(rowCount, newColCount);
        }
    else if (newRowCount != rowCount)
        {
        return;
        }
    for (size_t row = 0; row < rowCount; ++row)
        {
        page->GetRowInfo(row) = rowsInfo[row];
        }
    UpdateCanvas(page);
    }

//-------------------------------------------
void WisteriaView::CopyAnalysisResultsToPage()
    {
    const auto* analysisWindow = GetSelectedAnalysisWindow();
    if (analysisWindow == nullptr)
        {
        return;
        }
    const auto index = m_reportBuilder.FindAnalysis(analysisWindow->GetGuid());
    if (!index.has_value())
        {
        return;
        }
    const auto& analysis = *m_reportBuilder.GetAnalyses()[index.value()];
    const size_t tableIndex = analysisWindow->GetCurrentTableIndex();
    if (tableIndex >= analysis.GetResults().size() ||
        analysis.GetResults()[tableIndex].m_data == nullptr)
        {
        wxMessageBox(_(L"This analysis has no results to copy."), _(L"Copy to Page"),
                     wxOK | wxICON_INFORMATION, m_frame);
        return;
        }
    // the table finds the results by name, the same way that it finds a dataset,
    // so it stays connected to the analysis
    auto tableNode = wxSimpleJSON::Create(wxSimpleJSON::JSONType::IS_OBJECT, true);
    tableNode->Add(L"type", wxString{ L"table" });
    tableNode->Add(L"dataset",
                   Wisteria::ReportBuilder::GetAnalysisResultName(analysis, tableIndex));
    // show all the columns, rather than a fixed list of them,
    // so that the table still loads after the analysis's columns change
    tableNode->Add(L"variables", wxString{ L"{{Everything()}}" });
    const wxString tableJson{ tableNode->Print(false) };

    if (auto* page = SelectPageToCopyTo(); page != nullptr)
        {
        PlaceItemOnPage(page, _(L"Copy to Page"),
                        [this, &tableJson, page]() { PasteGraphJson(tableJson, page); });
        }
    }

//-------------------------------------------
void WisteriaView::OnCopyToPage([[maybe_unused]] wxCommandEvent& event)
    {
    const UndoScope undo{ this, _(L"Copy to Page") };
    if (GetSelectedAnalysisWindow() != nullptr)
        {
        CopyAnalysisResultsToPage();
        return;
        }

    auto* graphCanvas = GetActiveCanvas();
    const auto* doc = dynamic_cast<WisteriaDoc*>(GetDocument());
    if (!IsGraphsSectionCanvas(graphCanvas) || doc == nullptr)
        {
        return;
        }
    if (m_pages.empty())
        {
        wxMessageBox(_(L"Please add a page to copy the graph to."), _(L"Copy to Page"),
                     wxOK | wxICON_INFORMATION, m_frame);
        return;
        }

    // the graph is the one item on the canvas that isn't its legend
    std::shared_ptr<Wisteria::GraphItems::GraphItemBase> graphItem;
    const auto [rowCount, colCount] = graphCanvas->GetFixedObjectsGridSize();
    for (size_t row = 0; row < rowCount && graphItem == nullptr; ++row)
        {
        for (size_t col = 0; col < colCount && graphItem == nullptr; ++col)
            {
            auto item = graphCanvas->GetFixedObject(row, col);
            if (item != nullptr && !IsLegendItem(item.get()))
                {
                graphItem = item;
                }
            }
        }

    // a filtered graph is copied from the graph that it is showing
    const auto* filterableGraph =
        dynamic_cast<const Wisteria::Graphs::FilterableGraph*>(graphItem.get());
    const Wisteria::Graphs::Graph2D* graph =
        (filterableGraph != nullptr) ?
            filterableGraph->GetActiveGraph().get() :
            dynamic_cast<const Wisteria::Graphs::Graph2D*>(graphItem.get());
    if (graph == nullptr)
        {
        return;
        }

    const auto graphJson = doc->SerializeGraphToJson(graph, graphCanvas);
    if (graphJson.empty())
        {
        wxMessageBox(_(L"This graph could not be copied."), _(L"Copy to Page"),
                     wxOK | wxICON_INFORMATION, m_frame);
        return;
        }

    auto* page = SelectPageToCopyTo();
    if (page == nullptr)
        {
        return;
        }

    if (filterableGraph == nullptr)
        {
        PlaceItemOnPage(page, _(L"Copy to Page"),
                        [this, &graphJson, page]() { PasteGraphJson(graphJson, page); });
        return;
        }

    // keep the filter's column and unfiltered label as they were written (e.g., with constants)
    const auto& filteredGraphs = filterableGraph->GetVariants();
    const wxString columnTemplate{ filterableGraph->GetPropertyTemplate(L"filter.column") };
    const wxString allLabelTemplate{ filterableGraph->GetPropertyTemplate(L"filter.all-label") };
    const wxString defaultValue{ filteredGraphs.at(filterableGraph->GetActiveIndex()).m_label };
    const wxString allLabel{ allLabelTemplate.empty() ? filteredGraphs.front().m_label :
                                                        allLabelTemplate };
    const wxString filterColumn{ columnTemplate.empty() ? filterableGraph->GetFilterColumn() :
                                                          columnTemplate };

    m_lastPlacedGraph.reset();
        {
        // every filter value's graph is a subset of this dataset, so it can't be changed
        const Wisteria::UI::InsertGraphDlg::ScopedDatasetLock datasetLock{
            graph->GetPropertyTemplate(L"dataset")
        };
        PlaceItemOnPage(page, _(L"Copy to Page"),
                        [this, &graphJson, page]() { PasteGraphJson(graphJson, page); });
        }
    ReplaceWithFilterableGraph(page, filterColumn, defaultValue, allLabel);
    }

//-------------------------------------------
void WisteriaView::OnPrintAll([[maybe_unused]] wxCommandEvent& event) { PrintAllPages(true, 1); }

//-------------------------------------------
void WisteriaView::OnBackstagePrint(wxCommandEvent& event)
    {
    PrintAllPages(false, std::max(1, event.GetInt()));
    }

//-------------------------------------------
void WisteriaView::ApplyPrinterHeadersFooters(const Wisteria::ReportBuilder& builder,
                                              const std::vector<Wisteria::Canvas*>& pages)
    {
    for (auto* page : pages)
        {
        if (page != nullptr)
            {
            page->SetLeftPrinterHeader(builder.GetLeftPrinterHeader());
            page->SetCenterPrinterHeader(builder.GetCenterPrinterHeader());
            page->SetRightPrinterHeader(builder.GetRightPrinterHeader());
            page->SetLeftPrinterFooter(builder.GetLeftPrinterFooter());
            page->SetCenterPrinterFooter(builder.GetCenterPrinterFooter());
            page->SetRightPrinterFooter(builder.GetRightPrinterFooter());
            }
        }
    }

//-------------------------------------------
void WisteriaView::PrintAllPages(const bool prompt, const int copies)
    {
    if (m_pages.empty())
        {
        return;
        }

    ApplyPrinterHeadersFooters(GetReportBuilder(), m_pages);

    auto printOut = std::make_unique<Wisteria::ReportPrintout>(
        m_pages, GetReportBuilder().GetName().empty() ? m_pages.front()->GetLabel() :
                                                        GetReportBuilder().GetName());

    auto& settings = wxGetApp().GetAppSettings();
    wxPrintData printData = m_pages.front()->GetPrinterSettings();
    settings->ApplyPrintSettings(printData);
    if (!prompt)
        {
        // printing from the backstage, which can override these for the print job
        printData.SetOrientation(wxGetApp().GetPrintJobOrientation());
        printData.SetPaperId(wxGetApp().GetPrintJobPaperId());
        }
    printData.SetNoCopies(copies);

#if defined(__WXMSW__) || defined(__WXOSX__)
    wxPrinterDC dc(printData);
#else
    wxPostScriptDC dc(printData);
#endif
    printOut->SetUp(dc);

    wxPrinter printer;
    wxPrintDialogData dialogData;
    dialogData.SetPrintData(printData);
    dialogData.SetAllPages(true);
    dialogData.SetFromPage(1);
    dialogData.SetToPage(static_cast<int>(m_pages.size()));

    // Explicitly set print dialog data
    printer.GetPrintDialogData() = dialogData;

    if (!printer.Print(m_frame, printOut.get(), prompt))
        {
        if (wxPrinter::GetLastError() == wxPRINTER_ERROR)
            {
            wxMessageBox(_(L"An error occurred while printing.\n"
                           "Your default printer may not be set correctly."),
                         _(L"Print"), wxOK | wxICON_WARNING);
            }
        }
    }

//-------------------------------------------
bool WisteriaView::SelectPagesToExport(const Wisteria::ReportBuilder::ExportFormat format,
                                       const wxString& caption)
    {
    wxArrayString pageLabels;
    std::vector<wxString> pageGuids;
    pageGuids.reserve(m_pages.size());
    for (size_t pageNum = 0; pageNum < m_pages.size(); ++pageNum)
        {
        const auto* page = m_pages[pageNum];
        const wxString label = (page != nullptr && !page->GetLabel().empty()) ?
                                   page->GetLabel() :
                                   wxString::Format(_(L"Page %zu"), pageNum + 1);
        pageLabels.Add(label);
        pageGuids.push_back(page != nullptr ? page->GetGuid() : wxString{});
        }

    auto previousExcluded = GetReportBuilder().GetExcludedPageGuids(format);

    // nothing to choose from with a single page, so just export it
    if (m_pages.size() == 1)
        {
        if (!previousExcluded.empty())
            {
            previousExcluded.clear();
            GetReportBuilder().SetExcludedPageGuids(format, std::move(previousExcluded));
            GetDocument()->Modify(true);
            }
        return true;
        }

    Wisteria::UI::PageSelectionDlg pagesDlg(m_frame, caption, pageLabels, pageGuids,
                                            previousExcluded);
    SetDialogHelpTopic(pagesDlg, L"online/dialogs/exporting.html");
    if (pagesDlg.ShowModal() != wxID_OK)
        {
        return false;
        }

    auto newExcluded = pagesDlg.GetExcludedGuids();
    if (newExcluded != previousExcluded)
        {
        GetReportBuilder().SetExcludedPageGuids(format, std::move(newExcluded));
        GetDocument()->Modify(true);
        }
    return true;
    }

//-------------------------------------------
void WisteriaView::OnSvgExport([[maybe_unused]] wxCommandEvent& event)
    {
    const UndoScope undo{ this, _(L"Change SVG Export Options") };
    if (m_pages.empty())
        {
        return;
        }

    if (!SelectPagesToExport(Wisteria::ReportBuilder::ExportFormat::Svg, _(L"Export to SVG")))
        {
        return;
        }

    Wisteria::SVGReportOptions& savedOptions = GetReportBuilder().GetSvgExportOptions();

    const wxString dashboardFolder{ wxGetApp().FindResourceDirectory(_DT(L"res/dashboard")) };
    const wxString themesFolder{ dashboardFolder.empty() ?
                                     wxString{} :
                                     dashboardFolder + wxFileName::GetPathSeparator() + L"themes" };

    wxPrintData printData;
    printData.SetOrientation(savedOptions.m_paperOrientation);
    printData.SetPaperId(savedOptions.m_paperId);

    // use the saved page size if valid, fall back to export's paper size
    const wxSize defaultPageSize = (savedOptions.m_pageSize != wxDefaultSize) ?
                                       savedOptions.m_pageSize :
                                       Wisteria::SVGReportPrintout::GetPaperSizeDIPs(
                                           savedOptions.m_paperId, savedOptions.m_paperOrientation);

    Wisteria::UI::SvgExportDlg sizeDlg(m_frame, defaultPageSize, printData,
                                       FindThemeNames(themesFolder), &savedOptions);
    SetDialogHelpTopic(sizeDlg, L"online/dialogs/exporting.html");
    if (sizeDlg.ShowModal() != wxID_OK)
        {
        return;
        }

    // persist all choices back to project.
    // page size only applies in manual mode, so ignore it under global print settings
    const wxSize newPageSize = sizeDlg.GetPageSize();
    const bool newUseGlobal = sizeDlg.UseGlobalPrintSettings();
    const auto& dlgPrintData = sizeDlg.GetPrintData();
    const bool pageSizeChanged = !newUseGlobal && (savedOptions.m_pageSize != newPageSize);
    const bool changed =
        pageSizeChanged || (savedOptions.m_useGlobalPrintSettings != newUseGlobal) ||
        (savedOptions.m_paperId != dlgPrintData.GetPaperId()) ||
        (savedOptions.m_paperOrientation != dlgPrintData.GetOrientation()) ||
        (savedOptions.m_includeTransitions != sizeDlg.IncludeTransitions()) ||
        (savedOptions.m_includeHighlighting != sizeDlg.IncludeHighlighting()) ||
        (savedOptions.m_includeLayoutOptions != sizeDlg.IncludeLayoutOptions()) ||
        (savedOptions.m_includeDarkModeToggle != sizeDlg.IncludeDarkModeToggle()) ||
        (savedOptions.m_includeSlideshow != sizeDlg.IncludeSlideshow()) ||
        (savedOptions.m_includePageShadow != sizeDlg.IncludePageShadow()) ||
        (savedOptions.m_includeLayerControls != sizeDlg.IncludeLayerControls()) ||
        (savedOptions.m_theme != sizeDlg.GetTheme()) ||
        (savedOptions.m_layout != sizeDlg.GetLayout());
    if (!newUseGlobal)
        {
        savedOptions.m_pageSize = newPageSize;
        }
    savedOptions.m_useGlobalPrintSettings = newUseGlobal;
    savedOptions.m_paperId = dlgPrintData.GetPaperId();
    savedOptions.m_paperOrientation = dlgPrintData.GetOrientation();
    savedOptions.m_includeTransitions = sizeDlg.IncludeTransitions();
    savedOptions.m_includeHighlighting = sizeDlg.IncludeHighlighting();
    savedOptions.m_includeLayoutOptions = sizeDlg.IncludeLayoutOptions();
    savedOptions.m_includeDarkModeToggle = sizeDlg.IncludeDarkModeToggle();
    savedOptions.m_includeSlideshow = sizeDlg.IncludeSlideshow();
    savedOptions.m_includePageShadow = sizeDlg.IncludePageShadow();
    savedOptions.m_includeLayerControls = sizeDlg.IncludeLayerControls();
    savedOptions.m_theme = sizeDlg.GetTheme();
    savedOptions.m_layout = sizeDlg.GetLayout();
    if (changed)
        {
        GetDocument()->Modify(true);
        }

    wxFileDialog fileDlg(m_frame, _(L"Export to SVG"), wxString{},
                         GetDocument()->GetUserReadableName(), _(L"SVG files (*.svg)|*.svg"),
                         wxFD_SAVE | wxFD_OVERWRITE_PROMPT);
    if (fileDlg.ShowModal() != wxID_OK)
        {
        return;
        }

    ExportSvg(GetReportBuilder(), m_pages, fileDlg.GetPath());
    }

//-------------------------------------------
void WisteriaView::ExportSvg(const Wisteria::ReportBuilder& builder,
                             const std::vector<Wisteria::Canvas*>& pages, const wxString& filePath)
    {
    const auto& savedOptions = builder.GetSvgExportOptions();
    const auto exportPages{ Wisteria::ReportExportPage::ToCanvases(
        builder.GetPagesForExport(Wisteria::ReportBuilder::ExportFormat::Svg,
                                  Wisteria::ReportExportPage::FromCanvases(pages))) };

    const wxString dashboardFolder{ wxGetApp().FindResourceDirectory(_DT(L"res/dashboard")) };
    const wxString themesFolder{ dashboardFolder.empty() ?
                                     wxString{} :
                                     dashboardFolder + wxFileName::GetPathSeparator() + L"themes" };

    // RAII creates the report, maybe_unused is to silence clang-tidy false positive
    [[maybe_unused]]
    Wisteria::SVGReportPrintout svgReport(
        exportPages,
        Wisteria::SVGReportOptions(filePath)
            .PageSize(savedOptions.m_pageSize)
            .UseGlobalPrintSettings(savedOptions.m_useGlobalPrintSettings)
            .PaperId(savedOptions.m_paperId)
            .PaperOrientation(savedOptions.m_paperOrientation)
            .Transitions(savedOptions.m_includeTransitions)
            .PageShadow(savedOptions.m_includePageShadow)
            .Highlighting(savedOptions.m_includeHighlighting)
            .LayoutOptions(savedOptions.m_includeLayoutOptions)
            .DarkModeToggle(savedOptions.m_includeDarkModeToggle)
            .Slideshow(savedOptions.m_includeSlideshow)
            .LayerControls(savedOptions.m_includeLayerControls)
            .Layout(savedOptions.m_layout)
            .Theme(savedOptions.m_theme)
            .ThemeColor(GetThemeAccentColor(ReadTextFile(
                themesFolder + wxFileName::GetPathSeparator() + savedOptions.m_theme + L".css"))));
    }

//-------------------------------------------
void WisteriaView::OnHtmlExport([[maybe_unused]] wxCommandEvent& event)
    {
    const UndoScope undo{ this, _(L"Change HTML Export Options") };
    if (m_pages.empty())
        {
        return;
        }

    if (!SelectPagesToExport(Wisteria::ReportBuilder::ExportFormat::Html, _(L"Export to HTML")))
        {
        return;
        }

    const wxString dashboardFolder{ wxGetApp().FindResourceDirectory(_DT(L"res/dashboard")) };
    const wxString themesFolder{ dashboardFolder + wxFileName::GetPathSeparator() + L"themes" };

    const wxString coreCss{ dashboardFolder.empty() ?
                                wxString{} :
                                ReadTextFile(dashboardFolder + wxFileName::GetPathSeparator() +
                                             L"dashboard.css") };
    if (coreCss.empty())
        {
        wxMessageBox(_(L"Unable to find the dashboard stylesheet (dashboard.css)."),
                     _(L"Export Error"), wxOK | wxICON_ERROR);
        return;
        }

    const wxArrayString themes(FindThemeNames(dashboardFolder.empty() ? wxString{} : themesFolder));

    Wisteria::HtmlDashboardOptions& savedOptions = GetReportBuilder().GetHtmlExportOptions();

    Wisteria::HtmlDashboardOptions dlgOptions{ savedOptions };
    dlgOptions.Title(GetReportBuilder().GetName().empty() ? GetDocument()->GetUserReadableName() :
                                                            GetReportBuilder().GetName());
    dlgOptions.Author(GetReportBuilder().GetAuthor());
    dlgOptions.Subject(GetReportBuilder().GetSubject());
    dlgOptions.Keywords(GetReportBuilder().GetKeywords());
    const wxString initialTheme{ savedOptions.m_theme.empty() ? wxString{ L"default" } :
                                                                savedOptions.m_theme };
    Wisteria::UI::HtmlDashboardDlg optionsDlg(
        m_frame, themes, dlgOptions, initialTheme,
        Wisteria::HtmlDashboardPrintout::GetFilterDefaults(
            Wisteria::ReportExportPage::ToCanvases(GetReportBuilder().GetPagesForExport(
                Wisteria::ReportBuilder::ExportFormat::Html,
                Wisteria::ReportExportPage::FromCanvases(m_pages)))));
    SetDialogHelpTopic(optionsDlg, L"online/dialogs/exporting.html");
    if (optionsDlg.ShowModal() != wxID_OK)
        {
        return;
        }

    const bool docInfoChanged = (GetReportBuilder().GetName() != optionsDlg.GetDashboardTitle() ||
                                 GetReportBuilder().GetSubject() != optionsDlg.GetSubject() ||
                                 GetReportBuilder().GetAuthor() != optionsDlg.GetAuthor() ||
                                 GetReportBuilder().GetKeywords() != optionsDlg.GetKeywords());
    if (docInfoChanged)
        {
        GetReportBuilder().SetName(optionsDlg.GetDashboardTitle());
        GetReportBuilder().SetSubject(optionsDlg.GetSubject());
        GetReportBuilder().SetAuthor(optionsDlg.GetAuthor());
        GetReportBuilder().SetKeywords(optionsDlg.GetKeywords());
        }

    // persist the choices to the project
    const bool changed =
        docInfoChanged || (savedOptions.m_theme != optionsDlg.GetTheme()) ||
        (savedOptions.m_logoPath != optionsDlg.GetLogoPath()) ||
        (savedOptions.m_view != optionsDlg.GetInitialView()) ||
        (savedOptions.m_colorMode != optionsDlg.GetInitialColorMode()) ||
        (savedOptions.m_includeColorModeToggle != optionsDlg.IncludeColorModeToggle()) ||
        (savedOptions.m_countUpNumbers != optionsDlg.CountUpNumbers()) ||
        (savedOptions.m_pageSize != optionsDlg.GetPageSize()) ||
        (savedOptions.m_dualOrientations != optionsDlg.DualOrientations()) ||
        (savedOptions.m_includeSave != optionsDlg.IncludeSave()) ||
        (savedOptions.m_includePrint != optionsDlg.IncludePrint()) ||
        (savedOptions.m_includeCopy != optionsDlg.IncludeCopy()) ||
        (savedOptions.m_includeGroupVisibilityToggles !=
         optionsDlg.IncludeGroupVisibilityToggles()) ||
        (savedOptions.m_rememberFilterChoices != optionsDlg.RememberFilterChoices());
    savedOptions.m_theme = optionsDlg.GetTheme();
    savedOptions.m_logoPath = optionsDlg.GetLogoPath();
    savedOptions.m_view = optionsDlg.GetInitialView();
    savedOptions.m_colorMode = optionsDlg.GetInitialColorMode();
    savedOptions.m_includeColorModeToggle = optionsDlg.IncludeColorModeToggle();
    savedOptions.m_countUpNumbers = optionsDlg.CountUpNumbers();
    savedOptions.m_pageSize = optionsDlg.GetPageSize();
    savedOptions.m_dualOrientations = optionsDlg.DualOrientations();
    savedOptions.m_includeSave = optionsDlg.IncludeSave();
    savedOptions.m_includePrint = optionsDlg.IncludePrint();
    savedOptions.m_includeCopy = optionsDlg.IncludeCopy();
    savedOptions.m_includeGroupVisibilityToggles = optionsDlg.IncludeGroupVisibilityToggles();
    savedOptions.m_rememberFilterChoices = optionsDlg.RememberFilterChoices();
    if (changed)
        {
        GetDocument()->Modify(true);
        }

    wxFileDialog fileDlg(m_frame, _(L"Export to HTML"), wxString{},
                         GetDocument()->GetUserReadableName(), _(L"HTML files (*.html)|*.html"),
                         wxFD_SAVE | wxFD_OVERWRITE_PROMPT);
    if (fileDlg.ShowModal() != wxID_OK)
        {
        return;
        }

    ExportHtml(GetReportBuilder(), m_pages, fileDlg.GetPath(), GetDocument()->GetUserReadableName(),
               optionsDlg.GetFilterOverrides());
    }

//-------------------------------------------
void WisteriaView::ExportHtml(
    const Wisteria::ReportBuilder& builder, const std::vector<Wisteria::Canvas*>& pages,
    const wxString& filePath, const wxString& fallbackTitle,
    const std::vector<Wisteria::HtmlDashboardOptions::FilterOverride>& filterOverrides)
    {
    const wxString title{ builder.GetName().empty() ? fallbackTitle : builder.GetName() };
    const auto& savedOptions = builder.GetHtmlExportOptions();
    const auto exportPages{ builder.GetPagesForExport(
        Wisteria::ReportBuilder::ExportFormat::Html,
        Wisteria::ReportExportPage::FromCanvases(pages)) };

    const wxString dashboardFolder{ wxGetApp().FindResourceDirectory(_DT(L"res/dashboard")) };
    const wxString themesFolder{ dashboardFolder + wxFileName::GetPathSeparator() + L"themes" };

    const wxString coreCss{ dashboardFolder.empty() ?
                                wxString{} :
                                ReadTextFile(dashboardFolder + wxFileName::GetPathSeparator() +
                                             L"dashboard.css") };
    if (coreCss.empty())
        {
        Wisteria::Settings::ReportError(
            _(L"Unable to find the dashboard stylesheet (dashboard.css)."), _(L"Export Error"));
        return;
        }

    const wxString themeCss{ ReadTextFile(themesFolder + wxFileName::GetPathSeparator() +
                                          savedOptions.m_theme + L".css") };

    // page labels hold the raw name template, so the expanded titles are only used for the export
    std::vector<wxString> pageTitles;
    pageTitles.reserve(exportPages.size());
    for (const auto& exportPage : exportPages)
        {
        // tables use their own titles, but keep their slots so that the titles stay in order
        const auto* const canvasHolder = std::get_if<Wisteria::Canvas*>(&exportPage.m_content);
        const auto* const page = (canvasHolder != nullptr) ? *canvasHolder : nullptr;
        pageTitles.push_back((page != nullptr && !page->GetNameTemplate().empty()) ?
                                 builder.ExpandConstants(page->GetNameTemplate()) :
                                 wxString{});
        }

    [[maybe_unused]]
    Wisteria::HtmlDashboardPrintout htmlDashboard(
        exportPages,
        Wisteria::HtmlDashboardOptions(filePath)
            .Title(builder.ExpandConstants(title))
            .Author(builder.GetAuthor())
            .Subject(builder.GetSubject())
            .Keywords(builder.GetKeywords())
            .Css(coreCss + L"\n" + themeCss)
            .Logo(savedOptions.m_logoPath)
            .InitialView(savedOptions.m_view)
            .InitialColorMode(savedOptions.m_colorMode)
            .ColorModeToggle(savedOptions.m_includeColorModeToggle)
            .CountUpNumbers(savedOptions.m_countUpNumbers)
            .PageSize(savedOptions.m_pageSize)
            .DualOrientations(savedOptions.m_dualOrientations)
            .IncludeSave(savedOptions.m_includeSave)
            .IncludePrint(savedOptions.m_includePrint)
            .IncludeCopy(savedOptions.m_includeCopy)
            .IncludeGroupVisibilityToggles(savedOptions.m_includeGroupVisibilityToggles)
            .RememberFilterChoices(savedOptions.m_rememberFilterChoices)
            .PageTitles(std::move(pageTitles))
            .FilterOverrides(filterOverrides));
    }

//-------------------------------------------
void WisteriaView::OnPdfExport([[maybe_unused]] wxCommandEvent& event)
    {
    const UndoScope undo{ this, _(L"Change PDF Export Options") };
    if (m_pages.empty())
        {
        return;
        }

    if (!SelectPagesToExport(Wisteria::ReportBuilder::ExportFormat::Pdf, _(L"Export to PDF")))
        {
        return;
        }

    Wisteria::PdfExportOptions& savedPdfOptions = GetReportBuilder().GetPdfExportOptions();
    Wisteria::PdfExportOptions options = savedPdfOptions;
    options.m_title = GetReportBuilder().GetName().empty() ? GetDocument()->GetUserReadableName() :
                                                             GetReportBuilder().GetName();
    options.m_subject = GetReportBuilder().GetSubject();
    options.m_author = GetReportBuilder().GetAuthor();
    options.m_keywords = GetReportBuilder().GetKeywords();

    wxPrintData printData;
    printData.SetPaperId(options.m_paperSize);
    printData.SetOrientation(options.m_paperOrientation);

    Wisteria::UI::PdfExportDlg pdfOptionsDlg(m_frame, printData, options);
    SetDialogHelpTopic(pdfOptionsDlg, L"online/dialogs/exporting.html");
    if (pdfOptionsDlg.ShowModal() != wxID_OK)
        {
        return;
        }
    options = pdfOptionsDlg.GetOptions();

    wxFileDialog fileDlg(m_frame, _(L"Export to PDF"), wxString{},
                         GetDocument()->GetUserReadableName(), _(L"PDF files (*.pdf)|*.pdf"),
                         wxFD_SAVE | wxFD_OVERWRITE_PROMPT);
    if (fileDlg.ShowModal() != wxID_OK)
        {
        return;
        }

    const bool docInfoChanged = (GetReportBuilder().GetName() != options.m_title ||
                                 GetReportBuilder().GetSubject() != options.m_subject ||
                                 GetReportBuilder().GetAuthor() != options.m_author ||
                                 GetReportBuilder().GetKeywords() != options.m_keywords);
    if (docInfoChanged)
        {
        GetReportBuilder().SetName(options.m_title);
        GetReportBuilder().SetSubject(options.m_subject);
        GetReportBuilder().SetAuthor(options.m_author);
        GetReportBuilder().SetKeywords(options.m_keywords);
        }

    const bool pdfPaperChanged =
        (savedPdfOptions.m_paperSize != options.m_paperSize) ||
        (savedPdfOptions.m_paperOrientation != options.m_paperOrientation) ||
        (savedPdfOptions.m_compress != options.m_compress);
    if (pdfPaperChanged)
        {
        savedPdfOptions.m_paperSize = options.m_paperSize;
        savedPdfOptions.m_paperOrientation = options.m_paperOrientation;
        savedPdfOptions.m_compress = options.m_compress;
        }

    ExportPdf(GetReportBuilder(), m_pages, fileDlg.GetPath(), GetDocument()->GetUserReadableName());

    if (docInfoChanged || pdfPaperChanged)
        {
        GetDocument()->Modify(true);
        }
    }

//-------------------------------------------
void WisteriaView::ExportPdf(const Wisteria::ReportBuilder& builder,
                             const std::vector<Wisteria::Canvas*>& pages, const wxString& filePath,
                             const wxString& fallbackTitle)
    {
    Wisteria::PdfExportOptions options{ builder.GetPdfExportOptions() };
    options.m_title = builder.GetName().empty() ? fallbackTitle : builder.GetName();
    options.m_subject = builder.GetSubject();
    options.m_author = builder.GetAuthor();
    options.m_keywords = builder.GetKeywords();

    const auto exportPages{ builder.GetPagesForExport(
        Wisteria::ReportBuilder::ExportFormat::Pdf,
        Wisteria::ReportExportPage::FromCanvases(pages)) };
    ApplyPrinterHeadersFooters(builder, Wisteria::ReportExportPage::ToCanvases(exportPages));
    Wisteria::ReportPDFExport pdfReport(exportPages, filePath, options);
    }

//-------------------------------------------
void WisteriaView::OnPptxExport([[maybe_unused]] wxCommandEvent& event)
    {
    const UndoScope undo{ this, _(L"Change PowerPoint Export Options") };
    if (m_pages.empty())
        {
        return;
        }

    if (!SelectPagesToExport(Wisteria::ReportBuilder::ExportFormat::Pptx,
                             _(L"Export to PowerPoint")))
        {
        return;
        }

    Wisteria::PowerPointExportOptions& savedOptions =
        GetReportBuilder().GetPowerPointExportOptions();
    Wisteria::PowerPointExportOptions options = savedOptions;
    options.m_title = GetReportBuilder().GetName().empty() ? GetDocument()->GetUserReadableName() :
                                                             GetReportBuilder().GetName();
    options.m_subject = GetReportBuilder().GetSubject();
    options.m_author = GetReportBuilder().GetAuthor();
    options.m_keywords = GetReportBuilder().GetKeywords();

    Wisteria::UI::PptxExportDlg pptxOptionsDlg(m_frame, options);
    SetDialogHelpTopic(pptxOptionsDlg, L"online/dialogs/exporting.html");
    if (pptxOptionsDlg.ShowModal() != wxID_OK)
        {
        return;
        }
    options = pptxOptionsDlg.GetOptions();

    wxFileDialog fileDlg(m_frame, _(L"Export to PowerPoint"), wxString{},
                         GetDocument()->GetUserReadableName(),
                         _(L"PowerPoint files (*.pptx)|*.pptx"), wxFD_SAVE | wxFD_OVERWRITE_PROMPT);
    if (fileDlg.ShowModal() != wxID_OK)
        {
        return;
        }

    const bool docInfoChanged = (GetReportBuilder().GetName() != options.m_title ||
                                 GetReportBuilder().GetSubject() != options.m_subject ||
                                 GetReportBuilder().GetAuthor() != options.m_author ||
                                 GetReportBuilder().GetKeywords() != options.m_keywords);
    if (docInfoChanged)
        {
        GetReportBuilder().SetName(options.m_title);
        GetReportBuilder().SetSubject(options.m_subject);
        GetReportBuilder().SetAuthor(options.m_author);
        GetReportBuilder().SetKeywords(options.m_keywords);
        }

    const bool pptxOptionsChanged =
        (savedOptions.m_publisher != options.m_publisher) ||
        (savedOptions.m_slideSize != options.m_slideSize) ||
        (savedOptions.m_customWidthInches != options.m_customWidthInches) ||
        (savedOptions.m_customHeightInches != options.m_customHeightInches) ||
        (savedOptions.m_transition != options.m_transition) ||
        (savedOptions.m_transitionSpeed != options.m_transitionSpeed) ||
        (savedOptions.m_advanceOnClick != options.m_advanceOnClick) ||
        (savedOptions.m_advanceAutomatically != options.m_advanceAutomatically) ||
        (savedOptions.m_advanceSeconds != options.m_advanceSeconds) ||
        (savedOptions.m_loopContinuously != options.m_loopContinuously) ||
        (savedOptions.m_includeAccessibilityNotes != options.m_includeAccessibilityNotes) ||
        (savedOptions.m_includeTitleSlide != options.m_includeTitleSlide) ||
        (savedOptions.m_titleSlideTheme != options.m_titleSlideTheme);
    if (pptxOptionsChanged)
        {
        savedOptions = options;
        }

    ExportPptx(GetReportBuilder(), m_pages, fileDlg.GetPath(),
               GetDocument()->GetUserReadableName());

    if (docInfoChanged || pptxOptionsChanged)
        {
        GetDocument()->Modify(true);
        }
    }

//-------------------------------------------
void WisteriaView::ExportPptx(const Wisteria::ReportBuilder& builder,
                              const std::vector<Wisteria::Canvas*>& pages, const wxString& filePath,
                              const wxString& fallbackTitle)
    {
    Wisteria::PowerPointExportOptions options{ builder.GetPowerPointExportOptions() };
    options.m_title = builder.GetName().empty() ? fallbackTitle : builder.GetName();
    options.m_subject = builder.GetSubject();
    options.m_author = builder.GetAuthor();
    options.m_keywords = builder.GetKeywords();

    const auto exportPages{ builder.GetPagesForExport(
        Wisteria::ReportBuilder::ExportFormat::Pptx,
        Wisteria::ReportExportPage::FromCanvases(pages)) };
    Wisteria::ReportPowerPointExport pptxReport(exportPages, filePath, options);
    }

//-------------------------------------------
void WisteriaView::OnOdpExport([[maybe_unused]] wxCommandEvent& event)
    {
    const UndoScope undo{ this, _(L"Change OpenDocument Presentation Export Options") };
    if (m_pages.empty())
        {
        return;
        }

    if (!SelectPagesToExport(Wisteria::ReportBuilder::ExportFormat::Odp,
                             _(L"Export to OpenDocument Presentation")))
        {
        return;
        }

    Wisteria::OdpExportOptions& savedOptions = GetReportBuilder().GetOdpExportOptions();
    Wisteria::OdpExportOptions options = savedOptions;
    options.m_title = GetReportBuilder().GetName().empty() ? GetDocument()->GetUserReadableName() :
                                                             GetReportBuilder().GetName();
    options.m_subject = GetReportBuilder().GetSubject();
    options.m_author = GetReportBuilder().GetAuthor();
    options.m_keywords = GetReportBuilder().GetKeywords();

    Wisteria::UI::OdpExportDlg odpOptionsDlg(m_frame, options);
    SetDialogHelpTopic(odpOptionsDlg, L"online/dialogs/exporting.html");
    if (odpOptionsDlg.ShowModal() != wxID_OK)
        {
        return;
        }
    options = odpOptionsDlg.GetOptions();

    wxFileDialog fileDlg(
        m_frame, _(L"Export to ODP"), wxString{}, GetDocument()->GetUserReadableName(),
        _(L"OpenDocument Presentation files (*.odp)|*.odp"), wxFD_SAVE | wxFD_OVERWRITE_PROMPT);
    if (fileDlg.ShowModal() != wxID_OK)
        {
        return;
        }

    const bool docInfoChanged = (GetReportBuilder().GetName() != options.m_title ||
                                 GetReportBuilder().GetSubject() != options.m_subject ||
                                 GetReportBuilder().GetAuthor() != options.m_author ||
                                 GetReportBuilder().GetKeywords() != options.m_keywords);
    if (docInfoChanged)
        {
        GetReportBuilder().SetName(options.m_title);
        GetReportBuilder().SetSubject(options.m_subject);
        GetReportBuilder().SetAuthor(options.m_author);
        GetReportBuilder().SetKeywords(options.m_keywords);
        }

    const bool odpOptionsChanged =
        (savedOptions.m_publisher != options.m_publisher) ||
        (savedOptions.m_slideSize != options.m_slideSize) ||
        (savedOptions.m_customWidthInches != options.m_customWidthInches) ||
        (savedOptions.m_customHeightInches != options.m_customHeightInches) ||
        (savedOptions.m_transition != options.m_transition) ||
        (savedOptions.m_transitionSpeed != options.m_transitionSpeed) ||
        (savedOptions.m_advanceAutomatically != options.m_advanceAutomatically) ||
        (savedOptions.m_advanceSeconds != options.m_advanceSeconds) ||
        (savedOptions.m_includeAccessibilityNotes != options.m_includeAccessibilityNotes) ||
        (savedOptions.m_includeTitleSlide != options.m_includeTitleSlide) ||
        (savedOptions.m_titleSlideTheme != options.m_titleSlideTheme);
    if (odpOptionsChanged)
        {
        savedOptions = options;
        }

    ExportOdp(GetReportBuilder(), m_pages, fileDlg.GetPath(), GetDocument()->GetUserReadableName());

    if (docInfoChanged || odpOptionsChanged)
        {
        GetDocument()->Modify(true);
        }
    }

//-------------------------------------------
void WisteriaView::ExportOdp(const Wisteria::ReportBuilder& builder,
                             const std::vector<Wisteria::Canvas*>& pages, const wxString& filePath,
                             const wxString& fallbackTitle)
    {
    Wisteria::OdpExportOptions options{ builder.GetOdpExportOptions() };
    options.m_title = builder.GetName().empty() ? fallbackTitle : builder.GetName();
    options.m_subject = builder.GetSubject();
    options.m_author = builder.GetAuthor();
    options.m_keywords = builder.GetKeywords();

    const auto exportPages{ builder.GetPagesForExport(
        Wisteria::ReportBuilder::ExportFormat::Odp,
        Wisteria::ReportExportPage::FromCanvases(pages)) };
    Wisteria::ReportOdpExport odpReport(exportPages, filePath, options);
    }

//-------------------------------------------
void WisteriaView::OnProjectSettings([[maybe_unused]] wxCommandEvent& event)
    {
    const UndoScope undo{ this, _(L"Project Settings") };
    Wisteria::UI::ProjectSettingsDlg dlg(m_frame);
    SetDialogHelpTopic(dlg, L"online/dialogs/project-settings.html");
    dlg.LoadFromProject(GetReportBuilder());
    if (dlg.ShowModal() != wxID_OK)
        {
        return;
        }

    GetReportBuilder().SetName(dlg.GetProjectName());
    GetReportBuilder().SetSubject(dlg.GetSubject());
    GetReportBuilder().SetAuthor(dlg.GetAuthor());
    GetReportBuilder().SetKeywords(dlg.GetKeywords());
    GetReportBuilder().SetWatermarkLabel(dlg.GetWatermarkLabel());
    GetReportBuilder().SetWatermarkColor(dlg.GetWatermarkColor());
    GetReportBuilder().SetPrinterHeaders(dlg.GetLeftPrinterHeader(), dlg.GetCenterPrinterHeader(),
                                         dlg.GetRightPrinterHeader());
    GetReportBuilder().SetPrinterFooters(dlg.GetLeftPrinterFooter(), dlg.GetCenterPrinterFooter(),
                                         dlg.GetRightPrinterFooter());

    // this also starts/stops the polling timer and syncs the toolbar button
    SetAutoRefresh(dlg.IsAutoRefresh(), true);

    // apply the new watermark to all pages and graphs
    const Wisteria::Canvas::Watermark newWatermark{ dlg.GetWatermarkLabel(),
                                                    dlg.GetWatermarkColor() };
    for (auto* page : m_pages)
        {
        if (page != nullptr)
            {
            page->SetWatermark(newWatermark);
            page->Refresh();
            }
        }
    for (auto* graphCanvas : m_graphs)
        {
        if (graphCanvas != nullptr)
            {
            graphCanvas->SetWatermark(newWatermark);
            graphCanvas->Refresh();
            }
        }

    GetDocument()->Modify(true);
    }

//-------------------------------------------
void WisteriaView::ApplyColumnHeaderIcons(const wxGrid* grid, Wisteria::UI::DatasetGridTable* table)
    {
    const auto iconSize = wxSize{ grid->FromDIP(16), grid->FromDIP(16) };

    auto* attrProvider = new Wisteria::UI::DatasetGridAttrProvider();
    for (int col = 0; col < table->GetNumberCols(); ++col)
        {
        wxString svgName;
        switch (table->GetColumnType(col))
            {
        case Wisteria::UI::DatasetGridColumnType::Id:
            [[fallthrough]];
        case Wisteria::UI::DatasetGridColumnType::Categorical:
            svgName = L"images/categorical.svg";
            break;
        case Wisteria::UI::DatasetGridColumnType::Date:
            svgName = L"images/date.svg";
            break;
        case Wisteria::UI::DatasetGridColumnType::Continuous:
            svgName = L"images/scale.svg";
            break;
            }
        const auto bmpBundle = wxGetApp().GetResourceManager().GetSVG(svgName);
        if (bmpBundle.IsOk())
            {
            attrProvider->SetColumnHeaderRenderer(
                col, Wisteria::UI::DatasetColumnHeaderRenderer(bmpBundle.GetBitmap(iconSize)));
            }
        }
    table->SetAttrProvider(attrProvider);
    }

//-------------------------------------------
void WisteriaView::AdjustGridColumnsForIcons(wxGrid* grid)
    {
    const int iconOffset = grid->FromDIP(24);
    int maxColWidth = grid->GetClientSize().GetWidth() / 4;
    if (maxColWidth <= 0)
        {
        maxColWidth = grid->GetParent()->GetClientSize().GetWidth() / 4;
        }
    for (int col = 0; col < grid->GetNumberCols(); ++col)
        {
        int newWidth = grid->GetColSize(col) + iconOffset;
        if (maxColWidth > 0)
            {
            newWidth = std::min(newWidth, maxColWidth);
            }
        grid->SetColSize(col, newWidth);
        }
    }

//-------------------------------------------
void WisteriaView::CreateDatasetWindow(const std::shared_ptr<Wisteria::Data::Dataset>& dataset,
                                       const wxWindowID windowId,
                                       const Wisteria::Data::Dataset::ColumnPreviewInfo& columnInfo,
                                       const std::vector<std::wstring>& mdCodes)
    {
    auto* notebook =
        new wxNotebook(m_workArea, windowId, wxDefaultPosition, wxDefaultSize, wxNB_BOTTOM);

    // data view
    auto* table = columnInfo.empty() ? new Wisteria::UI::DatasetGridTable(dataset) :
                                       new Wisteria::UI::DatasetGridTable(dataset, columnInfo);

    // apply currency symbols to the continuous columns
    size_t contIdx{ 0 };
    for (const auto& col : columnInfo)
        {
        if (col.m_type == Wisteria::Data::Dataset::ColumnImportType::Numeric)
            {
            if (!col.m_currencySymbol.empty())
                {
                table->SetCurrencySymbol(contIdx, col.m_currencySymbol);
                }
            ++contIdx;
            }
        }

    auto* grid = new wxGrid{ notebook, wxID_ANY };
    grid->SetDoubleBuffered(true);
    grid->GetGridWindow()->SetDoubleBuffered(true);
    grid->SetTable(table, true);
    grid->SetDefaultCellFitMode(wxGridFitMode::Ellipsize());
    grid->EnableEditing(false);
    ApplyColumnHeaderIcons(grid, table);
    notebook->AddPage(grid, _(L"Data View"), true);

    // variable view
    auto* varTable =
        new Wisteria::UI::VariableViewGridTable{ dataset, *table, columnInfo, mdCodes };
    auto* varGrid = new wxGrid(notebook, wxID_ANY);
    varGrid->SetDoubleBuffered(true);
    varGrid->GetGridWindow()->SetDoubleBuffered(true);
    varGrid->SetTable(varTable, true);
    varGrid->SetDefaultCellFitMode(wxGridFitMode::Ellipsize());
    varGrid->EnableEditing(false);
        // icons for the measurement levels
        {
        using MeasurementLevel = Wisteria::UI::VariableViewGridTable::MeasurementLevel;
        const auto iconSize = wxSize{ varGrid->FromDIP(16), varGrid->FromDIP(16) };
        const auto nominalBmp =
            wxGetApp().GetResourceManager().GetSVG(L"images/categorical.svg").GetBitmap(iconSize);
        const auto scaleBmp =
            wxGetApp().GetResourceManager().GetSVG(L"images/scale.svg").GetBitmap(iconSize);
        const int measureCol{ static_cast<int>(
            Wisteria::UI::VariableViewGridTable::VariableViewColumn::Measure) };
        for (int row = 0; row < varTable->GetNumberRows(); ++row)
            {
            varGrid->SetCellRenderer(
                row, measureCol,
                new Wisteria::UI::IconTextCellRenderer(
                    (varTable->GetMeasurementLevel(row) == MeasurementLevel::Scale) ? scaleBmp :
                                                                                      nominalBmp));
            }
        }
    notebook->AddPage(varGrid, _(L"Variable View"));

    m_workArea->GetSizer()->Add(notebook, wxSizerFlags{ 1 }.Expand());
    m_workArea->Layout();
    grid->AutoSizeColumns(false);
    AdjustGridColumnsForIcons(grid);
    varGrid->AutoSizeColumns(false);
    // keep long value-label lists from making the grid overly wide
    const int maxColWidth{ varGrid->FromDIP(300) };
    for (int col = 0; col < varGrid->GetNumberCols(); ++col)
        {
        varGrid->SetColSize(col, std::min(varGrid->GetColSize(col), maxColWidth));
        }
    notebook->Hide();
    m_workWindows.AddWindow(notebook);
    }

//-------------------------------------------
void WisteriaView::OnInsertPage([[maybe_unused]] wxCommandEvent& event)
    {
    const UndoScope undo{ this, _(L"Insert Page") };
    wxArrayString pageNames;
    for (size_t i = FIRST_PAGE_FOLDER_INDEX; i < m_sideBar->GetFolderCount(); ++i)
        {
        pageNames.Add(m_sideBar->GetFolderText(i));
        }

    Wisteria::UI::InsertPageDlg dlg(nullptr, pageNames, &m_reportBuilder,
                                    dynamic_cast<WisteriaDoc*>(GetDocument()), m_frame);
    SetDialogHelpTopic(dlg, L"online/dialogs/objects.html");
    if (dlg.ShowModal() != wxID_OK)
        {
        return;
        }

    std::optional<size_t> insertIndex;
    if (dlg.GetRelativePageIndex() != wxNOT_FOUND)
        {
        insertIndex = (dlg.GetInsertPosition() == 0) ?
                          static_cast<size_t>(dlg.GetRelativePageIndex()) :
                          static_cast<size_t>(dlg.GetRelativePageIndex() + 1);
        }

    auto* newCanvas =
        AddPageToProject(dlg.GetRows(), dlg.GetColumns(), dlg.GetPageName(), insertIndex);
    if (newCanvas != nullptr)
        {
        dlg.ApplyGridEdits(newCanvas);
        SyncAddedFilters(*newCanvas, {});
        newCanvas->SetLayer(dlg.GetLayer());
        newCanvas->SetWatermark(
            Wisteria::Canvas::Watermark{ dlg.GetWatermarkLabel(), dlg.GetWatermarkColor() });
        newCanvas->SetBackgroundColor(dlg.GetPageBackgroundColor());
        newCanvas->SetPageBackgroundStyle(dlg.GetPageBackgroundStyle());
        newCanvas->ResetsPageNumbering(dlg.GetResetPageNumbering());
        const auto bgImgPath = dlg.GetBackgroundImagePath();
        if (!bgImgPath.empty())
            {
            const auto bmp = Wisteria::GraphItems::Image::LoadFile(bgImgPath);
            if (bmp.IsOk())
                {
                newCanvas->SetBackgroundImagePath(bgImgPath);
                newCanvas->SetBackgroundImage(
                    wxBitmapBundle{ wxBitmap{ bmp } },
                    static_cast<uint8_t>(dlg.GetBackgroundImageOpacity()));
                }
            }
        // the rows were sized while the page was empty, so size them to the placed items
        UpdateCanvas(newCanvas);
        }
    }

//-------------------------------------------
void WisteriaView::OnEditPage([[maybe_unused]] wxCommandEvent& event)
    {
    const UndoScope undo{ this, _(L"Edit Page") };
    auto* canvas = GetActivePage();
    if (canvas == nullptr)
        {
        return;
        }

    Wisteria::UI::InsertPageDlg dlg(canvas, wxArrayString{}, &m_reportBuilder,
                                    dynamic_cast<WisteriaDoc*>(GetDocument()), m_frame, wxID_ANY,
                                    _(L"Edit Page"), wxDefaultPosition, wxDefaultSize,
                                    wxDEFAULT_DIALOG_STYLE | wxCLIP_CHILDREN | wxRESIZE_BORDER,
                                    Wisteria::UI::InsertPageDlg::EditMode::Edit);
    SetDialogHelpTopic(dlg, L"online/dialogs/objects.html");
    if (m_sideBar->GetSelectedFolder())
        {
        dlg.SetPageName(m_sideBar->GetFolderText(m_sideBar->GetSelectedFolder().value()));
        }
    if (dlg.ShowModal() != wxID_OK)
        {
        return;
        }

    canvas->SetLayer(dlg.GetLayer());
    const auto previousFilterableGraphs = canvas->GetFilterableGraphs();
    const auto previousAxisChildren = GetCommonAxisChildren(canvas);
    canvas->SetFixedObjectsGridSize(dlg.GetRows(), dlg.GetColumns());
    dlg.ApplyGridEdits(canvas);
    ReleaseCommonAxisChildren(canvas, previousAxisChildren);
    SyncAddedFilters(*canvas, previousFilterableGraphs);
    canvas->FitToPageWhenPrinting(true);
    canvas->SetSizeFromPaperSize();
    canvas->MaintainAspectRatio(true);
    canvas->SetWatermark(
        Wisteria::Canvas::Watermark{ dlg.GetWatermarkLabel(), dlg.GetWatermarkColor() });
    canvas->SetBackgroundColor(dlg.GetPageBackgroundColor());
    canvas->SetPageBackgroundStyle(dlg.GetPageBackgroundStyle());
    canvas->ResetsPageNumbering(dlg.GetResetPageNumbering());
    const auto bgImgPath = dlg.GetBackgroundImagePath();
    if (!bgImgPath.empty())
        {
        const auto bmp = Wisteria::GraphItems::Image::LoadFile(bgImgPath);
        if (bmp.IsOk())
            {
            canvas->SetBackgroundImagePath(bgImgPath);
            canvas->SetBackgroundImage(wxBitmapBundle{ wxBitmap{ bmp } },
                                       static_cast<uint8_t>(dlg.GetBackgroundImageOpacity()));
            }
        }
    else
        {
        canvas->SetBackgroundImagePath(wxString{});
        canvas->SetBackgroundImage(wxBitmapBundle{});
        }
    UpdateCanvas(canvas);

    // update the sidebar label for this page
    const auto selectedFolder = m_sideBar->GetSelectedFolder();
    if (selectedFolder.has_value())
        {
        const wxString displayName = !dlg.GetPageName().empty() ?
                                         dlg.GetPageName() :
                                         m_sideBar->GetFolderText(selectedFolder.value());
        m_sideBar->SetFolderText(selectedFolder.value(), displayName);
        canvas->SetLabel(displayName);
        canvas->SetNameTemplate(displayName);

        // adjust the splitter sash to match the sidebar's new min width
        const auto minWidth = m_sideBar->GetMinSize().GetWidth();
        m_splitter->SetSashPosition(minWidth);
        }

    GetDocument()->Modify(true);
    }

//-------------------------------------------
void WisteriaView::OnDeletePage([[maybe_unused]] wxCommandEvent& event)
    {
    const UndoScope undo{ this, _(L"Delete Page") };
    auto* canvas = GetActivePage();
    if (canvas == nullptr)
        {
        wxFAIL_MSG(L"No active canvas when deleting page?!");
        return;
        }

    const auto selectedFolder = m_sideBar->GetSelectedFolder();
    if (!selectedFolder)
        {
        wxFAIL_MSG(L"Sidebar folder not found when deleting page?!");
        return;
        }

    if (wxMessageBox(_(L"Are you sure you want to delete the selected page?"), _(L"Delete Page"),
                     wxYES_NO | wxICON_QUESTION, m_frame) != wxYES)
        {
        return;
        }

    wxWindowUpdateLocker wl{ m_frame };

    m_sideBar->SelectFolder(0, false, false, false);
    m_sideBar->DeleteFolder(selectedFolder.value());
    // show the page that took its place (or the one before it),
    // or the first graph, or the data section
    if (m_sideBar->GetFolderCount() > FIRST_PAGE_FOLDER_INDEX)
        {
        m_sideBar->SelectFolder(std::min(selectedFolder.value(), m_sideBar->GetFolderCount() - 1));
        }
    else if (!m_graphs.empty())
        {
        m_sideBar->SelectSubItemById(m_graphsFolderId, m_graphs.front()->GetId());
        }
    else
        {
        m_sideBar->SelectFolder(0);
        }

    RemovePageFromProject(canvas);

    GetDocument()->Modify(true);
    }

//-------------------------------------------
void WisteriaView::RemovePageFromProject(Wisteria::Canvas* canvas)
    {
    auto foundPage = std::ranges::find(m_pages, canvas);
    if (foundPage == m_pages.end())
        {
        wxFAIL_MSG(L"Canvas not found when removing page?!");
        return;
        }
    m_pages.erase(foundPage);
    m_workWindows.RemoveWindowById(canvas->GetId());
    m_workArea->GetSizer()->Detach(canvas);
    canvas->Destroy();
    m_workArea->Layout();
    }

//-------------------------------------------
std::optional<size_t> WisteriaView::ParseDefaultPageNumber(const wxString& name)
    {
    // "Page %zu" is localizable, so don't hardcode "Page "; translators reposition
    // placeholders but leave the conversion specifier itself intact, so split the
    // (looked-up, but not yet formatted) template on the literal "%zu" to get the
    // prefix/suffix for whatever language is active.
    const wxString templateStr{ _(L"Page %zu") };
    // quneiform-suppress-begin
    const auto placeholderPos = templateStr.Find(L"%zu");
    // quneiform-suppress-end
    if (placeholderPos == wxNOT_FOUND)
        {
        return std::nullopt;
        }

    const wxString prefix = templateStr.Left(static_cast<size_t>(placeholderPos));
    const wxString suffix = templateStr.substr(static_cast<size_t>(placeholderPos) + 3);

    if (!name.starts_with(prefix) || !name.ends_with(suffix) ||
        name.length() < prefix.length() + suffix.length())
        {
        return std::nullopt;
        }

    const wxString middle =
        name.substr(prefix.length(), name.length() - prefix.length() - suffix.length());
    if (middle.empty() ||
        !std::ranges::all_of(middle, [](const auto chr)
                             { return std::iswdigit(static_cast<wchar_t>(chr)) != 0; }))
        {
        return std::nullopt;
        }

    unsigned long value{ 0 };
    if (!middle.ToULong(&value))
        {
        return std::nullopt;
        }
    return static_cast<size_t>(value);
    }

//-------------------------------------------
void WisteriaView::OnRearrangePages([[maybe_unused]] wxCommandEvent& event)
    {
    const UndoScope undo{ this, _(L"Rearrange Pages") };

    struct PageFolderInfo
        {
        wxString m_label;
        wxWindowID m_id{ wxID_ANY };
        Wisteria::Canvas* m_canvas{ nullptr };
        };

    std::vector<PageFolderInfo> currentPages;
    for (size_t i = FIRST_PAGE_FOLDER_INDEX; i < m_sideBar->GetFolderCount(); ++i)
        {
        currentPages.push_back({ m_sideBar->GetFolderText(i), m_sideBar->GetFolder(i).GetId(),
                                 m_pages[i - FIRST_PAGE_FOLDER_INDEX] });
        }

    wxArrayString pageNames;
    wxArrayInt order;
    bool hasAutoNamedPages{ false };
    for (size_t i = 0; i < currentPages.size(); ++i)
        {
        pageNames.Add(currentPages[i].m_label);
        order.Add(static_cast<int>(i));
        if (ParseDefaultPageNumber(currentPages[i].m_label).has_value())
            {
            hasAutoNamedPages = true;
            }
        }

    wxRearrangeDialog dlg(m_frame, wxString{}, _(L"Reorder Pages"), order, pageNames);

    wxCheckBox* resyncCheck{ nullptr };
    if (hasAutoNamedPages)
        {
        auto* extra = new wxPanel(&dlg);
        auto* extraSizer = new wxBoxSizer(wxVERTICAL);
        resyncCheck = new wxCheckBox(extra, wxID_ANY, _(L"Resequence page numbering"));
        resyncCheck->SetValue(true);
        extraSizer->Add(resyncCheck, wxSizerFlags{}.Border());
        extra->SetSizerAndFit(extraSizer);
        dlg.AddExtraControls(extra);
        }

    dlg.Center();
    if (dlg.ShowModal() != wxID_OK)
        {
        return;
        }

    const wxArrayInt newOrder = dlg.GetOrder();
    std::vector<size_t> keptIndices;
    std::vector<size_t> removedIndices;
    for (const auto entry : newOrder)
        {
        if (entry >= 0)
            {
            keptIndices.push_back(static_cast<size_t>(entry));
            }
        else
            {
            removedIndices.push_back(static_cast<size_t>(~entry));
            }
        }

    if (!removedIndices.empty())
        {
        const wxString msg = wxString::Format(
            wxPLURAL(L"Are you sure you want to remove %zu unchecked page from the project?",
                     L"Are you sure you want to remove %zu unchecked pages from the project?",
                     removedIndices.size()),
            removedIndices.size());
        if (wxMessageBox(msg, _(L"Remove Pages"), wxYES_NO | wxICON_QUESTION, m_frame) != wxYES)
            {
            return;
            }
        }

    wxWindowUpdateLocker winLock{ m_frame };

    auto* activeCanvas = GetActiveCanvas();

    // reset to a stable selection before folders start shifting around
    m_sideBar->SelectFolder(0, false, false, false);

    // keep removed canvases until the select below hides them
    std::vector<Wisteria::Canvas*> newPages;
    std::vector<std::pair<wxString, wxWindowID>> newFolders;
    for (size_t newPos = 0; newPos < keptIndices.size(); ++newPos)
        {
        const auto& info = currentPages[keptIndices[newPos]];
        wxString label = info.m_label;
        if (resyncCheck != nullptr && resyncCheck->GetValue() &&
            ParseDefaultPageNumber(label).has_value())
            {
            label = wxString::Format(_(L"Page %zu"), newPos + 1);
            }
        newPages.push_back(info.m_canvas);
        newFolders.emplace_back(label, info.m_id);

        if (label != info.m_label)
            {
            info.m_canvas->SetLabel(label);
            info.m_canvas->SetNameTemplate(label);
            }
        }

    m_pages = newPages;

    while (m_sideBar->GetFolderCount() > FIRST_PAGE_FOLDER_INDEX)
        {
        m_sideBar->DeleteFolder(m_sideBar->GetFolderCount() - 1);
        }
    for (const auto& [label, folderId] : newFolders)
        {
        m_sideBar->InsertItem(m_sideBar->GetFolderCount(), label, folderId, PAGE_ICON_INDEX);
        }

    // select (with event, so the matching canvas/grid is actually shown) either the page
    // that was active before the rearrange (if it's still around) or fall back to the Data section
    const auto activePos =
        (activeCanvas != nullptr) ? std::ranges::find(m_pages, activeCanvas) : m_pages.end();
    if (activePos != m_pages.end())
        {
        m_sideBar->SelectFolder(static_cast<size_t>(std::distance(m_pages.begin(), activePos)) +
                                FIRST_PAGE_FOLDER_INDEX);
        }
    else if (m_sideBar->GetFolderCount() > 0)
        {
        m_sideBar->SelectFolder(0);
        }

    // now safe to destroy removed canvases (the select above already hid them)
    for (const auto removedIdx : removedIndices)
        {
        auto* removedCanvas = currentPages[removedIdx].m_canvas;
        m_workWindows.RemoveWindowById(removedCanvas->GetId());
        m_workArea->GetSizer()->Detach(removedCanvas);
        removedCanvas->Destroy();
        }

    m_sideBar->SaveState();

    m_workArea->Layout();
    m_sideBar->Refresh();

    GetDocument()->Modify(true);
    }

//-------------------------------------------
Wisteria::Canvas* WisteriaView::AddPageToProject(const size_t rows, const size_t columns,
                                                 const wxString& name,
                                                 const std::optional<size_t> position)
    {
    const wxWindowID pageId = wxNewId();

    auto* canvas = new Wisteria::Canvas(m_workArea, pageId);
    ApplyGlobalPrintSettings(canvas);
    canvas->SetFixedObjectsGridSize(rows, columns);
    canvas->FitToPageWhenPrinting(true);
    canvas->SetSizeFromPaperSize();
    canvas->MaintainAspectRatio(true);

    canvas->Bind(wxEVT_LEFT_UP,
                 [this](wxMouseEvent& event)
                 {
                     event.Skip();
                     CallAfter([this]() { UpdateGraphButtonStates(); });
                 });
    canvas->Bind(wxEVT_KEY_UP,
                 [this](wxKeyEvent& event)
                 {
                     event.Skip();
                     CallAfter([this]() { UpdateGraphButtonStates(); });
                 });

    canvas->Hide();
    m_workArea->GetSizer()->Add(canvas, wxSizerFlags{ 1 }.Expand());
    m_workWindows.AddWindow(canvas);

    const size_t insertIndex = position.value_or(m_pages.size());
    if (insertIndex >= m_pages.size())
        {
        m_pages.push_back(canvas);
        }
    else
        {
        m_pages.insert(m_pages.begin() + insertIndex, canvas);
        }

    const wxString displayName =
        !name.empty() ? name : wxString::Format(_(L"Page %zu"), m_pages.size());
    canvas->SetLabel(displayName);

    const size_t sidebarInsertIndex =
        position.has_value() ?
            position.value() +
                FIRST_PAGE_FOLDER_INDEX : // after Data, Constants, Analysis, and Graphs
            m_sideBar->GetFolderCount();

    m_sideBar->InsertItem(sidebarInsertIndex, displayName, pageId, PAGE_ICON_INDEX);
    m_sideBar->SelectFolder(sidebarInsertIndex, true);
    m_sideBar->SaveState();

    m_workArea->Layout();
    m_sideBar->Refresh();
    UpdateDatasetButtonStates();
    UpdateGraphButtonStates();

    GetDocument()->Modify(true);
    return canvas;
    }

//-------------------------------------------
bool WisteriaView::IsPageSelected() const noexcept
    {
    return std::ranges::any_of(m_pages, [](const auto* canvas)
                               { return canvas != nullptr && canvas->IsShown(); });
    }

//-------------------------------------------
bool WisteriaView::CanCopyToPage() const
    {
    if (m_pages.empty())
        {
        return false;
        }
    if (const auto* analysisWindow = GetSelectedAnalysisWindow(); analysisWindow != nullptr)
        {
        const auto index = m_reportBuilder.FindAnalysis(analysisWindow->GetGuid());
        return index.has_value() &&
               !m_reportBuilder.GetAnalyses()[index.value()]->GetResults().empty();
        }
    return IsGraphsSectionCanvas(GetActiveCanvas());
    }

//-------------------------------------------
bool WisteriaView::IsDatasetSelected() const noexcept
    {
    return (m_sideBar->GetSelectedFolder() && m_sideBar->GetSelectedFolder().value() == 0 &&
            !m_reportBuilder.GetDatasets().empty());
    }

//-------------------------------------------
bool WisteriaView::IsImportedDatasetSelected() const
    {
    const auto datasetName = GetSelectedDatasetName();
    return datasetName.has_value() &&
           m_reportBuilder.GetDatasetImportOptions().contains(datasetName.value());
    }

//-------------------------------------------
bool WisteriaView::IsGraphSelected() const noexcept
    {
    auto* canvas = GetActiveCanvas();
    if (canvas == nullptr)
        {
        return false;
        }

    const auto [gridRows, gridCols] = canvas->GetFixedObjectsGridSize();
    std::shared_ptr<Wisteria::GraphItems::GraphItemBase> selectedItem;
    size_t selectedCount{ 0 };
    for (size_t row = 0; row < gridRows; ++row)
        {
        for (size_t col = 0; col < gridCols; ++col)
            {
            auto item = canvas->GetFixedObject(row, col);
            if (item != nullptr && (item->IsSelected() || !item->GetSelectedIds().empty()))
                {
                ++selectedCount;
                selectedItem = item;
                }
            }
        }

    return (selectedCount == 1 && selectedItem != nullptr &&
            (selectedItem->IsKindOf(wxCLASSINFO(Wisteria::Graphs::Graph2D)) ||
             selectedItem->IsKindOf(wxCLASSINFO(Wisteria::Graphs::FilterableGraph))));
    }

//-------------------------------------------
bool WisteriaView::CanGoToDatasource() const noexcept
    {
    return GetSelectedAnalysisWindow() != nullptr || IsGraphSelected();
    }

//-------------------------------------------
bool WisteriaView::IsCanvasItemSelected() const noexcept
    {
    auto* canvas = GetActiveCanvas();
    if (canvas == nullptr)
        {
        return false;
        }

    const auto [gridRows, gridCols] = canvas->GetFixedObjectsGridSize();
    size_t selectedCount{ 0 };
    for (size_t row = 0; row < gridRows; ++row)
        {
        for (size_t col = 0; col < gridCols; ++col)
            {
            auto item = canvas->GetFixedObject(row, col);
            if (item != nullptr && (item->IsSelected() || !item->GetSelectedIds().empty()))
                {
                ++selectedCount;
                }
            }
        }

    return selectedCount == 1;
    }

//-------------------------------------------
bool WisteriaView::IsPageItemSelected() const noexcept
    {
    // the active canvas is the page when one is shown
    return GetActivePage() != nullptr && IsCanvasItemSelected();
    }

//-------------------------------------------
void WisteriaView::UpdateDatasetButtonStates() const
    {
    const bool enabled = IsDatasetSelected();
    const bool fileEnabled = enabled && GetSelectedDatasetLocalFilePath().has_value();
    const bool importEnabled = enabled && IsImportedDatasetSelected();

    if (m_datasetButtonBar != nullptr)
        {
        m_datasetButtonBar->EnableButton(ID_EDIT_DATASET_FILE, fileEnabled);
        m_datasetButtonBar->EnableButton(ID_EDIT_DATASET_IMPORT, importEnabled);
        }

    if (wxMenuBar* const menuBar = (m_frame != nullptr) ? m_frame->GetMenuBar() : nullptr;
        menuBar != nullptr)
        {
        menuBar->Enable(ID_EDIT_DATASET_FILE, fileEnabled);
        menuBar->Enable(ID_EDIT_DATASET_IMPORT, importEnabled);
        }

    UpdateEditingButtonStates();
    }

//-------------------------------------------
WisteriaView::EditTarget WisteriaView::GetEditTarget() const
    {
    if (IsPageItemSelected())
        {
        return EditTarget::PageItem;
        }
    if (IsPageSelected())
        {
        return EditTarget::Page;
        }
    if (GetSelectedGraphCanvas() != nullptr)
        {
        return EditTarget::Graph;
        }
    if (GetSelectedAnalysisWindow() != nullptr)
        {
        return EditTarget::Analysis;
        }
    if (IsDatasetSelected())
        {
        return EditTarget::Dataset;
        }
    if (m_constantsGrid != nullptr && m_constantsGrid->IsShown())
        {
        return EditTarget::Constant;
        }
    return EditTarget::None;
    }

//-------------------------------------------
void WisteriaView::UpdateEditingButtonStates() const
    {
    if (m_editingButtonBar == nullptr)
        {
        return;
        }
    m_editingButtonBar->EnableButton(wxID_UNDO, CanUndo(false));
    m_editingButtonBar->EnableButton(wxID_REDO, CanRedo(false));
    m_editingButtonBar->EnableButton(wxID_COPY, CanCopy(false));
    // pasting only places items onto a page
    m_editingButtonBar->EnableButton(wxID_PASTE, CanPaste(false));
    m_editingButtonBar->EnableButton(ID_COPY_GRAPH_TO_PAGE, CanCopyToPage());
    const auto target = GetEditTarget();
    // constants are edited directly in their grid
    m_editingButtonBar->EnableButton(ID_EDIT_SELECTION,
                                     target != EditTarget::None && target != EditTarget::Constant);
    m_editingButtonBar->EnableButton(ID_DELETE_SELECTION, target != EditTarget::None);
    }

//-------------------------------------------
void WisteriaView::OnEditSelection(wxCommandEvent& event)
    {
    switch (GetEditTarget())
        {
    case EditTarget::PageItem:
        OnEditItem(event);
        break;
    case EditTarget::Page:
        OnEditPage(event);
        break;
    case EditTarget::Graph:
        OnEditGraph(event);
        break;
    case EditTarget::Analysis:
        OnEditAnalysis(event);
        break;
    case EditTarget::Dataset:
        OnEditDataset(event);
        break;
    case EditTarget::Constant:
        [[fallthrough]];
    case EditTarget::None:
        break;
        }
    }

//-------------------------------------------
void WisteriaView::OnDeleteSelection(wxCommandEvent& event)
    {
    switch (GetEditTarget())
        {
    case EditTarget::PageItem:
        OnDeleteItem(event);
        break;
    case EditTarget::Page:
        OnDeletePage(event);
        break;
    case EditTarget::Graph:
        OnDeleteGraph(event);
        break;
    case EditTarget::Analysis:
        OnDeleteAnalysis(event);
        break;
    case EditTarget::Dataset:
        OnDeleteDataset(event);
        break;
    case EditTarget::Constant:
        OnDeleteConstant(event);
        break;
    case EditTarget::None:
        break;
        }
    }

//-------------------------------------------
void WisteriaView::UpdateGraphButtonStates() const
    {
    if (m_pagesButtonBar != nullptr)
        {
        m_pagesButtonBar->EnableButton(ID_EDIT_PAGE, IsPageSelected());
        m_pagesButtonBar->EnableButton(ID_REARRANGE_PAGES, m_pages.size() >= 2);
        }

    // graphs - always enabled; page selection is handled at insertion time
    if (m_graphButtonBar != nullptr)
        {
        m_graphButtonBar->EnableButton(ID_INSERT_GRAPH_BASIC, true);
        m_graphButtonBar->EnableButton(ID_INSERT_GRAPH_BUSINESS, true);
        m_graphButtonBar->EnableButton(ID_INSERT_GRAPH_STATISTICAL, true);
        m_graphButtonBar->EnableButton(ID_INSERT_GRAPH_SPC, true);
        m_graphButtonBar->EnableButton(ID_INSERT_GRAPH_SURVEY, true);
        m_graphButtonBar->EnableButton(ID_INSERT_GRAPH_EDUCATION, true);
        m_graphButtonBar->EnableButton(ID_INSERT_GRAPH_SOCIAL, true);
        m_graphButtonBar->EnableButton(ID_INSERT_GRAPH_SPORTS, true);
        m_graphButtonBar->EnableButton(ID_NEW_FILTERED_GRAPH, true);
        }

    // objects - insert always enabled
    if (m_objectsButtonBar != nullptr)
        {
        m_objectsButtonBar->EnableButton(ID_NEW_LABEL, true);
        m_objectsButtonBar->EnableButton(ID_NEW_KPI_CARD, true);
        m_objectsButtonBar->EnableButton(ID_NEW_IMAGE, true);
        m_objectsButtonBar->EnableButton(ID_NEW_SHAPE, true);
        m_objectsButtonBar->EnableButton(ID_NEW_COMMON_AXIS, true);
        m_objectsButtonBar->EnableButton(ID_NEW_SPACER, true);
        m_objectsButtonBar->EnableButton(ID_NEW_DIVIDER, true);
        }

    UpdateEditingButtonStates();

    if (m_quickToolbar != nullptr)
        {
        m_quickToolbar->EnableTool(wxID_UNDO, CanUndo(false));
        m_quickToolbar->EnableTool(wxID_REDO, CanRedo(false));
        m_quickToolbar->EnableTool(wxID_COPY, CanCopy(false));
        m_quickToolbar->Refresh();
        }

    if (m_sourcesButtonBar != nullptr)
        {
        m_sourcesButtonBar->EnableButton(ID_GOTO_DATASOURCE, CanGoToDatasource());
        m_sourcesButtonBar->EnableButton(ID_FILTER_CHOICES,
                                         GetSelectedFilterableGraph() != nullptr);
        }

    UpdateMenuBarStates();
    }

//-------------------------------------------
void WisteriaView::UpdateMenuBarStates() const
    {
    wxMenuBar* const menuBar = (m_frame != nullptr) ? m_frame->GetMenuBar() : nullptr;
    if (menuBar == nullptr)
        {
        return;
        }

    // mirror the ribbon buttons' enabled states
    menuBar->Enable(ID_EDIT_PAGE, IsPageSelected());
    menuBar->Enable(ID_REARRANGE_PAGES, m_pages.size() >= 2);
    menuBar->Enable(wxID_UNDO, CanUndo(true));
    menuBar->Enable(wxID_REDO, CanRedo(true));
    menuBar->Enable(wxID_COPY, CanCopy(true));
    menuBar->Enable(wxID_PASTE, CanPaste(true));
    menuBar->Enable(ID_COPY_GRAPH_TO_PAGE, CanCopyToPage());
    const auto target = GetEditTarget();
    menuBar->Enable(ID_EDIT_SELECTION,
                    target != EditTarget::None && target != EditTarget::Constant);
    menuBar->Enable(ID_DELETE_SELECTION, target != EditTarget::None);
    menuBar->Enable(ID_GOTO_DATASOURCE, CanGoToDatasource());
    menuBar->Enable(ID_FILTER_CHOICES, GetSelectedFilterableGraph() != nullptr);
    menuBar->Check(ID_AUTO_REFRESH, m_autoRefresh);
    }

//-------------------------------------------
void WisteriaView::OnGraphDropdown(wxCommandEvent& event)
    {
    const auto id = event.GetId();
    if (id == ID_INSERT_GRAPH_BASIC)
        {
        dynamic_cast<wxRibbonButtonBarEvent&>(event).PopupMenu(&m_basicGraphMenu);
        }
    else if (id == ID_INSERT_GRAPH_BUSINESS)
        {
        dynamic_cast<wxRibbonButtonBarEvent&>(event).PopupMenu(&m_businessGraphMenu);
        }
    else if (id == ID_INSERT_GRAPH_STATISTICAL)
        {
        dynamic_cast<wxRibbonButtonBarEvent&>(event).PopupMenu(&m_statisticalGraphMenu);
        }
    else if (id == ID_INSERT_GRAPH_SPC)
        {
        dynamic_cast<wxRibbonButtonBarEvent&>(event).PopupMenu(&m_spcGraphMenu);
        }
    else if (id == ID_INSERT_GRAPH_SURVEY)
        {
        dynamic_cast<wxRibbonButtonBarEvent&>(event).PopupMenu(&m_surveyGraphMenu);
        }
    else if (id == ID_INSERT_GRAPH_EDUCATION)
        {
        dynamic_cast<wxRibbonButtonBarEvent&>(event).PopupMenu(&m_educationGraphMenu);
        }
    else if (id == ID_INSERT_GRAPH_SOCIAL)
        {
        dynamic_cast<wxRibbonButtonBarEvent&>(event).PopupMenu(&m_socialGraphMenu);
        }
    else if (id == ID_INSERT_GRAPH_SPORTS)
        {
        dynamic_cast<wxRibbonButtonBarEvent&>(event).PopupMenu(&m_sportsGraphMenu);
        }
    }

//-------------------------------------------
void WisteriaView::OnDescriptiveStatisticsDropdown(wxCommandEvent& event)
    {
    dynamic_cast<wxRibbonButtonBarEvent&>(event).PopupMenu(&m_descriptiveStatisticsMenu);
    }

//-------------------------------------------
void WisteriaView::OnDividerDropdown(wxCommandEvent& event)
    {
    dynamic_cast<wxRibbonButtonBarEvent&>(event).PopupMenu(&m_dividerMenu);
    }

//-------------------------------------------
void WisteriaView::BuildGraphMenus()
    {
    const auto iconSize = wxSize{ m_frame->FromDIP(16), m_frame->FromDIP(16) };

    // helper to append a menu item with an icon
    const auto appendItem =
        [&](wxMenu& menu, wxWindowID id, const wxString& label, const wxString& svgName)
    {
        auto* item = new wxMenuItem(&menu, id, label);
        const auto bmp = wxGetApp().GetResourceManager().GetSVG(svgName);
        if (bmp.IsOk())
            {
            item->SetBitmap(bmp.GetBitmap(iconSize));
            }
        menu.Append(item);
    };

    appendItem(m_dividerMenu, ID_NEW_DIVIDER_HORIZONTAL_SINGLE, _(L"Horizontal (Single Line)"),
               L"images/divider-horizontal-single.svg");
    appendItem(m_dividerMenu, ID_NEW_DIVIDER_HORIZONTAL_DOUBLE, _(L"Horizontal (Double Line)"),
               L"images/divider-horizontal-double.svg");
    m_dividerMenu.AppendSeparator();
    appendItem(m_dividerMenu, ID_NEW_DIVIDER_VERTICAL_SINGLE, _(L"Vertical (Single Line)"),
               L"images/divider-vertical-single.svg");
    appendItem(m_dividerMenu, ID_NEW_DIVIDER_VERTICAL_DOUBLE, _(L"Vertical (Double Line)"),
               L"images/divider-vertical-double.svg");

    // Descriptive statistics
    appendItem(m_descriptiveStatisticsMenu, ID_FREQUENCIES, _(L"Frequencies..."),
               L"images/frequencies.svg");
    appendItem(m_descriptiveStatisticsMenu, ID_DESCRIPTIVE_STATISTICS, _(L"Descriptives..."),
               L"images/descriptives.svg");
    appendItem(m_descriptiveStatisticsMenu, ID_CROSS_TABULATION, _(L"Crosstabs..."),
               L"images/crosstab.svg");

    // Basic graphs
    appendItem(m_basicGraphMenu, ID_NEW_BARCHART, _(L"Bar Chart..."), L"images/barchart.svg");
    m_basicGraphMenu.AppendSeparator();
    appendItem(m_basicGraphMenu, ID_NEW_PIECHART, _(L"Pie Chart..."), L"images/piechart.svg");
    m_basicGraphMenu.AppendSeparator();
    appendItem(m_basicGraphMenu, ID_NEW_LINEPLOT, _(L"Line Plot..."), L"images/lineplot.svg");
    appendItem(m_basicGraphMenu, ID_NEW_MULTI_SERIES_LINEPLOT, _(L"Multi-Series Line Plot..."),
               L"images/lineplot.svg");
    m_basicGraphMenu.AppendSeparator();
    appendItem(m_basicGraphMenu, ID_NEW_TABLE, _(L"Table..."), L"images/table.svg");
    appendItem(m_basicGraphMenu, ID_NEW_SANKEY_DIAGRAM, _(L"Sankey Diagram..."),
               L"images/sankey.svg");
    appendItem(m_basicGraphMenu, ID_NEW_WAFFLE_CHART, _(L"Waffle Chart..."), L"images/waffle.svg");
    appendItem(m_basicGraphMenu, ID_NEW_RACETRACK_CHART, _(L"Race Track Chart..."),
               L"images/racetrack.svg");
    appendItem(m_basicGraphMenu, ID_NEW_NIGHTINGALE_ROSE_CHART, _(L"Nightingale Rose Chart..."),
               L"images/rose.svg");
    appendItem(m_basicGraphMenu, ID_NEW_DUBOIS_SPIRAL_CHART, _(L"Du Bois Spiral Chart..."),
               L"images/dubois-spiral.svg");
    appendItem(m_basicGraphMenu, ID_NEW_DUELING_PIE_CHART, _(L"Dueling Pie Chart..."),
               L"images/dueling-pie.svg");
    appendItem(m_basicGraphMenu, ID_NEW_PICTOGRAPH, _(L"Pictograph..."), L"images/pictograph.svg");
    m_basicGraphMenu.AppendSeparator();
    appendItem(m_basicGraphMenu, ID_NEW_CHOROPLETH_MAP, _(L"Choropleth Map..."),
               L"images/choropleth.svg");

    // Business graphs
    appendItem(m_businessGraphMenu, ID_NEW_GANTT, _(L"Gantt Chart..."), L"images/gantt.svg");
    appendItem(m_businessGraphMenu, ID_NEW_CANDLESTICK, _(L"Candlestick Plot..."),
               L"images/candlestick.svg");
    appendItem(m_businessGraphMenu, ID_NEW_BULLET_CHART, _(L"Bullet Chart..."),
               L"images/bulletchart.svg");
    appendItem(m_businessGraphMenu, ID_NEW_WATERFALL_CHART, _(L"Waterfall Chart..."),
               L"images/waterfallchart.svg");
    appendItem(m_businessGraphMenu, ID_NEW_FUNNEL_CHART, _(L"Funnel Chart..."),
               L"images/funnel.svg");

    // SPC graphs
    appendItem(m_spcGraphMenu, ID_NEW_ISHIKAWA_DIAGRAM, _(L"Ishikawa Diagram..."),
               L"images/ishikawa.svg");
    appendItem(m_spcGraphMenu, ID_NEW_RUN_CHART, _(L"Run Chart..."), L"images/runchart.svg");

    // Statistical graphs
    appendItem(m_statisticalGraphMenu, ID_NEW_HISTOGRAM, _(L"Histogram..."),
               L"images/histogram.svg");
    m_statisticalGraphMenu.AppendSeparator();
    appendItem(m_statisticalGraphMenu, ID_NEW_BOXPLOT, _(L"Box Plot..."), L"images/boxplot.svg");
    appendItem(m_statisticalGraphMenu, ID_NEW_STEMANDLEAF, _(L"Stem-and-Leaf Plot..."),
               L"images/stem-leaf.svg");
    m_statisticalGraphMenu.AppendSeparator();
    appendItem(m_statisticalGraphMenu, ID_NEW_HEATMAP, _(L"Heat Map..."), L"images/heatmap.svg");
    appendItem(m_statisticalGraphMenu, ID_NEW_MATRIX_HEATMAP, _(L"Matrix Heat Map..."),
               L"images/matrix-heatmap.svg");
    m_statisticalGraphMenu.AppendSeparator();
    appendItem(m_statisticalGraphMenu, ID_NEW_SCATTERPLOT, _(L"Scatter Plot..."),
               L"images/scatterplot.svg");
    appendItem(m_statisticalGraphMenu, ID_NEW_BUBBLEPLOT, _(L"Bubble Plot..."),
               L"images/bubbleplot.svg");
    appendItem(m_statisticalGraphMenu, ID_NEW_CHERNOFFPLOT, _(L"Chernoff Faces Plot..."),
               L"images/chernoffplot.svg");
    m_statisticalGraphMenu.AppendSeparator();
    appendItem(m_statisticalGraphMenu, ID_NEW_WILMARTH_BRIDGE_PLOT, _(L"Wilmarth Bridge Plot..."),
               L"images/wilmarth-bridge.svg");

    // Survey graphs
    appendItem(m_surveyGraphMenu, ID_NEW_LIKERT, _(L"Likert Chart..."), L"images/likert7.svg");
    m_surveyGraphMenu.AppendSeparator();
    appendItem(m_surveyGraphMenu, ID_NEW_WORD_CLOUD, _(L"Word Cloud..."), L"images/wordcloud.svg");
    m_surveyGraphMenu.AppendSeparator();
    appendItem(m_surveyGraphMenu, ID_NEW_PROCON_ROADMAP, _(L"Pro && Con Roadmap..."),
               L"images/roadmap.svg");

    // Education graphs
    appendItem(m_educationGraphMenu, ID_NEW_SCALE_CHART, _(L"Scale Chart..."), L"images/scale.svg");
    appendItem(m_educationGraphMenu, ID_NEW_CURRICULUM_MAP, _(L"Curriculum Map..."),
               L"images/curriculum-map.svg");

    // Social Sciences graphs
    appendItem(m_socialGraphMenu, ID_NEW_WCURVE, _(L"W-Curve Plot..."), L"images/wcurve.svg");
    appendItem(m_socialGraphMenu, ID_NEW_LR_ROADMAP, _(L"Linear Regression Roadmap..."),
               L"images/roadmap.svg");

    // Sports graphs
    appendItem(m_sportsGraphMenu, ID_NEW_WIN_LOSS_SPARKLINE, _(L"Win/Loss Sparkline..."),
               L"images/sparkline.svg");
    }

//-------------------------------------------
void WisteriaView::SetDialogIcon(wxDialog& dlg, const wxString& svgName)
    {
    const auto svg = wxGetApp().GetResourceManager().GetSVG(svgName);
    if (svg.IsOk())
        {
        wxIcon icon;
        icon.CopyFromBitmap(svg.GetBitmap(dlg.FromDIP(wxSize{ 32, 32 })));
        dlg.SetIcon(icon);
        }
    }

//-------------------------------------------
void WisteriaView::SetDialogHelpTopic(Wisteria::UI::DialogWithHelp& dlg, const wxString& topicPath)
    {
    dlg.SetHelpTopic(wxGetApp().GetMainFrame()->GetHelpDirectory(), topicPath);
    }

//-------------------------------------------
std::pair<Wisteria::Side, Wisteria::LegendCanvasPlacementHint>
WisteriaView::GetLegendSideAndHint(Wisteria::UI::LegendPlacement placement)
    {
    const auto hint = (placement == Wisteria::UI::LegendPlacement::Right) ?
                          Wisteria::LegendCanvasPlacementHint::RightOfGraph :
                      (placement == Wisteria::UI::LegendPlacement::Left) ?
                          Wisteria::LegendCanvasPlacementHint::LeftOfGraph :
                          Wisteria::LegendCanvasPlacementHint::AboveOrBeneathGraph;
    const auto side = (placement == Wisteria::UI::LegendPlacement::Right) ? Wisteria::Side::Right :
                      (placement == Wisteria::UI::LegendPlacement::Left)  ? Wisteria::Side::Left :
                      (placement == Wisteria::UI::LegendPlacement::Top)   ? Wisteria::Side::Top :
                                                                            Wisteria::Side::Bottom;
    return { side, hint };
    }

//-------------------------------------------
std::unique_ptr<Wisteria::GraphItems::GraphItemBase>
WisteriaView::BuildLegend(const Wisteria::UI::InsertGraphDlg& dlg,
                          const Wisteria::UI::LegendPlacement legendPlacement,
                          const std::function<std::unique_ptr<Wisteria::GraphItems::GraphItemBase>(
                              const Wisteria::Graphs::LegendOptions&)>& createLegend)
    {
    if (legendPlacement == Wisteria::UI::LegendPlacement::None)
        {
        return nullptr;
        }
    const auto [side, hint] = GetLegendSideAndHint(legendPlacement);
    return createLegend(Wisteria::Graphs::LegendOptions{}
                            .IncludeHeader(dlg.IsLegendIncludingHeader())
                            .Title(dlg.GetLegendTitle())
                            .RingPerimeter(dlg.GetLegendRingPerimeter())
                            .Placement(side)
                            .PlacementHint(hint));
    }

//-------------------------------------------
std::unique_ptr<Wisteria::GraphItems::GraphItemBase>
WisteriaView::BuildLegend(const Wisteria::UI::InsertGraphDlg& dlg, Wisteria::Graphs::Graph2D& plot,
                          const Wisteria::UI::LegendPlacement legendPlacement)
    {
    return BuildLegend(dlg, legendPlacement, [&plot](const Wisteria::Graphs::LegendOptions& options)
                       { return plot.CreateLegend(options); });
    }

//-------------------------------------------
void WisteriaView::ClearGraphAndLegend(Wisteria::Canvas* canvas,
                                       const Wisteria::Graphs::Graph2D& graph, size_t graphRow,
                                       size_t graphCol)
    {
    canvas->SetFixedObject(graphRow, graphCol, nullptr);
    const auto& oldLegendInfo = graph.GetLegendInfo();
    if (oldLegendInfo.has_value())
        {
        const auto [gRows, gCols] = canvas->GetFixedObjectsGridSize();
        const auto oldSide = oldLegendInfo->GetPlacement();
        const bool hasLegendCell = (oldSide == Wisteria::Side::Top && graphRow > 0) ||
                                   (oldSide == Wisteria::Side::Bottom && graphRow + 1 < gRows) ||
                                   (oldSide == Wisteria::Side::Left && graphCol > 0) ||
                                   (oldSide == Wisteria::Side::Right && graphCol + 1 < gCols);
        if (hasLegendCell)
            {
            const size_t legendRow = (oldSide == Wisteria::Side::Top)    ? graphRow - 1 :
                                     (oldSide == Wisteria::Side::Bottom) ? graphRow + 1 :
                                                                           graphRow;
            const size_t legendCol = (oldSide == Wisteria::Side::Left)  ? graphCol - 1 :
                                     (oldSide == Wisteria::Side::Right) ? graphCol + 1 :
                                                                          graphCol;
            if (IsLegendItem(canvas->GetFixedObject(legendRow, legendCol).get()))
                {
                canvas->SetFixedObject(legendRow, legendCol, nullptr);
                }
            }
        }
    }

//-------------------------------------------
std::vector<std::pair<long, Wisteria::AxisType>>
WisteriaView::GetCommonAxisChildren(Wisteria::Canvas* canvas)
    {
    std::vector<std::pair<long, Wisteria::AxisType>> children;
    if (canvas == nullptr)
        {
        return children;
        }
    const auto [gridRows, gridCols] = canvas->GetFixedObjectsGridSize();
    const auto isGraphOnCanvas = [canvas, gridRows, gridCols](const long graphId)
    {
        for (size_t row = 0; row < gridRows; ++row)
            {
            for (size_t col = 0; col < gridCols; ++col)
                {
                const auto item = canvas->GetFixedObject(row, col);
                if (item != nullptr && item->GetId() == graphId &&
                    dynamic_cast<const Wisteria::Graphs::Graph2D*>(item.get()) != nullptr)
                    {
                    return true;
                    }
                }
            }
        return false;
    };

    for (size_t axisRow = 0; axisRow < gridRows; ++axisRow)
        {
        for (size_t axisCol = 0; axisCol < gridCols; ++axisCol)
            {
            const auto axisItem = canvas->GetFixedObject(axisRow, axisCol);
            const auto* commonAxis =
                dynamic_cast<const Wisteria::GraphItems::Axis*>(axisItem.get());
            if (commonAxis == nullptr)
                {
                continue;
                }
            std::vector<long> childIds;
            wxStringTokenizer tokenizer(commonAxis->GetPropertyTemplate(L"child-ids"), L",");
            while (tokenizer.HasMoreTokens())
                {
                long childId{ 0 };
                if (tokenizer.GetNextToken().Trim().Trim(false).ToLong(&childId) &&
                    isGraphOnCanvas(childId))
                    {
                    childIds.push_back(childId);
                    }
                }
            // the axis is only applied to its graphs when there are at least two of them
            if (childIds.size() < 2)
                {
                continue;
                }
            for (const auto childId : childIds)
                {
                children.emplace_back(childId, commonAxis->GetAxisType());
                }
            }
        }
    return children;
    }

//-------------------------------------------
void WisteriaView::ReleaseCommonAxisChildren(
    Wisteria::Canvas* canvas,
    const std::vector<std::pair<long, Wisteria::AxisType>>& previousChildren)
    {
    const auto* doc = dynamic_cast<WisteriaDoc*>(GetDocument());
    if (canvas == nullptr || doc == nullptr || previousChildren.empty())
        {
        return;
        }
    const auto currentChildren = GetCommonAxisChildren(canvas);
    SyncPageNumber(canvas);

    const auto [gridRows, gridCols] = canvas->GetFixedObjectsGridSize();
    for (const auto& [childId, axisType] : previousChildren)
        {
        if (std::ranges::find(currentChildren, std::pair{ childId, axisType }) !=
            currentChildren.cend())
            {
            continue;
            }
        for (size_t row = 0; row < gridRows; ++row)
            {
            for (size_t col = 0; col < gridCols; ++col)
                {
                const auto oldGraph = std::dynamic_pointer_cast<Wisteria::Graphs::Graph2D>(
                    canvas->GetFixedObject(row, col));
                if (oldGraph == nullptr || oldGraph->GetId() != childId)
                    {
                    continue;
                    }
                // show the labels that the common axis hid
                const bool isXAxis{ axisType == Wisteria::AxisType::BottomXAxis ||
                                    axisType == Wisteria::AxisType::TopXAxis };
                auto& mainAxis = isXAxis ? oldGraph->GetBottomXAxis() : oldGraph->GetLeftYAxis();
                auto& oppositeAxis = isXAxis ? oldGraph->GetTopXAxis() : oldGraph->GetRightYAxis();
                mainAxis.SetLabelDisplay(Wisteria::AxisLabelDisplay::DisplayCustomLabelsOrValues);
                oppositeAxis.SetLabelDisplay(
                    Wisteria::AxisLabelDisplay::DisplayCustomLabelsOrValues);
                mainAxis.GetTitle().Show(true);
                oppositeAxis.GetTitle().Show(true);

                // rebuild the graph so that its range and labels come from its own data again
                std::shared_ptr<Wisteria::Graphs::Graph2D> newGraph;
                try
                    {
                    newGraph = m_reportBuilder.LoadGraphDetached(
                        doc->SerializeGraphToJson(oldGraph.get(), canvas), canvas);
                    }
                catch (const std::exception&)
                    {
                    newGraph = nullptr;
                    }
                if (newGraph != nullptr)
                    {
                    newGraph->SetId(oldGraph->GetId());
                    canvas->SetFixedObject(row, col, newGraph);
                    }
                }
            }
        }
    }

//-------------------------------------------
bool WisteriaView::IsLegendItem(const Wisteria::GraphItems::GraphItemBase* item)
    {
    if (item == nullptr)
        {
        return false;
        }
    const auto* label = dynamic_cast<const Wisteria::GraphItems::Label*>(item);
    return (label != nullptr && label->IsLegend()) ||
           item->IsKindOf(wxCLASSINFO(Wisteria::Graphs::ChernoffFacesPlot::ChernoffLegend)) ||
           item->IsKindOf(wxCLASSINFO(Wisteria::Graphs::ChoroplethLegend));
    }

//-------------------------------------------
void WisteriaView::ClearGraphBeingReplaced(Wisteria::Canvas* canvas, const size_t row,
                                           const size_t column)
    {
    if (canvas == nullptr)
        {
        return;
        }
    const auto [gridRows, gridCols] = canvas->GetFixedObjectsGridSize();
    if (row >= gridRows || column >= gridCols)
        {
        return;
        }
    // hold onto the graph, since clearing its cell would otherwise delete it
    const auto oldItem = canvas->GetFixedObject(row, column);
    if (const auto* oldGraph = dynamic_cast<const Wisteria::Graphs::Graph2D*>(oldItem.get());
        oldGraph != nullptr)
        {
        ClearGraphAndLegend(canvas, *oldGraph, row, column);
        }
    else if (const auto* oldFilterableGraph =
                 dynamic_cast<const Wisteria::Graphs::FilterableGraph*>(oldItem.get());
             oldFilterableGraph != nullptr)
        {
        canvas->SetFixedObject(row, column, nullptr);
        const auto legend = oldFilterableGraph->GetLegend();
        if (legend == nullptr)
            {
            return;
            }
        for (size_t legendRow = 0; legendRow < gridRows; ++legendRow)
            {
            for (size_t legendCol = 0; legendCol < gridCols; ++legendCol)
                {
                if (canvas->GetFixedObject(legendRow, legendCol) == legend)
                    {
                    canvas->SetFixedObject(legendRow, legendCol, nullptr);
                    return;
                    }
                }
            }
        }
    }

//-------------------------------------------
void WisteriaView::CarryForwardProperty(const Wisteria::Graphs::Graph2D& oldGraph,
                                        Wisteria::Graphs::Graph2D& newGraph, const wxString& prop,
                                        const wxString& newVal, const wxString& oldExpanded)
    {
    if (newVal != oldExpanded || newVal.empty())
        {
        newGraph.SetPropertyTemplate(prop, newVal);
        }
    else
        {
        const auto oldTemplate = oldGraph.GetPropertyTemplate(prop);
        newGraph.SetPropertyTemplate(prop, oldTemplate.empty() ? newVal : oldTemplate);
        }
    }

//-------------------------------------------
Wisteria::Canvas* WisteriaView::GetActiveCanvas() const noexcept
    {
    if (auto* page = GetActivePage(); page != nullptr)
        {
        return page;
        }
    return GetSelectedGraphCanvas();
    }

//-------------------------------------------
Wisteria::Canvas* WisteriaView::GetSelectedGraphCanvas() const noexcept
    {
    for (auto* canvas : m_graphs)
        {
        if (canvas != nullptr && canvas->IsShown())
            {
            return canvas;
            }
        }
    return nullptr;
    }

//-------------------------------------------
Wisteria::Canvas* WisteriaView::GetActivePage() const noexcept
    {
    for (auto* canvas : m_pages)
        {
        if (canvas != nullptr && canvas->IsShown())
            {
            return canvas;
            }
        }
    return nullptr;
    }

//-------------------------------------------
bool WisteriaView::IsGraphsSectionCanvas(const Wisteria::Canvas* canvas) const noexcept
    {
    return canvas != nullptr && std::ranges::find(m_graphs, canvas) != m_graphs.cend();
    }

//-------------------------------------------
Wisteria::Canvas* WisteriaView::CreateGraphCanvas()
    {
    auto* canvas = new Wisteria::Canvas(m_workArea);
    canvas->Hide();
    canvas->SetFixedObjectsGridSize(1, 1);
    ApplyGlobalPrintSettings(canvas);
    canvas->FitToPageWhenPrinting(true);
    // fills the window, rather than being sized like a printed page
    canvas->MaintainAspectRatio(false);
    Wisteria::Canvas::Watermark watermark{};
    watermark.m_label = m_reportBuilder.GetWatermarkLabel();
    if (m_reportBuilder.GetWatermarkColor().IsOk())
        {
        watermark.m_color = m_reportBuilder.GetWatermarkColor();
        }
    canvas->SetWatermark(watermark);
    return canvas;
    }

//-------------------------------------------
void WisteriaView::AddGraphToSection(Wisteria::Canvas* canvas)
    {
    if (canvas == nullptr)
        {
        return;
        }

    // listed by its name, or by its graph's title if it has no name
    UpdateGraphLabel(*canvas);
    canvas->SetId(wxNewId());

    m_graphs.push_back(canvas);
    m_workArea->GetSizer()->Add(canvas, wxSizerFlags{ 1 }.Expand());
    m_workWindows.AddWindow(canvas);
    m_sideBar->InsertSubItemById(m_graphsFolderId, canvas->GetLabel(), canvas->GetId(),
                                 GRAPHS_ICON_INDEX);
    m_sideBar->GetFolder(GRAPHS_FOLDER_INDEX).Expand();
    m_sideBar->SelectSubItemById(m_graphsFolderId, canvas->GetId());

    GetDocument()->Modify(true);
    }

//-------------------------------------------
void WisteriaView::RemoveGraphFromSection(Wisteria::Canvas* canvas)
    {
    const auto foundGraph = std::ranges::find(m_graphs, canvas);
    if (foundGraph == m_graphs.end())
        {
        wxFAIL_MSG(L"Canvas not found when removing graph?!");
        return;
        }

    wxWindowUpdateLocker wl{ m_frame };

    m_sideBar->SelectFolder(GRAPHS_FOLDER_INDEX, false, false, false);
    m_sideBar->DeleteSubItemById(m_graphsFolderId, canvas->GetId());
    const auto removedPos = static_cast<size_t>(std::distance(m_graphs.begin(), foundGraph));
    m_graphs.erase(foundGraph);
    m_workWindows.RemoveWindowById(canvas->GetId());
    m_workArea->GetSizer()->Detach(canvas);
    canvas->Destroy();

    // show the graph that took its place (or the one before it),
    // or the first page, or the data section
    if (!m_graphs.empty())
        {
        const auto* nextGraph = m_graphs[std::min(removedPos, m_graphs.size() - 1)];
        m_sideBar->SelectSubItemById(m_graphsFolderId, nextGraph->GetId());
        }
    else if (m_sideBar->GetFolderCount() > FIRST_PAGE_FOLDER_INDEX)
        {
        m_sideBar->SelectFolder(FIRST_PAGE_FOLDER_INDEX);
        }
    else
        {
        m_sideBar->SelectFolder(0);
        }
    m_workArea->Layout();

    GetDocument()->Modify(true);
    }

//-------------------------------------------
bool WisteriaView::IsGraphNameTaken(const wxString& name, const Wisteria::Canvas* canvas) const
    {
    // labels must be unique, so that a graph can be found by its label
    return std::ranges::any_of(m_graphs,
                               [canvas, &name](const auto* graphCanvas)
                               {
                                   return graphCanvas != nullptr && graphCanvas != canvas &&
                                          graphCanvas->GetLabel().CmpNoCase(name) == 0;
                               });
    }

//-------------------------------------------
wxString WisteriaView::GetUniqueGraphName(const wxString& name,
                                          const Wisteria::Canvas* canvas) const
    {
    if (!IsGraphNameTaken(name, canvas))
        {
        return name;
        }
    for (size_t copyNumber = 2;; ++copyNumber)
        {
        const wxString numberedName = wxString::Format(L"%s (%zu)", name, copyNumber);
        if (!IsGraphNameTaken(numberedName, canvas))
            {
            return numberedName;
            }
        }
    }

//-------------------------------------------
wxString WisteriaView::GetGraphDisplayName(const Wisteria::Canvas& canvas) const
    {
    // a graph given its own name is listed by that, rather than its title
    wxString title = m_reportBuilder.ExpandConstants(canvas.GetNameTemplate());
    title.Trim(true).Trim(false);
    wxString typeName;
    const auto [rowCount, colCount] = canvas.GetFixedObjectsGridSize();
    for (size_t row = 0; row < rowCount && title.empty(); ++row)
        {
        for (size_t col = 0; col < colCount && title.empty(); ++col)
            {
            const auto item = canvas.GetFixedObject(row, col);
            const Wisteria::Graphs::Graph2D* graph{ nullptr };
            if (const auto* filterableGraph =
                    dynamic_cast<const Wisteria::Graphs::FilterableGraph*>(item.get());
                filterableGraph != nullptr)
                {
                graph = filterableGraph->GetActiveGraph().get();
                }
            else
                {
                graph = dynamic_cast<const Wisteria::Graphs::Graph2D*>(item.get());
                }
            if (graph != nullptr)
                {
                title = graph->GetTitle().GetText();
                title.Replace(L"\n", L" ");
                title.Trim(true).Trim(false);
                if (typeName.empty())
                    {
                    const auto& graphTypes = GetFilterableGraphTypes();
                    const auto graphType =
                        std::ranges::find_if(graphTypes, [graph](const auto& type)
                                             { return graph->GetClassInfo() == type.m_classInfo; });
                    if (graphType != graphTypes.cend())
                        {
                        typeName = graphType->m_label;
                        }
                    else if (graph->IsKindOf(wxCLASSINFO(Wisteria::Graphs::Table)))
                        {
                        typeName = _(L"Table");
                        }
                    }
                }
            }
        }

    // a graph without a title is named after its type
    if (title.empty())
        {
        title = typeName;
        }

    // a graph of an unknown type without a title gets the first unused "Graph N"
    if (title.empty())
        {
        for (size_t graphNumber = 1;; ++graphNumber)
            {
            // TRANSLATORS: Default name for an untitled graph. %zu is the graph's number.
            const wxString defaultName = wxString::Format(_(L"Graph %zu"), graphNumber);
            if (!IsGraphNameTaken(defaultName, &canvas))
                {
                return defaultName;
                }
            }
        }

    // a title shared with another graph gets a number after it
    return GetUniqueGraphName(title, &canvas);
    }

//-------------------------------------------
void WisteriaView::UpdateGraphLabel(Wisteria::Canvas& canvas) const
    {
    const wxString displayName = GetGraphDisplayName(canvas);
    canvas.SetLabel(displayName);
    if (canvas.GetNameTemplate().empty())
        {
        return;
        }

    // names are loaded as-is, so a numbered name must be saved with its number
    // (added to the name as entered, so that its constants are kept)
    wxString baseName = m_reportBuilder.ExpandConstants(canvas.GetNameTemplate());
    baseName.Trim(true).Trim(false);
    if (!baseName.empty() && displayName.length() > baseName.length() &&
        displayName.find(baseName) == 0)
        {
        wxString nameTemplate = canvas.GetNameTemplate();
        nameTemplate.Trim(true).Trim(false);
        canvas.SetNameTemplate(nameTemplate + displayName.substr(baseName.length()));
        }
    }

//-------------------------------------------
void WisteriaView::SetupGraphDestinations(Wisteria::UI::InsertItemDlg& dlg) const
    {
    std::vector<std::pair<wxString, Wisteria::Canvas*>> pages;
    pages.reserve(m_pages.size());
    for (auto* page : m_pages)
        {
        if (page != nullptr)
            {
            pages.emplace_back(page->GetLabel(), page);
            }
        }
    dlg.SetPlacementDestinations(pages);
    }

//-------------------------------------------
void WisteriaView::SelectPage(Wisteria::Canvas* canvas)
    {
    const auto foundPage = std::ranges::find(m_pages, canvas);
    if (foundPage == m_pages.end())
        {
        return;
        }
    if (!canvas->IsShown())
        {
        m_sideBar->SelectFolder(static_cast<size_t>(std::distance(m_pages.begin(), foundPage)) +
                                    FIRST_PAGE_FOLDER_INDEX,
                                true, true);
        }
    SyncPageNumber(canvas);
    }

//-------------------------------------------
size_t WisteriaView::GetSubItemFolderIndex(const SidebarSection section) noexcept
    {
    switch (section)
        {
    case SidebarSection::Datasets:
        return DATA_FOLDER_INDEX;
    case SidebarSection::Analyses:
        return ANALYSIS_FOLDER_INDEX;
    case SidebarSection::Graphs:
        [[fallthrough]];
    default:
        return GRAPHS_FOLDER_INDEX;
        }
    }

//-------------------------------------------
size_t WisteriaView::GetSidebarItemCount(const SidebarSection section) const
    {
    if (m_sideBar == nullptr)
        {
        return 0;
        }
    if (section == SidebarSection::Pages)
        {
        return (m_sideBar->GetFolderCount() > FIRST_PAGE_FOLDER_INDEX) ?
                   m_sideBar->GetFolderCount() - FIRST_PAGE_FOLDER_INDEX :
                   0;
        }
    const size_t folderIndex{ GetSubItemFolderIndex(section) };
    return (folderIndex < m_sideBar->GetFolderCount()) ?
               m_sideBar->GetFolder(folderIndex).GetSubItemCount() :
               0;
    }

//-------------------------------------------
std::optional<size_t> WisteriaView::FindSidebarItem(const SidebarSection section,
                                                    const wxString& label) const
    {
    const size_t itemCount{ GetSidebarItemCount(section) };
    for (size_t i = 0; i < itemCount; ++i)
        {
        const wxString itemLabel{
            (section == SidebarSection::Pages) ?
                m_sideBar->GetFolderText(FIRST_PAGE_FOLDER_INDEX + i) :
                m_sideBar->GetFolder(GetSubItemFolderIndex(section)).GetSubItemLabel(i)
        };
        if (itemLabel.CmpNoCase(label) == 0)
            {
            return i;
            }
        }
    return std::nullopt;
    }

//-------------------------------------------
bool WisteriaView::SelectSidebarItem(const SidebarSection section, const size_t index)
    {
    if (index >= GetSidebarItemCount(section))
        {
        return false;
        }
    if (section == SidebarSection::Pages)
        {
        if (index >= m_pages.size())
            {
            return false;
            }
        SelectPage(m_pages[index]);
        return true;
        }
    return m_sideBar->SelectSubItem(GetSubItemFolderIndex(section), index, true, true);
    }

//-------------------------------------------
bool WisteriaView::SelectConstants()
    {
    return m_sideBar != nullptr && m_sideBar->GetFolderCount() > CONSTANTS_FOLDER_INDEX &&
           m_sideBar->SelectFolder(CONSTANTS_FOLDER_INDEX, true, true);
    }

//-------------------------------------------
void WisteriaView::StagedGraphCanvas::Finalize(Wisteria::Canvas* destination)
    {
    if (destination == m_canvas)
        {
        m_view->AddGraphToSection(m_canvas);
        m_committed = true;
        }
    else
        {
        m_view->SelectPage(destination);
        }
    }

//-------------------------------------------
void WisteriaView::SyncPageNumber(const Wisteria::Canvas* canvas)
    {
    size_t pageNumber{ 1 };
    for (const auto* page : m_pages)
        {
        if (page->IsResettingPageNumbering())
            {
            pageNumber = 1;
            }
        if (page == canvas)
            {
            break;
            }
        ++pageNumber;
        }
    m_reportBuilder.SetPageNumber(pageNumber);
    }

//-------------------------------------------
Wisteria::Canvas* WisteriaView::EnsureActivePage()
    {
    if (auto* canvas = GetActivePage(); canvas != nullptr)
        {
        SyncPageNumber(canvas);
        return canvas;
        }

    if (m_pages.empty())
        {
        return nullptr;
        }

    wxArrayString pageNames;
    for (const auto* pg : m_pages)
        {
        pageNames.Add(pg->GetLabel());
        }

    const int sel = wxGetSingleChoiceIndex(_(L"Select the page to insert into:"), _(L"Select Page"),
                                           pageNames, m_frame);
    if (sel == wxNOT_FOUND)
        {
        return nullptr;
        }

    m_sideBar->SelectFolder(static_cast<size_t>(sel) + FIRST_PAGE_FOLDER_INDEX, true, true);

    SyncPageNumber(m_pages[static_cast<size_t>(sel)]);
    return m_pages[static_cast<size_t>(sel)];
    }

//-------------------------------------------
void WisteriaView::PlaceGraphWithLegend(
    Wisteria::Canvas* canvas, const std::shared_ptr<Wisteria::GraphItems::GraphItemBase>& plot,
    std::unique_ptr<Wisteria::GraphItems::GraphItemBase> legend, const size_t graphRow,
    const size_t graphCol, const Wisteria::UI::LegendPlacement legendPlacement) const
    {
    m_lastPlacedLegendPlacement =
        (legend != nullptr) ? legendPlacement : Wisteria::UI::LegendPlacement::None;
    PlaceGraphAndLegendInGrid(canvas, plot, std::move(legend), graphRow, graphCol, legendPlacement);
    m_lastPlacedGraph = plot;
    m_lastPlacedCanvas = canvas;

    UpdateCanvas(canvas);

    GetDocument()->Modify(true);
    }

//-------------------------------------------
void WisteriaView::PlaceGraphAndLegendInGrid(
    Wisteria::Canvas* canvas, const std::shared_ptr<Wisteria::GraphItems::GraphItemBase>& plot,
    std::unique_ptr<Wisteria::GraphItems::GraphItemBase> legend, const size_t graphRow,
    const size_t graphCol, const Wisteria::UI::LegendPlacement legendPlacement)
    {
    ClearGraphBeingReplaced(canvas, graphRow, graphCol);

    // a graph with nothing for a legend to show doesn't need a cell reserved for one
    if (legend == nullptr)
        {
        canvas->SetFixedObject(graphRow, graphCol, plot);
        canvas->RemoveEmptyOuterCells();
        return;
        }

    auto [gridRows, gridCols] = canvas->GetFixedObjectsGridSize();

    // The legend occupies its own cell in the canvas grid, adjacent to the graph.
    // If the grid doesn't have room for the legend in the requested direction,
    // we expand it by adding a column (for left/right) or row (for top/bottom).
    //
    // When the legend goes to the left and the graph is in column 0, there is
    // no column to the left, so we insert one in front and everything (including the
    // graph's cell) shifts over to the right.
    // Similarly, when the legend goes on top and the graph is in row 0,
    // we insert a row above and everything shifts down.
    if (legendPlacement == Wisteria::UI::LegendPlacement::Right)
        {
        if (graphCol + 1 >= gridCols)
            {
            canvas->SetFixedObjectsGridSize(gridRows, gridCols + 1);
            }
        }
    else if (legendPlacement == Wisteria::UI::LegendPlacement::Left)
        {
        if (graphCol == 0)
            {
            canvas->PrependEmptyColumn();
            }
        }
    else if (legendPlacement == Wisteria::UI::LegendPlacement::Bottom)
        {
        if (graphRow + 1 >= gridRows)
            {
            canvas->SetFixedObjectsGridSize(gridRows + 1, gridCols);
            }
        }
    else if (legendPlacement == Wisteria::UI::LegendPlacement::Top)
        {
        if (graphRow == 0)
            {
            canvas->PrependEmptyRow();
            }
        }

    const auto plotRow = (legendPlacement == Wisteria::UI::LegendPlacement::Top && graphRow == 0) ?
                             graphRow + 1 :
                             graphRow;
    const auto plotCol = (legendPlacement == Wisteria::UI::LegendPlacement::Left && graphCol == 0) ?
                             graphCol + 1 :
                             graphCol;
    canvas->SetFixedObject(plotRow, plotCol, plot);

    if (legend != nullptr)
        {
        // If parent graph has dynamically built screen reader description, then it will
        // be explaining anything that the legend would, hence making this legend redundant;
        // hide it.
        // Extended Chernoff faces legend is the exception, it provided additional information
        // that the plot can't describe.
        if (plot->IsUsingAutoAccessibility() &&
            !legend->IsKindOf(wxCLASSINFO(Wisteria::Graphs::ChernoffFacesPlot::ChernoffLegend)))
            {
            legend->GetAutoAccessibilityAttributes() = wxSVGAttributes{}.AriaHidden();
            }

        auto* legendLabel = dynamic_cast<Wisteria::GraphItems::Label*>(legend.get());
        if (legendLabel != nullptr)
            {
            legendLabel->SetIsLegend(true);
            }

        if (legendPlacement == Wisteria::UI::LegendPlacement::Right)
            {
            canvas->SetFixedObject(plotRow, plotCol + 1, std::move(legend));
            }
        else if (legendPlacement == Wisteria::UI::LegendPlacement::Left)
            {
            canvas->SetFixedObject(plotRow, plotCol - 1, std::move(legend));
            }
        else if (legendPlacement == Wisteria::UI::LegendPlacement::Bottom)
            {
            legend->SetPageHorizontalAlignment(Wisteria::PageHorizontalAlignment::LeftAligned);
            canvas->SetFixedObject(plotRow + 1, plotCol, std::move(legend));
            }
        else if (legendPlacement == Wisteria::UI::LegendPlacement::Top)
            {
            legend->SetPageHorizontalAlignment(Wisteria::PageHorizontalAlignment::LeftAligned);
            canvas->SetFixedObject(plotRow - 1, plotCol, std::move(legend));
            }
        }

    // a legend that was dropped or moved to another side leaves its row or column
    // empty, so close the gap around the outside of the grid
    canvas->RemoveEmptyOuterCells();
    }

//-------------------------------------------
void WisteriaView::OnInsertChernoffPlot([[maybe_unused]] wxCommandEvent& event)
    {
    const UndoScope undo{ this, _(L"Insert Chernoff Faces Plot") };
    StagedGraphCanvas staged{ this };

    Wisteria::UI::InsertChernoffDlg dlg(staged.Get(), &m_reportBuilder, m_frame);
    SetDialogIcon(dlg, L"images/chernoffplot.svg");
    SetDialogHelpTopic(dlg, L"online/dialogs/graphs-statistical.html");
    SetupGraphDestinations(dlg);
    if (dlg.ShowModal() != wxID_OK)
        {
        return;
        }
    auto* canvas = dlg.GetDestinationCanvas();
    SyncPageNumber(canvas);

    try
        {
        auto plot = dlg.BuildChernoffFacesPlot();
        const auto legendPlacement = dlg.GetLegendPlacement();

        auto legend =
            BuildLegend(dlg, legendPlacement,
                        [&plot, &dlg](const Wisteria::Graphs::LegendOptions& options)
                            -> std::unique_ptr<Wisteria::GraphItems::GraphItemBase>
                        {
                            return dlg.GetUseEnhancedLegend() ?
                                       std::unique_ptr<Wisteria::GraphItems::GraphItemBase>(
                                           plot->CreateEnhancedLegend(options)) :
                                       std::unique_ptr<Wisteria::GraphItems::GraphItemBase>(
                                           plot->CreateLegend(options));
                        });
        PlaceGraphWithLegend(canvas, plot, std::move(legend), dlg.GetSelectedRow(),
                             dlg.GetSelectedColumn(), legendPlacement);
        staged.Finalize(canvas);
        }
    catch (const std::exception& exc)
        {
        wxMessageBox(wxString::FromUTF8(exc.what()), _(L"Error"), wxOK | wxICON_ERROR, m_frame);
        }
    }

//-------------------------------------------
void WisteriaView::OnInsertScatterPlot([[maybe_unused]] wxCommandEvent& event)
    {
    const UndoScope undo{ this, _(L"Insert Scatter Plot") };
    StagedGraphCanvas staged{ this };

    Wisteria::UI::InsertScatterPlotDlg dlg(staged.Get(), &m_reportBuilder, m_frame);
    SetDialogIcon(dlg, L"images/scatterplot.svg");
    SetDialogHelpTopic(dlg, L"online/dialogs/graphs-statistical.html");
    SetupGraphDestinations(dlg);
    if (dlg.ShowModal() != wxID_OK)
        {
        return;
        }
    auto* canvas = dlg.GetDestinationCanvas();
    SyncPageNumber(canvas);

    try
        {
        auto plot = dlg.BuildScatterPlot();
        const auto legendPlacement = dlg.GetLegendPlacement();

        PlaceGraphWithLegend(canvas, plot, BuildLegend(dlg, *plot, legendPlacement),
                             dlg.GetSelectedRow(), dlg.GetSelectedColumn(), legendPlacement);
        staged.Finalize(canvas);
        }
    catch (const std::exception& exc)
        {
        wxMessageBox(wxString::FromUTF8(exc.what()), _(L"Error"), wxOK | wxICON_ERROR, m_frame);
        }
    }

//-------------------------------------------
wxString WisteriaView::BuildAggPosJson(const wxString& pos, const wxString& dimension, int offset)
    {
    if (pos.empty())
        {
        return wxString(L"null");
        }
    // numeric positions are row/column indices
    long index{ 0 };
    if (pos.ToLong(&index) && index >= 0)
        {
        if (offset != 0)
            {
            return wxString::Format(L"{\"origin\":%ld, \"offset\":%d}", index, offset);
            }
        return std::to_wstring(index);
        }
    if (pos.CmpNoCase(L"last-column") == 0 || pos.CmpNoCase(L"last-row") == 0)
        {
        if (offset != 0)
            {
            return wxString::Format(L"{\"origin\":\"%s\", \"offset\":%d}", pos, offset);
            }
        return wxString::Format(L"\"%s\"", pos);
        }
    if (offset != 0)
        {
        return wxString::Format(L"{\"origin\":\"%s:%s\", \"offset\":%d}", dimension, pos, offset);
        }
    return wxString::Format(L"\"%s:%s\"", dimension, pos);
    }

//-------------------------------------------
void WisteriaView::OnInsertTable([[maybe_unused]] wxCommandEvent& event)
    {
    const UndoScope undo{ this, _(L"Insert Table") };
    StagedGraphCanvas staged{ this };

    Wisteria::UI::InsertTableDlg dlg(staged.Get(), &m_reportBuilder, m_frame);
    SetDialogIcon(dlg, L"images/table.svg");
    SetDialogHelpTopic(dlg, L"online/dialogs/graphs-basic.html");
    SetupGraphDestinations(dlg);
    if (dlg.ShowModal() != wxID_OK)
        {
        return;
        }
    auto* canvas = dlg.GetDestinationCanvas();
    SyncPageNumber(canvas);

    try
        {
        auto table = dlg.BuildTable();

        PlaceGraphWithLegend(canvas, table, std::unique_ptr<Wisteria::GraphItems::GraphItemBase>{},
                             dlg.GetSelectedRow(), dlg.GetSelectedColumn(),
                             Wisteria::UI::LegendPlacement::None);
        staged.Finalize(canvas);
        }
    catch (const std::exception& exc)
        {
        wxMessageBox(wxString::FromUTF8(exc.what()), _(L"Error"), wxOK | wxICON_ERROR, m_frame);
        }
    }

//-------------------------------------------
void WisteriaView::EditTable(Wisteria::Graphs::Graph2D& graph, Wisteria::Canvas* canvas,
                             const size_t graphRow, const size_t graphCol, const bool pasteAsNew)
    {
    Wisteria::UI::InsertTableDlg dlg(canvas, &m_reportBuilder, m_frame,
                                     pasteAsNew ? _(L"Insert Table") : _(L"Edit Table"), wxID_ANY,
                                     wxDefaultPosition, wxDefaultSize,
                                     wxDEFAULT_DIALOG_STYLE | wxCLIP_CHILDREN | wxRESIZE_BORDER,
                                     pasteAsNew ? Wisteria::UI::InsertItemDlg::EditMode::Insert :
                                                  Wisteria::UI::InsertItemDlg::EditMode::Edit);
    SetDialogIcon(dlg, L"images/table.svg");
    SetDialogHelpTopic(dlg, L"online/dialogs/graphs-basic.html");
    if (!pasteAsNew)
        {
        dlg.SetSelectedCell(graphRow, graphCol);
        }
    dlg.LoadFromGraph(graph);

    if (dlg.ShowModal() != wxID_OK)
        {
        return;
        }

    try
        {
        auto table = dlg.BuildTable(&graph);

        PlaceGraphWithLegend(canvas, table, std::unique_ptr<Wisteria::GraphItems::GraphItemBase>{},
                             dlg.GetSelectedRow(), dlg.GetSelectedColumn(),
                             Wisteria::UI::LegendPlacement::None);
        }
    catch (const std::exception& exc)
        {
        wxMessageBox(wxString::FromUTF8(exc.what()), _(L"Error"), wxOK | wxICON_ERROR, m_frame);
        }
    }

//-------------------------------------------
void WisteriaView::OnCanvasDClick([[maybe_unused]] wxCommandEvent& event)
    {
    EditCanvasItem(GetActiveCanvas(), true);
    }

//-------------------------------------------
void WisteriaView::OnCanvasCopyGraph(wxCommandEvent& event)
    {
    auto* canvas = dynamic_cast<Wisteria::Canvas*>(event.GetEventObject());
    const auto* doc = dynamic_cast<WisteriaDoc*>(GetDocument());
    if (canvas == nullptr || doc == nullptr)
        {
        return;
        }

    // the canvas has already verified this is the single selected item
    const auto* graph = dynamic_cast<const Wisteria::Graphs::Graph2D*>(
        static_cast<const Wisteria::GraphItems::GraphItemBase*>(event.GetClientData()));
    if (graph == nullptr)
        {
        return;
        }

    const auto graphJson = doc->SerializeGraphToJson(graph, canvas);
    if (graphJson.empty())
        {
        wxMessageBox(_(L"This graph could not be copied."), _(L"Copy"), wxOK | wxICON_INFORMATION,
                     m_frame);
        return;
        }
    Wisteria::Canvas::SetGraphClipboard(graphJson);
    }

//-------------------------------------------
void WisteriaView::OnEditItem([[maybe_unused]] wxCommandEvent& event)
    {
    EditCanvasItem(GetActivePage(), true);
    }

//-------------------------------------------
void WisteriaView::OnEditGraph([[maybe_unused]] wxCommandEvent& event)
    {
    EditCanvasItem(GetSelectedGraphCanvas(), false);
    }

//-------------------------------------------
void WisteriaView::OnDeleteGraph([[maybe_unused]] wxCommandEvent& event)
    {
    const UndoScope undo{ this, _(L"Delete Graph") };
    auto* canvas = GetSelectedGraphCanvas();
    if (canvas == nullptr)
        {
        return;
        }
    if (wxMessageBox(_(L"Are you sure you want to delete this graph?"), _(L"Delete Graph"),
                     wxYES_NO | wxICON_QUESTION, m_frame) == wxYES)
        {
        RemoveGraphFromSection(canvas);
        }
    }

//-------------------------------------------
void WisteriaView::EditCanvasItem(Wisteria::Canvas* canvas, const bool selectedOnly)
    {
    const UndoScope undo{ this, selectedOnly ? _(L"Edit Item") : _(L"Edit Graph") };
    if (canvas == nullptr)
        {
        return;
        }

    SyncPageNumber(canvas);

    // find the selected item (or the graph) in the canvas grid
    const auto [gridRows, gridCols] = canvas->GetFixedObjectsGridSize();
    std::shared_ptr<Wisteria::GraphItems::GraphItemBase> selectedItem;
    size_t itemRow{ 0 };
    size_t itemCol{ 0 };
    size_t selectedCount{ 0 };
    for (size_t row = 0; row < gridRows; ++row)
        {
        for (size_t col = 0; col < gridCols; ++col)
            {
            auto item = canvas->GetFixedObject(row, col);
            if (item == nullptr)
                {
                continue;
                }
            if (selectedOnly ? (item->IsSelected() || !item->GetSelectedIds().empty()) :
                               !IsLegendItem(item.get()))
                {
                ++selectedCount;
                selectedItem = item;
                itemRow = row;
                itemCol = col;
                }
            }
        }

    if (selectedCount > 1)
        {
        wxMessageBox(_(L"Please select only one item to edit."), _(L"Edit"),
                     wxOK | wxICON_INFORMATION, m_frame);
        return;
        }

    if (selectedCount == 0 || selectedItem == nullptr)
        {
        wxMessageBox(_(L"Please select an item to edit."), _(L"Edit"), wxOK | wxICON_INFORMATION,
                     m_frame);
        return;
        }

    // labels are not Graph2D, handle them first
    auto* label = dynamic_cast<Wisteria::GraphItems::Label*>(selectedItem.get());
    if (label != nullptr && !label->IsLegend())
        {
        EditLabel(*label, canvas, itemRow, itemCol);
        return;
        }

    // images are not Graph2D either
    auto* image = dynamic_cast<Wisteria::GraphItems::Image*>(selectedItem.get());
    if (image != nullptr)
        {
        EditImage(*image, canvas, itemRow, itemCol);
        return;
        }

    // shapes are not Graph2D (check FillableShape before Shape since it derives from Shape)
    if (selectedItem->IsKindOf(wxCLASSINFO(Wisteria::GraphItems::FillableShape)))
        {
        auto* fillableShape =
            dynamic_cast<Wisteria::GraphItems::FillableShape*>(selectedItem.get());
        if (fillableShape != nullptr)
            {
            EditFillableShape(*fillableShape, canvas, itemRow, itemCol);
            }
        return;
        }
    if (selectedItem->IsKindOf(wxCLASSINFO(Wisteria::GraphItems::Shape)))
        {
        auto* shape = dynamic_cast<Wisteria::GraphItems::Shape*>(selectedItem.get());
        if (shape != nullptr)
            {
            EditShape(*shape, canvas, itemRow, itemCol);
            }
        return;
        }

    // standalone axes (common axes) are not Graph2D
    auto* axis = dynamic_cast<Wisteria::GraphItems::Axis*>(selectedItem.get());
    if (axis != nullptr)
        {
        EditCommonAxis(*axis, canvas, itemRow, itemCol);
        return;
        }

    // a Graphs section graph is listed by its name (or its title),
    // which the edit may have changed
    const auto updateGraphLabel = [this, canvas]()
    {
        if (IsGraphsSectionCanvas(canvas))
            {
            UpdateGraphLabel(*canvas);
            m_sideBar->SetSubItemLabel(m_graphsFolderId, canvas->GetId(), canvas->GetLabel());
            }
    };

    // a graph built once for each value of a column wraps a regular graph
    if (auto* filterableGraph =
            dynamic_cast<Wisteria::Graphs::FilterableGraph*>(selectedItem.get());
        filterableGraph != nullptr)
        {
        EditFilterableGraph(*filterableGraph, canvas, itemRow, itemCol);
        updateGraphLabel();
        return;
        }

    if (!selectedItem->IsKindOf(wxCLASSINFO(Wisteria::Graphs::Graph2D)))
        {
        return;
        }
    auto* graph = dynamic_cast<Wisteria::Graphs::Graph2D*>(selectedItem.get());
    if (graph == nullptr)
        {
        return;
        }

    EditGraphByType(*graph, canvas, itemRow, itemCol);
    updateGraphLabel();
    }

//-------------------------------------------
void WisteriaView::EditGraphByType(Wisteria::Graphs::Graph2D& graph, Wisteria::Canvas* canvas,
                                   const size_t graphRow, const size_t graphCol,
                                   const bool pasteAsNew)
    {
    // the editor saves a Graphs section graph's name when OK is clicked,
    // so it is put back if the graph isn't then rebuilt
    const wxString previousName = (canvas != nullptr) ? canvas->GetNameTemplate() : wxString{};
    m_lastPlacedGraph.reset();

    // dispatch to the appropriate edit function based on graph type
    // (check derived classes before their base classes)
    if (graph.IsKindOf(wxCLASSINFO(Wisteria::Graphs::BubblePlot)))
        {
        EditBubblePlot(graph, canvas, graphRow, graphCol, pasteAsNew);
        }
    else if (graph.IsKindOf(wxCLASSINFO(Wisteria::Graphs::ScatterPlot)))
        {
        EditScatterPlot(graph, canvas, graphRow, graphCol, pasteAsNew);
        }
    else if (graph.IsKindOf(wxCLASSINFO(Wisteria::Graphs::ChernoffFacesPlot)))
        {
        EditChernoffPlot(graph, canvas, graphRow, graphCol, pasteAsNew);
        }
    else if (graph.IsKindOf(wxCLASSINFO(Wisteria::Graphs::WCurvePlot)))
        {
        EditWCurvePlot(graph, canvas, graphRow, graphCol, pasteAsNew);
        }
    else if (graph.IsKindOf(wxCLASSINFO(Wisteria::Graphs::RunChart)))
        {
        EditRunChart(graph, canvas, graphRow, graphCol, pasteAsNew);
        }
    else if (graph.IsKindOf(wxCLASSINFO(Wisteria::Graphs::MultiSeriesLinePlot)))
        {
        EditMultiSeriesLinePlot(graph, canvas, graphRow, graphCol, pasteAsNew);
        }
    else if (graph.IsKindOf(wxCLASSINFO(Wisteria::Graphs::LinePlot)))
        {
        EditLinePlot(graph, canvas, graphRow, graphCol, pasteAsNew);
        }
    else if (graph.IsKindOf(wxCLASSINFO(Wisteria::Graphs::LRRoadmap)))
        {
        EditLRRoadmap(graph, canvas, graphRow, graphCol, pasteAsNew);
        }
    else if (graph.IsKindOf(wxCLASSINFO(Wisteria::Graphs::ProConRoadmap)))
        {
        EditProConRoadmap(graph, canvas, graphRow, graphCol, pasteAsNew);
        }
    else if (graph.IsKindOf(wxCLASSINFO(Wisteria::Graphs::BoxPlot)))
        {
        EditBoxPlot(graph, canvas, graphRow, graphCol, pasteAsNew);
        }
    else if (graph.IsKindOf(wxCLASSINFO(Wisteria::Graphs::ScaleChart)))
        {
        EditScaleChart(graph, canvas, graphRow, graphCol, pasteAsNew);
        }
    else if (graph.IsKindOf(wxCLASSINFO(Wisteria::Graphs::CategoricalBarChart)))
        {
        EditCatBarChart(graph, canvas, graphRow, graphCol, pasteAsNew);
        }
    else if (graph.IsKindOf(wxCLASSINFO(Wisteria::Graphs::LikertChart)))
        {
        EditLikertChart(graph, canvas, graphRow, graphCol, pasteAsNew);
        }
    else if (graph.IsKindOf(wxCLASSINFO(Wisteria::Graphs::HeatMap)))
        {
        EditHeatMap(graph, canvas, graphRow, graphCol, pasteAsNew);
        }
    else if (graph.IsKindOf(wxCLASSINFO(Wisteria::Graphs::MatrixHeatMap)))
        {
        EditMatrixHeatMap(graph, canvas, graphRow, graphCol, pasteAsNew);
        }
    else if (graph.IsKindOf(wxCLASSINFO(Wisteria::Graphs::CurriculumMap)))
        {
        EditCurriculumMap(graph, canvas, graphRow, graphCol, pasteAsNew);
        }
    else if (graph.IsKindOf(wxCLASSINFO(Wisteria::Graphs::Histogram)))
        {
        EditHistogram(graph, canvas, graphRow, graphCol, pasteAsNew);
        }
    else if (graph.IsKindOf(wxCLASSINFO(Wisteria::Graphs::WordCloud)))
        {
        EditWordCloud(graph, canvas, graphRow, graphCol, pasteAsNew);
        }
    else if (graph.IsKindOf(wxCLASSINFO(Wisteria::Graphs::ChoroplethMap)))
        {
        EditChoroplethMap(graph, canvas, graphRow, graphCol, pasteAsNew);
        }
    else if (graph.IsKindOf(wxCLASSINFO(Wisteria::Graphs::WinLossSparkline)))
        {
        EditWLSparkline(graph, canvas, graphRow, graphCol, pasteAsNew);
        }
    else if (graph.IsKindOf(wxCLASSINFO(Wisteria::Graphs::StemAndLeafPlot)))
        {
        EditStemAndLeaf(graph, canvas, graphRow, graphCol, pasteAsNew);
        }
    else if (graph.IsKindOf(wxCLASSINFO(Wisteria::Graphs::PieChart)))
        {
        EditPieChart(graph, canvas, graphRow, graphCol, pasteAsNew);
        }
    else if (graph.IsKindOf(wxCLASSINFO(Wisteria::Graphs::CandlestickPlot)))
        {
        EditCandlestickPlot(graph, canvas, graphRow, graphCol, pasteAsNew);
        }
    else if (graph.IsKindOf(wxCLASSINFO(Wisteria::Graphs::SankeyDiagram)))
        {
        EditSankeyDiagram(graph, canvas, graphRow, graphCol, pasteAsNew);
        }
    else if (graph.IsKindOf(wxCLASSINFO(Wisteria::Graphs::GanttChart)))
        {
        EditGanttChart(graph, canvas, graphRow, graphCol, pasteAsNew);
        }
    else if (graph.IsKindOf(wxCLASSINFO(Wisteria::Graphs::WaffleChart)))
        {
        EditWaffleChart(graph, canvas, graphRow, graphCol, pasteAsNew);
        }
    else if (graph.IsKindOf(wxCLASSINFO(Wisteria::Graphs::RaceTrackChart)))
        {
        EditRaceTrackChart(graph, canvas, graphRow, graphCol, pasteAsNew);
        }
    else if (graph.IsKindOf(wxCLASSINFO(Wisteria::Graphs::NightingaleRoseChart)))
        {
        EditNightingaleRoseChart(graph, canvas, graphRow, graphCol, pasteAsNew);
        }
    else if (graph.IsKindOf(wxCLASSINFO(Wisteria::Graphs::DuBoisSpiralChart)))
        {
        EditDuBoisSpiralChart(graph, canvas, graphRow, graphCol, pasteAsNew);
        }
    else if (graph.IsKindOf(wxCLASSINFO(Wisteria::Graphs::DuelingPieChart)))
        {
        EditDuelingPieChart(graph, canvas, graphRow, graphCol, pasteAsNew);
        }
    else if (graph.IsKindOf(wxCLASSINFO(Wisteria::Graphs::Pictograph)))
        {
        EditPictograph(graph, canvas, graphRow, graphCol, pasteAsNew);
        }
    else if (graph.IsKindOf(wxCLASSINFO(Wisteria::Graphs::BulletChart)))
        {
        EditBulletChart(graph, canvas, graphRow, graphCol, pasteAsNew);
        }
    else if (graph.IsKindOf(wxCLASSINFO(Wisteria::Graphs::KpiCard)))
        {
        EditKpiCard(graph, canvas, graphRow, graphCol, pasteAsNew);
        }
    else if (graph.IsKindOf(wxCLASSINFO(Wisteria::Graphs::IshikawaDiagram)))
        {
        EditIshikawaDiagram(graph, canvas, graphRow, graphCol, pasteAsNew);
        }
    else if (graph.IsKindOf(wxCLASSINFO(Wisteria::Graphs::WaterfallChart)))
        {
        EditWaterfallChart(graph, canvas, graphRow, graphCol, pasteAsNew);
        }
    else if (graph.IsKindOf(wxCLASSINFO(Wisteria::Graphs::FunnelChart)))
        {
        EditFunnelChart(graph, canvas, graphRow, graphCol, pasteAsNew);
        }
    else if (graph.IsKindOf(wxCLASSINFO(Wisteria::Graphs::WilmarthBridgePlot)))
        {
        EditWilmarthBridgePlot(graph, canvas, graphRow, graphCol, pasteAsNew);
        }
    else if (graph.IsKindOf(wxCLASSINFO(Wisteria::Graphs::Table)))
        {
        EditTable(graph, canvas, graphRow, graphCol, pasteAsNew);
        }

    if (canvas != nullptr && m_lastPlacedGraph.expired())
        {
        canvas->SetNameTemplate(previousName);
        }
    }

//-------------------------------------------
const std::vector<WisteriaView::FilterableGraphType>& WisteriaView::GetFilterableGraphTypes()
    {
    using namespace Wisteria::Graphs;
    using Wisteria::GalleryItemType;
    static const std::vector<FilterableGraphType> graphTypes{
        { ID_NEW_BARCHART, GalleryItemType::BarChart, _(L"Bar Chart"),
          wxCLASSINFO(CategoricalBarChart) },
        { ID_NEW_PIECHART, GalleryItemType::PieChart, _(L"Pie Chart"), wxCLASSINFO(PieChart) },
        { ID_NEW_LINEPLOT, GalleryItemType::LinePlot, _(L"Line Plot"), wxCLASSINFO(LinePlot) },
        { ID_NEW_MULTI_SERIES_LINEPLOT, GalleryItemType::MultiSeriesLinePlot,
          _(L"Multi-Series Line Plot"), wxCLASSINFO(MultiSeriesLinePlot) },
        { ID_NEW_SANKEY_DIAGRAM, GalleryItemType::SankeyDiagram, _(L"Sankey Diagram"),
          wxCLASSINFO(SankeyDiagram) },
        { ID_NEW_WAFFLE_CHART, GalleryItemType::WaffleChart, _(L"Waffle Chart"),
          wxCLASSINFO(WaffleChart) },
        { ID_NEW_RACETRACK_CHART, GalleryItemType::RaceTrackChart, _(L"Race Track Chart"),
          wxCLASSINFO(RaceTrackChart) },
        { ID_NEW_NIGHTINGALE_ROSE_CHART, GalleryItemType::NightingaleRoseChart,
          _(L"Nightingale Rose Chart"), wxCLASSINFO(NightingaleRoseChart) },
        { ID_NEW_DUBOIS_SPIRAL_CHART, GalleryItemType::DuBoisSpiralChart,
          _(L"Du Bois Spiral Chart"), wxCLASSINFO(DuBoisSpiralChart) },
        { ID_NEW_DUELING_PIE_CHART, GalleryItemType::DuelingPieChart, _(L"Dueling Pie Chart"),
          wxCLASSINFO(DuelingPieChart) },
        { ID_NEW_PICTOGRAPH, GalleryItemType::Pictograph, _(L"Pictograph"),
          wxCLASSINFO(Pictograph) },
        { ID_NEW_CHOROPLETH_MAP, GalleryItemType::ChoroplethMap, _(L"Choropleth Map"),
          wxCLASSINFO(ChoroplethMap) },
        { ID_NEW_GANTT, GalleryItemType::GanttChart, _(L"Gantt Chart"), wxCLASSINFO(GanttChart) },
        { ID_NEW_CANDLESTICK, GalleryItemType::CandlestickPlot, _(L"Candlestick Plot"),
          wxCLASSINFO(CandlestickPlot) },
        { ID_NEW_BULLET_CHART, GalleryItemType::BulletChart, _(L"Bullet Chart"),
          wxCLASSINFO(BulletChart) },
        { ID_NEW_ISHIKAWA_DIAGRAM, GalleryItemType::IshikawaDiagram, _(L"Ishikawa Diagram"),
          wxCLASSINFO(IshikawaDiagram) },
        { ID_NEW_KPI_CARD, GalleryItemType::KpiCard, _(L"KPI Card"), wxCLASSINFO(KpiCard) },
        { ID_NEW_RUN_CHART, GalleryItemType::RunChart, _(L"Run Chart"), wxCLASSINFO(RunChart) },
        { ID_NEW_WATERFALL_CHART, GalleryItemType::WaterfallChart, _(L"Waterfall Chart"),
          wxCLASSINFO(WaterfallChart) },
        { ID_NEW_FUNNEL_CHART, GalleryItemType::FunnelChart, _(L"Funnel Chart"),
          wxCLASSINFO(FunnelChart) },
        { ID_NEW_HISTOGRAM, GalleryItemType::Histogram, _(L"Histogram"), wxCLASSINFO(Histogram) },
        { ID_NEW_BOXPLOT, GalleryItemType::BoxPlot, _(L"Box Plot"), wxCLASSINFO(BoxPlot) },
        { ID_NEW_STEMANDLEAF, GalleryItemType::StemAndLeafPlot, _(L"Stem-and-Leaf Plot"),
          wxCLASSINFO(StemAndLeafPlot) },
        { ID_NEW_HEATMAP, GalleryItemType::HeatMap, _(L"Heat Map"), wxCLASSINFO(HeatMap) },
        { ID_NEW_MATRIX_HEATMAP, GalleryItemType::MatrixHeatMap, _(L"Matrix Heat Map"),
          wxCLASSINFO(MatrixHeatMap) },
        { ID_NEW_SCATTERPLOT, GalleryItemType::ScatterPlot, _(L"Scatter Plot"),
          wxCLASSINFO(ScatterPlot) },
        { ID_NEW_BUBBLEPLOT, GalleryItemType::BubblePlot, _(L"Bubble Plot"),
          wxCLASSINFO(BubblePlot) },
        { ID_NEW_CHERNOFFPLOT, GalleryItemType::ChernoffFacesPlot, _(L"Chernoff Faces Plot"),
          wxCLASSINFO(ChernoffFacesPlot) },
        { ID_NEW_WILMARTH_BRIDGE_PLOT, GalleryItemType::WilmarthBridgePlot,
          _(L"Wilmarth Bridge Plot"), wxCLASSINFO(WilmarthBridgePlot) },
        { ID_NEW_LIKERT, GalleryItemType::LikertChart, _(L"Likert Chart"),
          wxCLASSINFO(LikertChart) },
        { ID_NEW_WORD_CLOUD, GalleryItemType::WordCloud, _(L"Word Cloud"), wxCLASSINFO(WordCloud) },
        { ID_NEW_PROCON_ROADMAP, GalleryItemType::ProConRoadmap, _(L"Pro & Con Roadmap"),
          wxCLASSINFO(ProConRoadmap) },
        { ID_NEW_SCALE_CHART, GalleryItemType::ScaleChart, _(L"Scale Chart"),
          wxCLASSINFO(ScaleChart) },
        { ID_NEW_CURRICULUM_MAP, GalleryItemType::CurriculumMap, _(L"Curriculum Map"),
          wxCLASSINFO(CurriculumMap) },
        { ID_NEW_WCURVE, GalleryItemType::WCurvePlot, _(L"W-Curve Plot"), wxCLASSINFO(WCurvePlot) },
        { ID_NEW_LR_ROADMAP, GalleryItemType::LRRoadmap, _(L"Linear Regression Roadmap"),
          wxCLASSINFO(LRRoadmap) },
        { ID_NEW_WIN_LOSS_SPARKLINE, GalleryItemType::WinLossSparkline, _(L"Win/Loss Sparkline"),
          wxCLASSINFO(WinLossSparkline) }
    };
    return graphTypes;
    }

//-------------------------------------------
void WisteriaView::OnInsertFilteredGraph([[maybe_unused]] wxCommandEvent& event)
    {
    const UndoScope undo{ this, _(L"Insert Filtered Graph") };
    if (m_reportBuilder.GetDatasets().empty())
        {
        wxMessageBox(_(L"Please import a dataset before inserting a filtered graph."),
                     _(L"No Datasets"), wxOK | wxICON_INFORMATION, m_frame);
        return;
        }

    auto graphTypes = GetFilterableGraphTypes();
    std::sort(graphTypes.begin(), graphTypes.end(),
              [](const auto& left, const auto& right) { return left.m_label < right.m_label; });
    wxArrayString graphNames;
    for (const auto& graphType : graphTypes)
        {
        graphNames.Add(graphType.m_label);
        }

    Wisteria::UI::FilterableGraphDlg filterDlg(&m_reportBuilder, graphNames, m_frame);
    SetDialogIcon(filterDlg, L"images/filtered-graph.svg");
    SetDialogHelpTopic(filterDlg, L"online/dialogs/objects.html");
    filterDlg.SetLinkedPages({ m_pages.cbegin(), m_pages.cend() });
    if (filterDlg.ShowModal() != wxID_OK || filterDlg.GetGraphType() < 0 ||
        std::cmp_greater_equal(filterDlg.GetGraphType(), graphTypes.size()))
        {
        return;
        }

    // the graph type's own insert dialog builds the graph from the filter's dataset
    // (and places it on the page or in the Graphs section)
    m_lastPlacedGraph.reset();
    m_lastPlacedCanvas = nullptr;
        {
        const Wisteria::UI::InsertGraphDlg::ScopedDatasetLock datasetLock{
            filterDlg.GetDatasetName()
        };
        wxCommandEvent insertEvent{ wxEVT_MENU, graphTypes[filterDlg.GetGraphType()].m_commandId };
        insertEvent.SetEventObject(m_frame);
        m_frame->GetEventHandler()->ProcessEvent(insertEvent);
        }

    auto* canvas = m_lastPlacedCanvas;
    m_lastPlacedCanvas = nullptr;
    if (canvas == nullptr || m_lastPlacedGraph.expired())
        {
        return;
        }

    ReplaceWithFilterableGraph(canvas, filterDlg.GetFilterColumn(), filterDlg.GetDefaultValue(),
                               wxString{});

    // a Graphs section canvas whose graph couldn't be filtered is left empty
    if (IsGraphsSectionCanvas(canvas))
        {
        const auto [rowCount, colCount] = canvas->GetFixedObjectsGridSize();
        bool hasItem{ false };
        for (size_t row = 0; row < rowCount && !hasItem; ++row)
            {
            for (size_t col = 0; col < colCount && !hasItem; ++col)
                {
                hasItem = (canvas->GetFixedObject(row, col) != nullptr);
                }
            }
        if (!hasItem)
            {
            RemoveGraphFromSection(canvas);
            }
        }
    }

//-------------------------------------------
void WisteriaView::EditFilterableGraph(Wisteria::Graphs::FilterableGraph& filterableGraph,
                                       Wisteria::Canvas* canvas, const size_t graphRow,
                                       const size_t graphCol)
    {
    // the graph being shown holds the settings that every filter value's graph is built from
    const auto activeGraph = filterableGraph.GetActiveGraph();
    auto graphTypes = GetFilterableGraphTypes();
    std::sort(graphTypes.begin(), graphTypes.end(),
              [](const auto& left, const auto& right) { return left.m_label < right.m_label; });
    const auto graphType =
        std::ranges::find_if(graphTypes, [&activeGraph](const auto& type)
                             { return activeGraph->GetClassInfo() == type.m_classInfo; });
    if (graphType == graphTypes.cend())
        {
        wxMessageBox(_(L"This type of filtered graph cannot be edited."), _(L"Edit"),
                     wxOK | wxICON_INFORMATION, m_frame);
        return;
        }

    wxArrayString graphNames;
    for (const auto& type : graphTypes)
        {
        graphNames.Add(type.m_label);
        }

    const auto& filteredGraphs = filterableGraph.GetVariants();
    const wxString allLabel{ filteredGraphs.front().m_label };
    Wisteria::UI::FilterableGraphDlg filterDlg(&m_reportBuilder, graphNames, m_frame, true,
                                               wxID_ANY, _(L"Edit Filtered Graph"));
    SetDialogIcon(filterDlg, L"images/filtered-graph.svg");
    SetDialogHelpTopic(filterDlg, L"online/dialogs/objects.html");
    filterDlg.SetFilter(activeGraph->GetPropertyTemplate(L"dataset"),
                        filterableGraph.GetFilterColumn(),
                        filteredGraphs.at(filterableGraph.GetActiveIndex()).m_label,
                        static_cast<int>(std::distance(graphTypes.begin(), graphType)), allLabel);
    if (filterDlg.ShowModal() != wxID_OK)
        {
        return;
        }

    // keep the column and unfiltered label as they were written (e.g., with constants)
    const wxString columnTemplate{ filterableGraph.GetPropertyTemplate(L"filter.column") };
    const wxString allLabelTemplate{ filterableGraph.GetPropertyTemplate(L"filter.all-label") };

    // put back where they were if the edited graph can't be filtered
    FilterableGraphFallback fallback{ .m_graph = canvas->GetFixedObject(graphRow, graphCol),
                                      .m_graphCell = std::pair{ graphRow, graphCol },
                                      .m_legend = filterableGraph.GetLegend(),
                                      .m_legendCell = std::nullopt };
    if (fallback.m_legend != nullptr)
        {
        const auto [gridRows, gridCols] = canvas->GetFixedObjectsGridSize();
        for (size_t row = 0; row < gridRows && !fallback.m_legendCell.has_value(); ++row)
            {
            for (size_t col = 0; col < gridCols; ++col)
                {
                if (canvas->GetFixedObject(row, col) == fallback.m_legend)
                    {
                    fallback.m_legendCell = std::pair{ row, col };
                    break;
                    }
                }
            }
        }

    m_lastPlacedGraph.reset();
        {
        // every filter value's graph is a subset of this dataset, so it can't be changed
        const Wisteria::UI::InsertGraphDlg::ScopedDatasetLock datasetLock{
            activeGraph->GetPropertyTemplate(L"dataset")
        };
        EditGraphByType(*activeGraph, canvas, graphRow, graphCol);
        }

    // the graph's own dialog was canceled, so only the default value can have changed
    if (m_lastPlacedGraph.expired())
        {
        if (filterableGraph.SetActiveValue(filterDlg.GetDefaultValue()))
            {
            UpdateCanvas(canvas);
            SyncLinkedFilters(filterableGraph);
            GetDocument()->Modify(true);
            }
        return;
        }

    ReplaceWithFilterableGraph(
        canvas, columnTemplate.empty() ? filterableGraph.GetFilterColumn() : columnTemplate,
        filterDlg.GetDefaultValue(), allLabelTemplate.empty() ? allLabel : allLabelTemplate,
        fallback);
    }

//-------------------------------------------
void WisteriaView::ReplaceWithFilterableGraph(
    Wisteria::Canvas* canvas, const wxString& filterColumn, const wxString& defaultValue,
    const wxString& allLabel,
    const std::optional<FilterableGraphFallback>& fallback /*= std::nullopt*/)
    {
    const auto placedGraph = m_lastPlacedGraph.lock();
    m_lastPlacedGraph.reset();
    const auto* doc = dynamic_cast<WisteriaDoc*>(GetDocument());
    // the graph type's dialog was canceled
    if (dynamic_cast<Wisteria::Graphs::Graph2D*>(placedGraph.get()) == nullptr || doc == nullptr)
        {
        return;
        }

    const auto previousFilterableGraphs = canvas->GetFilterableGraphs();
    const auto errorMessage = PlaceFilterableGraphInGrid(canvas, m_reportBuilder, *doc, placedGraph,
                                                         m_lastPlacedLegendPlacement, filterColumn,
                                                         defaultValue, allLabel, fallback);
    UpdateCanvas(canvas);
    if (errorMessage.has_value())
        {
        wxMessageBox(errorMessage.value(), _(L"Error"), wxOK | wxICON_ERROR, m_frame);
        return;
        }
    SyncAddedFilters(*canvas, previousFilterableGraphs);
    GetDocument()->Modify(true);
    }

//-------------------------------------------
bool WisteriaView::SyncLinkedFilters(const Wisteria::Graphs::FilterableGraph& source)
    {
    // filtered graphs in the Graphs section aren't linked to the ones on pages
    for (const auto* graphCanvas : m_graphs)
        {
        if (graphCanvas != nullptr &&
            std::ranges::any_of(graphCanvas->GetFilterableGraphs(),
                                [&source](const auto& graph) { return graph.get() == &source; }))
            {
            return false;
            }
        }

    bool anyChanged{ false };
    const bool isAllChoice{ source.GetActiveIndex() == 0 };
    const wxString& activeLabel{ source.GetVariants().at(source.GetActiveIndex()).m_label };
    for (auto* page : m_pages)
        {
        if (page == nullptr)
            {
            continue;
            }
        bool pageChanged{ false };
        for (const auto& filterableGraph : page->GetFilterableGraphs())
            {
            if (filterableGraph.get() == &source ||
                filterableGraph->GetData() != source.GetData() ||
                filterableGraph->GetFilterColumn().CmpNoCase(source.GetFilterColumn()) != 0)
                {
                continue;
                }
            const std::optional<size_t> choiceIndex{
                isAllChoice ? std::optional<size_t>{ 0 } : filterableGraph->FindVariant(activeLabel)
            };
            if (choiceIndex.has_value() && choiceIndex.value() != filterableGraph->GetActiveIndex())
                {
                filterableGraph->SetActiveIndex(choiceIndex.value());
                pageChanged = true;
                }
            }
        if (pageChanged)
            {
            UpdateCanvas(page);
            anyChanged = true;
            }
        }
    return anyChanged;
    }

//-------------------------------------------
bool WisteriaView::SyncLinkedFiltersOnLoad()
    {
    bool anyChanged{ false };
    // the first graph (in page order) for each dataset and column sets the others
    std::vector<std::pair<const Wisteria::Data::Dataset*, wxString>> syncedKeys;
    for (const auto* page : m_pages)
        {
        if (page == nullptr)
            {
            continue;
            }
        for (const auto& filterableGraph : page->GetFilterableGraphs())
            {
            const Wisteria::Data::Dataset* graphData{ filterableGraph->GetData().get() };
            const wxString& column{ filterableGraph->GetFilterColumn() };
            if (std::ranges::any_of(syncedKeys,
                                    [graphData, &column](const auto& syncedKey)
                                    {
                                        return syncedKey.first == graphData &&
                                               syncedKey.second.CmpNoCase(column) == 0;
                                    }))
                {
                continue;
                }
            syncedKeys.emplace_back(graphData, column);
            if (SyncLinkedFilters(*filterableGraph))
                {
                anyChanged = true;
                }
            }
        }
    return anyChanged;
    }

//-------------------------------------------
void WisteriaView::SyncAddedFilters(
    const Wisteria::Canvas& canvas,
    const std::vector<std::shared_ptr<Wisteria::Graphs::FilterableGraph>>& previousGraphs)
    {
    for (const auto& filterableGraph : canvas.GetFilterableGraphs())
        {
        if (std::ranges::find(previousGraphs, filterableGraph) == previousGraphs.cend())
            {
            SyncLinkedFilters(*filterableGraph);
            }
        }
    }

//-------------------------------------------
std::optional<wxString> WisteriaView::PlaceFilterableGraphInGrid(
    Wisteria::Canvas* canvas, Wisteria::ReportBuilder& reportBuilder, const WisteriaDoc& doc,
    const std::shared_ptr<Wisteria::GraphItems::GraphItemBase>& placedGraph,
    const Wisteria::UI::LegendPlacement legendPlacement, const wxString& filterColumn,
    const wxString& defaultValue, const wxString& allLabel,
    const std::optional<FilterableGraphFallback>& fallback /*= std::nullopt*/)
    {
    wxASSERT_MSG(canvas != nullptr, L"Canvas must be provided for a filterable graph!");
    if (canvas == nullptr)
        {
        return _(L"The graph could not be found on the page.");
        }
    auto* graph = dynamic_cast<Wisteria::Graphs::Graph2D*>(placedGraph.get());
    if (graph == nullptr)
        {
        return _(L"This type of graph cannot be filtered.");
        }

    // find where the graph was placed
    std::optional<std::pair<size_t, size_t>> graphCell;
    const auto [gridRows, gridCols] = canvas->GetFixedObjectsGridSize();
    for (size_t row = 0; row < gridRows && !graphCell.has_value(); ++row)
        {
        for (size_t col = 0; col < gridCols; ++col)
            {
            if (canvas->GetFixedObject(row, col) == placedGraph)
                {
                graphCell = std::pair{ row, col };
                break;
                }
            }
        }
    if (!graphCell.has_value())
        {
        return _(L"The graph could not be found on the page.");
        }
    const size_t graphRow{ graphCell->first };
    const size_t graphCol{ graphCell->second };

    // the legend is rebuilt from whichever filter value's graph is shown
    std::optional<Wisteria::Graphs::LegendOptions> legendOptions;
    std::pair<size_t, size_t> legendCell{ graphRow, graphCol };
    if (legendPlacement != Wisteria::UI::LegendPlacement::None)
        {
        const auto [side, hint] = GetLegendSideAndHint(legendPlacement);
        const bool hasLegendCell{ (side == Wisteria::Side::Top && graphRow > 0) ||
                                  (side == Wisteria::Side::Bottom && graphRow + 1 < gridRows) ||
                                  (side == Wisteria::Side::Left && graphCol > 0) ||
                                  (side == Wisteria::Side::Right && graphCol + 1 < gridCols) };
        if (hasLegendCell)
            {
            legendCell = std::pair{ (side == Wisteria::Side::Top)    ? graphRow - 1 :
                                    (side == Wisteria::Side::Bottom) ? graphRow + 1 :
                                                                       graphRow,
                                    (side == Wisteria::Side::Left)  ? graphCol - 1 :
                                    (side == Wisteria::Side::Right) ? graphCol + 1 :
                                                                      graphCol };
            }
        // only replace a legend that the graph actually placed next to itself
        const auto legendItem = hasLegendCell ?
                                    canvas->GetFixedObject(legendCell.first, legendCell.second) :
                                    std::shared_ptr<Wisteria::GraphItems::GraphItemBase>{};
        const bool hasLegend{ IsLegendItem(legendItem.get()) };
        if (hasLegend)
            {
            legendOptions =
                Wisteria::Graphs::LegendOptions{ graph->GetLegendInfo().value_or(
                                                     Wisteria::Graphs::LegendOptions{}) }
                    .Placement(side)
                    .PlacementHint(hint);
            graph->SetLegendInfo(legendOptions.value());
            }
        }
    if (!legendOptions.has_value())
        {
        graph->ClearLegendInfo();
        }

    // puts back the graph that was being edited, or removes the unfiltered graph that was inserted
    const auto undoPlacement = [&, graphRow, graphCol](const wxString& errorMessage)
    {
        canvas->SetFixedObject(graphRow, graphCol, nullptr);
        if (legendOptions.has_value())
            {
            canvas->SetFixedObject(legendCell.first, legendCell.second, nullptr);
            }
        if (fallback.has_value())
            {
            canvas->SetFixedObject(fallback->m_graphCell.first, fallback->m_graphCell.second,
                                   fallback->m_graph);
            if (fallback->m_legendCell.has_value())
                {
                canvas->SetFixedObject(fallback->m_legendCell->first,
                                       fallback->m_legendCell->second, fallback->m_legend);
                }
            }
        else
            {
            canvas->RemoveEmptyOuterCells();
            }
        return errorMessage + L"\n\n" +
               (fallback.has_value() ? _(L"The graph was not changed.") :
                                       _(L"The graph was not inserted."));
    };

    std::shared_ptr<Wisteria::Graphs::FilterableGraph> filterableGraph;
    try
        {
        filterableGraph = reportBuilder.LoadFilterableGraphDetached(
            doc.SerializeFilteredGraphToJson(graph, canvas, filterColumn, defaultValue, allLabel),
            canvas);
        }
    catch (const std::exception& exc)
        {
        return undoPlacement(wxString::FromUTF8(exc.what()));
        }
    if (filterableGraph == nullptr)
        {
        return undoPlacement(_(L"This type of graph cannot be filtered."));
        }

    canvas->SetFixedObject(graphRow, graphCol, filterableGraph);
    if (legendOptions.has_value())
        {
        auto legend = filterableGraph->CreateLegend(legendOptions.value(),
                                                    &Wisteria::ReportBuilder::CreateGraphLegend);
        // the graph's description already explains what the legend shows
        // (except for the enhanced Chernoff legend, which describes more than the plot can)
        if (legend != nullptr && filterableGraph->GetActiveGraph()->IsUsingAutoAccessibility() &&
            !legend->IsKindOf(wxCLASSINFO(Wisteria::Graphs::ChernoffFacesPlot::ChernoffLegend)))
            {
            legend->GetAutoAccessibilityAttributes() = wxSVGAttributes{}.AriaHidden();
            }
        canvas->SetFixedObject(legendCell.first, legendCell.second, legend);
        }

    return std::nullopt;
    }

//-------------------------------------------
void WisteriaView::OnDeleteItem([[maybe_unused]] wxCommandEvent& event)
    {
    const UndoScope undo{ this, _(L"Delete Item") };
    auto* canvas = GetActivePage();
    if (canvas == nullptr)
        {
        return;
        }

    // find the selected item in the canvas grid
    const auto [gridRows, gridCols] = canvas->GetFixedObjectsGridSize();
    std::shared_ptr<Wisteria::GraphItems::GraphItemBase> selectedItem;
    size_t itemRow{ 0 };
    size_t itemCol{ 0 };
    size_t selectedCount{ 0 };
    for (size_t row = 0; row < gridRows; ++row)
        {
        for (size_t col = 0; col < gridCols; ++col)
            {
            auto item = canvas->GetFixedObject(row, col);
            if (item != nullptr && (item->IsSelected() || !item->GetSelectedIds().empty()))
                {
                // skip legend labels
                if (IsLegendItem(item.get()))
                    {
                    continue;
                    }
                ++selectedCount;
                selectedItem = item;
                itemRow = row;
                itemCol = col;
                }
            }
        }

    if (selectedCount > 1)
        {
        wxMessageBox(_(L"Please select only one item to delete."), _(L"Delete"),
                     wxOK | wxICON_INFORMATION, m_frame);
        return;
        }

    if (selectedCount == 0 || selectedItem == nullptr)
        {
        wxMessageBox(_(L"Please select an item to delete."), _(L"Delete"),
                     wxOK | wxICON_INFORMATION, m_frame);
        return;
        }

    if (wxMessageBox(_(L"Are you sure you want to delete the selected item?"), _(L"Delete Item"),
                     wxYES_NO | wxICON_QUESTION, m_frame) != wxYES)
        {
        return;
        }

    // if the item is a graph with a legend, clear the legend cell too
    // (a filterable graph's legend is placed per the graph that it is showing)
    const auto* graph = dynamic_cast<const Wisteria::Graphs::Graph2D*>(selectedItem.get());
    if (const auto* filterableGraph =
            dynamic_cast<const Wisteria::Graphs::FilterableGraph*>(selectedItem.get());
        filterableGraph != nullptr)
        {
        graph = filterableGraph->GetActiveGraph().get();
        }
    if (graph != nullptr)
        {
        const auto& legendInfo = graph->GetLegendInfo();
        if (legendInfo.has_value())
            {
            const auto oldSide = legendInfo->GetPlacement();
            const bool hasLegendCell =
                (oldSide == Wisteria::Side::Top && itemRow > 0) ||
                (oldSide == Wisteria::Side::Bottom && itemRow + 1 < gridRows) ||
                (oldSide == Wisteria::Side::Left && itemCol > 0) ||
                (oldSide == Wisteria::Side::Right && itemCol + 1 < gridCols);
            if (hasLegendCell)
                {
                const size_t legendRow = (oldSide == Wisteria::Side::Top)    ? itemRow - 1 :
                                         (oldSide == Wisteria::Side::Bottom) ? itemRow + 1 :
                                                                               itemRow;
                const size_t legendCol = (oldSide == Wisteria::Side::Left)  ? itemCol - 1 :
                                         (oldSide == Wisteria::Side::Right) ? itemCol + 1 :
                                                                              itemCol;

                if (IsLegendItem(canvas->GetFixedObject(legendRow, legendCol).get()))
                    {
                    canvas->SetFixedObject(legendRow, legendCol, nullptr);
                    }
                }
            }
        }

    const auto previousAxisChildren = GetCommonAxisChildren(canvas);
    canvas->SetFixedObject(itemRow, itemCol, nullptr);
    ReleaseCommonAxisChildren(canvas, previousAxisChildren);
    UpdateCanvas(canvas);
    GetDocument()->Modify(true);
    }

//-------------------------------------------
void WisteriaView::OnGoToDatasource([[maybe_unused]] wxCommandEvent& event)
    {
    if (const auto* analysisWindow = GetSelectedAnalysisWindow(); analysisWindow != nullptr)
        {
        const auto index = m_reportBuilder.FindAnalysis(analysisWindow->GetGuid());
        if (!index.has_value())
            {
            return;
            }
        const auto& dsName = m_reportBuilder.GetAnalyses()[index.value()]->GetSourceDatasetName();
        if (const auto found = m_sideBar->FindSubItem(dsName);
            found.first.has_value() && found.second.has_value())
            {
            m_sideBar->SelectSubItem(found);
            }
        else
            {
            wxMessageBox(_(L"This analysis isn't connected to a dataset."), _(L"Datasource"),
                         wxOK | wxICON_INFORMATION, m_frame);
            }
        return;
        }

    auto* canvas = GetActiveCanvas();
    if (canvas == nullptr)
        {
        return;
        }

    // find the selected item in the canvas grid
    const auto [gridRows, gridCols] = canvas->GetFixedObjectsGridSize();
    std::shared_ptr<Wisteria::GraphItems::GraphItemBase> selectedItem;
    size_t selectedCount{ 0 };
    for (size_t row = 0; row < gridRows; ++row)
        {
        for (size_t col = 0; col < gridCols; ++col)
            {
            auto item = canvas->GetFixedObject(row, col);
            if (item != nullptr && (item->IsSelected() || !item->GetSelectedIds().empty()))
                {
                ++selectedCount;
                selectedItem = item;
                }
            }
        }

    if (selectedCount != 1 || selectedItem == nullptr)
        {
        return;
        }

    wxString dsName;
    auto* graph = dynamic_cast<Wisteria::Graphs::Graph2D*>(selectedItem.get());
    // a filterable graph's graphs are built from subsets of the dataset that it was loaded with
    if (const auto* filterableGraph =
            dynamic_cast<const Wisteria::Graphs::FilterableGraph*>(selectedItem.get());
        filterableGraph != nullptr)
        {
        dsName = filterableGraph->GetActiveGraph()->GetPropertyTemplate(L"dataset");
        }
    else if (graph == nullptr)
        {
        return;
        }
    // choropleths' dataset is optional, can be used to simply show
    // a map and its features
    else if (auto* choropleth = dynamic_cast<Wisteria::Graphs::ChoroplethMap*>(graph);
             choropleth != nullptr)
        {
        dsName = choropleth->GetDataSourceName();
        }
    else if (const auto& dataset = graph->GetDataset(); dataset != nullptr)
        {
        for (const auto& [name, ds] : m_reportBuilder.GetDatasets())
            {
            if (ds.get() == dataset.get())
                {
                dsName = name;
                break;
                }
            }
        }

    if (dsName.empty())
        {
        wxMessageBox(_(L"This graph isn't connected to a dataset."), _(L"Datasource"),
                     wxOK | wxICON_INFORMATION, m_frame);
        return;
        }

    if (const auto found = m_sideBar->FindSubItem(dsName);
        found.first.has_value() && found.second.has_value())
        {
        m_sideBar->SelectSubItem(found);
        }
    }

//-------------------------------------------
std::shared_ptr<Wisteria::Graphs::FilterableGraph> WisteriaView::GetSelectedFilterableGraph() const
    {
    auto* canvas = GetActiveCanvas();
    if (canvas == nullptr)
        {
        return nullptr;
        }

    const auto [gridRows, gridCols] = canvas->GetFixedObjectsGridSize();
    std::shared_ptr<Wisteria::GraphItems::GraphItemBase> selectedItem;
    size_t selectedCount{ 0 };
    for (size_t row = 0; row < gridRows; ++row)
        {
        for (size_t col = 0; col < gridCols; ++col)
            {
            auto item = canvas->GetFixedObject(row, col);
            if (item != nullptr && (item->IsSelected() || !item->GetSelectedIds().empty()))
                {
                ++selectedCount;
                selectedItem = item;
                }
            }
        }

    if (selectedCount != 1)
        {
        return nullptr;
        }
    return std::dynamic_pointer_cast<Wisteria::Graphs::FilterableGraph>(selectedItem);
    }

//-------------------------------------------
void WisteriaView::OnFilterDropdown(wxCommandEvent& event)
    {
    if (GetSelectedFilterableGraph() == nullptr)
        {
        return;
        }

    PopulateFilterMenu(m_filterMenu);

    dynamic_cast<wxRibbonButtonBarEvent&>(event).PopupMenu(&m_filterMenu);
    }

//-------------------------------------------
void WisteriaView::PopulateFilterMenu(wxMenu& menu)
    {
    const auto filterableGraph = GetSelectedFilterableGraph();
    if (filterableGraph == nullptr)
        {
        return;
        }

    while (menu.GetMenuItemCount() > 0)
        {
        menu.Destroy(menu.FindItemByPosition(0));
        }

    const auto& variants = filterableGraph->GetVariants();
    const auto maxChoices = static_cast<size_t>(ID_FILTER_CHOICE_LAST - ID_FILTER_CHOICE_FIRST + 1);
    for (size_t i = 0; i < variants.size() && i < maxChoices; ++i)
        {
        menu.AppendCheckItem(ID_FILTER_CHOICE_FIRST + static_cast<wxWindowID>(i),
                             wxControl::EscapeMnemonics(variants[i].m_label));
        menu.Check(ID_FILTER_CHOICE_FIRST + static_cast<wxWindowID>(i),
                   i == filterableGraph->GetActiveIndex());
        }
    }

//-------------------------------------------
void WisteriaView::OnFilterChoice(wxCommandEvent& event)
    {
    const UndoScope undo{ this, _(L"Change Filter") };
    const auto filterableGraph = GetSelectedFilterableGraph();
    auto* canvas = GetActiveCanvas();
    if (filterableGraph == nullptr || canvas == nullptr)
        {
        return;
        }

    const auto index = static_cast<size_t>(event.GetId() - ID_FILTER_CHOICE_FIRST);
    if (index >= filterableGraph->GetVariants().size() ||
        index == filterableGraph->GetActiveIndex())
        {
        return;
        }

    filterableGraph->SetActiveIndex(index);
    UpdateCanvas(canvas);
    SyncLinkedFilters(*filterableGraph);
    GetDocument()->Modify(true);
    }

//-------------------------------------------
void WisteriaView::EditScatterPlot(const Wisteria::Graphs::Graph2D& graph, Wisteria::Canvas* canvas,
                                   const size_t graphRow, const size_t graphCol,
                                   const bool pasteAsNew) const
    {
    Wisteria::UI::InsertScatterPlotDlg dlg(
        canvas, &m_reportBuilder, m_frame,
        pasteAsNew ? _(L"Insert Scatter Plot") : _(L"Edit Scatter Plot"), wxID_ANY,
        wxDefaultPosition, wxDefaultSize,
        wxDEFAULT_DIALOG_STYLE | wxCLIP_CHILDREN | wxRESIZE_BORDER,
        pasteAsNew ? Wisteria::UI::InsertItemDlg::EditMode::Insert :
                     Wisteria::UI::InsertItemDlg::EditMode::Edit);
    SetDialogIcon(dlg, L"images/scatterplot.svg");
    SetDialogHelpTopic(dlg, L"online/dialogs/graphs-statistical.html");
    if (!pasteAsNew)
        {
        dlg.SetSelectedCell(graphRow, graphCol);
        }
    dlg.LoadFromGraph(graph);

    if (dlg.ShowModal() != wxID_OK)
        {
        return;
        }

    try
        {
        auto plot = dlg.BuildScatterPlot(&graph);
        const auto legendPlacement = dlg.GetLegendPlacement();

        if (!pasteAsNew)
            {
            ClearGraphAndLegend(canvas, graph, graphRow, graphCol);
            }

        PlaceGraphWithLegend(canvas, plot, BuildLegend(dlg, *plot, legendPlacement),
                             dlg.GetSelectedRow(), dlg.GetSelectedColumn(), legendPlacement);
        }
    catch (const std::exception& exc)
        {
        wxMessageBox(wxString::FromUTF8(exc.what()), _(L"Error"), wxOK | wxICON_ERROR, m_frame);
        }
    }

//-------------------------------------------
void WisteriaView::OnInsertBubblePlot([[maybe_unused]] wxCommandEvent& event)
    {
    const UndoScope undo{ this, _(L"Insert Bubble Plot") };
    StagedGraphCanvas staged{ this };

    Wisteria::UI::InsertBubblePlotDlg dlg(staged.Get(), &m_reportBuilder, m_frame);
    SetDialogIcon(dlg, L"images/bubbleplot.svg");
    SetDialogHelpTopic(dlg, L"online/dialogs/graphs-statistical.html");
    SetupGraphDestinations(dlg);
    if (dlg.ShowModal() != wxID_OK)
        {
        return;
        }
    auto* canvas = dlg.GetDestinationCanvas();
    SyncPageNumber(canvas);

    try
        {
        auto plot = dlg.BuildBubblePlot();
        const auto legendPlacement = dlg.GetLegendPlacement();

        PlaceGraphWithLegend(canvas, plot, BuildLegend(dlg, *plot, legendPlacement),
                             dlg.GetSelectedRow(), dlg.GetSelectedColumn(), legendPlacement);
        staged.Finalize(canvas);
        }
    catch (const std::exception& exc)
        {
        wxMessageBox(wxString::FromUTF8(exc.what()), _(L"Error"), wxOK | wxICON_ERROR, m_frame);
        }
    }

//-------------------------------------------
void WisteriaView::EditBubblePlot(const Wisteria::Graphs::Graph2D& graph, Wisteria::Canvas* canvas,
                                  const size_t graphRow, const size_t graphCol,
                                  const bool pasteAsNew) const
    {
    Wisteria::UI::InsertBubblePlotDlg dlg(
        canvas, &m_reportBuilder, m_frame,
        pasteAsNew ? _(L"Insert Bubble Plot") : _(L"Edit Bubble Plot"), wxID_ANY, wxDefaultPosition,
        wxDefaultSize, wxDEFAULT_DIALOG_STYLE | wxCLIP_CHILDREN | wxRESIZE_BORDER,
        pasteAsNew ? Wisteria::UI::InsertItemDlg::EditMode::Insert :
                     Wisteria::UI::InsertItemDlg::EditMode::Edit);
    SetDialogIcon(dlg, L"images/bubbleplot.svg");
    SetDialogHelpTopic(dlg, L"online/dialogs/graphs-statistical.html");
    if (!pasteAsNew)
        {
        dlg.SetSelectedCell(graphRow, graphCol);
        }
    dlg.LoadFromGraph(graph);

    if (dlg.ShowModal() != wxID_OK)
        {
        return;
        }

    try
        {
        auto plot = dlg.BuildBubblePlot(&graph);
        const auto legendPlacement = dlg.GetLegendPlacement();

        if (!pasteAsNew)
            {
            ClearGraphAndLegend(canvas, graph, graphRow, graphCol);
            }

        PlaceGraphWithLegend(canvas, plot, BuildLegend(dlg, *plot, legendPlacement),
                             dlg.GetSelectedRow(), dlg.GetSelectedColumn(), legendPlacement);
        }
    catch (const std::exception& exc)
        {
        wxMessageBox(wxString::FromUTF8(exc.what()), _(L"Error"), wxOK | wxICON_ERROR, m_frame);
        }
    }

//-------------------------------------------
void WisteriaView::EditChernoffPlot(const Wisteria::Graphs::Graph2D& graph,
                                    Wisteria::Canvas* canvas, const size_t graphRow,
                                    const size_t graphCol, const bool pasteAsNew) const
    {
    Wisteria::UI::InsertChernoffDlg dlg(canvas, &m_reportBuilder, m_frame,
                                        pasteAsNew ? _(L"Insert Chernoff Faces Plot") :
                                                     _(L"Edit Chernoff Faces Plot"),
                                        wxID_ANY, wxDefaultPosition, wxDefaultSize,
                                        wxDEFAULT_DIALOG_STYLE | wxCLIP_CHILDREN | wxRESIZE_BORDER,
                                        pasteAsNew ? Wisteria::UI::InsertItemDlg::EditMode::Insert :
                                                     Wisteria::UI::InsertItemDlg::EditMode::Edit);
    SetDialogIcon(dlg, L"images/chernoffplot.svg");
    SetDialogHelpTopic(dlg, L"online/dialogs/graphs-statistical.html");
    if (!pasteAsNew)
        {
        dlg.SetSelectedCell(graphRow, graphCol);
        }
    dlg.LoadFromGraph(graph);

    if (dlg.ShowModal() != wxID_OK)
        {
        return;
        }

    try
        {
        auto plot = dlg.BuildChernoffFacesPlot(&graph);
        const auto legendPlacement = dlg.GetLegendPlacement();

        if (!pasteAsNew)
            {
            ClearGraphAndLegend(canvas, graph, graphRow, graphCol);
            }

        auto legend =
            BuildLegend(dlg, legendPlacement,
                        [&plot, &dlg](const Wisteria::Graphs::LegendOptions& options)
                            -> std::unique_ptr<Wisteria::GraphItems::GraphItemBase>
                        {
                            return dlg.GetUseEnhancedLegend() ?
                                       std::unique_ptr<Wisteria::GraphItems::GraphItemBase>(
                                           plot->CreateEnhancedLegend(options)) :
                                       std::unique_ptr<Wisteria::GraphItems::GraphItemBase>(
                                           plot->CreateLegend(options));
                        });
        PlaceGraphWithLegend(canvas, plot, std::move(legend), dlg.GetSelectedRow(),
                             dlg.GetSelectedColumn(), legendPlacement);
        }
    catch (const std::exception& exc)
        {
        wxMessageBox(wxString::FromUTF8(exc.what()), _(L"Error"), wxOK | wxICON_ERROR, m_frame);
        }
    }

//-------------------------------------------
void WisteriaView::OnInsertLinePlot([[maybe_unused]] wxCommandEvent& event)
    {
    const UndoScope undo{ this, _(L"Insert Line Plot") };
    StagedGraphCanvas staged{ this };

    Wisteria::UI::InsertLinePlotDlg dlg(staged.Get(), &m_reportBuilder, m_frame);
    SetDialogIcon(dlg, L"images/lineplot.svg");
    SetDialogHelpTopic(dlg, L"online/dialogs/graphs-basic.html");
    SetupGraphDestinations(dlg);
    if (dlg.ShowModal() != wxID_OK)
        {
        return;
        }
    auto* canvas = dlg.GetDestinationCanvas();
    SyncPageNumber(canvas);

    try
        {
        auto plot = dlg.BuildLinePlot();
        const auto legendPlacement = dlg.GetLegendPlacement();

        PlaceGraphWithLegend(canvas, plot, BuildLegend(dlg, *plot, legendPlacement),
                             dlg.GetSelectedRow(), dlg.GetSelectedColumn(), legendPlacement);
        staged.Finalize(canvas);
        }
    catch (const std::exception& exc)
        {
        wxMessageBox(wxString::FromUTF8(exc.what()), _(L"Error"), wxOK | wxICON_ERROR, m_frame);
        }
    }

//-------------------------------------------
void WisteriaView::EditLinePlot(const Wisteria::Graphs::Graph2D& graph, Wisteria::Canvas* canvas,
                                const size_t graphRow, const size_t graphCol,
                                const bool pasteAsNew) const
    {
    Wisteria::UI::InsertLinePlotDlg dlg(canvas, &m_reportBuilder, m_frame,
                                        pasteAsNew ? _(L"Insert Line Plot") : _(L"Edit Line Plot"),
                                        wxID_ANY, wxDefaultPosition, wxDefaultSize,
                                        wxDEFAULT_DIALOG_STYLE | wxCLIP_CHILDREN | wxRESIZE_BORDER,
                                        pasteAsNew ? Wisteria::UI::InsertItemDlg::EditMode::Insert :
                                                     Wisteria::UI::InsertItemDlg::EditMode::Edit);
    SetDialogIcon(dlg, L"images/lineplot.svg");
    SetDialogHelpTopic(dlg, L"online/dialogs/graphs-basic.html");
    if (!pasteAsNew)
        {
        dlg.SetSelectedCell(graphRow, graphCol);
        }
    dlg.LoadFromGraph(graph);

    if (dlg.ShowModal() != wxID_OK)
        {
        return;
        }

    try
        {
        auto plot = dlg.BuildLinePlot(&graph);
        const auto legendPlacement = dlg.GetLegendPlacement();

        if (!pasteAsNew)
            {
            ClearGraphAndLegend(canvas, graph, graphRow, graphCol);
            }

        PlaceGraphWithLegend(canvas, plot, BuildLegend(dlg, *plot, legendPlacement),
                             dlg.GetSelectedRow(), dlg.GetSelectedColumn(), legendPlacement);
        }
    catch (const std::exception& exc)
        {
        wxMessageBox(wxString::FromUTF8(exc.what()), _(L"Error"), wxOK | wxICON_ERROR, m_frame);
        }
    }

//-------------------------------------------
void WisteriaView::OnInsertMultiSeriesLinePlot([[maybe_unused]] wxCommandEvent& event)
    {
    const UndoScope undo{ this, _(L"Insert Multi-Series Line Plot") };
    StagedGraphCanvas staged{ this };

    Wisteria::UI::InsertMultiSeriesLinePlotDlg dlg(staged.Get(), &m_reportBuilder, m_frame);
    SetDialogIcon(dlg, L"images/lineplot.svg");
    SetDialogHelpTopic(dlg, L"online/dialogs/graphs-basic.html");
    SetupGraphDestinations(dlg);
    if (dlg.ShowModal() != wxID_OK)
        {
        return;
        }
    auto* canvas = dlg.GetDestinationCanvas();
    SyncPageNumber(canvas);

    try
        {
        auto plot = dlg.BuildMultiSeriesLinePlot();
        const auto legendPlacement = dlg.GetLegendPlacement();

        PlaceGraphWithLegend(canvas, plot, BuildLegend(dlg, *plot, legendPlacement),
                             dlg.GetSelectedRow(), dlg.GetSelectedColumn(), legendPlacement);
        staged.Finalize(canvas);
        }
    catch (const std::exception& exc)
        {
        wxMessageBox(wxString::FromUTF8(exc.what()), _(L"Error"), wxOK | wxICON_ERROR, m_frame);
        }
    }

//-------------------------------------------
void WisteriaView::EditMultiSeriesLinePlot(const Wisteria::Graphs::Graph2D& graph,
                                           Wisteria::Canvas* canvas, const size_t graphRow,
                                           const size_t graphCol, const bool pasteAsNew) const
    {
    Wisteria::UI::InsertMultiSeriesLinePlotDlg dlg(
        canvas, &m_reportBuilder, m_frame,
        pasteAsNew ? _(L"Insert Multi-Series Line Plot") : _(L"Edit Multi-Series Line Plot"),
        wxID_ANY, wxDefaultPosition, wxDefaultSize,
        wxDEFAULT_DIALOG_STYLE | wxCLIP_CHILDREN | wxRESIZE_BORDER,
        pasteAsNew ? Wisteria::UI::InsertItemDlg::EditMode::Insert :
                     Wisteria::UI::InsertItemDlg::EditMode::Edit);
    SetDialogIcon(dlg, L"images/lineplot.svg");
    SetDialogHelpTopic(dlg, L"online/dialogs/graphs-basic.html");
    if (!pasteAsNew)
        {
        dlg.SetSelectedCell(graphRow, graphCol);
        }
    dlg.LoadFromGraph(graph);

    if (dlg.ShowModal() != wxID_OK)
        {
        return;
        }

    try
        {
        auto plot = dlg.BuildMultiSeriesLinePlot(&graph);
        const auto legendPlacement = dlg.GetLegendPlacement();

        if (!pasteAsNew)
            {
            ClearGraphAndLegend(canvas, graph, graphRow, graphCol);
            }

        PlaceGraphWithLegend(canvas, plot, BuildLegend(dlg, *plot, legendPlacement),
                             dlg.GetSelectedRow(), dlg.GetSelectedColumn(), legendPlacement);
        }
    catch (const std::exception& exc)
        {
        wxMessageBox(wxString::FromUTF8(exc.what()), _(L"Error"), wxOK | wxICON_ERROR, m_frame);
        }
    }

//-------------------------------------------
void WisteriaView::OnInsertWCurvePlot([[maybe_unused]] wxCommandEvent& event)
    {
    const UndoScope undo{ this, _(L"Insert W-Curve Plot") };
    StagedGraphCanvas staged{ this };

    Wisteria::UI::InsertWCurveDlg dlg(staged.Get(), &m_reportBuilder, m_frame);
    SetDialogIcon(dlg, L"images/wcurve.svg");
    SetDialogHelpTopic(dlg, L"online/dialogs/graphs-education-social-sports.html");
    SetupGraphDestinations(dlg);
    if (dlg.ShowModal() != wxID_OK)
        {
        return;
        }
    auto* canvas = dlg.GetDestinationCanvas();
    SyncPageNumber(canvas);

    try
        {
        auto plot = dlg.BuildWCurvePlot();
        const auto legendPlacement = dlg.GetLegendPlacement();

        PlaceGraphWithLegend(canvas, plot, BuildLegend(dlg, *plot, legendPlacement),
                             dlg.GetSelectedRow(), dlg.GetSelectedColumn(), legendPlacement);
        staged.Finalize(canvas);
        }
    catch (const std::exception& exc)
        {
        wxMessageBox(wxString::FromUTF8(exc.what()), _(L"Error"), wxOK | wxICON_ERROR, m_frame);
        }
    }

//-------------------------------------------
void WisteriaView::EditWCurvePlot(const Wisteria::Graphs::Graph2D& graph, Wisteria::Canvas* canvas,
                                  const size_t graphRow, const size_t graphCol,
                                  const bool pasteAsNew) const
    {
    Wisteria::UI::InsertWCurveDlg dlg(canvas, &m_reportBuilder, m_frame,
                                      pasteAsNew ? _(L"Insert W-Curve Plot") :
                                                   _(L"Edit W-Curve Plot"),
                                      wxID_ANY, wxDefaultPosition, wxDefaultSize,
                                      wxDEFAULT_DIALOG_STYLE | wxCLIP_CHILDREN | wxRESIZE_BORDER,
                                      pasteAsNew ? Wisteria::UI::InsertItemDlg::EditMode::Insert :
                                                   Wisteria::UI::InsertItemDlg::EditMode::Edit);
    SetDialogIcon(dlg, L"images/wcurve.svg");
    SetDialogHelpTopic(dlg, L"online/dialogs/graphs-education-social-sports.html");
    if (!pasteAsNew)
        {
        dlg.SetSelectedCell(graphRow, graphCol);
        }
    dlg.LoadFromGraph(graph);

    if (dlg.ShowModal() != wxID_OK)
        {
        return;
        }

    try
        {
        auto plot = dlg.BuildWCurvePlot(&graph);
        const auto legendPlacement = dlg.GetLegendPlacement();

        if (!pasteAsNew)
            {
            ClearGraphAndLegend(canvas, graph, graphRow, graphCol);
            }

        PlaceGraphWithLegend(canvas, plot, BuildLegend(dlg, *plot, legendPlacement),
                             dlg.GetSelectedRow(), dlg.GetSelectedColumn(), legendPlacement);
        }
    catch (const std::exception& exc)
        {
        wxMessageBox(wxString::FromUTF8(exc.what()), _(L"Error"), wxOK | wxICON_ERROR, m_frame);
        }
    }

//-------------------------------------------
void WisteriaView::OnInsertLRRoadmap([[maybe_unused]] wxCommandEvent& event)
    {
    const UndoScope undo{ this, _(L"Insert Linear Regression Roadmap") };
    StagedGraphCanvas staged{ this };

    Wisteria::UI::InsertLRRoadmapDlg dlg(staged.Get(), &m_reportBuilder, m_frame);
    SetDialogIcon(dlg, L"images/roadmap.svg");
    SetDialogHelpTopic(dlg, L"online/dialogs/graphs-education-social-sports.html");
    SetupGraphDestinations(dlg);
    if (dlg.ShowModal() != wxID_OK)
        {
        return;
        }
    auto* canvas = dlg.GetDestinationCanvas();
    SyncPageNumber(canvas);

    try
        {
        auto plot = dlg.BuildLRRoadmap();
        const auto legendPlacement = dlg.GetLegendPlacement();

        PlaceGraphWithLegend(canvas, plot, BuildLegend(dlg, *plot, legendPlacement),
                             dlg.GetSelectedRow(), dlg.GetSelectedColumn(), legendPlacement);
        staged.Finalize(canvas);
        }
    catch (const std::exception& exc)
        {
        wxMessageBox(wxString::FromUTF8(exc.what()), _(L"Error"), wxOK | wxICON_ERROR, m_frame);
        }
    }

//-------------------------------------------
void WisteriaView::EditLRRoadmap(const Wisteria::Graphs::Graph2D& graph, Wisteria::Canvas* canvas,
                                 const size_t graphRow, const size_t graphCol,
                                 const bool pasteAsNew) const
    {
    Wisteria::UI::InsertLRRoadmapDlg dlg(
        canvas, &m_reportBuilder, m_frame,
        pasteAsNew ? _(L"Insert Linear Regression Roadmap") : _(L"Edit Linear Regression Roadmap"),
        wxID_ANY, wxDefaultPosition, wxDefaultSize,
        wxDEFAULT_DIALOG_STYLE | wxCLIP_CHILDREN | wxRESIZE_BORDER,
        pasteAsNew ? Wisteria::UI::InsertItemDlg::EditMode::Insert :
                     Wisteria::UI::InsertItemDlg::EditMode::Edit);
    SetDialogIcon(dlg, L"images/roadmap.svg");
    SetDialogHelpTopic(dlg, L"online/dialogs/graphs-education-social-sports.html");
    if (!pasteAsNew)
        {
        dlg.SetSelectedCell(graphRow, graphCol);
        }
    dlg.LoadFromGraph(graph);

    if (dlg.ShowModal() != wxID_OK)
        {
        return;
        }

    try
        {
        auto plot = dlg.BuildLRRoadmap(&graph);
        const auto legendPlacement = dlg.GetLegendPlacement();

        if (!pasteAsNew)
            {
            ClearGraphAndLegend(canvas, graph, graphRow, graphCol);
            }

        PlaceGraphWithLegend(canvas, plot, BuildLegend(dlg, *plot, legendPlacement),
                             dlg.GetSelectedRow(), dlg.GetSelectedColumn(), legendPlacement);
        }
    catch (const std::exception& exc)
        {
        wxMessageBox(wxString::FromUTF8(exc.what()), _(L"Error"), wxOK | wxICON_ERROR, m_frame);
        }
    }

//-------------------------------------------
void WisteriaView::OnInsertProConRoadmap([[maybe_unused]] wxCommandEvent& event)
    {
    const UndoScope undo{ this, _(L"Insert Pro && Con Roadmap") };
    StagedGraphCanvas staged{ this };

    Wisteria::UI::InsertProConRoadmapDlg dlg(staged.Get(), &m_reportBuilder, m_frame);
    SetDialogIcon(dlg, L"images/roadmap.svg");
    SetDialogHelpTopic(dlg, L"online/dialogs/graphs-survey.html");
    SetupGraphDestinations(dlg);
    if (dlg.ShowModal() != wxID_OK)
        {
        return;
        }
    auto* canvas = dlg.GetDestinationCanvas();
    SyncPageNumber(canvas);

    try
        {
        auto plot = dlg.BuildProConRoadmap();
        const auto legendPlacement = dlg.GetLegendPlacement();

        PlaceGraphWithLegend(canvas, plot, BuildLegend(dlg, *plot, legendPlacement),
                             dlg.GetSelectedRow(), dlg.GetSelectedColumn(), legendPlacement);
        staged.Finalize(canvas);
        }
    catch (const std::exception& exc)
        {
        wxMessageBox(wxString::FromUTF8(exc.what()), _(L"Error"), wxOK | wxICON_ERROR, m_frame);
        }
    }

//-------------------------------------------
void WisteriaView::EditProConRoadmap(const Wisteria::Graphs::Graph2D& graph,
                                     Wisteria::Canvas* canvas, const size_t graphRow,
                                     const size_t graphCol, const bool pasteAsNew) const
    {
    Wisteria::UI::InsertProConRoadmapDlg dlg(
        canvas, &m_reportBuilder, m_frame,
        pasteAsNew ? _(L"Insert Pro && Con Roadmap") : _(L"Edit Pro && Con Roadmap"), wxID_ANY,
        wxDefaultPosition, wxDefaultSize,
        wxDEFAULT_DIALOG_STYLE | wxCLIP_CHILDREN | wxRESIZE_BORDER,
        pasteAsNew ? Wisteria::UI::InsertItemDlg::EditMode::Insert :
                     Wisteria::UI::InsertItemDlg::EditMode::Edit);
    SetDialogIcon(dlg, L"images/roadmap.svg");
    SetDialogHelpTopic(dlg, L"online/dialogs/graphs-survey.html");
    if (!pasteAsNew)
        {
        dlg.SetSelectedCell(graphRow, graphCol);
        }
    dlg.LoadFromGraph(graph);

    if (dlg.ShowModal() != wxID_OK)
        {
        return;
        }

    try
        {
        auto plot = dlg.BuildProConRoadmap(&graph);
        const auto legendPlacement = dlg.GetLegendPlacement();

        if (!pasteAsNew)
            {
            ClearGraphAndLegend(canvas, graph, graphRow, graphCol);
            }

        PlaceGraphWithLegend(canvas, plot, BuildLegend(dlg, *plot, legendPlacement),
                             dlg.GetSelectedRow(), dlg.GetSelectedColumn(), legendPlacement);
        }
    catch (const std::exception& exc)
        {
        wxMessageBox(wxString::FromUTF8(exc.what()), _(L"Error"), wxOK | wxICON_ERROR, m_frame);
        }
    }

//-------------------------------------------
void WisteriaView::OnInsertGanttChart([[maybe_unused]] wxCommandEvent& event)
    {
    const UndoScope undo{ this, _(L"Insert Gantt Chart") };
    StagedGraphCanvas staged{ this };

    Wisteria::UI::InsertGanttChartDlg dlg(staged.Get(), &m_reportBuilder, m_frame);
    SetDialogIcon(dlg, L"images/gantt.svg");
    SetDialogHelpTopic(dlg, L"online/dialogs/graphs-business.html");
    SetupGraphDestinations(dlg);
    if (dlg.ShowModal() != wxID_OK)
        {
        return;
        }
    auto* canvas = dlg.GetDestinationCanvas();
    SyncPageNumber(canvas);

    try
        {
        auto plot = dlg.BuildGanttChart();
        const auto legendPlacement = dlg.GetLegendPlacement();

        PlaceGraphWithLegend(canvas, plot, BuildLegend(dlg, *plot, legendPlacement),
                             dlg.GetSelectedRow(), dlg.GetSelectedColumn(), legendPlacement);
        staged.Finalize(canvas);
        }
    catch (const std::exception& exc)
        {
        wxMessageBox(wxString::FromUTF8(exc.what()), _(L"Error"), wxOK | wxICON_ERROR, m_frame);
        }
    }

//-------------------------------------------
void WisteriaView::EditGanttChart(Wisteria::Graphs::Graph2D& graph, Wisteria::Canvas* canvas,
                                  const size_t graphRow, const size_t graphCol,
                                  const bool pasteAsNew) const
    {
    Wisteria::UI::InsertGanttChartDlg dlg(
        canvas, &m_reportBuilder, m_frame,
        pasteAsNew ? _(L"Insert Gantt Chart") : _(L"Edit Gantt Chart"), wxID_ANY, wxDefaultPosition,
        wxDefaultSize, wxDEFAULT_DIALOG_STYLE | wxCLIP_CHILDREN | wxRESIZE_BORDER,
        pasteAsNew ? Wisteria::UI::InsertItemDlg::EditMode::Insert :
                     Wisteria::UI::InsertItemDlg::EditMode::Edit);
    SetDialogIcon(dlg, L"images/gantt.svg");
    SetDialogHelpTopic(dlg, L"online/dialogs/graphs-business.html");
    if (!pasteAsNew)
        {
        dlg.SetSelectedCell(graphRow, graphCol);
        }
    dlg.LoadFromGraph(graph);

    if (dlg.ShowModal() != wxID_OK)
        {
        return;
        }

    try
        {
        auto plot = dlg.BuildGanttChart(&graph);
        const auto legendPlacement = dlg.GetLegendPlacement();

        if (!pasteAsNew)
            {
            ClearGraphAndLegend(canvas, graph, graphRow, graphCol);
            }

        PlaceGraphWithLegend(canvas, plot, BuildLegend(dlg, *plot, legendPlacement),
                             dlg.GetSelectedRow(), dlg.GetSelectedColumn(), legendPlacement);
        }
    catch (const std::exception& exc)
        {
        wxMessageBox(wxString::FromUTF8(exc.what()), _(L"Error"), wxOK | wxICON_ERROR, m_frame);
        }
    }

//-------------------------------------------
void WisteriaView::OnInsertCandlestickPlot([[maybe_unused]] wxCommandEvent& event)
    {
    const UndoScope undo{ this, _(L"Insert Candlestick Plot") };
    StagedGraphCanvas staged{ this };

    Wisteria::UI::InsertCandlestickPlotDlg dlg(staged.Get(), &m_reportBuilder, m_frame);
    SetDialogIcon(dlg, L"images/candlestick.svg");
    SetDialogHelpTopic(dlg, L"online/dialogs/graphs-business.html");
    SetupGraphDestinations(dlg);
    if (dlg.ShowModal() != wxID_OK)
        {
        return;
        }
    auto* canvas = dlg.GetDestinationCanvas();
    SyncPageNumber(canvas);

    try
        {
        auto plot = dlg.BuildCandlestickPlot();
        PlaceGraphWithLegend(canvas, plot, std::unique_ptr<Wisteria::GraphItems::GraphItemBase>{},
                             dlg.GetSelectedRow(), dlg.GetSelectedColumn(),
                             Wisteria::UI::LegendPlacement::None);
        staged.Finalize(canvas);
        }
    catch (const std::exception& exc)
        {
        wxMessageBox(wxString::FromUTF8(exc.what()), _(L"Error"), wxOK | wxICON_ERROR, m_frame);
        }
    }

//-------------------------------------------
void WisteriaView::EditCandlestickPlot(const Wisteria::Graphs::Graph2D& graph,
                                       Wisteria::Canvas* canvas, const size_t graphRow,
                                       const size_t graphCol, const bool pasteAsNew) const
    {
    Wisteria::UI::InsertCandlestickPlotDlg dlg(
        canvas, &m_reportBuilder, m_frame,
        pasteAsNew ? _(L"Insert Candlestick Plot") : _(L"Edit Candlestick Plot"), wxID_ANY,
        wxDefaultPosition, wxDefaultSize,
        wxDEFAULT_DIALOG_STYLE | wxCLIP_CHILDREN | wxRESIZE_BORDER,
        pasteAsNew ? Wisteria::UI::InsertItemDlg::EditMode::Insert :
                     Wisteria::UI::InsertItemDlg::EditMode::Edit);
    SetDialogIcon(dlg, L"images/candlestick.svg");
    SetDialogHelpTopic(dlg, L"online/dialogs/graphs-business.html");
    if (!pasteAsNew)
        {
        dlg.SetSelectedCell(graphRow, graphCol);
        }
    dlg.LoadFromGraph(graph);

    if (dlg.ShowModal() != wxID_OK)
        {
        return;
        }

    try
        {
        auto plot = dlg.BuildCandlestickPlot(&graph);
        PlaceGraphWithLegend(canvas, plot, std::unique_ptr<Wisteria::GraphItems::GraphItemBase>{},
                             pasteAsNew ? dlg.GetSelectedRow() : graphRow,
                             pasteAsNew ? dlg.GetSelectedColumn() : graphCol,
                             Wisteria::UI::LegendPlacement::None);
        }
    catch (const std::exception& exc)
        {
        wxMessageBox(wxString::FromUTF8(exc.what()), _(L"Error"), wxOK | wxICON_ERROR, m_frame);
        }
    }

//-------------------------------------------
void WisteriaView::OnInsertSankeyDiagram([[maybe_unused]] wxCommandEvent& event)
    {
    const UndoScope undo{ this, _(L"Insert Sankey Diagram") };
    StagedGraphCanvas staged{ this };

    Wisteria::UI::InsertSankeyDiagramDlg dlg(staged.Get(), &m_reportBuilder, m_frame);
    SetDialogIcon(dlg, L"images/sankey.svg");
    SetDialogHelpTopic(dlg, L"online/dialogs/graphs-basic.html");
    SetupGraphDestinations(dlg);
    if (dlg.ShowModal() != wxID_OK)
        {
        return;
        }
    auto* canvas = dlg.GetDestinationCanvas();
    SyncPageNumber(canvas);

    try
        {
        auto plot = dlg.BuildSankeyDiagram();

        PlaceGraphWithLegend(canvas, plot, std::unique_ptr<Wisteria::GraphItems::GraphItemBase>{},
                             dlg.GetSelectedRow(), dlg.GetSelectedColumn(),
                             Wisteria::UI::LegendPlacement::None);
        staged.Finalize(canvas);
        }
    catch (const std::exception& exc)
        {
        wxMessageBox(wxString::FromUTF8(exc.what()), _(L"Error"), wxOK | wxICON_ERROR, m_frame);
        }
    }

//-------------------------------------------
void WisteriaView::EditSankeyDiagram(const Wisteria::Graphs::Graph2D& graph,
                                     Wisteria::Canvas* canvas, const size_t graphRow,
                                     const size_t graphCol, const bool pasteAsNew) const
    {
    Wisteria::UI::InsertSankeyDiagramDlg dlg(
        canvas, &m_reportBuilder, m_frame,
        pasteAsNew ? _(L"Insert Sankey Diagram") : _(L"Edit Sankey Diagram"), wxID_ANY,
        wxDefaultPosition, wxDefaultSize,
        wxDEFAULT_DIALOG_STYLE | wxCLIP_CHILDREN | wxRESIZE_BORDER,
        pasteAsNew ? Wisteria::UI::InsertItemDlg::EditMode::Insert :
                     Wisteria::UI::InsertItemDlg::EditMode::Edit);
    SetDialogIcon(dlg, L"images/sankey.svg");
    SetDialogHelpTopic(dlg, L"online/dialogs/graphs-basic.html");
    if (!pasteAsNew)
        {
        dlg.SetSelectedCell(graphRow, graphCol);
        }
    dlg.LoadFromGraph(graph);

    if (dlg.ShowModal() != wxID_OK)
        {
        return;
        }

    try
        {
        auto plot = dlg.BuildSankeyDiagram(&graph);

        PlaceGraphWithLegend(canvas, plot, std::unique_ptr<Wisteria::GraphItems::GraphItemBase>{},
                             pasteAsNew ? dlg.GetSelectedRow() : graphRow,
                             pasteAsNew ? dlg.GetSelectedColumn() : graphCol,
                             Wisteria::UI::LegendPlacement::None);
        }
    catch (const std::exception& exc)
        {
        wxMessageBox(wxString::FromUTF8(exc.what()), _(L"Error"), wxOK | wxICON_ERROR, m_frame);
        }
    }

//-------------------------------------------
void WisteriaView::OnInsertBoxPlot([[maybe_unused]] wxCommandEvent& event)
    {
    const UndoScope undo{ this, _(L"Insert Box Plot") };
    StagedGraphCanvas staged{ this };
    auto* doc = dynamic_cast<WisteriaDoc*>(GetDocument());
    if (doc == nullptr)
        {
        wxASSERT_MSG(doc, L"Invalid document connected to view?!");
        return;
        }

    Wisteria::UI::InsertBoxPlotDlg dlg(staged.Get(), &m_reportBuilder, m_frame);
    SetDialogIcon(dlg, L"images/boxplot.svg");
    SetDialogHelpTopic(dlg, L"online/dialogs/graphs-statistical.html");
    SetupGraphDestinations(dlg);
    if (dlg.ShowModal() != wxID_OK)
        {
        return;
        }
    auto* canvas = dlg.GetDestinationCanvas();
    SyncPageNumber(canvas);

    try
        {
        auto plot = dlg.BuildBoxPlot(doc);
        const auto legendPlacement = dlg.GetLegendPlacement();

        PlaceGraphWithLegend(canvas, plot, BuildLegend(dlg, *plot, legendPlacement),
                             dlg.GetSelectedRow(), dlg.GetSelectedColumn(), legendPlacement);
        staged.Finalize(canvas);
        }
    catch (const std::exception& exc)
        {
        wxMessageBox(wxString::FromUTF8(exc.what()), _(L"Error"), wxOK | wxICON_ERROR, m_frame);
        }
    }

//-------------------------------------------
void WisteriaView::EditBoxPlot(Wisteria::Graphs::Graph2D& graph, Wisteria::Canvas* canvas,
                               const size_t graphRow, const size_t graphCol,
                               const bool pasteAsNew) const
    {
    auto* doc = dynamic_cast<WisteriaDoc*>(GetDocument());
    if (doc == nullptr)
        {
        wxASSERT_MSG(doc, L"Invalid document connected to view?!");
        return;
        }

    Wisteria::UI::InsertBoxPlotDlg dlg(canvas, &m_reportBuilder, m_frame,
                                       pasteAsNew ? _(L"Insert Box Plot") : _(L"Edit Box Plot"),
                                       wxID_ANY, wxDefaultPosition, wxDefaultSize,
                                       wxDEFAULT_DIALOG_STYLE | wxCLIP_CHILDREN | wxRESIZE_BORDER,
                                       pasteAsNew ? Wisteria::UI::InsertItemDlg::EditMode::Insert :
                                                    Wisteria::UI::InsertItemDlg::EditMode::Edit);
    SetDialogIcon(dlg, L"images/boxplot.svg");
    SetDialogHelpTopic(dlg, L"online/dialogs/graphs-statistical.html");
    if (!pasteAsNew)
        {
        dlg.SetSelectedCell(graphRow, graphCol);
        }
    dlg.LoadFromGraph(graph);

    if (dlg.ShowModal() != wxID_OK)
        {
        return;
        }

    try
        {
        auto plot = dlg.BuildBoxPlot(doc, &graph);
        const auto legendPlacement = dlg.GetLegendPlacement();

        if (!pasteAsNew)
            {
            ClearGraphAndLegend(canvas, graph, graphRow, graphCol);
            }

        PlaceGraphWithLegend(canvas, plot, BuildLegend(dlg, *plot, legendPlacement),
                             dlg.GetSelectedRow(), dlg.GetSelectedColumn(), legendPlacement);
        }
    catch (const std::exception& exc)
        {
        wxMessageBox(wxString::FromUTF8(exc.what()), _(L"Error"), wxOK | wxICON_ERROR, m_frame);
        }
    }

//-------------------------------------------
void WisteriaView::OnInsertCatBarChart([[maybe_unused]] wxCommandEvent& event)
    {
    const UndoScope undo{ this, _(L"Insert Bar Chart") };
    StagedGraphCanvas staged{ this };
    auto* doc = dynamic_cast<WisteriaDoc*>(GetDocument());
    if (doc == nullptr)
        {
        wxASSERT_MSG(doc, L"Invalid document connected to view?!");
        return;
        }

    Wisteria::UI::InsertCatBarChartDlg dlg(staged.Get(), &m_reportBuilder, m_frame);
    SetDialogIcon(dlg, L"images/barchart.svg");
    SetDialogHelpTopic(dlg, L"online/dialogs/graphs-basic.html");
    SetupGraphDestinations(dlg);
    if (dlg.ShowModal() != wxID_OK)
        {
        return;
        }
    auto* canvas = dlg.GetDestinationCanvas();
    SyncPageNumber(canvas);

    try
        {
        auto plot = dlg.BuildCatBarChart(doc);
        const auto legendPlacement = dlg.GetLegendPlacement();

        PlaceGraphWithLegend(canvas, plot, BuildLegend(dlg, *plot, legendPlacement),
                             dlg.GetSelectedRow(), dlg.GetSelectedColumn(), legendPlacement);
        staged.Finalize(canvas);
        }
    catch (const std::exception& exc)
        {
        wxMessageBox(wxString::FromUTF8(exc.what()), _(L"Error"), wxOK | wxICON_ERROR, m_frame);
        }
    }

//-------------------------------------------
void WisteriaView::EditCatBarChart(Wisteria::Graphs::Graph2D& graph, Wisteria::Canvas* canvas,
                                   const size_t graphRow, const size_t graphCol,
                                   const bool pasteAsNew) const
    {
    auto* doc = dynamic_cast<WisteriaDoc*>(GetDocument());
    if (doc == nullptr)
        {
        wxASSERT_MSG(doc, L"Invalid document connected to view?!");
        return;
        }

    Wisteria::UI::InsertCatBarChartDlg dlg(
        canvas, &m_reportBuilder, m_frame,
        pasteAsNew ? _(L"Insert Bar Chart") : _(L"Edit Bar Chart"), wxID_ANY, wxDefaultPosition,
        wxDefaultSize, wxDEFAULT_DIALOG_STYLE | wxCLIP_CHILDREN | wxRESIZE_BORDER,
        pasteAsNew ? Wisteria::UI::InsertItemDlg::EditMode::Insert :
                     Wisteria::UI::InsertItemDlg::EditMode::Edit);
    SetDialogIcon(dlg, L"images/barchart.svg");
    SetDialogHelpTopic(dlg, L"online/dialogs/graphs-basic.html");
    if (!pasteAsNew)
        {
        dlg.SetSelectedCell(graphRow, graphCol);
        }
    dlg.LoadFromGraph(graph);

    if (dlg.ShowModal() != wxID_OK)
        {
        return;
        }

    try
        {
        auto plot = dlg.BuildCatBarChart(doc, &graph);
        const auto legendPlacement = dlg.GetLegendPlacement();

        if (!pasteAsNew)
            {
            ClearGraphAndLegend(canvas, graph, graphRow, graphCol);
            }

        PlaceGraphWithLegend(canvas, plot, BuildLegend(dlg, *plot, legendPlacement),
                             dlg.GetSelectedRow(), dlg.GetSelectedColumn(), legendPlacement);
        }
    catch (const std::exception& exc)
        {
        wxMessageBox(wxString::FromUTF8(exc.what()), _(L"Error"), wxOK | wxICON_ERROR, m_frame);
        }
    }

//-------------------------------------------
void WisteriaView::OnInsertLikertChart([[maybe_unused]] wxCommandEvent& event)
    {
    const UndoScope undo{ this, _(L"Insert Likert Chart") };
    StagedGraphCanvas staged{ this };

    Wisteria::UI::InsertLikertDlg dlg(staged.Get(), &m_reportBuilder, m_frame);
    SetDialogIcon(dlg, L"images/likert7.svg");
    SetDialogHelpTopic(dlg, L"online/dialogs/graphs-survey.html");
    SetupGraphDestinations(dlg);
    if (dlg.ShowModal() != wxID_OK)
        {
        return;
        }
    auto* canvas = dlg.GetDestinationCanvas();
    SyncPageNumber(canvas);

    try
        {
        auto plot = dlg.BuildLikertChart();
        const auto legendPlacement = dlg.GetLegendPlacement();

        PlaceGraphWithLegend(canvas, plot, BuildLegend(dlg, *plot, legendPlacement),
                             dlg.GetSelectedRow(), dlg.GetSelectedColumn(), legendPlacement);
        staged.Finalize(canvas);
        }
    catch (const std::exception& exc)
        {
        wxMessageBox(wxString::FromUTF8(exc.what()), _(L"Error"), wxOK | wxICON_ERROR, m_frame);
        }
    }

//-------------------------------------------
void WisteriaView::EditLikertChart(const Wisteria::Graphs::Graph2D& graph, Wisteria::Canvas* canvas,
                                   const size_t graphRow, const size_t graphCol,
                                   const bool pasteAsNew) const
    {
    Wisteria::UI::InsertLikertDlg dlg(canvas, &m_reportBuilder, m_frame,
                                      pasteAsNew ? _(L"Insert Likert Chart") :
                                                   _(L"Edit Likert Chart"),
                                      wxID_ANY, wxDefaultPosition, wxDefaultSize,
                                      wxDEFAULT_DIALOG_STYLE | wxCLIP_CHILDREN | wxRESIZE_BORDER,
                                      pasteAsNew ? Wisteria::UI::InsertItemDlg::EditMode::Insert :
                                                   Wisteria::UI::InsertItemDlg::EditMode::Edit);
    SetDialogIcon(dlg, L"images/likert7.svg");
    SetDialogHelpTopic(dlg, L"online/dialogs/graphs-survey.html");
    if (!pasteAsNew)
        {
        dlg.SetSelectedCell(graphRow, graphCol);
        }
    dlg.LoadFromGraph(graph);

    if (dlg.ShowModal() != wxID_OK)
        {
        return;
        }

    try
        {
        auto plot = dlg.BuildLikertChart(&graph);
        const auto legendPlacement = dlg.GetLegendPlacement();

        if (!pasteAsNew)
            {
            ClearGraphAndLegend(canvas, graph, graphRow, graphCol);
            }

        PlaceGraphWithLegend(canvas, plot, BuildLegend(dlg, *plot, legendPlacement),
                             dlg.GetSelectedRow(), dlg.GetSelectedColumn(), legendPlacement);
        }
    catch (const std::exception& exc)
        {
        wxMessageBox(wxString::FromUTF8(exc.what()), _(L"Error"), wxOK | wxICON_ERROR, m_frame);
        }
    }

//-------------------------------------------
void WisteriaView::OnInsertHeatMap([[maybe_unused]] wxCommandEvent& event)
    {
    const UndoScope undo{ this, _(L"Insert Heat Map") };
    StagedGraphCanvas staged{ this };

    Wisteria::UI::InsertHeatMapDlg dlg(staged.Get(), &m_reportBuilder, m_frame);
    SetDialogIcon(dlg, L"images/heatmap.svg");
    SetDialogHelpTopic(dlg, L"online/dialogs/graphs-statistical.html");
    SetupGraphDestinations(dlg);
    if (dlg.ShowModal() != wxID_OK)
        {
        return;
        }
    auto* canvas = dlg.GetDestinationCanvas();
    SyncPageNumber(canvas);

    try
        {
        auto plot = dlg.BuildHeatMap();
        const auto legendPlacement = dlg.GetLegendPlacement();

        PlaceGraphWithLegend(canvas, plot, BuildLegend(dlg, *plot, legendPlacement),
                             dlg.GetSelectedRow(), dlg.GetSelectedColumn(), legendPlacement);
        staged.Finalize(canvas);
        }
    catch (const std::exception& exc)
        {
        wxMessageBox(wxString::FromUTF8(exc.what()), _(L"Error"), wxOK | wxICON_ERROR, m_frame);
        }
    }

//-------------------------------------------
void WisteriaView::EditHeatMap(const Wisteria::Graphs::Graph2D& graph, Wisteria::Canvas* canvas,
                               const size_t graphRow, const size_t graphCol,
                               const bool pasteAsNew) const
    {
    Wisteria::UI::InsertHeatMapDlg dlg(canvas, &m_reportBuilder, m_frame,
                                       pasteAsNew ? _(L"Insert Heat Map") : _(L"Edit Heat Map"),
                                       wxID_ANY, wxDefaultPosition, wxDefaultSize,
                                       wxDEFAULT_DIALOG_STYLE | wxCLIP_CHILDREN | wxRESIZE_BORDER,
                                       pasteAsNew ? Wisteria::UI::InsertItemDlg::EditMode::Insert :
                                                    Wisteria::UI::InsertItemDlg::EditMode::Edit);
    SetDialogIcon(dlg, L"images/heatmap.svg");
    SetDialogHelpTopic(dlg, L"online/dialogs/graphs-statistical.html");
    if (!pasteAsNew)
        {
        dlg.SetSelectedCell(graphRow, graphCol);
        }
    dlg.LoadFromGraph(graph);

    if (dlg.ShowModal() != wxID_OK)
        {
        return;
        }

    try
        {
        auto plot = dlg.BuildHeatMap(&graph);
        const auto legendPlacement = dlg.GetLegendPlacement();

        if (!pasteAsNew)
            {
            ClearGraphAndLegend(canvas, graph, graphRow, graphCol);
            }

        PlaceGraphWithLegend(canvas, plot, BuildLegend(dlg, *plot, legendPlacement),
                             dlg.GetSelectedRow(), dlg.GetSelectedColumn(), legendPlacement);
        }
    catch (const std::exception& exc)
        {
        wxMessageBox(wxString::FromUTF8(exc.what()), _(L"Error"), wxOK | wxICON_ERROR, m_frame);
        }
    }

//-------------------------------------------
void WisteriaView::OnInsertMatrixHeatMap([[maybe_unused]] wxCommandEvent& event)
    {
    const UndoScope undo{ this, _(L"Insert Matrix Heat Map") };
    StagedGraphCanvas staged{ this };

    Wisteria::UI::InsertMatrixHeatMapDlg dlg(staged.Get(), &m_reportBuilder, m_frame);
    SetDialogIcon(dlg, L"images/matrix-heatmap.svg");
    SetDialogHelpTopic(dlg, L"online/dialogs/graphs-statistical.html");
    SetupGraphDestinations(dlg);
    if (dlg.ShowModal() != wxID_OK)
        {
        return;
        }
    auto* canvas = dlg.GetDestinationCanvas();
    SyncPageNumber(canvas);

    try
        {
        auto plot = dlg.BuildMatrixHeatMap();
        const auto legendPlacement = dlg.GetLegendPlacement();

        PlaceGraphWithLegend(canvas, plot, BuildLegend(dlg, *plot, legendPlacement),
                             dlg.GetSelectedRow(), dlg.GetSelectedColumn(), legendPlacement);
        staged.Finalize(canvas);
        }
    catch (const std::exception& exc)
        {
        wxMessageBox(wxString::FromUTF8(exc.what()), _(L"Error"), wxOK | wxICON_ERROR, m_frame);
        }
    }

//-------------------------------------------
void WisteriaView::EditMatrixHeatMap(const Wisteria::Graphs::Graph2D& graph,
                                     Wisteria::Canvas* canvas, const size_t graphRow,
                                     const size_t graphCol, const bool pasteAsNew) const
    {
    Wisteria::UI::InsertMatrixHeatMapDlg dlg(
        canvas, &m_reportBuilder, m_frame,
        pasteAsNew ? _(L"Insert Matrix Heat Map") : _(L"Edit Matrix Heat Map"), wxID_ANY,
        wxDefaultPosition, wxDefaultSize,
        wxDEFAULT_DIALOG_STYLE | wxCLIP_CHILDREN | wxRESIZE_BORDER,
        pasteAsNew ? Wisteria::UI::InsertItemDlg::EditMode::Insert :
                     Wisteria::UI::InsertItemDlg::EditMode::Edit);
    SetDialogIcon(dlg, L"images/matrix-heatmap.svg");
    SetDialogHelpTopic(dlg, L"online/dialogs/graphs-statistical.html");
    if (!pasteAsNew)
        {
        dlg.SetSelectedCell(graphRow, graphCol);
        }
    dlg.LoadFromGraph(graph);

    if (dlg.ShowModal() != wxID_OK)
        {
        return;
        }

    try
        {
        auto plot = dlg.BuildMatrixHeatMap(&graph);
        const auto legendPlacement = dlg.GetLegendPlacement();

        if (!pasteAsNew)
            {
            ClearGraphAndLegend(canvas, graph, graphRow, graphCol);
            }

        PlaceGraphWithLegend(canvas, plot, BuildLegend(dlg, *plot, legendPlacement),
                             dlg.GetSelectedRow(), dlg.GetSelectedColumn(), legendPlacement);
        }
    catch (const std::exception& exc)
        {
        wxMessageBox(wxString::FromUTF8(exc.what()), _(L"Error"), wxOK | wxICON_ERROR, m_frame);
        }
    }

//-------------------------------------------
void WisteriaView::OnInsertHistogram([[maybe_unused]] wxCommandEvent& event)
    {
    const UndoScope undo{ this, _(L"Insert Histogram") };
    StagedGraphCanvas staged{ this };

    Wisteria::UI::InsertHistogramDlg dlg(staged.Get(), &m_reportBuilder, m_frame);
    SetDialogIcon(dlg, L"images/histogram.svg");
    SetDialogHelpTopic(dlg, L"online/dialogs/graphs-statistical.html");
    SetupGraphDestinations(dlg);
    if (dlg.ShowModal() != wxID_OK)
        {
        return;
        }
    auto* canvas = dlg.GetDestinationCanvas();
    SyncPageNumber(canvas);

    try
        {
        auto plot = dlg.BuildHistogram();
        const auto legendPlacement = dlg.GetLegendPlacement();

        PlaceGraphWithLegend(canvas, plot, BuildLegend(dlg, *plot, legendPlacement),
                             dlg.GetSelectedRow(), dlg.GetSelectedColumn(), legendPlacement);
        staged.Finalize(canvas);
        }
    catch (const std::exception& exc)
        {
        wxMessageBox(wxString::FromUTF8(exc.what()), _(L"Error"), wxOK | wxICON_ERROR, m_frame);
        }
    }

//-------------------------------------------
void WisteriaView::EditHistogram(const Wisteria::Graphs::Graph2D& graph, Wisteria::Canvas* canvas,
                                 const size_t graphRow, const size_t graphCol,
                                 const bool pasteAsNew) const
    {
    Wisteria::UI::InsertHistogramDlg dlg(
        canvas, &m_reportBuilder, m_frame,
        pasteAsNew ? _(L"Insert Histogram") : _(L"Edit Histogram"), wxID_ANY, wxDefaultPosition,
        wxDefaultSize, wxDEFAULT_DIALOG_STYLE | wxCLIP_CHILDREN | wxRESIZE_BORDER,
        pasteAsNew ? Wisteria::UI::InsertItemDlg::EditMode::Insert :
                     Wisteria::UI::InsertItemDlg::EditMode::Edit);
    SetDialogIcon(dlg, L"images/histogram.svg");
    SetDialogHelpTopic(dlg, L"online/dialogs/graphs-statistical.html");
    if (!pasteAsNew)
        {
        dlg.SetSelectedCell(graphRow, graphCol);
        }
    dlg.LoadFromGraph(graph);

    if (dlg.ShowModal() != wxID_OK)
        {
        return;
        }

    try
        {
        auto plot = dlg.BuildHistogram(&graph);
        const auto legendPlacement = dlg.GetLegendPlacement();

        if (!pasteAsNew)
            {
            ClearGraphAndLegend(canvas, graph, graphRow, graphCol);
            }

        PlaceGraphWithLegend(canvas, plot, BuildLegend(dlg, *plot, legendPlacement),
                             dlg.GetSelectedRow(), dlg.GetSelectedColumn(), legendPlacement);
        }
    catch (const std::exception& exc)
        {
        wxMessageBox(wxString::FromUTF8(exc.what()), _(L"Error"), wxOK | wxICON_ERROR, m_frame);
        }
    }

//-------------------------------------------
void WisteriaView::OnInsertCurriculumMap([[maybe_unused]] wxCommandEvent& event)
    {
    const UndoScope undo{ this, _(L"Insert Curriculum Map") };
    StagedGraphCanvas staged{ this };

    Wisteria::UI::InsertCurriculumMapDlg dlg(staged.Get(), &m_reportBuilder, m_frame);
    SetDialogIcon(dlg, L"images/curriculum-map.svg");
    SetDialogHelpTopic(dlg, L"online/dialogs/graphs-education-social-sports.html");
    SetupGraphDestinations(dlg);
    if (dlg.ShowModal() != wxID_OK)
        {
        return;
        }
    auto* canvas = dlg.GetDestinationCanvas();
    SyncPageNumber(canvas);

    try
        {
        auto plot = dlg.BuildCurriculumMap();
        const auto legendPlacement = dlg.GetLegendPlacement();

        PlaceGraphWithLegend(canvas, plot, BuildLegend(dlg, *plot, legendPlacement),
                             dlg.GetSelectedRow(), dlg.GetSelectedColumn(), legendPlacement);
        staged.Finalize(canvas);
        }
    catch (const std::exception& exc)
        {
        wxMessageBox(wxString::FromUTF8(exc.what()), _(L"Error"), wxOK | wxICON_ERROR, m_frame);
        }
    }

//-------------------------------------------
void WisteriaView::EditCurriculumMap(const Wisteria::Graphs::Graph2D& graph,
                                     Wisteria::Canvas* canvas, const size_t graphRow,
                                     const size_t graphCol, const bool pasteAsNew) const
    {
    Wisteria::UI::InsertCurriculumMapDlg dlg(
        canvas, &m_reportBuilder, m_frame,
        pasteAsNew ? _(L"Insert Curriculum Map") : _(L"Edit Curriculum Map"), wxID_ANY,
        wxDefaultPosition, wxDefaultSize,
        wxDEFAULT_DIALOG_STYLE | wxCLIP_CHILDREN | wxRESIZE_BORDER,
        pasteAsNew ? Wisteria::UI::InsertItemDlg::EditMode::Insert :
                     Wisteria::UI::InsertItemDlg::EditMode::Edit);
    SetDialogIcon(dlg, L"images/curriculum-map.svg");
    SetDialogHelpTopic(dlg, L"online/dialogs/graphs-education-social-sports.html");
    if (!pasteAsNew)
        {
        dlg.SetSelectedCell(graphRow, graphCol);
        }
    dlg.LoadFromGraph(graph);

    if (dlg.ShowModal() != wxID_OK)
        {
        return;
        }

    try
        {
        auto plot = dlg.BuildCurriculumMap(&graph);
        const auto legendPlacement = dlg.GetLegendPlacement();

        if (!pasteAsNew)
            {
            ClearGraphAndLegend(canvas, graph, graphRow, graphCol);
            }

        PlaceGraphWithLegend(canvas, plot, BuildLegend(dlg, *plot, legendPlacement),
                             dlg.GetSelectedRow(), dlg.GetSelectedColumn(), legendPlacement);
        }
    catch (const std::exception& exc)
        {
        wxMessageBox(wxString::FromUTF8(exc.what()), _(L"Error"), wxOK | wxICON_ERROR, m_frame);
        }
    }

//-------------------------------------------
void WisteriaView::OnInsertScaleChart([[maybe_unused]] wxCommandEvent& event)
    {
    const UndoScope undo{ this, _(L"Insert Scale Chart") };
    StagedGraphCanvas staged{ this };

    Wisteria::UI::InsertScaleChartDlg dlg(staged.Get(), &m_reportBuilder, m_frame);
    SetDialogIcon(dlg, L"images/scale.svg");
    SetDialogHelpTopic(dlg, L"online/dialogs/graphs-education-social-sports.html");
    SetupGraphDestinations(dlg);
    if (dlg.ShowModal() != wxID_OK)
        {
        return;
        }
    auto* canvas = dlg.GetDestinationCanvas();
    SyncPageNumber(canvas);

    try
        {
        auto plot = dlg.BuildScaleChart();
        const auto legendPlacement = dlg.GetLegendPlacement();

        PlaceGraphWithLegend(canvas, plot, BuildLegend(dlg, *plot, legendPlacement),
                             dlg.GetSelectedRow(), dlg.GetSelectedColumn(), legendPlacement);
        staged.Finalize(canvas);
        }
    catch (const std::exception& exc)
        {
        wxMessageBox(wxString::FromUTF8(exc.what()), _(L"Error"), wxOK | wxICON_ERROR, m_frame);
        }
    }

//-------------------------------------------
void WisteriaView::EditScaleChart(const Wisteria::Graphs::Graph2D& graph, Wisteria::Canvas* canvas,
                                  const size_t graphRow, const size_t graphCol,
                                  const bool pasteAsNew) const
    {
    Wisteria::UI::InsertScaleChartDlg dlg(
        canvas, &m_reportBuilder, m_frame,
        pasteAsNew ? _(L"Insert Scale Chart") : _(L"Edit Scale Chart"), wxID_ANY, wxDefaultPosition,
        wxDefaultSize, wxDEFAULT_DIALOG_STYLE | wxCLIP_CHILDREN | wxRESIZE_BORDER,
        pasteAsNew ? Wisteria::UI::InsertItemDlg::EditMode::Insert :
                     Wisteria::UI::InsertItemDlg::EditMode::Edit);
    SetDialogIcon(dlg, L"images/scale.svg");
    SetDialogHelpTopic(dlg, L"online/dialogs/graphs-education-social-sports.html");
    if (!pasteAsNew)
        {
        dlg.SetSelectedCell(graphRow, graphCol);
        }
    dlg.LoadFromGraph(graph);

    if (dlg.ShowModal() != wxID_OK)
        {
        return;
        }

    try
        {
        auto plot = dlg.BuildScaleChart(&graph);
        const auto legendPlacement = dlg.GetLegendPlacement();

        if (!pasteAsNew)
            {
            ClearGraphAndLegend(canvas, graph, graphRow, graphCol);
            }

        PlaceGraphWithLegend(canvas, plot, BuildLegend(dlg, *plot, legendPlacement),
                             dlg.GetSelectedRow(), dlg.GetSelectedColumn(), legendPlacement);
        }
    catch (const std::exception& exc)
        {
        wxMessageBox(wxString::FromUTF8(exc.what()), _(L"Error"), wxOK | wxICON_ERROR, m_frame);
        }
    }

//-------------------------------------------
void WisteriaView::OnInsertWordCloud([[maybe_unused]] wxCommandEvent& event)
    {
    const UndoScope undo{ this, _(L"Insert Word Cloud") };
    StagedGraphCanvas staged{ this };

    Wisteria::UI::InsertWordCloudDlg dlg(staged.Get(), &m_reportBuilder, m_frame);
    SetDialogIcon(dlg, L"images/wordcloud.svg");
    SetDialogHelpTopic(dlg, L"online/dialogs/graphs-survey.html");
    SetupGraphDestinations(dlg);
    if (dlg.ShowModal() != wxID_OK)
        {
        return;
        }
    auto* canvas = dlg.GetDestinationCanvas();
    SyncPageNumber(canvas);

    try
        {
        auto plot = dlg.BuildWordCloud();

        // word clouds do not support legends
        PlaceGraphWithLegend(canvas, plot, std::unique_ptr<Wisteria::GraphItems::GraphItemBase>{},
                             dlg.GetSelectedRow(), dlg.GetSelectedColumn(),
                             Wisteria::UI::LegendPlacement::None);
        staged.Finalize(canvas);
        }
    catch (const std::exception& exc)
        {
        wxMessageBox(wxString::FromUTF8(exc.what()), _(L"Error"), wxOK | wxICON_ERROR, m_frame);
        }
    }

//-------------------------------------------
void WisteriaView::OnInsertChoroplethMap([[maybe_unused]] wxCommandEvent& event)
    {
    const UndoScope undo{ this, _(L"Insert Choropleth Map") };
    StagedGraphCanvas staged{ this };

    Wisteria::UI::InsertChoroplethMapDlg dlg(staged.Get(), &m_reportBuilder, m_frame);
    SetDialogIcon(dlg, L"images/choropleth.svg");
    SetDialogHelpTopic(dlg, L"online/dialogs/graphs-basic.html");
    SetupGraphDestinations(dlg);
    if (dlg.ShowModal() != wxID_OK)
        {
        return;
        }
    auto* canvas = dlg.GetDestinationCanvas();
    SyncPageNumber(canvas);

    try
        {
        auto plot = dlg.BuildChoroplethMap();

        // uses a specialized legend
        const bool wantsLegend = dlg.IsMappingData() || dlg.IsUsingProportionalSymbols();
        const auto legendPlacement =
            wantsLegend ? dlg.GetLegendPlacement() : Wisteria::UI::LegendPlacement::None;

        auto legendObject =
            BuildLegend(dlg, legendPlacement,
                        [&plot, &dlg](const Wisteria::Graphs::LegendOptions& options)
                            -> std::unique_ptr<Wisteria::GraphItems::GraphItemBase>
                        {
                            return dlg.GetSymbolColumn().empty() ?
                                       std::unique_ptr<Wisteria::GraphItems::GraphItemBase>(
                                           plot->CreateLegend(options)) :
                                       std::unique_ptr<Wisteria::GraphItems::GraphItemBase>(
                                           plot->CreateChoroplethLegend(options));
                        });

        PlaceGraphWithLegend(canvas, plot, std::move(legendObject), dlg.GetSelectedRow(),
                             dlg.GetSelectedColumn(), legendPlacement);
        staged.Finalize(canvas);
        }
    catch (const std::exception& exc)
        {
        wxMessageBox(wxString::FromUTF8(exc.what()), _(L"Error"), wxOK | wxICON_ERROR, m_frame);
        }
    }

//-------------------------------------------
void WisteriaView::EditChoroplethMap(const Wisteria::Graphs::Graph2D& graph,
                                     Wisteria::Canvas* canvas, const size_t graphRow,
                                     const size_t graphCol, const bool pasteAsNew) const
    {
    Wisteria::UI::InsertChoroplethMapDlg dlg(
        canvas, &m_reportBuilder, m_frame,
        pasteAsNew ? _(L"Insert Choropleth Map") : _(L"Edit Choropleth Map"), wxID_ANY,
        wxDefaultPosition, wxDefaultSize,
        wxDEFAULT_DIALOG_STYLE | wxCLIP_CHILDREN | wxRESIZE_BORDER,
        pasteAsNew ? Wisteria::UI::InsertItemDlg::EditMode::Insert :
                     Wisteria::UI::InsertItemDlg::EditMode::Edit);
    SetDialogIcon(dlg, L"images/choropleth.svg");
    SetDialogHelpTopic(dlg, L"online/dialogs/graphs-basic.html");
    if (!pasteAsNew)
        {
        dlg.SetSelectedCell(graphRow, graphCol);
        }
    dlg.LoadFromGraph(graph);

    if (dlg.ShowModal() != wxID_OK)
        {
        return;
        }

    try
        {
        auto plot = dlg.BuildChoroplethMap(&graph);

        const bool wantsLegend = dlg.IsMappingData() || dlg.IsUsingProportionalSymbols();
        const auto legendPlacement =
            wantsLegend ? dlg.GetLegendPlacement() : Wisteria::UI::LegendPlacement::None;
        const wxString newSymbolColumn = dlg.GetSymbolColumn();

        auto legendObject =
            BuildLegend(dlg, legendPlacement,
                        [&plot, &newSymbolColumn](const Wisteria::Graphs::LegendOptions& options)
                            -> std::unique_ptr<Wisteria::GraphItems::GraphItemBase>
                        {
                            return newSymbolColumn.empty() ?
                                       std::unique_ptr<Wisteria::GraphItems::GraphItemBase>(
                                           plot->CreateLegend(options)) :
                                       std::unique_ptr<Wisteria::GraphItems::GraphItemBase>(
                                           plot->CreateChoroplethLegend(options));
                        });

        if (!pasteAsNew)
            {
            ClearGraphAndLegend(canvas, graph, graphRow, graphCol);
            }
        PlaceGraphWithLegend(canvas, plot, std::move(legendObject), dlg.GetSelectedRow(),
                             dlg.GetSelectedColumn(), legendPlacement);
        }
    catch (const std::exception& exc)
        {
        wxMessageBox(wxString::FromUTF8(exc.what()), _(L"Error"), wxOK | wxICON_ERROR, m_frame);
        }
    }

//-------------------------------------------
void WisteriaView::EditWordCloud(const Wisteria::Graphs::Graph2D& graph, Wisteria::Canvas* canvas,
                                 const size_t graphRow, const size_t graphCol,
                                 const bool pasteAsNew) const
    {
    Wisteria::UI::InsertWordCloudDlg dlg(
        canvas, &m_reportBuilder, m_frame,
        pasteAsNew ? _(L"Insert Word Cloud") : _(L"Edit Word Cloud"), wxID_ANY, wxDefaultPosition,
        wxDefaultSize, wxDEFAULT_DIALOG_STYLE | wxCLIP_CHILDREN | wxRESIZE_BORDER,
        pasteAsNew ? Wisteria::UI::InsertItemDlg::EditMode::Insert :
                     Wisteria::UI::InsertItemDlg::EditMode::Edit);
    SetDialogIcon(dlg, L"images/wordcloud.svg");
    SetDialogHelpTopic(dlg, L"online/dialogs/graphs-survey.html");
    if (!pasteAsNew)
        {
        dlg.SetSelectedCell(graphRow, graphCol);
        }
    dlg.LoadFromGraph(graph);

    if (dlg.ShowModal() != wxID_OK)
        {
        return;
        }

    try
        {
        auto plot = dlg.BuildWordCloud(&graph);

        // word clouds do not support legends; clear old graph directly
        if (!pasteAsNew)
            {
            canvas->SetFixedObject(graphRow, graphCol, nullptr);
            }
        PlaceGraphWithLegend(canvas, plot, std::unique_ptr<Wisteria::GraphItems::GraphItemBase>{},
                             dlg.GetSelectedRow(), dlg.GetSelectedColumn(),
                             Wisteria::UI::LegendPlacement::None);
        }
    catch (const std::exception& exc)
        {
        wxMessageBox(wxString::FromUTF8(exc.what()), _(L"Error"), wxOK | wxICON_ERROR, m_frame);
        }
    }

//-------------------------------------------
void WisteriaView::OnInsertWLSparkline([[maybe_unused]] wxCommandEvent& event)
    {
    const UndoScope undo{ this, _(L"Insert Win/Loss Sparkline") };
    StagedGraphCanvas staged{ this };

    Wisteria::UI::InsertWLSparklineDlg dlg(staged.Get(), &m_reportBuilder, m_frame);
    SetDialogIcon(dlg, L"images/sparkline.svg");
    SetDialogHelpTopic(dlg, L"online/dialogs/graphs-education-social-sports.html");
    SetupGraphDestinations(dlg);
    if (dlg.ShowModal() != wxID_OK)
        {
        return;
        }
    auto* canvas = dlg.GetDestinationCanvas();
    SyncPageNumber(canvas);

    try
        {
        auto plot = dlg.BuildWinLossSparkline();
        const auto legendPlacement = dlg.GetLegendPlacement();

        PlaceGraphWithLegend(canvas, plot, BuildLegend(dlg, *plot, legendPlacement),
                             dlg.GetSelectedRow(), dlg.GetSelectedColumn(), legendPlacement);
        staged.Finalize(canvas);
        }
    catch (const std::exception& exc)
        {
        wxMessageBox(wxString::FromUTF8(exc.what()), _(L"Error"), wxOK | wxICON_ERROR, m_frame);
        }
    }

//-------------------------------------------
void WisteriaView::EditWLSparkline(const Wisteria::Graphs::Graph2D& graph, Wisteria::Canvas* canvas,
                                   const size_t graphRow, const size_t graphCol,
                                   const bool pasteAsNew) const
    {
    Wisteria::UI::InsertWLSparklineDlg dlg(
        canvas, &m_reportBuilder, m_frame,
        pasteAsNew ? _(L"Insert Win/Loss Sparkline") : _(L"Edit Win/Loss Sparkline"), wxID_ANY,
        wxDefaultPosition, wxDefaultSize,
        wxDEFAULT_DIALOG_STYLE | wxCLIP_CHILDREN | wxRESIZE_BORDER,
        pasteAsNew ? Wisteria::UI::InsertItemDlg::EditMode::Insert :
                     Wisteria::UI::InsertItemDlg::EditMode::Edit);
    SetDialogIcon(dlg, L"images/sparkline.svg");
    SetDialogHelpTopic(dlg, L"online/dialogs/graphs-education-social-sports.html");
    if (!pasteAsNew)
        {
        dlg.SetSelectedCell(graphRow, graphCol);
        }
    dlg.LoadFromGraph(graph);

    if (dlg.ShowModal() != wxID_OK)
        {
        return;
        }

    try
        {
        auto plot = dlg.BuildWinLossSparkline(&graph);
        const auto legendPlacement = dlg.GetLegendPlacement();

        if (!pasteAsNew)
            {
            ClearGraphAndLegend(canvas, graph, graphRow, graphCol);
            }

        PlaceGraphWithLegend(canvas, plot, BuildLegend(dlg, *plot, legendPlacement),
                             dlg.GetSelectedRow(), dlg.GetSelectedColumn(), legendPlacement);
        }
    catch (const std::exception& exc)
        {
        wxMessageBox(wxString::FromUTF8(exc.what()), _(L"Error"), wxOK | wxICON_ERROR, m_frame);
        }
    }

//-------------------------------------------
void WisteriaView::OnInsertStemAndLeaf([[maybe_unused]] wxCommandEvent& event)
    {
    const UndoScope undo{ this, _(L"Insert Stem-and-Leaf Plot") };
    StagedGraphCanvas staged{ this };

    Wisteria::UI::InsertStemAndLeafDlg dlg(staged.Get(), &m_reportBuilder, m_frame);
    SetDialogIcon(dlg, L"images/stem-leaf.svg");
    SetDialogHelpTopic(dlg, L"online/dialogs/graphs-statistical.html");
    SetupGraphDestinations(dlg);
    if (dlg.ShowModal() != wxID_OK)
        {
        return;
        }
    auto* canvas = dlg.GetDestinationCanvas();
    SyncPageNumber(canvas);

    try
        {
        auto plot = dlg.BuildStemAndLeafPlot();
        const auto legendPlacement = dlg.GetLegendPlacement();

        PlaceGraphWithLegend(canvas, plot, BuildLegend(dlg, *plot, legendPlacement),
                             dlg.GetSelectedRow(), dlg.GetSelectedColumn(), legendPlacement);
        staged.Finalize(canvas);
        }
    catch (const std::exception& exc)
        {
        wxMessageBox(wxString::FromUTF8(exc.what()), _(L"Error"), wxOK | wxICON_ERROR, m_frame);
        }
    }

//-------------------------------------------
void WisteriaView::EditStemAndLeaf(const Wisteria::Graphs::Graph2D& graph, Wisteria::Canvas* canvas,
                                   const size_t graphRow, const size_t graphCol,
                                   const bool pasteAsNew) const
    {
    Wisteria::UI::InsertStemAndLeafDlg dlg(
        canvas, &m_reportBuilder, m_frame,
        pasteAsNew ? _(L"Insert Stem-and-Leaf Plot") : _(L"Edit Stem-and-Leaf Plot"), wxID_ANY,
        wxDefaultPosition, wxDefaultSize,
        wxDEFAULT_DIALOG_STYLE | wxCLIP_CHILDREN | wxRESIZE_BORDER,
        pasteAsNew ? Wisteria::UI::InsertItemDlg::EditMode::Insert :
                     Wisteria::UI::InsertItemDlg::EditMode::Edit);
    SetDialogIcon(dlg, L"images/stem-leaf.svg");
    SetDialogHelpTopic(dlg, L"online/dialogs/graphs-statistical.html");
    if (!pasteAsNew)
        {
        dlg.SetSelectedCell(graphRow, graphCol);
        }
    dlg.LoadFromGraph(graph);

    if (dlg.ShowModal() != wxID_OK)
        {
        return;
        }

    try
        {
        auto plot = dlg.BuildStemAndLeafPlot(&graph);
        const auto legendPlacement = dlg.GetLegendPlacement();

        if (!pasteAsNew)
            {
            ClearGraphAndLegend(canvas, graph, graphRow, graphCol);
            }

        PlaceGraphWithLegend(canvas, plot, BuildLegend(dlg, *plot, legendPlacement),
                             dlg.GetSelectedRow(), dlg.GetSelectedColumn(), legendPlacement);
        }
    catch (const std::exception& exc)
        {
        wxMessageBox(wxString::FromUTF8(exc.what()), _(L"Error"), wxOK | wxICON_ERROR, m_frame);
        }
    }

//-------------------------------------------
void WisteriaView::OnInsertPieChart([[maybe_unused]] wxCommandEvent& event)
    {
    const UndoScope undo{ this, _(L"Insert Pie Chart") };
    StagedGraphCanvas staged{ this };
    auto* doc = dynamic_cast<WisteriaDoc*>(GetDocument());
    if (doc == nullptr)
        {
        wxASSERT_MSG(doc, L"Invalid document connected to view?!");
        return;
        }

    Wisteria::UI::InsertPieChartDlg dlg(staged.Get(), &m_reportBuilder, m_frame);
    SetDialogIcon(dlg, L"images/piechart.svg");
    SetDialogHelpTopic(dlg, L"online/dialogs/graphs-basic.html");
    SetupGraphDestinations(dlg);
    if (dlg.ShowModal() != wxID_OK)
        {
        return;
        }
    auto* canvas = dlg.GetDestinationCanvas();
    SyncPageNumber(canvas);

    try
        {
        auto plot = dlg.BuildPieChart(doc);
        const auto legendPlacement = dlg.GetLegendPlacement();

        PlaceGraphWithLegend(canvas, plot, BuildLegend(dlg, *plot, legendPlacement),
                             dlg.GetSelectedRow(), dlg.GetSelectedColumn(), legendPlacement);
        staged.Finalize(canvas);
        }
    catch (const std::exception& exc)
        {
        wxMessageBox(wxString::FromUTF8(exc.what()), _(L"Error"), wxOK | wxICON_ERROR, m_frame);
        }
    }

//-------------------------------------------
void WisteriaView::EditPieChart(const Wisteria::Graphs::Graph2D& graph, Wisteria::Canvas* canvas,
                                const size_t graphRow, const size_t graphCol,
                                const bool pasteAsNew) const
    {
    auto* doc = dynamic_cast<WisteriaDoc*>(GetDocument());
    if (doc == nullptr)
        {
        wxASSERT_MSG(doc, L"Invalid document connected to view?!");
        return;
        }

    Wisteria::UI::InsertPieChartDlg dlg(canvas, &m_reportBuilder, m_frame,
                                        pasteAsNew ? _(L"Insert Pie Chart") : _(L"Edit Pie Chart"),
                                        wxID_ANY, wxDefaultPosition, wxDefaultSize,
                                        wxDEFAULT_DIALOG_STYLE | wxCLIP_CHILDREN | wxRESIZE_BORDER,
                                        pasteAsNew ? Wisteria::UI::InsertItemDlg::EditMode::Insert :
                                                     Wisteria::UI::InsertItemDlg::EditMode::Edit);
    SetDialogIcon(dlg, L"images/piechart.svg");
    SetDialogHelpTopic(dlg, L"online/dialogs/graphs-basic.html");
    if (!pasteAsNew)
        {
        dlg.SetSelectedCell(graphRow, graphCol);
        }
    dlg.LoadFromGraph(graph);

    if (dlg.ShowModal() != wxID_OK)
        {
        return;
        }

    try
        {
        auto plot = dlg.BuildPieChart(doc, &graph);
        const auto legendPlacement = dlg.GetLegendPlacement();

        if (!pasteAsNew)
            {
            ClearGraphAndLegend(canvas, graph, graphRow, graphCol);
            }

        PlaceGraphWithLegend(canvas, plot, BuildLegend(dlg, *plot, legendPlacement),
                             dlg.GetSelectedRow(), dlg.GetSelectedColumn(), legendPlacement);
        }
    catch (const std::exception& exc)
        {
        wxMessageBox(wxString::FromUTF8(exc.what()), _(L"Error"), wxOK | wxICON_ERROR, m_frame);
        }
    }

//-------------------------------------------
void WisteriaView::OnInsertWaffleChart([[maybe_unused]] wxCommandEvent& event)
    {
    const UndoScope undo{ this, _(L"Insert Waffle Chart") };
    StagedGraphCanvas staged{ this };

    Wisteria::UI::InsertWaffleChartDlg dlg(staged.Get(), &m_reportBuilder, m_frame);
    SetDialogIcon(dlg, L"images/waffle.svg");
    SetDialogHelpTopic(dlg, L"online/dialogs/graphs-basic.html");
    SetupGraphDestinations(dlg);
    if (dlg.ShowModal() != wxID_OK)
        {
        return;
        }
    auto* canvas = dlg.GetDestinationCanvas();
    SyncPageNumber(canvas);

    try
        {
        auto plot = dlg.BuildWaffleChart();
        const auto legendPlacement = dlg.GetLegendPlacement();

        PlaceGraphWithLegend(canvas, plot, BuildLegend(dlg, *plot, legendPlacement),
                             dlg.GetSelectedRow(), dlg.GetSelectedColumn(), legendPlacement);
        staged.Finalize(canvas);
        }
    catch (const std::exception& exc)
        {
        wxMessageBox(wxString::FromUTF8(exc.what()), _(L"Error"), wxOK | wxICON_ERROR, m_frame);
        }
    }

//-------------------------------------------
void WisteriaView::EditWaffleChart(const Wisteria::Graphs::Graph2D& graph, Wisteria::Canvas* canvas,
                                   const size_t graphRow, const size_t graphCol,
                                   const bool pasteAsNew) const
    {
    Wisteria::UI::InsertWaffleChartDlg dlg(
        canvas, &m_reportBuilder, m_frame,
        pasteAsNew ? _(L"Insert Waffle Chart") : _(L"Edit Waffle Chart"), wxID_ANY,
        wxDefaultPosition, wxDefaultSize,
        wxDEFAULT_DIALOG_STYLE | wxCLIP_CHILDREN | wxRESIZE_BORDER,
        pasteAsNew ? Wisteria::UI::InsertItemDlg::EditMode::Insert :
                     Wisteria::UI::InsertItemDlg::EditMode::Edit);
    SetDialogIcon(dlg, L"images/waffle.svg");
    SetDialogHelpTopic(dlg, L"online/dialogs/graphs-basic.html");
    if (!pasteAsNew)
        {
        dlg.SetSelectedCell(graphRow, graphCol);
        }
    dlg.LoadFromGraph(graph);

    if (dlg.ShowModal() != wxID_OK)
        {
        return;
        }

    try
        {
        auto plot = dlg.BuildWaffleChart(&graph);

        // clear old legend if present
        if (!pasteAsNew)
            {
            ClearGraphAndLegend(canvas, graph, graphRow, graphCol);
            }

        const auto legendPlacement = dlg.GetLegendPlacement();

        PlaceGraphWithLegend(canvas, plot, BuildLegend(dlg, *plot, legendPlacement),
                             dlg.GetSelectedRow(), dlg.GetSelectedColumn(), legendPlacement);
        }
    catch (const std::exception& exc)
        {
        wxMessageBox(wxString::FromUTF8(exc.what()), _(L"Error"), wxOK | wxICON_ERROR, m_frame);
        }
    }

//-------------------------------------------
void WisteriaView::OnInsertRaceTrackChart([[maybe_unused]] wxCommandEvent& event)
    {
    const UndoScope undo{ this, _(L"Insert Race Track Chart") };
    StagedGraphCanvas staged{ this };

    Wisteria::UI::InsertRaceTrackChartDlg dlg(staged.Get(), &m_reportBuilder, m_frame);
    SetDialogIcon(dlg, L"images/racetrack.svg");
    SetDialogHelpTopic(dlg, L"online/dialogs/graphs-basic.html");
    SetupGraphDestinations(dlg);
    if (dlg.ShowModal() != wxID_OK)
        {
        return;
        }
    auto* canvas = dlg.GetDestinationCanvas();
    SyncPageNumber(canvas);

    try
        {
        auto plot = dlg.BuildRaceTrackChart();

        PlaceGraphWithLegend(canvas, plot, std::unique_ptr<Wisteria::GraphItems::GraphItemBase>{},
                             dlg.GetSelectedRow(), dlg.GetSelectedColumn(),
                             Wisteria::UI::LegendPlacement::None);
        staged.Finalize(canvas);
        }
    catch (const std::exception& exc)
        {
        wxMessageBox(wxString::FromUTF8(exc.what()), _(L"Error"), wxOK | wxICON_ERROR, m_frame);
        }
    }

//-------------------------------------------
void WisteriaView::EditRaceTrackChart(const Wisteria::Graphs::Graph2D& graph,
                                      Wisteria::Canvas* canvas, const size_t graphRow,
                                      const size_t graphCol, const bool pasteAsNew) const
    {
    Wisteria::UI::InsertRaceTrackChartDlg dlg(
        canvas, &m_reportBuilder, m_frame,
        pasteAsNew ? _(L"Insert Race Track Chart") : _(L"Edit Race Track Chart"), wxID_ANY,
        wxDefaultPosition, wxDefaultSize,
        wxDEFAULT_DIALOG_STYLE | wxCLIP_CHILDREN | wxRESIZE_BORDER,
        pasteAsNew ? Wisteria::UI::InsertItemDlg::EditMode::Insert :
                     Wisteria::UI::InsertItemDlg::EditMode::Edit);
    SetDialogIcon(dlg, L"images/racetrack.svg");
    SetDialogHelpTopic(dlg, L"online/dialogs/graphs-basic.html");
    if (!pasteAsNew)
        {
        dlg.SetSelectedCell(graphRow, graphCol);
        }
    dlg.LoadFromGraph(graph);

    if (dlg.ShowModal() != wxID_OK)
        {
        return;
        }

    try
        {
        auto plot = dlg.BuildRaceTrackChart(&graph);

        // clear old legend if present
        if (!pasteAsNew)
            {
            ClearGraphAndLegend(canvas, graph, graphRow, graphCol);
            }

        PlaceGraphWithLegend(canvas, plot, std::unique_ptr<Wisteria::GraphItems::GraphItemBase>{},
                             dlg.GetSelectedRow(), dlg.GetSelectedColumn(),
                             Wisteria::UI::LegendPlacement::None);
        }
    catch (const std::exception& exc)
        {
        wxMessageBox(wxString::FromUTF8(exc.what()), _(L"Error"), wxOK | wxICON_ERROR, m_frame);
        }
    }

//-------------------------------------------
void WisteriaView::OnInsertNightingaleRoseChart([[maybe_unused]] wxCommandEvent& event)
    {
    const UndoScope undo{ this, _(L"Insert Nightingale Rose Chart") };
    StagedGraphCanvas staged{ this };

    Wisteria::UI::InsertNightingaleRoseChartDlg dlg(staged.Get(), &m_reportBuilder, m_frame);
    SetDialogIcon(dlg, L"images/rose.svg");
    SetDialogHelpTopic(dlg, L"online/dialogs/graphs-basic.html");
    SetupGraphDestinations(dlg);
    if (dlg.ShowModal() != wxID_OK)
        {
        return;
        }
    auto* canvas = dlg.GetDestinationCanvas();
    SyncPageNumber(canvas);

    try
        {
        auto plot = dlg.BuildNightingaleRoseChart();
        const auto legendPlacement = dlg.GetLegendPlacement();

        PlaceGraphWithLegend(canvas, plot, BuildLegend(dlg, *plot, legendPlacement),
                             dlg.GetSelectedRow(), dlg.GetSelectedColumn(), legendPlacement);
        staged.Finalize(canvas);
        }
    catch (const std::exception& exc)
        {
        wxMessageBox(wxString::FromUTF8(exc.what()), _(L"Error"), wxOK | wxICON_ERROR, m_frame);
        }
    }

//-------------------------------------------
void WisteriaView::EditNightingaleRoseChart(const Wisteria::Graphs::Graph2D& graph,
                                            Wisteria::Canvas* canvas, const size_t graphRow,
                                            const size_t graphCol, const bool pasteAsNew) const
    {
    Wisteria::UI::InsertNightingaleRoseChartDlg dlg(
        canvas, &m_reportBuilder, m_frame,
        pasteAsNew ? _(L"Insert Nightingale Rose Chart") : _(L"Edit Nightingale Rose Chart"),
        wxID_ANY, wxDefaultPosition, wxDefaultSize,
        wxDEFAULT_DIALOG_STYLE | wxCLIP_CHILDREN | wxRESIZE_BORDER,
        pasteAsNew ? Wisteria::UI::InsertItemDlg::EditMode::Insert :
                     Wisteria::UI::InsertItemDlg::EditMode::Edit);
    SetDialogIcon(dlg, L"images/rose.svg");
    SetDialogHelpTopic(dlg, L"online/dialogs/graphs-basic.html");
    if (!pasteAsNew)
        {
        dlg.SetSelectedCell(graphRow, graphCol);
        }
    dlg.LoadFromGraph(graph);

    if (dlg.ShowModal() != wxID_OK)
        {
        return;
        }

    try
        {
        auto plot = dlg.BuildNightingaleRoseChart(&graph);

        // clear old legend if present
        if (!pasteAsNew)
            {
            ClearGraphAndLegend(canvas, graph, graphRow, graphCol);
            }

        const auto legendPlacement = dlg.GetLegendPlacement();

        PlaceGraphWithLegend(canvas, plot, BuildLegend(dlg, *plot, legendPlacement),
                             dlg.GetSelectedRow(), dlg.GetSelectedColumn(), legendPlacement);
        }
    catch (const std::exception& exc)
        {
        wxMessageBox(wxString::FromUTF8(exc.what()), _(L"Error"), wxOK | wxICON_ERROR, m_frame);
        }
    }

//-------------------------------------------
void WisteriaView::OnInsertBulletChart([[maybe_unused]] wxCommandEvent& event)
    {
    const UndoScope undo{ this, _(L"Insert Bullet Chart") };
    StagedGraphCanvas staged{ this };

    Wisteria::UI::InsertBulletChartDlg dlg(staged.Get(), &m_reportBuilder, m_frame);
    SetDialogIcon(dlg, L"images/bulletchart.svg");
    SetDialogHelpTopic(dlg, L"online/dialogs/graphs-business.html");
    SetupGraphDestinations(dlg);
    if (dlg.ShowModal() != wxID_OK)
        {
        return;
        }
    auto* canvas = dlg.GetDestinationCanvas();
    SyncPageNumber(canvas);

    try
        {
        auto plot = dlg.BuildBulletChart();
        PlaceGraphWithLegend(canvas, plot, std::unique_ptr<Wisteria::GraphItems::GraphItemBase>{},
                             dlg.GetSelectedRow(), dlg.GetSelectedColumn(),
                             Wisteria::UI::LegendPlacement::None);
        staged.Finalize(canvas);
        }
    catch (const std::exception& exc)
        {
        wxMessageBox(wxString::FromUTF8(exc.what()), _(L"Error"), wxOK | wxICON_ERROR, m_frame);
        }
    }

//-------------------------------------------
void WisteriaView::EditBulletChart(const Wisteria::Graphs::Graph2D& graph, Wisteria::Canvas* canvas,
                                   const size_t graphRow, const size_t graphCol,
                                   const bool pasteAsNew) const
    {
    Wisteria::UI::InsertBulletChartDlg dlg(
        canvas, &m_reportBuilder, m_frame,
        pasteAsNew ? _(L"Insert Bullet Chart") : _(L"Edit Bullet Chart"), wxID_ANY,
        wxDefaultPosition, wxDefaultSize,
        wxDEFAULT_DIALOG_STYLE | wxCLIP_CHILDREN | wxRESIZE_BORDER,
        pasteAsNew ? Wisteria::UI::InsertItemDlg::EditMode::Insert :
                     Wisteria::UI::InsertItemDlg::EditMode::Edit);
    SetDialogIcon(dlg, L"images/bulletchart.svg");
    SetDialogHelpTopic(dlg, L"online/dialogs/graphs-business.html");
    if (!pasteAsNew)
        {
        dlg.SetSelectedCell(graphRow, graphCol);
        }
    dlg.LoadFromGraph(graph);

    if (dlg.ShowModal() != wxID_OK)
        {
        return;
        }

    try
        {
        auto plot = dlg.BuildBulletChart(&graph);
        PlaceGraphWithLegend(canvas, plot, std::unique_ptr<Wisteria::GraphItems::GraphItemBase>{},
                             pasteAsNew ? dlg.GetSelectedRow() : graphRow,
                             pasteAsNew ? dlg.GetSelectedColumn() : graphCol,
                             Wisteria::UI::LegendPlacement::None);
        }
    catch (const std::exception& exc)
        {
        wxMessageBox(wxString::FromUTF8(exc.what()), _(L"Error"), wxOK | wxICON_ERROR, m_frame);
        }
    }

//-------------------------------------------
void WisteriaView::OnInsertIshikawaDiagram([[maybe_unused]] wxCommandEvent& event)
    {
    const UndoScope undo{ this, _(L"Insert Ishikawa Diagram") };
    StagedGraphCanvas staged{ this };

    Wisteria::UI::InsertIshikawaDiagramDlg dlg(staged.Get(), &m_reportBuilder, m_frame);
    SetDialogIcon(dlg, L"images/ishikawa.svg");
    SetDialogHelpTopic(dlg, L"online/dialogs/graphs-spc.html");
    SetupGraphDestinations(dlg);
    if (dlg.ShowModal() != wxID_OK)
        {
        return;
        }
    auto* canvas = dlg.GetDestinationCanvas();
    SyncPageNumber(canvas);

    try
        {
        auto plot = dlg.BuildIshikawaDiagram();
        const auto legendPlacement = dlg.GetLegendPlacement();
        PlaceGraphWithLegend(canvas, plot, BuildLegend(dlg, *plot, legendPlacement),
                             dlg.GetSelectedRow(), dlg.GetSelectedColumn(), legendPlacement);
        staged.Finalize(canvas);
        }
    catch (const std::exception& exc)
        {
        wxMessageBox(wxString::FromUTF8(exc.what()), _(L"Error"), wxOK | wxICON_ERROR, m_frame);
        }
    }

//-------------------------------------------
void WisteriaView::EditIshikawaDiagram(const Wisteria::Graphs::Graph2D& graph,
                                       Wisteria::Canvas* canvas, const size_t graphRow,
                                       const size_t graphCol, const bool pasteAsNew) const
    {
    Wisteria::UI::InsertIshikawaDiagramDlg dlg(
        canvas, &m_reportBuilder, m_frame,
        pasteAsNew ? _(L"Insert Ishikawa Diagram") : _(L"Edit Ishikawa Diagram"), wxID_ANY,
        wxDefaultPosition, wxDefaultSize,
        wxDEFAULT_DIALOG_STYLE | wxCLIP_CHILDREN | wxRESIZE_BORDER,
        pasteAsNew ? Wisteria::UI::InsertItemDlg::EditMode::Insert :
                     Wisteria::UI::InsertItemDlg::EditMode::Edit);
    SetDialogIcon(dlg, L"images/ishikawa.svg");
    SetDialogHelpTopic(dlg, L"online/dialogs/graphs-spc.html");
    if (!pasteAsNew)
        {
        dlg.SetSelectedCell(graphRow, graphCol);
        }
    dlg.LoadFromGraph(graph);

    if (dlg.ShowModal() != wxID_OK)
        {
        return;
        }

    try
        {
        auto plot = dlg.BuildIshikawaDiagram(&graph);
        const auto legendPlacement = dlg.GetLegendPlacement();

        if (!pasteAsNew)
            {
            ClearGraphAndLegend(canvas, graph, graphRow, graphCol);
            }

        PlaceGraphWithLegend(canvas, plot, BuildLegend(dlg, *plot, legendPlacement),
                             pasteAsNew ? dlg.GetSelectedRow() : graphRow,
                             pasteAsNew ? dlg.GetSelectedColumn() : graphCol, legendPlacement);
        }
    catch (const std::exception& exc)
        {
        wxMessageBox(wxString::FromUTF8(exc.what()), _(L"Error"), wxOK | wxICON_ERROR, m_frame);
        }
    }

//-------------------------------------------
void WisteriaView::OnInsertRunChart([[maybe_unused]] wxCommandEvent& event)
    {
    const UndoScope undo{ this, _(L"Insert Run Chart") };
    StagedGraphCanvas staged{ this };

    Wisteria::UI::InsertRunChartDlg dlg(staged.Get(), &m_reportBuilder, m_frame);
    SetDialogIcon(dlg, L"images/runchart.svg");
    SetDialogHelpTopic(dlg, L"online/dialogs/graphs-spc.html");
    SetupGraphDestinations(dlg);
    if (dlg.ShowModal() != wxID_OK)
        {
        return;
        }
    auto* canvas = dlg.GetDestinationCanvas();
    SyncPageNumber(canvas);

    try
        {
        auto plot = dlg.BuildRunChart();
        const auto legendPlacement = dlg.GetLegendPlacement();

        PlaceGraphWithLegend(canvas, plot, BuildLegend(dlg, *plot, legendPlacement),
                             dlg.GetSelectedRow(), dlg.GetSelectedColumn(), legendPlacement);
        staged.Finalize(canvas);
        }
    catch (const std::exception& exc)
        {
        wxMessageBox(wxString::FromUTF8(exc.what()), _(L"Error"), wxOK | wxICON_ERROR, m_frame);
        }
    }

//-------------------------------------------
void WisteriaView::EditRunChart(const Wisteria::Graphs::Graph2D& graph, Wisteria::Canvas* canvas,
                                const size_t graphRow, const size_t graphCol,
                                const bool pasteAsNew) const
    {
    Wisteria::UI::InsertRunChartDlg dlg(canvas, &m_reportBuilder, m_frame,
                                        pasteAsNew ? _(L"Insert Run Chart") : _(L"Edit Run Chart"),
                                        wxID_ANY, wxDefaultPosition, wxDefaultSize,
                                        wxDEFAULT_DIALOG_STYLE | wxCLIP_CHILDREN | wxRESIZE_BORDER,
                                        pasteAsNew ? Wisteria::UI::InsertItemDlg::EditMode::Insert :
                                                     Wisteria::UI::InsertItemDlg::EditMode::Edit);
    SetDialogIcon(dlg, L"images/runchart.svg");
    SetDialogHelpTopic(dlg, L"online/dialogs/graphs-spc.html");
    if (!pasteAsNew)
        {
        dlg.SetSelectedCell(graphRow, graphCol);
        }
    dlg.LoadFromGraph(graph);

    if (dlg.ShowModal() != wxID_OK)
        {
        return;
        }

    try
        {
        auto plot = dlg.BuildRunChart(&graph);
        const auto legendPlacement = dlg.GetLegendPlacement();

        if (!pasteAsNew)
            {
            ClearGraphAndLegend(canvas, graph, graphRow, graphCol);
            }

        PlaceGraphWithLegend(canvas, plot, BuildLegend(dlg, *plot, legendPlacement),
                             pasteAsNew ? dlg.GetSelectedRow() : graphRow,
                             pasteAsNew ? dlg.GetSelectedColumn() : graphCol, legendPlacement);
        }
    catch (const std::exception& exc)
        {
        wxMessageBox(wxString::FromUTF8(exc.what()), _(L"Error"), wxOK | wxICON_ERROR, m_frame);
        }
    }

//-------------------------------------------
void WisteriaView::OnInsertWaterfallChart([[maybe_unused]] wxCommandEvent& event)
    {
    const UndoScope undo{ this, _(L"Insert Waterfall Chart") };
    StagedGraphCanvas staged{ this };

    Wisteria::UI::InsertWaterfallChartDlg dlg(staged.Get(), &m_reportBuilder, m_frame);
    SetDialogIcon(dlg, L"images/waterfallchart.svg");
    SetDialogHelpTopic(dlg, L"online/dialogs/graphs-business.html");
    SetupGraphDestinations(dlg);
    if (dlg.ShowModal() != wxID_OK)
        {
        return;
        }
    auto* canvas = dlg.GetDestinationCanvas();
    SyncPageNumber(canvas);

    try
        {
        auto plot = dlg.BuildWaterfallChart();
        PlaceGraphWithLegend(canvas, plot, std::unique_ptr<Wisteria::GraphItems::GraphItemBase>{},
                             dlg.GetSelectedRow(), dlg.GetSelectedColumn(),
                             Wisteria::UI::LegendPlacement::None);
        staged.Finalize(canvas);
        }
    catch (const std::exception& exc)
        {
        wxMessageBox(wxString::FromUTF8(exc.what()), _(L"Error"), wxOK | wxICON_ERROR, m_frame);
        }
    }

//-------------------------------------------
void WisteriaView::EditWaterfallChart(const Wisteria::Graphs::Graph2D& graph,
                                      Wisteria::Canvas* canvas, const size_t graphRow,
                                      const size_t graphCol, const bool pasteAsNew) const
    {
    Wisteria::UI::InsertWaterfallChartDlg dlg(
        canvas, &m_reportBuilder, m_frame,
        pasteAsNew ? _(L"Insert Waterfall Chart") : _(L"Edit Waterfall Chart"), wxID_ANY,
        wxDefaultPosition, wxDefaultSize,
        wxDEFAULT_DIALOG_STYLE | wxCLIP_CHILDREN | wxRESIZE_BORDER,
        pasteAsNew ? Wisteria::UI::InsertItemDlg::EditMode::Insert :
                     Wisteria::UI::InsertItemDlg::EditMode::Edit);
    SetDialogIcon(dlg, L"images/waterfallchart.svg");
    SetDialogHelpTopic(dlg, L"online/dialogs/graphs-business.html");
    if (!pasteAsNew)
        {
        dlg.SetSelectedCell(graphRow, graphCol);
        }
    dlg.LoadFromGraph(graph);

    if (dlg.ShowModal() != wxID_OK)
        {
        return;
        }

    try
        {
        auto plot = dlg.BuildWaterfallChart(&graph);
        PlaceGraphWithLegend(canvas, plot, std::unique_ptr<Wisteria::GraphItems::GraphItemBase>{},
                             pasteAsNew ? dlg.GetSelectedRow() : graphRow,
                             pasteAsNew ? dlg.GetSelectedColumn() : graphCol,
                             Wisteria::UI::LegendPlacement::None);
        }
    catch (const std::exception& exc)
        {
        wxMessageBox(wxString::FromUTF8(exc.what()), _(L"Error"), wxOK | wxICON_ERROR, m_frame);
        }
    }

//-------------------------------------------
void WisteriaView::OnInsertFunnelChart([[maybe_unused]] wxCommandEvent& event)
    {
    const UndoScope undo{ this, _(L"Insert Funnel Chart") };
    StagedGraphCanvas staged{ this };

    Wisteria::UI::InsertFunnelChartDlg dlg(staged.Get(), &m_reportBuilder, m_frame);
    SetDialogIcon(dlg, L"images/funnel.svg");
    SetDialogHelpTopic(dlg, L"online/dialogs/graphs-business.html");
    SetupGraphDestinations(dlg);
    if (dlg.ShowModal() != wxID_OK)
        {
        return;
        }
    auto* canvas = dlg.GetDestinationCanvas();
    SyncPageNumber(canvas);

    try
        {
        auto plot = dlg.BuildFunnelChart();
        PlaceGraphWithLegend(canvas, plot, std::unique_ptr<Wisteria::GraphItems::GraphItemBase>{},
                             dlg.GetSelectedRow(), dlg.GetSelectedColumn(),
                             Wisteria::UI::LegendPlacement::None);
        staged.Finalize(canvas);
        }
    catch (const std::exception& exc)
        {
        wxMessageBox(wxString::FromUTF8(exc.what()), _(L"Error"), wxOK | wxICON_ERROR, m_frame);
        }
    }

//-------------------------------------------
void WisteriaView::EditFunnelChart(const Wisteria::Graphs::Graph2D& graph, Wisteria::Canvas* canvas,
                                   const size_t graphRow, const size_t graphCol,
                                   const bool pasteAsNew) const
    {
    Wisteria::UI::InsertFunnelChartDlg dlg(
        canvas, &m_reportBuilder, m_frame,
        pasteAsNew ? _(L"Insert Funnel Chart") : _(L"Edit Funnel Chart"), wxID_ANY,
        wxDefaultPosition, wxDefaultSize,
        wxDEFAULT_DIALOG_STYLE | wxCLIP_CHILDREN | wxRESIZE_BORDER,
        pasteAsNew ? Wisteria::UI::InsertItemDlg::EditMode::Insert :
                     Wisteria::UI::InsertItemDlg::EditMode::Edit);
    SetDialogIcon(dlg, L"images/funnel.svg");
    SetDialogHelpTopic(dlg, L"online/dialogs/graphs-business.html");
    if (!pasteAsNew)
        {
        dlg.SetSelectedCell(graphRow, graphCol);
        }
    dlg.LoadFromGraph(graph);

    if (dlg.ShowModal() != wxID_OK)
        {
        return;
        }

    try
        {
        auto plot = dlg.BuildFunnelChart(&graph);
        PlaceGraphWithLegend(canvas, plot, std::unique_ptr<Wisteria::GraphItems::GraphItemBase>{},
                             pasteAsNew ? dlg.GetSelectedRow() : graphRow,
                             pasteAsNew ? dlg.GetSelectedColumn() : graphCol,
                             Wisteria::UI::LegendPlacement::None);
        }
    catch (const std::exception& exc)
        {
        wxMessageBox(wxString::FromUTF8(exc.what()), _(L"Error"), wxOK | wxICON_ERROR, m_frame);
        }
    }

//-------------------------------------------
void WisteriaView::OnInsertDuBoisSpiralChart([[maybe_unused]] wxCommandEvent& event)
    {
    const UndoScope undo{ this, _(L"Insert Du Bois Spiral Chart") };
    StagedGraphCanvas staged{ this };

    Wisteria::UI::InsertDuBoisSpiralChartDlg dlg(staged.Get(), &m_reportBuilder, m_frame);
    SetDialogIcon(dlg, L"images/dubois-spiral.svg");
    SetDialogHelpTopic(dlg, L"online/dialogs/graphs-basic.html");
    SetupGraphDestinations(dlg);
    if (dlg.ShowModal() != wxID_OK)
        {
        return;
        }
    auto* canvas = dlg.GetDestinationCanvas();
    SyncPageNumber(canvas);

    try
        {
        auto plot = dlg.BuildDuBoisSpiralChart();
        PlaceGraphWithLegend(canvas, plot, std::unique_ptr<Wisteria::GraphItems::GraphItemBase>{},
                             dlg.GetSelectedRow(), dlg.GetSelectedColumn(),
                             Wisteria::UI::LegendPlacement::None);
        staged.Finalize(canvas);
        }
    catch (const std::exception& exc)
        {
        wxMessageBox(wxString::FromUTF8(exc.what()), _(L"Error"), wxOK | wxICON_ERROR, m_frame);
        }
    }

//-------------------------------------------
void WisteriaView::EditDuBoisSpiralChart(const Wisteria::Graphs::Graph2D& graph,
                                         Wisteria::Canvas* canvas, const size_t graphRow,
                                         const size_t graphCol, const bool pasteAsNew) const
    {
    Wisteria::UI::InsertDuBoisSpiralChartDlg dlg(
        canvas, &m_reportBuilder, m_frame,
        pasteAsNew ? _(L"Insert Du Bois Spiral Chart") : _(L"Edit Du Bois Spiral Chart"), wxID_ANY,
        wxDefaultPosition, wxDefaultSize,
        wxDEFAULT_DIALOG_STYLE | wxCLIP_CHILDREN | wxRESIZE_BORDER,
        pasteAsNew ? Wisteria::UI::InsertItemDlg::EditMode::Insert :
                     Wisteria::UI::InsertItemDlg::EditMode::Edit);
    SetDialogIcon(dlg, L"images/dubois-spiral.svg");
    SetDialogHelpTopic(dlg, L"online/dialogs/graphs-basic.html");
    if (!pasteAsNew)
        {
        dlg.SetSelectedCell(graphRow, graphCol);
        }
    dlg.LoadFromGraph(graph);

    if (dlg.ShowModal() != wxID_OK)
        {
        return;
        }

    try
        {
        auto plot = dlg.BuildDuBoisSpiralChart(&graph);
        PlaceGraphWithLegend(canvas, plot, std::unique_ptr<Wisteria::GraphItems::GraphItemBase>{},
                             pasteAsNew ? dlg.GetSelectedRow() : graphRow,
                             pasteAsNew ? dlg.GetSelectedColumn() : graphCol,
                             Wisteria::UI::LegendPlacement::None);
        }
    catch (const std::exception& exc)
        {
        wxMessageBox(wxString::FromUTF8(exc.what()), _(L"Error"), wxOK | wxICON_ERROR, m_frame);
        }
    }

//-------------------------------------------
void WisteriaView::OnInsertDuelingPieChart([[maybe_unused]] wxCommandEvent& event)
    {
    const UndoScope undo{ this, _(L"Insert Dueling Pie Chart") };
    StagedGraphCanvas staged{ this };

    Wisteria::UI::InsertDuelingPieChartDlg dlg(staged.Get(), &m_reportBuilder, m_frame);
    SetDialogIcon(dlg, L"images/dueling-pie.svg");
    SetDialogHelpTopic(dlg, L"online/dialogs/graphs-basic.html");
    SetupGraphDestinations(dlg);
    if (dlg.ShowModal() != wxID_OK)
        {
        return;
        }
    auto* canvas = dlg.GetDestinationCanvas();
    SyncPageNumber(canvas);

    try
        {
        auto plot = dlg.BuildDuelingPieChart();
        PlaceGraphWithLegend(canvas, plot, std::unique_ptr<Wisteria::GraphItems::GraphItemBase>{},
                             dlg.GetSelectedRow(), dlg.GetSelectedColumn(),
                             Wisteria::UI::LegendPlacement::None);
        staged.Finalize(canvas);
        }
    catch (const std::exception& exc)
        {
        wxMessageBox(wxString::FromUTF8(exc.what()), _(L"Error"), wxOK | wxICON_ERROR, m_frame);
        }
    }

//-------------------------------------------
void WisteriaView::EditDuelingPieChart(const Wisteria::Graphs::Graph2D& graph,
                                       Wisteria::Canvas* canvas, const size_t graphRow,
                                       const size_t graphCol, const bool pasteAsNew) const
    {
    Wisteria::UI::InsertDuelingPieChartDlg dlg(
        canvas, &m_reportBuilder, m_frame,
        pasteAsNew ? _(L"Insert Dueling Pie Chart") : _(L"Edit Dueling Pie Chart"), wxID_ANY,
        wxDefaultPosition, wxDefaultSize,
        wxDEFAULT_DIALOG_STYLE | wxCLIP_CHILDREN | wxRESIZE_BORDER,
        pasteAsNew ? Wisteria::UI::InsertItemDlg::EditMode::Insert :
                     Wisteria::UI::InsertItemDlg::EditMode::Edit);
    SetDialogIcon(dlg, L"images/dueling-pie.svg");
    SetDialogHelpTopic(dlg, L"online/dialogs/graphs-basic.html");
    if (!pasteAsNew)
        {
        dlg.SetSelectedCell(graphRow, graphCol);
        }
    dlg.LoadFromGraph(graph);

    if (dlg.ShowModal() != wxID_OK)
        {
        return;
        }

    try
        {
        auto plot = dlg.BuildDuelingPieChart(&graph);
        PlaceGraphWithLegend(canvas, plot, std::unique_ptr<Wisteria::GraphItems::GraphItemBase>{},
                             pasteAsNew ? dlg.GetSelectedRow() : graphRow,
                             pasteAsNew ? dlg.GetSelectedColumn() : graphCol,
                             Wisteria::UI::LegendPlacement::None);
        }
    catch (const std::exception& exc)
        {
        wxMessageBox(wxString::FromUTF8(exc.what()), _(L"Error"), wxOK | wxICON_ERROR, m_frame);
        }
    }

//-------------------------------------------
void WisteriaView::OnInsertPictograph([[maybe_unused]] wxCommandEvent& event)
    {
    const UndoScope undo{ this, _(L"Insert Pictograph") };
    StagedGraphCanvas staged{ this };

    Wisteria::UI::InsertPictographDlg dlg(staged.Get(), &m_reportBuilder, m_frame);
    SetDialogIcon(dlg, L"images/pictograph.svg");
    SetDialogHelpTopic(dlg, L"online/dialogs/graphs-basic.html");
    SetupGraphDestinations(dlg);
    if (dlg.ShowModal() != wxID_OK)
        {
        return;
        }
    auto* canvas = dlg.GetDestinationCanvas();
    SyncPageNumber(canvas);

    try
        {
        auto plot = dlg.BuildPictograph();
        PlaceGraphWithLegend(canvas, plot, std::unique_ptr<Wisteria::GraphItems::GraphItemBase>{},
                             dlg.GetSelectedRow(), dlg.GetSelectedColumn(),
                             Wisteria::UI::LegendPlacement::None);
        staged.Finalize(canvas);
        }
    catch (const std::exception& exc)
        {
        wxMessageBox(wxString::FromUTF8(exc.what()), _(L"Error"), wxOK | wxICON_ERROR, m_frame);
        }
    }

//-------------------------------------------
void WisteriaView::EditPictograph(const Wisteria::Graphs::Graph2D& graph, Wisteria::Canvas* canvas,
                                  const size_t graphRow, const size_t graphCol,
                                  const bool pasteAsNew) const
    {
    Wisteria::UI::InsertPictographDlg dlg(
        canvas, &m_reportBuilder, m_frame,
        pasteAsNew ? _(L"Insert Pictograph") : _(L"Edit Pictograph"), wxID_ANY, wxDefaultPosition,
        wxDefaultSize, wxDEFAULT_DIALOG_STYLE | wxCLIP_CHILDREN | wxRESIZE_BORDER,
        pasteAsNew ? Wisteria::UI::InsertItemDlg::EditMode::Insert :
                     Wisteria::UI::InsertItemDlg::EditMode::Edit);
    SetDialogIcon(dlg, L"images/pictograph.svg");
    SetDialogHelpTopic(dlg, L"online/dialogs/graphs-basic.html");
    if (!pasteAsNew)
        {
        dlg.SetSelectedCell(graphRow, graphCol);
        }
    dlg.LoadFromGraph(graph);

    if (dlg.ShowModal() != wxID_OK)
        {
        return;
        }

    try
        {
        auto plot = dlg.BuildPictograph(&graph);
        PlaceGraphWithLegend(canvas, plot, std::unique_ptr<Wisteria::GraphItems::GraphItemBase>{},
                             pasteAsNew ? dlg.GetSelectedRow() : graphRow,
                             pasteAsNew ? dlg.GetSelectedColumn() : graphCol,
                             Wisteria::UI::LegendPlacement::None);
        }
    catch (const std::exception& exc)
        {
        wxMessageBox(wxString::FromUTF8(exc.what()), _(L"Error"), wxOK | wxICON_ERROR, m_frame);
        }
    }

//-------------------------------------------
void WisteriaView::OnInsertWilmarthBridgePlot([[maybe_unused]] wxCommandEvent& event)
    {
    const UndoScope undo{ this, _(L"Insert Wilmarth Bridge Plot") };
    StagedGraphCanvas staged{ this };

    Wisteria::UI::InsertWilmarthBridgePlotDlg dlg(staged.Get(), &m_reportBuilder, m_frame);
    SetDialogIcon(dlg, L"images/wilmarth-bridge.svg");
    SetDialogHelpTopic(dlg, L"online/dialogs/graphs-statistical.html");
    SetupGraphDestinations(dlg);
    if (dlg.ShowModal() != wxID_OK)
        {
        return;
        }
    auto* canvas = dlg.GetDestinationCanvas();
    SyncPageNumber(canvas);

    try
        {
        auto plot = dlg.BuildWilmarthBridgePlot();
        const auto legendPlacement = dlg.GetLegendPlacement();

        PlaceGraphWithLegend(canvas, plot, BuildLegend(dlg, *plot, legendPlacement),
                             dlg.GetSelectedRow(), dlg.GetSelectedColumn(), legendPlacement);
        staged.Finalize(canvas);
        }
    catch (const std::exception& exc)
        {
        wxMessageBox(wxString::FromUTF8(exc.what()), _(L"Error"), wxOK | wxICON_ERROR, m_frame);
        }
    }

//-------------------------------------------
void WisteriaView::EditWilmarthBridgePlot(const Wisteria::Graphs::Graph2D& graph,
                                          Wisteria::Canvas* canvas, const size_t graphRow,
                                          const size_t graphCol, const bool pasteAsNew) const
    {
    Wisteria::UI::InsertWilmarthBridgePlotDlg dlg(
        canvas, &m_reportBuilder, m_frame,
        pasteAsNew ? _(L"Insert Wilmarth Bridge Plot") : _(L"Edit Wilmarth Bridge Plot"), wxID_ANY,
        wxDefaultPosition, wxDefaultSize,
        wxDEFAULT_DIALOG_STYLE | wxCLIP_CHILDREN | wxRESIZE_BORDER,
        pasteAsNew ? Wisteria::UI::InsertItemDlg::EditMode::Insert :
                     Wisteria::UI::InsertItemDlg::EditMode::Edit);
    SetDialogIcon(dlg, L"images/wilmarth-bridge.svg");
    SetDialogHelpTopic(dlg, L"online/dialogs/graphs-statistical.html");
    if (!pasteAsNew)
        {
        dlg.SetSelectedCell(graphRow, graphCol);
        }
    dlg.LoadFromGraph(graph);

    if (dlg.ShowModal() != wxID_OK)
        {
        return;
        }

    try
        {
        auto plot = dlg.BuildWilmarthBridgePlot(&graph);
        const auto legendPlacement = dlg.GetLegendPlacement();

        // clear old legend if present
        if (!pasteAsNew)
            {
            ClearGraphAndLegend(canvas, graph, graphRow, graphCol);
            }

        PlaceGraphWithLegend(canvas, plot, BuildLegend(dlg, *plot, legendPlacement),
                             dlg.GetSelectedRow(), dlg.GetSelectedColumn(), legendPlacement);
        }
    catch (const std::exception& exc)
        {
        wxMessageBox(wxString::FromUTF8(exc.what()), _(L"Error"), wxOK | wxICON_ERROR, m_frame);
        }
    }

//-------------------------------------------
void WisteriaView::OnInsertLabel([[maybe_unused]] wxCommandEvent& event)
    {
    const UndoScope undo{ this, _(L"Insert Label") };
    auto* canvas = EnsureActivePage();
    if (canvas == nullptr)
        {
        return;
        }

    Wisteria::UI::InsertLabelDlg dlg(canvas, &m_reportBuilder, m_frame);
    SetDialogIcon(dlg, L"images/label.svg");
    SetDialogHelpTopic(dlg, L"online/dialogs/objects.html");
    if (dlg.ShowModal() != wxID_OK)
        {
        return;
        }

    dlg.ApplyGridSize();

    ClearGraphBeingReplaced(canvas, dlg.GetSelectedRow(), dlg.GetSelectedColumn());
    canvas->SetFixedObject(dlg.GetSelectedRow(), dlg.GetSelectedColumn(), dlg.BuildLabel());
    UpdateCanvas(canvas);

    GetDocument()->Modify(true);
    }

//-------------------------------------------
void WisteriaView::OnInsertKpiCard([[maybe_unused]] wxCommandEvent& event)
    {
    const UndoScope undo{ this, _(L"Insert KPI Card") };
    auto* canvas = EnsureActivePage();
    if (canvas == nullptr)
        {
        return;
        }

    if (m_reportBuilder.GetDatasets().empty())
        {
        wxMessageBox(_(L"Please import a dataset before inserting a KPI card."), _(L"No Datasets"),
                     wxOK | wxICON_INFORMATION, m_frame);
        return;
        }

    Wisteria::UI::InsertKpiCardDlg dlg(canvas, &m_reportBuilder, m_frame);
    SetDialogIcon(dlg, L"images/kpi-card.svg");
    SetDialogHelpTopic(dlg, L"online/dialogs/objects.html");
    if (dlg.ShowModal() != wxID_OK)
        {
        return;
        }

    try
        {
        auto plot = dlg.BuildKpiCard();
        PlaceGraphWithLegend(canvas, plot, std::unique_ptr<Wisteria::GraphItems::GraphItemBase>{},
                             dlg.GetSelectedRow(), dlg.GetSelectedColumn(),
                             Wisteria::UI::LegendPlacement::None);
        }
    catch (const std::exception& exc)
        {
        wxMessageBox(wxString::FromUTF8(exc.what()), _(L"Error"), wxOK | wxICON_ERROR, m_frame);
        }
    }

//-------------------------------------------
void WisteriaView::EditKpiCard(const Wisteria::Graphs::Graph2D& graph, Wisteria::Canvas* canvas,
                               const size_t graphRow, const size_t graphCol,
                               const bool pasteAsNew) const
    {
    Wisteria::UI::InsertKpiCardDlg dlg(canvas, &m_reportBuilder, m_frame,
                                       pasteAsNew ? _(L"Insert KPI Card") : _(L"Edit KPI Card"),
                                       wxID_ANY, wxDefaultPosition, wxDefaultSize,
                                       wxDEFAULT_DIALOG_STYLE | wxCLIP_CHILDREN | wxRESIZE_BORDER,
                                       pasteAsNew ? Wisteria::UI::InsertItemDlg::EditMode::Insert :
                                                    Wisteria::UI::InsertItemDlg::EditMode::Edit);
    SetDialogIcon(dlg, L"images/kpi-card.svg");
    SetDialogHelpTopic(dlg, L"online/dialogs/objects.html");
    if (!pasteAsNew)
        {
        dlg.SetSelectedCell(graphRow, graphCol);
        }
    dlg.LoadFromGraph(graph);

    if (dlg.ShowModal() != wxID_OK)
        {
        return;
        }

    try
        {
        auto plot = dlg.BuildKpiCard(&graph);
        PlaceGraphWithLegend(canvas, plot, std::unique_ptr<Wisteria::GraphItems::GraphItemBase>{},
                             pasteAsNew ? dlg.GetSelectedRow() : graphRow,
                             pasteAsNew ? dlg.GetSelectedColumn() : graphCol,
                             Wisteria::UI::LegendPlacement::None);
        }
    catch (const std::exception& exc)
        {
        wxMessageBox(wxString::FromUTF8(exc.what()), _(L"Error"), wxOK | wxICON_ERROR, m_frame);
        }
    }

//-------------------------------------------
void WisteriaView::EditLabel(const Wisteria::GraphItems::Label& label, Wisteria::Canvas* canvas,
                             const size_t labelRow, const size_t labelCol) const
    {
    const auto spacerType = WisteriaApp::GetSpacerType(label);
    if (spacerType != Wisteria::SpacerType::NotSpacer)
        {
        const bool isEmptySpacer{ spacerType == Wisteria::SpacerType::EmptySpacer };

        // reuse the label dialog purely for its "Placement" (cell-picker) page;
        // a spacer takes no other properties, so the Label/Shapes pages are hidden
        Wisteria::UI::InsertLabelDlg dlg(
            canvas, &m_reportBuilder, m_frame,
            isEmptySpacer ? _(L"Edit Empty Spacer") : _(L"Edit Spacer"), wxID_ANY,
            wxDefaultPosition, wxDefaultSize,
            wxDEFAULT_DIALOG_STYLE | wxCLIP_CHILDREN | wxRESIZE_BORDER,
            Wisteria::UI::InsertItemDlg::EditMode::Edit, Wisteria::UI::LabelDlgIncludePageOptions);
        SetDialogIcon(dlg, L"images/spacer.svg");
        SetDialogHelpTopic(dlg, L"online/dialogs/objects.html");
        dlg.SetSelectedCell(labelRow, labelCol);

        if (dlg.ShowModal() != wxID_OK)
            {
            return;
            }

        canvas->SetFixedObject(labelRow, labelCol,
                               Wisteria::UI::InsertLabelDlg::BuildSpacerLabel(canvas, spacerType));
        UpdateCanvas(canvas);

        GetDocument()->Modify(true);
        return;
        }

    const auto dividerType = WisteriaApp::GetDividerType(label);
    if (dividerType != Wisteria::DividerType::NotDivider)
        {
        auto newLabel = Wisteria::UI::InsertLabelDlg::BuildDividerLabel(canvas, dividerType);

        // reuse the label dialog purely for its "Placement" page; a divider's text/font/
        // shapes aren't applicable, so the Label/Shapes pages are hidden
        Wisteria::UI::InsertLabelDlg dlg(
            canvas, &m_reportBuilder, m_frame, _(L"Edit Divider"), wxID_ANY, wxDefaultPosition,
            wxDefaultSize, wxDEFAULT_DIALOG_STYLE | wxCLIP_CHILDREN | wxRESIZE_BORDER,
            Wisteria::UI::InsertItemDlg::EditMode::Edit, Wisteria::UI::LabelDlgIncludePageOptions);
        SetDialogIcon(dlg, WisteriaApp::GetItemIconName(&label));
        SetDialogHelpTopic(dlg, L"online/dialogs/objects.html");
        dlg.SetSelectedCell(labelRow, labelCol);
        dlg.LoadFromLabel(label);

        if (dlg.ShowModal() != wxID_OK)
            {
            return;
            }

        dlg.ApplyPageOptions(*newLabel);

        canvas->SetFixedObject(labelRow, labelCol, newLabel);
        UpdateCanvas(canvas);

        GetDocument()->Modify(true);
        return;
        }

    Wisteria::UI::InsertLabelDlg dlg(canvas, &m_reportBuilder, m_frame, _(L"Edit Label"), wxID_ANY,
                                     wxDefaultPosition, wxDefaultSize,
                                     wxDEFAULT_DIALOG_STYLE | wxCLIP_CHILDREN | wxRESIZE_BORDER,
                                     Wisteria::UI::InsertItemDlg::EditMode::Edit);
    SetDialogIcon(dlg, L"images/label.svg");
    SetDialogHelpTopic(dlg, L"online/dialogs/objects.html");
    dlg.SetSelectedCell(labelRow, labelCol);
    dlg.LoadFromLabel(label);

    if (dlg.ShowModal() != wxID_OK)
        {
        return;
        }

    canvas->SetFixedObject(labelRow, labelCol, dlg.BuildLabel());
    UpdateCanvas(canvas);

    GetDocument()->Modify(true);
    }

//-------------------------------------------
void WisteriaView::OnInsertSpacer([[maybe_unused]] wxCommandEvent& event)
    {
    const UndoScope undo{ this, _(L"Insert Spacer") };
    auto* canvas = EnsureActivePage();
    if (canvas == nullptr)
        {
        return;
        }

    Wisteria::UI::InsertLabelDlg dlg(
        canvas, &m_reportBuilder, m_frame, _(L"Insert Spacer"), wxID_ANY, wxDefaultPosition,
        wxDefaultSize, wxDEFAULT_DIALOG_STYLE | wxCLIP_CHILDREN | wxRESIZE_BORDER,
        Wisteria::UI::InsertItemDlg::EditMode::Insert, Wisteria::UI::LabelDlgIncludePageOptions);
    SetDialogIcon(dlg, L"images/spacer.svg");
    SetDialogHelpTopic(dlg, L"online/dialogs/objects.html");
    if (dlg.ShowModal() != wxID_OK)
        {
        return;
        }

    dlg.ApplyGridSize();

    ClearGraphBeingReplaced(canvas, dlg.GetSelectedRow(), dlg.GetSelectedColumn());
    canvas->SetFixedObject(
        dlg.GetSelectedRow(), dlg.GetSelectedColumn(),
        Wisteria::UI::InsertLabelDlg::BuildSpacerLabel(canvas, Wisteria::SpacerType::Spacer));
    UpdateCanvas(canvas);

    GetDocument()->Modify(true);
    }

//-------------------------------------------
void WisteriaView::OnInsertDivider(wxCommandEvent& event)
    {
    const UndoScope undo{ this, _(L"Insert Divider") };
    auto* canvas = EnsureActivePage();
    if (canvas == nullptr)
        {
        return;
        }

    const auto type = (event.GetId() == ID_NEW_DIVIDER_HORIZONTAL_SINGLE) ?
                          Wisteria::DividerType::HorizontalSingleLine :
                      (event.GetId() == ID_NEW_DIVIDER_HORIZONTAL_DOUBLE) ?
                          Wisteria::DividerType::HorizontalDoubleLine :
                      (event.GetId() == ID_NEW_DIVIDER_VERTICAL_SINGLE) ?
                          Wisteria::DividerType::VerticalSingleLine :
                          Wisteria::DividerType::VerticalDoubleLine;
    const wxString iconName = (type == Wisteria::DividerType::HorizontalSingleLine) ?
                                  L"images/divider-horizontal-single.svg" :
                              (type == Wisteria::DividerType::HorizontalDoubleLine) ?
                                  L"images/divider-horizontal-double.svg" :
                              (type == Wisteria::DividerType::VerticalSingleLine) ?
                                  L"images/divider-vertical-single.svg" :
                                  L"images/divider-vertical-double.svg";

    auto label = Wisteria::UI::InsertLabelDlg::BuildDividerLabel(canvas, type);

    Wisteria::UI::InsertLabelDlg dlg(
        canvas, &m_reportBuilder, m_frame, _(L"Insert Divider"), wxID_ANY, wxDefaultPosition,
        wxDefaultSize, wxDEFAULT_DIALOG_STYLE | wxCLIP_CHILDREN | wxRESIZE_BORDER,
        Wisteria::UI::InsertItemDlg::EditMode::Insert, Wisteria::UI::LabelDlgIncludePageOptions);
    SetDialogIcon(dlg, iconName);
    SetDialogHelpTopic(dlg, L"online/dialogs/objects.html");
    dlg.LoadFromLabel(*label);
    if (dlg.ShowModal() != wxID_OK)
        {
        return;
        }

    dlg.ApplyGridSize();
    dlg.ApplyPageOptions(*label);

    ClearGraphBeingReplaced(canvas, dlg.GetSelectedRow(), dlg.GetSelectedColumn());
    canvas->SetFixedObject(dlg.GetSelectedRow(), dlg.GetSelectedColumn(), label);
    UpdateCanvas(canvas);

    GetDocument()->Modify(true);
    }

//-------------------------------------------
void WisteriaView::OnInsertImage([[maybe_unused]] wxCommandEvent& event)
    {
    const UndoScope undo{ this, _(L"Insert Image") };
    auto* canvas = EnsureActivePage();
    if (canvas == nullptr)
        {
        return;
        }
    auto* doc = dynamic_cast<WisteriaDoc*>(GetDocument());
    if (doc == nullptr)
        {
        wxASSERT_MSG(doc, L"Invalid document connected to view?!");
        return;
        }

    Wisteria::UI::InsertImageDlg dlg(canvas, nullptr, m_frame);
    SetDialogIcon(dlg, L"images/image.svg");
    SetDialogHelpTopic(dlg, L"online/dialogs/objects.html");
    if (dlg.ShowModal() != wxID_OK)
        {
        return;
        }

    dlg.ApplyGridSize();

    auto image = dlg.BuildImage(doc);
    if (image == nullptr)
        {
        return;
        }

    ClearGraphBeingReplaced(canvas, dlg.GetSelectedRow(), dlg.GetSelectedColumn());
    canvas->SetFixedObject(dlg.GetSelectedRow(), dlg.GetSelectedColumn(), image);
    UpdateCanvas(canvas);

    GetDocument()->Modify(true);
    }

//-------------------------------------------
void WisteriaView::EditImage(Wisteria::GraphItems::Image& image, Wisteria::Canvas* canvas,
                             const size_t imageRow, const size_t imageCol) const
    {
    auto* doc = dynamic_cast<WisteriaDoc*>(GetDocument());
    if (doc == nullptr)
        {
        wxASSERT_MSG(doc, L"Invalid document connected to view?!");
        return;
        }

    Wisteria::UI::InsertImageDlg dlg(canvas, nullptr, m_frame, _(L"Edit Image"), wxID_ANY,
                                     wxDefaultPosition, wxDefaultSize,
                                     wxDEFAULT_DIALOG_STYLE | wxCLIP_CHILDREN | wxRESIZE_BORDER,
                                     Wisteria::UI::InsertItemDlg::EditMode::Edit);
    SetDialogIcon(dlg, L"images/image.svg");
    SetDialogHelpTopic(dlg, L"online/dialogs/objects.html");
    dlg.SetSelectedCell(imageRow, imageCol);
    dlg.LoadFromImage(image);

    if (dlg.ShowModal() != wxID_OK)
        {
        return;
        }

    auto newImage = dlg.BuildImage(doc);
    if (newImage == nullptr)
        {
        return;
        }

    canvas->SetFixedObject(imageRow, imageCol, newImage);
    UpdateCanvas(canvas);

    GetDocument()->Modify(true);
    }

//-------------------------------------------
void WisteriaView::OnInsertShape([[maybe_unused]] wxCommandEvent& event)
    {
    const UndoScope undo{ this, _(L"Insert Shape") };
    auto* canvas = EnsureActivePage();
    if (canvas == nullptr)
        {
        return;
        }

    Wisteria::UI::InsertShapeDlg dlg(
        canvas, &m_reportBuilder, m_frame, _(L"Insert Shape"), wxID_ANY, wxDefaultPosition,
        wxDefaultSize, wxDEFAULT_DIALOG_STYLE | wxCLIP_CHILDREN | wxRESIZE_BORDER,
        Wisteria::UI::InsertItemDlg::EditMode::Insert,
        Wisteria::UI::ShapeDlgIncludeMost | Wisteria::UI::ShapeDlgIncludeCanvasMargins);
    SetDialogIcon(dlg, L"images/shape.svg");
    SetDialogHelpTopic(dlg, L"online/dialogs/objects.html");
    if (dlg.ShowModal() != wxID_OK)
        {
        return;
        }

    dlg.ApplyGridSize();

    ClearGraphBeingReplaced(canvas, dlg.GetSelectedRow(), dlg.GetSelectedColumn());
    canvas->SetFixedObject(dlg.GetSelectedRow(), dlg.GetSelectedColumn(), dlg.BuildShape());
    UpdateCanvas(canvas);

    GetDocument()->Modify(true);
    }

//-------------------------------------------
void WisteriaView::EditShape(const Wisteria::GraphItems::Shape& shape, Wisteria::Canvas* canvas,
                             const size_t shapeRow, const size_t shapeCol) const
    {
    Wisteria::UI::InsertShapeDlg dlg(
        canvas, &m_reportBuilder, m_frame, _(L"Edit Shape"), wxID_ANY, wxDefaultPosition,
        wxDefaultSize, wxDEFAULT_DIALOG_STYLE | wxCLIP_CHILDREN | wxRESIZE_BORDER,
        Wisteria::UI::InsertItemDlg::EditMode::Edit,
        Wisteria::UI::ShapeDlgIncludeMost | Wisteria::UI::ShapeDlgIncludeCanvasMargins);
    SetDialogIcon(dlg, L"images/shape.svg");
    SetDialogHelpTopic(dlg, L"online/dialogs/objects.html");
    dlg.SetSelectedCell(shapeRow, shapeCol);
    dlg.LoadFromShape(shape);

    if (dlg.ShowModal() != wxID_OK)
        {
        return;
        }

    canvas->SetFixedObject(shapeRow, shapeCol, dlg.BuildShape());
    UpdateCanvas(canvas);

    GetDocument()->Modify(true);
    }

//-------------------------------------------
void WisteriaView::EditFillableShape(const Wisteria::GraphItems::FillableShape& shape,
                                     Wisteria::Canvas* canvas, const size_t shapeRow,
                                     const size_t shapeCol) const
    {
    Wisteria::UI::InsertShapeDlg dlg(
        canvas, &m_reportBuilder, m_frame, _(L"Edit Fillable Shape"), wxID_ANY, wxDefaultPosition,
        wxDefaultSize, wxDEFAULT_DIALOG_STYLE | wxCLIP_CHILDREN | wxRESIZE_BORDER,
        Wisteria::UI::InsertItemDlg::EditMode::Edit,
        Wisteria::UI::ShapeDlgIncludeMost | Wisteria::UI::ShapeDlgIncludeCanvasMargins);
    SetDialogIcon(dlg, L"images/shape.svg");
    SetDialogHelpTopic(dlg, L"online/dialogs/objects.html");
    dlg.SetSelectedCell(shapeRow, shapeCol);
    dlg.LoadFromFillableShape(shape);

    if (dlg.ShowModal() != wxID_OK)
        {
        return;
        }

    canvas->SetFixedObject(shapeRow, shapeCol, dlg.BuildShape());
    UpdateCanvas(canvas);

    GetDocument()->Modify(true);
    }

//-------------------------------------------
void WisteriaView::OnInsertCommonAxis([[maybe_unused]] wxCommandEvent& event)
    {
    const UndoScope undo{ this, _(L"Insert Axis") };
    auto* canvas = EnsureActivePage();
    if (canvas == nullptr)
        {
        return;
        }

    Wisteria::UI::InsertCommonAxisDlg dlg(canvas, &m_reportBuilder, m_frame);
    SetDialogIcon(dlg, L"images/axis.svg");
    SetDialogHelpTopic(dlg, L"online/dialogs/objects.html");
    if (dlg.ShowModal() != wxID_OK)
        {
        return;
        }

    dlg.ApplyGridSize();

    auto commonAxis = dlg.BuildCommonAxis();
    if (commonAxis == nullptr)
        {
        return;
        }

    ClearGraphBeingReplaced(canvas, dlg.GetSelectedRow(), dlg.GetSelectedColumn());
    canvas->SetFixedObject(dlg.GetSelectedRow(), dlg.GetSelectedColumn(), std::move(commonAxis));

    UpdateCanvas(canvas);

    GetDocument()->Modify(true);
    }

//-------------------------------------------
void WisteriaView::EditCommonAxis(Wisteria::GraphItems::Axis& axis, Wisteria::Canvas* canvas,
                                  const size_t axisRow, const size_t axisCol)
    {
    Wisteria::UI::InsertCommonAxisDlg dlg(
        canvas, &m_reportBuilder, m_frame, _(L"Edit Common Axis"), wxID_ANY, wxDefaultPosition,
        wxDefaultSize, wxDEFAULT_DIALOG_STYLE | wxCLIP_CHILDREN | wxRESIZE_BORDER,
        Wisteria::UI::InsertItemDlg::EditMode::Edit);
    SetDialogIcon(dlg, L"images/axis.svg");
    SetDialogHelpTopic(dlg, L"online/dialogs/objects.html");
    dlg.LoadFromAxis(axis);
    dlg.LoadPageOptions(axis);

    if (dlg.ShowModal() != wxID_OK)
        {
        return;
        }

    // take the axis off of its graphs first, so that graphs no longer connected to it
    // show their own axes and the edited axis is built from the graphs' own ranges
    const auto previousAxisChildren = GetCommonAxisChildren(canvas);
    const auto oldAxis = canvas->GetFixedObject(axisRow, axisCol);
    canvas->SetFixedObject(axisRow, axisCol, nullptr);
    ReleaseCommonAxisChildren(canvas, previousAxisChildren);

    auto commonAxis = dlg.BuildCommonAxis();
    if (commonAxis == nullptr)
        {
        // put the original axis back on its graphs
        canvas->SetFixedObject(axisRow, axisCol, oldAxis);
        UpdateCanvas(canvas);
        return;
        }

    canvas->SetFixedObject(axisRow, axisCol, std::move(commonAxis));

    UpdateCanvas(canvas);

    GetDocument()->Modify(true);
    }

//-------------------------------------------
void WisteriaView::UpdateCanvas(Wisteria::Canvas* canvas)
    {
    Wisteria::CommonAxisBuilder::ReapplyToChildren(canvas);
    canvas->ZoomReset();
    canvas->CalcRowDimensions();
    canvas->ResetResizeDelay();
    canvas->SendSizeEvent();
    canvas->Refresh();
    }

//-------------------------------------------
void WisteriaView::RefreshPagePrintSettings()
    {
    for (auto* page : m_pages)
        {
        ApplyGlobalPrintSettings(page);
        page->FitToPageWhenPrinting(true);
        page->SetSizeFromPaperSize();
        page->MaintainAspectRatio(true);
        UpdateCanvas(page);
        }
    // graphs only print with these settings; on screen, they fill the window
    for (auto* graphCanvas : m_graphs)
        {
        ApplyGlobalPrintSettings(graphCanvas);
        }
    }

//-------------------------------------------
void WisteriaView::ApplyGlobalPrintSettings(Wisteria::Canvas* canvas)
    {
    if (canvas != nullptr)
        {
        auto& appSettings = wxGetApp().GetAppSettings();
        auto& printData = canvas->GetPrinterSettings();
        printData.SetOrientation(
            static_cast<wxPrintOrientation>(appSettings->GetPrintOrientation()));
        printData.SetPaperId(appSettings->GetPaperId());
        }
    }
