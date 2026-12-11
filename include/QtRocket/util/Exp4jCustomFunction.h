#pragma once

#include <cstddef>
#include <functional>
#include <optional>
#include <span>
#include <string>

#include "QtRocket/util/Error.h"
#include "QtRocket/util/Exp4jVariable.h"

namespace QtRocket
{

/// A function of OpenRocket's copy of exp4j beyond its twenty built-in ones
/// (de.congrace.exp4j.CustomFunction, part of the engine util/Exp4jExpressionBuilder ports): a
/// name, a number of arguments and what it computes. OpenRocket's custom expressions add eleven
/// (mean, min, max, var, stdev, rms, lclip, uclip, binf, trapz, tnear); a builder takes them
/// with Exp4jExpressionBuilder::withCustomFunction().
///
/// In an expression its name is matched exactly (case matters, unlike the built-in functions),
/// and its arguments are separated by ','. When it runs, it takes as many values as it has
/// arguments off the program's stack, in the order they were written; fewer values there fail
/// the calculation (Java's EmptyStackException), and values below them stay where they are.
/// An argument may be a variable without a value (Java's null, here std::nullopt), which the body
/// has to handle: OpenRocket's own functions catch every exception and give the placeholder
/// "Invalid" then.
class Exp4jCustomFunction
{
public:
    /// The arguments, in the order written; std::nullopt is a variable without a value.
    using Arguments = std::span<const std::optional<Exp4jVariable>>;

    /// CustomFunction.applyFunction(): what the function computes of its arguments. It runs on
    /// the thread that calls Exp4jCalculable::calculate(), so a body that several threads may
    /// call at once must allow that.
    using Body = std::function<Exp4jVariable(Arguments)>;

    /// The constructor CustomFunction(name, argumentCount): ErrorCode::INVALID_ARGUMENT
    /// ("InvalidCustomFunctionException: <name> is already reserved as a function name") when
    /// @p name equals one of the twenty built-in functions as String.equalsIgnoreCase compares
    /// ("Sqrt", "LOG10", and "sqrt" with U+017F LATIN SMALL LETTER LONG S for its "s"). @p body
    /// must be callable (a programmer error otherwise).
    [[nodiscard]] static Result<Exp4jCustomFunction> create(std::string name,
                                                            std::size_t argumentCount, Body body);

    /// getValue(): the name.
    [[nodiscard]] const std::string& name() const noexcept { return m_name; }

    /// getArgumentCount().
    [[nodiscard]] std::size_t argumentCount() const noexcept { return m_argumentCount; }

    /// applyFunction(): the body applied to @p arguments.
    [[nodiscard]] Exp4jVariable apply(Arguments arguments) const;

private:
    Exp4jCustomFunction(std::string name, std::size_t argumentCount, Body body);

    std::string m_name;
    std::size_t m_argumentCount{0};
    Body        m_body;
};

}  // namespace QtRocket
