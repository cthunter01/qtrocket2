#include "QtRocket/util/Exp4jExpressionBuilder.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <expected>
#include <format>
#include <optional>
#include <source_location>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "ExpressionParserTables.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/Exp4jCalculable.h"
#include "QtRocket/util/Exp4jCustomFunction.h"
#include "QtRocket/util/Exp4jVariable.h"
#include "QtRocket/util/Strings.h"

// The port follows ExpressionBuilder.build(), PostfixExpression.fromInfix(), InfixTranslator
// (substituteUnaryOperators() and toPostfixExpression()), the Tokenizer (its constructor's check
// and tokenize()) and the tokens' mutateStackForInfixTranslation() of OpenRocket's copy of exp4j.
// Every exception Java throws on the way is an Error here, its message the exception's name and
// the cause.

namespace QtRocket
{
namespace
{

/// Java's String: UTF-16 code units.
using JavaString = std::u16string;

using Token     = Exp4jCalculable::Token;
using TokenKind = Exp4jCalculable::TokenKind;
using Operation = Exp4jCalculable::Operation;

/// A failure of the build, the name of Java's exception first.
[[nodiscard]] std::unexpected<Error> failure(
    std::string_view exception, std::string_view cause,
    std::source_location where = std::source_location::current())
{
    return fail(ErrorCode::PARSE, std::string(exception) + ": " + std::string(cause), where);
}

/// The UTF-8 of Java's chars @p text (a lone surrogate becomes U+FFFD).
[[nodiscard]] std::string toUtf8(std::u16string_view text)
{
    std::u32string codePoints;
    codePoints.reserve(text.size());
    for (std::size_t at = 0; at < text.size(); ++at)
    {
        const char16_t c = text[at];
        if (c >= 0xD800 && c <= 0xDBFF && at + 1 < text.size() && text[at + 1] >= 0xDC00 &&
            text[at + 1] <= 0xDFFF)
        {
            codePoints.push_back(0x10000 + ((static_cast<char32_t>(c) - 0xD800) << 10U) +
                                 (static_cast<char32_t>(text[at + 1]) - 0xDC00));
            ++at;
        }
        else
        {
            codePoints.push_back(c);
        }
    }
    return Strings::fromCodePoints(codePoints);
}

// -----------------------------------------------------------------------------------------------
// What java.lang.Character and String say about a char (ExpressionParserTables.h)

/// Character.isDigit(c).
[[nodiscard]] bool isJavaDigit(char16_t c) noexcept
{
    for (const Detail::JavaCharRun& run : Detail::kJavaDigits)
    {
        if (c < run.first)
        {
            return false;
        }
        if (c <= run.last)
        {
            return true;
        }
    }
    return false;
}

/// Character.isLetter(c): a letter or digit that is no digit (the generator of the tables checks
/// that). A surrogate is neither.
[[nodiscard]] bool isJavaLetter(char16_t c) noexcept
{
    return !isJavaDigit(c) && Strings::javaIsLetterOrDigit(static_cast<char32_t>(c));
}

/// Character.isWhitespace(c).
[[nodiscard]] bool isJavaWhitespace(char16_t c) noexcept
{
    return std::ranges::binary_search(Detail::kJavaWhitespace, c);
}

/// The Tokenizer's isDigit(c): a char of a number.
[[nodiscard]] bool isNumberPart(char16_t c) noexcept
{
    return isJavaDigit(c) || c == u'.';
}

/// A char of a name of the Tokenizer after its first: a letter, a digit, '_' or '$'.
[[nodiscard]] bool isNamePart(char16_t c) noexcept
{
    return isJavaLetter(c) || isJavaDigit(c) || c == u'_' || c == u'$';
}

/// The ASCII text that @p mappings give @p c, or nullopt when they do not list it.
[[nodiscard]] std::optional<std::string_view> asciiMappingOf(
    std::span<const Detail::JavaCaseMapping> mappings, char16_t c) noexcept
{
    for (const Detail::JavaCaseMapping& mapping : mappings)
    {
        if (mapping.character == c)
        {
            return mapping.ascii;
        }
    }
    return std::nullopt;
}

/// String.toUpperCase() in en_US of a name when that is ASCII, else nullopt. In en_US a String is
/// mapped char by char (the conditional special casing is the Lithuanian, Turkish and Azeri
/// locales' and the final sigma's, none of which gives ASCII).
[[nodiscard]] std::optional<std::string> javaUpperCaseAscii(std::u16string_view name)
{
    std::string upper;
    for (const char16_t c : name)
    {
        if (c < 0x80)
        {
            const auto ascii = static_cast<char>(c);
            upper.push_back(ascii >= 'a' && ascii <= 'z' ? static_cast<char>(ascii - 'a' + 'A')
                                                         : ascii);
        }
        else if (const std::optional<std::string_view> mapped =
                     asciiMappingOf(Detail::kJavaUpperCaseToAscii, c))
        {
            upper.append(*mapped);
        }
        else
        {
            return std::nullopt;
        }
    }
    return upper;
}

/// String.toLowerCase() in en_US of @p text when that is ASCII, else nullopt.
[[nodiscard]] std::optional<std::string> javaLowerCaseAscii(std::u16string_view text)
{
    std::string lower;
    for (const char16_t c : text)
    {
        if (c < 0x80)
        {
            const auto ascii = static_cast<char>(c);
            lower.push_back(ascii >= 'A' && ascii <= 'Z' ? static_cast<char>(ascii - 'A' + 'a')
                                                         : ascii);
        }
        else if (const std::optional<std::string_view> mapped =
                     asciiMappingOf(Detail::kJavaLowerCaseToAscii, c))
        {
            lower.append(*mapped);
        }
        else
        {
            return std::nullopt;
        }
    }
    return lower;
}

/// The end of the run of chars from @p begin for which @p predicate holds.
template <class Predicate>
[[nodiscard]] std::size_t skipWhile(std::u16string_view text, std::size_t begin,
                                    Predicate predicate) noexcept
{
    std::size_t end = begin;
    while (end < text.size() && predicate(text[end]))
    {
        ++end;
    }
    return end;
}

// -----------------------------------------------------------------------------------------------
// ExpressionBuilder.build() and PostfixExpression.fromInfix()

/// The Tokenizer's own list of function names (functionNames), which its constructor checks a
/// variable against in lower case: FunctionToken's functions but round, random and log10.
constexpr std::array<std::string_view, 17> kTokenizerFunctionNames{
    "abs",   "acos",  "asin", "atan", "cbrt", "ceil", "cos", "cosh", "exp",
    "expm1", "floor", "log",  "sin",  "sinh", "sqrt", "tan", "tanh",
};

/// What fromInfix() hands to the InfixTranslator: the expression and the Tokenizer's variable
/// names.
struct Infix
{
    std::u16string_view      expression;
    std::vector<std::string> variableNames;
};

/// fromInfix(): when the text has a '=' after its first char, the expression is what follows
/// the first '=', and the part before it names the variables between its first '(' and its first
/// ')', when both come after its first char (String.split(",") of the text between them). A ')'
/// before the '(' is Java's StringIndexOutOfBoundsException.
[[nodiscard]] Result<Infix> fromInfix(std::u16string_view text)
{
    const std::size_t equals = text.find(u'=');
    if (equals == std::u16string_view::npos || equals == 0)
    {
        return Infix{.expression = text, .variableNames = {}};
    }
    const std::u16string_view functionDefinition = text.substr(0, equals);
    Infix                     infix{.expression = text.substr(equals + 1), .variableNames = {}};
    const std::size_t         open  = functionDefinition.find(u'(');
    const std::size_t         close = functionDefinition.find(u')');
    if (open == std::u16string_view::npos || open == 0 || close == std::u16string_view::npos ||
        close == 0)
    {
        return infix;
    }
    if (close < open)
    {
        return failure("StringIndexOutOfBoundsException", "')' before '(' in the part before '='");
    }
    infix.variableNames =
        Strings::splitJava(toUtf8(functionDefinition.substr(open + 1, close - open - 1)), ',');
    return infix;
}

/// The Tokenizer's constructor: no variable named like one of its functions in lower case.
[[nodiscard]] Result<void> checkVariableNames(std::span<const std::string> names)
{
    for (const std::string& name : names)
    {
        if (const std::optional<std::string> lower = javaLowerCaseAscii(Strings::toUtf16(name));
            lower &&
            std::ranges::find(kTokenizerFunctionNames, *lower) != kTokenizerFunctionNames.end())
        {
            return failure(
                "IllegalArgumentException",
                std::format("Variable '{}' can not have the same name as a function", name));
        }
    }
    return {};
}

// -----------------------------------------------------------------------------------------------
// InfixTranslator.substituteUnaryOperators()

/// OperatorToken.isOperator(c).
[[nodiscard]] constexpr bool isOperatorChar(char16_t c) noexcept
{
    return c == u'+' || c == u'-' || c == u'*' || c == u'/' || c == u'^' || c == u'#' || c == u'%';
}

/// substituteUnaryOperators(): whitespace removed, a unary minus written '#' and a unary plus
/// dropped. Unary means at index 0, after '(' or after an operator (and after ',' with the fix of
/// OpenRocket bug 143); lastChar is the last char written so far, or a space while nothing is
/// written yet, so a sign after leading whitespace is binary.
[[nodiscard]] JavaString substituteUnaryOperators(std::u16string_view expression,
                                                  bool                signAfterSeparator)
{
    JavaString out;
    char16_t   lastChar = u' ';
    for (std::size_t at = 0; at < expression.size(); ++at)
    {
        if (!out.empty())
        {
            lastChar = out.back();
        }
        const char16_t c = expression[at];
        // OpenRocket bug 143: Java's test leaves ',' out, so "lclip(Vz,-1)" has a binary minus.
        const bool afterSeparator = signAfterSeparator && lastChar == u',';
        const bool binary =
            at > 0 && lastChar != u'(' && !isOperatorChar(lastChar) && !afterSeparator;
        if (c == u'+')
        {
            if (binary)
            {
                out.push_back(c);
            }
        }
        else if (c == u'-')
        {
            out.push_back(binary ? u'-' : u'#');
        }
        else if (!isJavaWhitespace(c))
        {
            out.push_back(c);
        }
    }
    return out;
}

// -----------------------------------------------------------------------------------------------
// Tokenizer.tokenize()

/// OperatorToken.getOperation(c) for an operator char.
[[nodiscard]] Operation operationOf(char16_t c)
{
    switch (c)
    {
        case u'+':
            return Operation::ADDITION;
        case u'-':
            return Operation::SUBTRACTION;
        case u'*':
            return Operation::MULTIPLICATION;
        case u'/':
            return Operation::DIVISION;
        case u'^':
            return Operation::EXPONENTIATION;
        case u'#':
            return Operation::UNARY_MINUS;
        case u'%':
            return Operation::MODULO;
        default:
            QTROCKET_UNREACHABLE();
    }
}

/// The built-in function a name of the Tokenizer names: isFunction(), FunctionToken's
/// Function.valueOf(name.toUpperCase()).
[[nodiscard]] std::optional<Exp4jCalculable::Function> functionNamed(std::u16string_view name)
{
    const std::optional<std::string> upper = javaUpperCaseAscii(name);
    if (!upper)
    {
        return std::nullopt;
    }
    std::size_t index = 0;
    for (const std::string_view functionName : Exp4jCalculable::kFunctionNames)
    {
        if (functionName == *upper)
        {
            return static_cast<Exp4jCalculable::Function>(index);
        }
        ++index;
    }
    return std::nullopt;
}

/// UnparsableExpressionException(c, i).
[[nodiscard]] std::unexpected<Error> unparsable(char16_t c, std::size_t at)
{
    return failure("UnparsableExpressionException",
                   std::format("Unable to parse character at position {}: '{}'", at,
                               toUtf8(std::u16string_view(&c, 1))));
}

/// The Tokenizer, with its variables and custom functions.
class Tokenizer
{
public:
    Tokenizer(std::span<const std::string>         variableNames,
              std::span<const Exp4jCustomFunction> customFunctions)
      : m_variableNames(variableNames), m_customFunctions(customFunctions)
    {
    }

