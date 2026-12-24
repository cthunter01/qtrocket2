package probe;

import java.awt.Rectangle;
import java.awt.geom.Arc2D;
import java.awt.geom.Path2D;
import java.awt.geom.Point2D;
import java.awt.geom.Rectangle2D;
import java.io.ByteArrayOutputStream;
import java.io.InputStream;
import java.lang.reflect.Method;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Path;
import java.util.ArrayList;
import java.util.List;

import info.openrocket.swing.gui.print.PaperOrientation;
import info.openrocket.swing.gui.print.PaperSize;
import info.openrocket.swing.gui.print.PrintUnit;

/**
 * The print foundation of Milestone 8 run 1 (part P1): OpenRocket's PrintUnit (every conversion, Double.toString),
 * PaperSize (sizes, names, getSizeFromString(), getDefaultForCountry()), PaperOrientation, the comment regex of
 * /etc/papersize, the papersize file as getDefaultFromEtcPapersize() reads it (each case's bytes in a file named by
 * PAPERCONF, read by a JVM of its own, as Java reads the variable once per process), Arc2D.setArcByCenter() with
 * its start and end points, and Rectangle2D.getBounds() and Path2D.getBounds(). tests/core/print/PrintUnitTests.cpp,
 * PaperSizeTests.cpp, PaperOrientationTests.cpp and tests/core/figure/FigureArcTests.cpp and IntRectangleTests.cpp
 * pin what it prints.
 */
public class PrintFoundationProbe {
    static String d(double v) { return Double.toString(v); }

