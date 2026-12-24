#pragma once

#include "QtRocket/print/PageSize.h"
#include "QtRocket/print/PaperOrientation.h"
#include "QtRocket/print/PaperSize.h"
#include "QtRocket/util/Color.h"

namespace QtRocket
{

class Preferences;

/// The settings of printing (OpenRocket's Swing gui/print/PrintSettings): the fin templates' fill
/// and border colours, the paper size and its orientation. A plain value: Java's class is a
/// ChangeSource whose setters fire a change event when the value changes (and loadFrom() always
/// fires one); the print settings dialog that listens to it is the GUI's, which compares values
/// itself, so neither the events nor loadFrom() (an assignment here) are ported, nor toString()
/// (a log line).
///
/// The colours: Java's TemplateProperties keeps them in Swing's UIManager, process-wide, set from
/// these settings before each print (PrintDialog.onPreview(), onSavePDF()) and read back by the fin
/// template, with Color.lightGray and Color.darkGray when unset. QtRocket keeps no such state: the
/// fin template is given the colours of the settings it prints with (kDefaultTemplateFillColor
/// and kDefaultTemplateBorderColor are TemplateProperties' fallbacks, the same values). Only the
/// fin templates use them, as in OpenRocket: the centering rings, nose cones and transitions are
/// drawn in their own fixed colours.
///
/// The stored settings are read and written as Swing's PrintDialog does (fromPreferences(),
/// storeTo()), under the four keys of preferences/PreferenceKeys.h.
class PrintSettings
{
public:
    /// java.awt.Color.LIGHT_GRAY, the default fill colour.
    static constexpr Color kDefaultTemplateFillColor{192, 192, 192};
    /// java.awt.Color.DARK_GRAY, the default border colour.
    static constexpr Color kDefaultTemplateBorderColor{64, 64, 64};

    /// new PrintSettings(): the default colours, the paper @p paperSize (Java's
    /// PaperSize.getDefault(), which the caller decides: defaultPaperSizeFor()) and PORTRAIT.
    explicit constexpr PrintSettings(PaperSize paperSize) noexcept : m_paperSize(paperSize) { }

    /// PrintDialog.getPrintSettings(): new settings of the paper @p defaultPaperSize with the
    /// stored values that parse put in (a colour that is absent or unparsable keeps its default,
    /// and so does an unknown paper size or orientation name).
    [[nodiscard]] static PrintSettings fromPreferences(const Preferences& prefs,
                                                       PaperSize          defaultPaperSize);

    /// PrintDialog.setPrintSettings(): stores all four settings (putColor(), putEnum()).
    void storeTo(Preferences& prefs) const;

    [[nodiscard]] constexpr const Color& getTemplateFillColor() const noexcept
    {
        return m_templateFillColor;
    }
    constexpr void setTemplateFillColor(const Color& color) noexcept
    {
        m_templateFillColor = color;
    }
    [[nodiscard]] constexpr const Color& getTemplateBorderColor() const noexcept
    {
        return m_templateBorderColor;
    }
    constexpr void setTemplateBorderColor(const Color& color) noexcept
    {
        m_templateBorderColor = color;
    }
    [[nodiscard]] constexpr PaperSize getPaperSize() const noexcept { return m_paperSize; }
    constexpr void setPaperSize(PaperSize paperSize) noexcept { m_paperSize = paperSize; }
    [[nodiscard]] constexpr PaperOrientation getPaperOrientation() const noexcept
    {
        return m_paperOrientation;
    }
    constexpr void setPaperOrientation(PaperOrientation orientation) noexcept
    {
        m_paperOrientation = orientation;
    }

    /// The page the templates are laid out on: the paper's size in its orientation
    /// (PrintController.getSize(): orientation.orient(paperSize.getSize())).
    [[nodiscard]] PageSize getPageSize() const noexcept;

    [[nodiscard]] constexpr bool operator==(const PrintSettings&) const noexcept = default;

private:
    Color            m_templateFillColor{kDefaultTemplateFillColor};
    Color            m_templateBorderColor{kDefaultTemplateBorderColor};
    PaperSize        m_paperSize;
    PaperOrientation m_paperOrientation{PaperOrientation::PORTRAIT};
};

}  // namespace QtRocket
