#include "QtRocket/simulation/customexpression/CustomExpression.h"

#include <bit>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/document/OpenRocketDocumentFactory.h"
#include "QtRocket/simulation/FlightDataBranch.h"
#include "QtRocket/simulation/FlightDataType.h"
#include "QtRocket/simulation/FlightDataTypeGroup.h"
#include "QtRocket/simulation/customexpression/CompiledCustomExpression.h"
#include "QtRocket/simulation/customexpression/CustomExpressionFlight.h"
#include "QtRocket/unit/Unit.h"
#include "QtRocket/unit/UnitGroup.h"
#include "simulation/customexpression/CustomExpressionParityCases.h"
#include "simulation/customexpression/CustomExpressionTestSupport.h"

// The tests of the value type: the four strings, equals(), toString() and getType(), with the
// values of the probe CustomExpressionProbe.java, sections A to D (probes/tier9a-document-d2);
// and the checks of the expression builder dialog (checkName(), checkSymbol(), checkUnit(),
// checkExpression(), checkAll()), with the port of OpenRocket's TestExpressions and a test of
// each fix of an OpenRocket bug among them, which fails on OpenRocket's verdict. The table of
// OpenRocket's verdicts (CustomExpressionParityCases.h) is compared whole in
// custom_expression_evaluation_golden_tests.cpp; the evaluation is CompiledCustomExpression's.
//
// getType() makes its types in the process-wide registry of FlightDataType. Every test here
// uses symbols of its own (prefix "qtrCx"), and the two cases that would change what a symbol
// other tests look up finds run in the child process of a death test. The checks register
// nothing (the document's getFlightDataTypes() registers the types of its expressions).

