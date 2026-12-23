#pragma once

#include <span>
#include <string>
#include <vector>

namespace QtRocket
{

class FlightDataType;

/// A flight data type the user defined by a formula over the others (OpenRocket's
/// simulation/customexpression/CustomExpression): its name ("Kinetic energy"), its symbol, its
/// unit and the expression text, as the `<datatypes>` element of an .ork file holds them. A
/// document keeps the list; a simulation run evaluates them at every step through a
/// CustomExpressionSimulationListener, which compiles each (CompiledCustomExpression) from a
/// copy when the run starts.
///
/// A value type: a copy is Java's clone(), and operator== is Java's equals(), the four strings.
/// OpenRocket bug 150, its core part, fixed: a copy shares nothing with its original (Java's
/// shallow clone() shares the list of sub-expressions that the original's setExpression()
/// clears; see CompiledCustomExpression).
/// The setters store what they are given: nothing is parsed, trimmed or checked when the text
/// changes, so that what a file holds is what a save writes back.
///
/// The checks of the expression builder dialog (Java: checkName(), checkSymbol(), checkUnit(),
/// checkExpression(), checkAll()) take the flight data types of the document the expression is
/// checked against (OpenRocketDocument::getFlightDataTypes(); the core's simulation/ is below
/// document/): all of them for a new expression, without the expression's own where a copy
/// edits one of the document's (otherTypes()). Each fix of an OpenRocket bug among them refuses
/// what OpenRocket accepts; the tests that pin them show OpenRocket's verdicts beside QtRocket's.
///
/// Deviations from OpenRocket:
/// - No document pointer, and so no addToDocument() and no overwrite(): the document's list is
///   edited through the document. In Java every constructor and every setExpression() reads the
///   document's flight data types to build its parser, which registers the types of the
///   expressions already in the document (getType()); here compiling an expression does not,
///   and the document's getFlightDataTypes() registers them as it lists them.
/// - Not ported: evaluate(), evaluateDouble() and buildExpression() (CompiledCustomExpression
///   evaluates), hash() and hashCode() (its sub-expressions are named $0, $1, ...).
/// - The variables of checkExpression() are the document's symbols but the expression's own, as
///   in a run (see CompiledCustomExpression); Java's adds every symbol of the document.
/// - toString() never fails (Java: a NullPointerException for a null name; a name here is never
///   null).
class CustomExpression
{
public:
    /// An expression of four empty strings (Java: CustomExpression(doc)).
    CustomExpression() = default;

    /// Java: CustomExpression(doc, name, symbol, unit, expression).
    CustomExpression(std::string name, std::string symbol, std::string unit,
                     std::string expression);

    /// The long name, e.g. "Kinetic energy".
    [[nodiscard]] const std::string& getName() const noexcept { return m_name; }
    void                             setName(std::string name);

    /// The short, locale-independent symbol the expression is referred to by in other
    /// expressions.
    [[nodiscard]] const std::string& getSymbol() const noexcept { return m_symbol; }
    void                             setSymbol(std::string symbol);

    /// The unit of the result, as text: an SI unit symbol ("m/s") or anything else.
    [[nodiscard]] const std::string& getUnit() const noexcept { return m_unit; }
    void                             setUnit(std::string unit);

    /// The expression as the user wrote it.
    [[nodiscard]] const std::string& getExpressionString() const noexcept { return m_expression; }
    void                             setExpression(std::string expression);

    /// The flight data type of the values of this expression, which is also the type a stored
    /// column of this name is read as (Java: getType()): FlightDataType::getType(name, symbol,
    /// group) with the unit group the unit names as an SI unit (unitGroupFromSiUnit(): "m" is
    /// ALL_LENGTHS, "J" ENERGY, ...), else FlightDataType::getTypeWithFixedUnit(name, symbol,
    /// unit). Not a plain getter: as in Java the type is made, or an existing type of that symbol
    /// replaced for later lookups, in the process-wide registry of FlightDataType (see
    /// FlightDataType::getType()). An expression named and unit-ed like a built-in type still
    /// gets a type of its own when the unit groups differ ("Altitude", "h", "m": the built-in
    /// altitude is a DISTANCE, "m" is ALL_LENGTHS). The type outlives the expression (see
    /// FlightDataType); all the same, bind the reference from a named expression, since GCC's
    /// -Wdangling-reference suspects a reference that a temporary's member function returns.
    [[nodiscard]] const FlightDataType& getType() const;

