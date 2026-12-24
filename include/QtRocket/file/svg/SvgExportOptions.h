#pragma once

#include "QtRocket/util/Color.h"

namespace QtRocket
{

/// How the SVG parts export draws its outlines (OpenRocket's core file/svg/export/SVGExportOptions,
/// named after the CsvExport precedent): an immutable value of the stroke colour and width, the
/// centre crosshair of a tube's back view (on or off, its colour and the length of one of its
/// lines), the component names below the parts (on or off, their colour) and the spacing between
/// the parts. These are what the eight SVG preferences hold (Preferences' getSvgStrokeColor() to
/// getSvgPartSpacing(), the keys "SVGStrokeColor" to "SVGPartSpacing"): the callers read and
/// store them there, as OpenRocket's options dialog does, never this class.
///
/// The constructors are Java's: the shorter ones default the crosshair to ON (the dialog's
/// preference defaults it to off, so a caller that wants the dialog's defaults passes them all),
/// the crosshair's and the labels' colour to the stroke colour, the crosshair size to 2 mm, the
/// labels to on and the part spacing to 0.01 m. Each with*() gives a copy with one value
/// replaced; the values are taken as they are (no range check, as in Java).
///
/// Differences from Java, none of which changes a value: a colour is a QtRocket Color (Java's AWT
/// Color, never null here, so the constructor has no null check to fail; its alpha is kept and
/// never written, as Java's); the type is copyable and comparable with ==, where Java's class has
/// neither equals() nor clone().
class SvgExportOptions
{
public:
    /// The crosshair size of the shorter constructors, in mm.
    static constexpr double kDefaultCrosshairSizeMm = 2.0;
    /// The part spacing of the shorter constructors, in m.
    static constexpr double kDefaultPartSpacingM = 0.01;

    /// Java's SVGExportOptions(strokeColor, strokeWidthMm): the crosshair on, in the stroke
    /// colour, 2 mm; the labels on, in the stroke colour; the parts 0.01 m apart.
    SvgExportOptions(const Color& strokeColor, double strokeWidthMm);

    /// Java's SVGExportOptions(strokeColor, strokeWidthMm, drawCrosshair): the rest as above.
    SvgExportOptions(const Color& strokeColor, double strokeWidthMm, bool drawCrosshair);

    /// Java's SVGExportOptions(strokeColor, strokeWidthMm, drawCrosshair, crosshairColor).
    SvgExportOptions(const Color& strokeColor, double strokeWidthMm, bool drawCrosshair,
                     const Color& crosshairColor);

    /// Java's SVGExportOptions(strokeColor, strokeWidthMm, drawCrosshair, crosshairColor,
    /// crosshairSizeMm, showLabels): the labels in the stroke colour, the parts 0.01 m apart.
    SvgExportOptions(const Color& strokeColor, double strokeWidthMm, bool drawCrosshair,
                     const Color& crosshairColor, double crosshairSizeMm, bool showLabels);

    /// Java's SVGExportOptions(..., showLabels, labelColor): the parts 0.01 m apart.
    SvgExportOptions(const Color& strokeColor, double strokeWidthMm, bool drawCrosshair,
                     const Color& crosshairColor, double crosshairSizeMm, bool showLabels,
                     const Color& labelColor);

    /// Java's full constructor: every value given.
    SvgExportOptions(const Color& strokeColor, double strokeWidthMm, bool drawCrosshair,
                     const Color& crosshairColor, double crosshairSizeMm, bool showLabels,
                     const Color& labelColor, double partSpacingM);

    /// The colour of every outline.
    [[nodiscard]] const Color& getStrokeColor() const noexcept { return m_strokeColor; }
    /// The width of every outline and of the crosshair's lines, in mm.
    [[nodiscard]] double getStrokeWidthMm() const noexcept { return m_strokeWidthMm; }
    /// Whether a tube's back view gets a centre crosshair.
    [[nodiscard]] bool isDrawCrosshair() const noexcept { return m_drawCrosshair; }
    /// The colour of the crosshair.
    [[nodiscard]] const Color& getCrosshairColor() const noexcept { return m_crosshairColor; }
    /// The length of one full line of the crosshair, in mm.
    [[nodiscard]] double getCrosshairSizeMm() const noexcept { return m_crosshairSizeMm; }
    /// Whether each part gets its component's name below it.
    [[nodiscard]] bool isShowLabels() const noexcept { return m_showLabels; }
    /// The colour of the names.
    [[nodiscard]] const Color& getLabelColor() const noexcept { return m_labelColor; }
    /// The spacing between the parts and between their rows, in m.
    [[nodiscard]] double getPartSpacingM() const noexcept { return m_partSpacingM; }

    /// A copy with the stroke colour @p color.
    [[nodiscard]] SvgExportOptions withStrokeColor(const Color& color) const;
    /// A copy with the stroke width @p strokeWidth, in mm.
    [[nodiscard]] SvgExportOptions withStrokeWidth(double strokeWidth) const;
    /// A copy with the crosshair on or off.
    [[nodiscard]] SvgExportOptions withDrawCrosshair(bool drawCrosshair) const;
    /// A copy with the crosshair colour @p color.
    [[nodiscard]] SvgExportOptions withCrosshairColor(const Color& color) const;
    /// A copy with the crosshair size @p crosshairSizeMm, in mm.
    [[nodiscard]] SvgExportOptions withCrosshairSize(double crosshairSizeMm) const;
    /// A copy with the labels on or off.
    [[nodiscard]] SvgExportOptions withShowLabels(bool showLabels) const;
    /// A copy with the label colour @p color.
    [[nodiscard]] SvgExportOptions withLabelColor(const Color& color) const;
    /// A copy with the part spacing @p partSpacingM, in m.
    [[nodiscard]] SvgExportOptions withPartSpacing(double partSpacingM) const;

    /// Every value equal (doubles by ==, so a NaN is unequal to itself).
    [[nodiscard]] bool operator==(const SvgExportOptions&) const noexcept = default;

private:
    Color  m_strokeColor;
    double m_strokeWidthMm;
    bool   m_drawCrosshair;
    Color  m_crosshairColor;
    double m_crosshairSizeMm;
    bool   m_showLabels;
    Color  m_labelColor;
    double m_partSpacingM;
};

}  // namespace QtRocket
