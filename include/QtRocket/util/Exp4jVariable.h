#pragma once

#include <cstdint>
#include <limits>
#include <memory>
#include <span>
#include <string>
#include <vector>

namespace QtRocket
{

/// A value of OpenRocket's copy of exp4j (de.congrace.exp4j.Variable, part of the engine
/// util/Exp4jExpressionBuilder ports): a name and a double, an array of doubles with the start
/// and the step of its samples, or nothing (a placeholder, whose value is NaN). The builder's and
/// the program's variables are Exp4jVariables, and so is every value the program computes and
/// the result of Exp4jCalculable::calculate(); the name matters only for a variable given to a
/// builder or a program, which is found by it.
///
/// As in Java, a double also reads as the array of its one value, a placeholder as the double NaN
/// and the array {NaN}, an array as the double of its first value; the start and the step are
/// NaN unless an array was made with them. Copies are cheap: an array's values are shared,
/// never changed.
class Exp4jVariable
{
public:
    /// Variable.Primary: what a variable holds.
    enum class Primary : std::uint8_t
    {
        DOUBLE,
        ARRAY,
        PLACEHOLDER,
    };

    /// Variable(name): a placeholder.
    explicit Exp4jVariable(std::string name);

    /// Variable(name, d): a double.
    Exp4jVariable(std::string name, double value);

    /// Variable(name, d[]) and Variable(name, d[], start, step): an array, whose start and step
    /// are NaN unless given. @p values must not be empty (Java's d[0] throws then): a programmer
    /// error (BugError).
    [[nodiscard]] static Exp4jVariable array(
        std::string name, std::vector<double> values,
        double start = std::numeric_limits<double>::quiet_NaN(),
        double step  = std::numeric_limits<double>::quiet_NaN());

    /// getName().
    [[nodiscard]] const std::string& name() const noexcept { return m_name; }

    /// getPrimary().
    [[nodiscard]] Primary primary() const noexcept { return m_primary; }

    /// getDoubleValue(): the double, an array's first value, or a placeholder's NaN.
    [[nodiscard]] double doubleValue() const noexcept { return m_double; }

    /// getArrayValue(): an array's values, or the one value of a double or a placeholder; valid
    /// while this variable lives.
    [[nodiscard]] std::span<const double> arrayValue() const noexcept;

    /// getStart(): the start an array was made with, else NaN.
    [[nodiscard]] double start() const noexcept { return m_start; }

    /// getStep(): the step an array was made with, else NaN.
    [[nodiscard]] double step() const noexcept { return m_step; }

private:
    Exp4jVariable(std::string name, Primary primary, double value,
                  std::shared_ptr<const std::vector<double>> values, double start, double step);

    std::string                                m_name;
    Primary                                    m_primary{Primary::PLACEHOLDER};
    double                                     m_double{std::numeric_limits<double>::quiet_NaN()};
    std::shared_ptr<const std::vector<double>> m_array;  ///< an ARRAY's values, else null
    double                                     m_start{std::numeric_limits<double>::quiet_NaN()};
    double                                     m_step{std::numeric_limits<double>::quiet_NaN()};
};

}  // namespace QtRocket
