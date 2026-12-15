#include "../../src/base/colorbrewer.h"
#include "../../src/base/graphitems.h"
#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

using namespace Wisteria;
using namespace Wisteria::Colors;

TEST_CASE("CSS_HEX_TO_LONG", "[colorbrewer]")
    {
    CHECK(wxColour{ ColorBrewer::CSS_HEX_TO_LONG("#FFFFFF") }.GetAsString(wxC2S_HTML_SYNTAX) ==
          wxString{ "#FFFFFF" });
    CHECK(wxColour{ ColorBrewer::CSS_HEX_TO_LONG("#000000") }.GetAsString(wxC2S_HTML_SYNTAX) ==
          wxString{ "#000000" });
    CHECK(wxColour{ ColorBrewer::CSS_HEX_TO_LONG("#FF0000") }.GetAsString(wxC2S_HTML_SYNTAX) ==
          wxString{ "#FF0000" });
    CHECK(wxColour{ ColorBrewer::CSS_HEX_TO_LONG("#00FF00") }.GetAsString(wxC2S_HTML_SYNTAX) ==
          wxString{ "#00FF00" });
    CHECK(wxColour{ ColorBrewer::CSS_HEX_TO_LONG("#0000FF") }.GetAsString(wxC2S_HTML_SYNTAX) ==
          wxString{ "#0000FF" });
    CHECK(wxColour{ ColorBrewer::CSS_HEX_TO_LONG("#F0B25F") }.GetAsString(wxC2S_HTML_SYNTAX) ==
          wxString{ "#F0B25F" });
    CHECK(wxColour{ ColorBrewer::CSS_HEX_TO_LONG("#50FFA7") }.GetAsString(wxC2S_HTML_SYNTAX) ==
          wxString{ "#50FFA7" });
    CHECK(wxColour{ ColorBrewer::CSS_HEX_TO_LONG("#AB0600") }.GetAsString(wxC2S_HTML_SYNTAX) ==
          wxString{ "#AB0600" });
    CHECK(ColorBrewer::CSS_HEX_TO_LONG("#G0B25F") == -1);
    }

TEST_CASE("Contrast ratio", "[colorcontrast]")
    {
    using Catch::Matchers::WithinAbs;
    const wxColour black{ 0, 0, 0 };
    const wxColour white{ 255, 255, 255 };

    SECTION("Extremes")
        {
        CHECK_THAT(ColorContrast::GetContrastRatio(black, white), WithinAbs(21.0, 0.01));
        CHECK_THAT(ColorContrast::GetContrastRatio(white, white), WithinAbs(1.0, 0.01));
        CHECK_THAT(ColorContrast::GetContrastRatio(black, black), WithinAbs(1.0, 0.01));
        }

    SECTION("Order does not matter")
        {
        const wxColour red{ 255, 0, 0 };
        CHECK_THAT(ColorContrast::GetContrastRatio(red, white),
                   WithinAbs(ColorContrast::GetContrastRatio(white, red), 0.0001));
        }

    SECTION("Primary colors")
        {
        // relative luminance of red is 0.2126 and blue is 0.0722
        CHECK_THAT(ColorContrast::GetContrastRatio(wxColour{ 255, 0, 0 }, black),
                   WithinAbs(5.25, 0.01));
        CHECK_THAT(ColorContrast::GetContrastRatio(wxColour{ 255, 0, 0 }, white),
                   WithinAbs(4.0, 0.01));
        CHECK_THAT(ColorContrast::GetContrastRatio(wxColour{ 0, 0, 255 }, white),
                   WithinAbs(8.59, 0.01));
        CHECK_THAT(ColorContrast::GetContrastRatio(wxColour{ 0, 0, 255 }, black),
                   WithinAbs(2.44, 0.01));
        }
    }

