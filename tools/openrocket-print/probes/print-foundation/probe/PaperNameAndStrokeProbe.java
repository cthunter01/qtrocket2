package probe;

import java.awt.BasicStroke;
import java.lang.reflect.Method;

import info.openrocket.swing.gui.print.PaperSize;

/**
 * The print foundation's second probe (Milestone 8 run 1, part P1): a dotless i in a paper name
 * (getSizeFromString()'s equalsIgnoreCase), java.awt.BasicStroke's argument checks and defaults.
 * tests/core/print/PaperSizeTests.cpp and PrintStrokeTests.cpp pin what it prints.
 */
public class PaperNameAndStrokeProbe {
    public static void main(String[] args) throws Exception {
        Method fromString = PaperSize.class.getDeclaredMethod("getSizeFromString", String.class);
        fromString.setAccessible(true);
        String[] sizes = {"ans" + (char) 0x131 + " a", "ANS" + (char) 0x130 + " A", "tabloid (ans" + (char) 0x131 + " b)",
                (char) 0x212a + "a"};
        for (String s : sizes) {
            System.out.println("fromString(" + s.length() + " chars)=" + fromString.invoke(null, s));
        }
        stroke(() -> new BasicStroke(-1f));
        stroke(() -> new BasicStroke(1f, BasicStroke.CAP_BUTT, BasicStroke.JOIN_MITER, 0.5f));
        stroke(() -> new BasicStroke(1f, BasicStroke.CAP_BUTT, BasicStroke.JOIN_BEVEL, 0.5f));
        stroke(() -> new BasicStroke(1f, BasicStroke.CAP_BUTT, BasicStroke.JOIN_MITER, 10f, new float[0], 0f));
        stroke(() -> new BasicStroke(1f, BasicStroke.CAP_BUTT, BasicStroke.JOIN_MITER, 10f, new float[] {0, 0}, 0f));
        stroke(() -> new BasicStroke(1f, BasicStroke.CAP_BUTT, BasicStroke.JOIN_MITER, 10f, new float[] {4, -1}, 0f));
        stroke(() -> new BasicStroke(1f, BasicStroke.CAP_BUTT, BasicStroke.JOIN_MITER, 10f, new float[] {4}, -1f));
        stroke(() -> new BasicStroke(1f, BasicStroke.CAP_BUTT, BasicStroke.JOIN_MITER, 0.5f, new float[] {4}, -1f));
        stroke(() -> new BasicStroke(Float.NaN));
        stroke(() -> new BasicStroke(0f));
        BasicStroke s = new BasicStroke(0.7f, BasicStroke.CAP_SQUARE, BasicStroke.JOIN_MITER, 10f, new float[] {4, 6}, 0f);
        System.out.println("width " + s.getLineWidth() + " cap " + s.getEndCap() + " join " + s.getLineJoin() + " miter "
                + s.getMiterLimit() + " phase " + s.getDashPhase() + " dashes " + s.getDashArray().length);
        BasicStroke d = new BasicStroke();
        System.out.println("default width " + d.getLineWidth() + " cap " + d.getEndCap() + " join " + d.getLineJoin()
                + " miter " + d.getMiterLimit() + " dash " + d.getDashArray());
        System.out.println("0.7f*1 " + (1.0f * 0.7f));
    }

    interface Maker { BasicStroke make(); }

    static void stroke(Maker m) {
        try {
            m.make();
            System.out.println("ok");
        } catch (IllegalArgumentException e) {
            System.out.println("IAE " + e.getMessage());
        }
    }
}
