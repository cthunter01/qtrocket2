import java.nio.charset.StandardCharsets;

/**
 * The text helpers of the dumpers of this directory (ExpressionParserDumper and
 * CustomExpressionDumper): the escapes of their input files and the C++ string literals of the
 * headers they write. See README.md.
 */
final class DumperText {

    private DumperText() {
    }

    /** Prints "error: <message>" on standard error and ends the program with status 1. */
    static void fail(String message) {
        System.err.println("error: " + message);
        System.exit(1);
    }

    /**
     * The text of an input: \t, \n, \r, \\ and \\uXXXX unescaped; anything else must be printable ASCII. A lone
     * surrogate is refused (UTF-8 cannot carry it).
     */
    static String unescape(String text, int lineNumber) {
        StringBuilder out = new StringBuilder();
        for (int i = 0; i < text.length(); i++) {
            char c = text.charAt(i);
            if (c < 0x20 || c >= 0x7F) {
                fail("line " + lineNumber + ": write U+" + String.format("%04X", (int) c) + " as an escape");
            }
            if (c != '\\') {
                out.append(c);
                continue;
            }
            if (i + 1 >= text.length()) {
                fail("line " + lineNumber + ": a lone backslash");
            }
            char e = text.charAt(++i);
            switch (e) {
                case 't' -> out.append('\t');
                case 'n' -> out.append('\n');
                case 'r' -> out.append('\r');
                case '\\' -> out.append('\\');
                case 'u' -> {
                    if (i + 4 >= text.length()) {
                        fail("line " + lineNumber + ": a short \\u escape");
                    }
                    out.append((char) Integer.parseInt(text.substring(i + 1, i + 5), 16));
                    i += 4;
                }
                default -> fail("line " + lineNumber + ": unknown escape \\" + e);
            }
        }
        String s = out.toString();
        for (int i = 0; i < s.length(); i++) {
            char c = s.charAt(i);
            if (Character.isHighSurrogate(c) && i + 1 < s.length() && Character.isLowSurrogate(s.charAt(i + 1))) {
                i++;
            } else if (Character.isSurrogate(c)) {
                fail("line " + lineNumber + ": a lone surrogate has no UTF-8 encoding");
            }
        }
        return s;
    }

    /**
     * A C++ string literal of the UTF-8 encoding of s: printable ASCII as itself, the rest in octal
     * (a text of printable ASCII alone as cppAsciiLiteral() writes it). A digit right after an octal
     * escape is an octal escape too: the escape is complete after three digits, but MSVC warns
     * (C4125, an error with /WX) that a decimal digit ends it.
     */
    static String cppUtf8Literal(String s) {
        if (s.chars().allMatch(c -> c >= 0x20 && c < 0x7F)) {
            return cppAsciiLiteral(s);
        }
        StringBuilder out = new StringBuilder("\"");
        boolean afterOctal = false;
        for (byte b : s.getBytes(StandardCharsets.UTF_8)) {
            int v = b & 0xFF;
            if (v == '"' || v == '\\') {
                out.append('\\').append((char) v);
                afterOctal = false;
            } else if (v >= 0x20 && v < 0x7F && !(afterOctal && v >= '0' && v <= '9')) {
                out.append((char) v);
                afterOctal = false;
            } else {
                out.append(String.format("\\%03o", v));
                afterOctal = true;
            }
        }
        return out.append('"').toString();
    }

    /**
     * A C++ string literal of printable ASCII text: a raw string literal when it holds a backslash
     * or a quote (clang-tidy's modernize-raw-string-literal), a plain one otherwise.
     */
    static String cppAsciiLiteral(String s) {
        if (s.indexOf('\\') < 0 && s.indexOf('"') < 0) {
            return "\"" + s + "\"";
        }
        String delimiter = "";
        while (s.contains(")" + delimiter + "\"")) {
            delimiter += "x";
        }
        return "R\"" + delimiter + "(" + s + ")" + delimiter + "\"";
    }
}
