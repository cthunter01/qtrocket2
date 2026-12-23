#pragma once

#include <array>
#include <cstdint>
#include <string_view>

namespace QtRocket
{

/// The length units of printing (OpenRocket's Swing gui/print/PrintUnit): the conversions between
/// feet, inches, millimetres, centimetres, metres and PostScript points (72 per inch), with which
/// every template is drawn at 1:1 in points.
///
/// Java's enum has a method per conversion; here each is a free function taking the unit first,
/// toPoints(PrintUnit::METERS, length) for METERS.toPoints(length). Every conversion evaluates its
/// operations in Java's order with Java's constants (kInchesPerMm is truncated, 0.0393700787, so a
/// metre is 2834.6456664 points, not 72 / 0.0254 = 2834.6456692913...), so that a length gives
/// Java's double to the last bit: only multiplications and divisions, the same on every platform.
/// Java's TEN is a long: a product of TENs alone (TEN * TEN * TEN) is the integer 1000, while
/// d * TEN * TEN * TEN multiplies the double three times.
enum class PrintUnit
{
    FOOT,
    INCHES,
    MILLIMETERS,
    CENTIMETERS,
    METERS,
    POINTS,
};

/// Every unit, in declaration order (PrintUnit.values()).
inline constexpr std::array<PrintUnit, 6> kAllPrintUnits{
    PrintUnit::FOOT,        PrintUnit::INCHES, PrintUnit::MILLIMETERS,
    PrintUnit::CENTIMETERS, PrintUnit::METERS, PrintUnit::POINTS};

/// PrintUnit.INCHES_PER_MM: 0.0393700787, truncated.
inline constexpr double kPrintInchesPerMm = 0.0393700787;
/// PrintUnit.FEET_PER_MM: INCHES_PER_MM / 12.
inline constexpr double kPrintFeetPerMm = kPrintInchesPerMm / 12;
/// PrintUnit.MM_PER_INCH: 1.0 / INCHES_PER_MM (25.400000025908; OpenRocket uses it nowhere).
inline constexpr double kPrintMmPerInch = 1.0 / kPrintInchesPerMm;
/// PrintUnit.TEN, a Java long.
inline constexpr std::int64_t kPrintTen = 10;
/// PrintUnit.POINTS_PER_INCH, a Java int: PostScript points (and Java2D's user space units).
inline constexpr int kPrintPointsPerInch = 72;

/// Java's Enum.name(): "FOOT", "INCHES", "MILLIMETERS", "CENTIMETERS", "METERS" or "POINTS".
[[nodiscard]] std::string_view printUnitName(PrintUnit unit) noexcept;

/// @p length in @p unit as inches (Java's unit.toInches(length)).
[[nodiscard]] double toInches(PrintUnit unit, double length) noexcept;
/// @p length in @p unit as millimetres (unit.toMillis(length)).
[[nodiscard]] double toMillis(PrintUnit unit, double length) noexcept;
/// @p length in @p unit as centimetres (unit.toCentis(length)).
[[nodiscard]] double toCentis(PrintUnit unit, double length) noexcept;
/// @p length in @p unit as metres (unit.toMeters(length)).
[[nodiscard]] double toMeters(PrintUnit unit, double length) noexcept;
/// @p length in @p unit as PostScript points (unit.toPoints(length)): METERS gives
/// (((length * kPrintInchesPerMm) * 10) * 10) * 10 * 72, 2834.6456664 points per metre.
[[nodiscard]] double toPoints(PrintUnit unit, double length) noexcept;
/// @p sourceLength, a length in @p sourceUnit, in @p unit (Java's unit.convert(sourceLength,
/// sourceUnit)): sourceUnit.toInches(sourceLength) / 12 for FOOT, sourceUnit.toInches() for
/// INCHES, sourceUnit.toMillis() for MILLIMETERS, and so on.
[[nodiscard]] double convert(PrintUnit unit, double sourceLength, PrintUnit sourceUnit) noexcept;

}  // namespace QtRocket
