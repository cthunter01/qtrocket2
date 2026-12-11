#pragma once

#include <cstddef>
#include <limits>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "QtRocket/util/Error.h"
#include "QtRocket/util/Exp4jCalculable.h"
#include "QtRocket/util/Exp4jCustomFunction.h"
#include "QtRocket/util/Exp4jVariable.h"

namespace QtRocket
{

/// OpenRocket's copy of exp4j: a port of de.congrace.exp4j, the modified copy of the exp4j
/// library (an early version, before 0.4) that OpenRocket keeps in its own source tree
/// (core/src/main/java/de/congrace/exp4j), Copyright 2011 frank asseg, under the Apache License,
/// Version 2.0 (NOTICE). Its classes here: Exp4jExpressionBuilder (ExpressionBuilder, with
/// PostfixExpression.fromInfix(), InfixTranslator and Tokenizer), Exp4jCalculable (Calculable,
/// PostfixExpression.calculate() and the tokens), Exp4jVariable (Variable) and
/// Exp4jCustomFunction (CustomFunction). OpenRocket's changes to exp4j are all here: a variable
/// holds a double, an array with a start and a step, or nothing; the operators and functions
/// work element by element on arrays; custom functions take any number of arguments, separated
/// by ','. Two users share the engine: util/ExpressionParser (a number field's text, without
/// variables) and the custom expressions of a simulation (simulation/customexpression). Not
/// ported, as OpenRocket never calls them: withVariableNames(), withVariables(), the deprecated
/// withVariable(name, double), the deprecated PostfixExpression.fromInfix() overloads,
/// AbstractExpression's NumberFormat, CommandlineInterpreter and Example.
///
/// The builder holds the text, its variables (each with a value, which a program may replace)
/// and custom functions; build() translates the text into a program (Exp4jCalculable) the way
/// ExpressionBuilder.build() does:
/// - A text with a '=' after its first char drops everything up to that '=', and its part
///   before the '=' names the variables, between its first '(' and its first ')' and separated by
///   ',' (String.split: trailing empty names dropped): "f(x)=x*10". A ')' before that '(' fails
///   (StringIndexOutOfBoundsException). Any other text names the builder's variables (see the
///   first deviation); a text with '=' at its start keeps it, which no token reads.
/// - Whitespace (Character.isWhitespace) is removed: "1 2" is 12 and "m Vt" is "mVt". A '-' at
///   the start, after '(' or after an operator is the unary minus, written '#' (which the text may
///   also use itself: "#3" is -3); a '+' there is dropped. A sign after whitespace at the start,
///   or after '[', '{' or ',', is a binary operator (after ',' OpenRocket bug 143, which
///   Options::signAfterSeparator fixes).
/// - The tokens: a run of digits (Character.isDigit, of any script) and points is a number, read
///   as Double.parseDouble reads it (only ASCII digits and one point: "1.", ".5" and "007" are
///   numbers, "1.5.2", "." and Arabic-Indic digits are not: NumberFormatException; no sign,
///   exponent or constant: "1e3", "pi" do not parse); a run of letters, digits, '_' and '$' that
///   starts with a letter, '_' or '$' is a variable when it equals a variable's name, else a
///   built-in function when its upper case (String.toUpperCase()) is one ("SQRT", "Sqrt"), else a
///   custom function when it equals one's name exactly (custom functions are case-sensitive:
///   "MEAN" is no "mean"), else the text does not parse; ',' separates a function's arguments;
///   + - * / ^ % and '#' are operators; (), [] and {} are interchangeable brackets ("[2}" is 2).
///   Anything else does not parse (UnparsableExpressionException "Unable to parse character at
///   position <i>: '<c>'", at the first char of a name).
/// - A variable named like one of the seventeen functions of the Tokenizer's own list (the
///   built-in ones but round, random and log10) in lower case (String.toLowerCase()) fails the
///   build (IllegalArgumentException), and so does a variable of the builder whose name equals a
///   custom function's as String.equalsIgnoreCase compares (UnparsableExpressionException).
/// - The shunting-yard algorithm of the tokens' mutateStackForInfixTranslation(): a function, a
///   custom function and an opening bracket go on the operator stack; an operator first moves the
///   built-in functions and the operators that bind at least as tightly (^ and the unary minus:
///   more tightly) from the top of the stack to the output, but no custom function (OpenRocket bug
///   142, behind an option); a closing bracket moves everything down to the nearest opening
///   bracket of any kind and drops that, and ',' moves everything down to it and keeps it (either
///   fails without one: EmptyStackException); a function stays on the stack after its closing
///   bracket, until the next operator, closing bracket, ',' or the end moves it. At the end
///   everything on the stack goes to the output, opening brackets included (which then fail the
///   calculation). Precedence: + - 1, * / % 2, ^ 3 (right-associative), the unary minus 4 (above
///   ^: "-2^2" is 4).
///
/// OpenRocket's quirks that follow, all kept: "2(3)" is 3 and "sqrt(16)(4)" is 2 (the stack's
/// leftovers are dropped); "sqrt(1,2)" is sqrt(2) and "mean(1,2)" mean of 2; "(1" fails only when
/// calculated; a custom function followed by an operator takes the operator's result as its last
/// argument ("max(h)*2" is max(h*2): bug 142); "lclip(x,-1)" is lclip(x-1) with one argument too
/// few (bug 143).
///
/// Failures are a Result with ErrorCode::PARSE whose message starts with the name of the
/// exception Java throws, then ": " and the cause: "UnparsableExpressionException",
/// "NumberFormatException", "IllegalArgumentException", "EmptyStackException" and
/// "StringIndexOutOfBoundsException"; QtRocket's own limit gives "BracketDepthLimit". build()
/// throws nothing.
///
/// Deviations:
/// - Java's build() writes the names of the builder's variables in front of a text without '='
///   as "f(" + names joined by ',' + ")=" and translates that text; here the names are a list,
///   so a name with ',', '(', ')' or '=' in it cannot change what the text says (in Java a
///   variable "e=f" turns "2*3" into an unparsable text, "c,d" makes "c" a variable without a
///   value). Java also keeps that rewritten text, so that a second build() reads only the
///   variables of the first; here every build() reads the builder's variables as they are.
/// - The three fixes of Options, which ExpressionParser leaves off.
/// - The limit Options::maxBracketDepth against hostile input, where Java has none (off unless
///   set).
/// - The case mappings of names are en_US's in every locale (Java takes the default locale's: in
///   Turkish, "SIN" is no sin there).
/// - Two custom functions of one name: the first one given is the one a text calls (Java takes
///   the one its HashSet gives first).
/// - The messages: a cause of QtRocket's where Java's exception has none (EmptyStackException,
///   ClassCastException, NullPointerException), "For input string" for every number Java's
///   Double.parseDouble refuses, and a variable named like a custom function by its name, where
///   Java prints the variable whole ("sum2 is double : {9.0}").
class Exp4jExpressionBuilder
{
public:
    /// What build() does beyond Java's copy of exp4j. The fixes are for the custom expressions
    /// (OpenRocket bugs 142, 143 and 156); util/ExpressionParser leaves them off, and they change
    /// nothing in a text without ',', custom functions and array variables.
    struct Options
    {
        /// OpenRocket bug 142: an operator moves a custom function from the top of the operator
        /// stack to the output, as it moves a built-in function, so that the function is applied
        /// before the operator: "stdev(h[0:1])^2" is the square of the stdev, "lclip(Vz,0)+1"
        /// adds 1 to the clipped value. Java's OperatorToken moves only FunctionTokens and
        /// OperatorTokens, which leaves a custom function on the stack, so the operator's result
        /// becomes its last argument.
        bool operatorsMoveCustomFunctions{false};