    /// "[Expression name=<name> expression=<expression> unit=<unit>]" (the symbol is not part of
    /// it, as in Java).
    [[nodiscard]] std::string toString() const;

    /// Java's equals(): the same name, symbol, expression and unit.
    [[nodiscard]] bool operator==(const CustomExpression&) const = default;

    // ------------------------------------------------------------------------------ the checks

    /// checkSymbol(): whether the symbol can name the expression in the document whose other
    /// flight data types are @p otherTypes. False when it is blank (StringUtils.isEmpty()), holds
    /// any of "0123456789.,()[]{}<>:#@%^&*$ ", or equals an operator of the Operator Selector
    /// with its brackets and colons removed ("+", "sin", "mean", "lclip,"), as in Java; and,
    /// fixing OpenRocket bugs:
    /// - 144: when another type has it (exactly; Java's getAllSymbols() leaves out every type of
    ///   the symbol under test, so a symbol in use, "h" or another expression's, is never
    ///   refused, and its type replaces the other in the registry);
    /// - 146: when it equals one of the twenty built-in functions or the eleven custom functions
    ///   ignoring case (Java's test is exact, so "Sin", "LOG" and "MEAN" pass, and the operators'
    ///   texts keep commas, so "lclip" passes; such a symbol makes every expression of the
    ///   document fail to build, after a reload every run);
    /// - 147: when it is no single name of the engine (Exp4jExpressionBuilder::isName(): "?",
    ///   "a+", "a-b", which no expression can use; Java joins the symbols into a regular expression
    ///   unquoted, which a symbol such as "?" breaks for every later expression of the document,
    ///   its file then failing to open, and in which "a+" matches what it does not say).
    [[nodiscard]] bool checkSymbol(std::span<const FlightDataType* const> otherTypes) const;

    /// checkName(): whether the name can name the expression in the document whose other flight
    /// data types are @p otherTypes. False when it is blank or holds any of ",()[]{}<>#$", as in
    /// Java; and, fixing OpenRocket bug 145, when another type has the name ignoring case
    /// (Strings::javaEqualsIgnoreCase(), as FlightDataType::equals() compares, which keys the
    /// columns of a flight). Java's getAllNames() compares the name with itself and so is always
    /// empty: an expression named like a built-in type ("Altitude", "mass") writes its values
    /// into that type's column (CustomExpressionSimulationListener keeps them out of it for an
    /// expression from a file).
    [[nodiscard]] bool checkName(std::span<const FlightDataType* const> otherTypes) const;

    /// checkUnit(): always true (any text is a unit).
    // NOLINTNEXTLINE(readability-convert-member-functions-to-static): Java's instance method
    [[nodiscard]] bool checkUnit() const noexcept;

    /// checkExpression(): whether the expression is one the run can evaluate, in the document
    /// whose other flight data types are @p otherTypes. False when it is blank; when, read char by
    /// char, it has a ':' outside square brackets, a '#', a '$' or a '=', or the round or the
    /// square brackets do not balance (each kind counted alone: "2*{3+1]" is refused although
    /// the engine reads it); or when CompiledCustomExpression::compile() gives a program that does
    /// not build. A sub-expression's own text is not built ("Cd[0.5]" checks, as in Java).
    [[nodiscard]] bool checkExpression(std::span<const FlightDataType* const> otherTypes) const;

    /// checkAll(): checkUnit(), checkSymbol(), checkName() and checkExpression().
    [[nodiscard]] bool checkAll(std::span<const FlightDataType* const> otherTypes) const;

    /// @p documentTypes without the type of @p edited, an expression of that document: the types
    /// the checks of a changed copy of @p edited compare with (Java checks the document's own
    /// object, whose symbol and name it leaves out). The type left out is the first one that is
    /// not built in and has @p edited's name and symbol (CustomExpression::getType() makes it so;
    /// none when the document's list leaves it out as equal to an earlier type).
    [[nodiscard]] static std::vector<const FlightDataType*> otherTypes(
        std::span<const FlightDataType* const> documentTypes, const CustomExpression& edited);

private:
    std::string m_name;
    std::string m_symbol;
    std::string m_unit;
    std::string m_expression;
};

}  // namespace QtRocket