    public static void main(String[] args) throws Exception {
        String mode = args.length > 0 ? args[0] : "all";
        if (mode.equals("etc")) {
            Method m = PaperSize.class.getDeclaredMethod("getDefaultFromEtcPapersize");
            m.setAccessible(true);
            System.out.println("etc=" + m.invoke(null));
            return;
        }
        double[] values = {0, -0.0, 1, 72, 0.0254, 0.05, 0.1234567, 3.5, -2.25, 1e-9, 12345.678};
        PrintUnit[] units = PrintUnit.values();
        System.out.println("== PrintUnit");
        System.out.println("INCHES_PER_MM=" + d(PrintUnit.INCHES_PER_MM) + " FEET_PER_MM=" + d(PrintUnit.FEET_PER_MM)
                + " MM_PER_INCH=" + d(PrintUnit.MM_PER_INCH));
        for (PrintUnit u : units) {
            for (double v : values) {
                StringBuilder sb = new StringBuilder();
                sb.append(u.name()).append(' ').append(d(v)).append(": in=").append(d(u.toInches(v)))
                        .append(" mm=").append(d(u.toMillis(v))).append(" cm=").append(d(u.toCentis(v)))
                        .append(" m=").append(d(u.toMeters(v))).append(" pt=").append(d(u.toPoints(v)));
                for (PrintUnit s : units) {
                    sb.append(" conv(").append(s.name()).append(")=").append(d(u.convert(v, s)));
                }
                System.out.println(sb);
            }
        }
        System.out.println("== PaperSize");
        for (PaperSize p : PaperSize.values()) {
            System.out.println(p.name() + " '" + p + "' " + p.getSize().getWidth() + "x" + p.getSize().getHeight()
                    + " landscape " + PaperOrientation.LANDSCAPE.orient(p.getSize()).getWidth() + "x"
                    + PaperOrientation.LANDSCAPE.orient(p.getSize()).getHeight() + " rot "
                    + PaperOrientation.LANDSCAPE.orient(p.getSize()).getRotation()
                    + " portrait " + PaperOrientation.PORTRAIT.orient(p.getSize()).getWidth() + "x"
                    + PaperOrientation.PORTRAIT.orient(p.getSize()).getHeight() + " rot "
                    + PaperOrientation.PORTRAIT.orient(p.getSize()).getRotation());
        }
        for (PaperOrientation o : PaperOrientation.values()) {
            System.out.println(o.name() + " '" + o + "'");
        }
        Method fromString = PaperSize.class.getDeclaredMethod("getSizeFromString", String.class);
        fromString.setAccessible(true);
        Method forCountry = PaperSize.class.getDeclaredMethod("getDefaultForCountry", String.class);
        forCountry.setAccessible(true);
        String[] sizes = {"Letter", "letter", "LETTER (ANSI A)", "ansi a", "ANSI B", "tabloid", "  legal\t", "  A4\n",
                "A3", "#A4", "", "a1", "ANSI_D", "ansi d", "ANSI  D", "Ansi C", "A 4", "A4 ", "\u0000A4\u001f",
                "ansi" + (char) 0x131 + " a", "an" + (char) 0x17f + "i b", (char) 0x00a0 + "A4", "A4" + (char) 0x2028,
                "Letter (ansi a)", "Legal ", "A6", (char) 0xfeff + "A4", "letter" + (char) 0x0085};
        for (String s : sizes) {
            System.out.println("fromString(" + esc(s) + ")=" + fromString.invoke(null, s));
        }
        System.out.println("fromString(null)=" + fromString.invoke(null, (Object) null));
        String[] countries = {"US", "cA", "mx", "FI", "xy", "FIN", "a", "A4", "", "us", "Us", "BZ", "CL", "CO", "CR",
                "SV", "GT", "NI", "PA", "PH", "PR", "VE", "GB", "DE", "US\n", " US", (char) 0xe9 + "s", "1A", "U" + (char) 0x131,
                "u" + (char) 0x17f};
        for (String c : countries) {
            System.out.println("forCountry(" + esc(c) + ")=" + forCountry.invoke(null, c));
        }
        System.out.println("forCountry(null)=" + forCountry.invoke(null, (Object) null));
        System.out.println("== comment regex");
        String[] lines = {"", " ", "\t", "# x", "  #x", "#", "A4", " A4", "x#", "\u000b#", "\f", "\r",
                "#" + (char) 0x2028, (char) 0x2028 + "", "#" + (char) 0x0085 + "a", "#" + (char) 0x2029,
                (char) 0x00a0 + "#", "#a" + (char) 0x2028};
        for (String l : lines) {
            System.out.println("comment(" + esc(l) + ")=" + l.matches("^\\s*(#.*|$)"));
        }
        System.out.println("== Arc2D by centre");
        double[][] arcs = {{382, 35, 382, 180, 53.40256118774414}, {10, 20, 5, 0, 90}, {0, 0, 1, 180, 254.55844},
                {100, 50, 25.5, 180, 357.22003173828125}, {0, 0, 2147483647, 180, 0}, {1, 2, 3, -30, -400},
                {0, 0, 0, 180, 216}, {5, 5, -2, 45, 90}};
        for (double[] a : arcs) {
            Arc2D.Double arc = new Arc2D.Double();
            arc.setArcByCenter(a[0], a[1], a[2], a[3], a[4], Arc2D.OPEN);
            Point2D s = arc.getStartPoint();
            Point2D e = arc.getEndPoint();
            System.out.println("arc(" + d(a[0]) + "," + d(a[1]) + "," + d(a[2]) + "," + d(a[3]) + "," + d(a[4])
                    + ") frame " + d(arc.getX()) + "," + d(arc.getY()) + "," + d(arc.getWidth()) + ","
                    + d(arc.getHeight()) + " start " + d(arc.getAngleStart()) + " ext " + d(arc.getAngleExtent())
                    + " sp " + d(s.getX()) + "," + d(s.getY()) + " ep " + d(e.getX()) + "," + d(e.getY()));
        }
        System.out.println("== Rectangle2D.getBounds");
        double[][] rects = {{0, 0, 0, 0}, {0.5, 1.5, 2, 3}, {-0.5, -1.5, 2.25, 3.75}, {1, 2, -1, 3}, {1, 2, 3, -0.0},
                {Double.NaN, 1, 2, 3}, {1, 2, Double.NaN, 3}, {-3, -4, 0, 0}, {2147483646.5, 0, 10, 1},
                {-2147483649.5, -1, 1, 1}, {1e300, 0, 1, 1}, {0.1, 0.2, 0.3, 0.4}, {-0.0, -0.0, 1, 1},
                {3, 4, Double.POSITIVE_INFINITY, 1}, {2.0000000001, 3.9999999999, 1, 1}};
        for (double[] r : rects) {
            Rectangle b = new Rectangle2D.Double(r[0], r[1], r[2], r[3]).getBounds();
            System.out.println("bounds(" + d(r[0]) + "," + d(r[1]) + "," + d(r[2]) + "," + d(r[3]) + ")=" + b.x + ","
                    + b.y + "," + b.width + "," + b.height);
        }
        Path2D.Float p = new Path2D.Float();
        p.moveTo(0.3f, -1.7f);
        p.curveTo(10.2f, 3.1f, 20.9f, -5.5f, 30.0f, 0.5f);
        Rectangle pb = p.getBounds();
        Rectangle2D pb2 = p.getBounds2D();
        System.out.println("path bounds2D " + d(pb2.getX()) + "," + d(pb2.getY()) + "," + d(pb2.getWidth()) + ","
                + d(pb2.getHeight()) + " bounds " + pb.x + "," + pb.y + "," + pb.width + "," + pb.height);
        Path2D.Float empty = new Path2D.Float();
        Rectangle eb = empty.getBounds();
        System.out.println("empty path bounds " + eb.x + "," + eb.y + "," + eb.width + "," + eb.height);
        papersizeFiles();
    }

