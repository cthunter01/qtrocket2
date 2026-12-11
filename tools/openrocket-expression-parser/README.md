# OpenRocket's expression parser and custom expressions: character tables, parity data and replays

`tools/openrocket-expression-parser` writes the generated files of QtRocket's `util/ExpressionParser` (the
port of OpenRocket's `info.openrocket.core.util.ExpressionParser`, the input language of every number field
of the GUI), of the exp4j engine it evaluates with (`util/Exp4jExpressionBuilder`, the port of OpenRocket's
own copy of exp4j, which the custom expressions share) and of the custom expressions
(`simulation/customexpression`, the port of OpenRocket's `info.openrocket.core.simulation.customexpression`).
All of them are committed; neither CMake nor CI ever needs Java. Never edit them by hand: change the
generator or its input and regenerate.

- `JavaCharacterTables.java` writes `src/util/ExpressionParserTables.h` from the JDK alone (no OpenRocket):
  what `java.lang.Character` and `java.lang.String` of JDK 17 (Unicode 13.0) say about the chars the
  parser and the engine look at. Java works on UTF-16 chars, so every table is of the Basic Multilingual
  Plane:
  - `kJavaDigitRuns`: the 550 chars whose `Character.getNumericValue(char)` is 0 to 9, in 73 runs, which
    `ExpressionParser.modify()` replaces with ASCII digits (the digits of every script, superscript and
    subscript digits, circled and Roman numerals up to nine, ...);
  - `kJavaWhitespace`: the chars of `Character.isWhitespace(char)`, which exp4j's `InfixTranslator`
    removes;
  - `kJavaDigits`: the 370 chars of `Character.isDigit(char)`, in 37 runs, which exp4j's `Tokenizer` reads
    as part of a number or a name (a custom expression's text has no `modify()` that replaces them);
  - `kJavaUpperCaseToAscii` and `kJavaLowerCaseToAscii`: the chars beyond ASCII whose
    `String.toUpperCase()` / `toLowerCase()` in en_US is ASCII (in upper case the sharp s, the dotless
    i, the long s and the seven Latin ligatures U+FB00 to U+FB06; in lower case the Kelvin sign), which
    decide how exp4j compares function names and checks a variable's name.

  It fails when the JDK contradicts what the C++ code takes for granted: that every char of
  `Character.isDigit(char)` has a numeric value of 0 to 9 (so the ASCII digits are the only digits left
  after `modify()`), which of `java.util.regex`'s line terminators are whitespace, and that
  `Character.isLetter(char)` is `Character.isLetterOrDigit(char)` of a char that is not
  `Character.isDigit(char)`. Letters are not tabulated here: the engine takes
  `Strings::javaIsLetterOrDigit()`, JDK 17's table of `util/Strings`, of a char that `kJavaDigits` does not
  list.
- `ExpressionParserDumper.java` writes `tests/core/util/ExpressionParserParityCases.h` from OpenRocket's
  own `ExpressionParser`, run in en_US (it takes its decimal separator and minus sign from the default
  locale):
  - `kExpressionParityCases`: OpenRocket's result for every input of `parity-inputs.txt` (the M2 bindings
    scout's 83, the rest of OpenRocket's `ExpressionParserTest`, the quirks, every function, long
    numbers and texts, deep brackets), as raw double bits or invalid;
  - `kSingleCharacterDigits`: every char of the Basic Multilingual Plane (surrogates excluded) that
    OpenRocket's parser takes alone, with its value. It ends up equal to `kJavaDigitRuns`, but by way of
    the parser rather than `Character`.

  `tests/core/util/ExpressionParserTests.cpp` compares QtRocket's parser with both, exactly where
  OpenRocket's value comes from `+ - * / %`, the parsing of numbers, `abs`, `ceil`, `floor`, `round` and
  `sqrt`, and within a tolerance where `^` (`Math.pow`) or a transcendental function is involved
  (`CLAUDE.md`, Portability).
- `parity-inputs.txt`: the inputs, one per line as `<comparison> [<input>]`, the input between the first
  `[` and the last `]` (so leading and trailing spaces survive editors). `<comparison>` is `=` (exactly;
  a NaN as any NaN), `~` (within a tolerance) or `?` (only whether it parses: `random()`). The input is
  printable ASCII with the escapes `\t`, `\n`, `\r`, `\\` and `\uXXXX` (a UTF-16 code unit; a character
  beyond U+FFFF is written as its surrogate pair). Lines starting with `#` are comments. The dumper
  refuses an input that is there twice or a lone surrogate (which UTF-8 cannot carry).
- `CustomExpressionDumper.java` writes, from OpenRocket's own custom expressions run in en_US with its test
  bootstrap (`ServicesForTesting`, compiled from the checkout's test sources) and the bundled motor
  database, for the inputs of `custom-expression-inputs.txt`:
  - `tests/core/simulation/customexpression/CustomExpressionParityCases.h` (about 60 KB): the synthetic
    flight of the M7 scout's probe (21 rows: t = 0.05 i, h = 3 i + 0.25 i^2, m = 0.1 - 0.001 i, Vz = i - 5,
    Vt = |i - 5| + 1, a time step option of 0.05) and three tables. `kCustomExpressionParityCases` (319):
    each expression named "Probe" (symbol "zz") in a new document, `checkExpression()`, the text after the
    index and range sub-expressions were replaced (their `hash()` names renamed `$0`, `$1`, ... in the
    order OpenRocket made them), and `evaluateDouble()` on the synthetic flight as raw bits or the simple
    name of the exception it throws (where QtRocket gives NaN: OpenRocket bug 152).
    `kCustomExpressionCheckCases` (82): `checkName()`, `checkSymbol()`, `checkUnit()`,
    `checkExpression()` and `checkAll()` in a document that holds the expression Kinetic energy (Ek).
    `kCustomExpressionListenerCases` (10): what one `postStep()` of a `CustomExpressionSimulationListener`
    leaves in the synthetic flight.
  - `tests/data/goldens/custom-expressions/replay-<example>.json` (about 260 KB for the four): the stored
    flight of the first simulation of "A simple model rocket", "Clustered motors", "3D printable nose cone
    and fins" and "Two stage high power rocket" (both branches) replayed row by row (`addPoint()`, every
    stored type set, the listener's `postStep()`) with twelve expressions, and the value of each after
    every row. Stored flight data is read and written exactly, so the replays compare value for value
    (the chaotic-flight rule of `CLAUDE.md` forbids that only for fresh flights).

  Where QtRocket fixes one of OpenRocket's bugs, a case says so and carries what OpenRocket answers for an
  equivalent input, so that the tests compare QtRocket's fixed answer with an answer of OpenRocket's: a
  custom function followed by an operator (bug 142: `max(h[0:1])*2` against OpenRocket's
  `(max(h[0:1]))*2`), a sign after `,` (bug 143: `lclip(Vz,-1)` against `lclip(Vz,(-1))`), operators and
  functions that keep a range's start and step (bug 156: `trapz(h[0:1]*2)` against `(trapz(h[0:1]))*2`,
  each checked once against OpenRocket's `ArrayUtils` on the range's samples with the fix emulated, bit
  for bit), the names `$0`, `$1`, ... where two of OpenRocket's `hash()` names are equal (`hash`), and an
  expression named like a built-in type, which OpenRocket lets write into that type's column (bug 145: the
  name with which OpenRocket leaves the built-in columns as QtRocket does). The check cases name the fixes
  that refuse a symbol (bugs 144, 146 and 147) or a name (145) OpenRocket accepts. A test that every case
  the engine's options of bugs 142 and 143 change is marked, and no other, was run once (a scratch program
  over `Exp4jExpressionBuilder` comparing the postfix texts). `custom_expression_goldens_tests.cpp` checks
  the tables and the replays themselves (the sizes, the synthetic flight, the markings, and that each
  replay holds the rows of the stored flight QtRocket loads from its example); the tests of
  `simulation/customexpression` compare QtRocket's custom expressions with them (exactly for `=`, within a
  tolerance for `~`).
