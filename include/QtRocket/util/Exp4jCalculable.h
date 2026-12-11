#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "QtRocket/util/Error.h"
#include "QtRocket/util/Exp4jCustomFunction.h"
#include "QtRocket/util/Exp4jVariable.h"

namespace QtRocket
{

/// What Exp4jExpressionBuilder::build() makes of an expression: OpenRocket's exp4j Calculable,
/// its PostfixExpression, the expression in postfix order with the values of its variables.
/// calculate() evaluates it as PostfixExpression.calculate() does, token by token on a stack:
/// a number pushes its double, a variable its value (or nothing, Java's null, when the program
/// has no value of that name), an operator or a built-in function applies to the values it takes
/// off the stack, a custom function to as many values as it has arguments. The value on top at
/// the end is the result; whatever lies below it is dropped ("2(3)" is 3).
///
/// Values work element by element, as OpenRocket's modified exp4j has them
/// (CalculationToken.expandVariables(), OperatorToken.applyOperation(), FunctionToken):
/// - An operator whose operands are doubles gives a double. Where one of them is an array, every
///   double becomes an array of that value and every array is padded with 0.0, all to the length
///   of the longest array, and the result is the array of the operation on each index: {1, 2, 3}
///   + {10, 20} is {11, 22, 3}. The result has no start and step (NaN), unless the builder's
///   Exp4jExpressionBuilder::Options::arraysKeepStartAndStep was set (OpenRocket bug 156): then
///   it has those of its first operand that is an array.
/// - A built-in function of a double gives a double, of an array the array of its values
///   (without a start and step; with the argument's under that option).
/// - A placeholder gives the placeholder "Invalid": as the first operand, as an operand beside
///   an array, or as a function's argument. As the second operand of a double it reads as NaN
///   ("x+p" is NaN, "p+x" is Invalid).
/// - A variable without a value fails the calculation where an operator or a built-in function
///   meets it, or as the result (Java's NullPointerException); a custom function gets it as
///   std::nullopt.
/// - The operators: + - * /, % (Java's remainder of doubles, std::fmod), ^ (Math.pow,
///   MathUtil::javaPow()) and the unary minus. The twenty built-in functions, of one argument
///   each: abs, acos, asin, atan, cbrt, ceil, cos, cosh, exp, expm1, floor, round (Math.round,
///   ties towards positive infinity), random (a random number from [0, 1) times the argument),
///   log, sin, sinh, sqrt, tan, tanh, log10.
///
/// Failures are a Result with ErrorCode::PARSE whose message starts with the name of the
/// exception Java throws, then ": " and the cause: "EmptyStackException" (an operator or a
/// function without enough values, an empty expression), "ClassCastException" (a bracket left
/// open, which stays in the postfix form) and "NullPointerException" (a variable without a
/// value). calculate() throws nothing.
///
/// Deviations: random() draws from QtRocket's own generator (std::mt19937_64 seeded from
/// std::random_device, one for the process and guarded by a mutex), not from Math.random(); like
/// it, it gives the upper 53 bits of a draw times 2^-53. The transcendental functions are the C++
/// standard library's and ^ is std::pow with Java's special cases: they may differ from Java's
/// Math in the last bit, as everywhere in QtRocket. Java's calculate() returns a variable without
/// a value as null, which every caller of OpenRocket then dereferences; here that is the failure
/// NullPointerException.
///
/// A program is a value: copy it freely. calculate() is const and keeps no state, so several
/// threads may calculate one program at once (with values of their own: calculate(values)) when
/// the bodies of its custom functions allow that.
class Exp4jCalculable
{
public:
    /// The names of FunctionToken.Function, in the order of Function below: a name of the text
    /// names the function whose name it equals in upper case (String.toUpperCase()).
    static constexpr std::array<std::string_view, 20> kFunctionNames{
        "ABS",   "ACOS",  "ASIN",   "ATAN", "CBRT", "CEIL", "COS",  "COSH", "EXP",  "EXPM1",
        "FLOOR", "ROUND", "RANDOM", "LOG",  "SIN",  "SINH", "SQRT", "TAN",  "TANH", "LOG10",
    };