    /// tokenize() of the text substituteUnaryOperators() made.
    [[nodiscard]] Result<std::vector<Token>> tokenize(std::u16string_view infix) const
    {
        std::vector<Token> tokens;
        std::size_t        at = 0;
        while (at < infix.size())
        {
            const char16_t c = infix[at];
            if (c == u' ')
            {
                ++at;
                continue;
            }
            Result<Token> token = [&] -> Result<Token> {
                if (isNumberPart(c))
                {
                    return readNumber(infix, at);
                }
                if (isJavaLetter(c) || c == u'_' || c == u'$')
                {
                    return readName(infix, at);
                }
                ++at;
                return readSymbol(c, at - 1);
            }();
            if (!token)
            {
                return std::unexpected(std::move(token.error()));
            }
            tokens.push_back(std::move(*token));
        }
        return tokens;
    }

private:
    /// The number at @p at, a run of digits and points through Double.parseDouble, which takes
    /// ASCII digits only; moves @p at past it.
    [[nodiscard]] static Result<Token> readNumber(std::u16string_view infix, std::size_t& at)
    {
        const std::size_t end              = skipWhile(infix, at, isNumberPart);
        std::string       text             = toUtf8(infix.substr(at, end - at));
        at                                 = end;
        const std::optional<double> number = Strings::javaParseDouble(text);
        if (!number)
        {
            return failure("NumberFormatException", std::format("For input string: \"{}\"", text));
        }
        return Token{.kind = TokenKind::NUMBER, .text = std::move(text), .number = *number};
    }