- `custom-expression-inputs.txt`: the inputs (its head describes the format): the M7 scout's 175 parity and
  48 check cases and more (every function, the index and range forms, line terminators and other
  scripts, the fixes), the listener cases, the twelve replay expressions and the four examples. The dumper
  refuses `=` for a text with `^` or a transcendental function, `?` for one without `random`, a case that
  is there twice, and a fix of a check OpenRocket already refuses.
- `DumperText.java`: the escapes of the input files and the C++ string literals, shared by both dumpers.
- `logback.xml`: turns off `ExpressionParser`'s log, which warns about every invalid input (the dumper
  asks for over 60,000 of them on purpose), and keeps the rest of OpenRocket's log to its warnings and
  errors.
- `generate.sh`: compiles and runs the generators, writes every file into a work directory (the headers
  formatted with the repository's `.clang-format`) and compares it with the committed one byte for byte;
  with `--check` it only compares (exit status 1 when a file differs).

## Regenerating

With Java 17 (the character data is JDK 17's, Unicode 13.0) and, for the parity data and the custom
expressions, the OpenRocket checkout at the commit of `tests/data/goldens/manifest.json`:

```sh
tools/openrocket-expression-parser/generate.sh            # every file
tools/openrocket-expression-parser/generate.sh --check    # compare only
tools/openrocket-expression-parser/generate.sh tables     # src/util/ExpressionParserTables.h only (JDK only)
OPENROCKET_DIR=/path/to/openrocket tools/openrocket-expression-parser/generate.sh parity
OPENROCKET_DIR=/path/to/openrocket tools/openrocket-expression-parser/generate.sh custom
```

The head of `generate.sh` lists the environment variables (`JAVA`, `JAVAC`, `CLANG_FORMAT`,
`OPENROCKET_DIR`, `OPENROCKET_CLASSPATH`). Without `OPENROCKET_CLASSPATH`, the parity and custom parts build
OpenRocket's core in the checkout with OpenRocket's Gradle wrapper and ask Gradle for its class path, as
`tools/openrocket-test-documents/generate.sh` does; the parity dumper needs only the core's classes and
resources, `slf4j-api` and `logback-classic`/`logback-core`, the custom one also Guice and SQLite's JDBC
driver. The custom part runs on Linux only (its preferences store is kept in the work directory through
`java.util.prefs.userRoot`, which only Linux's implementation reads) and takes about six seconds. The
committed files were written with Temurin 17.0.20.1 and `OPENROCKET_CLASSPATH` set to the compiled classes
and resources of a core built before (commit 5f164fd0e) and the jars of Gradle's cache; the Gradle fallback
has not been run.

The output is deterministic: a regeneration with another update of Java 17 changes only the Java version
in the first comment of each header and in the replays' `openrocket` member. `random()` inputs (`?`) store
no value.
