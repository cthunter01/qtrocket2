#include "QtRocket/simulation/customexpression/CustomExpressionFunctions.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "QtRocket/util/ArrayUtils.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/Exp4jCustomFunction.h"
#include "QtRocket/util/Exp4jExpressionBuilder.h"
#include "QtRocket/util/Exp4jVariable.h"

// A port of Functions.java (OpenRocket's simulation/customexpression). Each body reads its
// arguments as Java's does, through getArrayValue(), getDoubleValue(), getStep() and getStart();
// Java's catch of every exception there is the case of an argument without a value (a null
// Variable), which gives new Variable("Invalid").

namespace QtRocket
{
namespace
{

using Arguments = Exp4jCustomFunction::Arguments;

/// The placeholder Java's functions give when reading an argument throws.
[[nodiscard]] Exp4jVariable invalid()
{
    return Exp4jVariable{std::string{CustomExpressionFunctions::kInvalidName}};
}

/// The argument @p index, or null for a variable without a value (Java: vars.get(index) is
/// null, which the body's getArrayValue() or getDoubleValue() turns into the
/// NullPointerException it catches).
[[nodiscard]] const Exp4jVariable* argumentAt(Arguments arguments, std::size_t index) noexcept
{
    const std::optional<Exp4jVariable>& argument = arguments[index];
    return argument.has_value() ? &*argument : nullptr;
}

/// A function of @p argumentCount arguments computed by @p body.
[[nodiscard]] Exp4jCustomFunction function(std::string name, std::size_t argumentCount,
                                           Exp4jCustomFunction::Body body)
{
    Result<Exp4jCustomFunction> made =
        Exp4jCustomFunction::create(std::move(name), argumentCount, std::move(body));
    QTROCKET_ASSERT(made.has_value());
    return std::move(*made);
}

/// A function of one argument's array (mean, min, max, var, stdev, rms): Java's
/// new Variable(resultName, statistic(vars.get(0).getArrayValue())).
template <double (*Statistic)(std::span<const double>) noexcept>
[[nodiscard]] Exp4jCustomFunction statisticFunction(std::string name, std::string resultName)
{
    return function(std::move(name), 1, [resultName = std::move(resultName)](Arguments arguments) {
        const Exp4jVariable* const values = argumentAt(arguments, 0);
        if (values == nullptr)
        {
            return invalid();
        }
        return Exp4jVariable{resultName, Statistic(values->arrayValue())};
    });
}

/// lclip(val, clip): Java's "if (val < clip) val = clip" (Functions.java:175-191), which
/// std::max() is: a NaN and an equal clip (a zero of the other sign) keep the value.
[[nodiscard]] Exp4jVariable lowerClip(Arguments arguments)
{
    const Exp4jVariable* const val  = argumentAt(arguments, 0);
    const Exp4jVariable* const clip = argumentAt(arguments, 1);
    if (val == nullptr || clip == nullptr)
    {
        return invalid();
    }
    return Exp4jVariable{"double LCLIP result, ",
                         std::max(val->doubleValue(), clip->doubleValue())};
}

/// uclip(val, clip): Java's "if (val > clip) val = clip" (Functions.java:193-209), which
/// std::min() is: a NaN and an equal clip keep the value.
[[nodiscard]] Exp4jVariable upperClip(Arguments arguments)
{
    const Exp4jVariable* const val  = argumentAt(arguments, 0);
    const Exp4jVariable* const clip = argumentAt(arguments, 1);
    if (val == nullptr || clip == nullptr)
    {
        return invalid();
    }
    return Exp4jVariable{"double UCLIP result, ",
                         std::min(val->doubleValue(), clip->doubleValue())};
}

/// binf(range, min, max): the fraction of the range's values strictly between min and max
/// (Functions.java:211-233).
[[nodiscard]] Exp4jVariable binFraction(Arguments arguments)
{
    const Exp4jVariable* const values = argumentAt(arguments, 0);
    const Exp4jVariable* const low    = argumentAt(arguments, 1);
    const Exp4jVariable* const high   = argumentAt(arguments, 2);
    if (values == nullptr || low == nullptr || high == nullptr)
    {
        return invalid();
    }
    const std::span<const double> range = values->arrayValue();
    const double                  min   = low->doubleValue();
    const double                  max   = high->doubleValue();
    const auto                    ins =
        std::ranges::count_if(range, [min, max](double x) { return x < max && x > min; });
    return Exp4jVariable{"double BINF result",
                         static_cast<double>(ins) / static_cast<double>(range.size())};
}

/// trapz(range): ArrayUtils.trapz(range, range's step) (Functions.java:235-250).
[[nodiscard]] Exp4jVariable trapezoidalIntegral(Arguments arguments)
{
    const Exp4jVariable* const range = argumentAt(arguments, 0);
    if (range == nullptr)
    {
        return invalid();
    }
    return Exp4jVariable{"double TRAPZ result",
                         ArrayUtils::trapz(range->arrayValue(), range->step())};
}

/// tnear(range, near): ArrayUtils.tnear(range, near, range's start, range's step)
/// (Functions.java:252-270).
[[nodiscard]] Exp4jVariable timeNearest(Arguments arguments)
{
    const Exp4jVariable* const range = argumentAt(arguments, 0);
    // (Not named near: a local of that name breaks MSVC.)
    const Exp4jVariable* const target = argumentAt(arguments, 1);
    if (range == nullptr || target == nullptr)
    {
        return invalid();
    }
    return Exp4jVariable{"double TNEAR result",
                         ArrayUtils::tnear(range->arrayValue(), target->doubleValue(),
                                           range->start(), range->step())};
}

}  // namespace

std::vector<Exp4jCustomFunction> CustomExpressionFunctions::functions()
{
    // Functions' constructor, in its order; none of the names is a built-in function's, so
    // CustomFunction's constructor accepts each (Java logs "Invalid custom function." else).
    std::vector<Exp4jCustomFunction> all;
    all.reserve(kFunctionNames.size());
    all.push_back(statisticFunction<&ArrayUtils::mean>("mean", "double MEAN result, "));
    all.push_back(statisticFunction<&ArrayUtils::min>("min", "double MIN result, "));
    all.push_back(statisticFunction<&ArrayUtils::max>("max", "double MAX result, "));
    all.push_back(statisticFunction<&ArrayUtils::variance>("var", "double VAR result, "));
    all.push_back(statisticFunction<&ArrayUtils::stdev>("stdev", "double STDEV result, "));
    all.push_back(statisticFunction<&ArrayUtils::rms>("rms", "double RMS result, "));
    all.push_back(function("lclip", 2, lowerClip));
    all.push_back(function("uclip", 2, upperClip));
    all.push_back(function("binf", 3, binFraction));
    all.push_back(function("trapz", 1, trapezoidalIntegral));
    all.push_back(function("tnear", 2, timeNearest));
    return all;
}

const std::array<CustomExpressionFunctions::Operator, 37>&
CustomExpressionFunctions::availableOperators() noexcept
{
    // Functions.AVAILABLE_OPERATORS (Functions.java:47-87), a TreeMap of String keys: in the
    // order of String.compareTo ('%' < '*' < '+' < '-' < '/' < '^' < the letters; "cos()"
    // before "cosh()", as '(' is below every letter and digit).
    static constexpr std::array<Operator, 37> kOperators{{
        {.text = "%", .descriptionKey = "Operator.mod"},
        {.text = "*", .descriptionKey = "Operator.star"},
        {.text = "+", .descriptionKey = "Operator.plus"},
        {.text = "-", .descriptionKey = "Operator.minus"},
        {.text = "/", .descriptionKey = "Operator.div"},
        {.text = "^", .descriptionKey = "Operator.pow"},
        {.text = "abs()", .descriptionKey = "Operator.abs"},
        {.text = "acos()", .descriptionKey = "Operator.acos"},
        {.text = "asin()", .descriptionKey = "Operator.asin"},
        {.text = "atan()", .descriptionKey = "Operator.atan"},
        {.text = "binf([:],,)", .descriptionKey = "Operator.binf"},
        {.text = "cbrt()", .descriptionKey = "Operator.cbrt"},
        {.text = "ceil()", .descriptionKey = "Operator.ceil"},
        {.text = "cos()", .descriptionKey = "Operator.cos"},
        {.text = "cosh()", .descriptionKey = "Operator.hcos"},
        {.text = "exp()", .descriptionKey = "Operator.exp"},
        {.text = "expm1()", .descriptionKey = "Operator.expm1"},
        {.text = "floor()", .descriptionKey = "Operator.floor"},
        {.text = "lclip(,)", .descriptionKey = "Operator.lclip"},
        {.text = "log()", .descriptionKey = "Operator.ln"},
        {.text = "log10()", .descriptionKey = "Operator.log10"},
        {.text = "max([:])", .descriptionKey = "Operator.max"},
        {.text = "mean([:])", .descriptionKey = "Operator.mean"},
        {.text = "min([:])", .descriptionKey = "Operator.min"},
        {.text = "random()", .descriptionKey = "Operator.random"},
        {.text = "rms([:])", .descriptionKey = "Operator.rms"},
        {.text = "round()", .descriptionKey = "Operator.round"},
        {.text = "sin()", .descriptionKey = "Operator.sin"},
        {.text = "sinh()", .descriptionKey = "Operator.hsin"},
        {.text = "sqrt()", .descriptionKey = "Operator.sqrt"},
        {.text = "stdev([:])", .descriptionKey = "Operator.stdev"},
        {.text = "tan()", .descriptionKey = "Operator.tan"},
        {.text = "tanh()", .descriptionKey = "Operator.htan"},
        {.text = "tnear([:],)", .descriptionKey = "Operator.tnear"},
        {.text = "trapz([:])", .descriptionKey = "Operator.trapz"},
        {.text = "uclip(,)", .descriptionKey = "Operator.uclip"},
        {.text = "var([:])", .descriptionKey = "Operator.var"},
    }};
    return kOperators;
}

Exp4jExpressionBuilder::Options CustomExpressionFunctions::engineOptions() noexcept
{
    return Exp4jExpressionBuilder::Options{.operatorsMoveCustomFunctions = true,
                                           .signAfterSeparator           = true,
                                           .arraysKeepStartAndStep       = true};
}

}  // namespace QtRocket