    /// The name at @p at: a variable, a built-in function or a custom function, in that order;
    /// moves @p at past it.
    [[nodiscard]] Result<Token> readName(std::u16string_view infix, std::size_t& at) const
    {
        const std::size_t         begin = at;
        const std::size_t         end   = skipWhile(infix, at + 1, isNamePart);
        const std::u16string_view name  = infix.substr(begin, end - begin);
        std::string               text  = toUtf8(name);
        if (std::ranges::find(m_variableNames, text) != m_variableNames.end())
        {
            at = end;
            return Token{.kind = TokenKind::VARIABLE, .text = std::move(text)};
        }
        if (const std::optional<Exp4jCalculable::Function> function = functionNamed(name))
        {
            at = end;
            return Token{
                .kind = TokenKind::FUNCTION, .text = std::move(text), .function = *function};
        }
        const auto custom = std::ranges::find(m_customFunctions, text, &Exp4jCustomFunction::name);
        if (custom != m_customFunctions.end())
        {
            at = end;
            return Token{.kind  = TokenKind::CUSTOM_FUNCTION,
                         .text  = std::move(text),
                         .index = static_cast<std::size_t>(custom - m_customFunctions.begin())};
        }
        return unparsable(infix[begin], begin);
    }

    /// The token of a char that is no number and no name.
    [[nodiscard]] static Result<Token> readSymbol(char16_t c, std::size_t at)
    {
        const std::string text = toUtf8(std::u16string_view(&c, 1));
        if (c == u',')
        {
            return Token{.kind = TokenKind::SEPARATOR, .text = text};
        }
        if (isOperatorChar(c))
        {
            return Token{.kind = TokenKind::OPERATOR, .text = text, .operation = operationOf(c)};
        }
        if (c == u'(' || c == u'[' || c == u'{')
        {
            return Token{.kind = TokenKind::OPEN_BRACKET, .text = text};
        }
        if (c == u')' || c == u']' || c == u'}')
        {
            return Token{.kind = TokenKind::CLOSE_BRACKET, .text = text};
        }
        return unparsable(c, at);
    }

