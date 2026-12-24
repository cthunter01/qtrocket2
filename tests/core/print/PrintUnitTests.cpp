#include "QtRocket/print/PrintUnit.h"

#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>

#include <gtest/gtest.h>

namespace
{

using QtRocket::convert;
using QtRocket::kAllPrintUnits;
using QtRocket::PrintUnit;
using QtRocket::printUnitName;
using QtRocket::toCentis;
using QtRocket::toInches;
using QtRocket::toMeters;
using QtRocket::toMillis;
using QtRocket::toPoints;

// ------------------------------------------------------------------ the ported JUnit tests

// Port of PrintUnitTest.testToMillis (swing/src/test/java/info/openrocket/swing/gui/print).
TEST(PrintUnit, ToMillis)
{
    EXPECT_NEAR(25.400000, toMillis(PrintUnit::INCHES, 1), 0.00001);
    EXPECT_NEAR(1, toInches(PrintUnit::MILLIMETERS, toMillis(PrintUnit::INCHES, 1)), 0.000001);
}

// Port of PrintUnitTest.testToCentis.
TEST(PrintUnit, ToCentis)
{
    EXPECT_NEAR(4, toMeters(PrintUnit::CENTIMETERS, toCentis(PrintUnit::METERS, 4)), 0.000001);
    EXPECT_NEAR(4, toPoints(PrintUnit::CENTIMETERS, toCentis(PrintUnit::POINTS, 4)), 0.000001);
}

// Port of PrintUnitTest.testToPoints.
TEST(PrintUnit, ToPoints)
{
    EXPECT_NEAR(1, toInches(PrintUnit::POINTS, 72), 0.00001);
    EXPECT_NEAR(25.4, toMillis(PrintUnit::POINTS, 72), 0.00001);
    EXPECT_NEAR(1, toPoints(PrintUnit::MILLIMETERS, toMillis(PrintUnit::POINTS, 1)), 0.000001);

    EXPECT_NEAR(28.3464567, toPoints(PrintUnit::CENTIMETERS, 1), 0.000001);
}

// ------------------------------------------------------------------------- QtRocket's own

TEST(PrintUnit, ConstantsAreJavas)
{
    // Java's Double.toString of the constants (the probe print-foundation of
    // tools/openrocket-print/probes).
    EXPECT_EQ(QtRocket::kPrintInchesPerMm, 0.0393700787);
    EXPECT_EQ(QtRocket::kPrintFeetPerMm, 0.0032808398916666665);
    EXPECT_EQ(QtRocket::kPrintMmPerInch, 25.400000025908);
    EXPECT_EQ(QtRocket::kPrintTen, 10);
    EXPECT_EQ(QtRocket::kPrintPointsPerInch, 72);
}

TEST(PrintUnit, AMetreIsJavasNumberOfPoints)
{
    // ((((1 * 0.0393700787) * 10) * 10) * 10) * 72, not 72 / 0.0254 = 2834.645669291339: every
    // template is sized with it, and the integer sizes the layout works with follow from it.
    EXPECT_EQ(toPoints(PrintUnit::METERS, 1), 2834.6456664);
    EXPECT_NE(toPoints(PrintUnit::METERS, 1), 72 / 0.0254);
}

TEST(PrintUnit, NamesAreJavas)
{
    const std::array<std::string, 6> names{"FOOT",        "INCHES", "MILLIMETERS",
                                           "CENTIMETERS", "METERS", "POINTS"};
    for (std::size_t i = 0; i < kAllPrintUnits.size(); ++i)
    {
        EXPECT_EQ(printUnitName(kAllPrintUnits.at(i)), names.at(i));
    }
}

/// One unit's conversions of one length as Java gives them.
struct UnitCase
{
    PrintUnit unit;
    double    length;
    /// toInches, toMillis, toCentis, toMeters and toPoints.
    std::array<double, 5> conversions;
    /// convert(length, FOOT), ..., convert(length, POINTS), in kAllPrintUnits' order.
    std::array<double, 6> converted;
};

// Every value below was printed by OpenRocket's PrintUnit (JDK 17, Double.toString; the probe
// print-foundation of tools/openrocket-print/probes). Only multiplications and divisions make them,
// so they are compared bit for bit, signed zeros included.
// PINS-BEGIN (print-foundation/probe/PrintFoundationProbe.java)
constexpr std::array<UnitCase, 66> kUnitCases{{
    {.unit        = PrintUnit::FOOT,
     .length      = 0.0,
     .conversions = {0.0, 0.0, 0.0, 0.0, 0.0},
     .converted   = {0.0, 0.0, 0.0, 0.0, 0.0, 0.0}},
    {.unit        = PrintUnit::FOOT,
     .length      = -0.0,
     .conversions = {-0.0, -0.0, -0.0, -0.0, -0.0},
     .converted   = {-0.0, -0.0, -0.0, -0.0, -0.0, -0.0}},
    {.unit        = PrintUnit::FOOT,
     .length      = 1.0,
     .conversions = {12.0, 304.800000310896, 30.480000031089606, 0.30480000031089605, 864.0},
     .converted   = {1.0, 0.08333333333333333, 0.0032808398916666665, 0.03280839891666667,
                     3.2808398916666666, 0.0011574074074074073}},
    {.unit        = PrintUnit::FOOT,
     .length      = 72.0,
     .conversions = {864.0, 21945.60002238451, 2194.5600022384515, 21.945600022384514, 62208.0},
     .converted = {72.0, 6.0, 0.23622047219999998, 2.362204722, 236.2204722, 0.08333333333333333}},
    {.unit        = PrintUnit::FOOT,
     .length      = 0.0254,
     .conversions = {0.30479999999999996, 7.741920007896758, 0.7741920007896759,
                     0.007741920007896759, 21.9456},
     .converted   = {0.025399999999999995, 0.0021166666666666664, 8.333333324833333E-5,
                     8.333333324833333E-4, 0.08333333324833334, 2.9398148148148146E-5}},
    {.unit        = PrintUnit::FOOT,
     .length      = 0.05,
     .conversions = {0.6000000000000001, 15.240000015544801, 1.5240000015544803,
                     0.015240000015544803, 43.2},
     .converted   = {0.05000000000000001, 0.004166666666666667, 1.6404199458333333E-4,
                     0.0016404199458333335, 0.16404199458333335, 5.787037037037037E-5}},
    {.unit        = PrintUnit::FOOT,
     .length      = 0.1234567,
     .conversions = {1.4814804000000001, 37.629602198382194, 3.76296021983822, 0.037629602198382205,
                     106.6665888},
     .converted   = {0.12345670000000002, 0.010288058333333334, 4.0504166625352417E-4,
                     0.004050416662535241, 0.4050416662535241, 1.428896990740741E-4}},
    {.unit        = PrintUnit::FOOT,
     .length      = 3.5,
     .conversions = {42.0, 1066.800001088136, 106.68000010881362, 1.0668000010881362, 3024.0},
     .converted   = {3.5, 0.2916666666666667, 0.011482939620833334, 0.11482939620833334,
                     11.482939620833335, 0.004050925925925926}},
    {.unit        = PrintUnit::FOOT,
     .length      = -2.25,
     .conversions = {-27.0, -685.800000699516, -68.58000006995161, -0.6858000006995161, -1944.0},
     .converted   = {-2.25, -0.1875, -0.007381889756249999, -0.0738188975625, -7.38188975625,
                     -0.0026041666666666665}},
    {.unit        = PrintUnit::FOOT,
     .length      = 1.0E-9,
     .conversions = {1.2000000000000002E-8, 3.04800000310896E-7, 3.048000003108961E-8,
                     3.0480000031089606E-10, 8.640000000000001E-7},
     .converted   = {1.0E-9, 8.333333333333334E-11, 3.2808398916666666E-12, 3.2808398916666666E-11,
                     3.2808398916666665E-9, 1.1574074074074076E-12}},
    {.unit        = PrintUnit::FOOT,
     .length      = 12345.678,
     .conversions = {148148.136, 3762962.658238222, 376296.26582382224, 3762.9626582382225,
                     1.0666665792E7},
     .converted   = {12345.678, 1028.8065, 40.50419287207155, 405.0419287207155, 40504.192872071544,
                     14.288979166666666}},
    {.unit        = PrintUnit::INCHES,
     .length      = 0.0,
     .conversions = {0.0, 0.0, 0.0, 0.0, 0.0},
     .converted   = {0.0, 0.0, 0.0, 0.0, 0.0, 0.0}},
    {.unit        = PrintUnit::INCHES,
     .length      = -0.0,
     .conversions = {-0.0, -0.0, -0.0, -0.0, -0.0},
     .converted   = {-0.0, -0.0, -0.0, -0.0, -0.0, -0.0}},
    {.unit        = PrintUnit::INCHES,
     .length      = 1.0,
     .conversions = {1.0, 25.400000025908, 2.5400000025908, 0.025400000025908, 72.0},
     .converted   = {12.0, 1.0, 0.0393700787, 0.393700787, 39.3700787, 0.013888888888888888}},
    {.unit        = PrintUnit::INCHES,
     .length      = 72.0,
     .conversions = {72.0, 1828.800001865376, 182.88000018653761, 1.828800001865376, 5184.0},
     .converted   = {864.0, 72.0, 2.8346456663999997, 28.346456663999998, 2834.6456663999998, 1.0}},
    {.unit        = PrintUnit::INCHES,
     .length      = 0.0254,
     .conversions = {0.0254, 0.6451600006580632, 0.06451600006580632, 6.451600006580632E-4, 1.8288},
     .converted   = {0.30479999999999996, 0.0254, 9.9999999898E-4, 0.0099999999898, 0.99999999898,
                     3.5277777777777776E-4}},
    {.unit        = PrintUnit::INCHES,
     .length      = 0.05,
     .conversions = {0.05, 1.2700000012954, 0.12700000012954002, 0.0012700000012954, 3.6},
     .converted   = {0.6000000000000001, 0.05, 0.001968503935, 0.019685039350000003,
                     1.9685039350000002, 6.944444444444445E-4}},
    {.unit        = PrintUnit::INCHES,
     .length      = 0.1234567,
     .conversions = {0.1234567, 3.1358001831985165, 0.3135800183198516, 0.003135800183198516,
                     8.8888824},
     .converted   = {1.4814804000000001, 0.1234567, 0.00486049999504229, 0.048604999950422896,
                     4.860499995042289, 0.001714676388888889}},
    {.unit        = PrintUnit::INCHES,
     .length      = 3.5,
     .conversions = {3.5, 88.900000090678, 8.8900000090678, 0.088900000090678, 252.0},
     .converted   = {42.0, 3.5, 0.13779527545, 1.3779527545, 137.79527545000002,
                     0.04861111111111111}},
    {.unit        = PrintUnit::INCHES,
     .length      = -2.25,
     .conversions = {-2.25, -57.150000058293, -5.7150000058293005, -0.057150000058293, -162.0},
     .converted   = {-27.0, -2.25, -0.08858267707499999, -0.8858267707499999, -88.58267707499999,
                     -0.03125}},
    {.unit        = PrintUnit::INCHES,
     .length      = 1.0E-9,
     .conversions = {1.0E-9, 2.5400000025908004E-8, 2.5400000025908003E-9, 2.5400000025908002E-11,
                     7.200000000000001E-8},
     .converted   = {1.2000000000000002E-8, 1.0E-9, 3.93700787E-11, 3.9370078699999996E-10,
                     3.93700787E-8, 1.388888888888889E-11}},
    {.unit        = PrintUnit::INCHES,
     .length      = 12345.678,
     .conversions = {12345.678, 313580.2215198518, 31358.022151985184, 313.5802215198518,
                     888888.816},
     .converted = {148148.136, 12345.678, 486.05031446485856, 4860.5031446485855, 486050.3144648585,
                   171.46775}},
    {.unit        = PrintUnit::MILLIMETERS,
     .length      = 0.0,
     .conversions = {0.0, 0.0, 0.0, 0.0, 0.0},
     .converted   = {0.0, 0.0, 0.0, 0.0, 0.0, 0.0}},
    {.unit        = PrintUnit::MILLIMETERS,
     .length      = -0.0,
     .conversions = {-0.0, -0.0, -0.0, -0.0, -0.0},
     .converted   = {-0.0, -0.0, -0.0, -0.0, -0.0, -0.0}},
    {.unit        = PrintUnit::MILLIMETERS,
     .length      = 1.0,
     .conversions = {0.0393700787, 1.0, 0.1, 0.001, 2.8346456663999997},
     .converted   = {304.800000310896, 25.400000025908, 1.0, 10.0, 1000.0, 0.35277777813761113}},
    {.unit        = PrintUnit::MILLIMETERS,
     .length      = 72.0,
     .conversions = {2.8346456663999997, 72.0, 7.2, 0.072, 204.09448798079998},
     .converted = {21945.60002238451, 1828.800001865376, 72.0, 720.0, 72000.0, 25.400000025908003}},
    {.unit        = PrintUnit::MILLIMETERS,
     .length      = 0.0254,
     .conversions = {9.9999999898E-4, 0.0254, 0.0025399999999999997, 2.5399999999999997E-5,
                     0.07199999992656},
     .converted   = {7.741920007896758, 0.6451600006580632, 0.0254, 0.254, 25.4,
                     0.008960555564695322}},
    {.unit        = PrintUnit::MILLIMETERS,
     .length      = 0.05,
     .conversions = {0.001968503935, 0.05, 0.005, 5.0E-5, 0.14173228332},
     .converted   = {15.240000015544801, 1.2700000012954, 0.05, 0.5, 50.0, 0.01763888890688056}},
    {.unit        = PrintUnit::MILLIMETERS,
     .length      = 0.1234567,
     .conversions = {0.00486049999504229, 0.1234567, 0.01234567, 1.234567E-4, 0.34995599964304486},
     .converted   = {37.629602198382194, 3.1358001831985165, 0.1234567, 1.234567, 123.4567,
                     0.04355278032220162}},
    {.unit        = PrintUnit::MILLIMETERS,
     .length      = 3.5,
     .conversions = {0.13779527545, 3.5, 0.35, 0.0035, 9.9212598324},
     .converted   = {1066.800001088136, 88.900000090678, 3.5, 35.0, 3500.0, 1.234722223481639}},
    {.unit        = PrintUnit::MILLIMETERS,
     .length      = -2.25,
     .conversions = {-0.08858267707499999, -2.25, -0.225, -0.00225, -6.3779527493999995},
     .converted   = {-685.800000699516, -57.150000058293, -2.25, -22.5, -2250.0,
                     -0.7937500008096251}},
    {.unit        = PrintUnit::MILLIMETERS,
     .length      = 1.0E-9,
     .conversions = {3.93700787E-11, 1.0E-9, 1.0E-10, 1.0E-12, 2.8346456664E-9},
     .converted   = {3.04800000310896E-7, 2.5400000025908004E-8, 1.0E-9, 1.0E-8, 1.0E-6,
                     3.5277777813761116E-10}},
    {.unit        = PrintUnit::MILLIMETERS,
     .length      = 12345.678,
     .conversions = {486.05031446485856, 12345.678, 1234.5678, 12.345678, 34995.62264146982},
     .converted   = {3762962.658238222, 313580.2215198518, 12345.678, 123456.78, 1.2345678E7,
                     4355.280854442387}},
    {.unit        = PrintUnit::CENTIMETERS,
     .length      = 0.0,
     .conversions = {0.0, 0.0, 0.0, 0.0, 0.0},
     .converted   = {0.0, 0.0, 0.0, 0.0, 0.0, 0.0}},
    {.unit        = PrintUnit::CENTIMETERS,
     .length      = -0.0,
     .conversions = {-0.0, -0.0, -0.0, -0.0, -0.0},
     .converted   = {-0.0, -0.0, -0.0, -0.0, -0.0, -0.0}},
    {.unit        = PrintUnit::CENTIMETERS,
     .length      = 1.0,
     .conversions = {0.393700787, 10.0, 1.0, 0.01, 28.346456664},
     .converted   = {30.480000031089606, 2.5400000025908, 0.1, 1.0, 100.0, 0.03527777781376111}},
    {.unit        = PrintUnit::CENTIMETERS,
     .length      = 72.0,
     .conversions = {28.346456663999998, 720.0, 72.0, 0.72, 2040.9448798079998},
     .converted = {2194.5600022384515, 182.88000018653761, 7.2, 72.0, 7200.0, 2.5400000025908005}},
    {.unit        = PrintUnit::CENTIMETERS,
     .length      = 0.0254,
     .conversions = {0.0099999999898, 0.254, 0.0254, 2.54E-4, 0.7199999992656},
     .converted   = {0.7741920007896759, 0.06451600006580632, 0.0025399999999999997, 0.0254, 2.54,
                     8.960555564695322E-4}},
    {.unit        = PrintUnit::CENTIMETERS,
     .length      = 0.05,
     .conversions = {0.019685039350000003, 0.5, 0.05, 5.0E-4, 1.4173228332},
     .converted   = {1.5240000015544803, 0.12700000012954002, 0.005, 0.05, 5.0,
                     0.0017638888906880558}},
    {.unit        = PrintUnit::CENTIMETERS,
     .length      = 0.1234567,
     .conversions = {0.048604999950422896, 1.234567, 0.1234567, 0.001234567, 3.4995599964304485},
     .converted   = {3.76296021983822, 0.3135800183198516, 0.01234567, 0.1234567, 12.34567,
                     0.004355278032220162}},
    {.unit        = PrintUnit::CENTIMETERS,
     .length      = 3.5,
     .conversions = {1.3779527545, 35.0, 3.5, 0.035, 99.21259832400001},
     .converted   = {106.68000010881362, 8.8900000090678, 0.35, 3.5, 350.0, 0.12347222234816391}},
    {.unit        = PrintUnit::CENTIMETERS,
     .length      = -2.25,
     .conversions = {-0.8858267707499999, -22.5, -2.25, -0.0225, -63.77952749399999},
     .converted   = {-68.58000006995161, -5.7150000058293005, -0.225, -2.25, -225.0,
                     -0.07937500008096252}},
    {.unit        = PrintUnit::CENTIMETERS,
     .length      = 1.0E-9,
     .conversions = {3.9370078699999996E-10, 1.0E-8, 1.0E-9, 1.0000000000000001E-11,
                     2.8346456663999997E-8},
     .converted   = {3.048000003108961E-8, 2.5400000025908003E-9, 1.0E-10, 1.0E-9, 1.0E-7,
                     3.5277777813761116E-11}},
    {.unit        = PrintUnit::CENTIMETERS,
     .length      = 12345.678,
     .conversions = {4860.5031446485855, 123456.78, 12345.678, 123.45678, 349956.2264146982},
     .converted   = {376296.26582382224, 31358.022151985184, 1234.5678, 12345.678, 1234567.8,
                     435.5280854442387}},
    {.unit        = PrintUnit::METERS,
     .length      = 0.0,
     .conversions = {0.0, 0.0, 0.0, 0.0, 0.0},
     .converted   = {0.0, 0.0, 0.0, 0.0, 0.0, 0.0}},
    {.unit        = PrintUnit::METERS,
     .length      = -0.0,
     .conversions = {-0.0, -0.0, -0.0, -0.0, -0.0},
     .converted   = {-0.0, -0.0, -0.0, -0.0, -0.0, -0.0}},
    {.unit        = PrintUnit::METERS,
     .length      = 1.0,
     .conversions = {39.3700787, 1000.0, 100.0, 1.0, 2834.6456664},
     .converted = {0.30480000031089605, 0.025400000025908, 0.001, 0.01, 1.0, 3.527777781376111E-4}},
    {.unit        = PrintUnit::METERS,
     .length      = 72.0,
     .conversions = {2834.6456663999998, 72000.0, 7200.0, 72.0, 204094.48798079998},
     .converted = {21.945600022384514, 1.828800001865376, 0.072, 0.72, 72.0, 0.025400000025908004}},
    {.unit        = PrintUnit::METERS,
     .length      = 0.0254,
     .conversions = {0.99999999898, 25.4, 2.54, 0.0254, 71.99999992656001},
     .converted   = {0.007741920007896759, 6.451600006580632E-4, 2.5399999999999997E-5, 2.54E-4,
                     0.0254, 8.960555564695321E-6}},
    {.unit        = PrintUnit::METERS,
     .length      = 0.05,
     .conversions = {1.9685039350000002, 50.0, 5.0, 0.05, 141.73228332000002},
     .converted   = {0.015240000015544803, 0.0012700000012954, 5.0E-5, 5.0E-4, 0.05,
                     1.763888890688056E-5}},
    {.unit        = PrintUnit::METERS,
     .length      = 0.1234567,
     .conversions = {4.860499995042289, 123.4567, 12.34567, 0.1234567, 349.95599964304483},
     .converted = {0.037629602198382205, 0.003135800183198516, 1.234567E-4, 0.001234567, 0.1234567,
                   4.355278032220162E-5}},
    {.unit        = PrintUnit::METERS,
     .length      = 3.5,
     .conversions = {137.79527545000002, 3500.0, 350.0, 3.5, 9921.259832400001},
     .converted   = {1.0668000010881362, 0.088900000090678, 0.0035, 0.035, 3.5,
                     0.0012347222234816392}},
    {.unit        = PrintUnit::METERS,
     .length      = -2.25,
     .conversions = {-88.58267707499999, -2250.0, -225.0, -2.25, -6377.952749399999},
     .converted   = {-0.6858000006995161, -0.057150000058293, -0.00225, -0.0225, -2.25,
                     -7.937500008096251E-4}},
    {.unit        = PrintUnit::METERS,
     .length      = 1.0E-9,
     .conversions = {3.93700787E-8, 1.0E-6, 1.0E-7, 1.0E-9, 2.8346456663999997E-6},
     .converted = {3.0480000031089606E-10, 2.5400000025908002E-11, 1.0E-12, 1.0000000000000001E-11,
                   1.0E-9, 3.5277777813761114E-13}},
    {.unit        = PrintUnit::METERS,
     .length      = 12345.678,
     .conversions = {486050.3144648585, 1.2345678E7, 1234567.8, 12345.678, 3.4995622641469814E7},
     .converted   = {3762.9626582382225, 313.5802215198518, 12.345678, 123.45678, 12345.678,
                     4.355280854442387}},
    {.unit        = PrintUnit::POINTS,
     .length      = 0.0,
     .conversions = {0.0, 0.0, 0.0, 0.0, 0.0},
     .converted   = {0.0, 0.0, 0.0, 0.0, 0.0, 0.0}},
    {.unit        = PrintUnit::POINTS,
     .length      = -0.0,
     .conversions = {-0.0, -0.0, -0.0, -0.0, -0.0},
     .converted   = {-0.0, -0.0, -0.0, -0.0, -0.0, -0.0}},
    {.unit        = PrintUnit::POINTS,
     .length      = 1.0,
     .conversions = {0.013888888888888888, 0.35277777813761113, 0.03527777781376111,
                     3.527777781376111E-4, 1.0},
     .converted   = {864.0, 72.0, 2.8346456663999997, 28.346456664, 2834.6456664, 1.0}},
    {.unit        = PrintUnit::POINTS,
     .length      = 72.0,
     .conversions = {1.0, 25.400000025908003, 2.5400000025908005, 0.025400000025908004, 72.0},
     .converted   = {62208.0, 5184.0, 204.09448798079998, 2040.9448798079998, 204094.48798079998,
                     72.0}},
    {.unit        = PrintUnit::POINTS,
     .length      = 0.0254,
     .conversions = {3.5277777777777776E-4, 0.008960555564695322, 8.960555564695322E-4,
                     8.960555564695321E-6, 0.0254},
     .converted = {21.9456, 1.8288, 0.07199999992656, 0.7199999992656, 71.99999992656001, 0.0254}},
    {.unit        = PrintUnit::POINTS,
     .length      = 0.05,
     .conversions = {6.944444444444445E-4, 0.01763888890688056, 0.0017638888906880558,
                     1.763888890688056E-5, 0.05},
     .converted   = {43.2, 3.6, 0.14173228332, 1.4173228332, 141.73228332000002, 0.05}},
    {.unit        = PrintUnit::POINTS,
     .length      = 0.1234567,
     .conversions = {0.001714676388888889, 0.04355278032220162, 0.004355278032220162,
                     4.355278032220162E-5, 0.1234567},
     .converted   = {106.6665888, 8.8888824, 0.34995599964304486, 3.4995599964304485,
                     349.95599964304483, 0.1234567}},
    {.unit        = PrintUnit::POINTS,
     .length      = 3.5,
     .conversions = {0.04861111111111111, 1.234722223481639, 0.12347222234816391,
                     0.0012347222234816392, 3.5},
     .converted   = {3024.0, 252.0, 9.9212598324, 99.21259832400001, 9921.259832400001, 3.5}},
    {.unit        = PrintUnit::POINTS,
     .length      = -2.25,
     .conversions = {-0.03125, -0.7937500008096251, -0.07937500008096252, -7.937500008096251E-4,
                     -2.25},
     .converted   = {-1944.0, -162.0, -6.3779527493999995, -63.77952749399999, -6377.952749399999,
                     -2.25}},
    {.unit        = PrintUnit::POINTS,
     .length      = 1.0E-9,
     .conversions = {1.388888888888889E-11, 3.5277777813761116E-10, 3.5277777813761116E-11,
                     3.5277777813761114E-13, 1.0E-9},
     .converted   = {8.640000000000001E-7, 7.200000000000001E-8, 2.8346456664E-9,
                     2.8346456663999997E-8, 2.8346456663999997E-6, 1.0E-9}},
    {.unit        = PrintUnit::POINTS,
     .length      = 12345.678,
     .conversions = {171.46775, 4355.280854442387, 435.5280854442387, 4.355280854442387, 12345.678},
     .converted   = {1.0666665792E7, 888888.816, 34995.62264146982, 349956.2264146982,
                     3.4995622641469814E7, 12345.678}},
}};
// PINS-END

/// Success when @p actual is @p expected bit for bit (a -0.0 is not a 0.0).
[[nodiscard]] ::testing::AssertionResult sameDoubleAsJava(double actual, double expected)
{
    if (std::bit_cast<std::uint64_t>(actual) == std::bit_cast<std::uint64_t>(expected))
    {
        return ::testing::AssertionSuccess();
    }
    return ::testing::AssertionFailure() << actual << " is not Java's " << expected;
}

/// Checks the five conversions of @p c against Java's.
void expectConversionsOfCaseAsJava(const UnitCase& c)
{
    EXPECT_TRUE(sameDoubleAsJava(toInches(c.unit, c.length), c.conversions[0]));
    EXPECT_TRUE(sameDoubleAsJava(toMillis(c.unit, c.length), c.conversions[1]));
    EXPECT_TRUE(sameDoubleAsJava(toCentis(c.unit, c.length), c.conversions[2]));
    EXPECT_TRUE(sameDoubleAsJava(toMeters(c.unit, c.length), c.conversions[3]));
    EXPECT_TRUE(sameDoubleAsJava(toPoints(c.unit, c.length), c.conversions[4]));
}

/// Checks c.unit.convert(c.length, from) for every unit from against Java's.
void expectConvertsOfCaseAsJava(const UnitCase& c)
{
    for (std::size_t i = 0; i < kAllPrintUnits.size(); ++i)
    {
        EXPECT_TRUE(
            sameDoubleAsJava(convert(c.unit, c.length, kAllPrintUnits.at(i)), c.converted.at(i)))
            << "convert from " << printUnitName(kAllPrintUnits.at(i));
    }
}

/// Checks every conversion of @p cases against Java's.
void expectConversionsAsJava(std::span<const UnitCase> cases)
{
    for (const UnitCase& c : cases)
    {
        SCOPED_TRACE(std::string(printUnitName(c.unit)) + " " + std::to_string(c.length));
        expectConversionsOfCaseAsJava(c);
        expectConvertsOfCaseAsJava(c);
    }
}

TEST(PrintUnit, EveryConversionIsJavasToTheLastBit)
{
    expectConversionsAsJava(kUnitCases);
}

}  // namespace
