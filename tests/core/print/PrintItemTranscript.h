#pragma once

// The drawing calls of OpenRocket's print templates as the print-templates scout's Java probe
// recorded them (its RecordingGraphics: the scouting run of Milestone 8; the probes of
// tools/openrocket-print/probes print the same notation with the same recorder,
// tools/openrocket-print/probes/shared/RecordingGraphics.java), and their comparison with
// QtRocket's PrintItems. One call is one line:
//   draw w=1 cap=2 join=0 color=0,0,0 : M 0.5669,283.4643 L 0.5712,280.315 ... Z
//   draw w=1 cap=0 join=0 dash=[4]@0 color=0,0,0 : M 0,35 L 35,0 L 109,0 L 144,35
//   fill w=1 cap=2 join=0 color=192,192,192 : M 65.1969,32.5984 C 65.1969,50.602 ... Z
//   line w=1 cap=2 join=0 color=0,0,0 : M 27,32 L 37,32
//   text "in  cm" at 6,40 rot=0 font=sanserif/0/10 awtWidth=29 awtHeight=14 color=0,0,0
// draw, line (Graphics.drawLine()) and drawPolygon are a STROKE, fill, fillPolygon and fillRect a
// FILL (the pen of a fill is not compared), text a TEXT (its string, origin, size and rotation in
// degrees; the AWT metrics are not compared, but place an aligned text: a RIGHT or
// HALF_LINE_BELOW TEXT, which the GUI measures, matches when its anchor is where Java measured it
// from, the transcript's position plus awtWidth and minus awtHeight / 2). Coordinates and stroke
// widths (floats) are printed with at most 4 decimals, so they match within kTranscriptTolerance;
// integers and the colour match exactly.
//
// The golden family print-templates (tools/openrocket-print, PrintTemplatesGoldens.h) writes the
// same calls at full precision (Double.toString()) with four more fields, each compared where a
// line has it: "miter=" a STROKE's miter limit, "wind=EVEN_ODD" or "wind=NON_ZERO" a shape's
// winding rule (compared for a FILL, whose cover it decides), "rad=" a text's rotation in radians
// (in place of "rot="), and "align=<LEFT|RIGHT>/<BASELINE|HALF_LINE_BELOW>" a text's alignments,
// whose "at" is then the anchor, the item's origin, without AWT metrics:
//   draw w=1.0 cap=2 join=0 miter=10.0 color=0,0,0 wind=NON_ZERO : M 0.5669291700347401,... Z
//   text "Front" at 151.0,1013.0 align=RIGHT/HALF_LINE_BELOW rad=0.0 font=sanserif/0/12.0 ...

#include <span>
#include <string_view>

#include <gtest/gtest.h>

#include "QtRocket/print/PrintItem.h"

namespace QtRocket::Test
{

/// How far a coordinate may be from the transcript's: half a unit of its fourth decimal, which
/// it rounds to, and a little for the last bits of the value it rounded.
inline constexpr double kTranscriptTolerance = 5e-5 + 1e-9;

/// Success when @p item is the drawing call @p line of the transcript, else a failure that names
/// the first difference and shows both.
[[nodiscard]] ::testing::AssertionResult itemMatchesTranscript(
    const PrintItem& item, std::string_view line, double tolerance = kTranscriptTolerance);

/// Success when @p items are the calls @p lines, as many and each in turn
/// (itemMatchesTranscript()).
[[nodiscard]] ::testing::AssertionResult itemsMatchTranscript(
    std::span<const PrintItem> items, std::span<const std::string_view> lines,
    double tolerance = kTranscriptTolerance);

/// Success when @p actual are @p expected but for coordinates (the paths' points, the texts'
/// origins) within @p tolerance of each other: the same kinds, pens, colours and texts, and paths
/// of the same segment types. For a drawing that differs only by the rounding of its
/// coordinates (a part at an offset against its drawing at the origin, moved).
[[nodiscard]] ::testing::AssertionResult itemsNear(std::span<const PrintItem> actual,
                                                   std::span<const PrintItem> expected,
                                                   double                     tolerance);

}  // namespace QtRocket::Test