    std::span<const std::string>         m_variableNames;
    std::span<const Exp4jCustomFunction> m_customFunctions;
};

// -----------------------------------------------------------------------------------------------
// InfixTranslator.toPostfixExpression(): the tokens' mutateStackForInfixTranslation()

/// Operation.precedence.
[[nodiscard]] int precedenceOf(Operation operation) noexcept
{
    switch (operation)
    {
        case Operation::ADDITION:
        case Operation::SUBTRACTION:
            return 1;
        case Operation::MULTIPLICATION:
        case Operation::DIVISION:
        case Operation::MODULO:
            return 2;
        case Operation::EXPONENTIATION:
            return 3;
        case Operation::UNARY_MINUS:
            return 4;
    }
    return 0;
}

/// Operation.leftAssociative.
[[nodiscard]] bool isLeftAssociative(Operation operation) noexcept
{
    return operation != Operation::EXPONENTIATION && operation != Operation::UNARY_MINUS;
}

/// The shunting-yard algorithm over the tokens.
class InfixTranslator
{
public:
    explicit InfixTranslator(const Exp4jExpressionBuilder::Options& options)
      : m_options(options) { }

    /// toPostfixExpression(): the tokens in postfix order. What is left on the stack at the end
    /// goes to the output too, opening brackets included.
    [[nodiscard]] Result<std::vector<Token>> toPostfix(std::vector<Token> tokens)
    {
        for (Token& token : tokens)
        {
            if (Result<void> step = translate(std::move(token)); !step)
            {
                return std::unexpected(std::move(step.error()));
            }
        }
        while (!m_stack.empty())
        {
            moveTopToOutput();
        }
        return std::move(m_output);
    }

private:
    /// The token's mutateStackForInfixTranslation().
    [[nodiscard]] Result<void> translate(Token token)
    {
        switch (token.kind)
        {
            case TokenKind::NUMBER:
            case TokenKind::VARIABLE:
                m_output.push_back(std::move(token));
                return {};
            case TokenKind::FUNCTION:
            case TokenKind::CUSTOM_FUNCTION:
                m_stack.push_back(std::move(token));
                return {};
            case TokenKind::OPERATOR:
                translateOperator(std::move(token));
                return {};
            case TokenKind::OPEN_BRACKET:
                if (++m_depth > m_options.maxBracketDepth)
                {
                    return failure("BracketDepthLimit",
                                   std::format("more than {} brackets open at once",
                                               m_options.maxBracketDepth));
                }
                m_stack.push_back(std::move(token));
                return {};
            case TokenKind::CLOSE_BRACKET:
                return translateClosingBracket();
            case TokenKind::SEPARATOR:
                return translateSeparator();
        }
        QTROCKET_UNREACHABLE();
    }