TEST_CASE("Is low contrast", "[colorcontrast]")
    {
    const wxColour black{ 0, 0, 0 };
    const wxColour white{ 255, 255, 255 };

    SECTION("Opaque colors")
        {
        CHECK_FALSE(ColorContrast::IsLowContrast(black, white));
        CHECK_FALSE(ColorContrast::IsLowContrast(white, black));
        CHECK(ColorContrast::IsLowContrast(black, black));
        // light gray on white (about 1.37:1)
        CHECK(ColorContrast::IsLowContrast(wxColour{ 220, 220, 220 }, white));
        // black on a dark slate (about 1.6:1)
        CHECK(ColorContrast::IsLowContrast(black, wxColour{ 38, 52, 46 }));
        }

    SECTION("Custom minimum ratio")
        {
        // red on white is about 4.0:1
        CHECK_FALSE(ColorContrast::IsLowContrast(wxColour{ 255, 0, 0 }, white, 3.0));
        CHECK(ColorContrast::IsLowContrast(wxColour{ 255, 0, 0 }, white, 4.5));
        }

    SECTION("Transparent and invalid colors are never low contrast")
        {
        CHECK_FALSE(
            ColorContrast::IsLowContrast(wxColour{ 255, 255, 255, wxALPHA_TRANSPARENT }, white));
        CHECK_FALSE(ColorContrast::IsLowContrast(wxNullColour, white));
        CHECK_FALSE(ColorContrast::IsLowContrast(black, wxNullColour));
        }

    SECTION("Translucent colors are blended over the background")
        {
        // half-transparent black on white is seen as (127, 127, 127), about 4.0:1
        const wxColour halfBlack{ 0, 0, 0, 128 };
        CHECK_FALSE(ColorContrast::IsLowContrast(halfBlack, white, 3.9));
        CHECK(ColorContrast::IsLowContrast(halfBlack, white, 4.1));
        CHECK(ColorContrast::IsLowContrast(halfBlack, white, 4.1) ==
              ColorContrast::IsLowContrast(wxColour{ 127, 127, 127 }, white, 4.1));
        // opaque black on white passes both
        CHECK_FALSE(ColorContrast::IsLowContrast(black, white, 4.1));
        // a faint color over the same color is low contrast
        CHECK(ColorContrast::IsLowContrast(wxColour{ 255, 255, 255, 10 }, white));
        }
    }

TEST_CASE("Black or white contrast", "[colorcontrast]")
    {
    const wxColour black{ 0, 0, 0 };
    const wxColour white{ 255, 255, 255 };

    SECTION("Picks whichever has the higher contrast ratio")
        {
        CHECK(ColorContrast::BlackOrWhiteContrast(wxColour{ 255, 0, 0 }) == black);
        CHECK(ColorContrast::BlackOrWhiteContrast(wxColour{ 0, 0, 255 }) == white);
        // perceived luminance calls this green dark,
        // but black (about 9.3:1) contrasts better than white (about 2.3:1)
        CHECK(ColorContrast::BlackOrWhiteContrast(wxColour{ 0, 200, 0 }) == black);
        CHECK(ColorContrast::BlackOrWhiteContrast(black) == white);
        CHECK(ColorContrast::BlackOrWhiteContrast(white) == black);
        // a dark slate
        CHECK(ColorContrast::BlackOrWhiteContrast(wxColour{ 38, 52, 46 }) == white);
        }

    SECTION("Transparent and nearly transparent colors are treated as light")
        {
        CHECK(ColorContrast::BlackOrWhiteContrast(wxColour{ 0, 0, 0, wxALPHA_TRANSPARENT }) ==
              black);
        CHECK(ColorContrast::BlackOrWhiteContrast(wxColour{ 0, 0, 0, 20 }) == black);
        // the cutoff is an alpha of 32
        CHECK(ColorContrast::BlackOrWhiteContrast(wxColour{ 0, 0, 0, 32 }) == black);
        CHECK(ColorContrast::BlackOrWhiteContrast(wxColour{ 0, 0, 0, 33 }) == white);
        }
    }

TEST_CASE("Contrasted color", "[colorcontrast]")
    {
    const wxColour black{ 0, 0, 0 };
    const wxColour white{ 255, 255, 255 };
    const wxColour red{ 255, 0, 0 };
    const wxColour blue{ 0, 0, 255 };

    SECTION("Adjust then restore")
        {
        GraphItems::ContrastedColor record;
        wxColour color{ black };
        record.Adjust(color, white);
        CHECK(color == white);
        CHECK(record.GetOriginal(color) == black);
        record.Restore(color);
        CHECK(color == black);
        CHECK(record.GetOriginal(color) == black);
        }

    SECTION("Unadjusted color is its own original")
        {
        const GraphItems::ContrastedColor record;
        CHECK(record.GetOriginal(red) == red);
        wxColour color{ red };
        GraphItems::ContrastedColor restoreRecord;
        restoreRecord.Restore(color);
        CHECK(color == red);
        }

    SECTION("Adjusting twice keeps the first original")
        {
        GraphItems::ContrastedColor record;
        wxColour color{ black };
        record.Adjust(color, white);
        record.Adjust(color, red);
        CHECK(color == red);
        CHECK(record.GetOriginal(color) == black);
        record.Restore(color);
        CHECK(color == black);
        }

    SECTION("Outside change after adjusting is kept")
        {
        GraphItems::ContrastedColor record;
        wxColour color{ black };
        record.Adjust(color, white);
        color = blue;
        CHECK(record.GetOriginal(color) == blue);
        record.Restore(color);
        CHECK(color == blue);
        // the record is cleared, so a later match to the old adjusted color is not restored
        color = white;
        record.Restore(color);
        CHECK(color == white);
        }

    SECTION("Reset forgets the original")
        {
        GraphItems::ContrastedColor record;
        wxColour color{ black };
        record.Adjust(color, white);
        record.Reset();
        CHECK(record.GetOriginal(color) == white);
        record.Restore(color);
        CHECK(color == white);
        }

    SECTION("Pen adjust then restore")
        {
        GraphItems::ContrastedColor record;
        wxPen pen{ black, 3, wxPENSTYLE_SHORT_DASH };
        record.Adjust(pen, white);
        CHECK(pen.GetColour() == white);
        const wxPen original{ record.GetOriginal(pen) };
        CHECK(original.GetColour() == black);
        CHECK(original.GetWidth() == 3);
        CHECK(original.GetStyle() == wxPENSTYLE_SHORT_DASH);
        // getting the original does not change the pen
        CHECK(pen.GetColour() == white);
        record.Restore(pen);
        CHECK(pen.GetColour() == black);
        CHECK(pen.GetWidth() == 3);
        }

    SECTION("Pen outside change after adjusting is kept")
        {
        GraphItems::ContrastedColor record;
        wxPen pen{ black };
        record.Adjust(pen, white);
        pen.SetColour(blue);
        CHECK(record.GetOriginal(pen).GetColour() == blue);
        record.Restore(pen);
        CHECK(pen.GetColour() == blue);
        }

    SECTION("Invalid pen")
        {
        GraphItems::ContrastedColor record;
        wxColour color{ black };
        record.Adjust(color, white);
        wxPen pen{ wxNullPen };
        CHECK_FALSE(record.GetOriginal(pen).IsOk());
        record.Restore(pen);
        CHECK_FALSE(pen.IsOk());
        }
    }

