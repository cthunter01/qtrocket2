#include "QtRocket/simulation/customexpression/CustomExpression.h"

#include <algorithm>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "QtRocket/simulation/FlightDataType.h"
#include "QtRocket/simulation/customexpression/CompiledCustomExpression.h"
#include "QtRocket/simulation/customexpression/CustomExpressionFunctions.h"
#include "QtRocket/unit/UnitGroup.h"
#include "QtRocket/util/Exp4jCalculable.h"
#include "QtRocket/util/Exp4jExpressionBuilder.h"
#include "QtRocket/util/Strings.h"

namespace QtRocket
{

CustomExpression::CustomExpression(std::string name, std::string symbol, std::string unit,
                                   std::string expression)
  : m_name(std::move(name)),
    m_symbol(std::move(symbol)),
    m_unit(std::move(unit)),
    m_expression(std::move(expression))
{
}

void CustomExpression::setName(std::string name)
{
    m_name = std::move(name);
}

void CustomExpression::setSymbol(std::string symbol)
{
    m_symbol = std::move(symbol);
}

void CustomExpression::setUnit(std::string unit)
{
    m_unit = std::move(unit);
}

void CustomExpression::setExpression(std::string expression)
{
    // This is the expression as supplied. Java replaces the index and range sub-expressions and
    // builds the parser here, with the document's symbols as variables; QtRocket compiles a copy
    // when a run starts (CompiledCustomExpression), and the checks compile one of their own.
    m_expression = std::move(expression);
}

const FlightDataType& CustomExpression::getType() const
{
    // Java: UnitGroup.SIUNITS.get(unit), else a new FixedUnitGroup(unit).
    if (const std::optional<UnitGroupId> units = unitGroupFromSiUnit(m_unit))
    {
        return FlightDataType::getType(m_name, m_symbol, *units);
    }
    return FlightDataType::getTypeWithFixedUnit(m_name, m_symbol, m_unit);
}

std::string CustomExpression::toString() const
{
    return "[Expression name=" + m_name + " expression=" + m_expression + " unit=" + m_unit + "]";
}

namespace
{

/// Whether @p text holds any of the chars of @p chars (ASCII each, so a byte search of the UTF-8
/// finds what Java's String.indexOf(char) finds).
[[nodiscard]] bool containsAnyOf(std::string_view text, std::string_view chars) noexcept
{
    return text.find_first_of(chars) != std::string_view::npos;
}

/// Whether @p symbol equals the text of an operator of AVAILABLE_OPERATORS without its brackets
/// and colons (CustomExpression.java:248-251: s.trim().replaceAll("\\(|\\)|\\]|\\[|:", "")).
[[nodiscard]] bool isOperatorText(std::string_view symbol)
{
    return std::ranges::any_of(CustomExpressionFunctions::availableOperators(),
                               [symbol](const CustomExpressionFunctions::Operator& op) {
                                   std::string stripped;
                                   for (const char c : Strings::trim(op.text))
                                   {
                                       if (c != '(' && c != ')' && c != '[' && c != ']' && c != ':')
                                       {
                                           stripped.push_back(c);
                                       }
                                   }
                                   return symbol == stripped;
                               });
}

/// Whether @p symbol names a function of the engine or of the custom expressions, ignoring case
/// (String.equalsIgnoreCase): what the engine refuses as a variable (OpenRocket bug 146).
[[nodiscard]] bool isFunctionName(std::string_view symbol)
{
    const auto named = [symbol](std::string_view name) {
        return Strings::javaEqualsIgnoreCase(symbol, name);
    };
    return std::ranges::any_of(Exp4jCalculable::kFunctionNames, named) ||
           std::ranges::any_of(CustomExpressionFunctions::kFunctionNames, named);
}

}  // namespace

bool CustomExpression::checkSymbol(std::span<const FlightDataType* const> otherTypes) const
{
    if (Strings::isEmpty(m_symbol))
    {
        return false;
    }

    // No bad characters
    if (containsAnyOf(m_symbol, "0123456789.,()[]{}<>:#@%^&*$ "))
    {
        return false;
    }

    // No operators (ignoring brackets)
    if (isOperatorText(m_symbol))
    {
        return false;
    }

    // No already defined symbols. OpenRocket bug 144: Java compares with getAllSymbols(), which
    // leaves out every type whose symbol is this one, so it never refuses a symbol in use.
    const std::string_view trimmed = Strings::trim(m_symbol);
    if (std::ranges::any_of(otherTypes, [trimmed](const FlightDataType* type) {
            return type->getSymbol() == trimmed;
        }))
    {
        return false;
    }

    // OpenRocket bug 146: a symbol named like a function, in any case, makes the engine refuse
    // every expression that has it as a variable (Java compares with the operators' texts only,
    // exactly).
    if (isFunctionName(m_symbol))
    {
        return false;
    }

    // OpenRocket bug 147: a symbol the engine does not read as one name can never be used, and
    // Java puts it unquoted into the regular expression of every later expression.
    return Exp4jExpressionBuilder::isName(m_symbol);
}

bool CustomExpression::checkName(std::span<const FlightDataType* const> otherTypes) const
{
    if (Strings::isEmpty(m_name))
    {
        return false;
    }

    // No characters that could mess things up saving etc
    if (containsAnyOf(m_name, ",()[]{}<>#$"))
    {
        return false;
    }

    // OpenRocket bug 145: Java's getAllNames() is always empty. A name another type has, ignoring
    // case, would make the expression's values the column of that type.
    return std::ranges::none_of(otherTypes, [this](const FlightDataType* type) {
        return Strings::javaEqualsIgnoreCase(type->getName(), m_name);
    });
}

// NOLINTNEXTLINE(readability-convert-member-functions-to-static): Java's instance method
bool CustomExpression::checkUnit() const noexcept
{
    // Currently no restrictions on unit
    return true;
}

bool CustomExpression::checkExpression(std::span<const FlightDataType* const> otherTypes) const
{
    if (Strings::isEmpty(m_expression))
    {
        return false;
    }

    int round  = 0;  // count of bracket openings
    int square = 0;
    for (const char c : m_expression)
    {
        switch (c)
        {
            case '(':
                round++;
                break;
            case ')':
                round--;
                break;
            case '[':
                square++;
                break;
            case ']':
                square--;
                break;
            case ':':
                if (square <= 0)
                {
                    // ": found outside range expression"
                    return false;
                }
                break;
            case '#':
            case '$':
            case '=':
                return false;
            default:
                break;
        }
    }
    if (round != 0 || square != 0)
    {
        // "Expression has unballanced brackets"
        return false;
    }

    // Try to build
    return CompiledCustomExpression::compile(*this, otherTypes).program().has_value();
}

bool CustomExpression::checkAll(std::span<const FlightDataType* const> otherTypes) const
{
    return checkUnit() && checkSymbol(otherTypes) && checkName(otherTypes) &&
           checkExpression(otherTypes);
}

std::vector<const FlightDataType*> CustomExpression::otherTypes(
    std::span<const FlightDataType* const> documentTypes, const CustomExpression& edited)
{
    std::vector<const FlightDataType*> types(documentTypes.begin(), documentTypes.end());
    const auto own = std::ranges::find_if(types, [&edited](const FlightDataType* type) {
        return !type->isBuiltin() && type->getName() == edited.getName() &&
               type->getSymbol() == edited.getSymbol();
    });
    if (own != types.end())
    {
        types.erase(own);
    }
    return types;
}

}  // namespace QtRocket