    void moveTopToOutput()
    {
        m_output.push_back(std::move(m_stack.back()));
        m_stack.pop_back();
    }

    /// OperatorToken.mutateStackForInfixTranslation(): built-in functions on top of the stack go
    /// to the output, and so do operators while this one does not bind tighter; then this one
    /// goes on the stack. A custom function stops it, as Java's test leaves CustomFunction out,
    /// unless the fix of OpenRocket bug 142 moves it as a function.
    void translateOperator(Token token)
    {
        while (!m_stack.empty())
        {
            const Token& before = m_stack.back();
            if (before.kind == TokenKind::OPERATOR)
            {
                const int  precedence = precedenceOf(token.operation);
                const int  above      = precedenceOf(before.operation);
                const bool pops =
                    isLeftAssociative(token.operation) ? precedence <= above : precedence < above;
                if (!pops)
                {
                    break;
                }
            }
            else
            {
                // OpenRocket bug 142: a custom function goes to the output as a function.
                const bool movesAsFunction = before.kind == TokenKind::FUNCTION ||
                                             (m_options.operatorsMoveCustomFunctions &&
                                              before.kind == TokenKind::CUSTOM_FUNCTION);
                if (!movesAsFunction)
                {
                    break;
                }
            }
            moveTopToOutput();
        }
        m_stack.push_back(std::move(token));
    }

    /// ParenthesisToken.mutateStackForInfixTranslation() of a closing bracket: operators and
    /// functions (custom ones too) go to the output down to the nearest opening bracket of any
    /// kind, which is dropped. Without one, Java's peek() of the empty stack throws.
    [[nodiscard]] Result<void> translateClosingBracket()
    {
        while (true)
        {
            if (m_stack.empty())
            {
                return failure("EmptyStackException", "a closing bracket without an opening one");
            }
            if (m_stack.back().kind == TokenKind::OPEN_BRACKET)
            {
                break;
            }
            moveTopToOutput();
        }
        m_stack.pop_back();
        --m_depth;
        return {};
    }

