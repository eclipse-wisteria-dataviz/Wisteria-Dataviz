///////////////////////////////////////////////////////////////////////////////
// Name:        canvas.cpp
// Author:      Blake Madden
// Copyright:   (c) 2005-2026 Blake Madden
// License:     3-Clause BSD license
// SPDX-License-Identifier: BSD-3-Clause
///////////////////////////////////////////////////////////////////////////////

#include "canvas.h"
#include "../graphs/filterablegraph.h"
#include "../graphs/graph2d.h"
#include "../graphs/kpicard.h"
#include "../graphs/table.h"
#include "../graphs/waffle_chart.h"
#include "../reporting/reportprintout.h"
#include "../ui/dialogs/pdfexportdlg.h"
#include "axis.h"
#include "colorbrewer.h"
#include <array>
#include <memory>
#include <set>
#include <utility>
#include <wx/paper.h>
#include <wx/pdfdc.h>
#include <wx/xrc/xmlres.h>

wxDEFINE_EVENT(wxEVT_WISTERIA_CANVAS_DCLICK, wxCommandEvent);
wxDEFINE_EVENT(wxEVT_WISTERIA_CANVAS_SELECTION_CHANGED, wxCommandEvent);
wxDEFINE_EVENT(wxEVT_WISTERIA_CANVAS_COPY_GRAPH, wxCommandEvent);