        /// OpenRocket bug 143: a '-' or '+' after ',' is a sign, as after '(': "lclip(Vz,-1)"
        /// clips at -1. Java's InfixTranslator takes it as a binary operator, so the function
        /// gets one argument too few.
        bool signAfterSeparator{false};

        /// OpenRocket bug 156: an operator or a built-in function whose result is an array gives
        /// it the start and the step of its first operand that is an array (the argument of a
        /// function), so that "trapz(abs(Vz[0:t]))" integrates over the range's step. Java's
        /// OperatorToken and FunctionToken make the result without them (NaN), so trapz() and
        /// tnear() of a transformed range are NaN. The program keeps the option
        /// (Exp4jCalculable).
        bool arraysKeepStartAndStep{false};

        /// The most brackets open at once that build() takes; more fail ("BracketDepthLimit:
        /// more than <n> brackets open at once"). No limit by default.
        std::size_t maxBracketDepth{std::numeric_limits<std::size_t>::max()};
    };

    /// ExpressionBuilder(expression) of UTF-8 text; a byte that is no part of a well-formed
    /// UTF-8 sequence reads as U+FFFD (Strings::toUtf16()).
    explicit Exp4jExpressionBuilder(std::string_view expression);

    /// ExpressionBuilder(expression) of Java's chars (UTF-16 code units).
    explicit Exp4jExpressionBuilder(std::u16string expression);

    /// withVariable(): @p variable, replacing one of the same name.
    Exp4jExpressionBuilder& withVariable(Exp4jVariable variable);

    /// withCustomFunction().
    Exp4jExpressionBuilder& withCustomFunction(Exp4jCustomFunction function);

    /// withCustomFunctions().
    Exp4jExpressionBuilder& withCustomFunctions(std::span<const Exp4jCustomFunction> functions);

    /// The options of build() (all off by default).
    Exp4jExpressionBuilder& withOptions(const Options& options);

    /// build(): the program, or the failure (class comment). The builder does not change.
    [[nodiscard]] Result<Exp4jCalculable> build() const;

    /// Whether the Tokenizer reads UTF-8 @p text whole as one name: a letter
    /// (Character.isLetter of each UTF-16 char), '_' or '$', then letters, digits
    /// (Character.isDigit, of any script), '_' and '$'; no whitespace, which the translation
    /// removes. An addition: the custom expressions refuse a symbol that is no such name
    /// (OpenRocket bug 147). It says nothing about whether the name is free (a variable named
    /// like a function fails the build, see the class comment).
    [[nodiscard]] static bool isName(std::string_view text);

private:
    std::u16string                   m_expression;
    std::vector<Exp4jVariable>       m_variables;
    std::vector<Exp4jCustomFunction> m_customFunctions;
    Options                          m_options;
};

}  // namespace QtRocket