    /// FunctionSeparatorToken.mutateStackForInfixTranslation(): everything goes to the output
    /// down to the nearest opening bracket, which stays. Without one, Java's peek() of the empty
    /// stack throws.
    [[nodiscard]] Result<void> translateSeparator()
    {
        while (true)
        {
            if (m_stack.empty())
            {
                return failure("EmptyStackException", "',' outside brackets");
            }
            if (m_stack.back().kind == TokenKind::OPEN_BRACKET)
            {
                return {};
            }
            moveTopToOutput();
        }
    }

    Exp4jExpressionBuilder::Options m_options;
    std::vector<Token>              m_stack;
    std::vector<Token>              m_output;
    std::size_t                     m_depth{0};
};

// -----------------------------------------------------------------------------------------------
// ExpressionBuilder.build()

/// The text and the Tokenizer's variables of build(): a text without '=' names the builder's
/// variables (Java writes them in front of it as "f(...)=", which fromInfix() takes off again; here
/// they are a list: the class comment says why), any other text names those of its "f(...)=".
[[nodiscard]] Result<Infix> infixOf(std::u16string_view            expression,
                                    std::span<const Exp4jVariable> variables)
{
    if (expression.contains(u'=') || variables.empty())
    {
        return fromInfix(expression);
    }
    Infix infix{.expression = expression, .variableNames = {}};
    for (const Exp4jVariable& variable : variables)
    {
        infix.variableNames.push_back(variable.name());
    }
    return infix;
}

/// InfixTranslator.toPostfixExpression(): the tokens of @p infix in postfix order.
[[nodiscard]] Result<std::vector<Token>> toPostfixExpression(
    const Infix& infix, std::span<const Exp4jCustomFunction> customFunctions,
    const Exp4jExpressionBuilder::Options& options)
{
    const JavaString substituted =
        substituteUnaryOperators(infix.expression, options.signAfterSeparator);
    if (Result<void> checked = checkVariableNames(infix.variableNames); !checked)
    {
        return std::unexpected(std::move(checked.error()));
    }
    Result<std::vector<Token>> tokens =
        Tokenizer(infix.variableNames, customFunctions).tokenize(substituted);
    if (!tokens)
    {
        return std::unexpected(std::move(tokens.error()));
    }
    return InfixTranslator(options).toPostfix(std::move(*tokens));
}

/// The check of build() as it sets every variable of the builder on the program: none may be
/// named like a custom function, as String.equalsIgnoreCase compares.
[[nodiscard]] Result<void> checkCustomFunctionNames(
    std::span<const Exp4jVariable> variables, std::span<const Exp4jCustomFunction> customFunctions)
{
    for (const Exp4jVariable& variable : variables)
    {
        for (const Exp4jCustomFunction& function : customFunctions)
        {
            if (Strings::javaEqualsIgnoreCase(function.name(), variable.name()))
            {
                return failure("UnparsableExpressionException",
                               std::format("variable '{}' cannot have the same name as a custom "
                                           "function {}",
                                           variable.name(), function.name()));
            }
        }
    }
    return {};
}

/// What a program holds beside its postfix form: a slot per variable name the postfix form reads,
/// with the builder's value of it (or none), and the custom functions it calls.
struct ProgramParts
{
    std::vector<std::string>                  slotNames;
    std::vector<std::optional<Exp4jVariable>> slotValues;
    std::vector<Exp4jCustomFunction>          customFunctions;
    /// Of each of customFunctions, its index among the builder's.
    std::vector<std::size_t> customFunctionIndices;

    /// The slot of a VARIABLE token, made when it is the first of its name.
    [[nodiscard]] std::size_t slotOf(const std::string&             name,
                                     std::span<const Exp4jVariable> variables)
    {
        const auto slot = std::ranges::find(slotNames, name);
        if (slot != slotNames.end())
        {
            return static_cast<std::size_t>(slot - slotNames.begin());
        }
        slotNames.push_back(name);
        const auto value = std::ranges::find(variables, name, &Exp4jVariable::name);
        slotValues.push_back(value == variables.end() ? std::nullopt
                                                      : std::optional<Exp4jVariable>(*value));
        return slotNames.size() - 1;
    }