namespace
{

using QtRocket::CompiledCustomExpression;
using QtRocket::CustomExpression;
using QtRocket::CustomExpressionFlight;
using QtRocket::FlightDataBranch;
using QtRocket::FlightDataType;
using QtRocket::FlightDataTypeGroup;
using QtRocket::FlightDataTypeId;
using QtRocket::OpenRocketDocument;
using QtRocket::OpenRocketDocumentFactory;
using QtRocket::UnitGroupId;
using QtRocket::Test::kCustomExpressionSyntheticTimeStep;
using QtRocket::Test::newDocumentFlightDataTypes;
using QtRocket::Test::syntheticFlightBranch;

// A value type: Java's clone() is the copy.
static_assert(std::is_default_constructible_v<CustomExpression>);
static_assert(std::is_copy_constructible_v<CustomExpression>);
static_assert(std::is_copy_assignable_v<CustomExpression>);
static_assert(std::is_nothrow_move_constructible_v<CustomExpression>);

/// What getType() of an expression named @p name with the symbol @p symbol is expected to be: a
/// CUSTOM type of that name and symbol, not built in, saved under its name.
void expectCustomType(const FlightDataType& type, std::string_view name, std::string_view symbol)
{
    EXPECT_EQ(type.getName(), name);
    EXPECT_EQ(type.getSymbol(), symbol);
    EXPECT_EQ(type.getGroup(), FlightDataTypeGroup::CUSTOM);
    EXPECT_FALSE(type.isBuiltin());
    EXPECT_EQ(type.getSaveKey(), name);
}

/// getType() of an expression with an SI unit: the unit's group.
void expectSiType(const std::string& name, const std::string& symbol, const std::string& unit,
                  UnitGroupId units)
{
    const CustomExpression expression(name, symbol, unit, "1");
    const FlightDataType&  type = expression.getType();
    expectCustomType(type, name, symbol);
    EXPECT_EQ(type.getUnitGroupId(), units) << unit;
    EXPECT_EQ(&type.getUnitGroup(), &QtRocket::unitGroup(units)) << unit;
    // Java: "again same=true".
    EXPECT_EQ(&expression.getType(), &type);
    EXPECT_EQ(FlightDataType::findBySymbol(symbol), &type);
}

/// getType() of an expression whose unit is no SI unit: a fixed unit group of that text.
void expectFixedUnitType(const std::string& name, const std::string& symbol,
                         const std::string& unit)
{
    const CustomExpression expression(name, symbol, unit, "1");
    const FlightDataType&  type = expression.getType();
    expectCustomType(type, name, symbol);
    EXPECT_EQ(type.getUnitGroupId(), std::nullopt) << unit;
    EXPECT_EQ(type.getUnitGroup().getDefaultUnit().getUnit(), unit);
    EXPECT_EQ(type.getUnitGroup().toString(), "FixedUnitGroup:" + unit);
    EXPECT_EQ(&expression.getType(), &type);
}

TEST(CustomExpression, ANewExpressionIsFourEmptyStrings)
{
    // Java: new CustomExpression(doc): name='' symbol='' unit='' expression=''
    // toString=[Expression name= expression= unit=]
    const CustomExpression expression;
    EXPECT_EQ(expression.getName(), "");
    EXPECT_EQ(expression.getSymbol(), "");
    EXPECT_EQ(expression.getUnit(), "");
    EXPECT_EQ(expression.getExpressionString(), "");
    EXPECT_EQ(expression.toString(), "[Expression name= expression= unit=]");
}

TEST(CustomExpression, TheFourStringsOfTheConstructor)
{
    // Java: name='Kinetic energy' symbol='qtrKE' unit='J' expression='0.5*m*Vt^2'
    // toString=[Expression name=Kinetic energy expression=0.5*m*Vt^2 unit=J]
    const CustomExpression expression("Kinetic energy", "qtrKE", "J", "0.5*m*Vt^2");
    EXPECT_EQ(expression.getName(), "Kinetic energy");
    EXPECT_EQ(expression.getSymbol(), "qtrKE");
    EXPECT_EQ(expression.getUnit(), "J");
    EXPECT_EQ(expression.getExpressionString(), "0.5*m*Vt^2");
    // The symbol is not part of the text.
    EXPECT_EQ(expression.toString(),
              "[Expression name=Kinetic energy expression=0.5*m*Vt^2 unit=J]");
}

TEST(CustomExpression, TheSettersStoreWhatTheyAreGiven)
{
    // Java: after the setters: n2 s2 u2 x2 toString=[Expression name=n2 expression=x2 unit=u2]
    CustomExpression expression("Kinetic energy", "qtrKE", "J", "0.5*m*Vt^2");
    expression.setName("n2");
    EXPECT_EQ(expression.getName(), "n2");
    EXPECT_EQ(expression.getSymbol(), "qtrKE");
    expression.setSymbol("s2");
    EXPECT_EQ(expression.getSymbol(), "s2");
    EXPECT_EQ(expression.getUnit(), "J");
    expression.setUnit("u2");
    EXPECT_EQ(expression.getUnit(), "u2");
    EXPECT_EQ(expression.getExpressionString(), "0.5*m*Vt^2");
    expression.setExpression("x2");
    EXPECT_EQ(expression.getExpressionString(), "x2");
    EXPECT_EQ(expression.getName(), "n2");
    EXPECT_EQ(expression.toString(), "[Expression name=n2 expression=x2 unit=u2]");
}

TEST(CustomExpression, TheTextIsKeptAsItIs)
{
    // Nothing is parsed, trimmed or checked when the strings are set: what a file holds is what
    // a save writes back, whether or not OpenRocket could evaluate it (the checks are separate
    // functions the expression builder dialog calls).
    CustomExpression expression(" spaced name ", "s y m", " m ", " h[1:2] + (unbalanced ");
    EXPECT_EQ(expression.getName(), " spaced name ");
    EXPECT_EQ(expression.getSymbol(), "s y m");
    EXPECT_EQ(expression.getUnit(), " m ");
    EXPECT_EQ(expression.getExpressionString(), " h[1:2] + (unbalanced ");
    expression.setExpression("");
    EXPECT_EQ(expression.getExpressionString(), "");
    // A symbol that is no regular expression is just a symbol (in Java it breaks the making of
    // every later expression of the document).
    expression.setSymbol("(");
    EXPECT_EQ(expression.getSymbol(), "(");
    EXPECT_EQ(expression.toString(), "[Expression name= spaced name  expression= unit= m ]");
}

TEST(CustomExpression, EqualsComparesTheFourStringsExactly)
{
    // Java: [N S U E] equals [N S U E] = true, and false when the name, the symbol, the unit or
    // the expression differs, in case or by a space.
    const CustomExpression expression("N", "S", "U", "E");
    EXPECT_TRUE(expression == CustomExpression("N", "S", "U", "E"));
    EXPECT_FALSE(expression == CustomExpression("n", "S", "U", "E"));
    EXPECT_FALSE(expression == CustomExpression("N", "s", "U", "E"));
    EXPECT_FALSE(expression == CustomExpression("N", "S", "u", "E"));
    EXPECT_FALSE(expression == CustomExpression("N", "S", "U", "e"));
    EXPECT_FALSE(expression == CustomExpression("N", "S", "U", "E "));
    EXPECT_TRUE(expression != CustomExpression("N", "S", "U", "E "));
    EXPECT_TRUE(CustomExpression() == CustomExpression("", "", "", ""));
    EXPECT_FALSE(CustomExpression() == expression);
}

TEST(CustomExpression, ACopyIsJavasClone)
{
    // Java: clone equals=true same=false
    const CustomExpression expression("N", "S", "U", "E");
    CustomExpression       clone = expression;
    EXPECT_TRUE(clone == expression);
    clone.setExpression("E2");
    EXPECT_FALSE(clone == expression);
    EXPECT_EQ(expression.getExpressionString(), "E");

    CustomExpression assigned;
    assigned = expression;
    EXPECT_TRUE(assigned == expression);
    CustomExpression       source("N", "S", "U", "E");
    const CustomExpression moved = std::move(source);
    EXPECT_TRUE(moved == expression);
}

TEST(CustomExpression, TheTypeOfAnSiUnitHasTheUnitsGroup)
{
    // Java: [QtRocket probe energy | qtrPE | J] -> units=ENERGY group=Custom priority=200
    // saveKey='QtRocket probe energy', and so on for m, m/s^2 and kg m^2.
    expectSiType("QtRocket test energy", "qtrCxEnergy", "J", UnitGroupId::ENERGY);
    const FlightDataType* const energy = FlightDataType::findBySymbol("qtrCxEnergy");
    ASSERT_NE(energy, nullptr);
    EXPECT_EQ(energy->getGroupPriority(), 200);
    EXPECT_EQ(energy->getPriority(), FlightDataType::kDefaultPriority);
    EXPECT_EQ(energy->toString(), "QtRocket test energy");
    expectSiType("QtRocket test length", "qtrCxLength", "m", UnitGroupId::ALL_LENGTHS);
    expectSiType("QtRocket test accel", "qtrCxAccel", "m/s^2", UnitGroupId::ACCELERATION);
    expectSiType("QtRocket test inertia", "qtrCxInertia", "kg m^2", UnitGroupId::INERTIA);
}

TEST(CustomExpression, EverySiUnitOfOpenRocket)
{
    // Java: UnitGroup.SIUNITS, 20 keys ('s' is UNITS_FLIGHT_TIME, the group LONG_TIME here).
    expectSiType("QtRocket test A", "qtrCxSiA", "A", UnitGroupId::CURRENT);
    expectSiType("QtRocket test Hz", "qtrCxSiHz", "Hz", UnitGroupId::FREQUENCY);
    expectSiType("QtRocket test K", "qtrCxSiK", "K", UnitGroupId::TEMPERATURE);
    expectSiType("QtRocket test N", "qtrCxSiN", "N", UnitGroupId::FORCE);
    expectSiType("QtRocket test N m", "qtrCxSiNm", "N m", UnitGroupId::MOMENT);
    expectSiType("QtRocket test Ns", "qtrCxSiNs", "Ns", UnitGroupId::IMPULSE);
    expectSiType("QtRocket test Pa", "qtrCxSiPa", "Pa", UnitGroupId::PRESSURE);
    expectSiType("QtRocket test V", "qtrCxSiV", "V", UnitGroupId::VOLTAGE);
    expectSiType("QtRocket test W", "qtrCxSiW", "W", UnitGroupId::POWER);
    expectSiType("QtRocket test kg", "qtrCxSiKg", "kg", UnitGroupId::MASS);
    expectSiType("QtRocket test kg m/s", "qtrCxSiKgMS", "kg m/s", UnitGroupId::MOMENTUM);
    expectSiType("QtRocket test kg m^2/s", "qtrCxSiKgM2S", "kg m^2/s",
                 UnitGroupId::ANGULAR_MOMENTUM);
    expectSiType("QtRocket test kg/m^3", "qtrCxSiKgM3", "kg/m^3", UnitGroupId::DENSITY_BULK);
    expectSiType("QtRocket test m/s", "qtrCxSiMS", "m/s", UnitGroupId::VELOCITY);
    expectSiType("QtRocket test m^2", "qtrCxSiM2", "m^2", UnitGroupId::AREA);
    expectSiType("QtRocket test s", "qtrCxSiS", "s", UnitGroupId::LONG_TIME);
}

TEST(CustomExpression, TheTypeOfAnyOtherUnitHasAFixedUnit)
{
    // Java: [QtRocket probe furlongs | qtrPF | furlong] -> units=FixedUnitGroup:furlong.
    expectFixedUnitType("QtRocket test furlongs", "qtrCxFurlong", "furlong");
    // Java: no unit at all is a fixed unit "" (FixedUnitGroup:).
    expectFixedUnitType("QtRocket test no unit", "qtrCxNoUnit", "");
    // The SI units are looked up exactly: "M" and " m" are not "m".
    expectFixedUnitType("QtRocket test metres upper", "qtrCxUpper", "M");
    expectFixedUnitType("QtRocket test spaced", "qtrCxSpaced", " m");
}

TEST(CustomExpression, AnExpressionWithoutANameHasATypeWithoutAName)
{
    // Java: [ | qtrPEmptyName | m] -> name='' symbol='qtrPEmptyName' units=ALL_LENGTHS
    // saveKey=''.
    const CustomExpression expression("", "qtrCxNoName", "m", "1");
    const FlightDataType&  type = expression.getType();
    expectCustomType(type, "", "qtrCxNoName");
    EXPECT_EQ(type.getUnitGroupId(), UnitGroupId::ALL_LENGTHS);
}

TEST(CustomExpression, GetTypeChangesNothingOfTheExpression)
{
    const CustomExpression expression("QtRocket test const", "qtrCxConst", "m/s", "Vz * 2");
    const CustomExpression same("QtRocket test const", "qtrCxConst", "m/s", "Vz * 2");
    const FlightDataType&  type = expression.getType();
    EXPECT_TRUE(expression == same);
    EXPECT_EQ(expression.toString(),
              "[Expression name=QtRocket test const expression=Vz * 2 "
              "unit=m/s]");
    // Two equal expressions have one type.
    EXPECT_EQ(&same.getType(), &type);
    // The expression text plays no part in the type.
    EXPECT_EQ(&CustomExpression("QtRocket test const", "qtrCxConst", "m/s", "other").getType(),
              &type);
}

TEST(CustomExpression, AChangedExpressionGetsANewTypeForItsSymbol)
{
    // Java, section D: "unit m -> s: same=false ... units=FLIGHT_TIME", "then renamed:
    // same=false name='QtRocket probe changed'": FlightDataType.getType() replaces the type of
    // the symbol when the unit group or the name differs.
    CustomExpression      expression("QtRocket test changing", "qtrCxChanging", "m", "1");
    const FlightDataType& inMetres = expression.getType();
    EXPECT_EQ(inMetres.getUnitGroupId(), UnitGroupId::ALL_LENGTHS);

    expression.setUnit("s");
    const FlightDataType& inSeconds = expression.getType();
    EXPECT_NE(&inSeconds, &inMetres);
    expectCustomType(inSeconds, "QtRocket test changing", "qtrCxChanging");
    EXPECT_EQ(inSeconds.getUnitGroupId(), UnitGroupId::LONG_TIME);
    EXPECT_EQ(FlightDataType::findBySymbol("qtrCxChanging"), &inSeconds);

    expression.setName("QtRocket test changed");
    const FlightDataType& renamed = expression.getType();
    EXPECT_NE(&renamed, &inSeconds);
    expectCustomType(renamed, "QtRocket test changed", "qtrCxChanging");
    EXPECT_EQ(renamed.getUnitGroupId(), UnitGroupId::LONG_TIME);
    // The types handed out before stay what they were.
    EXPECT_EQ(inMetres.getName(), "QtRocket test changing");
    EXPECT_EQ(inMetres.getUnitGroupId(), UnitGroupId::ALL_LENGTHS);

    // The symbol and the expression text are no reason for a new type of that symbol.
    expression.setExpression("2");
    EXPECT_EQ(&expression.getType(), &renamed);
}

TEST(CustomExpression, AnotherFixedUnitIsNoChangeOfTheType)
{
    // Java, section D: "unit furlong: ... units=FixedUnitGroup:furlong", "unit fortnight: same
    // as furlong's=true ... units=FixedUnitGroup:furlong": all fixed unit groups are equal, so
    // the type of the symbol stays, with the unit it was made with.
    CustomExpression      expression("QtRocket test fixed", "qtrCxFixed", "furlong", "1");
    const FlightDataType& furlongs = expression.getType();
    EXPECT_EQ(furlongs.getUnitGroup().getDefaultUnit().getUnit(), "furlong");

    expression.setUnit("fortnight");
    const FlightDataType& fortnights = expression.getType();
    EXPECT_EQ(&fortnights, &furlongs);
    EXPECT_EQ(fortnights.getUnitGroup().getDefaultUnit().getUnit(), "furlong");

    // From a fixed unit to an SI unit is a change.
    expression.setUnit("m");
    const FlightDataType& metres = expression.getType();
    EXPECT_NE(&metres, &furlongs);
    EXPECT_EQ(metres.getUnitGroupId(), UnitGroupId::ALL_LENGTHS);
}

// The two cases of getType() that change what other tests find in the registry of
// FlightDataType. They run in the child process of a death test.

/// Java, section D: "[Altitude | h | m] is the built-in: false name='Altitude' symbol='h'
/// units=ALL_LENGTHS group=Custom": the built-in altitude is a DISTANCE, the SI unit "m" is
/// ALL_LENGTHS, so the expression gets a type of its own, which then is what "h" finds.
void checkAnExpressionNamedAsABuiltinType()
{
    const FlightDataType&  altitude = FlightDataType::builtin(FlightDataTypeId::TYPE_ALTITUDE);
    const CustomExpression expression("Altitude", "h", "m", "1");
    const FlightDataType&  type = expression.getType();
    expectCustomType(type, "Altitude", "h");
    EXPECT_NE(&type, &altitude);
    EXPECT_EQ(type.getUnitGroupId(), UnitGroupId::ALL_LENGTHS);
    EXPECT_EQ(altitude.getUnitGroupId(), UnitGroupId::DISTANCE);
    EXPECT_EQ(FlightDataType::findBySymbol("h"), &type);
}

/// Java: an expression as new CustomExpression(doc) leaves it has a type too, with neither name
/// nor symbol, in a fixed unit "".
void checkTheEmptyExpression()
{
    // (A named expression: GCC's -Wdangling-reference takes the reference a member function of
    // a temporary returns for one into the temporary.)
    const CustomExpression expression;
    const FlightDataType&  empty = expression.getType();
    expectCustomType(empty, "", "");
    EXPECT_EQ(empty.getUnitGroupId(), std::nullopt);
    EXPECT_EQ(empty.getUnitGroup().getDefaultUnit().getUnit(), "");
    EXPECT_EQ(FlightDataType::findBySymbol(""), &empty);
}

/// Runs the two checks and exits with 1 when one failed (a failure in the child of a death test
/// is not reported otherwise).
[[noreturn]] void checkTheTypesThatReplaceOthersAndExit()
{
    checkAnExpressionNamedAsABuiltinType();
    checkTheEmptyExpression();
    // NOLINTNEXTLINE(concurrency-mt-unsafe): the child of a death test, with no other threads
    std::exit(::testing::Test::HasFailure() ? 1 : 0);
}

TEST(CustomExpressionDeathTest, ATypeCanReplaceABuiltinTypesSymbol)
{
    EXPECT_EXIT(checkTheTypesThatReplaceOthersAndExit(), ::testing::ExitedWithCode(0), "");
    // The replacement was made in the child process only.
    EXPECT_EQ(FlightDataType::findBySymbol("h"),
              &FlightDataType::builtin(FlightDataTypeId::TYPE_ALTITUDE));
}

// ------------------------------------------------------------------------------------ the checks

/// An expression of the symbol @p symbol (and an unused name and a valid text).
[[nodiscard]] CustomExpression withSymbol(std::string symbol)
{
    return {"QtRocket test checked", std::move(symbol), "", "h"};
}

/// An expression of the name @p name (and an unused symbol and a valid text).
[[nodiscard]] CustomExpression withName(std::string name)
{
    return {std::move(name), "qtrCxChecked", "", "h"};
}

/// An expression of the text @p expression (and an unused name and symbol).
[[nodiscard]] CustomExpression withText(std::string expression)
{
    return {"QtRocket test checked", "qtrCxChecked", "", std::move(expression)};
}

/// The flight data types of a new document that holds the expression Kinetic energy (Ek, J), as
/// the check cases of the parity tables have it.
[[nodiscard]] std::vector<const FlightDataType*> typesWithKineticEnergy()
{
    const std::unique_ptr<OpenRocketDocument> document =
        OpenRocketDocumentFactory::createNewRocket();
    document->addCustomExpression(CustomExpression("Kinetic energy", "Ek", "J", ".5*m*Vt^2"));
    return document->getFlightDataTypes();
}

// Port of TestExpressions.testExpressions (OpenRocket's core tests): an expression that averages
// the mass over the flight, made in a new document. Java asserts nothing; it passes every check
// and averages the synthetic flight's mass as OpenRocket does (the parity case "mean(m[0:t])").
TEST(CustomExpression, TheAverageMassOfTestExpressions)
{
    const std::unique_ptr<OpenRocketDocument> document =
        OpenRocketDocumentFactory::createNewRocket();
    const std::vector<const FlightDataType*> types = document->getFlightDataTypes();
    const CustomExpression                   exp("Average mass", "Mavg", "kg", "mean(m[0:t])");
    EXPECT_TRUE(exp.checkName(types));
    EXPECT_TRUE(exp.checkSymbol(types));
    EXPECT_TRUE(exp.checkUnit());
    EXPECT_TRUE(exp.checkExpression(types));
    EXPECT_TRUE(exp.checkAll(types));

    const CompiledCustomExpression compiled = CompiledCustomExpression::compile(exp, types);
    EXPECT_EQ(compiled.substitutedExpression(), "mean($0)");
    const std::shared_ptr<FlightDataBranch> branch = syntheticFlightBranch();
    EXPECT_EQ(std::bit_cast<std::uint64_t>(compiled.evaluateDouble(
                  CustomExpressionFlight(*branch, kCustomExpressionSyntheticTimeStep))),
              0x3FB70A3D70A3D70BULL);
}

// OpenRocket's own refusals of a symbol (CustomExpression.java:237-262).
TEST(CustomExpression, CheckSymbolRefusesWhatOpenRocketRefuses)
{
    const std::vector<const FlightDataType*> types = newDocumentFlightDataTypes();
    EXPECT_FALSE(withSymbol("").checkSymbol(types));
    EXPECT_FALSE(withSymbol(" \t").checkSymbol(types));
    for (const char c : std::string_view("0123456789.,()[]{}<>:#@%^&*$ "))
    {
        EXPECT_FALSE(withSymbol(std::string("a") + c).checkSymbol(types)) << c;
    }
    // The operators' texts without their brackets and colons, exactly.
    EXPECT_FALSE(withSymbol("+").checkSymbol(types));
    EXPECT_FALSE(withSymbol("-").checkSymbol(types));
    EXPECT_FALSE(withSymbol("/").checkSymbol(types));
    EXPECT_FALSE(withSymbol("sin").checkSymbol(types));
    EXPECT_FALSE(withSymbol("mean").checkSymbol(types));
    EXPECT_FALSE(withSymbol("trapz").checkSymbol(types));
    // Letters, '_' and letters of other scripts make a symbol.
    EXPECT_TRUE(withSymbol("qtrCxSym").checkSymbol(types));
    EXPECT_TRUE(withSymbol("_x").checkSymbol(types));
    EXPECT_TRUE(withSymbol("\xCE\xB2"
                           "x")
                    .checkSymbol(types));
    // A digit of another script is no digit Java refuses here, and is part of a name.
    EXPECT_TRUE(withSymbol("x\xD9\xA3").checkSymbol(types));
    // "Fta" (the thrust correction) is no type of a document: ALL_TYPES leaves it out.
    EXPECT_TRUE(withSymbol("Fta").checkSymbol(types));
}

// OpenRocket bug 144: Java compares the symbol with getAllSymbols(), which leaves out every type
// of that symbol, so it accepts a symbol in use, built in or another expression's (Java: true
// for "h" and "Ek"). The new type then replaces the other in the registry.
TEST(CustomExpression, CheckSymbolRefusesASymbolInUse)
{
    const std::vector<const FlightDataType*> types = typesWithKineticEnergy();
    EXPECT_FALSE(withSymbol("h").checkSymbol(types));
    EXPECT_FALSE(withSymbol("Ek").checkSymbol(types));
    EXPECT_FALSE(withSymbol("\xCE\xB1").checkSymbol(types));  // the angle of attack
    EXPECT_FALSE(withSymbol("dt").checkSymbol(types));
    EXPECT_FALSE(withSymbol("h").checkAll(types));
    // Case matters: another symbol is free.
    EXPECT_TRUE(withSymbol("H").checkSymbol(types));
    EXPECT_TRUE(withSymbol("ek").checkSymbol(types));
}

// OpenRocket bug 146: Java's test against the operators is exact, and keeps the commas of
// "lclip(,)", so it accepts "Sin", "LOG10", "MEAN" and "lclip" (Java: true for each). Such a
// symbol makes every expression of the document fail to build.
TEST(CustomExpression, CheckSymbolRefusesAFunctionsNameInAnyCase)
{
    const std::vector<const FlightDataType*> types = newDocumentFlightDataTypes();
    for (const std::string_view name :
         {"Sin",   "SIN",  "LOG10", "Expm1", "Random", "Round", "Abs", "MEAN", "Mean", "lclip",
          "uclip", "binf", "tnear", "Tnear", "Trapz",  "STDEV", "Rms", "Var",  "Min",  "Max"})
    {
        EXPECT_FALSE(withSymbol(std::string(name)).checkSymbol(types)) << name;
    }
    EXPECT_TRUE(withSymbol("sinus").checkSymbol(types));
    EXPECT_TRUE(withSymbol("lclips").checkSymbol(types));
}

// OpenRocket bug 147: Java accepts symbols that are no name of exp4j (Java: true for each of
// these), which can never be read in an expression, and puts them unquoted into the regular
// expression of every later expression of the document ("?" breaks it, and the saved file).
TEST(CustomExpression, CheckSymbolRefusesASymbolThatIsNoName)
{
    const std::vector<const FlightDataType*> types = newDocumentFlightDataTypes();
    for (const std::string_view symbol : {"?", "|", "\\", "a+", "a-b", "a/b", "a=b", "a!b", "a;b",
                                          "a~b", "a'b", "a\tb", "\xD9\xA3x"})
    {
        EXPECT_FALSE(withSymbol(std::string(symbol)).checkSymbol(types)) << symbol;
    }
}

// OpenRocket's own refusals of a name (CustomExpression.java:264-282).
TEST(CustomExpression, CheckNameRefusesWhatOpenRocketRefuses)
{
    const std::vector<const FlightDataType*> types = newDocumentFlightDataTypes();
    EXPECT_FALSE(withName("").checkName(types));
    EXPECT_FALSE(withName("  ").checkName(types));
    for (const char c : std::string_view(",()[]{}<>#$"))
    {
        EXPECT_FALSE(withName(std::string("a") + c + "b").checkName(types)) << c;
    }
    EXPECT_TRUE(withName("a&b").checkName(types));
    EXPECT_TRUE(withName("a:b").checkName(types));
    EXPECT_TRUE(withName(" New").checkName(types));
}

// OpenRocket bug 145: Java's getAllNames() compares the name with itself and is always empty,
// so it accepts a name in use (Java: true for each refused here); an expression named like a
// built-in type writes into that type's column (its branch keys the columns by name, ignoring
// case).
TEST(CustomExpression, CheckNameRefusesANameInUseIgnoringCase)
{
    const std::vector<const FlightDataType*> types = typesWithKineticEnergy();
    for (const std::string_view name :
         {"Altitude", "altitude", "ALTITUDE", "Mass", "Vertical velocity", "Kinetic energy",
          "KINETIC ENERGY", "Time"})
    {
        EXPECT_FALSE(withName(std::string(name)).checkName(types)) << name;
        EXPECT_FALSE(withName(std::string(name)).checkAll(types)) << name;
    }
    // A name with a space more is another column.
    EXPECT_TRUE(withName(" Mass").checkName(types));
    EXPECT_TRUE(withName("Mass ").checkName(types));
}

TEST(CustomExpression, CheckUnitAcceptsAnyUnit)
{
    EXPECT_TRUE(CustomExpression("N", "x", "", "h").checkUnit());
    EXPECT_TRUE(CustomExpression("N", "x", "weird <unit> & more", "h").checkUnit());
}

// The text's checks (CustomExpression.java:314-378), then the build.
TEST(CustomExpression, CheckExpressionRefusesWhatOpenRocketRefuses)
{
    const std::vector<const FlightDataType*> types = newDocumentFlightDataTypes();
    EXPECT_FALSE(withText("").checkExpression(types));
    EXPECT_FALSE(withText(" ").checkExpression(types));
    EXPECT_FALSE(withText("h:1").checkExpression(types));
    EXPECT_FALSE(withText("h#1").checkExpression(types));
    EXPECT_FALSE(withText("h$1").checkExpression(types));
    EXPECT_FALSE(withText("h=1").checkExpression(types));
    EXPECT_FALSE(withText("(h").checkExpression(types));
    EXPECT_FALSE(withText("h)").checkExpression(types));
    EXPECT_FALSE(withText("h[1").checkExpression(types));
    // Each kind of bracket counted alone, though the engine takes "{3+1]".
    EXPECT_FALSE(withText("2*{3+1]").checkExpression(types));
    EXPECT_FALSE(withText("foo(h)").checkExpression(types));
    EXPECT_FALSE(withText("1.5.2").checkExpression(types));
    EXPECT_FALSE(withText("MEAN(h[0:1])").checkExpression(types));

    EXPECT_TRUE(withText("h").checkExpression(types));
    EXPECT_TRUE(withText(".5*m*Vt^2").checkExpression(types));
    EXPECT_TRUE(withText("mean(h[0:t])").checkExpression(types));
    EXPECT_TRUE(withText("h[0.5]+h[t-0.5]").checkExpression(types));
    // A sub-expression is not built: a column the flight lacks checks.
    EXPECT_TRUE(withText("Cd[0.5]").checkExpression(types));
    // The own symbol is no variable of the expression.
    EXPECT_FALSE(CustomExpression("N", "x", "", "x+1").checkExpression(types));
}

// The checks of a copy that edits an expression of the document compare with the document's
// other types: the expression's own symbol and name are not "in use" then.
TEST(CustomExpression, AnEditedCopyIsCheckedAgainstTheOtherTypes)
{
    const std::unique_ptr<OpenRocketDocument> document =
        OpenRocketDocumentFactory::createNewRocket();
    const CustomExpression original("QtRocket test edited", "qtrCxEdited", "J", "h*2");
    document->addCustomExpression(original);
    const std::vector<const FlightDataType*> documentTypes = document->getFlightDataTypes();
    ASSERT_EQ(documentTypes.size(), FlightDataType::allTypes().size() + 1);

    const std::vector<const FlightDataType*> others =
        CustomExpression::otherTypes(documentTypes, original);
    EXPECT_EQ(others.size(), FlightDataType::allTypes().size());
    CustomExpression copy = original;
    copy.setExpression("h*3");
    EXPECT_FALSE(copy.checkAll(documentTypes));
    EXPECT_TRUE(copy.checkAll(others));
    // Its name may not become another type's.
    copy.setName("altitude");
    EXPECT_FALSE(copy.checkAll(others));
    // A type equal to a built-in one (left out of the document's list) is no type of its own:
    // nothing is left out.
    const CustomExpression asBuiltin("Altitude", "h", "m", "1");
    EXPECT_EQ(CustomExpression::otherTypes(documentTypes, asBuiltin).size(), documentTypes.size());
}

}  // namespace
