#pragma once

#include <array>
#include <string_view>
#include <vector>

#include "QtRocket/util/Exp4jCustomFunction.h"
#include "QtRocket/util/Exp4jExpressionBuilder.h"

namespace QtRocket
{

/// What the custom expressions add to the exp4j engine (util/Exp4jExpressionBuilder):
/// OpenRocket's simulation/customexpression/Functions (Functions.java), its eleven functions
/// and the table of operators the expression builder's Operator Selector lists, with the options
/// the custom expressions build with.
///
/// The functions (Functions.java:91-271), each of the first argument's array (a double reads as
/// the array of its one value, a placeholder as {NaN}) and computed by util/ArrayUtils exactly
/// as Java computes them: mean, min, max, var (the variance), stdev, rms; lclip(value, clip)
/// (the value, or clip when the value is below it) and uclip(value, clip) (the value, or clip
/// when it is above it), of the arguments' doubles; binf(range, low, high), the fraction of the
/// range's values strictly between low and high; trapz(range), the trapezoidal integral of the
/// range over its step; tnear(range, value), the start of the range plus its step times the
/// index of the value nearest to @p value. A function whose argument is a variable without a
/// value gives the placeholder "Invalid" (Java's catch of every exception). Their names are
/// case-sensitive in an expression ("MEAN" is no function), unlike the built-in ones.
///
/// Deviations: Java's Functions is a singleton (getInstance()); functions() makes the eleven
/// anew (they hold nothing but their names and bodies). Java's AVAILABLE_OPERATORS maps each
/// operator to its translated description; availableOperators() gives the translation key
/// (messages.properties, "Operator.plus" ...), which the GUI translates.
class CustomExpressionFunctions
{
public:
    /// An entry of AVAILABLE_OPERATORS: the text the Operator Selector inserts ("mean([:])") and
    /// the key of its description in messages.properties ("Operator.mean").
    struct Operator
    {
        std::string_view text;
        std::string_view descriptionKey;
    };

    /// The name of the placeholder a function gives for an argument without a value (Java:
    /// new Variable("Invalid")).
    static constexpr std::string_view kInvalidName = "Invalid";

    /// The name of the placeholder an index or a range expression gives when it has no value
    /// (Java: new Variable("Unknown")).
    static constexpr std::string_view kUnknownName = "Unknown";

    /// The names of the eleven functions, in Java's order (Functions' constructor).
    static constexpr std::array<std::string_view, 11> kFunctionNames{
        "mean", "min", "max", "var", "stdev", "rms", "lclip", "uclip", "binf", "trapz", "tnear"};

    /// getAllFunction(): the eleven functions, in the order of kFunctionNames.
    [[nodiscard]] static std::vector<Exp4jCustomFunction> functions();

    /// AVAILABLE_OPERATORS: its 37 entries in the TreeMap's order (String.compareTo of the
    /// texts): "%", "*", "+", "-", "/", "^", then the functions from "abs()" to "var([:])".
    [[nodiscard]] static const std::array<Operator, 37>& availableOperators() noexcept;

    /// The options the custom expressions build with: the fixes of OpenRocket bugs 142 (an
    /// operator after a custom function), 143 (a sign after ',') and 156 (arrays keep their
    /// start and step through operators and functions), and no limit on the brackets (Java has
    /// none, and the engine's translation and calculation do not recurse).
    [[nodiscard]] static Exp4jExpressionBuilder::Options engineOptions() noexcept;
};

}  // namespace QtRocket