wxIMPLEMENT_DYNAMIC_CLASS(Wisteria::Canvas, wxScrolledWindow)

    namespace Wisteria
    {
    //------------------------------------------------------
    void Canvas::SetSizeFromPaperSize()
        {
        auto printOut = std::make_unique<ReportPrintout>(std::vector<Canvas*>{ this }, GetLabel());
#if defined(__WXMSW__) || defined(__WXOSX__)
        wxPrinterDC dc = wxPrinterDC(GetPrinterSettings());
#else
        wxPostScriptDC dc = wxPostScriptDC(GetPrinterSettings());
#endif
        printOut->SetUp(dc);

        const auto originalMinWidth = GetCanvasMinWidthDIPs();

        int w{ 0 }, h{ 0 };
        printOut->GetPageSizePixels(&w, &h);
        const auto scaledHeight = geometry::rescaled_height(std::make_pair(w, h), originalMinWidth);

        if (scaledHeight > 0) // sanity check in case page size calc failed
            {
            SetCanvasMinHeightDIPs(scaledHeight);
            // recalculate the row and column proportions for the new drawing area
            CalcRowDimensions();
            CalcAllSizes(dc);
            }
        }

    //------------------------------------------------------
    void Canvas::OnPrint([[maybe_unused]]
                         wxCommandEvent &
                         event)
        {
        auto printOut = std::make_unique<ReportPrintout>(std::vector<Canvas*>{ this }, GetLabel());
#if defined(__WXMSW__) || defined(__WXOSX__)
        wxPrinterDC dc = wxPrinterDC(GetPrinterSettings());
#else
        wxPostScriptDC dc = wxPostScriptDC(GetPrinterSettings());
#endif
        printOut->SetUp(dc);

        wxPrinter printer;
        printer.GetPrintDialogData().SetPrintData(GetPrinterSettings());
        printer.GetPrintDialogData().SetAllPages(true);
        printer.GetPrintDialogData().SetFromPage(1);
        printer.GetPrintDialogData().SetMinPage(1);
        printer.GetPrintDialogData().EnableSelection(false);

        if (!printer.Print(this, printOut.get(), true))
            {
            // Just show a message if a real error occurred. They may have just cancelled.
            if (wxPrinter::GetLastError() == wxPRINTER_ERROR)
                {
                wxMessageBox(_(L"An error occurred while printing.\n"
                               "Your default printer may not be set correctly."),
                             _(L"Print"), wxOK | wxICON_WARNING);
                }
            }
        SetPrinterSettings(printer.GetPrintDialogData().GetPrintData());
        }

    //------------------------------------------------------
    void Canvas::OnPreview([[maybe_unused]]
                           wxCommandEvent &
                           event)
        {
            // note that previewing isn't done on macOS or GTK+ as it has its own native previewing
            // built into its print dialog
#if defined(__WXMSW__)
        // From wxWidgets's docs:
        // Do not explicitly delete the printout objects once this constructor has been called,
        // since they will be deleted in the wxPrintPreview destructor.
        // The same does not apply to the (printer) data argument.
        ReportPrintout* printOut = new ReportPrintout(std::vector<Canvas*>{ this }, GetLabel());
        ReportPrintout* printOutForPrinting =
            new ReportPrintout(std::vector<Canvas*>{ this }, GetLabel());
        wxPrinterDC dc = wxPrinterDC(GetPrinterSettings());
        wxPrinterDC dc2 = wxPrinterDC(GetPrinterSettings());

        printOut->SetUp(dc);
        printOutForPrinting->SetUp(dc2);

        // wxPreviewFrame may take ownership, don't use smart pointer here
        wxPrintPreview* preview =
            new wxPrintPreview(printOut, printOutForPrinting, &GetPrinterSettings());
        preview->GetPrintDialogData().SetPrintData(GetPrinterSettings());
        preview->GetPrintDialogData().SetAllPages(true);
        preview->GetPrintDialogData().SetFromPage(1);
        preview->GetPrintDialogData().SetMinPage(1);
        preview->GetPrintDialogData().EnableSelection(false);

        if (!preview->IsOk())
            {
            wxDELETE(preview);
            wxMessageBox(_(L"An error occurred while previewing.\n"
                           "Your default printer may not be set correctly."),
                         _(L"Print Preview"), wxOK | wxICON_WARNING);
            return;
            }
        int x{ 0 }, y{ 0 }, width{ 0 }, height{ 0 };
        wxClientDisplayRect(&x, &y, &width, &height);
        wxPreviewFrame* frame = new wxPreviewFrame(preview, this, _(L"Print Preview"),
                                                   wxDefaultPosition, wxSize{ width, height });

        frame->Centre(wxBOTH);
        frame->Initialize();
        frame->Show();
#else
        wxFAIL_MSG(L"Print preview is Windows only!");
#endif
        }

    //------------------------------------------------------
    void Canvas::OnContextMenu([[maybe_unused]]
                               wxContextMenuEvent &
                               event)
        {
        PopupMenu(&m_menu);
        }

    //------------------------------------------------------
    void Canvas::OnCopy([[maybe_unused]]
                        wxCommandEvent &
                        event)
        {
        if (Settings::IsReportEditingEnabled())
            {
            // reset cached copied objects
            ClearItemClipboards();
            // find the single selected item across all object collections
            std::shared_ptr<GraphItems::GraphItemBase> singleSelected;
            size_t totalSelected{ 0 };
            for (auto& row : GetFixedObjects())
                {
                for (auto& obj : row)
                    {
                    if (obj != nullptr && obj->IsSelected())
                        {
                        singleSelected = obj;
                        ++totalSelected;
                        }
                    }
                }
            for (const auto& obj : GetFreeFloatingObjects())
                {
                if (obj && obj->IsSelected())
                    {
                    singleSelected = obj;
                    ++totalSelected;
                    }
                }
            for (const auto& title : GetTitles())
                {
                if (title && title->IsSelected())
                    {
                    singleSelected = title;
                    ++totalSelected;
                    }
                }
            if (totalSelected > 0)
                {
                if (totalSelected == 1 && singleSelected != nullptr)
                    {
                    if (singleSelected->IsKindOf(CLASSINFO(GraphItems::Label)))
                        {
                        m_labelClipboard = std::make_shared<GraphItems::Label>(
                            *std::static_pointer_cast<GraphItems::Label>(singleSelected));
                        return;
                        }
                    if (singleSelected->IsKindOf(CLASSINFO(GraphItems::Image)))
                        {
                        m_imageClipboard = std::make_shared<GraphItems::Image>(
                            *std::static_pointer_cast<GraphItems::Image>(singleSelected));
                        return;
                        }
                    // check FillableShape before Shape since it derives from Shape
                    if (singleSelected->IsKindOf(CLASSINFO(GraphItems::FillableShape)))
                        {
                        m_shapeClipboard = std::make_shared<GraphItems::FillableShape>(
                            *std::static_pointer_cast<GraphItems::FillableShape>(singleSelected));
                        return;
                        }
                    if (singleSelected->IsKindOf(CLASSINFO(GraphItems::Shape)))
                        {
                        m_shapeClipboard = std::make_shared<GraphItems::Shape>(
                            *std::static_pointer_cast<GraphItems::Shape>(singleSelected));
                        return;
                        }
                    if (singleSelected->IsKindOf(CLASSINFO(Graphs::FilterableGraph)))
                        {
                        wxMessageBox(_(L"Graphs with a data filter cannot be copied."),
                                     _(L"Copy Item"), wxOK | wxICON_ERROR);
                        return;
                        }
                    if (singleSelected->IsKindOf(CLASSINFO(Graphs::Graph2D)))
                        {
                        wxCommandEvent copyEvent(wxEVT_WISTERIA_CANVAS_COPY_GRAPH, GetId());
                        copyEvent.SetEventObject(this);
                        copyEvent.SetClientData(singleSelected.get());
                        GetEventHandler()->ProcessEvent(copyEvent);
                        return;
                        }
                    }
                wxMessageBox((totalSelected == 1) ? _(L"No copyable item selected.") :
                                                    _(L"Please select only one item to copy."),
                             _(L"Copy Item"), wxOK | wxICON_INFORMATION);
                return;
                }
            // nothing selected: fall through to copy the full canvas below
            }

        if (wxTheClipboard->Open())
            {
            wxTheClipboard->Clear();
            // new bitmap to be used by memory DC
            wxBitmap canvasBitmap;
            canvasBitmap.CreateWithDIPSize(
                wxSize(GetCanvasRectDIPs().GetWidth(), GetCanvasRectDIPs().GetHeight()),
                GetDPIScaleFactor());
            wxMemoryDC memDc(canvasBitmap);
            memDc.Clear();
#ifdef __WXMSW__
            wxGraphicsContext* context{ nullptr };
            auto renderer = wxGraphicsRenderer::GetDirect2DRenderer();
            if (renderer)
                {
                context = renderer->CreateContext(memDc);
                }

            if (context != nullptr)
                {
                wxGCDC gcdc(context);
                OnDraw(gcdc);
                }
            else
                {
                wxGCDC gcdc(memDc);
                OnDraw(gcdc);
                }
#else
            wxGCDC gcdc(memDc);
            OnDraw(gcdc);
#endif
            // unlock the image from the DC
            memDc.SelectObject(wxNullBitmap);

            wxTheClipboard->SetData(new wxBitmapDataObject(canvasBitmap));
            wxTheClipboard->Close();
            }
        }

    //------------------------------------------------------
    void Canvas::OnSave([[maybe_unused]]
                        wxCommandEvent &
                        event)
        {
        const wxString openTag(L"<span style='font-weight:bold;'>");
        const wxString closeTag(L"</span><br />");
        wxArrayString choices, descriptions;
        choices.Add(L"PNG");
        descriptions.Add(
            openTag + _(L"Portable Network Graphics") + closeTag +
            _(L"A lossless-compressed image format. "
              "The image can be compressed to a smaller size without any loss of quality."));
        choices.Add(L"JPG");
        descriptions.Add(openTag + _DT(L"Joint Photographic Experts Group") + closeTag +
                         _(L"A lossy-compressed image format. Some image quality may be lost, "
                           "compared to other formats such as PNG."));
        choices.Add(L"BMP");
        descriptions.Add(openTag + _DT(L"Bitmap") + closeTag +
                         _(L"An uncompressed raster (i.e., pixel based) image format."));
        choices.Add(L"TIFF");
        descriptions.Add(openTag + _DT(L"Tagged Image File Format") + closeTag +
                         _(L"This format can either be compressed or uncompressed "
                           "and offers both lossy and lossless compression. "
                           "This format is generally preferred for desktop publishing."));
        choices.Add(L"TARGA");
        descriptions.Add(openTag + _DT(L"Truevision Advanced Raster Graphics Adapter") + closeTag +
                         _(L"A raster (i.e., pixel based) image format."));
        choices.Add(L"GIF");
        descriptions.Add(openTag + _DT(L"Graphics Interchange Format") + closeTag +
                         _(L"A raster (i.e., pixel based) image format. "
                           "Note that this image format is limited to 256 colors."));
        choices.Add(L"SVG");
        descriptions.Add(openTag + _DT(L"Scalable Vector Graphics") + closeTag +
                         _(L"A format that uses vector (rather than raster) drawing. "
                           "Vector-based images can be scaled to much larger sizes, "
                           "without the loss of quality that raster images would experience."));
        choices.Add(L"WebP");
        descriptions.Add(openTag + _DT(L"Web Picture") + closeTag +
                         _(L"A replacement for JPEG, PNG, and GIF file formats "
                           "which supports both lossy and lossless compression."));
        choices.Add(L"PDF");
        descriptions.Add(openTag + _DT(L"Portable Document Format") + closeTag +
                         _(L"A vector-based document format that preserves text "
                           "and graphics at any scale."));
        UI::RadioBoxDlg exportTypesDlg(this, _(L"Select Image Format"), wxString{},
                                       _(L"Image formats:"), _(L"Export Image"), choices,
                                       descriptions);
        if (exportTypesDlg.ShowModal() != wxID_OK)
            {
            return;
            }
        wxString fileFilter;
        switch (exportTypesDlg.GetSelection())
            {
        case 0:
            fileFilter = L"PNG (*.png)|*.png";
            break;
        case 1:
            fileFilter = L"JPEG (*.jpg;*.jpeg;*.jpe)|*.jpg;*.jpeg;*.jpe";
            break;
        case 2:
            fileFilter = L"Bitmap (*.bmp)|*.bmp";
            break;
        case 3:
            fileFilter = L"TIFF (*.tif;*.tiff)|*.tif;*.tiff";
            break;
        case 4:
            fileFilter = L"TARGA (*.tga)|*.tga";
            break;
        case 5:
            fileFilter = L"GIF (*.gif)|*.gif";
            break;
        case 6:
            fileFilter = L"SVG (*.svg)|*.svg";
            break;
        case 7:
            fileFilter = _DT(L"WebP (*.webp)|*.webp");
            break;
        case 8:
            fileFilter = L"PDF (*.pdf)|*.pdf";
            break;
        default:
            fileFilter = L"PNG (*.png)|*.png";
            };
        wxFileDialog dialog(this, _(L"Save Image"), wxString{}, GetLabel(), fileFilter,
                            wxFD_SAVE | wxFD_OVERWRITE_PROMPT);

        if (dialog.ShowModal() != wxID_OK)
            {
            return;
            }

        wxFileName filePath = dialog.GetPath();
        // in case the extension is missing then use the selected filter
        if (filePath.GetExt().empty())
            {
            switch (exportTypesDlg.GetSelection())
                {
            case 0:
                filePath.SetExt(L"png");
                break;
            case 1:
                filePath.SetExt(L"jpg");
                break;
            case 2:
                filePath.SetExt(L"bmp");
                break;
            case 3:
                filePath.SetExt(L"tif");
                break;
            case 4:
                filePath.SetExt(L"tga");
                break;
            case 5:
                filePath.SetExt(L"gif");
                break;
            case 6:
                filePath.SetExt(L"svg");
                break;
            case 7:
                filePath.SetExt(L"webp");
                break;
            case 8:
                filePath.SetExt(L"pdf");
                break;
            default:
                filePath.SetExt(L"png");
                };
            }

        const wxFileName fn(filePath);

        // new bitmap to be used by preview image
        // (scale down size if on HiDPI)
        wxBitmap previewImg;
        previewImg.CreateWithDIPSize(GetCanvasRectDIPs().GetSize(), GetDPIScaleFactor());
        wxMemoryDC memDc(previewImg);
        memDc.Clear();
        wxGCDC gcdc(memDc);
        OnDraw(gcdc);
        DrawWatermarkLabel(gcdc);
        memDc.SelectObject(wxNullBitmap);

        UI::ImageExportOptions imgOptions;
        imgOptions.m_imageSize = GetCanvasRectDIPs().GetSize();

        wxString ext{ fn.GetExt() };
        UI::ImageExportDlg optionsDlg(this, GraphItems::Image::GetImageFileTypeFromExtension(ext),
                                      previewImg, imgOptions);
        optionsDlg.SetHelpTopic(m_helpProjectPath, m_exportHelpTopic);

        PdfExportOptions pdfOptions;
        pdfOptions.m_title = GetLabel();

        if (ext.CmpNoCase(L"pdf") == 0)
            {
            UI::PdfExportDlg pdfOptionsDlg(this, GetPrinterSettings(), pdfOptions);
            pdfOptionsDlg.SetHelpTopic(m_helpProjectPath, m_exportHelpTopic);
            if (pdfOptionsDlg.ShowModal() != wxID_OK)
                {
                return;
                }
            SetPrinterSettings(pdfOptionsDlg.GetPrintData());
            pdfOptions = pdfOptionsDlg.GetOptions();
            }
        // no options for SVG (since size doesn't matter),
        // so don't bother showing the dialog for that
        else if (ext.CmpNoCase(L"svg") != 0)
            {
            if (optionsDlg.ShowModal() != wxID_OK)
                {
                return;
                }
            }

        Save(filePath, optionsDlg.GetOptions(), pdfOptions);
        }

    //--------------------------------------------------
    void Canvas::ApplyAutoAccessibilityAttributes()
        {
        for (auto& row : m_fixedObjects)
            {
            for (auto& obj : row)
                {
                if (obj != nullptr)
                    {
                    obj->SetAutoAccessibilityAttributes();
                    }
                }
            }
        }

    //--------------------------------------------------
    void Canvas::FillChartIds()
        {
        std::vector<Graphs::Graph2D*> allGraphs;
        std::vector<Graphs::FilterableGraph*> allFilterableGraphs;
        std::vector<GraphItems::GraphItemBase*> unassignedGraphs;
        std::set<long> usedIds;
        std::set<const GraphItems::GraphItemBase*> liveObjects;
        for (auto& row : m_fixedObjects)
            {
            for (auto& obj : row)
                {
                if (obj == nullptr)
                    {
                    continue;
                    }
                liveObjects.insert(obj.get());
                GraphItems::GraphItemBase* graph{ nullptr };
                if (auto* graph2D = dynamic_cast<Graphs::Graph2D*>(obj.get()); graph2D != nullptr)
                    {
                    allGraphs.push_back(graph2D);
                    graph = graph2D;
                    }
                else if (auto* filterableGraph = dynamic_cast<Graphs::FilterableGraph*>(obj.get());
                         filterableGraph != nullptr)
                    {
                    allFilterableGraphs.push_back(filterableGraph);
                    graph = filterableGraph;
                    }
                if (graph == nullptr)
                    {
                    continue;
                    }
                if (graph->GetId() == wxID_ANY)
                    {
                    unassignedGraphs.push_back(graph);
                    }
                else
                    {
                    usedIds.insert(graph->GetId());
                    }
                }
            }

        long nextId{ 0 };
        for (auto* graph : unassignedGraphs)
            {
            while (usedIds.contains(nextId))
                {
                ++nextId;
                }
            graph->SetId(nextId);
            usedIds.insert(nextId);
            ++nextId;
            }

        // Legends are stamped with their chart's ID when they're created, which may be
        // before that ID is finalized above, so re-sync them now. A legend that's no
        // longer actually on the canvas is skipped.
        for (auto* graph : allGraphs)
            {
            for (auto* legend : graph->GetCreatedLegends())
                {
                if (legend != nullptr && liveObjects.contains(legend))
                    {
                    legend->SetId(graph->GetId());
                    }
                }
            }
        for (const auto* filterableGraph : allFilterableGraphs)
            {
            if (const auto legend = filterableGraph->GetLegend();
                legend != nullptr && liveObjects.contains(legend.get()))
                {
                legend->SetId(filterableGraph->GetId());
                }
            }
        }

    //--------------------------------------------------
    std::vector<std::shared_ptr<Graphs::FilterableGraph>> Canvas::GetFilterableGraphs() const
        {
        std::vector<std::shared_ptr<Graphs::FilterableGraph>> filterableGraphs;
        for (const auto& row : GetFixedObjects())
            {
            for (const auto& obj : row)
                {
                if (auto filterableGraph = std::dynamic_pointer_cast<Graphs::FilterableGraph>(obj);
                    filterableGraph != nullptr)
                    {
                    filterableGraphs.push_back(std::move(filterableGraph));
                    }
                }
            }
        return filterableGraphs;
        }

    //--------------------------------------------------
    bool Canvas::Save(const wxFileName& filePath, const UI::ImageExportOptions& options,
                      const PdfExportOptions& pdfOptions)
        {
        // immediately recalc everything when we change the canvas size
        const CanvasResizeDelayChanger resizeDelay{ *this };
        DelayResizing(false);

        // refresh auto-generated accessibility text so the export reflects the
        // canvas's current state even if no items have been edited recently
        ApplyAutoAccessibilityAttributes();
        FillChartIds();

        // create the folder to the filepath, if necessary
        wxFileName::Mkdir(filePath.GetPath(), wxS_DIR_DEFAULT, wxPATH_MKDIR_FULL);

        wxFileName{ filePath.GetFullPath() }.SetPermissions(wxS_DEFAULT);

        wxCoord width = GetCanvasRectDIPs().GetWidth(), height = GetCanvasRectDIPs().GetHeight();

        // use custom size for image if supplied by caller; otherwise, just use the client size
        if (options.m_imageSize.GetWidth() > 0)
            {
            width = options.m_imageSize.GetWidth();
            }
        if (options.m_imageSize.GetHeight() > 0)
            {
            height = options.m_imageSize.GetHeight();
            }

        const wxWindowUpdateLocker wl{ this };
        const FitToSaveOptionsChanger fpc(this, wxSize{ width, height });

        if (filePath.GetExt().CmpNoCase(L"svg") == 0)
            {
            wxSize canvasMinSize = GetCanvasRectDIPs().GetSize();
            canvasMinSize.SetWidth(std::max(GetCanvasMinWidthDIPs(), canvasMinSize.GetWidth()));
            canvasMinSize.SetHeight(std::max(GetCanvasMinHeightDIPs(), canvasMinSize.GetHeight()));

            wxSVGFileDC svg{ filePath.GetFullPath(), canvasMinSize.GetWidth(),
                             canvasMinSize.GetHeight(), wxSVG_DEFAULT_DPI, GetLabel() };
            svg.SetBitmapHandler(new wxSVGBitmapEmbedHandler{});
            // rescale everything to the SVG DC's scaling
            const wxEventBlocker blocker(this); // prevent resize event
            CalcAllSizes(svg);
            OnDraw(svg);
            DrawWatermarkLabel(svg);
            // readjust the measurements to the canvas's DC
            wxGCDC gdc(this);
            CalcAllSizes(gdc);
            return true;
            }

        if (filePath.GetExt().CmpNoCase(L"pdf") == 0)
            {
            // save canvas state before resizing layout for PDF
            const wxRect savedRectDIPs{ m_rectDIPs };
            const wxSize savedMinSizeDIPs{ m_canvasMinSizeDIPs };
            wxPrintData printData = GetPrinterSettings();
            printData.SetFilename(filePath.GetFullPath());
            wxPdfDC pdfDC(printData);
            // render fonts at their point size (rather than scaled to the screen's PPI)
            // so that text matches the DC's DIP scaling
            pdfDC.SetMapModeStyle(wxPDF_MAPMODESTYLE_PDF);
            pdfDC.SetMapMode(wxMM_POINTS);
            if (pdfDC.StartDoc(pdfOptions.m_title.empty() ? GetLabel() : pdfOptions.m_title))
                {
                pdfDC.GetPdfDocument()->SetTitle(pdfOptions.m_title);
                pdfDC.GetPdfDocument()->SetAuthor(pdfOptions.m_author);
                pdfDC.GetPdfDocument()->SetSubject(pdfOptions.m_subject);
                pdfDC.GetPdfDocument()->SetKeywords(pdfOptions.m_keywords);
                pdfDC.GetPdfDocument()->SetCompression(pdfOptions.m_compress);
                // NOLINTNEXTLINE(cppcoreguidelines-pro-type-static-cast-downcast)
                pdfDC.GetPdfDocument()->SetCreator(wxTheApp->GetAppDisplayName());

                pdfDC.StartPage();
                // use the same formula as wxPdfDocument::BeginPage to get exact page pts,
                // avoiding the integer truncation in pdfDC.GetSize()
                auto* paper = wxThePrintPaperDatabase->FindPaperType(printData.GetPaperId());
                if (paper == nullptr)
                    {
                    paper = wxThePrintPaperDatabase->FindPaperType(wxPAPER_A4);
                    }
                if (paper != nullptr)
                    {
                    const bool landscape = printData.GetOrientation() == wxLANDSCAPE;
                    const auto paperSzTenthsMM = paper->GetSize();
                    // the DC's logical units per inch (not necessarily PDF points)
                    const auto pdfPPI{ static_cast<double>(pdfDC.GetPPI().GetWidth()) };
                    const wxSize logicalSize(wxRound((landscape ? paperSzTenthsMM.GetHeight() :
                                                                  paperSzTenthsMM.GetWidth()) /
                                                     254.0 * pdfPPI),
                                             wxRound((landscape ? paperSzTenthsMM.GetWidth() :
                                                                  paperSzTenthsMM.GetHeight()) /
                                                     254.0 * pdfPPI));

                    const int leftMargin = pdfDC.ToDIP(wxSize{ 5, 0 }).GetWidth();
                    const int topMargin = pdfDC.ToDIP(wxSize{ 0, 0 }).GetHeight();
                    const int rightMargin = pdfDC.ToDIP(wxSize{ 10, 0 }).GetWidth();
                    const int bottomMargin = pdfDC.ToDIP(wxSize{ 0, 10 }).GetHeight();

                    const wxSize dipSize = pdfDC.ToDIP(logicalSize);
                    const int dipW = dipSize.GetWidth() - leftMargin - rightMargin;
                    const int dipH = dipSize.GetHeight() - topMargin - bottomMargin;
                    m_rectDIPs.SetSize(wxSize{ dipW, dipH });
                    m_canvasMinSizeDIPs = wxSize{ dipW, dipH };
                    pdfDC.SetDeviceOrigin(leftMargin, topMargin);
                    }
                const wxEventBlocker blocker{ this };
                CalcAllSizes(pdfDC);
                // The DC's graphics context ignores the DC's device origin, but its transform
                // applies to the whole page (including what the DC draws). Position the
                // content through the context alone so that both are offset only once.
                auto* gc = pdfDC.GetGraphicsContext();
                if (gc != nullptr)
                    {
                    const wxPoint origin{ pdfDC.GetDeviceOrigin() };
                    pdfDC.SetDeviceOrigin(0, 0);
                    gc->PushState();
                    gc->Translate(pdfDC.DeviceToLogicalXRel(origin.x),
                                  pdfDC.DeviceToLogicalYRel(origin.y));
                    }
                OnDraw(pdfDC);
                DrawWatermarkLabel(pdfDC);
                if (gc != nullptr)
                    {
                    gc->PopState();
                    }
                pdfDC.EndPage();
                pdfDC.EndDoc();
                }
            // restore canvas state before recalculating for the screen DC
            m_rectDIPs = savedRectDIPs;
            m_canvasMinSizeDIPs = savedMinSizeDIPs;
            wxGCDC gdc(this);
            CalcAllSizes(gdc);
            return true;
            }

        wxString ext{ filePath.GetExt() };
        const wxBitmapType imageType = GraphItems::Image::GetImageFileTypeFromExtension(ext);

        // new bitmap to be used by memory DC
        wxBitmap exportFile;
        exportFile.CreateWithDIPSize(wxSize{ width, height }, GetDPIScaleFactor());
        GraphItems::Image::SetOpacity(exportFile, wxALPHA_OPAQUE, false);
        wxMemoryDC memDc(exportFile);
        memDc.Clear();
#ifdef __WXMSW__
        wxGraphicsContext* context{ nullptr };
        auto renderer = wxGraphicsRenderer::GetDirect2DRenderer();
        if (renderer)
            {
            context = renderer->CreateContext(memDc);
            }

        if (context != nullptr)
            {
            wxGCDC gcdc(context);
            OnDraw(gcdc);
            DrawWatermarkLabel(gcdc);
            }
        else
            {
            wxGCDC gcdc(memDc);
            OnDraw(gcdc);
            DrawWatermarkLabel(gcdc);
            }
#else
        wxGCDC gcdc(memDc);
        OnDraw(gcdc);
        DrawWatermarkLabel(gcdc);
#endif
        // unlock the image from the DC
        memDc.SelectObject(wxNullBitmap);

        // save image with contents of the DC to a file
        wxImage img(exportFile.ConvertToImage());

        img.SetOption(wxIMAGE_OPTION_RESOLUTIONUNIT, wxIMAGE_RESOLUTION_INCHES);
        img.SetOption(wxIMAGE_OPTION_RESOLUTIONX, Settings::GetImageResolutionDPI().GetWidth());
        img.SetOption(wxIMAGE_OPTION_RESOLUTIONY, Settings::GetImageResolutionDPI().GetHeight());

        // color mode
        if (options.m_mode ==
            static_cast<decltype(options.m_mode)>(UI::ImageExportOptions::ColorMode::Grayscale))
            {
            img = img.ConvertToGreyscale();
            }

        // image specific options
        if (imageType == wxBITMAP_TYPE_TIF)
            {
            img.SetOption(wxIMAGE_OPTION_COMPRESSION, static_cast<int>(options.m_tiffCompression));
            }
        else if (imageType == wxBITMAP_TYPE_JPEG)
            {
            img.SetOption(wxIMAGE_OPTION_QUALITY, 100);
            }
        else if (imageType == wxBITMAP_TYPE_PNG)
            {
            img.SetOption(wxIMAGE_OPTION_PNG_COMPRESSION_LEVEL, 9);
            if (!GetLabel().empty())
                {
                img.SetOption(wxIMAGE_OPTION_PNG_DESCRIPTION, GetLabel());
                }
            } // max compression
        else if (imageType == wxBITMAP_TYPE_GIF)
            {
            // "dumb" image down to 256 colors
            wxQuantize::Quantize(img, img, 256);
            img.ConvertAlphaToMask();
            // use the comment field too
            if (!GetLabel().empty())
                {
                img.SetOption(wxIMAGE_OPTION_GIF_COMMENT, GetLabel());
                }
            }

        if (!img.SaveFile(filePath.GetFullPath(), imageType))
            {
            wxMessageBox(
                wxString::Format(_(L"Failed to save image\n(%s)."), filePath.GetFullPath()),
                _(L"Save Error"), wxOK | wxICON_EXCLAMATION);
            return false;
            }
        return true;
        }

    //------------------------------------------
    Canvas::Canvas(wxWindow * parent, int itemId, const wxPoint& pos, const wxSize& size,
                   const long flags)
        : wxScrolledWindow(parent, itemId, pos, size,
                           flags | wxBORDER_NONE | wxVSCROLL | wxHSCROLL | wxALWAYS_SHOW_SB |
                               wxFULL_REPAINT_ON_RESIZE)
        {
        m_watermarkFont.MakeBold();
        SetCanvasMinWidthDIPs(GetDefaultCanvasWidthDIPs());
        SetCanvasMinHeightDIPs(GetDefaultCanvasHeightDIPs());
        wxWindow::SetBackgroundStyle(wxBG_STYLE_CUSTOM);
        wxWindow::SetBackgroundColour(Colors::ColorBrewer::GetColor(Colors::Color::White));
        SetVirtualSize(size);
        SetScrollRate(10, 10);
        wxGCDC gdc(this);
        CalcAllSizes(gdc);

        m_menu.Append(wxID_COPY, _(L"Copy"));
        m_menu.AppendSeparator();
        m_menu.Append(wxID_PRINT, _(L"Print"));
        // wx framework and arbitrarily disable wxID_SAVE in higher level menus if the active
        // document is not dirty, so use our own internal Save ID
        m_menu.Append(XRCID("ID_SAVE_ITEM"), _(L"Save"));

        m_resizeTimer.SetOwner(this);

        Bind(wxEVT_MENU, [this]([[maybe_unused]] wxCommandEvent&) { ZoomIn(); }, wxID_ZOOM_IN);

        Bind(wxEVT_MENU, [this]([[maybe_unused]] wxCommandEvent&) { ZoomOut(); }, wxID_ZOOM_OUT);

        Bind(wxEVT_MENU, [this]([[maybe_unused]] wxCommandEvent&) { ZoomReset(); }, wxID_ZOOM_FIT);

        Bind(wxEVT_MENU, [this]([[maybe_unused]] wxCommandEvent&) { SelectAll(); }, wxID_SELECTALL);

        Bind(wxEVT_TIMER,
             [this]([[maybe_unused]] wxTimerEvent&)
             {
                 m_blockResize = false;
                 wxSizeEvent event(GetSize());
                 OnResize(event);
                 Refresh();
                 Update();
             });

        Bind(wxEVT_KEY_DOWN, &Canvas::OnKeyDown, this);
        Bind(wxEVT_PAINT, &Canvas::OnPaint, this);
        Bind(wxEVT_SIZE, &Canvas::OnResize, this);
        Bind(wxEVT_CONTEXT_MENU, &Canvas::OnContextMenu, this);
        Bind(wxEVT_MENU, &Canvas::OnSave, this, wxID_SAVE);
        Bind(wxEVT_MENU, &Canvas::OnSave, this, XRCID("ID_SAVE_ITEM"));
        Bind(wxEVT_MENU, &Canvas::OnCopy, this, wxID_COPY);
        Bind(wxEVT_MENU, &Canvas::OnPreview, this, wxID_PREVIEW);
        Bind(wxEVT_MENU, &Canvas::OnPrint, this, wxID_PRINT);
        // numerous mouse events
        Bind(wxEVT_LEFT_DOWN, &Canvas::OnMouseEvents, this);
        Bind(wxEVT_LEFT_UP, &Canvas::OnMouseEvents, this);
        Bind(wxEVT_MIDDLE_DOWN, &Canvas::OnMouseEvents, this);
        Bind(wxEVT_MIDDLE_UP, &Canvas::OnMouseEvents, this);
        Bind(wxEVT_RIGHT_DOWN, &Canvas::OnMouseEvents, this);
        Bind(wxEVT_RIGHT_UP, &Canvas::OnMouseEvents, this);
        Bind(wxEVT_MOTION, &Canvas::OnMouseEvents, this);
        Bind(wxEVT_ENTER_WINDOW, &Canvas::OnMouseEvents, this);
        Bind(wxEVT_LEAVE_WINDOW, &Canvas::OnMouseEvents, this);
        Bind(wxEVT_LEFT_DCLICK, &Canvas::OnMouseEvents, this);
        Bind(wxEVT_MIDDLE_DCLICK, &Canvas::OnMouseEvents, this);
        Bind(wxEVT_RIGHT_DCLICK, &Canvas::OnMouseEvents, this);
        Bind(wxEVT_MOUSEWHEEL, &Canvas::OnMouseEvents, this);
        Bind(wxEVT_AUX1_DOWN, &Canvas::OnMouseEvents, this);
        Bind(wxEVT_AUX1_UP, &Canvas::OnMouseEvents, this);
        Bind(wxEVT_AUX1_DCLICK, &Canvas::OnMouseEvents, this);
        Bind(wxEVT_AUX2_DOWN, &Canvas::OnMouseEvents, this);
        Bind(wxEVT_AUX2_UP, &Canvas::OnMouseEvents, this);
        Bind(wxEVT_AUX2_DCLICK, &Canvas::OnMouseEvents, this);
        Bind(wxEVT_MAGNIFY, &Canvas::OnMouseEvents, this);
        }

    //----------------------------------------------------------------
    void Canvas::ContrastTitleLabel(GraphItems::Label & title) const
        {
        // start from the client's colors, so that colors adjusted for a previous
        // background are re-evaluated against this one
        title.RestoreContrastedColors();
        const wxColour contrastingColor{ Colors::ColorContrast::BlackOrWhiteContrast(
            GetContrastColor()) };
        if (title.GetFontBackgroundColor().IsOk() &&
            !title.GetFontBackgroundColor().IsTransparent())
            {
            if (title.GetFontBackgroundColor() == GetContrastColor())
                {
                title.ContrastFontBackgroundColor(contrastingColor);
                }
            }
        else if (Colors::ColorContrast::IsLowContrast(title.GetFontColor(), GetContrastColor()))
            {
            title.ContrastFontColor(contrastingColor);
            }
        if (title.GetHeaderInfo().IsEnabled() &&
            Colors::ColorContrast::IsLowContrast(title.GetHeaderInfo().GetFontColor(),
                                                 GetContrastColor()) &&
            // if a font background color is valid, then don't adjust the font color
            !(title.GetFontBackgroundColor().IsOk() &&
              !title.GetFontBackgroundColor().IsTransparent()))
            {
            title.GetHeaderInfo().ContrastFontColor(contrastingColor);
            }
        }

    //----------------------------------------------------------------
    long Canvas::CalcLeftTitles(wxDC & dc, const long spacingWidth)
        {
        const wxRect contentRect{ GetContentAreaRect(dc) };
        const auto minHeightDIPs = static_cast<wxCoord>(
            safe_divide<double>(GetCanvasRectDIPs().GetHeight(), GetScaling()) -
            GetBackgroundMarginsDIPs().GetVertical());
        long leftMarginWidth{ 0 };
        // add the left titles
        for (auto& title : m_leftTitles)
            {
            title.SetDPIScaleFactor(dc.FromDIP(1));
            title.SetScaling(GetScaling());
            title.SetTextOrientation(Orientation::Vertical);
            title.SetAnchorPoint(wxPoint(contentRect.GetLeft() + leftMarginWidth,
                                         contentRect.GetTop() + contentRect.GetHeight()));
            title.SetAnchoring(Anchoring::TopLeftCorner);
            title.SetMinimumUserSizeDIPs(std::nullopt, minHeightDIPs);
            title.SetPageVerticalAlignment(
                (title.GetRelativeAlignment() == RelativeAlignment::Centered) ?
                    PageVerticalAlignment::Centered :
                (title.GetRelativeAlignment() == RelativeAlignment::FlushRight) ?
                    PageVerticalAlignment::TopAligned :
                    PageVerticalAlignment::BottomAligned);
            leftMarginWidth += title.GetBoundingBox(dc).GetWidth() + spacingWidth;
            // contrast the title if its font color (or background color, if in use)
            // is the same as the canvas background
            ContrastTitleLabel(title);
            GetTitles().push_back(std::make_shared<GraphItems::Label>(title));
            }
        return leftMarginWidth;
        }

    //----------------------------------------------------------------
    long Canvas::CalcRightTitles(wxDC & dc, const long spacingWidth)
        {
        const wxRect contentRect{ GetContentAreaRect(dc) };
        const auto minHeightDIPs = static_cast<wxCoord>(
            safe_divide<double>(GetCanvasRectDIPs().GetHeight(), GetScaling()) -
            GetBackgroundMarginsDIPs().GetVertical());
        long rightMarginWidth{ 0 };
        long position = contentRect.GetLeft() + contentRect.GetWidth() - spacingWidth;
        // add the right titles
        for (auto& title : m_rightTitles)
            {
            title.SetDPIScaleFactor(dc.FromDIP(1));
            title.SetScaling(GetScaling());
            title.SetTextOrientation(Orientation::Vertical);
            title.SetAnchorPoint(wxPoint(position, contentRect.GetTop() + contentRect.GetHeight()));
            title.SetAnchoring(Anchoring::BottomLeftCorner);
            title.SetMinimumUserSizeDIPs(std::nullopt, minHeightDIPs);
            title.SetPageVerticalAlignment(
                (title.GetRelativeAlignment() == RelativeAlignment::Centered) ?
                    PageVerticalAlignment::Centered :
                (title.GetRelativeAlignment() == RelativeAlignment::FlushRight) ?
                    PageVerticalAlignment::TopAligned :
                    PageVerticalAlignment::BottomAligned);
            position -= title.GetBoundingBox(dc).GetWidth() + spacingWidth;
            rightMarginWidth += title.GetBoundingBox(dc).GetWidth() + spacingWidth;
            ContrastTitleLabel(title);
            GetTitles().push_back(std::make_shared<GraphItems::Label>(title));
            }
        return rightMarginWidth;
        }

    //----------------------------------------------------------------
    long Canvas::CalcTopTitles(wxDC & dc, const long spacingWidth)
        {
        const wxRect contentRect{ GetContentAreaRect(dc) };
        const auto minWidthDIPs =
            static_cast<wxCoord>(safe_divide<double>(GetCanvasRectDIPs().GetWidth(), GetScaling()) -
                                 GetBackgroundMarginsDIPs().GetHorizontal());
        long topMarginHeight{ 0 };
        // add the top titles
        for (auto& title : m_topTitles)
            {
            title.SetDPIScaleFactor(dc.FromDIP(1));
            title.SetScaling(GetScaling());
            title.SetAnchorPoint(
                wxPoint(contentRect.GetLeft(), contentRect.GetTop() + topMarginHeight));
            title.SetAnchoring(Anchoring::TopLeftCorner);
            title.SetMinimumUserSizeDIPs(minWidthDIPs, std::nullopt);
            title.SetPageHorizontalAlignment(
                (title.GetRelativeAlignment() == RelativeAlignment::Centered) ?
                    PageHorizontalAlignment::Centered :
                (title.GetRelativeAlignment() == RelativeAlignment::FlushRight) ?
                    PageHorizontalAlignment::RightAligned :
                    PageHorizontalAlignment::LeftAligned);
            topMarginHeight += title.GetBoundingBox(dc).GetHeight() + spacingWidth;
            ContrastTitleLabel(title);
            GetTitles().push_back(std::make_shared<GraphItems::Label>(title));
            }
        return topMarginHeight;
        }

    //----------------------------------------------------------------
    long Canvas::CalcBottomTitles(wxDC & dc, const long spacingWidth)
        {
        const wxRect contentRect{ GetContentAreaRect(dc) };
        const auto minWidthDIPs =
            static_cast<wxCoord>(safe_divide<double>(GetCanvasRectDIPs().GetWidth(), GetScaling()) -
                                 GetBackgroundMarginsDIPs().GetHorizontal());
        long bottomMarginHeight{ 0 };
        long position = contentRect.GetTop() + contentRect.GetHeight() - spacingWidth;
        // add the bottom titles
        for (auto& title : m_bottomTitles)
            {
            title.SetDPIScaleFactor(dc.FromDIP(1));
            title.SetScaling(GetScaling());
            title.SetAnchorPoint(wxPoint(contentRect.GetLeft(), position));
            title.SetAnchoring(Anchoring::BottomLeftCorner);
            title.SetMinimumUserSizeDIPs(minWidthDIPs, std::nullopt);
            title.SetPageHorizontalAlignment(
                (title.GetRelativeAlignment() == RelativeAlignment::Centered) ?
                    PageHorizontalAlignment::Centered :
                (title.GetRelativeAlignment() == RelativeAlignment::FlushRight) ?
                    PageHorizontalAlignment::RightAligned :
                    PageHorizontalAlignment::LeftAligned);
            position -= title.GetBoundingBox(dc).GetHeight() + spacingWidth;
            bottomMarginHeight += title.GetBoundingBox(dc).GetHeight() + spacingWidth;
            ContrastTitleLabel(title);
            GetTitles().push_back(std::make_shared<GraphItems::Label>(title));
            }
        return bottomMarginHeight;
        }

    //---------------------------------------------------
    void Canvas::OnResize(wxSizeEvent & event)
        {
        if (m_delayResize && m_blockResize && IsShownOnScreen())
            {
            m_resizeTimer.Stop();
            m_resizeTimer.StartOnce(500); // half a second
            event.Skip();
            return;
            }

        m_resizeTimer.Stop();
        // a layout done while hidden may be stale by the time the canvas is reshown,
        // so let the first resize after that happen immediately
        m_blockResize = IsShownOnScreen();

        wxGCDC gdc(this);
        // if the new size is larger than the canvas itself, then turn off zooming
        if (GetClientRect().GetWidth() > GetCanvasRect(gdc).GetWidth() &&
            GetClientRect().GetHeight() > GetCanvasRect(gdc).GetHeight())
            {
            m_zoomLevel = 0;
            }
        // resize if canvas isn't zoomed into
        if (m_zoomLevel <= 0)
            {
            m_rectDIPs = GetClientRect();
            m_rectDIPs.SetWidth(gdc.ToDIP(m_rectDIPs.GetWidth()));

            if (IsMaintainingAspectRatio())
                {
                const auto heightToWidthRatio =
                    safe_divide<double>(GetCanvasMinHeightDIPs(), GetCanvasMinWidthDIPs());
                // Constrain the width so the proportional height fits in the viewport;
                // prevents the canvas from growing taller than the screen on wide monitors.
                // Reserve a margin on both axes so the page's drop-shadow decoration
                // (drawn past the right and bottom edges) isn't clipped by the viewport.
                const auto shadowMarginDIPs = 2 * PAGE_SHADOW_OFFSET_DIPS;
                const auto clientHeightDIPs = gdc.ToDIP(GetClientRect().GetHeight());
                const auto maxWidthForViewport = static_cast<int>(safe_divide<double>(
                    std::max(clientHeightDIPs - shadowMarginDIPs, 1), heightToWidthRatio));
                m_rectDIPs.SetWidth(
                    std::min(m_rectDIPs.GetWidth() - shadowMarginDIPs, maxWidthForViewport));
                m_rectDIPs.SetHeight(static_cast<int>(m_rectDIPs.GetWidth() * heightToWidthRatio));
                }
            else
                {
                m_rectDIPs.SetHeight(gdc.ToDIP(m_rectDIPs.GetHeight()));
                }

            CalcAllSizes(gdc);
            }

        event.Skip();
        }

    //---------------------------------------------------
    void Canvas::CalcAllSizes(wxDC & dc)
        {
        wxASSERT_MSG(compare_doubles_less_or_equal(
                         std::accumulate(m_rowsInfo.cbegin(), m_rowsInfo.cend(), 0.0,
                                         [](const auto initVal, const auto val) noexcept
                                         { return initVal + val.GetHeightProportion(); }),
                         1),
                     L"Canvas row proportions are more than 100%!");

        /* The rendering area must have a minimum size of 700x500;
           otherwise, it will be crunched up and look bad.*/
        wxSize canvasMinSize = GetCanvasRectDIPs().GetSize();
        canvasMinSize.SetWidth(std::max(GetCanvasMinWidthDIPs(), canvasMinSize.GetWidth()));
        canvasMinSize.SetHeight(std::max(GetCanvasMinHeightDIPs(), canvasMinSize.GetHeight()));
        m_rectDIPs.SetSize(canvasMinSize);
        // position objects at origin; centering is applied via SetDeviceOrigin in OnPaint
        // so exports (which don't go through OnPaint) render from (0,0) without clipping
        m_rectDIPs.SetX(0);
        m_rectDIPs.SetY(0);

        const wxCoord titleSpacingWidth = ScaleToScreenAndCanvas(2, dc);

        // calculate the left/right margins around the canvas and construct the titles
        GetTitles().clear();
        const long leftBorder = CalcLeftTitles(dc, titleSpacingWidth);
        const long topBorder = CalcTopTitles(dc, titleSpacingWidth);
        const long bottomBorder = CalcBottomTitles(dc, titleSpacingWidth);
        const long rightBorder = CalcRightTitles(dc, titleSpacingWidth);

        wxRect fixedObjectRect = GetContentAreaRect(dc);
        fixedObjectRect.x += leftBorder;
        fixedObjectRect.y += topBorder;
        fixedObjectRect.SetWidth(fixedObjectRect.GetWidth() - (leftBorder + rightBorder));
        fixedObjectRect.SetHeight(fixedObjectRect.GetHeight() - (topBorder + bottomBorder));

        // reset all objects' canvas alignments and DPI scaling
        for (auto& fixedObjectsRow : GetFixedObjects())
            {
            for (auto& object : fixedObjectsRow)
                {
                if (object != nullptr)
                    {
                    object->SetContentTop(std::nullopt);
                    object->SetContentBottom(std::nullopt);
                    object->SetContentLeft(std::nullopt);
                    object->SetContentRight(std::nullopt);
                    object->SetDPIScaleFactor(dc.FromDIP(1));
                    }
                }
            }

        if constexpr (Settings::IsDebugFlagEnabled(DebugSettings::DrawExtraInformation))
            {
            m_debugInfo = wxString::Format(
                _DT(L"Canvas scaling: %s\n"
                    "Area height: %s\nGrid height: %s\n"),
                wxNumberFormatter::ToString(GetScaling(), 3,
                                            wxNumberFormatter::Style::Style_NoTrailingZeroes),
                wxNumberFormatter::ToString(GetCanvasRect(dc).GetHeight(), 0,
                                            wxNumberFormatter::Style::Style_WithThousandsSep),
                wxNumberFormatter::ToString(fixedObjectRect.GetHeight(), 0,
                                            wxNumberFormatter::Style::Style_WithThousandsSep));
            }
        size_t rowHeightOffset{ 0 };
        // go through each row of items (e.g., subplots, legends) and resize and
        // move them into their grid area
        for (auto fixedObjectsRowPos = GetFixedObjects().begin();
             fixedObjectsRowPos != GetFixedObjects().end(); ++fixedObjectsRowPos)
            {
            auto& currentRow = *fixedObjectsRowPos;
            const auto currentRowIndex =
                std::distance(GetFixedObjects().begin(), fixedObjectsRowPos);
            wxASSERT_MSG(std::cmp_less(currentRowIndex, m_rowsInfo.size()),
                         L"Canvas row out of range!");

            // round up rows sized to their content so that rounding never cuts into it
            const bool isRowFitToContent{ std::ranges::any_of(
                std::as_const(currentRow), [](const auto& obj) noexcept
                { return obj != nullptr && obj->IsFittingCanvasRowHeightToContent(); }) };
            const double rowHeightGridAreaRaw{ fixedObjectRect.GetHeight() *
                                               GetRowInfo(currentRowIndex).GetHeightProportion() };
            const auto rowHeightGridArea = static_cast<size_t>(
                isRowFitToContent ? std::ceil(rowHeightGridAreaRaw) : rowHeightGridAreaRaw);
            const size_t rowHeightFullCanvas =
                (GetContentAreaRect(dc).GetHeight() *
                 GetRowInfo(currentRowIndex).GetHeightProportion()) +
                (!currentRow.empty() && currentRow.at(0) ?
                     ScaleToScreenAndCanvas(currentRow.at(0)->GetTopCanvasMargin(), dc) +
                         ScaleToScreenAndCanvas(currentRow.at(0)->GetBottomCanvasMargin(), dc) :
                     0);
            // is row proportional to the drawing area (the norm), or the entire canvas?
            const size_t rowHeight =
                (GetRowInfo(currentRowIndex).IsProportionLocked() ? rowHeightFullCanvas :
                                                                    rowHeightGridArea);
            // If row's proportion is locked to the whole page, then previous items need
            // to have their layouts adjusted.
            // This is normally just done for the last (or first) items on the page,
            // and usually something like a legend. This is done to keep the legend close
            // to its original height calculation; otherwise, canvas titles could steal
            // real estate for the legend and make it too small.
            if (GetRowInfo(currentRowIndex).IsProportionLocked() && currentRowIndex > 0)
                {
                const auto rowHeightDiff = rowHeightFullCanvas - rowHeightGridArea;
                rowHeightOffset -= rowHeightDiff;
                const auto rowHeightDiffForPreviousRows =
                    safe_divide<double>(rowHeightDiff, currentRowIndex);
                // previous rows (and their objects) pushed up and made smaller to make room for
                // current row which is being made taller
                for (size_t previousRowIndex = 0; std::cmp_less(previousRowIndex, currentRowIndex);
                     ++previousRowIndex)
                    {
                    auto& previousRow = GetFixedObjects().at(previousRowIndex);
                    for (auto& previousRowObject : previousRow)
                        {
                        if (previousRowObject != nullptr)
                            {
                            auto bBox = previousRowObject->GetBoundingBox(dc);
                            bBox.SetHeight(std::max<double>(1, bBox.GetHeight() -
                                                                   rowHeightDiffForPreviousRows));
                            bBox.Offset(
                                wxPoint(0, -(rowHeightDiffForPreviousRows * previousRowIndex)));
                            previousRowObject->SetBoundingBox(bBox, dc, GetScaling());
                            previousRowObject->RecalcSizes(dc);
                            previousRowObject->UpdateSelectedItems();
                            }
                        }
                    }
                }

            if constexpr (Settings::IsDebugFlagEnabled(DebugSettings::DrawExtraInformation))
                {
                m_debugInfo += wxString::Format(
                    _DT(L"Row %s: height %s, proportion %s\n"),
                    wxNumberFormatter::ToString(currentRowIndex, 0,
                                                wxNumberFormatter::Style::Style_None),
                    wxNumberFormatter::ToString(rowHeight, 0,
                                                wxNumberFormatter::Style::Style_WithThousandsSep),
                    wxNumberFormatter::ToString(
                        GetRowInfo(std::distance(GetFixedObjects().begin(), fixedObjectsRowPos))
                            .GetHeightProportion(),
                        3, wxNumberFormatter::Style::Style_NoTrailingZeroes));
                }
            // ensure column widths are normalized for this row
            // (handles rows with unfilled null slots)
            CalcColumnWidths(currentRowIndex);
            size_t currentXPos{ 0 };
            int extraSpaceFromPreviousItemsForThisItem{ 0 };
            for (size_t i = 0; i < currentRow.size(); ++i)
                {
                auto& objectsPos = currentRow[i];
                if (objectsPos != nullptr)
                    {
                    // set the scaling from the canvas and get the bounding box for it to fit in,
                    // unless its scaling has been explicitly locked
                    if (!objectsPos->IsBoundingBoxScalingLocked())
                        {
                        objectsPos->SetScaling(GetScaling());
                        }
                    const auto currentObjHeight =
                        objectsPos->GetCanvasHeightProportion() ?
                            objectsPos->GetCanvasHeightProportion().value() *
                                fixedObjectRect.GetHeight() :
                            rowHeight;
                    wxRect boundingRect(
                        wxPoint(fixedObjectRect.x + currentXPos,
                                fixedObjectRect.y + rowHeightOffset),
                        wxSize(fixedObjectRect.GetWidth() * objectsPos->GetCanvasWidthProportion(),
                               currentObjHeight));
                    // if any previous items were resized to be smaller, then add
                    // this object's share of that extra space
                    boundingRect.SetWidth(boundingRect.GetWidth() +
                                          extraSpaceFromPreviousItemsForThisItem);
                    wxRect nonPaddedBoundingRect{ boundingRect };
                    // subtract the canvas margins from the object's allocated space
                    // and center its drawing area within that
                    boundingRect.y += ScaleToScreenAndCanvas(objectsPos->GetTopCanvasMargin(), dc);
                    boundingRect.x += ScaleToScreenAndCanvas(objectsPos->GetLeftCanvasMargin(), dc);
                    // keep at least one pixel, as objects treat an empty box as unset
                    // and fall back to the full canvas size
                    boundingRect.SetWidth(std::max<double>(
                        1, boundingRect.GetWidth() -
                               ScaleToScreenAndCanvas(objectsPos->GetLeftCanvasMargin(), dc) -
                               ScaleToScreenAndCanvas(objectsPos->GetRightCanvasMargin(), dc)));
                    boundingRect.SetHeight(std::max<double>(
                        1, boundingRect.GetHeight() -
                               ScaleToScreenAndCanvas(objectsPos->GetTopCanvasMargin(), dc) -
                               ScaleToScreenAndCanvas(objectsPos->GetBottomCanvasMargin(), dc)));

                    objectsPos->SetBoundingBox(boundingRect, dc, GetScaling());
                    // Some items like legends and common axis that are the full length of the area
                    // won't need as much width from when their proportion was originally
                    // calculated. Because of this, get its measured width and remove any extra
                    // space around its sides, and then give that extra space back to the items
                    // previously calculated to the left of it. Note that the newly measured area is
                    // within the bounding box that had the canvas margins subtracted from it, so if
                    // we use this new measurement the margins will be preserved.
                    auto measuredBox = objectsPos->GetBoundingBox(dc);
                    if (measuredBox.GetWidth() < boundingRect.GetWidth() &&
                        objectsPos->IsFixedWidthOnCanvas())
                        {
                        const auto originalWidth = boundingRect.GetWidth();
                        const auto widthDiff = (originalWidth - measuredBox.GetWidth());
                        // how much space to give back to previous items in the row
                        const auto extraSpaceForPreviousItems =
                            // if first item in row, then there aren't previous items and page
                            // alignment is irrelevant
                            (i == 0 ? 0 :
                             objectsPos->GetPageHorizontalAlignment() ==
                                     PageHorizontalAlignment::Centered ?
                                      (widthDiff / 2) :
                             objectsPos->GetPageHorizontalAlignment() ==
                                     PageHorizontalAlignment::LeftAligned ?
                                      0 :
                                      widthDiff);
                        // the full amount of space left over from this object to
                        // add to following objects
                        const auto extraSpaceForFollowingItems =
                            widthDiff - extraSpaceForPreviousItems;
                        extraSpaceFromPreviousItemsForThisItem += safe_divide<int>(
                            extraSpaceForFollowingItems, currentRow.size() - (i + 1));

                        // if there are items to the left, then move this object over
                        // past the space given to them
                        boundingRect.x += extraSpaceForPreviousItems;
                        boundingRect.SetWidth(measuredBox.GetWidth());
                        objectsPos->SetBoundingBox(boundingRect, dc, GetScaling());

                        // the space given to the previous items is still used by this row,
                        // only the space given to the following items is released
                        nonPaddedBoundingRect.SetWidth(nonPaddedBoundingRect.GetWidth() -
                                                       extraSpaceForFollowingItems);
                        // adjust previously laid out items by making them wider
                        // and pushing them over
                        if (i > 0 && extraSpaceForPreviousItems > 0)
                            {
                            const auto averageWidthToAdd = safe_divide<double>(
                                extraSpaceForPreviousItems, i /* # of previous items*/);
                            for (long backCounter = static_cast<long>(i - 1); backCounter >= 0;
                                 --backCounter)
                                {
                                auto& backItem = currentRow[backCounter];
                                if (backItem == nullptr)
                                    {
                                    continue;
                                    }
                                auto backItemBoundingBox = backItem->GetBoundingBox(dc);
                                backItemBoundingBox.x += averageWidthToAdd * backCounter;
                                backItemBoundingBox.SetWidth(backItemBoundingBox.GetWidth() +
                                                             averageWidthToAdd);
                                backItem->SetBoundingBox(backItemBoundingBox, dc, GetScaling());
                                }
                            }
                        }
                    currentXPos += nonPaddedBoundingRect.GetWidth();

                    objectsPos->RecalcSizes(dc);
                    objectsPos->UpdateSelectedItems();
                    }
                }
                // Fixed-width items can leave part of the row unused. Distribute that space
                // according to the row's page alignment so the row isn't stuck against the left
                // edge.
                {
                const auto firstItem =
                    std::ranges::find_if(std::as_const(currentRow),
                                         [](const auto& obj) noexcept { return obj != nullptr; });
                if (firstItem != currentRow.cend())
                    {
                    const bool hasFixedWidthItem{ std::ranges::any_of(
                        std::as_const(currentRow), [](const auto& obj) noexcept
                        { return obj != nullptr && obj->IsFixedWidthOnCanvas(); }) };
                    const long leftover{ hasFixedWidthItem ?
                                             fixedObjectRect.GetWidth() -
                                                 static_cast<long>(std::lround(currentXPos)) :
                                             0 };
                    const auto alignment = (*firstItem)->GetPageHorizontalAlignment();
                    const long shift =
                        (alignment == PageHorizontalAlignment::Centered)     ? leftover / 2 :
                        (alignment == PageHorizontalAlignment::RightAligned) ? leftover :
                                                                               0;
                    if (leftover > 0 && shift > 0)
                        {
                        for (auto& obj : currentRow)
                            {
                            if (obj != nullptr)
                                {
                                obj->Offset(shift, 0);
                                obj->UpdateSelectedItems();
                                }
                            }
                        }
                    }
                }
            if (IsRowContentAligned())
                {
                for (auto& fixedObjectsRowItems : GetFixedObjects())
                    {
                    std::vector<wxCoord> topPoints;
                    std::vector<wxCoord> bottomPoints;
                    for (auto& object : fixedObjectsRowItems)
                        {
                        if (object != nullptr && !object->GetContentRect().IsEmpty())
                            {
                            topPoints.push_back(object->GetContentRect().GetTop());
                            bottomPoints.push_back(object->GetContentRect().GetBottom());
                            }
                        }
                    if (!topPoints.empty() && !bottomPoints.empty())
                        {
                        const auto topPt = *std::ranges::max_element(std::as_const(topPoints));
                        const auto bottomPt =
                            *std::ranges::min_element(std::as_const(bottomPoints));
                        for (auto& object : fixedObjectsRowItems)
                            {
                            if (object != nullptr && !object->GetContentRect().IsEmpty() &&
                                topPt <= bottomPt)
                                {
                                object->SetContentTop(topPt);
                                object->SetContentBottom(bottomPt);
                                object->RecalcSizes(dc);
                                object->UpdateSelectedItems();
                                }
                            }
                        }
                    }
                }
            rowHeightOffset += rowHeight;
            }

        if (IsColumnContentAligned())
            {
            if (!GetFixedObjects().empty() && !GetFixedObjects().at(0).empty())
                {
                bool noMoreColumns{ false };
                const auto& topRow = GetFixedObjects().at(0);
                for (size_t colIndex = 0; colIndex < topRow.size(); ++colIndex)
                    {
                    std::vector<wxCoord> leftPoints;
                    std::vector<wxCoord> rightPoints;
                    // go through each row and gather the current column's width and position
                    for (auto fixedObjectsRowPos = GetFixedObjects().begin();
                         fixedObjectsRowPos != GetFixedObjects().end(); ++fixedObjectsRowPos)
                        {
                        if (colIndex >= fixedObjectsRowPos->size())
                            {
                            noMoreColumns = true;
                            break;
                            }
                        const auto& objectPos = fixedObjectsRowPos->at(colIndex);
                        if (objectPos == nullptr)
                            {
                            wxLogWarning(wxString::Format(
                                L"Alignment of columns on canvas failed because row %zu "
                                "has null objects instead of empty sizers.",
                                std::distance(GetFixedObjects().begin(), fixedObjectsRowPos)));
                            noMoreColumns = true;
                            break;
                            }
                        if (!objectPos->GetContentRect().IsEmpty())
                            {
                            leftPoints.push_back(objectPos->GetContentRect().GetLeft());
                            rightPoints.push_back(objectPos->GetContentRect().GetRight());
                            }
                        }
                    // the grid is jagged, so stop aligning the columns
                    if (noMoreColumns)
                        {
                        wxLogWarning(L"Alignment of columns on canvas failed because some rows "
                                     "have more columns than others.");
                        break;
                        }
                    if (!leftPoints.empty() && !rightPoints.empty())
                        {
                        // Constrain each column to the intersection of all rows' content areas:
                        // the common left edge is the rightmost of all lefts,
                        // and the common right edge is the leftmost of all rights.
                        const auto leftPt = *std::ranges::max_element(std::as_const(leftPoints));
                        const auto rightPt = *std::ranges::min_element(std::as_const(rightPoints));
                        for (auto& fixedObjectsRowPos : GetFixedObjects())
                            {
                            auto& objectPos = fixedObjectsRowPos.at(colIndex);
                            if (objectPos != nullptr && !objectPos->GetContentRect().IsEmpty() &&
                                rightPt >= leftPt)
                                {
                                objectPos->SetContentLeft(leftPt);
                                objectPos->SetContentRight(rightPt);
                                // recalculate the size of the object after adjusting its content
                                // area; if that changed the size of the object (should be smaller),
                                // then push everything to the right of it over to the left.
                                const auto oldBoundingBox = objectPos->GetBoundingBox(dc);
                                objectPos->RecalcSizes(dc);
                                const auto newBoundingBox = objectPos->GetBoundingBox(dc);
                                const auto rightDiff = std::max(
                                    oldBoundingBox.GetRight() - newBoundingBox.GetRight(), 0);
                                for (size_t remainingRowsItem = colIndex + 1;
                                     remainingRowsItem < fixedObjectsRowPos.size();
                                     ++remainingRowsItem)
                                    {
                                    if (fixedObjectsRowPos.at(remainingRowsItem) != nullptr)
                                        {
                                        fixedObjectsRowPos.at(remainingRowsItem)
                                            ->Offset(-rightDiff, 0);
                                        }
                                    }
                                objectPos->UpdateSelectedItems();
                                }
                            }
                        }
                    }
                }
            }

        const wxSize clientSizePx(GetClientRect().GetWidth(), GetClientRect().GetHeight());
        auto contentSizePx = GetCanvasRect(dc).GetSize();
        // when the page overflows the viewport, include room for the drop-shadow
        // decoration so it can be scrolled into view rather than clipped at the edge
        if (IsMaintainingAspectRatio())
            {
            const auto shadowOffsetPx = dc.FromDIP(PAGE_SHADOW_OFFSET_DIPS);
            contentSizePx.IncBy(shadowOffsetPx, shadowOffsetPx);
            }
        SetVirtualSize(wxSize(std::max(clientSizePx.GetWidth(), contentSizePx.GetWidth()),
                              std::max(clientSizePx.GetHeight(), contentSizePx.GetHeight())));
        }

    //---------------------------------------------------
    void Canvas::SetCanvasMinHeightDIPs(const int minHeight)
        {
        // adjust any rows whose height proportion was locked to
        // the canvas height to take into account the new height
        const auto heightAdjustmentScale =
            safe_divide<double>(m_canvasMinSizeDIPs.GetHeight(), minHeight);

        double cumulativeProportionDiff{ 0 };
        size_t nonLockedRows{ 0 };
        // adjust the proportion height for rows that are relying on its
        // proportion to the entire canvas (not just its sub-objects grid)
        for (auto& rowInfo : m_rowsInfo)
            {
            if (rowInfo.IsProportionLocked())
                {
                cumulativeProportionDiff += rowInfo.GetHeightProportion() -
                                            (rowInfo.GetHeightProportion() * heightAdjustmentScale);
                rowInfo.HeightProportion(rowInfo.GetHeightProportion() * heightAdjustmentScale);
                }
            else
                {
                ++nonLockedRows;
                }
            }
        // add or subtract the proportion changes for the locked rows and distribute
        // that to the unlocked rows (i.e., rows whose proportion simply relies
        // on the canvas's sub-object grid)
        const auto propDiffPerNonLockedRows =
            safe_divide<double>(cumulativeProportionDiff, nonLockedRows);
        for (auto& rowInfo : m_rowsInfo)
            {
            if (!rowInfo.IsProportionLocked())
                {
                rowInfo.HeightProportion(rowInfo.GetHeightProportion() + propDiffPerNonLockedRows);
                }
            }

        // now, set the new height
        m_canvasMinSizeDIPs.SetHeight(minHeight);
        }

    //---------------------------------------------------
    void Canvas::CalcRowDimensions()
        {
        // In case the aspect ratio changed, reset the area rect so that scaling will be 1.0
        m_rectDIPs.SetSize(wxSize(GetCanvasMinWidthDIPs(), GetCanvasMinHeightDIPs()));
        // This will only work when the canvas is at the default 1.0 scaling
        // because it needs to call CalcMinHeightProportion().
        // These are just sanity tests, the above should force the scaling to 1.0.
        wxASSERT_MSG(compare_doubles(GetScaling(), 1.0),
                     L"Scaling of canvas must be one when calling CalcRowDimensions()!");
        if (!compare_doubles(GetScaling(), 1.0))
            {
            return;
            }
        // clear the current specs, as we will be resetting them here
        for (auto& rowInfo : m_rowsInfo)
            {
            rowInfo.HeightProportion(0);
            }

        size_t currentRow{ 0 };
        size_t rowsBeingFit{ 0 };
        double overallScaling{ 1.0 };
        // rows that must keep their content height because their text can't be scaled down
        std::vector<bool> contentLockedRows(GetFixedObjects().size(), false);
        for (auto& row : GetFixedObjects())
            {
            // Go through the items in the row and see if there are any having the row fit their
            // content. If so, use the tallest one in the row when we are done.
            std::optional<double> rowHeightProportion;
            size_t validObjectsInRow{ 0 };
            for (auto& object : row)
                {
                if (object != nullptr && object->IsFittingCanvasRowHeightToContent())
                    {
                    rowHeightProportion = rowHeightProportion.has_value() ?
                                              std::max(rowHeightProportion.value(),
                                                       CalcMinHeightProportion(*object)) :
                                              CalcMinHeightProportion(*object);
                    if (object->IsBoundingBoxScalingLocked())
                        {
                        contentLockedRows[currentRow] = true;
                        }
                    }
                // also re-adjust the width if being fit with its content width-wise
                if (object != nullptr && object->IsFixedWidthOnCanvas())
                    {
                    object->SetCanvasWidthProportion(CalcMinWidthProportion(*object));
                    CalcColumnWidths(currentRow);
                    }
                validObjectsInRow += ((object != nullptr) ? 1 : 0);
                }
            GetRowInfo(currentRow).RowCount((validObjectsInRow >= 1) ? 1 : 0);
            // set the row height if an item's content is setting its height
            if (rowHeightProportion.has_value())
                {
                GetRowInfo(currentRow).HeightProportion(rowHeightProportion.value());
                overallScaling -= rowHeightProportion.value();
                ++rowsBeingFit;
                }
            ++currentRow;
            }
        // Empty rows keep RowCount 0 and are given 0 height below.
        // Their vertical space is left unallocated, so the non-empty rows keep the
        // same heights they would have if the empty rows were not present.
        // divide the remaining space amongst the rows being auto-fitted
        // (i.e., the rows with items whose heights don't need to be a particular value).
        const size_t autoFitRows = m_rowsInfo.size() - rowsBeingFit;
        // rows fit to their content can consume more than the whole canvas,
        // in which case the auto-fit rows get nothing and everything is scaled down below
        const auto avgAutoFitRowHeight =
            std::max(0.0, safe_divide<double>(overallScaling, autoFitRows));
        for (auto& rowInfo : m_rowsInfo)
            {
            if (rowInfo.GetHeightProportion() == 0)
                {
                rowInfo.HeightProportion(avgAutoFitRowHeight * rowInfo.GetRowCount());
                }
            }
        // finally, see if there is any overflow and scale everything down
        // proportionally to fit
        const auto totalHeightProportion =
            std::accumulate(m_rowsInfo.cbegin(), m_rowsInfo.cend(), 0.0,
                            [](const auto& initVal, const auto& val) noexcept
                            { return initVal + val.GetHeightProportion(); });
        if (totalHeightProportion > 1)
            {
            // rows with unscalable text keep their height, and the other rows absorb the overflow
            double lockedTotal{ 0.0 };
            for (size_t rowIndex = 0; rowIndex < m_rowsInfo.size(); ++rowIndex)
                {
                if (contentLockedRows[rowIndex])
                    {
                    lockedTotal += m_rowsInfo[rowIndex].GetHeightProportion();
                    }
                }
            const bool keepLockedRows{ lockedTotal < 1.0 };
            const auto proportionDiff =
                keepLockedRows ?
                    safe_divide<double>(1.0 - lockedTotal, totalHeightProportion - lockedTotal) :
                    safe_divide<double>(1.0, totalHeightProportion);
            for (size_t rowIndex = 0; rowIndex < m_rowsInfo.size(); ++rowIndex)
                {
                if (keepLockedRows && contentLockedRows[rowIndex])
                    {
                    continue;
                    }
                m_rowsInfo[rowIndex].HeightProportion(m_rowsInfo[rowIndex].GetHeightProportion() *
                                                      proportionDiff);
                }
            }
        }

    //---------------------------------------------------
    std::pair<size_t, size_t> Canvas::GetFixedObjectsGridSize() const
        {
        std::pair<size_t, size_t> result(0, 0);
        result.first = m_fixedObjects.size();
        if (!m_fixedObjects.empty())
            {
            result.second = m_fixedObjects[0].size();
            }
        return result;
        }

    //---------------------------------------------------
    void Canvas::SetFixedObjectsGridSize(const size_t rows, const size_t columns)
        {
        m_fixedObjects.resize(rows);
        for (auto& fixedObject : m_fixedObjects)
            {
            fixedObject.resize(columns, nullptr);
            }

        // a full reset is needed
        m_rowsInfo.clear();
        m_rowsInfo.resize(rows, CanvasRowInfo{ safe_divide<double>(1.0, rows) });
        }

    //---------------------------------------------------
    void Canvas::PrependEmptyRow()
        {
        const auto columns = (m_fixedObjects.empty() ? 1 : m_fixedObjects.front().size());
        m_fixedObjects.insert(m_fixedObjects.begin(),
                              std::vector<std::shared_ptr<GraphItems::GraphItemBase>>(columns));

        m_rowsInfo.clear();
        m_rowsInfo.resize(m_fixedObjects.size(),
                          CanvasRowInfo{ safe_divide<double>(1.0, m_fixedObjects.size()) });
        }

    //---------------------------------------------------
    void Canvas::PrependEmptyColumn()
        {
        if (m_fixedObjects.empty())
            {
            SetFixedObjectsGridSize(1, 1);
            return;
            }
        for (auto& row : m_fixedObjects)
            {
            row.insert(row.begin(), nullptr);
            }
        }

    //---------------------------------------------------
    std::pair<size_t, size_t> Canvas::RemoveEmptyOuterCells()
        {
        const auto [rowCount, columnCount] = GetFixedObjectsGridSize();
        if (rowCount == 0 || columnCount == 0)
            {
            return { 0, 0 };
            }

        const auto isRowEmpty = [this](const size_t row)
        {
            return std::ranges::none_of(std::as_const(m_fixedObjects.at(row)),
                                        [](const auto& item) noexcept { return item != nullptr; });
        };
        const auto isColumnEmpty = [this](const size_t column)
        {
            return std::ranges::none_of(std::as_const(m_fixedObjects),
                                        [column](const auto& currentRow) noexcept
                                        { return currentRow.at(column) != nullptr; });
        };

        size_t firstRow{ 0 };
        while (firstRow < rowCount && isRowEmpty(firstRow))
            {
            ++firstRow;
            }
        // nothing is on the canvas, so there is no content to trim down to
        if (firstRow == rowCount)
            {
            return { 0, 0 };
            }
        size_t lastRow{ rowCount - 1 };
        while (lastRow > firstRow && isRowEmpty(lastRow))
            {
            --lastRow;
            }

        size_t firstColumn{ 0 };
        while (firstColumn < columnCount && isColumnEmpty(firstColumn))
            {
            ++firstColumn;
            }
        size_t lastColumn{ columnCount - 1 };
        while (lastColumn > firstColumn && isColumnEmpty(lastColumn))
            {
            --lastColumn;
            }

        if (firstRow == 0 && lastRow == rowCount - 1 && firstColumn == 0 &&
            lastColumn == columnCount - 1)
            {
            return { 0, 0 };
            }

        decltype(m_fixedObjects) trimmedObjects;
        trimmedObjects.reserve((lastRow - firstRow) + 1);
        for (size_t row = firstRow; row <= lastRow; ++row)
            {
            const auto& sourceRow = m_fixedObjects.at(row);
            trimmedObjects.emplace_back(
                std::next(sourceRow.cbegin(), static_cast<ptrdiff_t>(firstColumn)),
                std::next(sourceRow.cbegin(), static_cast<ptrdiff_t>(lastColumn) + 1));
            }
        m_fixedObjects = std::move(trimmedObjects);

        m_rowsInfo.clear();
        m_rowsInfo.resize(m_fixedObjects.size(),
                          CanvasRowInfo{ safe_divide<double>(1.0, m_fixedObjects.size()) });

        for (size_t row = 0; row < m_fixedObjects.size(); ++row)
            {
            CalcColumnWidths(row);
            }

        return { firstRow, firstColumn };
        }

    //---------------------------------------------------
    std::shared_ptr<GraphItems::GraphItemBase> Canvas::GetFixedObject(const size_t row,
                                                                      const size_t column)
        {
        wxASSERT(!GetFixedObjects().empty());
        wxASSERT(row < GetFixedObjects().size());
        wxASSERT(column < GetFixedObjects().at(row).size());
        if (GetFixedObjects().empty() || row >= GetFixedObjects().size() ||
            column >= GetFixedObjects().at(row).size())
            {
            return nullptr;
            }
        return GetFixedObjects().at(row).at(column);
        }

    //---------------------------------------------------
    std::shared_ptr<GraphItems::GraphItemBase> Canvas::FindFixedObject(const long itemId) noexcept
        {
        for (const auto& row : GetFixedObjects())
            {
            for (const auto& object : row)
                {
                if (object != nullptr && object->GetId() == itemId)
                    {
                    return object;
                    }
                }
            }
        return nullptr;
        }

    //---------------------------------------------------
    std::shared_ptr<GraphItems::GraphItemBase> Canvas::GetFixedObject(const size_t row,
                                                                      const size_t column) const
        {
        wxASSERT(!GetFixedObjects().empty());
        wxASSERT(row < GetFixedObjects().size());
        wxASSERT(column < GetFixedObjects().at(row).size());
        if (GetFixedObjects().empty() || row >= GetFixedObjects().size() ||
            column >= GetFixedObjects().at(row).size())
            {
            return nullptr;
            }
        return GetFixedObjects().at(row).at(column);
        }

    //---------------------------------------------------
    void Canvas::CalcColumnWidths(const size_t row)
        {
        // how much of the canvas is being consumed by the row
        // that this item was just added to
        const auto tallyColumnsPercent = [this, &row]()
        {
            return std::accumulate(
                GetFixedObjects().at(row).cbegin(), GetFixedObjects().at(row).cend(), 0.0,
                [](const auto initVal, const auto& item) noexcept
                { return initVal + (item == nullptr ? 0 : item->GetCanvasWidthProportion()); });
        };
        const double totalPercent = tallyColumnsPercent();
        // if more than 100%, then we need to trim the other items in the row
        if (!compare_doubles(totalPercent, 1.0))
            {
            const size_t flexibleObjects = std::ranges::count_if(
                std::as_const(GetFixedObjects().at(row)), [](const auto& obj) noexcept
                { return (obj != nullptr && !obj->IsFixedWidthOnCanvas()); });
            // this is the only object in the row and doesn't have a fixed width, set it to 100%
            if (GetFixedObjects().at(row).size() == 1 &&
                GetFixedObjects().at(row).at(0) != nullptr &&
                !GetFixedObjects().at(row).at(0)->IsFixedWidthOnCanvas())
                {
                GetFixedObjects().at(row).at(0)->SetCanvasWidthProportion(math_constants::full);
                }
            // resize all (or just non-fixed width) objects to fit
            else
                {
                // calculate how much width is taken by fixed-width items
                double fixedWidthTotal{ 0 };
                for (const auto& item : GetFixedObjects().at(row))
                    {
                    if (item != nullptr && item->IsFixedWidthOnCanvas())
                        {
                        fixedWidthTotal += item->GetCanvasWidthProportion();
                        }
                    }

                // calculate what's left for the flexible items
                const double availableForFlexible = std::max(0.0, 1.0 - fixedWidthTotal);
                const auto sharePerFlexible =
                    safe_divide<double>(availableForFlexible, flexibleObjects);

                for (auto& currentItem : GetFixedObjects().at(row))
                    {
                    if (currentItem != nullptr && !currentItem->IsFixedWidthOnCanvas())
                        {
                        // assign the equal share
                        currentItem->SetCanvasWidthProportion(sharePerFlexible);
                        }
                    }
                }
            if constexpr (Settings::IsDebugFlagEnabled(DebugSettings::LogExtraInfo))
                {
                if (compare_doubles_greater(tallyColumnsPercent(), math_constants::full))
                    {
                    wxString widthInfo;
                    for (const auto& item : GetFixedObjects().at(row))
                        {
                        if (item != nullptr)
                            {
                            widthInfo += wxString::Format(
                                L"%d, ", static_cast<int>(item->GetCanvasWidthProportion() * 100));
                            }
                        }
                    wxLogWarning(L"Items in canvas row consuming more than 100%%: " +
                                 widthInfo.RemoveLast());
                    }
                }
            }
        }

    //---------------------------------------------------
    void Canvas::ConnectGraphToCanvas(GraphItems::GraphItemBase * object, Canvas * canvas)
        {
        if (auto* graph = dynamic_cast<Graphs::Graph2D*>(object); graph != nullptr)
            {
            graph->SetCanvas(canvas);
            }
        else if (const auto* filterableGraph = dynamic_cast<const Graphs::FilterableGraph*>(object);
                 filterableGraph != nullptr)
            {
            for (const auto& filteredGraph : filterableGraph->GetVariants())
                {
                filteredGraph.m_graph->SetCanvas(canvas);
                }
            }
        }

    //---------------------------------------------------
    std::vector<Canvas::FixedObjectLayout> Canvas::SaveFixedObjectsLayout() const
        {
        std::vector<FixedObjectLayout> layouts;
        for (const auto& row : m_fixedObjects)
            {
            for (const auto& item : row)
                {
                if (item != nullptr)
                    {
                    FixedObjectLayout layout;
                    layout.m_item = item;
                    layout.m_canvasWidthProportion = item->GetCanvasWidthProportion();
                    layout.m_originalCanvasScaling = item->GetOriginalCanvasScaling();
                    // common axes overwrite the axes of the graphs that they were built from
                    if (const auto* graph = dynamic_cast<const Graphs::Graph2D*>(item.get());
                        graph != nullptr)
                        {
                        layout.m_graphAxes = { graph->GetBottomXAxis(), graph->GetTopXAxis(),
                                               graph->GetLeftYAxis(), graph->GetRightYAxis() };
                        }
                    layouts.push_back(std::move(layout));
                    }
                }
            }
        return layouts;
        }

    //---------------------------------------------------
    void Canvas::RestoreFixedObjectsLayout(const std::vector<FixedObjectLayout>& layouts)
        {
        for (const auto& layout : layouts)
            {
            layout.m_item->SetCanvasWidthProportion(layout.m_canvasWidthProportion);
            layout.m_item->SetOriginalCanvasScaling(layout.m_originalCanvasScaling);
            if (auto* graph = dynamic_cast<Graphs::Graph2D*>(layout.m_item.get());
                graph != nullptr && layout.m_graphAxes.size() == 4)
                {
                graph->GetBottomXAxis() = layout.m_graphAxes[0];
                graph->GetTopXAxis() = layout.m_graphAxes[1];
                graph->GetLeftYAxis() = layout.m_graphAxes[2];
                graph->GetRightYAxis() = layout.m_graphAxes[3];
                }
            ConnectGraphToCanvas(layout.m_item.get(), this);
            }
        }

    //---------------------------------------------------
    void Canvas::SetFixedObject(const size_t row, const size_t column,
                                const std::shared_ptr<GraphItems::GraphItemBase>& object)
        {
        // cache the original scaling in case when need to recalculate
        // new canvas dimensions later
        if (object != nullptr)
            {
            object->SetOriginalCanvasScaling(object->GetScaling());
            // A graph built against a different (e.g., temporary staging) canvas
            // still points back to it. Connect it to this canvas now that it is
            // actually being placed here, so it never queries a destroyed canvas
            ConnectGraphToCanvas(object.get(), this);
            }
        // resize the grid, if necessary
        auto currentColumnCount = (GetFixedObjects().empty() ? 0 : GetFixedObjects().at(0).size());
        if (row >= GetFixedObjects().size())
            {
            SetFixedObjectsGridSize(row + 1, std::max(column + 1, currentColumnCount));
            currentColumnCount = GetFixedObjects().at(0).size();
            }
        if (column >= currentColumnCount)
            {
            SetFixedObjectsGridSize(GetFixedObjects().size(), column + 1);
            }
        GetFixedObjects().at(row).at(column) = object;
        // re-adjust the proportional width
        if (object != nullptr)
            {
            object->SetCanvasWidthProportion(CalcMinWidthProportion(*object));
            }
        // recalc layout of column widths, unless the row is currently just
        // filled with null placeholders
        const size_t validItemsInRow =
            std::accumulate(GetFixedObjects().at(row).cbegin(), GetFixedObjects().at(row).cend(), 0,
                            [](const auto& initVal, const auto& item) noexcept
                            { return initVal + (item == nullptr ? 0 : 1); });
        // once all slots in the row have been filled with objects,
        // then re-calibrate the item's proportional widths
        if (validItemsInRow == GetFixedObjects().at(row).size())
            {
            CalcColumnWidths(row);
            }
        }

    // override the paint event so that we can use double buffering
    //---------------------------------------------------
    void Canvas::OnPaint([[maybe_unused]]
                         wxPaintEvent &
                         event)
        {
        // Center the page within the viewport (screen-only, not exports).
        // Only center on an axis when the content is smaller than the viewport on that axis;
        // otherwise, scrolling handles navigation and centering would break it.
        m_centeringOffset = { 0, 0 };
        if (IsMaintainingAspectRatio())
            {
            const auto clientWidthDIPs = ToDIP(GetClientRect().GetWidth());
            const auto clientHeightDIPs = ToDIP(GetClientRect().GetHeight());
            if (clientWidthDIPs > GetCanvasRectDIPs().GetWidth())
                {
                m_centeringOffset.x = FromDIP(
                    static_cast<int>((clientWidthDIPs - GetCanvasRectDIPs().GetWidth()) / 2));
                }
            if (clientHeightDIPs > GetCanvasRectDIPs().GetHeight())
                {
                m_centeringOffset.y = FromDIP(
                    static_cast<int>((clientHeightDIPs - GetCanvasRectDIPs().GetHeight()) / 2));
                }
            }

        const auto drawPageDecoration = [this](wxGCDC& dc)
        {
            if (!IsMaintainingAspectRatio())
                {
                return;
                }
            const auto canvasRect = GetCanvasRect(dc);
            const auto shadowOffset = dc.FromDIP(PAGE_SHADOW_OFFSET_DIPS);
                {
                const wxDCPenChanger pd{ dc, *wxTRANSPARENT_PEN };
                const wxDCBrushChanger bc{ dc, wxBrush{ wxColour(128, 128, 128, 64) } };
                dc.DrawRectangle(canvasRect.GetRight() + 1, canvasRect.GetTop() + shadowOffset,
                                 shadowOffset, canvasRect.GetHeight() - shadowOffset);
                dc.DrawRectangle(canvasRect.GetLeft() + shadowOffset, canvasRect.GetBottom() + 1,
                                 canvasRect.GetWidth(), shadowOffset);
                }
                {
                const wxDCPenChanger pd{ dc, *wxBLACK_PEN };
                const wxDCBrushChanger bc{ dc, *wxTRANSPARENT_BRUSH };
                dc.DrawRectangle(canvasRect);
                }
        };

#ifdef __WXMSW__
        wxAutoBufferedPaintDC pdc(this);
        pdc.Clear();
        wxGraphicsContext* context{ nullptr };
        auto renderer = wxGraphicsRenderer::GetDirect2DRenderer();
        if (renderer)
            {
            context = renderer->CreateContext(pdc);
            }

        if (context != nullptr)
            {
            wxGCDC dc(context);
            PrepareDC(dc);
                // add centering offset on top of PrepareDC's scroll origin (don't replace it)
                {
                const auto origin = dc.GetDeviceOrigin();
                dc.SetDeviceOrigin(origin.x + m_centeringOffset.x, origin.y + m_centeringOffset.y);
                }
            OnDraw(dc);
            drawPageDecoration(dc);
            }
        else
            {
            wxGCDC dc(pdc);
            PrepareDC(dc);
                // add centering offset on top of PrepareDC's scroll origin (don't replace it)
                {
                const auto origin = dc.GetDeviceOrigin();
                dc.SetDeviceOrigin(origin.x + m_centeringOffset.x, origin.y + m_centeringOffset.y);
                }
            OnDraw(dc);
            drawPageDecoration(dc);
            }
#else
        wxAutoBufferedPaintDC pdc(this);
        pdc.Clear();
        wxGCDC dc(pdc);
        PrepareDC(dc);
            // add centering offset on top of PrepareDC's scroll origin (don't replace it)
            {
            const auto origin = dc.GetDeviceOrigin();
            dc.SetDeviceOrigin(origin.x + m_centeringOffset.x, origin.y + m_centeringOffset.y);
            }
        OnDraw(dc);
        drawPageDecoration(dc);
#endif
        }

    //-------------------------------------------
    void Canvas::DrawWithAccessibility(wxDC & dc, const GraphItems::GraphItemBase* item)
        {
        // a hidden item draws nothing, so it shouldn't describe anything to screen readers
        if (item == nullptr || !item->IsShown())
            {
            return;
            }
        if (dc.IsKindOf(wxCLASSINFO(wxSVGFileDC)))
            {
            auto* svgDc = dynamic_cast<wxSVGFileDC*>(&dc);
            // user-provided accessibility features...
            if (svgDc != nullptr && !item->IsUsingAutoAccessibility() &&
                !item->GetAccessibilityAttributes().IsEmpty())
                {
                wxString buffer;
                auto access{ item->GetAccessibilityAttributes() };
                // strip and HTML tags (e.g., <span>) from the text
                Wisteria::GraphItems::GraphItemBase::AddAccessibilityAttribute(
                    buffer, access.GetAriaLabel(), wxString{});
                access.AriaLabel(buffer);
                const wxSVGAccessibleGroup accessGroup{ *svgDc, access };
                item->Draw(dc);
                }
            // ...or accessibility features built by the object internally
            else if (svgDc != nullptr && item->IsUsingAutoAccessibility() &&
                     !item->GetAutoAccessibilityAttributes().IsEmpty())
                {
                wxString buffer;
                const auto& autoAttrs = item->GetAutoAccessibilityAttributes();
                Wisteria::GraphItems::GraphItemBase::AddAccessibilityAttribute(
                    buffer, autoAttrs.GetAriaLabel(), wxString{});
                wxSVGAttributes groupAttrs;
                if (!autoAttrs.GetRole().empty())
                    {
                    groupAttrs.Role(autoAttrs.GetRole());
                    }
                // use a <desc> child element instead of aria-label;
                // easier on screen readers when we have long descriptions
                const wxSVGAccessibleGroup accessGroup{ *svgDc, groupAttrs, wxString{}, buffer };
                    {
                    const wxSVGAccessibleGroup hiddenGroup{ *svgDc,
                                                            wxSVGAttributes{}.AriaHidden() };
                    item->Draw(dc);
                    }
                }
            else
                {
                item->Draw(dc);
                }
            }
        else
            {
            item->Draw(dc);
            }
        }

    //-------------------------------------------
    void Canvas::DrawBackground(wxDC & dc)
        {
        switch (m_bgStyle)
            {
        case BackgroundStyle::DotMatrix:
            DrawDotMatrixBackground(dc);
            break;
        case BackgroundStyle::GraphPaper:
            DrawGraphPaperBackground(dc);
            break;
        case BackgroundStyle::SchoolPaper:
            DrawSchoolPaperBackground(dc);
            break;
        case BackgroundStyle::DotGrid:
            DrawDotGridBackground(dc);
            break;
        case BackgroundStyle::LegalPad:
            DrawLegalPadBackground(dc);
            break;
        case BackgroundStyle::Blueprint:
            DrawBlueprintBackground(dc);
            break;
        case BackgroundStyle::Chalkboard:
            DrawChalkboardBackground(dc);
            break;
        case BackgroundStyle::Default:
            [[fallthrough]];
        default:
            DrawDefaultBackground(dc);
            }
        }

    //-------------------------------------------
    void Canvas::DrawDotGridBackground(wxDC & dc) const
        {
        const wxRect canvasRect{ GetCanvasRect(dc) };
        const auto spacing = std::max<wxCoord>(
            1, static_cast<wxCoord>(ScaleToScreenAndCanvas(DOT_GRID_SPACING_DIPS, dc)));
        const auto dotRadius = std::max<wxCoord>(
            1, static_cast<wxCoord>(ScaleToScreenAndCanvas(DOT_GRID_DOT_DIAMETER_DIPS, dc) / 2));

        const wxDCPenChanger pc{ dc, *wxTRANSPARENT_PEN };
            // paper
            {
            const wxDCBrushChanger bc{ dc, wxBrush{ GetDotGridPaperColor() } };
            dc.DrawRectangle(canvasRect);
            }

        // dots at the grid's intersections
        const wxDCBrushChanger bc{ dc, wxBrush{ GetDotGridDotColor() } };
        for (wxCoord yPos = canvasRect.GetTop() + spacing; yPos < canvasRect.GetBottom();
             yPos += spacing)
            {
            for (wxCoord xPos = canvasRect.GetLeft() + spacing; xPos < canvasRect.GetRight();
                 xPos += spacing)
                {
                dc.DrawCircle(xPos, yPos, dotRadius);
                }
            }
        }

    //-------------------------------------------
    void Canvas::DrawLegalPadBackground(wxDC & dc) const
        {
        const wxRect canvasRect{ GetCanvasRect(dc) };
        const auto lineSpacing = std::max<wxCoord>(
            1, static_cast<wxCoord>(ScaleToScreenAndCanvas(LEGAL_PAD_LINE_SPACING_DIPS, dc)));
        const auto bindingHeight =
            static_cast<wxCoord>(ScaleToScreenAndCanvas(LEGAL_PAD_BINDING_HEIGHT_DIPS, dc));
        const auto marginX =
            canvasRect.GetLeft() +
            static_cast<wxCoord>(ScaleToScreenAndCanvas(LEGAL_PAD_MARGIN_LINE_DIPS, dc));
        const auto marginGap =
            static_cast<wxCoord>(ScaleToScreenAndCanvas(LEGAL_PAD_MARGIN_GAP_DIPS, dc));
        const auto lineWidth = static_cast<int>(std::max(1.0, ScaleToScreenAndCanvas(1, dc)));

            // paper and the bound top edge
            {
            const wxDCPenChanger pc{ dc, *wxTRANSPARENT_PEN };
                {
                const wxDCBrushChanger bc{ dc, wxBrush{ GetLegalPadPaperColor() } };
                dc.DrawRectangle(canvasRect);
                }
            const wxDCBrushChanger bc{ dc, wxBrush{ GetLegalPadBindingColor() } };
            dc.DrawRectangle(wxRect{ canvasRect.GetLeft(), canvasRect.GetTop(),
                                     canvasRect.GetWidth(), bindingHeight });
            }

            // ruled lines, starting one line below the binding
            {
            const wxDCPenChanger pc{ dc, wxPen{ GetLegalPadRuleColor(), lineWidth } };
            for (wxCoord yPos = canvasRect.GetTop() + bindingHeight + lineSpacing;
                 yPos < canvasRect.GetBottom(); yPos += lineSpacing)
                {
                dc.DrawLine(canvasRect.GetLeft(), yPos, canvasRect.GetRight(), yPos);
                }
            }

        // double margin line, below the binding
        const wxDCPenChanger pc{ dc, wxPen{ GetLegalPadMarginColor(), lineWidth } };
        const auto marginTop = canvasRect.GetTop() + bindingHeight;
        dc.DrawLine(marginX, marginTop, marginX, canvasRect.GetBottom());
        dc.DrawLine(marginX + marginGap, marginTop, marginX + marginGap, canvasRect.GetBottom());
        }

    //-------------------------------------------
    void Canvas::DrawBlueprintBackground(wxDC & dc) const
        {
        const wxRect canvasRect{ GetCanvasRect(dc) };
        const auto cellSize = std::max<wxCoord>(
            1, static_cast<wxCoord>(ScaleToScreenAndCanvas(BLUEPRINT_CELL_SIZE_DIPS, dc)));
        const auto lineWidth = static_cast<int>(std::max(1.0, ScaleToScreenAndCanvas(1, dc)));

            // paper
            {
            const wxDCPenChanger pc{ dc, *wxTRANSPARENT_PEN };
            const wxDCBrushChanger bc{ dc, wxBrush{ GetBlueprintPaperColor() } };
            dc.DrawRectangle(canvasRect);
            }

        // grid, with the major lines drawn after (and on top of) the minor lines
        const auto drawGridLines = [&dc, &canvasRect, cellSize](const bool majorLines)
        {
            int lineIndex{ 1 };
            for (wxCoord xPos = canvasRect.GetLeft() + cellSize; xPos < canvasRect.GetRight();
                 xPos += cellSize, ++lineIndex)
                {
                if ((lineIndex % BLUEPRINT_CELLS_PER_MAJOR_LINE == 0) == majorLines)
                    {
                    dc.DrawLine(xPos, canvasRect.GetTop(), xPos, canvasRect.GetBottom());
                    }
                }
            lineIndex = 1;
            for (wxCoord yPos = canvasRect.GetTop() + cellSize; yPos < canvasRect.GetBottom();
                 yPos += cellSize, ++lineIndex)
                {
                if ((lineIndex % BLUEPRINT_CELLS_PER_MAJOR_LINE == 0) == majorLines)
                    {
                    dc.DrawLine(canvasRect.GetLeft(), yPos, canvasRect.GetRight(), yPos);
                    }
                }
        };
            {
            const wxDCPenChanger pc{ dc, wxPen{ GetBlueprintMinorLineColor(), lineWidth } };
            drawGridLines(false);
            }
            {
            const wxDCPenChanger pc{ dc, wxPen{ GetBlueprintMajorLineColor(), lineWidth } };
            drawGridLines(true);
            }

        // border
        const auto borderInset =
            static_cast<wxCoord>(ScaleToScreenAndCanvas(BLUEPRINT_BORDER_INSET_DIPS, dc));
        const wxDCPenChanger pc{ dc, wxPen{ GetBlueprintMajorLineColor(), lineWidth * 2 } };
        const wxDCBrushChanger bc{ dc, *wxTRANSPARENT_BRUSH };
        wxRect borderRect{ canvasRect };
        borderRect.Deflate(borderInset);
        dc.DrawRectangle(borderRect);
        }

    //-------------------------------------------
    void Canvas::DrawChalkboardBackground(wxDC & dc) const
        {
        const wxRect canvasRect{ GetCanvasRect(dc) };
        const auto frameWidth =
            static_cast<wxCoord>(ScaleToScreenAndCanvas(CHALKBOARD_FRAME_WIDTH_DIPS, dc));
        const auto lineWidth = static_cast<int>(std::max(1.0, ScaleToScreenAndCanvas(1, dc)));
        wxRect slateRect{ canvasRect };
        slateRect.Deflate(frameWidth);

            // wooden frame and slate
            {
            const wxDCPenChanger pc{ dc, *wxTRANSPARENT_PEN };
                {
                const wxDCBrushChanger bc{ dc, wxBrush{ GetChalkboardFrameColor() } };
                dc.DrawRectangle(canvasRect);
                }
            const wxDCBrushChanger bc{ dc, wxBrush{ GetChalkboardSlateColor() } };
            dc.DrawRectangle(slateRect);
            }

            // darker edges along the outside and inside of the frame
            {
            const wxDCPenChanger pc{ dc, wxPen{ GetChalkboardFrameColor().ChangeLightness(65),
                                                lineWidth * 2 } };
            const wxDCBrushChanger bc{ dc, *wxTRANSPARENT_BRUSH };
            dc.DrawRectangle(canvasRect);
            dc.DrawRectangle(slateRect);
            }

        // faint eraser smudges, drawn as chalk dust that fades out smoothly from each
        // smudge's center and is streaked along the direction it was wiped
        if (slateRect.GetWidth() <= 0 || slateRect.GetHeight() <= 0)
            {
            return;
            }
        if (m_chalkboardSmudges.IsOk() && m_chalkboardSmudges.GetSize() == slateRect.GetSize())
            {
            dc.DrawBitmap(m_chalkboardSmudges, slateRect.GetTopLeft(), true);
            return;
            }
        // the dust is rendered at a lower resolution and scaled up, which softens it
        constexpr int SMUDGE_DOWNSCALE{ 4 };
        const int smudgeWidth{ std::max(1, slateRect.GetWidth() / SMUDGE_DOWNSCALE) };
        const int smudgeHeight{ std::max(1, slateRect.GetHeight() / SMUDGE_DOWNSCALE) };
        // center x, center y, horizontal radius, vertical radius
        // (as proportions of the slate), and rotation (in radians)
        constexpr std::array<std::array<double, 5>, 8> SMUDGES{ {
            { 0.24, 0.22, 0.19, 0.06, -0.06 },
            { 0.34, 0.26, 0.11, 0.05, -0.11 },
            { 0.72, 0.17, 0.17, 0.05, 0.04 },
            { 0.80, 0.20, 0.08, 0.04, 0.09 },
            { 0.47, 0.57, 0.23, 0.07, 0.03 },
            { 0.60, 0.61, 0.10, 0.05, -0.12 },
            { 0.81, 0.76, 0.11, 0.08, 0.15 },
            { 0.17, 0.81, 0.15, 0.05, -0.03 },
        } };
        // the strongest opacity of the dust, where smudges overlap at their centers
        constexpr double PEAK_OPACITY{ 34 };
        // how tightly the streaks are packed (in radians per low-resolution pixel)
        constexpr double STREAK_FREQUENCY{ 2.3 };

        wxImage smudgeImage{ smudgeWidth, smudgeHeight };
        const wxColour& dustColor{ GetChalkboardSmudgeColor() };
        smudgeImage.SetRGB(wxRect{ 0, 0, smudgeWidth, smudgeHeight }, dustColor.Red(),
                           dustColor.Green(), dustColor.Blue());
        smudgeImage.InitAlpha();
        for (int yPos = 0; yPos < smudgeHeight; ++yPos)
            {
            for (int xPos = 0; xPos < smudgeWidth; ++xPos)
                {
                double opacity{ 0 };
                for (size_t smudgeIndex = 0; smudgeIndex < SMUDGES.size(); ++smudgeIndex)
                    {
                    const auto& smudge = SMUDGES[smudgeIndex];
                    const double xDiff{ xPos - (smudge[0] * smudgeWidth) };
                    const double yDiff{ yPos - (smudge[1] * smudgeHeight) };
                    // position relative to the smudge's (rotated) axes
                    const double alongWipe{ (xDiff * std::cos(smudge[4])) +
                                            (yDiff * std::sin(smudge[4])) };
                    const double acrossWipe{ (yDiff * std::cos(smudge[4])) -
                                             (xDiff * std::sin(smudge[4])) };
                    const double distance{
                        std::pow(safe_divide(alongWipe, smudge[2] * smudgeWidth), 2) +
                        std::pow(safe_divide(acrossWipe, smudge[3] * smudgeHeight), 2)
                    };
                    if (distance < 1)
                        {
                        const double falloff{ std::pow(1 - distance, 2) };
                        // streaks run along the wipe, so they vary across it
                        const double streak{ 0.65 +
                                             (0.35 * std::sin((acrossWipe * STREAK_FREQUENCY) +
                                                              static_cast<double>(smudgeIndex))) };
                        opacity += PEAK_OPACITY * falloff * streak;
                        }
                    }
                smudgeImage.SetAlpha(xPos, yPos,
                                     static_cast<unsigned char>(std::clamp(opacity, 0.0, 255.0)));
                }
            }
        smudgeImage.Rescale(slateRect.GetWidth(), slateRect.GetHeight(), wxIMAGE_QUALITY_BILINEAR);
        m_chalkboardSmudges = wxBitmap{ smudgeImage };
        dc.DrawBitmap(m_chalkboardSmudges, slateRect.GetTopLeft(), true);
        }

    //-------------------------------------------
    void Canvas::DrawSchoolPaperBackground(wxDC & dc) const
        {
        const wxRect canvasRect{ GetCanvasRect(dc) };
        const auto lineSpacing = std::max<wxCoord>(
            1, static_cast<wxCoord>(ScaleToScreenAndCanvas(SCHOOL_PAPER_LINE_SPACING_DIPS, dc)));
        const auto marginX =
            canvasRect.GetLeft() +
            static_cast<wxCoord>(ScaleToScreenAndCanvas(SCHOOL_PAPER_MARGIN_LINE_DIPS, dc));
        const auto holeRadius =
            static_cast<wxCoord>(ScaleToScreenAndCanvas(SCHOOL_PAPER_HOLE_DIAMETER_DIPS, dc) / 2);
        const auto lineWidth = static_cast<int>(std::max(1.0, ScaleToScreenAndCanvas(1, dc)));

            // paper
            {
            const wxDCPenChanger pc{ dc, *wxTRANSPARENT_PEN };
            const wxDCBrushChanger bc{ dc, wxBrush{ GetSchoolPaperColor() } };
            dc.DrawRectangle(canvasRect);
            }

            // ruled lines, starting one line down from the top
            {
            const wxDCPenChanger pc{ dc, wxPen{ GetSchoolPaperRuleColor(), lineWidth } };
            for (wxCoord yPos = canvasRect.GetTop() + lineSpacing; yPos < canvasRect.GetBottom();
                 yPos += lineSpacing)
                {
                dc.DrawLine(canvasRect.GetLeft(), yPos, canvasRect.GetRight(), yPos);
                }
            }

            // margin line
            {
            const wxDCPenChanger pc{ dc, wxPen{ GetSchoolPaperMarginColor(), lineWidth } };
            dc.DrawLine(marginX, canvasRect.GetTop(), marginX, canvasRect.GetBottom());
            }

            // three punched holes, centered in the margin and placed
            // like a standard 8.5" x 11" page (1.25", 5.5", and 9.75" from the top)
            {
            constexpr std::array<double, 3> HOLE_POSITIONS{ 1.25 / 11, 0.5, 9.75 / 11 };
            const wxDCPenChanger pc{ dc, wxPen{ GetSchoolPaperHoleColor().ChangeLightness(80),
                                                lineWidth } };
            const wxDCBrushChanger bc{ dc, wxBrush{ GetSchoolPaperHoleColor() } };
            const auto holeX =
                canvasRect.GetLeft() + safe_divide(marginX - canvasRect.GetLeft(), 2);
            for (const auto position : HOLE_POSITIONS)
                {
                dc.DrawCircle(holeX,
                              canvasRect.GetTop() +
                                  static_cast<wxCoord>(canvasRect.GetHeight() * position),
                              holeRadius);
                }
            }
        }

    //-------------------------------------------
    void Canvas::DrawGraphPaperBackground(wxDC & dc) const
        {
        const wxRect canvasRect{ GetCanvasRect(dc) };
        const auto cellSize = std::max<wxCoord>(
            1, static_cast<wxCoord>(ScaleToScreenAndCanvas(GRAPH_PAPER_CELL_SIZE_DIPS, dc)));

            // paper
            {
            const wxDCPenChanger pc{ dc, *wxTRANSPARENT_PEN };
            const wxDCBrushChanger bc{ dc, wxBrush{ GetGraphPaperColor() } };
            dc.DrawRectangle(canvasRect);
            }

        // grid lines
        const wxDCPenChanger pc{ dc, wxPen{ GetGraphPaperLineColor(),
                                            static_cast<int>(
                                                std::max(1.0, ScaleToScreenAndCanvas(1, dc))) } };
        for (wxCoord xPos = canvasRect.GetLeft() + cellSize; xPos < canvasRect.GetRight();
             xPos += cellSize)
            {
            dc.DrawLine(xPos, canvasRect.GetTop(), xPos, canvasRect.GetBottom());
            }
        for (wxCoord yPos = canvasRect.GetTop() + cellSize; yPos < canvasRect.GetBottom();
             yPos += cellSize)
            {
            dc.DrawLine(canvasRect.GetLeft(), yPos, canvasRect.GetRight(), yPos);
            }
        }

    //-------------------------------------------
    void Canvas::DrawDotMatrixBackground(wxDC & dc) const
        {
        const wxRect canvasRect{ GetCanvasRect(dc) };
        const auto bandHeight = std::max<wxCoord>(
            1, static_cast<wxCoord>(ScaleToScreenAndCanvas(DOT_MATRIX_BAND_HEIGHT_DIPS, dc)));
        const auto stripWidth =
            static_cast<wxCoord>(ScaleToScreenAndCanvas(DOT_MATRIX_STRIP_WIDTH_DIPS, dc));
        const auto holeDiameter =
            static_cast<wxCoord>(ScaleToScreenAndCanvas(DOT_MATRIX_HOLE_DIAMETER_DIPS, dc));

            // paper
            {
            const wxDCPenChanger pc{ dc, *wxTRANSPARENT_PEN };
            const wxDCBrushChanger bc{ dc, wxBrush{ GetDotMatrixPaperColor() } };
            dc.DrawRectangle(canvasRect);
            }

            // every other band is a bar, drawn between the hole strips
            {
            const wxDCPenChanger pc{ dc, *wxTRANSPARENT_PEN };
            const wxDCBrushChanger bc{ dc, wxBrush{ GetDotMatrixBarColor() } };
            for (wxCoord bandTop = canvasRect.GetTop() + bandHeight;
                 bandTop < canvasRect.GetBottom(); bandTop += bandHeight * 2)
                {
                dc.DrawRectangle(
                    wxRect{ canvasRect.GetLeft() + stripWidth, bandTop,
                            canvasRect.GetWidth() - (stripWidth * 2),
                            std::min(bandHeight, canvasRect.GetBottom() - bandTop + 1) });
                }
            }

            // perforation lines along the inner edges of the hole strips
            {
            const wxDCPenChanger pc{ dc, wxPen{ GetDotMatrixPaperColor().ChangeLightness(80),
                                                static_cast<int>(
                                                    std::max(1.0, ScaleToScreenAndCanvas(1, dc))),
                                                wxPENSTYLE_SHORT_DASH } };
            const auto leftX = canvasRect.GetLeft() + stripWidth;
            const auto rightX = canvasRect.GetRight() - stripWidth;
            dc.DrawLine(leftX, canvasRect.GetTop(), leftX, canvasRect.GetBottom());
            dc.DrawLine(rightX, canvasRect.GetTop(), rightX, canvasRect.GetBottom());
            }

            // tractor-feed holes, one per band
            {
            const wxDCPenChanger pc{
                dc, wxPen{ GetDotMatrixHoleColor().ChangeLightness(80),
                           static_cast<int>(std::max(1.0, ScaleToScreenAndCanvas(1, dc))) }
            };
            const wxDCBrushChanger bc{ dc, wxBrush{ GetDotMatrixHoleColor() } };
            const auto leftCenterX = canvasRect.GetLeft() + safe_divide(stripWidth, 2);
            const auto rightCenterX = canvasRect.GetRight() - safe_divide(stripWidth, 2);
            const auto holeRadius = safe_divide(holeDiameter, 2);
            for (wxCoord bandTop = canvasRect.GetTop(); bandTop < canvasRect.GetBottom();
                 bandTop += bandHeight)
                {
                const auto centerY = bandTop + safe_divide(bandHeight, 2);
                if (centerY + holeRadius > canvasRect.GetBottom())
                    {
                    break;
                    }
                dc.DrawCircle(leftCenterX, centerY, holeRadius);
                dc.DrawCircle(rightCenterX, centerY, holeRadius);
                }
            }
        }

    //-------------------------------------------
    void Canvas::DrawDefaultBackground(wxDC & dc)
        {
        // fill in the background color with a linear gradient (if there is a user defined color)
        if (m_bgColorUseLinearGradient && GetBackgroundColor().IsOk())
            {
            const wxDCPenChanger pd{ dc, *wxTRANSPARENT_PEN };
            dc.GradientFillLinear(GetCanvasRect(dc), GetBackgroundColor(),
                                  Colors::ColorBrewer::GetColor(Colors::Color::White), wxSOUTH);
            }
        else
            {
            const wxDCPenChanger pd{ dc, *wxTRANSPARENT_PEN };
            // If background color is bad, then just fill the canvas with white.
            // Otherwise, fill with color
            const wxDCBrushChanger bc{ dc, !GetBackgroundColor().IsOk() ?
                                               wxBrush{ Colors::ColorBrewer::GetColor(
                                                   Colors::Color::White) } :
                                               wxBrush{ GetBackgroundColor() } };
            dc.DrawRectangle(GetCanvasRect(dc));
            }

        // fill in the background image (if there is one)
        if (GetBackgroundImage().IsOk() && m_bgOpacity != wxALPHA_TRANSPARENT)
            {
            GraphItems::Image img(GetBackgroundImage()
                                      .GetBitmap(GetBackgroundImage().GetDefaultSize())
                                      .ConvertToImage());
            img.SetDPIScaleFactor(dc.FromDIP(1));
            img.SetAnchoring(Anchoring::Center);
            img.SetAnchorPoint(wxPoint(
                GetCanvasRect(dc).GetLeft() + safe_divide(GetCanvasRect(dc).GetWidth(), 2),
                GetCanvasRect(dc).GetTop() + safe_divide(GetCanvasRect(dc).GetHeight(), 2)));
            // we clip the image a little so that it fits the area better
            img.SetBestSize(GetCanvasRect(dc).GetSize() + dc.FromDIP(wxSize(100, 100)));
            img.SetOpacity(m_bgOpacity);
            img.Draw(dc);
            }
        }

    //-------------------------------------------
    void Canvas::OnDraw(wxDC & dc)
        {
        dc.Clear();
        DrawBackground(dc);

        // draw the actual objects on the canvas
        for (const auto& fixedObjectsRow : GetFixedObjects())
            {
            for (const auto& objectPtr : fixedObjectsRow)
                {
                if (objectPtr == nullptr)
                    {
                    continue;
                    }
                // scope the object's SVG output to its own chart ID (if it has one), so that
                // client-side scripts can tell one chart's elements apart from another's
                auto* svgDc = dynamic_cast<wxSVGFileDC*>(&dc);
                if (svgDc != nullptr && objectPtr->GetId() != wxID_ANY)
                    {
                    auto chartAttrs{ wxSVGAttributes{}.Add(L"data-chart-id",
                                                           std::to_wstring(objectPtr->GetId())) };
                    // a filterable graph is filtered by its own choices, not its parts
                    if (objectPtr->IsKindOf(wxCLASSINFO(Graphs::FilterableGraph)))
                        {
                        chartAttrs.Add(L"data-filter-graph", L"1");
                        }
                    const wxSVGAccessibleGroup chartScope{ *svgDc, chartAttrs };
                    DrawWithAccessibility(dc, objectPtr.get());
                    }
                else
                    {
                    DrawWithAccessibility(dc, objectPtr.get());
                    }
                }
            }

        // draw the titles
        for (const auto& title : GetTitles())
            {
            DrawWithAccessibility(dc, title.get());
            }

        // draw the movable objects (these sit on top of everything else)
        for (auto& objectPtr : GetFreeFloatingObjects())
            {
            if (objectPtr != nullptr)
                {
                objectPtr->SetScaling(GetScaling());
                DrawWithAccessibility(dc, objectPtr.get());
                }
            }

        // show a label on top of the selected items
        for (const auto& fixedObjectsRow : GetFixedObjects())
            {
            for (const auto& objectPtr : fixedObjectsRow)
                {
                if (objectPtr != nullptr)
                    {
                    objectPtr->DrawSelectionLabel(dc, GetScaling(), wxRect{});
                    }
                }
            }

        DrawWatermarkLogo(dc);

        if constexpr (Settings::IsDebugFlagEnabled(DebugSettings::DrawExtraInformation))
            {
            m_debugInfo.Trim();
            const auto bBox = GetCanvasRect(dc);
            const GraphItems::Label infoLabel(
                GraphItems::GraphItemInfo{ m_debugInfo }
                    .AnchorPoint(bBox.GetBottomRight())
                    .Anchoring(Anchoring::BottomRightCorner)
                    .FontColor(Colors::ColorBrewer::GetColor(Colors::Color::Blue))
                    .Pen(Colors::ColorBrewer::GetColor(Colors::Color::Blue))
                    .DPIScaling(GetDPIScaleFactor())
                    .FontBackgroundColor(Colors::ColorBrewer::GetColor(Colors::Color::White))
                    .Padding(2, 2, 2, 2));
            infoLabel.Draw(dc);
            }
        }

    //-------------------------------------------
    void Canvas::SetBackgroundImage(const wxBitmapBundle& backgroundImage,
                                    const uint8_t opacity /*= wxALPHA_OPAQUE*/) noexcept
        {
        m_bgImage = backgroundImage;
        m_bgOpacity = opacity;
        }

    //-------------------------------------------
    wxString Canvas::ExpandWatermark(wxString label)
        {
        const wxDateTime now = wxDateTime::Now();
        label.Replace(L"@DATE@", now.FormatDate());
        label.Replace(L"@TIME@", now.FormatTime());
        label.Replace(L"@DATETIME@", now.FormatISOCombined());
        label.Replace(L"@USER@", wxGetUserName(), true);
        // backward compatibility
        label.Replace(L"[DATE]", now.FormatDate());
        label.Replace(L"[TIME]", now.FormatTime());
        label.Replace(L"[DATETIME]", now.FormatISOCombined());
        return label;
        }

    //-------------------------------------------
    void Canvas::DrawWatermarkLabel(wxDC & dc) const
        {
        if (!GetWatermark().m_label.empty())
            {
            const wxDCFontChanger fc{ dc, m_watermarkFont };
            Watermark watermark = GetWatermark();
            watermark.m_label = ExpandWatermark(watermark.m_label);
            DrawWatermarkLabel(dc, GetCanvasRect(dc), watermark, GetScaling());
            }
        }

    //-------------------------------------------
    void Canvas::DrawWatermarkLogo(wxDC & dc) const
        {
        if (GetCanvasRect(dc).GetWidth() == 0 || GetCanvasRect(dc).GetHeight() == 0)
            {
            return;
            }

        if (m_watermarkImg.IsOk())
            {
            GraphItems::Image img(
                m_watermarkImg.GetBitmap(m_watermarkImg.GetDefaultSize()).ConvertToImage());
            img.GetPen() = wxNullPen;
            img.SetDPIScaleFactor(dc.FromDIP(1));
            img.SetBestSize(wxSize(ScaleToScreenAndCanvas(m_watermarkImgSizeDIPs.GetWidth(), dc),
                                   ScaleToScreenAndCanvas(m_watermarkImgSizeDIPs.GetHeight(), dc)));
            // Make logo image mildly translucent.
            // Clamp translucency to valid 0–255 range
            // (logo is twice as opaque as system translucency)
            img.SetOpacity(static_cast<uint8_t>(
                std::min<int>(Settings::GetTranslucencyValue() * 2, wxALPHA_OPAQUE)));

            img.SetAnchoring(Anchoring::BottomRightCorner);
            const wxRect contentRect{ GetContentAreaRect(dc) };
            img.SetAnchorPoint(wxPoint{ contentRect.GetLeft() + contentRect.GetWidth(),
                                        contentRect.GetTop() + contentRect.GetHeight() });
            img.Draw(dc);
            }
        }

    //-------------------------------------------
    void Canvas::DrawWatermarkLabel(wxDC & dc, wxRect drawingRect, Watermark watermark,
                                    double scaling)
        {
        if (drawingRect.GetWidth() == 0 || drawingRect.GetHeight() == 0)
            {
            return;
            }

        drawingRect.Deflate(drawingRect.GetWidth() * math_constants::tenth);

        // always apply at least half opacity regardless of the selected color
        watermark.m_color.Set(
            watermark.m_color.Red(), watermark.m_color.Green(), watermark.m_color.Blue(),
            std::min(watermark.m_color.Alpha(),
                     static_cast<uint8_t>(wxALPHA_OPAQUE * math_constants::half)));

        if (!watermark.m_label.empty())
            {
            watermark.m_label = ExpandWatermark(watermark.m_label);
            if (watermark.m_direction == WatermarkDirection::Diagonal)
                {
                const double angle = std::atan(safe_divide<double>(drawingRect.GetHeight(),
                                                                   drawingRect.GetWidth())) *
                                     (180 / std::numbers::pi);

                // set the font size so that the text will fit diagonally
                wxFont labelFont = dc.GetFont();
                labelFont.SetFractionalPointSize(GraphItems::Label::CalcDiagonalFontSize(
                    dc, labelFont, drawingRect, angle, watermark.m_label));
                labelFont.MakeBold();

                GraphItems::Label waterLabel(GraphItems::GraphItemInfo{ watermark.m_label }
                                                 .Font(labelFont)
                                                 .Anchoring(Anchoring::TopLeftCorner)
                                                 .Padding(0, 0, 0, 0)
                                                 .Pen(wxNullPen)
                                                 .DPIScaling(dc.GetContentScaleFactor())
                                                 .FontColor(watermark.m_color));
                const auto boundingBox = waterLabel.GetBoundingBox(dc);
                const auto widthOfWatermark =
                    (boundingBox.GetWidth() *
                     std::abs(std::cos(geometry::degrees_to_radians(angle)))) -
                    (boundingBox.GetHeight() *
                     std::abs(std::sin(geometry::degrees_to_radians(angle))));
                const auto heightOfWatermark =
                    (boundingBox.GetWidth() *
                     std::abs(std::sin(geometry::degrees_to_radians(angle)))) +
                    (boundingBox.GetHeight() *
                     std::abs(std::cos(geometry::degrees_to_radians(angle))));

                waterLabel.SetAnchorPoint({ drawingRect.x + (drawingRect.GetWidth() / 2) -
                                                static_cast<wxCoord>(widthOfWatermark / 2),
                                            drawingRect.y + (drawingRect.GetHeight() / 2) -
                                                static_cast<wxCoord>(heightOfWatermark / 2) });

                waterLabel.Tilt(std::negate{}(angle));
                waterLabel.Draw(dc);
                }
            else
                {
                GraphItems::Label waterLabel(
                    GraphItems::GraphItemInfo{ watermark.m_label }
                        .Anchoring(Anchoring::Center)
                        .Padding(0, 0, 0, 0)
                        .Pen(wxNullPen)
                        .LabelAlignment(TextAlignment::Centered)
                        .LabelPageVerticalAlignment(PageVerticalAlignment::Centered)
                        .LabelPageHorizontalAlignment(PageHorizontalAlignment::Centered)
                        .DPIScaling(dc.GetContentScaleFactor())
                        .FontColor(watermark.m_color));
                waterLabel.GetFont().MakeBold();
                waterLabel.SetBoundingBox(drawingRect, dc, scaling);

                waterLabel.Draw(dc);
                }
            }
        }

    //-------------------------------------------
    bool Canvas::IsAnythingSelected() const
        {
        if (std::ranges::any_of(m_freeFloatingObjects, [](const auto& floatingObj)
                                { return floatingObj != nullptr && floatingObj->IsSelected(); }))
            {
            return true;
            }
        for (const auto& fixedObjectsRow : GetFixedObjects())
            {
            if (std::ranges::any_of(fixedObjectsRow,
                                    [](const auto& object)
                                    {
                                        return object != nullptr &&
                                               (object->IsSelected() ||
                                                !object->GetSelectedIds().empty());
                                    }))
                {
                return true;
                }
            }
        return std::ranges::any_of(GetTitles(), [](const auto& title)
                                   { return title != nullptr && title->IsSelected(); });
        }

    //-------------------------------------------
    void Canvas::SelectAll()
        {
        const auto selectItem = [](const auto& item)
        {
            if (item != nullptr && item->IsSelectable())
                {
                item->SetSelected(true);
                }
        };
        std::ranges::for_each(GetFreeFloatingObjects(), selectItem);
        for (const auto& fixedObjectsRow : GetFixedObjects())
            {
            std::ranges::for_each(fixedObjectsRow, selectItem);
            }
        std::ranges::for_each(GetTitles(), selectItem);

        Refresh(true);
        Update();

        wxCommandEvent selEvent(wxEVT_WISTERIA_CANVAS_SELECTION_CHANGED, GetId());
        selEvent.SetEventObject(this);
        GetEventHandler()->ProcessEvent(selEvent);
        }

    //-------------------------------------------
    void Canvas::ClearSelections()
        {
        const auto clearItem = [](const auto& item)
        {
            if (item != nullptr)
                {
                item->ClearSelections();
                }
        };
        std::ranges::for_each(GetFreeFloatingObjects(), clearItem);
        for (const auto& fixedObjectsRow : GetFixedObjects())
            {
            std::ranges::for_each(fixedObjectsRow, clearItem);
            }
        std::ranges::for_each(GetTitles(), clearItem);

        Refresh(true);
        Update();

        wxCommandEvent selEvent(wxEVT_WISTERIA_CANVAS_SELECTION_CHANGED, GetId());
        selEvent.SetEventObject(this);
        GetEventHandler()->ProcessEvent(selEvent);
        }

    //-------------------------------------------
    void Canvas::OnMouseEvents(wxMouseEvent & event)
        {
        wxPoint unscrolledPosition;
        CalcUnscrolledPosition(event.GetPosition().x, event.GetPosition().y, &unscrolledPosition.x,
                               &unscrolledPosition.y);
        // inverse the centering offset so hit testing matches the visually centered positions
        unscrolledPosition -= m_centeringOffset;
        wxGCDC gdc(this);
        const wxCoord refreshPadding = ScaleToScreenAndCanvas(10, gdc);

        if (event.LeftDown())
            {
            wxASSERT_MSG(m_currentlyDraggedShape == nullptr,
                         L"Item being dragged should be null upon left mouse down!");

            GraphItems::GraphItemBase* hitObject = nullptr;

            // see if a movable object is being selected.
            if (const auto movableObjectsPos = FindFreeFloatingObject(unscrolledPosition, gdc);
                movableObjectsPos != GetFreeFloatingObjects().rend())
                {
                hitObject = (*movableObjectsPos).get();
                // We tentatively start dragging, but wait for
                // mouse movement before dragging properly.
                m_dragMode = DragMode::DragStart;
                m_dragStartPos = unscrolledPosition;
                hitObject->SetSelected(!hitObject->IsSelected());

                // unselect any selected items (if Control/Command isn't held down),
                // as we are now selecting (and possibly dragging) something else.
                if (!wxGetMouseState().CmdDown())
                    {
                    for (auto& polygonPtr : GetFreeFloatingObjects())
                        {
                        if (polygonPtr && polygonPtr->IsSelected() && polygonPtr.get() != hitObject)
                            {
                            polygonPtr->SetSelected(false);
                            }
                        }
                    for (auto& fixedObjectsRow : GetFixedObjects())
                        {
                        for (auto& objectPtr : fixedObjectsRow)
                            {
                            if (objectPtr != nullptr)
                                {
                                objectPtr->ClearSelections();
                                }
                            }
                        }
                    for (auto& title : GetTitles())
                        {
                        if (title != nullptr && title->IsSelected())
                            {
                            title->SetSelected(false);
                            }
                        }
                    }

                Refresh(true);
                Update();
                m_dragImage = std::make_unique<wxDragImage>(hitObject->ToBitmap(gdc),
                                                            wxCursor(wxCURSOR_HAND));
                hitObject->SetInDragState(true);
                m_currentlyDraggedShape = (*movableObjectsPos);

                wxCommandEvent selEvent(wxEVT_WISTERIA_CANVAS_SELECTION_CHANGED, GetId());
                selEvent.SetEventObject(this);
                GetEventHandler()->ProcessEvent(selEvent);

                event.Skip();
                return; // we have our selection, so bail before hit testing everything else
                }

            wxASSERT_MSG(m_currentlyDraggedShape == nullptr,
                         L"Item being dragged should be null upon left mouse down!");
            m_currentlyDraggedShape = nullptr;

            // ...or the fixed items connected to the canvas's grid
            for (auto& fixedObjectsRow : GetFixedObjects())
                {
                for (const auto& object : fixedObjectsRow)
                    {
                    if (object != nullptr && object->SelectObjectAtPoint(unscrolledPosition, gdc))
                        {
                        hitObject = object.get();
                        break;
                        }
                    }
                if (hitObject != nullptr)
                    {
                    break;
                    }
                }

            if (hitObject == nullptr)
                {
                for (const auto& title : GetTitles())
                    {
                    if (title != nullptr && title->SelectObjectAtPoint(unscrolledPosition, gdc))
                        {
                        hitObject = title.get();
                        break;
                        }
                    }
                }

            // unselect any selected items (if Control/Command isn't held down),
            // as we are now selecting (and possibly dragging) something else.
            if (!wxGetMouseState().CmdDown())
                {
                for (auto& polygonPtr : GetFreeFloatingObjects())
                    {
                    if (polygonPtr && polygonPtr->IsSelected() && polygonPtr.get() != hitObject)
                        {
                        polygonPtr->SetSelected(false);
                        }
                    }
                for (auto& fixedObjectsRow : GetFixedObjects())
                    {
                    for (auto& objectPtr : fixedObjectsRow)
                        {
                        if (objectPtr != nullptr && objectPtr.get() != hitObject)
                            {
                            objectPtr->ClearSelections();
                            }
                        }
                    }
                for (auto& title : GetTitles())
                    {
                    if (title != nullptr && title->IsSelected() && title.get() != hitObject)
                        {
                        title->SetSelected(false);
                        }
                    }
                }

            Refresh(true);
            Update();

            wxCommandEvent selEvent(wxEVT_WISTERIA_CANVAS_SELECTION_CHANGED, GetId());
            selEvent.SetEventObject(this);
            GetEventHandler()->ProcessEvent(selEvent);

            event.Skip();
            }
        else if (event.LeftUp() && m_dragMode != DragMode::DraggingNone)
            {
            // finished dragging
            m_dragMode = DragMode::DraggingNone;

            wxASSERT_MSG(m_currentlyDraggedShape, "Drag image is null while mouse up, "
                                                  "although drag mode isn't set to none!");
            if (m_dragImage != nullptr)
                {
                m_dragImage->Hide();
                m_dragImage->EndDrag();
                m_dragImage = nullptr;
                }

            wxASSERT_MSG(m_currentlyDraggedShape, "Item being dragged is null while mouse up, "
                                                  "although drag mode isn't set to none!");
            if (m_currentlyDraggedShape)
                {
                const wxPoint movePt(unscrolledPosition - m_dragStartPos);
                m_currentlyDraggedShape->Offset(movePt.x, movePt.y);
                m_currentlyDraggedShape->SetInDragState(false);
                wxRect boundingBox(
                    m_currentlyDraggedShape->GetBoundingBox(gdc).Inflate(refreshPadding));
                boundingBox.Offset(event.GetPosition() - unscrolledPosition);
                m_currentlyDraggedShape = nullptr;
                Refresh(true, &boundingBox);
                }
            }
        else if (event.Dragging() && m_dragMode != DragMode::DraggingNone)
            {
            wxASSERT_MSG(m_currentlyDraggedShape, "Item being dragged is null while mouse drag, "
                                                  "although drag mode isn't set to none!");
            if (m_dragMode == DragMode::DragStart && m_currentlyDraggedShape)
                {
                m_dragStartPos = unscrolledPosition;

                // start the drag
                m_dragMode = DragMode::Dragging;

                // redraw the item being dragged
                // (we refresh a few pixels around the object to prevent any shearing)
                wxRect boundingBox(
                    m_currentlyDraggedShape->GetBoundingBox(gdc).Inflate(refreshPadding));
                boundingBox.Offset(event.GetPosition() - unscrolledPosition);
                Refresh(true, &boundingBox);
                Update();

                // the offset between the top-left of the shape image and
                // the current shape position
                const wxPoint beginDragHotSpot =
                    m_dragStartPos - m_currentlyDraggedShape->GetBoundingBox(gdc).GetPosition();
                // now we do this inside the implementation: always assume
                // coordinates relative to the capture window (client coordinates)
                if (!m_dragImage->BeginDrag(beginDragHotSpot, this, false))
                    {
                    m_dragImage = nullptr;
                    m_dragMode = DragMode::DraggingNone;
                    }
                else
                    {
                    // note that this should be the window coordinates,
                    // not the unscrolled coordinates
                    m_dragImage->Move(event.GetPosition());
                    m_dragImage->Show();
                    }
                }
            else if (m_dragMode == DragMode::Dragging)
                {
                // move and show the image again
                m_dragImage->Move(event.GetPosition());
                m_dragImage->Show();
                }
            }
        // zoom in and out when using mouse wheel and CTRL is held down
        else if (event.GetEventType() == wxEVT_MOUSEWHEEL && wxGetMouseState().ControlDown())
            {
            if (event.GetWheelRotation() > 0)
                {
                ZoomIn();
                }
            else if (event.GetWheelRotation() < 0)
                {
                ZoomOut();
                }
            else
                {
                event.Skip();
                }
            }
        else if (event.LeftDClick())
            {
            // the first click of a double click toggles the selection of the item under the
            // pointer, so an item that was already selected is now unselected
            if (!IsAnythingSelected())
                {
                for (const auto& fixedObjectsRow : GetFixedObjects())
                    {
                    for (const auto& object : fixedObjectsRow)
                        {
                        if (object != nullptr &&
                            object->SelectObjectAtPoint(unscrolledPosition, gdc))
                            {
                            Refresh(true);
                            Update();
                            break;
                            }
                        }
                    }
                }

            wxCommandEvent dEvent(wxEVT_WISTERIA_CANVAS_DCLICK, GetId());
            dEvent.SetEventObject(this);
            GetEventHandler()->ProcessEvent(dEvent);
            }
        else
            {
            event.Skip();
            }
        }

    //------------------------------------------------------
    void Canvas::OnKeyDown(wxKeyEvent & event)
        {
        if (event.GetModifiers() == wxMOD_CONTROL && event.GetKeyCode() == L'A')
            {
            SelectAll();
            }
        else if (event.GetKeyCode() == WXK_NUMPAD_ADD)
            {
            ZoomIn();
            }
        else if (event.GetKeyCode() == WXK_NUMPAD_SUBTRACT)
            {
            ZoomOut();
            }
        else if (event.GetKeyCode() == WXK_NUMPAD_MULTIPLY)
            {
            ZoomReset();
            }
        // get out of full screen mode, or clear the selections if not in full screen
        else if (event.GetKeyCode() == WXK_ESCAPE)
            {
            auto* topLevelWindow = dynamic_cast<wxTopLevelWindow*>(wxGetTopLevelParent(this));
            if (topLevelWindow != nullptr && topLevelWindow->IsFullScreen())
                {
                topLevelWindow->ShowFullScreen(false);
                }
            else
                {
                ClearSelections();
                }
            }
        // moving draggable objects
        else if (event.GetKeyCode() == WXK_NUMPAD_DOWN || event.GetKeyCode() == WXK_DOWN ||
                 event.GetKeyCode() == WXK_NUMPAD_UP || event.GetKeyCode() == WXK_UP ||
                 event.GetKeyCode() == WXK_NUMPAD_LEFT || event.GetKeyCode() == WXK_LEFT ||
                 event.GetKeyCode() == WXK_NUMPAD_RIGHT || event.GetKeyCode() == WXK_RIGHT)
            {
            const wxGCDC gdc(this);
            bool movingFloatingObjects{ false };
            for (auto& floatingObj : GetFreeFloatingObjects())
                {
                if (floatingObj && floatingObj->IsSelected())
                    {
                    movingFloatingObjects = true;
                    switch (event.GetKeyCode())
                        {
                    // down
                    case WXK_NUMPAD_DOWN:
                        [[fallthrough]];
                    case WXK_DOWN:
                        floatingObj->Offset(0, ScaleToScreenAndCanvas(1, gdc));
                        break;
                    // up
                    case WXK_NUMPAD_UP:
                        [[fallthrough]];
                    case WXK_UP:
                        floatingObj->Offset(0, ScaleToScreenAndCanvas(-1, gdc));
                        break;
                    // left
                    case WXK_NUMPAD_LEFT:
                        [[fallthrough]];
                    case WXK_LEFT:
                        floatingObj->Offset(ScaleToScreenAndCanvas(-1, gdc), 0);
                        break;
                    // right
                    case WXK_NUMPAD_RIGHT:
                        [[fallthrough]];
                    case WXK_RIGHT:
                        floatingObj->Offset(ScaleToScreenAndCanvas(1, gdc), 0);
                        break;
                    default:
                        // no-op
                        break;
                        }
                    }
                }
            if (movingFloatingObjects)
                {
                Refresh();
                Update();
                }
            else
                {
                event.Skip();
                }
            }
        else
            {
            event.Skip();
            }
        }

    //------------------------------------------------------
    void Canvas::ZoomIn()
        {
        wxASSERT(m_zoomLevel >= 0);
        if (m_zoomLevel >= 40) // don't allow zooming into a nonsensical depth
            {
            return;
            }
        ++m_zoomLevel;
        wxGCDC gdc(this);

        m_rectDIPs.SetWidth(m_rectDIPs.GetWidth() * ZOOM_FACTOR);
        m_rectDIPs.SetHeight(m_rectDIPs.GetHeight() * ZOOM_FACTOR);

        CalcAllSizes(gdc);
        Refresh();
        Update();
        }

    //------------------------------------------------------
    void Canvas::ZoomOut()
        {
        wxASSERT(m_zoomLevel >= 0);
        if (m_zoomLevel <= 0)
            {
            return;
            }
        --m_zoomLevel;
        wxGCDC gdc(this);

        m_rectDIPs.SetWidth(m_rectDIPs.GetWidth() / ZOOM_FACTOR);
        m_rectDIPs.SetHeight(m_rectDIPs.GetHeight() / ZOOM_FACTOR);

        CalcAllSizes(gdc);
        Refresh();
        Update();
        }

    //------------------------------------------------------
    void Canvas::ZoomReset()
        {
        wxASSERT(m_zoomLevel >= 0);
        if (m_zoomLevel == 0)
            {
            return;
            }
        m_zoomLevel = 0;
        wxGCDC gdc(this);

        m_rectDIPs = GetClientRect();
        m_rectDIPs.SetWidth(gdc.ToDIP(m_rectDIPs.GetWidth()));

        if (IsMaintainingAspectRatio())
            {
            const auto heightToWidthRatio =
                safe_divide<double>(GetCanvasMinHeightDIPs(), GetCanvasMinWidthDIPs());
            // reserve a margin on both axes so the page's drop-shadow decoration
            // (drawn past the right and bottom edges) isn't clipped by the viewport
            const auto shadowMarginDIPs = 2 * PAGE_SHADOW_OFFSET_DIPS;
            const auto clientHeightDIPs = gdc.ToDIP(GetClientRect().GetHeight());
            const auto maxWidthForViewport = static_cast<int>(safe_divide<double>(
                std::max(clientHeightDIPs - shadowMarginDIPs, 1), heightToWidthRatio));
            m_rectDIPs.SetWidth(
                std::min(m_rectDIPs.GetWidth() - shadowMarginDIPs, maxWidthForViewport));
            m_rectDIPs.SetHeight(static_cast<int>(m_rectDIPs.GetWidth() * heightToWidthRatio));
            }
        else
            {
            m_rectDIPs.SetHeight(gdc.ToDIP(m_rectDIPs.GetHeight()));
            }

        CalcAllSizes(gdc);
        Refresh();
        Update();
        }

    //------------------------------------------------------
    std::vector<std::shared_ptr<GraphItems::GraphItemBase>>::reverse_iterator
    Canvas::FindFreeFloatingObject(const wxPoint& pt, wxDC& dc)
        {
        for (auto shapePos = GetFreeFloatingObjects().rbegin();
             shapePos != GetFreeFloatingObjects().rend(); ++shapePos)
            {
            if (*shapePos != nullptr && (*shapePos)->HitTest(pt, dc))
                {
                return shapePos;
                }
            }
        return GetFreeFloatingObjects().rend();
        }

    //------------------------------------------------------
    void Canvas::SeedTableForMeasuring(GraphItems::GraphItemBase & item, wxDC & dc)
        {
        if (dynamic_cast<Graphs::Table*>(&item) == nullptr)
            {
            return;
            }
        // full canvas size at 1.0 scaling
        item.SetBoundingBox(
            wxRect{ wxPoint{ 0, 0 }, wxSize{ dc.FromDIP(GetCanvasMinWidthDIPs()),
                                             dc.FromDIP(GetCanvasMinHeightDIPs()) } },
            dc, 1.0);
        }

    //------------------------------------------------------
    double Canvas::CalcMinHeightProportion(GraphItems::GraphItemBase & item)
        {
        // A waffle chart has no intrinsic height, as it measures as the whole canvas.
        // Its content is a grid of square cells, so derive the height from its column's width.
        if (const auto* waffle = dynamic_cast<const Graphs::WaffleChart*>(&item);
            waffle != nullptr && item.IsFittingCanvasRowHeightToContent())
            {
            const auto [gridRows, gridCols] = waffle->GetGridSize();
            const auto bgMargins = GetBackgroundMarginsDIPs();
            const double widthDIPs{ std::max(
                0.0, ((GetCanvasMinWidthDIPs() - bgMargins.GetHorizontal()) *
                      item.GetCanvasWidthProportion()) -
                         item.GetLeftCanvasMargin() - item.GetRightCanvasMargin()) };
            const double heightDIPs{ safe_divide<double>(widthDIPs, gridCols) * gridRows +
                                     item.GetTopCanvasMargin() + item.GetBottomCanvasMargin() };
            return std::min(1.0, safe_divide<double>(heightDIPs, GetCanvasMinHeightDIPs() -
                                                                     bgMargins.GetVertical()));
            }

        wxGCDC gdc(this);
        const CanvasItemScalingChanger sc{ item };
        if (auto* img = dynamic_cast<GraphItems::Image*>(&item); img != nullptr)
            {
            img->ResetToBaseSize();
            }
        // a scaling-locked label's font follows the last canvas zoom, so measure it at 1.0
        if (auto* label = dynamic_cast<GraphItems::Label*>(&item); label != nullptr)
            {
            label->m_parentScaling = 1.0;
            label->InvalidateCachedBoundingBox();
            }
        // a KPI card without a box is measured at its natural size
        else if (item.IsKindOf(wxCLASSINFO(Graphs::KpiCard)))
            {
            item.SetBoundingBox(wxRect{}, gdc, 1.0);
            }
        else if (const auto* filterableGraph = dynamic_cast<Graphs::FilterableGraph*>(&item);
                 filterableGraph != nullptr && filterableGraph->IsOk() &&
                 filterableGraph->GetActiveGraph()->IsKindOf(wxCLASSINFO(Graphs::KpiCard)))
            {
            static_cast<GraphItems::GraphItemBase&>(*filterableGraph->GetActiveGraph())
                .SetBoundingBox(wxRect{}, gdc, 1.0);
            }
        item.SetMinimumUserSizeDIPs(std::nullopt, std::nullopt);
        item.SetCanvasHeightProportion(std::nullopt);
        SeedTableForMeasuring(item, gdc);
        item.RecalcSizes(gdc);
        const auto bBox = item.GetBoundingBox(gdc);
        auto bBoxHeight = bBox.GetHeight();
        // Large images will likely be wider than their canvas.
        // In that case (and if they should have their row's height fit just the image,
        // then adjust their height calculation based on the canvas width
        // (keeping the aspect ratio). When the canvas is laid out later,
        // the image's width will be set to the canvas's width and the height
        // calculated here earlier will be used. This will ensure that there won't
        // be dead space above and below the image.
        if (item.IsKindOf(wxCLASSINFO(GraphItems::Image)) &&
            item.IsFittingCanvasRowHeightToContent())
            {
            const auto canvasWidth = GetContentAreaRect(gdc).GetWidth();
            if (bBox.GetWidth() > canvasWidth)
                {
                bBoxHeight *= (safe_divide<double>(canvasWidth, bBox.GetWidth()));
                }
            }
        return std::min(1.0,
                        safe_divide<double>(bBoxHeight + gdc.FromDIP(item.GetTopCanvasMargin()) +
                                                gdc.FromDIP(item.GetBottomCanvasMargin()),
                                            gdc.FromDIP(GetCanvasMinHeightDIPs() -
                                                        GetBackgroundMarginsDIPs().GetVertical())));
        }
    } // namespace Wisteria
