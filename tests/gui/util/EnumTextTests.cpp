#include "QtRocket/gui/util/EnumText.h"

#include <vector>

#include <QChar>
#include <QString>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "KeyTranslator.h"
#include "QtRocket/print/PaperOrientation.h"
#include "QtRocket/print/PaperSize.h"
#include "QtRocket/print/PrintableKind.h"
#include "QtRocket/rocket/ComponentKind.h"
#include "QtRocket/rocket/MassComponent.h"
#include "QtRocket/rocket/TransitionShape.h"
#include "QtRocket/simulation/FlightDataType.h"

namespace QtRocket::Gui
{

namespace
{

using EnumTextTest        = Test::GuiTest;
using InstalledTranslator = Test::InstalledKeyTranslator;

TEST_F(EnumTextTest, IsTheEnglishTextWithoutATranslator)
{
    EXPECT_EQ(enumText(ComponentKind::BODY_TUBE), QStringLiteral("Body Tube"));
    EXPECT_EQ(enumText(MassComponent::MassComponentType::ALTIMETER), QStringLiteral("Altimeter"));
    EXPECT_EQ(enumText(TransitionShape::OGIVE),
              QString::fromUtf8(displayName(TransitionShape::OGIVE)));
}

TEST_F(EnumTextTest, AsksTheTranslatorsWithTheKeyAsTheDisambiguation)
{
    const InstalledTranslator translator;
    EXPECT_EQ(enumText(ComponentKind::BODY_TUBE), QStringLiteral("BodyTube.BodyTube|Body Tube"));
    EXPECT_EQ(enumText(MassComponent::MassComponentType::ALTIMETER),
              QStringLiteral("MassComponent.Altimeter|Altimeter"));
    EXPECT_EQ(translatedEnumText("Some.key", "Some text"), QStringLiteral("Some.key|Some text"));
}

TEST_F(EnumTextTest, AFlightDataTypesNameIsTranslatedWithItsKey)
{
    // Java: FlightDataType.toString(), the name, trans.get() of the key of a built-in type.
    const FlightDataType& altitude = FlightDataType::builtin(FlightDataTypeId::TYPE_ALTITUDE);
    const FlightDataType& cna      = FlightDataType::builtin(FlightDataTypeId::TYPE_CNA);
    EXPECT_EQ(flightDataTypeText(altitude), QStringLiteral("Altitude"));
    EXPECT_EQ(flightDataTypeText(cna), QString::fromUtf8(cna.getName()));
    const InstalledTranslator translator;
    EXPECT_EQ(flightDataTypeText(altitude),
              QStringLiteral("FlightDataType.TYPE_ALTITUDE|Altitude"));
}

/// printableKindText() of every kind, in declaration order.
std::vector<QString> printableKindTexts()
{
    std::vector<QString> texts;
    texts.reserve(kAllPrintableKinds.size());
    for (const PrintableKind kind : kAllPrintableKinds)
    {
        texts.push_back(printableKindText(kind));
    }
    return texts;
}

TEST_F(EnumTextTest, APrintableKindsTextIsItsDescriptionTranslatedWithItsKey)
{
    // Java: OpenRocketPrintable.getDescription(), trans.get() of the kind's key.
    EXPECT_EQ(
        printableKindTexts(),
        (std::vector<QString>{
            QStringLiteral("Design Report"), QStringLiteral("Monte Carlo analysis report"),
            QStringLiteral("Parts detail"), QStringLiteral("Nose Cone templates"),
            QStringLiteral("Transition templates"), QStringLiteral("Centering Ring templates"),
            QStringLiteral("Fin templates"), QStringLiteral("Fin marking guide")}));
    const InstalledTranslator translator;
    EXPECT_EQ(
        printableKindTexts(),
        (std::vector<QString>{
            QStringLiteral("OpenRocketPrintable.DesignReport|Design Report"),
            QStringLiteral("OpenRocketPrintable.MonteCarloReport|Monte Carlo analysis report"),
            QStringLiteral("OpenRocketPrintable.Partsdetail|Parts detail"),
            QStringLiteral("OpenRocketPrintable.Noseconetemplates|Nose Cone templates"),
            QStringLiteral("OpenRocketPrintable.Transitiontemplates|Transition templates"),
            QStringLiteral("OpenRocketPrintable.Centeringringtemplates|Centering Ring templates"),
            QStringLiteral("OpenRocketPrintable.Fintemplates|Fin templates"),
            QStringLiteral("OpenRocketPrintable.Finmarkingguide|Fin marking guide")}));
}

/// paperSizeText() of every paper, then paperOrientationText() of both orientations, in
/// declaration order.
std::vector<QString> paperTexts()
{
    std::vector<QString> texts;
    texts.reserve(kAllPaperSizes.size() + kAllPaperOrientations.size());
    for (const PaperSize size : kAllPaperSizes)
    {
        texts.push_back(paperSizeText(size));
    }
    for (const PaperOrientation orientation : kAllPaperOrientations)
    {
        texts.push_back(paperOrientationText(orientation));
    }
    return texts;
}

TEST_F(EnumTextTest, APapersAndAnOrientationsTextsAreTranslatedWithoutAKey)
{
    // Java: PaperSize.toString() and PaperOrientation.toString(), English literals.
    EXPECT_EQ(
        paperTexts(),
        (std::vector<QString>{QStringLiteral("A1"), QStringLiteral("A2"), QStringLiteral("A3"),
                              QStringLiteral("A4"), QStringLiteral("A5"), QStringLiteral("ANSI D"),
                              QStringLiteral("ANSI C"), QStringLiteral("Tabloid (ANSI B)"),
                              QStringLiteral("Legal"), QStringLiteral("Letter (ANSI A)"),
                              QStringLiteral("Portrait"), QStringLiteral("Landscape")}));
    const InstalledTranslator translator;
    EXPECT_EQ(paperSizeText(PaperSize::TABLOID), QStringLiteral("|Tabloid (ANSI B)"));
    EXPECT_EQ(paperOrientationText(PaperOrientation::LANDSCAPE), QStringLiteral("|Landscape"));
}

TEST_F(EnumTextTest, ReadsTheTextsAsUtf8)
{
    EXPECT_EQ(translatedEnumText("Unit.degree", "\xC2\xB0"), QString(QChar(0x00B0)));
}

}  // namespace

}  // namespace QtRocket::Gui
