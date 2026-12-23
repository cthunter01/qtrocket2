#include "QtRocket/file/svg/SvgExportOptions.h"

#include "QtRocket/util/Color.h"

namespace QtRocket
{

SvgExportOptions::SvgExportOptions(const Color& strokeColor, double strokeWidthMm)
  : SvgExportOptions(strokeColor, strokeWidthMm, true, strokeColor, kDefaultCrosshairSizeMm, true,
                     strokeColor, kDefaultPartSpacingM)
{
}

SvgExportOptions::SvgExportOptions(const Color& strokeColor, double strokeWidthMm,
                                   bool drawCrosshair)
  : SvgExportOptions(strokeColor, strokeWidthMm, drawCrosshair, strokeColor,
                     kDefaultCrosshairSizeMm, true, strokeColor, kDefaultPartSpacingM)
{
}

SvgExportOptions::SvgExportOptions(const Color& strokeColor, double strokeWidthMm,
                                   bool drawCrosshair, const Color& crosshairColor)
  : SvgExportOptions(strokeColor, strokeWidthMm, drawCrosshair, crosshairColor,
                     kDefaultCrosshairSizeMm, true, strokeColor, kDefaultPartSpacingM)
{
}

SvgExportOptions::SvgExportOptions(const Color& strokeColor, double strokeWidthMm,
                                   bool drawCrosshair, const Color& crosshairColor,
                                   double crosshairSizeMm, bool showLabels)
  : SvgExportOptions(strokeColor, strokeWidthMm, drawCrosshair, crosshairColor, crosshairSizeMm,
                     showLabels, strokeColor, kDefaultPartSpacingM)
{
}

SvgExportOptions::SvgExportOptions(const Color& strokeColor, double strokeWidthMm,
                                   bool drawCrosshair, const Color& crosshairColor,
                                   double crosshairSizeMm, bool showLabels, const Color& labelColor)
  : SvgExportOptions(strokeColor, strokeWidthMm, drawCrosshair, crosshairColor, crosshairSizeMm,
                     showLabels, labelColor, kDefaultPartSpacingM)
{
}

SvgExportOptions::SvgExportOptions(const Color& strokeColor, double strokeWidthMm,
                                   bool drawCrosshair, const Color& crosshairColor,
                                   double crosshairSizeMm, bool showLabels, const Color& labelColor,
                                   double partSpacingM)
  : m_strokeColor(strokeColor),
    m_strokeWidthMm(strokeWidthMm),
    m_drawCrosshair(drawCrosshair),
    m_crosshairColor(crosshairColor),
    m_crosshairSizeMm(crosshairSizeMm),
    m_showLabels(showLabels),
    m_labelColor(labelColor),
    m_partSpacingM(partSpacingM)
{
}

SvgExportOptions SvgExportOptions::withStrokeColor(const Color& color) const
{
    return {color,        m_strokeWidthMm, m_drawCrosshair, m_crosshairColor, m_crosshairSizeMm,
            m_showLabels, m_labelColor,    m_partSpacingM};
}

SvgExportOptions SvgExportOptions::withStrokeWidth(double strokeWidth) const
{
    return {m_strokeColor,     strokeWidth,  m_drawCrosshair, m_crosshairColor,
            m_crosshairSizeMm, m_showLabels, m_labelColor,    m_partSpacingM};
}

SvgExportOptions SvgExportOptions::withDrawCrosshair(bool drawCrosshair) const
{
    return {m_strokeColor,     m_strokeWidthMm, drawCrosshair, m_crosshairColor,
            m_crosshairSizeMm, m_showLabels,    m_labelColor,  m_partSpacingM};
}

SvgExportOptions SvgExportOptions::withCrosshairColor(const Color& color) const
{
    return {m_strokeColor,     m_strokeWidthMm, m_drawCrosshair, color,
            m_crosshairSizeMm, m_showLabels,    m_labelColor,    m_partSpacingM};
}

SvgExportOptions SvgExportOptions::withCrosshairSize(double crosshairSizeMm) const
{
    return {m_strokeColor,   m_strokeWidthMm, m_drawCrosshair, m_crosshairColor,
            crosshairSizeMm, m_showLabels,    m_labelColor,    m_partSpacingM};
}

SvgExportOptions SvgExportOptions::withShowLabels(bool showLabels) const
{
    return {m_strokeColor,     m_strokeWidthMm, m_drawCrosshair, m_crosshairColor,
            m_crosshairSizeMm, showLabels,      m_labelColor,    m_partSpacingM};
}

SvgExportOptions SvgExportOptions::withLabelColor(const Color& color) const
{
    return {m_strokeColor,     m_strokeWidthMm, m_drawCrosshair, m_crosshairColor,
            m_crosshairSizeMm, m_showLabels,    color,           m_partSpacingM};
}

SvgExportOptions SvgExportOptions::withPartSpacing(double partSpacingM) const
{
    return {m_strokeColor,     m_strokeWidthMm, m_drawCrosshair, m_crosshairColor,
            m_crosshairSizeMm, m_showLabels,    m_labelColor,    partSpacingM};
}

}  // namespace QtRocket