    /// OperatorToken.Operation; UNARY_PLUS has no char and never occurs.
    enum class Operation : std::uint8_t
    {
        ADDITION,
        SUBTRACTION,
        MULTIPLICATION,
        DIVISION,
        MODULO,
        EXPONENTIATION,
        UNARY_MINUS,
    };

    /// FunctionToken.Function, in its order.
    enum class Function : std::uint8_t
    {
        ABS,
        ACOS,
        ASIN,
        ATAN,
        CBRT,
        CEIL,
        COS,
        COSH,
        EXP,
        EXPM1,
        FLOOR,
        ROUND,
        RANDOM,
        LOG,
        SIN,
        SINH,
        SQRT,
        TAN,
        TANH,
        LOG10,
    };

    /// The kinds of exp4j's tokens: NumberToken, VariableToken, OperatorToken, FunctionToken,
    /// CustomFunction, ParenthesisToken (opening and closing) and FunctionSeparatorToken. A program
    /// holds the first six; a closing bracket and a separator occur only while the builder
    /// translates the text.
    enum class TokenKind : std::uint8_t
    {
        NUMBER,
        VARIABLE,
        OPERATOR,
        FUNCTION,
        CUSTOM_FUNCTION,
        OPEN_BRACKET,
        CLOSE_BRACKET,
        SEPARATOR,
    };

    /// A token of the program, as Exp4jExpressionBuilder makes it.
    struct Token
    {
        TokenKind   kind{TokenKind::NUMBER};
        std::string text;                            ///< Token.getValue(), UTF-8
        double      number{0};                       ///< of a NUMBER
        Operation   operation{Operation::ADDITION};  ///< of an OPERATOR
        Function    function{Function::ABS};         ///< of a FUNCTION
        std::size_t index{0};  ///< a VARIABLE's slot, a CUSTOM_FUNCTION's function
    };

    /// calculate() with the program's own values: those of the builder's variables, then those
    /// given to setVariable(). The result is the value on top of the stack at the end.
    [[nodiscard]] Result<Exp4jVariable> calculate() const;

    /// calculate() with @p values in place of the program's own of the same name (of several of
    /// one name the last), as if each had been given to setVariable() first; the program does
    /// not change. A value whose name the expression does not read is ignored.
    [[nodiscard]] Result<Exp4jVariable> calculate(std::span<const Exp4jVariable> values) const;

    /// setVariable(): @p variable is the value of its name from now on. A name the expression
    /// does not read is ignored (Java keeps it, to no effect).
    void setVariable(const Exp4jVariable& variable);

    /// getExpression(): the expression in postfix order, its tokens as they were written (a
    /// function's name in the case of the text, the unary minus as '#') separated by spaces,
    /// UTF-8: "1 2 3 * +" for "1+2*3", "2 3 # -" for "2--3", "16 Sqrt" for "Sqrt(16)".
    [[nodiscard]] std::string getExpression() const;

    /// The names of the variables the expression reads, each once, in the order they first
    /// occur in the postfix form.
    [[nodiscard]] const std::vector<std::string>& variableNames() const noexcept
    {
        return m_slotNames;
    }

private:
    friend class Exp4jExpressionBuilder;

    Exp4jCalculable(std::vector<Token> postfix, std::vector<std::string> slotNames,
                    std::vector<std::optional<Exp4jVariable>> slotValues,
                    std::vector<Exp4jCustomFunction> customFunctions, bool arraysKeepStartAndStep);

    /// The evaluation, with the value of each slot (nullptr: no value).
    [[nodiscard]] Result<Exp4jVariable> evaluate(
        std::span<const Exp4jVariable* const> slotValues) const;

    std::vector<Token>                        m_postfix;
    std::vector<std::string>                  m_slotNames;
    std::vector<std::optional<Exp4jVariable>> m_slotValues;  ///< the program's own, by slot
    std::vector<Exp4jCustomFunction>          m_customFunctions;
    /// Options::arraysKeepStartAndStep of the builder (OpenRocket bug 156).
    bool m_arraysKeepStartAndStep{false};
};

}  // namespace QtRocket
