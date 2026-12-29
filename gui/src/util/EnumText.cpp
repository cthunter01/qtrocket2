#include "QtRocket/gui/util/EnumText.h"

#include <string>
#include <string_view>

#include <QCoreApplication>
#include <QString>

#include "QtRocket/componentanalysis/CADataType.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/print/PaperOrientation.h"
#include "QtRocket/print/PaperSize.h"
#include "QtRocket/print/PrintableKind.h"
#include "QtRocket/simulation/FlightDataType.h"

namespace QtRocket::Gui
{

QString translatedEnumText(std::string_view key, std::string_view englishText)
{
    // translate() takes NUL-terminated texts.
    const std::string source(englishText);
    const std::string disambiguation(key);
    return QCoreApplication::translate(kEnumTextContext, source.c_str(), disambiguation.c_str());
}

QString flightDataTypeText(const FlightDataType& type)
{
    if (!type.isBuiltin())
    {
        return QtStrings::fromUtf8(type.getName());
    }
    return translatedEnumText(type.getDisplayKey(), type.getName());
}

QString caDataTypeText(const CADataType& type)
{
    if (type.getDisplayKey().empty())
    {
        return QtStrings::fromUtf8(type.getName());
    }
    return translatedEnumText(type.getDisplayKey(), type.getName());
}

QString printableKindText(PrintableKind kind)
{
    return translatedEnumText(descriptionKey(kind), englishDescription(kind));
}

QString paperSizeText(PaperSize size)
{
    return translatedEnumText({}, displayName(size));
}

QString paperOrientationText(PaperOrientation orientation)
{
    return translatedEnumText({}, displayName(orientation));
}

}  // namespace QtRocket::Gui
