#pragma once

#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "QtRocket/util/Exp4jCalculable.h"
#include "QtRocket/util/Exp4jCustomFunction.h"
#include "QtRocket/util/Exp4jExpressionBuilder.h"
#include "QtRocket/util/Exp4jVariable.h"

namespace QtRocket::Test
{

/// The variables of the probe tools/openrocket-probes/exp4j-engine (Exp4jEngineProbe, its
/// withValues()): x = 2, y = -3.5, a = {1, 2, 3} from 0 by 0.5, b = {10, 20} from 1 by 0.25 and
/// the placeholder p.
[[nodiscard]] std::vector<Exp4jVariable> exp4jProbeVariables();

/// The probe's custom functions (its customFunctions()), each catching what Java throws as
/// OpenRocket's Functions do (an argument without a value gives the placeholder "Invalid"): sum2
/// (two arguments: the sum of their doubles), three (three: 100 a + 10 b + c), len (one: the
/// length of its array), stepof and startof (one: its step, its start), zero (none: 42), pair
/// (one: {u, 2 u} from 5 by 0.5) and kind (one: 0, 1, 2 for a double, an array, a placeholder,
/// -1 for no value).
[[nodiscard]] std::vector<Exp4jCustomFunction> exp4jProbeFunctions();

/// A builder of @p text with the probe's variables and custom functions and @p options.
[[nodiscard]] Exp4jExpressionBuilder exp4jProbeBuilder(
    std::string_view text, const Exp4jExpressionBuilder::Options& options = {});

/// The probe's line of @p variable: "DOUBLE <value>", "ARRAY [<values>] start=<value>
/// step=<value>" or "PLACEHOLDER <name>", a value as Double.toString and its raw bits in hex
/// ("2.0/4000000000000000", "NaN"), text beyond printable ASCII as \uXXXX.
[[nodiscard]] std::string exp4jProbeDescription(const Exp4jVariable& variable);

/// What the probe prints of a case after its CASE line, without the indentation: "BUILD
/// <exception>" when @p builder fails to build, else "POSTFIX [<getExpression()>]" and a second
/// line "RESULT <description>" or "CALC <exception>" of calculate(@p values). An exception is its
/// name alone (the part of the message before ": "); the tests that pin a message compare it
/// themselves.
[[nodiscard]] std::string exp4jTranscriptOf(const Exp4jExpressionBuilder&  builder,
                                            std::span<const Exp4jVariable> values = {});

/// The same of a program: "POSTFIX [...]\nRESULT ..." or "POSTFIX [...]\nCALC ...".
[[nodiscard]] std::string exp4jProgramTranscriptOf(const Exp4jCalculable&         program,
                                                   std::span<const Exp4jVariable> values = {});

}  // namespace QtRocket::Test
