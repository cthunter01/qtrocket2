#include "QtRocket/print/PrintSettings.h"

#include <optional>
#include <string>

#include "QtRocket/preferences/Preferences.h"
#include "QtRocket/print/PageSize.h"
#include "QtRocket/print/PaperOrientation.h"
#include "QtRocket/print/PaperSize.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Color.h"

namespace QtRocket
{

PrintSettings PrintSettings::fromPreferences(const Preferences& prefs, PaperSize defaultPaperSize)
{
    PrintSettings settings(defaultPaperSize);
    if (const std::optional<Color> color = prefs.getPrintTemplateFillColor())
    {
        settings.setTemplateFillColor(*color);
    }
    if (const std::optional<Color> color = prefs.getPrintTemplateBorderColor())
    {
        settings.setTemplateBorderColor(*color);
    }
    // getEnum() gives a stored name of the enum, else the default: a name of the enum either way
    // (Preferences' name lists are the enums', PrintSettingsTests compares them).
    const std::string sizeName =
        prefs.getPrintPaperSizeName(paperSizeName(settings.getPaperSize()));
    const std::optional<PaperSize> paperSize = paperSizeFromName(sizeName);
    QTROCKET_ASSERT(paperSize.has_value());
    settings.setPaperSize(paperSize.value_or(defaultPaperSize));
    const std::string orientationName =
        prefs.getPrintPaperOrientationName(paperOrientationName(settings.getPaperOrientation()));
    const std::optional<PaperOrientation> orientation = paperOrientationFromName(orientationName);
    QTROCKET_ASSERT(orientation.has_value());
    settings.setPaperOrientation(orientation.value_or(PaperOrientation::PORTRAIT));
    return settings;
}

void PrintSettings::storeTo(Preferences& prefs) const
{
    prefs.setPrintTemplateFillColor(m_templateFillColor);
    prefs.setPrintTemplateBorderColor(m_templateBorderColor);
    prefs.setPrintPaperSizeName(paperSizeName(m_paperSize));
    prefs.setPrintPaperOrientationName(paperOrientationName(m_paperOrientation));
}

PageSize PrintSettings::getPageSize() const noexcept
{
    return orient(m_paperOrientation, paperPageSize(m_paperSize));
}

}  // namespace QtRocket