    /** The bytes of @p ascii, one per char. */
    static byte[] ascii(String ascii) {
        return ascii.getBytes(StandardCharsets.ISO_8859_1);
    }

    /** The bytes of the ints. */
    static byte[] raw(int... values) {
        byte[] bytes = new byte[values.length];
        for (int i = 0; i < values.length; i++) {
            bytes[i] = (byte) values[i];
        }
        return bytes;
    }

    /** The byte arrays one after the other. */
    static byte[] cat(byte[]... parts) {
        ByteArrayOutputStream out = new ByteArrayOutputStream();
        for (byte[] part : parts) {
            out.writeBytes(part);
        }
        return out.toByteArray();
    }

    /**
     * getDefaultFromEtcPapersize() of the papersize files of PaperSizeTests.cpp's kFileCases (a file of each case's
     * bytes), and of a missing file, a directory and an empty name: each in a JVM of its own with PAPERCONF set.
     */
    static void papersizeFiles() throws Exception {
        System.out.println("== papersize files");
        Path dir = Files.createTempDirectory("papersize");
        String[] names = {"crlf", "empty", "comments", "bom", "bad", "noeol", "cr", "blank", "nel", "lsep", "nul"};
        byte[][] contents = {
                ascii("# comment\r\n\r\n   \tletter  \r\nA4\n"),
                new byte[0],
                ascii("# only\n#\n  \n"),
                cat(raw(0xEF, 0xBB, 0xBF), ascii("a4\n")),
                cat(raw(0xFF, 0xFE), ascii("A4\n")),
                ascii("A4"),
                ascii("#x\rlegal\r"),
                ascii("\n\nA5\nletter\n"),
                cat(ascii("A4"), raw(0xC2, 0x85), ascii("\n")),
                cat(ascii("# a"), raw(0xE2, 0x80, 0xA8), ascii("b\nA3\n")),
                cat(raw(0x00), ascii("A4\n")),
        };
        for (int i = 0; i < names.length; i++) {
            Path file = dir.resolve(names[i] + ".txt");
            Files.write(file, contents[i]);
            System.out.println("file(" + names[i] + ")=" + etcPapersize(file.toString()));
        }
        System.out.println("file(missing)=" + etcPapersize(dir.resolve("missing.txt").toString()));
        System.out.println("file(directory)=" + etcPapersize(dir.toString()));
        System.out.println("file(empty name)=" + etcPapersize(""));
    }

    /** What getDefaultFromEtcPapersize() answers with PAPERCONF=@p paperconf, in a JVM of its own. */
    static String etcPapersize(String paperconf) throws Exception {
        List<String> command = new ArrayList<>();
        command.add(Path.of(System.getProperty("java.home"), "bin", "java").toString());
        command.add("-cp");
        command.add(System.getProperty("java.class.path"));
        for (String key : new String[] {"java.awt.headless", "user.language", "user.country", "user.timezone",
                "file.encoding", "user.home", "java.io.tmpdir", "java.util.prefs.userRoot",
                "java.util.prefs.systemRoot", "logback.configurationFile"}) {
            String value = System.getProperty(key);
            if (value != null) {
                command.add("-D" + key + "=" + value);
            }
        }
        command.add(PrintFoundationProbe.class.getName());
        command.add("etc");
        ProcessBuilder builder = new ProcessBuilder(command);
        builder.environment().put("PAPERCONF", paperconf);
        builder.environment().remove("PAPERSIZE");
        builder.redirectError(ProcessBuilder.Redirect.INHERIT);
        Process process = builder.start();
        String answer;
        try (InputStream in = process.getInputStream()) {
            answer = new String(in.readAllBytes(), StandardCharsets.UTF_8).strip();
        }
        if (process.waitFor() != 0 || !answer.startsWith("etc=")) {
            throw new IllegalStateException("the papersize file probe failed: " + answer);
        }
        return answer.substring("etc=".length());
    }

    static String esc(String s) {
        StringBuilder sb = new StringBuilder("\"");
        for (char c : s.toCharArray()) {
            if (c < 0x20 || c > 0x7e) {
                sb.append(String.format("\\u%04x", (int) c));
            } else {
                sb.append(c);
            }
        }
        return sb.append('"').toString();
    }
}
