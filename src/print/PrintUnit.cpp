#include "QtRocket/print/PrintUnit.h"

#include <string_view>

namespace QtRocket
{

namespace
{

// Java's long TEN and int POINTS_PER_INCH as the doubles they widen to in each expression, and
// TEN * TEN and TEN * TEN * TEN, which Java multiplies as longs before it widens them.
constexpr double kTen       = static_cast<double>(kPrintTen);
constexpr double kHundred   = static_cast<double>(kPrintTen * kPrintTen);
constexpr double kThousand  = static_cast<double>(kPrintTen * kPrintTen * kPrintTen);
constexpr double kPerInch   = kPrintPointsPerInch;
constexpr double kInchPerFt = 12;

}  // namespace

std::string_view printUnitName(PrintUnit unit) noexcept
{
    switch (unit)
    {
        case PrintUnit::FOOT:
            return "FOOT";
        case PrintUnit::INCHES:
            return "INCHES";
        case PrintUnit::MILLIMETERS:
            return "MILLIMETERS";
        case PrintUnit::CENTIMETERS:
            return "CENTIMETERS";
        case PrintUnit::METERS:
            return "METERS";
        case PrintUnit::POINTS:
            return "POINTS";
    }
    return "METERS";  // not reached: the switch covers every unit
}

double toInches(PrintUnit unit, double length) noexcept
{
    switch (unit)
    {
        case PrintUnit::FOOT:
            return length * kInchPerFt;
        case PrintUnit::INCHES:
            return length;
        case PrintUnit::MILLIMETERS:
            return length * kPrintInchesPerMm;
        case PrintUnit::CENTIMETERS:
            return length * kPrintInchesPerMm * kTen;
        case PrintUnit::METERS:
            return length * kPrintInchesPerMm * kTen * kTen * kTen;
        case PrintUnit::POINTS:
            return length / kPerInch;
    }
    return length;  // not reached
}

double toMillis(PrintUnit unit, double length) noexcept
{
    switch (unit)
    {
        case PrintUnit::FOOT:
            return length / kPrintFeetPerMm;
        case PrintUnit::INCHES:
            return length / kPrintInchesPerMm;
        case PrintUnit::MILLIMETERS:
            return length;
        case PrintUnit::CENTIMETERS:
            return length * kTen;
        case PrintUnit::METERS:
            return length * kTen * kTen * kTen;
        case PrintUnit::POINTS:
            return length / (kPerInch * kPrintInchesPerMm);
    }
    return length;  // not reached
}

double toCentis(PrintUnit unit, double length) noexcept
{
    switch (unit)
    {
        case PrintUnit::FOOT:
            return length / (kPrintFeetPerMm * kTen);
        case PrintUnit::INCHES:
            return length / (kPrintInchesPerMm * kTen);
        case PrintUnit::MILLIMETERS:
            return length / kTen;
        case PrintUnit::CENTIMETERS:
            return length;
        case PrintUnit::METERS:
            return length * kTen * kTen;
        case PrintUnit::POINTS:
            return toMillis(PrintUnit::POINTS, length) / kTen;
    }
    return length;  // not reached
}

double toMeters(PrintUnit unit, double length) noexcept
{
    switch (unit)
    {
        case PrintUnit::FOOT:
            return length / (kPrintFeetPerMm * kTen * kTen * kTen);
        case PrintUnit::INCHES:
            return length / (kPrintInchesPerMm * kTen * kTen * kTen);
        case PrintUnit::MILLIMETERS:
            return length / kThousand;
        case PrintUnit::CENTIMETERS:
            return length / kHundred;
        case PrintUnit::METERS:
            return length;
        case PrintUnit::POINTS:
            return toMillis(PrintUnit::POINTS, length) / kThousand;
    }
    return length;  // not reached
}

double toPoints(PrintUnit unit, double length) noexcept
{
    switch (unit)
    {
        case PrintUnit::FOOT:
            return length * kPerInch * kInchPerFt;
        case PrintUnit::INCHES:
            return length * kPerInch;
        case PrintUnit::MILLIMETERS:
        case PrintUnit::CENTIMETERS:
        case PrintUnit::METERS:
            // INCHES.toPoints(toInches(d))
            return toPoints(PrintUnit::INCHES, toInches(unit, length));
        case PrintUnit::POINTS:
            return length;
    }
    return length;  // not reached
}

double convert(PrintUnit unit, double sourceLength, PrintUnit sourceUnit) noexcept
{
    switch (unit)
    {
        case PrintUnit::FOOT:
            return toInches(sourceUnit, sourceLength) / kInchPerFt;
        case PrintUnit::INCHES:
            return toInches(sourceUnit, sourceLength);
        case PrintUnit::MILLIMETERS:
            return toMillis(sourceUnit, sourceLength);
        case PrintUnit::CENTIMETERS:
            return toCentis(sourceUnit, sourceLength);
        case PrintUnit::METERS:
            return toMeters(sourceUnit, sourceLength);
        case PrintUnit::POINTS:
            return toPoints(sourceUnit, sourceLength);
    }
    return sourceLength;  // not reached
}

}  // namespace QtRocket