TEST_CASE("Data range", "[colorbrewer]")
    {
    std::vector<wxColour> colorSpectrum;
    colorSpectrum.push_back(wxColour(0, 0, 255)); // red
    // even more colors can be entered here
    colorSpectrum.push_back(wxColour(255, 0, 0)); // blue

    std::vector<double> colNums;
    colNums.push_back(50);
    colNums.push_back(1);
    colNums.push_back(25.5);
    ColorBrewer cb;
    cb.SetColorScale(colorSpectrum.begin(), colorSpectrum.end());
    auto res = cb.BrewColors(colNums.begin(), colNums.end());

    CHECK(3 == res.size());

    CHECK(255 == res[0].Red());
    CHECK(0 == res[0].Green());
    CHECK(0 == res[0].Blue());

    CHECK(0 == res[1].Red());
    CHECK(0 == res[1].Green());
    CHECK(255 == res[1].Blue());

    CHECK(127 == res[2].Red());
    CHECK(0 == res[2].Green());
    CHECK(127 == res[2].Blue());
    }

TEST_CASE("2 colors", "[colorbrewer]")
    {
    std::vector<wxColour> colorSpectrum;
    colorSpectrum.push_back(wxColour(0, 0, 255)); // red
    colorSpectrum.push_back(wxColour(255, 0, 0)); // blue

    std::vector<double> colNums = { 50, 25.5, 1 };

    ColorBrewer cb;
    cb.SetColorScale(colorSpectrum.begin(), colorSpectrum.end());
    // just for initializing the range
    [[maybe_unused]]
    auto resu = cb.BrewColors(colNums.begin(), colNums.end());
    auto res = cb.BrewColor(50); // will yield red
    CHECK(255 == res.Red());
    CHECK(0 == res.Green());
    CHECK(0 == res.Blue());

    res = cb.BrewColor(1); // will yield blue
    CHECK(0 == res.Red());
    CHECK(0 == res.Green());
    CHECK(255 == res.Blue());

    res = cb.BrewColor(25.5); // will yield something in between (green)
    CHECK(127 == res.Red());
    CHECK(0 == res.Green());
    }

TEST_CASE("3 colors", "[colorbrewer]")
    {
    std::vector<wxColour> colorSpectrum;
    colorSpectrum.push_back(wxColour(0, 0, 255));   // red
    colorSpectrum.push_back(wxColour(0, 200, 240)); // greenish-blue
    colorSpectrum.push_back(wxColour(255, 0, 0));   // blue

    std::vector<double> colNums;
    colNums.push_back(50);
    colNums.push_back(25.5);
    colNums.push_back(1);

    ColorBrewer cb;
    cb.SetColorScale(colorSpectrum.begin(), colorSpectrum.end());
    // just for initializing the range
    [[maybe_unused]]
    auto resu = cb.BrewColors(colNums.begin(), colNums.end());
    auto res = cb.BrewColor(50); // will yield red
    CHECK(255 == res.Red());
    CHECK(0 == res.Green());
    CHECK(0 == res.Blue());

    res = cb.BrewColor(1); // will yield blue
    CHECK(0 == res.Red());
    CHECK(0 == res.Green());
    CHECK(255 == res.Blue());

    res = cb.BrewColor(25.5); // will yield something in between (green)
    CHECK(0 == res.Red());
    CHECK(200 == res.Green());
    CHECK(240 == res.Blue());
    }