    /// The program's index of the builder's custom function @p index, taken when it is the first
    /// call of it.
    [[nodiscard]] std::size_t functionOf(std::size_t                          index,
                                         std::span<const Exp4jCustomFunction> functions)
    {
        const auto used = std::ranges::find(customFunctionIndices, index);
        if (used != customFunctionIndices.end())
        {
            return static_cast<std::size_t>(used - customFunctionIndices.begin());
        }
        customFunctionIndices.push_back(index);
        customFunctions.push_back(functions[index]);
        return customFunctions.size() - 1;
    }
};

/// The parts of the program of @p postfix, whose VARIABLE and CUSTOM_FUNCTION tokens then index
/// them.
[[nodiscard]] ProgramParts programParts(std::vector<Token>&                  postfix,
                                        std::span<const Exp4jVariable>       variables,
                                        std::span<const Exp4jCustomFunction> customFunctions)
{
    ProgramParts parts;
    for (Token& token : postfix)
    {
        if (token.kind == TokenKind::VARIABLE)
        {
            token.index = parts.slotOf(token.text, variables);
        }
        else if (token.kind == TokenKind::CUSTOM_FUNCTION)
        {
            token.index = parts.functionOf(token.index, customFunctions);
        }
    }
    return parts;
}

}  // namespace

Exp4jExpressionBuilder::Exp4jExpressionBuilder(std::string_view expression)
  : m_expression(Strings::toUtf16(expression))
{
}

Exp4jExpressionBuilder::Exp4jExpressionBuilder(std::u16string expression)
  : m_expression(std::move(expression))
{
}

Exp4jExpressionBuilder& Exp4jExpressionBuilder::withVariable(Exp4jVariable variable)
{
    // VariableSet.add(): the variable of that name goes, the new one comes.
    std::erase_if(m_variables, [&variable](const Exp4jVariable& existing) {
        return existing.name() == variable.name();
    });
    m_variables.push_back(std::move(variable));
    return *this;
}

Exp4jExpressionBuilder& Exp4jExpressionBuilder::withCustomFunction(Exp4jCustomFunction function)
{
    m_customFunctions.push_back(std::move(function));
    return *this;
}

Exp4jExpressionBuilder& Exp4jExpressionBuilder::withCustomFunctions(
    std::span<const Exp4jCustomFunction> functions)
{
    m_customFunctions.insert(m_customFunctions.end(), functions.begin(), functions.end());
    return *this;
}

Exp4jExpressionBuilder& Exp4jExpressionBuilder::withOptions(const Options& options)
{
    m_options = options;
    return *this;
}

Result<Exp4jCalculable> Exp4jExpressionBuilder::build() const
{
    // fromInfix() of the text, then the PostfixExpression's variables and the check of their
    // names.
    const Result<Infix> infix = infixOf(m_expression, m_variables);
    if (!infix)
    {
        return std::unexpected(infix.error());
    }
    Result<std::vector<Token>> postfix = toPostfixExpression(*infix, m_customFunctions, m_options);
    if (!postfix)
    {
        return std::unexpected(std::move(postfix.error()));
    }
    if (Result<void> checked = checkCustomFunctionNames(m_variables, m_customFunctions); !checked)
    {
        return std::unexpected(std::move(checked.error()));
    }
    ProgramParts parts = programParts(*postfix, m_variables, m_customFunctions);
    return Exp4jCalculable(std::move(*postfix), std::move(parts.slotNames),
                           std::move(parts.slotValues), std::move(parts.customFunctions),
                           m_options.arraysKeepStartAndStep);
}

bool Exp4jExpressionBuilder::isName(std::string_view text)
{
    // The Tokenizer's test of a name's first char, then its loop over the others (the
    // whitespace the translation removes first is no part of a name).
    const std::u16string name = Strings::toUtf16(text);
    if (name.empty())
    {
        return false;
    }
    const char16_t first = name.front();
    if (!isJavaLetter(first) && first != u'_' && first != u'$')
    {
        return false;
    }
    return std::ranges::all_of(std::u16string_view(name).substr(1), isNamePart);
}

}  // namespace QtRocket
