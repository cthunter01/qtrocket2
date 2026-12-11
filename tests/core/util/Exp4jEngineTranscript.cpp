#include "util/Exp4jEngineTranscript.h"

#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <format>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "QtRocket/util/Error.h"
#include "QtRocket/util/Exp4jCalculable.h"
#include "QtRocket/util/Exp4jCustomFunction.h"
#include "QtRocket/util/Exp4jExpressionBuilder.h"
#include "QtRocket/util/Exp4jVariable.h"
#include "QtRocket/util/Strings.h"

namespace QtRocket::Test
{
namespace
{

/// The probe's text(): printable ASCII as it is, a backslash doubled, any other UTF-16 code unit
/// as \uXXXX.
[[nodiscard]] std::string probeText(std::string_view utf8)
{
    std::string out;
    for (const char16_t c : Strings::toUtf16(utf8))
    {
        if (c >= 0x20 && c < 0x7F && c != u'\\')
        {
            out.push_back(static_cast<char>(c));
        }
        else if (c == u'\\')
        {
            out += "\\\\";
        }
        else
        {
            out += std::format("\\u{:04X}", static_cast<unsigned>(c));
        }
    }
    return out;
}

/// The probe's number(): Double.toString and the raw bits in hex, or "NaN".
[[nodiscard]] std::string probeNumber(double value)
{
    if (std::isnan(value))
    {
        return "NaN";
    }
    return std::format("{}/{:x}", Strings::javaDoubleToString(value),
                       std::bit_cast<std::uint64_t>(value));
}

/// The name of Java's exception, the start of an engine's failure message.
[[nodiscard]] std::string exceptionOf(const Error& error)
{
    const std::size_t colon = error.message.find(": ");
    return error.message.substr(0, colon);
}

/// A body of the probe's functions over the doubles of all its arguments; an argument without a
/// value gives Invalid, as Java's catch of the NullPointerException does.
template <class Compute>
[[nodiscard]] Exp4jCustomFunction::Body doublesBody(std::string name, Compute compute)
{
    return [name = std::move(name), compute](Exp4jCustomFunction::Arguments arguments) {
        std::vector<double> values;
        for (const std::optional<Exp4jVariable>& argument : arguments)
        {
            if (!argument)
            {
                return Exp4jVariable{"Invalid"};
            }
            values.push_back(argument->doubleValue());
        }
        return Exp4jVariable{name, compute(std::span<const double>(values))};
    };
}

/// A body of the probe's functions of one argument's variable.
template <class Compute>
[[nodiscard]] Exp4jCustomFunction::Body variableBody(Compute compute)
{
    return [compute](Exp4jCustomFunction::Arguments arguments) {
        if (!arguments[0])
        {
            return Exp4jVariable{"Invalid"};
        }
        return compute(*arguments[0]);
    };
}

[[nodiscard]] Exp4jCustomFunction probeFunction(std::string name, std::size_t argumentCount,
                                                Exp4jCustomFunction::Body body)
{
    Result<Exp4jCustomFunction> function =
        Exp4jCustomFunction::create(std::move(name), argumentCount, std::move(body));
    return std::move(function).value();
}

}  // namespace

std::vector<Exp4jVariable> exp4jProbeVariables()
{
    return {
        Exp4jVariable{"x", 2.0},
        Exp4jVariable{"y", -3.5},
        Exp4jVariable::array("a", {1.0, 2.0, 3.0}, 0.0, 0.5),
        Exp4jVariable::array("b", {10.0, 20.0}, 1.0, 0.25),
        Exp4jVariable{"p"},
    };
}

std::vector<Exp4jCustomFunction> exp4jProbeFunctions()
{
    std::vector<Exp4jCustomFunction> functions;
    functions.push_back(probeFunction(
        "sum2", 2, doublesBody("sum2", [](std::span<const double> v) { return v[0] + v[1]; })));
    functions.push_back(
        probeFunction("three", 3, doublesBody("three", [](std::span<const double> v) {
                          return (100 * v[0]) + (10 * v[1]) + v[2];
                      })));
    functions.push_back(probeFunction("len", 1, variableBody([](const Exp4jVariable& u) {
                                          return Exp4jVariable{
                                              "len", static_cast<double>(u.arrayValue().size())};
                                      })));
    functions.push_back(probeFunction("stepof", 1, variableBody([](const Exp4jVariable& u) {
                                          return Exp4jVariable{"stepof", u.step()};
                                      })));
    functions.push_back(probeFunction("startof", 1, variableBody([](const Exp4jVariable& u) {
                                          return Exp4jVariable{"startof", u.start()};
                                      })));
    functions.push_back(probeFunction(
        "zero", 0, [](Exp4jCustomFunction::Arguments) { return Exp4jVariable{"zero", 42.0}; }));
    functions.push_back(probeFunction("pair", 1, variableBody([](const Exp4jVariable& u) {
                                          const double value = u.doubleValue();
                                          return Exp4jVariable::array("pair", {value, 2 * value},
                                                                      5.0, 0.5);
                                      })));
    functions.push_back(probeFunction("kind", 1, [](Exp4jCustomFunction::Arguments arguments) {
        if (!arguments[0])
        {
            return Exp4jVariable{"kind", -1.0};
        }
        return Exp4jVariable{"kind", static_cast<double>(arguments[0]->primary())};
    }));
    return functions;
}

Exp4jExpressionBuilder exp4jProbeBuilder(std::string_view                       text,
                                         const Exp4jExpressionBuilder::Options& options)
{
    Exp4jExpressionBuilder builder{text};
    for (Exp4jVariable& variable : exp4jProbeVariables())
    {
        builder.withVariable(std::move(variable));
    }
    const std::vector<Exp4jCustomFunction> functions = exp4jProbeFunctions();
    builder.withCustomFunctions(functions);
    builder.withOptions(options);
    return builder;
}

std::string exp4jProbeDescription(const Exp4jVariable& variable)
{
    switch (variable.primary())
    {
        case Exp4jVariable::Primary::DOUBLE:
            return "DOUBLE " + probeNumber(variable.doubleValue());
        case Exp4jVariable::Primary::ARRAY:
        {
            std::string out   = "ARRAY [";
            bool        first = true;
            for (const double value : variable.arrayValue())
            {
                out += (first ? "" : ", ") + probeNumber(value);
                first = false;
            }
            return out + "] start=" + probeNumber(variable.start()) +
                   " step=" + probeNumber(variable.step());
        }
        case Exp4jVariable::Primary::PLACEHOLDER:
            break;
    }
    return "PLACEHOLDER " + probeText(variable.name());
}

std::string exp4jProgramTranscriptOf(const Exp4jCalculable&         program,
                                     std::span<const Exp4jVariable> values)
{
    const std::string           out    = "POSTFIX [" + probeText(program.getExpression()) + "]\n";
    const Result<Exp4jVariable> result = program.calculate(values);
    if (!result)
    {
        return out + "CALC " + exceptionOf(result.error());
    }
    return out + "RESULT " + exp4jProbeDescription(*result);
}

std::string exp4jTranscriptOf(const Exp4jExpressionBuilder&  builder,
                              std::span<const Exp4jVariable> values)
{
    const Result<Exp4jCalculable> program = builder.build();
    if (!program)
    {
        return "BUILD " + exceptionOf(program.error());
    }
    return exp4jProgramTranscriptOf(*program, values);
}

}  // namespace QtRocket::Test
