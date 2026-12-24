#include "QtRocket/print/PrintSettings.h"

#include <array>
#include <cstddef>

#include <gtest/gtest.h>

#include "QtRocket/preferences/InMemoryPreferences.h"
#include "QtRocket/preferences/PreferenceKeys.h"
#include "QtRocket/preferences/Preferences.h"
#include "QtRocket/print/PageSize.h"
#include "QtRocket/print/PaperOrientation.h"
#include "QtRocket/print/PaperSize.h"
#include "QtRocket/util/Color.h"

namespace
{

using QtRocket::Color;
using QtRocket::InMemoryPreferences;
using QtRocket::kAllPaperOrientations;
using QtRocket::kAllPaperSizes;
using QtRocket::PageSize;
using QtRocket::PaperOrientation;
using QtRocket::paperOrientationName;
using QtRocket::PaperSize;
using QtRocket::paperSizeName;
using QtRocket::Preferences;
using QtRocket::PrintSettings;
namespace Keys = QtRocket::PreferenceKeys;

TEST(PrintSettings, DefaultsAreJavas)
{
    // new PrintSettings(): Color.LIGHT_GRAY, Color.DARK_GRAY, PaperSize.getDefault(), PORTRAIT.
    const PrintSettings settings(PaperSize::LETTER);
    EXPECT_EQ(settings.getTemplateFillColor(), Color(192, 192, 192));
    EXPECT_EQ(settings.getTemplateBorderColor(), Color(64, 64, 64));
    EXPECT_EQ(settings.getPaperSize(), PaperSize::LETTER);
    EXPECT_EQ(settings.getPaperOrientation(), PaperOrientation::PORTRAIT);
    EXPECT_EQ(PrintSettings::kDefaultTemplateFillColor, Color(192, 192, 192, 255));
    EXPECT_EQ(PrintSettings::kDefaultTemplateBorderColor, Color(64, 64, 64, 255));
}

TEST(PrintSettings, SettersSetAndCompare)
{
    PrintSettings       settings(PaperSize::A4);
    const PrintSettings original = settings;
    settings.setTemplateFillColor(Color(1, 2, 3));
    settings.setTemplateBorderColor(Color(4, 5, 6));
    settings.setPaperSize(PaperSize::LEGAL);
    settings.setPaperOrientation(PaperOrientation::LANDSCAPE);
    EXPECT_EQ(settings.getTemplateFillColor(), Color(1, 2, 3));
    EXPECT_EQ(settings.getTemplateBorderColor(), Color(4, 5, 6));
    EXPECT_EQ(settings.getPaperSize(), PaperSize::LEGAL);
    EXPECT_EQ(settings.getPaperOrientation(), PaperOrientation::LANDSCAPE);
    EXPECT_NE(settings, original);
    settings = original;  // Java's loadFrom()
    EXPECT_EQ(settings, original);
}

TEST(PrintSettings, ThePageIsThePaperInItsOrientation)
{
    // PrintController.getSize(): orientation.orient(paperSize.getSize()).
    PrintSettings settings(PaperSize::LETTER);
    EXPECT_EQ(settings.getPageSize(), (PageSize{.width = 612.0F, .height = 792.0F}));
    settings.setPaperOrientation(PaperOrientation::LANDSCAPE);
    EXPECT_EQ(settings.getPageSize(),
              (PageSize{.width = 792.0F, .height = 612.0F, .rotation = 90}));
    settings.setPaperSize(PaperSize::A4);
    EXPECT_EQ(settings.getPageSize(),
              (PageSize{.width = 842.0F, .height = 595.0F, .rotation = 90}));
}

TEST(PrintSettings, NothingStoredGivesTheDefaults)
{
    const InMemoryPreferences prefs;
    EXPECT_EQ(PrintSettings::fromPreferences(prefs, PaperSize::A3), PrintSettings(PaperSize::A3));
}

TEST(PrintSettings, StoresAndReadsAsPrintDialog)
{
    // PrintDialog.setPrintSettings(): putColor() and putEnum() under its four keys.
    InMemoryPreferences prefs;
    PrintSettings       settings(PaperSize::A4);
    settings.setTemplateFillColor(Color(10, 20, 30));
    settings.setTemplateBorderColor(Color(40, 50, 60));
    settings.setPaperSize(PaperSize::TABLOID);
    settings.setPaperOrientation(PaperOrientation::LANDSCAPE);
    settings.storeTo(prefs);
    EXPECT_EQ(prefs.get(Keys::kPrintTemplateFillColor), "10,20,30");
    EXPECT_EQ(prefs.get(Keys::kPrintTemplateBorderColor), "40,50,60");
    EXPECT_EQ(prefs.get(Keys::kPrintPaperSize), "TABLOID");
    EXPECT_EQ(prefs.get(Keys::kPrintPaperOrientation), "LANDSCAPE");

    // PrintDialog.getPrintSettings(): the stored values win over the default paper.
    EXPECT_EQ(PrintSettings::fromPreferences(prefs, PaperSize::LETTER), settings);
}

TEST(PrintSettings, UnparsableValuesKeepTheDefaults)
{
    // getColor(key, null) is null for a text that is no "R,G,B", getEnum() the default for a
    // name the enum lacks (Enum.valueOf is exact: "letter" is not LETTER).
    InMemoryPreferences prefs;
    prefs.put(Keys::kPrintTemplateFillColor, "red");
    prefs.put(Keys::kPrintTemplateBorderColor, "1,2");
    prefs.put(Keys::kPrintPaperSize, "letter");
    prefs.put(Keys::kPrintPaperOrientation, "Landscape");
    EXPECT_EQ(PrintSettings::fromPreferences(prefs, PaperSize::A5), PrintSettings(PaperSize::A5));

    // A colour is clamped to 0-255 and read without its alpha, as ApplicationPreferences does.
    prefs.put(Keys::kPrintTemplateFillColor, "300,-5,7");
    EXPECT_EQ(PrintSettings::fromPreferences(prefs, PaperSize::A5).getTemplateFillColor(),
              Color(255, 0, 7));
}

TEST(PrintSettings, PreferencesKnowTheEnumsNames)
{
    // preferences/ comes before print/, so it keeps the names as text: they must stay the enums'.
    ASSERT_EQ(Preferences::kPrintPaperSizeNames.size(), kAllPaperSizes.size());
    for (std::size_t i = 0; i < kAllPaperSizes.size(); ++i)
    {
        EXPECT_EQ(Preferences::kPrintPaperSizeNames.at(i), paperSizeName(kAllPaperSizes.at(i)));
    }
    ASSERT_EQ(Preferences::kPrintPaperOrientationNames.size(), kAllPaperOrientations.size());
    for (std::size_t i = 0; i < kAllPaperOrientations.size(); ++i)
    {
        EXPECT_EQ(Preferences::kPrintPaperOrientationNames.at(i),
                  paperOrientationName(kAllPaperOrientations.at(i)));
    }
}

TEST(PrintSettings, EveryPaperRoundTrips)
{
    InMemoryPreferences prefs;
    for (const PaperSize size : kAllPaperSizes)
    {
        PrintSettings settings(PaperSize::A4);
        settings.setPaperSize(size);
        settings.storeTo(prefs);
        EXPECT_EQ(PrintSettings::fromPreferences(prefs, PaperSize::LETTER).getPaperSize(), size)
            << paperSizeName(size);
    }
}

}  // namespace
