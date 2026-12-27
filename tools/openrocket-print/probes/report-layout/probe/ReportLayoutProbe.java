package probe;

import java.awt.image.BufferedImage;
import java.io.ByteArrayOutputStream;
import java.util.Locale;

import com.itextpdf.text.Chunk;
import com.itextpdf.text.Document;
import com.itextpdf.text.Element;
import com.itextpdf.text.Font;
import com.itextpdf.text.Image;
import com.itextpdf.text.PageSize;
import com.itextpdf.text.Paragraph;
import com.itextpdf.text.Phrase;
import com.itextpdf.text.Rectangle;
import com.itextpdf.text.pdf.BaseFont;
import com.itextpdf.text.pdf.PdfBoolean;
import com.itextpdf.text.pdf.PdfContentByte;
import com.itextpdf.text.pdf.PdfName;
import com.itextpdf.text.pdf.PdfPCell;
import com.itextpdf.text.pdf.PdfPTable;
import com.itextpdf.text.pdf.PdfWriter;
import com.itextpdf.text.pdf.draw.VerticalPositionMark;

import info.openrocket.swing.gui.print.ITextHelper;
import info.openrocket.swing.gui.print.PrintUtilities;

import printgoldens.PdfReadBack;

/**
 * The layout of OpenRocket's printed reports (Milestone 8 run 2, part M1): what iText 5.5.13.3 does with the
 * paragraphs, tables and images that DesignReport, PartsDetailVisitorStrategy and MonteCarloReport give it, in the
 * bundled DejaVu Serif. QtRocket lays the reports out itself (the core's print/ReportFontMetrics, ReportParagraph,
 * ReportTable and ReportFlow) and its tests build every case here again: tests/core/print/ReportFontMetricsTests.cpp,
 * ReportTextMeasurerTests.cpp, ReportParagraphTests.cpp, ReportTableTests.cpp and ReportFlowTests.cpp, through
 * ReportLayoutProbeTranscript.h.
 *
 * It prints, first, the font as iText reads it (ITextHelper.getBaseFont()): the advance of every code point of the
 * Basic Multilingual Plane that has a glyph, in thousandths of the font size ("glyph 0041 722"), and a few widths.
 * Then each case: "== case <name>" and the PDF read back (tools/openrocket-print/shared/PdfReadBack.java says how),
 * a document written as PrintController.print() writes it (PrintController.java:80-88: the page size, iText's default
 * margins of 36 points, the strict image sequence and the two viewer preferences).
 *
 * The cells and paragraphs are made by OpenRocket's own helpers (ITextHelper, PrintUtilities) where they are public,
 * and by copies of MonteCarloReport's private ones (table(), addHeaderRow(), addLabelValue(), bodyCell(), addTitle(),
 * addHeading(), addSubheading(), addParagraph(), startNewPage(): MonteCarloReport.java:263-390).
 */
public class ReportLayoutProbe {

	/** A case's content. */
	interface Body {
		void write(Document document, PdfWriter writer) throws Exception;
	}

	public static void main(String[] args) throws Exception {
		font();

		paragraphs();
		spacingAtPageTop();
		emptyParagraph();
		absoluteContent();
		textCells();
		compositeCells();
		wrapping();
		wrappingOnThePage();
		wrappingDates();
		wrappingEdges();
		headerOnlyTable();
		incompleteRow();
		tableOverPages();
		tablesUntilTheBreak();
		oversizeRow();
		paragraphOverPages();
		spacingAtPageFoot();
		tablesAtPageFoot();
		boxes();
		missingGlyph();
		mixedRuns();
		indentAndLineFeed();
		phraseThenTable();
		partsDetailRow();
		phraseAtThePageFoot();
		phraseTabsAndLeadings();
		carriedSpacing();
		blanksAndHugeWords();
		oneLineAtTheFoot();
		nestedRowHigherThanAPage();
		paragraphAfterAPhrase();
	}

	// ---- the font

	static void font() {
		BaseFont font = ITextHelper.getBaseFont();
		System.out.println("== font " + font.getPostscriptFontName());
		for (int c = 0; c <= 0xFFFF; c++) {
			if (font.charExists(c)) {
				System.out.println(String.format(Locale.ROOT, "glyph %04X %d", c, font.getWidth(c)));
			}
		}
		// Beyond the Basic Multilingual Plane (the font's format 12 table, if it has one).
		for (int c : new int[] {0x1D538, 0x1D7D8, 0x1F600, 0x10300}) {
			System.out.println(String.format(Locale.ROOT, "supplementary %05X exists=%b width=%d", c,
					font.charExists(c), font.getWidth(c)));
		}
		for (String text : new String[] {"Altitude", "Rocket Design", "\u200b", "\u00d7", "\u4e2d", "\t", " ",
				"A\u4e2dB", "\ud835\udd38"}) {
			System.out.println(String.format(Locale.ROOT, "width \"%s\" units=%d at9=%s at12=%s",
					PdfReadBack.escape(text), font.getWidth(text), Float.toString(font.getWidthPoint(text, 9)),
					Float.toString(font.getWidthPoint(text, 12))));
		}
		System.out.println(String.format(Locale.ROOT, "ascent at9=%s descent at9=%s",
				Float.toString(font.getFontDescriptor(BaseFont.ASCENT, 9)),
				Float.toString(font.getFontDescriptor(BaseFont.DESCENT, 9))));
		for (Font f : new Font[] {PrintUtilities.NORMAL, PrintUtilities.SMALL, PrintUtilities.BOLD,
				PrintUtilities.BIG_BOLD}) {
			System.out.println(String.format(Locale.ROOT, "style size=%s bold=%b leading1.5=%s chunkWidth=%s",
					Float.toString(f.getSize()), f.isBold(), Float.toString(f.getCalculatedLeading(1.5f)),
					Float.toString(new Chunk("Rocket Design", f).getWidthPoint())));
		}
		System.out.println("default leading paragraph=" + new Paragraph().getTotalLeading() + " phrase="
				+ new Phrase().getTotalLeading() + " createParagraph="
				+ ITextHelper.createParagraph("x", PrintUtilities.SMALL).getTotalLeading() + " createPhrase="
				+ ITextHelper.createPhrase("x", PrintUtilities.SMALL).getTotalLeading() + " paragraph(text, SMALL)="
				+ new Paragraph("x", PrintUtilities.SMALL).getTotalLeading());
	}

	// ---- the cases

	static final String LONG_TEXT = "No valid cached results were available for: First, Second, with a comma and then "
			+ "many more words so that this paragraph has to wrap onto a second line of the page at some place.";

	/** Paragraphs as the reports make them: their leadings and spacings. */
	static void paragraphs() throws Exception {
		run("paragraphs", PageSize.A4, (d, w) -> {
			addTitle(d, "Monte Carlo analysis report");
			addHeading(d, "Report simulation");
			addSubheading(d, "Input uncertainties");
			addParagraph(d, LONG_TEXT);
			addParagraph(d, "Next paragraph");
			// DesignReport's and the parts detail's title: a default paragraph, leading 16 whatever the font.
			PrintUtilities.addText(d, PrintUtilities.BIG_BOLD, "Rocket Design");
			// DesignReport.addFlightData(): a configuration's heading (leading 25 from the second on).
			Paragraph heading = ITextHelper.createParagraph("[A8-3]", PrintUtilities.BOLD);
			heading.setLeading(25);
			heading.setSpacingAfter(3.0f);
			d.add(heading);
			Paragraph centred = new Paragraph("Centred on the page", PrintUtilities.NORMAL);
			centred.setAlignment(Element.ALIGN_CENTER);
			d.add(centred);
			Paragraph centredLong = new Paragraph(LONG_TEXT, PrintUtilities.SMALL);
			centredLong.setAlignment(Element.ALIGN_CENTER);
			centredLong.setSpacingBefore(4);
			d.add(centredLong);
		});
	}

	/** Spacings at the top of a page; a table first on a page. */
	static void spacingAtPageTop() throws Exception {
		run("spacing-at-page-top", PageSize.A6, (d, w) -> {
			// A heading's spacing before is skipped on an empty page, its spacing after is not.
			addHeading(d, "Top heading");
			PdfPTable summary = table(2, new float[] {1.2f, 2.3f});
			addLabelValue(summary, "Seed", "1234");
			d.add(summary);
			addSubheading(d, "Input uncertainties");
			// A table first on a page that a forced new page made: no spacing before.
			startNewPage(d, w);
			PdfPTable first = table(2, new float[] {1.2f, 2.3f});
			addLabelValue(first, "Dispersed runs", "2");
			d.add(first);
			addParagraph(d, "After the first table");
			// An empty paragraph's spacing after, first on a page: skipped; then DesignReport's first heading, with
			// leading 0 at the page's top, its spacing after and a table with a spacing before.
			startNewPage(d, w);
			Paragraph empty = new Paragraph();
			empty.setSpacingAfter(20);
			d.add(empty);
			Paragraph heading = ITextHelper.createParagraph("[A8-0]", PrintUtilities.BOLD);
			heading.setLeading(0);
			heading.setSpacingAfter(3.0f);
			d.add(heading);
			PdfPTable afterHeading = table(2, new float[] {1.2f, 2.3f});
			addLabelValue(afterHeading, "After", "heading");
			d.add(afterHeading);
			// A paragraph of leading 0 at the top of a page and no spacing after it: the page is not empty, yet
			// nothing of the page's height is used. Then a table with a spacing before.
			startNewPage(d, w);
			Paragraph zero = ITextHelper.createParagraph("[A8-5]", PrintUtilities.BOLD);
			zero.setLeading(0);
			d.add(zero);
			PdfPTable afterZero = table(2, new float[] {1.2f, 2.3f});
			addLabelValue(afterZero, "After", "zero");
			d.add(afterZero);
			// The same and then a paragraph with a spacing before.
			startNewPage(d, w);
			Paragraph zeroAgain = ITextHelper.createParagraph("[A8-7]", PrintUtilities.BOLD);
			zeroAgain.setLeading(0);
			d.add(zeroAgain);
			addSubheading(d, "After a heading of leading 0");
		});
	}

	/** An empty paragraph (DesignReport.java:288-293): its spacing and the leading it leaves. */
	static void emptyParagraph() throws Exception {
		run("empty-paragraph", PageSize.A6, (d, w) -> {
			d.add(new Paragraph(10, "leading 10", PrintUtilities.NORMAL));
			Paragraph empty = new Paragraph();
			empty.setSpacingAfter(50);
			d.add(empty);
			// The image's top is half the current leading below: 16 (the empty paragraph's) or 10.
			d.add(image(40, 20));
			d.add(new Paragraph(10, "after the image", PrintUtilities.NORMAL));
			Paragraph before = new Paragraph();
			before.setSpacingBefore(7);
			before.setSpacingAfter(9);
			d.add(before);
			d.add(new Paragraph(12, "after spacings 7 and 9", PrintUtilities.NORMAL));
		});
	}

	/** Content written at absolute coordinates (DesignReport's figure and data lines) and the page's emptiness. */
	static void absoluteContent() throws Exception {
		run("absolute-content", PageSize.A6, (d, w) -> {
			// Text written directly, then a heading with a spacing before, first in the document's flow.
			absoluteText(w, "absolute 1", 100, 300);
			addHeading(d, "After absolute content");
			// A new page that is not forced, after absolute content alone: is there a new page?
			d.newPage();
			absoluteText(w, "absolute 2", 100, 300);
			d.newPage();
			addHeading(d, "After an unforced new page");
			// Two unforced new pages in a row make one page break; a forced one makes an empty page.
			d.newPage();
			d.newPage();
			d.add(new Paragraph(10, "after two unforced new pages", PrintUtilities.NORMAL));
			startNewPage(d, w);
			startNewPage(d, w);
			d.add(new Paragraph(10, "after two forced new pages", PrintUtilities.NORMAL));
		});
		// A new page last in the document: is the page it starts written?
		run("trailing-new-page/unforced", PageSize.A6, (d, w) -> {
			d.add(new Paragraph(10, "before an unforced new page", PrintUtilities.NORMAL));
			d.newPage();
		});
		run("trailing-new-page/forced", PageSize.A6, (d, w) -> {
			d.add(new Paragraph(10, "before a forced new page", PrintUtilities.NORMAL));
			startNewPage(d, w);
		});
		run("trailing-new-page/forced-twice", PageSize.A6, (d, w) -> {
			d.add(new Paragraph(10, "before two forced new pages", PrintUtilities.NORMAL));
			startNewPage(d, w);
			startNewPage(d, w);
		});
	}

	/** MonteCarloReport's tables: cells made from a phrase. */
	static void textCells() throws Exception {
		run("text-cells", PageSize.A4, (d, w) -> {
			addHeading(d, "Simulation 1");
			PdfPTable summary = table(4, new float[] {1.2f, 2.3f, 1.2f, 2.3f});
			addLabelValue(summary, "Flight configuration", "[A8-0]");
			addLabelValue(summary, "Seed", "1234");
			addLabelValue(summary, "Dispersed runs", "2");
			addLabelValue(summary, "Analysis runtime", "0 s");
			d.add(summary);
			addSubheading(d, "Input uncertainties");
			PdfPTable uncertainties = table(3, new float[] {2.4f, 1.4f, 1.2f});
			addHeaderRow(uncertainties, "Parameter", "Distribution", "Spread");
			uncertainties.addCell(bodyCell("Wind direction"));
			uncertainties.addCell(bodyCell("Uniform (\u00b1)"));
			uncertainties.addCell(bodyCell("5 \u00b0"));
			PdfPCell none = bodyCell("No input uncertainty was enabled.");
			none.setColspan(3);
			uncertainties.addCell(none);
			uncertainties.addCell(bodyCell("Launch rod angle"));
			PdfPCell two = bodyCell("spans two columns");
			two.setColspan(2);
			uncertainties.addCell(two);
			d.add(uncertainties);
			addSubheading(d, "Trajectory outcomes");
			PdfPTable outcomes = table(4, new float[] {2.4f, 1, 1, 1});
			addHeaderRow(outcomes, "Trajectory", "Valid", "Failed", "Total");
			outcomes.addCell(bodyCell("Landing: Sustainer"));
			outcomes.addCell(bodyCell("2"));
			outcomes.addCell(bodyCell("0"));
			outcomes.addCell(bodyCell("2"));
			d.add(outcomes);
			PdfPTable metrics = table(8, new float[] {2.2f, 1, 1, 1, 1, 1, 1, 1});
			addHeaderRow(metrics, "Metric", "Nominal", "Mean", "Median", "Std. dev.", "P5", "P95", "Valid runs");
			metrics.addCell(bodyCell("Apogee (m)"));
			for (int i = 0; i < 6; i++) {
				metrics.addCell(bodyCell("123.456"));
			}
			metrics.addCell(bodyCell("2 / 2"));
			d.add(metrics);
			// A header row whose texts wrap: centred line by line.
			PdfPTable narrow = table(8, new float[] {1, 1, 1, 1, 1, 1, 1, 9});
			addHeaderRow(narrow, "Standard deviation", "Valid runs", "A", "B", "C", "D", "E", "wide");
			for (int i = 0; i < 8; i++) {
				narrow.addCell(bodyCell("v" + i));
			}
			d.add(narrow);
		});
	}

	/** DesignReport's parent table with its two nested tables: cells made by ITextHelper.createCell(). */
	static void compositeCells() throws Exception {
		run("composite-cells", PageSize.A4, (d, w) -> {
			PrintUtilities.addText(d, PrintUtilities.BIG_BOLD, "Rocket Design");
			Paragraph space = new Paragraph();
			space.setSpacingAfter(120);
			d.add(space);
			designReportConfiguration(d, "[C6-3]", 0, 8,
					new String[][] {{"E12 (\u00d72)", "3.48 N", "0.663 s", "9.73 N", "2.32 Ns", "5.49:1", "3.3 g",
							"54/156 mm"}}, true);
			designReportConfiguration(d, "[AeroTech-H128W-M; C6-0]", 25, 8,
					new String[][] {
							{"AeroTech-H128W-M", "3.48 N", "0.663 s", "9.73 N", "2.32 Ns", "5.49:1", "3.3 g",
									"Supercalifragilistic"},
							{"C6", "4.74 N", "1.86 s", "14.1 N", "8.82 Ns", "1.18:1", "12.3 g", "18/70 mm"}},
					false);
			// A configuration without motors: the motor table has its header row alone, which is its last row and as
			// such as high as its cell (a table in a cell extends its last row), the header cells' borders with it.
			designReportConfiguration(d, "[No motors]", 25, 8, new String[][] {}, false);
			// A configuration without flight data: the parent table has one cell, an incomplete row: not printed.
			designReportConfiguration(d, null, 25, 0,
					new String[][] {{"C6", "4.74 N", "1.86 s", "14.1 N", "8.82 Ns", "1.18:1", "12.3 g", "18/70 mm"}},
					false);
			d.add(ITextHelper.createParagraph("after the incomplete table", PrintUtilities.NORMAL));
		});
	}

	/**
	 * One configuration as DesignReport.writeToDocument() writes it (DesignReport.java:299-318): addFlightData()
	 * (532-591; none for a null heading) and addMotorData() (375-520) with the rows {@code motors}, the first with a
	 * top border, and the "Total:" row.
	 */
	static void designReportConfiguration(Document d, String heading, int leading, int labelRows, String[][] motors,
			boolean total) throws Exception {
		designReportConfiguration(d, heading, leading, labelRows, motors, total, false);
	}

	/** With {@code splitsAtOnce} the parent table splits its row on the first page it tries: QtRocket's fix. */
	static void designReportConfiguration(Document d, String heading, int leading, int labelRows, String[][] motors,
			boolean total, boolean splitsAtOnce) throws Exception {
		PdfPTable parent = new PdfPTable(2);
		parent.setSplitLate(!splitsAtOnce);
		parent.setWidthPercentage(100);
		parent.setHorizontalAlignment(Element.ALIGN_LEFT);
		parent.setSpacingBefore(0);
		parent.setWidths(new int[] {1, 3});
		if (heading != null) {
			PdfPTable labelTable = new PdfPTable(2);
			labelTable.setWidths(new int[] {3, 2});
			final Paragraph chunk = ITextHelper.createParagraph(heading, PrintUtilities.BOLD);
			chunk.setLeading(leading);
			chunk.setSpacingAfter(3.0f);
			d.add(chunk);
			String[] labels = {"Altitude", "Flight Time", "Time to Apogee", "Optimum Delay", "Velocity off Pad",
					"Max Velocity", "Velocity at Deployment", "Landing Velocity"};
			String[] values = {"50.6 m", "22.4 s", "3.01 s", "1.24 s", "14.2 m/s", "30.7 m/s", "2.64 m/s",
					"7.36 m/s"};
			for (int i = 0; i < labelRows; i++) {
				PdfPCell cell = ITextHelper.createCell(labels[i % labels.length], 2, 2);
				if (i == 0) {
					cell.setUseBorderPadding(false);
					cell.setBorderWidthTop(0.0f);
				}
				labelTable.addCell(cell);
				labelTable.addCell(ITextHelper.createCell(values[i % values.length], 2, 2));
			}
			PdfPCell c = new PdfPCell(labelTable);
			c.setBorder(PdfPCell.RIGHT);
			c.setBorderWidthTop(0);
			c.setTop(0);
			parent.addCell(c);
		}
		PdfPTable motorTable = new PdfPTable(8);
		motorTable.setWidthPercentage(68);
		motorTable.setHorizontalAlignment(Element.ALIGN_LEFT);
		String[] heads = {"Motor", "Avg Thrust", "Burn Time", "Max Thrust", "Total Impulse", "Thrust to Wt",
				"Motor Wt", "Size"};
		final int mPad = 10;
		for (int i = 0; i < 8; i++) {
			PdfPCell cell = ITextHelper.createCell(heads[i], PdfPCell.BOTTOM, PrintUtilities.SMALL);
			if (i == 0) {
				cell.setPaddingLeft(mPad);
			}
			motorTable.addCell(cell);
		}
		boolean topBorder = true;
		for (String[] motor : motors) {
			int border = topBorder ? Rectangle.TOP : Rectangle.NO_BORDER;
			topBorder = false;
			for (int i = 0; i < 8; i++) {
				PdfPCell cell = ITextHelper.createCell(motor[i], border);
				if (i == 0) {
					cell.setPaddingLeft(mPad);
				}
				motorTable.addCell(cell);
			}
		}
		if (total) {
			int border = Rectangle.TOP;
			final PdfPCell motorVCell = ITextHelper.createCell("Total:", border);
			motorVCell.setPaddingLeft(mPad);
			motorTable.addCell(motorVCell);
			motorTable.addCell(ITextHelper.createCell("", border));
			motorTable.addCell(ITextHelper.createCell("", border));
			motorTable.addCell(ITextHelper.createCell("", border));
			motorTable.addCell(ITextHelper.createCell("4.64 Ns", border));
			motorTable.addCell(ITextHelper.createCell("10.98:1", border));
			motorTable.addCell(ITextHelper.createCell("6.6 g", border));
			motorTable.addCell(ITextHelper.createCell("", border));
		}
		PdfPCell c = new PdfPCell(motorTable);
		c.setBorder(PdfPCell.LEFT);
		c.setBorderWidthTop(0.0f);
		parent.addCell(c);
		d.add(parent);
	}

	static final String[] WRAPPING_TEXTS = {
			"Maximum Mach number (\u200b)",
			"Maximum acceleration during the whole flight (m/s\u00b2)",
			"Supercalifragilisticexpialidocious-word-with-hyphens-in-it",
			"123456789012345678901234567890",
			"AeroTech-H128W-M",
			"Launched 2026-12-24 or 24-12-2026 or 1-2-3 or 12-24",
			"two  blanks   and three, a trailing blank ",
			" a leading blank and a word",
			"zero\u200bwidth\u200bspaces\u200bbetween\u200bthe\u200bwords\u200bof\u200bthis\u200btext",
			"a-b-c-d-e-f-g-h-i-j-k-l-m-n-o-p-q-r-s-t-u-v-w-x-y-z-a-b-c-d-e-f-g-h-i-j-k-l-m-n-o-p-q",
			"x",
			"",
	};

	/** Line breaking in cells: blanks, hyphens, zero width spaces, words too long for a line, dates. */
	static void wrapping() throws Exception {
		run("wrapping", PageSize.A4, (d, w) -> {
			// Cells made from a phrase (MonteCarloReport.bodyCell()), 8 columns.
			PdfPTable text = table(8, new float[] {2.2f, 1, 1, 1, 1, 1, 1, 1});
			addHeaderRow(text, "Metric", "Nominal", "Mean", "Median", "Std. dev.", "P5", "P95", "Valid runs");
			for (int i = 0; i < WRAPPING_TEXTS.length; i++) {
				text.addCell(bodyCell(WRAPPING_TEXTS[i]));
				for (int k = 1; k < 8; k++) {
					text.addCell(bodyCell(WRAPPING_TEXTS[(i + k) % WRAPPING_TEXTS.length]));
				}
			}
			d.add(text);
			// Cells made by ITextHelper.createCell() (DesignReport's motor table: 8 columns, the first padded by 10).
			PdfPTable composite = new PdfPTable(8);
			composite.setWidthPercentage(100);
			for (int i = 0; i < WRAPPING_TEXTS.length; i++) {
				for (int k = 0; k < 8; k++) {
					PdfPCell cell = ITextHelper.createCell(WRAPPING_TEXTS[(i + k) % WRAPPING_TEXTS.length],
							Rectangle.NO_BORDER);
					if (k == 0) {
						cell.setPaddingLeft(10);
					}
					composite.addCell(cell);
				}
			}
			d.add(composite);
		});
	}

	/** Line breaking of paragraphs on the page: the same texts on a narrow page. */
	static void wrappingOnThePage() throws Exception {
		run("wrapping-on-the-page", new Rectangle(140, 2000), (d, w) -> {
			for (String text : WRAPPING_TEXTS) {
				d.add(new Paragraph(text, PrintUtilities.NORMAL));
			}
			for (String text : WRAPPING_TEXTS) {
				d.add(new Paragraph(text, PrintUtilities.SMALL));
			}
		});
	}

	static final String[] DATE_TEXTS = {
			"Day 2026-12-24",
			"Day 2026-12-24 and 2026-12-24",
			"Day 2026-12-24 and 1999-01-02",
			"and 1999-01-02 was a day",
	};

	/**
	 * Dates: iText does not break after a hyphen of a date. Which dates of a text: the first, its repeats, another
	 * one? On the page, in a cell made from a phrase and in one made by createCell(), each about 68 points wide.
	 */
	static void wrappingDates() throws Exception {
		run("wrapping-dates", new Rectangle(140, 1000), (d, w) -> {
			for (String text : DATE_TEXTS) {
				d.add(new Paragraph(text, PrintUtilities.NORMAL));
			}
			// Two dates on one line, the second across the line's end.
			d.add(new Paragraph(TWO_DATES, PrintUtilities.SMALL));
			PdfPTable text = new PdfPTable(1);
			text.setWidthPercentage(100);
			text.setSpacingBefore(5);
			text.setSpacingAfter(10);
			for (String value : DATE_TEXTS) {
				PdfPCell cell = new PdfPCell(new Phrase(value, PrintUtilities.NORMAL));
				cell.setBorder(Rectangle.NO_BORDER);
				cell.setPadding(3);
				text.addCell(cell);
			}
			text.addCell(bodyCell(TWO_DATES));
			d.add(text);
			PdfPTable composite = new PdfPTable(1);
			composite.setWidthPercentage(100);
			for (String value : DATE_TEXTS) {
				composite.addCell(ITextHelper.createCell(value, Rectangle.NO_BORDER));
			}
			composite.addCell(ITextHelper.createCell(TWO_DATES, Rectangle.NO_BORDER, PrintUtilities.SMALL));
			d.add(composite);
		});
	}

	static final String TWO_DATES = "1999-01-02 2026-12-24 x";

	/**
	 * Line breaking at its edges: a line that ends exactly where one of three blanks would begin, and a line too
	 * narrow for a single character. On the page and in a cell made by createCell() (padding 2), both as wide.
	 */
	static void wrappingEdges() throws Exception {
		BaseFont font = ITextHelper.getBaseFont();
		float word = font.getWidthPoint("abcdefgh", 9);
		float blank = font.getWidthPoint(" ", 9);
		for (int blanks = 0; blanks < 3; blanks++) {
			// The room for the word, the blanks before the one that does not fit, and a point.
			float room = word + blanks * blank + 1;
			run("wrapping-edges/page-blank-" + (blanks + 1), new Rectangle(72 + room, 300), (d, w) -> {
				d.add(new Paragraph("abcdefgh   ij", PrintUtilities.NORMAL));
				d.add(new Paragraph("abcdefgh   ", PrintUtilities.NORMAL));
				d.add(new Paragraph("next", PrintUtilities.NORMAL));
			});
			run("wrapping-edges/cell-blank-" + (blanks + 1), new Rectangle(72 + 4 + room, 300), (d, w) -> {
				PdfPTable table = new PdfPTable(1);
				table.setWidthPercentage(100);
				table.addCell(ITextHelper.createCell("abcdefgh   ij", Rectangle.NO_BORDER));
				table.addCell(ITextHelper.createCell("abcdefgh   ", Rectangle.NO_BORDER));
				table.addCell(ITextHelper.createCell("next", Rectangle.NO_BORDER));
				d.add(table);
			});
		}
		// Runs on the page: a run that moves to the next line as a whole, after a run that ends with two blanks.
		run("wrapping-edges/page-runs", PageSize.A6, (d, w) -> {
			Paragraph unbroken = new Paragraph();
			unbroken.setLeading(14);
			unbroken.add(chunk("Some words before  ", PrintUtilities.NORMAL));
			unbroken.add(chunk("AnUnbrokenRunThatDoesNotFitTheRestOfTheLine", PrintUtilities.BOLD));
			d.add(unbroken);
			// A run that begins with a blank and has no room for its first word.
			Paragraph afterBlank = new Paragraph();
			afterBlank.setLeading(14);
			afterBlank.add(chunk("Some words before and some more words", PrintUtilities.NORMAL));
			afterBlank.add(chunk(" AnUnbrokenRunAfterABlank", PrintUtilities.BOLD));
			afterBlank.add(chunk(" and more", PrintUtilities.NORMAL));
			d.add(afterBlank);
		});
		// A line narrower than its first character: 5 points for a "W" of 9.
		run("wrapping-edges/page-too-narrow", new Rectangle(72 + 5, 300), (d, w) -> {
			d.add(new Paragraph("WW i", PrintUtilities.NORMAL));
		});
		run("wrapping-edges/cell-too-narrow", new Rectangle(72 + 4 + 5, 300), (d, w) -> {
			PdfPTable table = new PdfPTable(1);
			table.setWidthPercentage(100);
			table.addCell(ITextHelper.createCell("WW i", Rectangle.NO_BORDER));
			d.add(table);
		});
		// Runs with a date each, in a cell and on the page; an empty line and blanks around a line feed.
		run("wrapping-edges/runs-and-line-feeds", new Rectangle(72 + 4 + 68, 400), (d, w) -> {
			PdfPTable table = new PdfPTable(1);
			table.setWidthPercentage(100);
			PdfPCell dates = new PdfPCell();
			dates.setBorder(Rectangle.NO_BORDER);
			Phrase phrase = new Phrase();
			phrase.setLeading(12.0f);
			phrase.add(chunk("Day 2026-12-24 ", PrintUtilities.NORMAL));
			phrase.add(chunk("and 1999-01-02", PrintUtilities.BOLD));
			dates.addElement(phrase);
			table.addCell(dates);
			table.addCell(bodyCell("a\n\nb"));
			table.addCell(bodyCell("c \n d"));
			table.addCell(ITextHelper.createCell("e\n\nf", Rectangle.NO_BORDER));
			d.add(table);
			d.add(new Paragraph("g \n h", PrintUtilities.NORMAL));
			Paragraph runs = new Paragraph();
			runs.setLeading(14);
			runs.add(chunk("Day 2026-12-24 ", PrintUtilities.NORMAL));
			runs.add(chunk("and 1999-01-02", PrintUtilities.BOLD));
			d.add(runs);
		});
		// A line feed at a text's end: is there an empty line behind it?
		run("wrapping-edges/trailing-line-feed", new Rectangle(72 + 4 + 68, 400), (d, w) -> {
			PdfPTable table = new PdfPTable(1);
			table.setWidthPercentage(100);
			table.addCell(bodyCell("i\n"));
			table.addCell(ITextHelper.createCell("j\n", Rectangle.NO_BORDER));
			table.addCell(bodyCell("after the cells"));
			d.add(table);
			d.add(new Paragraph("k\n", PrintUtilities.NORMAL));
			d.add(new Paragraph("l", PrintUtilities.NORMAL));
		});
		// A row of three lines beside cells aligned to its middle: made by createCell() and from a phrase.
		run("wrapping-edges/middle", PageSize.A6, (d, w) -> {
			PdfPTable table = new PdfPTable(3);
			table.setWidthPercentage(100);
			table.addCell(ITextHelper.createCell("one\ntwo\nthree", Rectangle.BOX));
			PdfPCell middle = ITextHelper.createCell("middle", Rectangle.BOTTOM);
			middle.setVerticalAlignment(Element.ALIGN_MIDDLE);
			table.addCell(middle);
			PdfPCell middleText = bodyCell("text mode");
			middleText.setVerticalAlignment(Element.ALIGN_MIDDLE);
			table.addCell(middleText);
			d.add(table);
		});
	}

	/** A table with header rows alone is not printed and takes no space. */
	static void headerOnlyTable() throws Exception {
		run("header-only-table", PageSize.A6, (d, w) -> {
			addSubheading(d, "Before");
			PdfPTable headerOnly = table(3, new float[] {2.4f, 1.4f, 1.2f});
			addHeaderRow(headerOnly, "Parameter", "Distribution", "Spread");
			d.add(headerOnly);
			addSubheading(d, "After the header-only table");
			PdfPTable empty = table(3, new float[] {2.4f, 1.4f, 1.2f});
			d.add(empty);
			addSubheading(d, "After the empty table");
		});
	}

	/** A row that lacks cells is dropped; a table with nothing else is not printed. */
	static void incompleteRow() throws Exception {
		run("incomplete-row", PageSize.A6, (d, w) -> {
			addSubheading(d, "Before");
			PdfPTable lonely = table(2, new float[] {1, 1});
			lonely.addCell(bodyCell("lonely"));
			d.add(lonely);
			addSubheading(d, "After the table of one cell");
			PdfPTable threeCells = table(2, new float[] {1, 1});
			threeCells.addCell(bodyCell("first"));
			threeCells.addCell(bodyCell("second"));
			threeCells.addCell(bodyCell("third"));
			d.add(threeCells);
			addSubheading(d, "After the table of three cells");
			PdfPTable headerAndHalf = table(2, new float[] {1, 1});
			addHeaderRow(headerAndHalf, "Head 1", "Head 2");
			headerAndHalf.addCell(bodyCell("half a row"));
			d.add(headerAndHalf);
			addSubheading(d, "After the header and half a row");
		});
	}

	/** A table longer than a page: the header rows again on each page. */
	static void tableOverPages() throws Exception {
		run("table-over-pages", PageSize.A6, (d, w) -> {
			addHeading(d, "Heading");
			PdfPTable table = table(3, new float[] {2.4f, 1.4f, 1.2f});
			addHeaderRow(table, "Parameter", "Distribution", "Spread");
			for (int i = 0; i < 60; i++) {
				table.addCell(bodyCell("row " + i));
				table.addCell(bodyCell("Uniform"));
				table.addCell(bodyCell("5"));
			}
			d.add(table);
			addParagraph(d, "After the long table");
			// Without header rows, rows of two heights.
			PdfPTable plain = table(2, new float[] {1, 1});
			for (int i = 0; i < 40; i++) {
				addLabelValue(plain, "label " + i, "value " + i);
			}
			d.add(plain);
			addParagraph(d, "After the plain table");
		});
	}

	/** DesignReport's configurations, one after the other, until a page is full (A5 landscape). */
	static void tablesUntilTheBreak() throws Exception {
		run("tables-until-the-break", PageSize.A5.rotate(), (d, w) -> {
			for (int k = 0; k < 5; k++) {
				designReportConfiguration(d, "[CFG-" + k + "]", k == 0 ? 0 : 25, 4 + k,
						new String[][] {{"E12 (\u00d72)", "3.48 N", "0.663 s", "9.73 N", "2.32 Ns", "5.49:1", "3.3 g",
								"54/156 mm"}}, k % 2 == 0);
			}
		});
	}

	/** A table whose first row is higher than a page: a label and {@code words} words, both cells in a box. */
	static PdfPTable oversizeTable(int words) throws Exception {
		PdfPTable table = table(2, new float[] {1, 3});
		StringBuilder longText = new StringBuilder();
		for (int i = 0; i < words; i++) {
			longText.append("word").append(i).append(' ');
		}
		PdfPCell label = bodyCell("A row higher than a page");
		label.setBorder(Rectangle.BOX);
		table.addCell(label);
		PdfPCell text = bodyCell(longText.toString());
		text.setBorder(Rectangle.BOX);
		table.addCell(text);
		table.addCell(bodyCell("next row"));
		table.addCell(bodyCell("its value"));
		return table;
	}

	/** A row higher than a page: split, on the page after the one where it was first tried. */
	static void oversizeRow() throws Exception {
		run("oversize-row/text", PageSize.A6, (d, w) -> {
			addSubheading(d, "Before");
			d.add(oversizeTable(450));
			addParagraph(d, "After the table");
		});
		// First on an empty page: the page stays, the row is split on it.
		run("oversize-row/text-first-on-the-page", PageSize.A6, (d, w) -> {
			d.add(oversizeTable(450));
			addParagraph(d, "After the table");
		});
		// A row that fits a page but not the rest of this one moves as a whole.
		run("oversize-row/text-that-fits-a-page", PageSize.A6, (d, w) -> {
			lines(d, 15, 16);
			d.add(oversizeTable(150));
			addParagraph(d, "After the table");
		});
		run("oversize-row/nested", PageSize.A6.rotate(), (d, w) -> {
			String[][] motors = new String[14][];
			for (int i = 0; i < motors.length; i++) {
				motors[i] = new String[] {"M" + i, "1 N", "2 s", "3 N", "4 Ns", "5:1", "6 g", "7 mm"};
			}
			designReportConfiguration(d, "[CFG-0]", 0, 12, motors, true);
			designReportConfiguration(d, "[CFG-1]", 25, 2, new String[][] {motors[0]}, false);
		});
		run("oversize-row/nested-after-text", PageSize.A6.rotate(), (d, w) -> {
			PrintUtilities.addText(d, PrintUtilities.BIG_BOLD, "Rocket Design");
			Paragraph space = new Paragraph();
			space.setSpacingAfter(60);
			d.add(space);
			String[][] motors = new String[3][];
			for (int i = 0; i < motors.length; i++) {
				motors[i] = new String[] {"M" + i, "1 N", "2 s", "3 N", "4 Ns", "5:1", "6 g", "7 mm"};
			}
			designReportConfiguration(d, "[CFG-0]", 0, 16, motors, true);
			d.add(ITextHelper.createParagraph("after the split table", PrintUtilities.NORMAL));
		});
	}

	/** A paragraph longer than a page. */
	static void paragraphOverPages() throws Exception {
		run("paragraph-over-pages", PageSize.A6, (d, w) -> {
			addHeading(d, "Heading");
			StringBuilder longText = new StringBuilder();
			for (int i = 0; i < 260; i++) {
				longText.append("word").append(i).append(' ');
			}
			addParagraph(d, longText.toString());
			addParagraph(d, "After the long paragraph");
		});
	}

	static Paragraph line(String text, float leading, float before, float after) {
		Paragraph p = new Paragraph(leading, text, PrintUtilities.NORMAL);
		p.setSpacingBefore(before);
		p.setSpacingAfter(after);
		return p;
	}

	static void lines(Document d, int count, float leading) throws Exception {
		for (int i = 0; i < count; i++) {
			d.add(line("line " + i, leading, 0, 0));
		}
	}

	/** Paragraph spacings at a page's foot. A6: the lines' baselines may be at 36 to 384 from the top. */
	static void spacingAtPageFoot() throws Exception {
		// A spacing after that does not fit: a new page, without it.
		run("spacing-at-page-foot/after-20-then-leading-10", PageSize.A6, (d, w) -> {
			lines(d, 20, 16);
			d.add(line("X after 20", 16, 0, 20));
			d.add(line("Y leading 10", 10, 0, 0));
		});
		run("spacing-at-page-foot/after-8-then-leading-4", PageSize.A6, (d, w) -> {
			lines(d, 20, 16);
			d.add(line("X after 8", 16, 0, 8));
			d.add(line("Y leading 4", 4, 0, 0));
			d.add(line("Z leading 4", 4, 0, 0));
		});
		run("spacing-at-page-foot/after-12-exactly", PageSize.A6, (d, w) -> {
			lines(d, 20, 16);
			d.add(line("X after 12", 16, 0, 12));
			d.add(line("Y leading 0", 0, 0, 0));
			d.add(line("Z leading 16", 16, 0, 0));
		});
		// DesignReport's empty paragraph with a spacing after that fits or not.
		run("spacing-at-page-foot/empty-paragraph-after-400", PageSize.A6, (d, w) -> {
			d.add(line("title", 16, 0, 0));
			Paragraph e = new Paragraph();
			e.setSpacingAfter(400);
			d.add(e);
			d.add(line("heading leading 0", 0, 0, 3));
			d.add(line("next", 16, 0, 0));
		});
		run("spacing-at-page-foot/empty-paragraph-after-200", PageSize.A6, (d, w) -> {
			d.add(line("title", 16, 0, 0));
			Paragraph e = new Paragraph();
			e.setSpacingAfter(200);
			d.add(e);
			d.add(line("heading leading 0", 0, 0, 3));
			d.add(line("next", 16, 0, 0));
		});
		// A spacing before: a new page without it when the current leading no longer fits.
		run("spacing-at-page-foot/before-12-leading-10-after-21-lines", PageSize.A6, (d, w) -> {
			lines(d, 21, 16);
			d.add(line("X before 12 leading 10", 10, 12, 0));
		});
		run("spacing-at-page-foot/no-spacing-leading-10-after-21-lines", PageSize.A6, (d, w) -> {
			lines(d, 21, 16);
			d.add(line("X leading 10", 10, 0, 0));
		});
		run("spacing-at-page-foot/before-8-previous-leading-6", PageSize.A6, (d, w) -> {
			lines(d, 20, 16);
			d.add(line("S6", 6, 0, 0));
			d.add(line("S6b", 6, 0, 0));
			d.add(line("X before 8 leading 13.5", 13.5f, 8, 0));
		});
		run("spacing-at-page-foot/before-8-previous-leading-6-fits", PageSize.A6, (d, w) -> {
			lines(d, 20, 16);
			d.add(line("S6", 6, 0, 0));
			d.add(line("S6b", 6, 0, 0));
			d.add(line("X before 8 leading 8", 8, 8, 0));
		});
		// A spacing before that fits, the line after it does not; one that itself does not fit is carried over.
		run("spacing-at-page-foot/before-20-after-20-lines", PageSize.A6, (d, w) -> {
			lines(d, 20, 16);
			d.add(line("X before 20", 16, 20, 0));
			d.add(line("Y", 16, 0, 0));
		});
		run("spacing-at-page-foot/before-20-after-19-lines", PageSize.A6, (d, w) -> {
			lines(d, 19, 16);
			d.add(line("X before 20", 16, 20, 0));
			d.add(line("Y", 16, 0, 0));
		});
		run("spacing-at-page-foot/before-30-after-20-lines", PageSize.A6, (d, w) -> {
			lines(d, 20, 16);
			d.add(line("X before 30", 16, 30, 0));
			d.add(line("Y", 16, 0, 0));
		});
		run("spacing-at-page-foot/before-30-after-21-lines", PageSize.A6, (d, w) -> {
			lines(d, 21, 16);
			d.add(line("X before 30", 16, 30, 0));
		});
		run("spacing-at-page-foot/before-28-exactly", PageSize.A6, (d, w) -> {
			lines(d, 20, 16);
			d.add(line("X before 28 leading 0", 0, 28, 0));
			d.add(line("Y", 16, 0, 0));
		});
		// MonteCarloReport's headings at a foot: the heading (before 6, leading 18, after 6), the subheading
		// (before 8, leading 13.5, after 3), the paragraph (leading 13.5, after 8).
		for (int count : new int[] {19, 20, 21}) {
			run("spacing-at-page-foot/headings-after-" + count + "-lines", PageSize.A6, (d, w) -> {
				lines(d, count, 16);
				addHeading(d, "Heading");
				addSubheading(d, "Subheading");
				addParagraph(d, "Paragraph");
				addSubheading(d, "Second subheading");
			});
		}
	}

	static PdfPTable footTable(float before, float after, int headerRows, int rows, String tag) {
		PdfPTable table = new PdfPTable(1);
		table.setWidthPercentage(100);
		table.setSpacingBefore(before);
		table.setSpacingAfter(after);
		for (int i = 0; i < headerRows; i++) {
			PdfPCell head = bodyCell(tag + " head " + i);
			table.addCell(head);
		}
		table.setHeaderRows(headerRows);
		for (int i = 0; i < rows; i++) {
			table.addCell(bodyCell(tag + " row " + i));
		}
		return table;
	}

	/** footTable() whose body row {@code longRow} holds a text of three lines. */
	static PdfPTable footTableWithLongRow(float before, float after, int headerRows, int longRow, int rows,
			String tag) {
		PdfPTable table = new PdfPTable(1);
		table.setWidthPercentage(100);
		table.setSpacingBefore(before);
		table.setSpacingAfter(after);
		for (int i = 0; i < headerRows; i++) {
			table.addCell(bodyCell(tag + " head " + i));
		}
		table.setHeaderRows(headerRows);
		for (int i = 0; i < rows; i++) {
			table.addCell(bodyCell(i == longRow ? tag + " long row " + i + ": " + LONG_TEXT : tag + " row " + i));
		}
		return table;
	}

	/** Tables at a page's foot: where a table that does not fit starts, with and without header rows. */
	static void tablesAtPageFoot() throws Exception {
		for (int headerRows : new int[] {0, 1}) {
			String kind = headerRows == 0 ? "plain" : "header";
			// The spacing before does not fit.
			run("tables-at-page-foot/" + kind + "-before-20-after-21-lines", PageSize.A6, (d, w) -> {
				lines(d, 21, 16);
				d.add(footTable(20, 0, headerRows, 1, "T"));
			});
			// The spacing fits, the first row (or the header row) does not.
			run("tables-at-page-foot/" + kind + "-before-5-after-21-lines", PageSize.A6, (d, w) -> {
				lines(d, 21, 16);
				d.add(footTable(5, 0, headerRows, 2, "T"));
				d.add(line("after the table", 13.5f, 0, 0));
			});
			// The spacing and one row fit (for a table with a header row: the header row, not the first row).
			run("tables-at-page-foot/" + kind + "-before-5-after-20-lines", PageSize.A6, (d, w) -> {
				lines(d, 20, 16);
				d.add(footTable(5, 10, headerRows, 3, "T"));
				d.add(line("after the table", 13.5f, 0, 0));
			});
			// The spacing and two rows fit.
			run("tables-at-page-foot/" + kind + "-before-5-after-19-lines", PageSize.A6, (d, w) -> {
				lines(d, 19, 16);
				d.add(footTable(5, 10, headerRows, 6, "T"));
				d.add(line("after the table", 13.5f, 0, 0));
			});
			// Two tables, the second moves.
			run("tables-at-page-foot/" + kind + "-two-tables", PageSize.A6, (d, w) -> {
				lines(d, 19, 16);
				d.add(footTable(5, 10, headerRows, 2 - headerRows, "A"));
				d.add(footTable(5, 10, headerRows, 2, "B"));
				d.add(line("after B", 13.5f, 0, 0));
			});
		}
		// A row of three lines of which two would fit the rest of the page: first of a table without header rows,
		// first after a header row, and after another row.
		run("tables-at-page-foot/plain-long-first-row", PageSize.A6, (d, w) -> {
			lines(d, 20, 16);
			d.add(footTableWithLongRow(5, 10, 0, 0, 2, "T"));
			d.add(line("after the table", 13.5f, 0, 0));
		});
		run("tables-at-page-foot/header-long-first-row", PageSize.A6, (d, w) -> {
			lines(d, 19, 16);
			d.add(line("leading 8", 8, 0, 0));
			d.add(footTableWithLongRow(5, 10, 1, 0, 2, "T"));
			d.add(line("after the table", 13.5f, 0, 0));
		});
		run("tables-at-page-foot/plain-long-second-row", PageSize.A6, (d, w) -> {
			lines(d, 19, 16);
			d.add(line("leading 8", 8, 0, 0));
			d.add(footTableWithLongRow(5, 10, 0, 1, 3, "T"));
			d.add(line("after the table", 13.5f, 0, 0));
		});
		run("tables-at-page-foot/header-long-second-row", PageSize.A6, (d, w) -> {
			lines(d, 19, 16);
			d.add(footTableWithLongRow(5, 10, 1, 1, 3, "T"));
			d.add(line("after the table", 13.5f, 0, 0));
		});
		// A table's spacing after: no more than the page has left.
		run("tables-at-page-foot/after-10-then-leading-0", PageSize.A6, (d, w) -> {
			lines(d, 20, 16);
			d.add(footTable(0, 10, 0, 2, "T"));
			d.add(line("after the table, leading 0", 0, 0, 0));
			d.add(line("next", 16, 0, 0));
		});
		run("tables-at-page-foot/after-10-then-leading-6", PageSize.A6, (d, w) -> {
			lines(d, 20, 16);
			d.add(footTable(0, 10, 0, 2, "T"));
			d.add(line("after the table, leading 6", 6, 0, 0));
		});
		run("tables-at-page-foot/after-10-then-leading-3", PageSize.A6, (d, w) -> {
			lines(d, 20, 16);
			d.add(footTable(0, 10, 0, 2, "T"));
			d.add(line("after the table, leading 3", 3, 0, 0));
		});
		run("tables-at-page-foot/after-10-then-a-table", PageSize.A6, (d, w) -> {
			lines(d, 20, 16);
			d.add(footTable(0, 10, 0, 2, "T"));
			d.add(footTable(5, 10, 0, 2, "U"));
		});
		// The table ends exactly at the foot.
		run("tables-at-page-foot/exactly", PageSize.A6, (d, w) -> {
			lines(d, 19, 16);
			d.add(line("leading 8", 8, 0, 0));
			d.add(footTable(0, 0, 0, 3, "T"));
			d.add(line("after the table", 13.5f, 0, 0));
		});
		// DesignReport's heading and parent table at a foot: the heading stays, the table moves.
		run("tables-at-page-foot/heading-left-alone", PageSize.A6, (d, w) -> {
			lines(d, 19, 16);
			Paragraph heading = ITextHelper.createParagraph("[A8-3]", PrintUtilities.BOLD);
			heading.setLeading(25);
			heading.setSpacingAfter(3.0f);
			d.add(heading);
			d.add(footTable(0, 0, 0, 3, "T"));
			d.add(line("after the table", 13.5f, 0, 0));
		});
	}

	static Image image(float width, float height) throws Exception {
		BufferedImage pixels = new BufferedImage(8, 8, BufferedImage.TYPE_INT_RGB);
		Image image = Image.getInstance(pixels, null);
		image.scaleAbsolute(width, height);
		image.setAlignment(Element.ALIGN_CENTER);
		return image;
	}

	/** Images (MonteCarloReport's charts, addChart() and addMetricChartPair()) in the document's flow. */
	static void boxes() throws Exception {
		run("boxes/fitting", PageSize.A6, (d, w) -> {
			addHeading(d, "Heading");
			d.add(image(100, 150));
			d.add(line("after the image", 16, 0, 0));
			d.add(image(225, 30));
			d.add(image(60, 30));
			addSubheading(d, "After three images");
		});
		run("boxes/not-fitting", PageSize.A6, (d, w) -> {
			lines(d, 15, 16);
			d.add(image(100, 150));
			d.add(line("after the image", 16, 0, 0));
			startNewPage(d, w);
			d.add(line("next page", 16, 0, 0));
		});
		// The fit: the image's height against the room left, without the half leading above it.
		run("boxes/fits-exactly", PageSize.A6, (d, w) -> {
			lines(d, 15, 16);
			d.add(image(100, 108));
			d.add(line("after the image", 16, 0, 0));
		});
		run("boxes/just-too-high", PageSize.A6, (d, w) -> {
			lines(d, 15, 16);
			d.add(image(100, 108.5f));
			d.add(line("after the image", 16, 0, 0));
		});
		run("boxes/higher-than-a-page-first", PageSize.A6, (d, w) -> {
			d.add(line("first", 16, 0, 0));
			startNewPage(d, w);
			d.add(image(100, 400));
			d.add(line("after the high image", 16, 0, 0));
		});
		run("boxes/higher-than-a-page-after-text", PageSize.A6, (d, w) -> {
			d.add(line("heading", 16, 0, 0));
			d.add(image(100, 400));
			d.add(line("after the high image", 16, 0, 0));
			startNewPage(d, w);
			d.add(line("next page", 16, 0, 0));
		});
		// After a paragraph of leading 0 at the page's top nothing of the page's height is used.
		run("boxes/after-leading-0-at-the-top", PageSize.A6, (d, w) -> {
			d.add(line("leading 0", 0, 0, 0));
			d.add(image(100, 400));
			d.add(line("after the high image", 16, 0, 0));
		});
		// MonteCarloReport's landing page: the heading, the statistics table, the chart.
		run("boxes/heading-table-image", PageSize.A6, (d, w) -> {
			addHeading(d, "Landing dispersion: Sustainer");
			PdfPTable table = table(4, new float[] {1.4f, 1.4f, 1.4f, 1.4f});
			for (int i = 0; i < 12; i++) {
				addLabelValue(table, "L" + i, "v" + i);
			}
			d.add(table);
			d.add(image(225, 131.79f));
			startNewPage(d, w);
			addHeading(d, "Flight metrics: Sustainer");
		});
		run("boxes/table-after-image", PageSize.A6, (d, w) -> {
			addHeading(d, "Heading");
			d.add(image(100, 50));
			PdfPTable table = table(2, new float[] {1, 1});
			addLabelValue(table, "label", "value");
			d.add(table);
			d.add(image(100, 50));
			addHeading(d, "After the image");
		});
	}

	/** A character the font lacks, and a tab. */
	static void missingGlyph() throws Exception {
		run("missing-glyph", PageSize.A6, (d, w) -> {
			d.add(new Paragraph("A\u4e2dB tab[\t] end", PrintUtilities.NORMAL));
			PdfPTable table = table(2, new float[] {1, 1});
			table.addCell(bodyCell("cell \u4e2d\u6587 end"));
			table.addCell(ITextHelper.createCell("composite \u4e2d\u6587 tab[\t] end"));
			d.add(table);
			// Wrapping: the characters without a glyph take no width.
			PdfPTable narrow = table(4, new float[] {1, 1, 1, 1});
			narrow.addCell(bodyCell("\u4e2d\u6587\u4e2d\u6587\u4e2d\u6587 wraps \u4e2d\u6587\u4e2d\u6587 where"));
			narrow.addCell(bodyCell("a\tb\tc\td\te\tf\tg\th\ti\tj\tk\tl\tm\tn\to\tp\tq\tr\ts\tt\tu\tv\tw"));
			narrow.addCell(bodyCell("x"));
			narrow.addCell(bodyCell("y"));
			d.add(narrow);
		});
	}

	/** Runs of several styles on one line (the parts detail's diameter cells). */
	static void mixedRuns() throws Exception {
		run("mixed-runs", PageSize.A6, (d, w) -> {
			// On the page.
			Paragraph paragraph = new Paragraph();
			paragraph.setLeading(14);
			paragraph.add(chunk("Dia", PrintUtilities.NORMAL));
			paragraph.add(chunk("out", PrintUtilities.SMALL));
			paragraph.add(chunk(" 2.5 cm and then ", PrintUtilities.NORMAL));
			paragraph.add(chunk("a bold run that is long enough to wrap", PrintUtilities.BOLD));
			paragraph.add(chunk(" and a small one that wraps again onto a third line of the page", PrintUtilities.SMALL));
			paragraph.add(chunk(" and big.", PrintUtilities.BIG_BOLD));
			d.add(paragraph);
			// A run without a blank that does not fit the rest of the line.
			Paragraph unbroken = new Paragraph();
			unbroken.setLeading(14);
			unbroken.add(chunk("Some words before ", PrintUtilities.NORMAL));
			unbroken.add(chunk("AnUnbrokenRunThatDoesNotFitTheRestOfTheLine", PrintUtilities.BOLD));
			unbroken.add(chunk(" after", PrintUtilities.NORMAL));
			d.add(unbroken);
			Paragraph joined = new Paragraph();
			joined.setLeading(14);
			joined.add(chunk("Some words before and some more Join", PrintUtilities.NORMAL));
			joined.add(chunk("edAcrossTwoRunsWithoutABlank", PrintUtilities.BOLD));
			joined.add(chunk(" after", PrintUtilities.NORMAL));
			d.add(joined);
			// In cells (PartsDetailVisitorStrategy.createOuterInnerDiaCell(), 453-512; createMaterialCell(), 667-680).
			PdfPTable grid = new PdfPTable(3);
			grid.setWidthPercentage(100);
			grid.setHorizontalAlignment(Element.ALIGN_LEFT);
			PdfPCell dia = new PdfPCell();
			Phrase p = new Phrase();
			p.setLeading(12.0f);
			dia.setVerticalAlignment(Element.ALIGN_TOP);
			dia.setBorder(Rectangle.BOTTOM);
			p.add(chunk("Dia", PrintUtilities.NORMAL));
			p.add(chunk("out", PrintUtilities.SMALL));
			p.add(chunk(" 2.5 cm", PrintUtilities.NORMAL));
			dia.addElement(p);
			Phrase pi = new Phrase();
			pi.setLeading(14.0f);
			pi.add(chunk("Dia", PrintUtilities.NORMAL));
			pi.add(chunk("in ", PrintUtilities.SMALL));
			pi.add(chunk("  2.4 cm", PrintUtilities.NORMAL));
			dia.addElement(pi);
			grid.addCell(dia);
			PdfPCell material = ITextHelper.createCell();
			material.setLeading(13.0f, 0);
			material.addElement(chunk("Polystyrene", PrintUtilities.NORMAL));
			material.addElement(chunk(" (1.05 g/cm\u00b3)", PrintUtilities.SMALL));
			grid.addCell(material);
			PdfPCell wrapped = new PdfPCell();
			wrapped.setBorder(Rectangle.BOTTOM);
			Phrase long1 = new Phrase();
			long1.setLeading(12.0f);
			long1.add(chunk("Dia", PrintUtilities.NORMAL));
			long1.add(chunk("out", PrintUtilities.SMALL));
			long1.add(chunk(" 1234.5678 cm and ", PrintUtilities.NORMAL));
			long1.add(chunk("a small run that wraps", PrintUtilities.SMALL));
			long1.add(chunk(" Join", PrintUtilities.NORMAL));
			long1.add(chunk("edAcrossRuns", PrintUtilities.BOLD));
			wrapped.addElement(long1);
			grid.addCell(wrapped);
			d.add(grid);
		});
	}

	static Chunk chunk(String text, Font font) {
		Chunk c = new Chunk();
		c.setFont(font);
		c.append(text);
		return c;
	}

	/** PartsDetailVisitorStrategy.createNameCell() (623-657) at a level, with or without a preset's line. */
	static PdfPCell nameCell(String v, int level, String preset) {
		PdfPCell result = new PdfPCell();
		result.setColspan(2);
		result.setBorder(Rectangle.BOTTOM);
		Paragraph para = new Paragraph();
		para.setLeading(12.0f, 0);
		Chunk c = new Chunk();
		c.setFont(PrintUtilities.NORMAL);
		Chunk tab1 = new Chunk(new VerticalPositionMark(), (level - 2) * 10, true);
		para.add(new Chunk(tab1));
		c.append(v);
		para.add(c);
		if (preset != null) {
			para.add(Chunk.NEWLINE);
			c = new Chunk();
			para.add(new Chunk(tab1));
			c.setFont(PrintUtilities.SMALL);
			c.append(preset);
			para.add(c);
		}
		result.addElement(para);
		return result;
	}

	/** The parts detail's name cell: an indent at each line's start and a line feed. */
	static void indentAndLineFeed() throws Exception {
		run("indent-and-line-feed", PageSize.A6, (d, w) -> {
			PdfPTable grid = new PdfPTable(4);
			grid.setWidthPercentage(100);
			grid.setHorizontalAlignment(Element.ALIGN_LEFT);
			grid.addCell(nameCell("Nose cone", 2, null));
			grid.addCell(nameCell("Nose cone", 3, "Estes PNC-50"));
			grid.addCell(nameCell("Body tube", 4, "Estes BT-50"));
			grid.addCell(nameCell("A name long enough to wrap in its cell", 5, "A preset's line that wraps as well"));
			// (A name cell at level 1 does not exist: iText refuses a tab position below 0, and the parts detail
			// has only assemblies, the stages, at level 1.)
			grid.addCell(nameCell("Level two", 2, "With a preset's line"));
			grid.addCell(nameCell("Deep", 12, "Deeper than the cell is wide: 100 points"));
			d.add(grid);
			// A line feed in a text: on the page, in a cell made from a phrase and in one made by createCell().
			d.add(new Paragraph("first line\nsecond line\n\nfourth line after an empty one", PrintUtilities.NORMAL));
			PdfPTable table = table(2, new float[] {1, 1});
			table.addCell(bodyCell("first\nsecond\r\nthird\rfourth"));
			table.addCell(ITextHelper.createCell("first\nsecond"));
			d.add(table);
		});
	}

	/** The parts detail's document level (PartsDetailVisitorStrategy.handle(), 151-170): phrases, tabs and grids. */
	static void phraseThenTable() throws Exception {
		run("phrase-then-table", PageSize.A6, (d, w) -> {
			PrintUtilities.addText(d, PrintUtilities.BIG_BOLD, "Parts Detail");
			// A stage at level 1: no tab.
			d.add(ITextHelper.createPhrase("Stage: Sustainer"));
			PdfPTable grid = grid("Nose cone");
			// A pod set at level 2: the grid so far, a tab, the phrase.
			d.add(grid);
			d.add(new Chunk(new VerticalPositionMark(), (2 - 1) * 10, false));
			d.add(ITextHelper.createPhrase("Pod set: Pods"));
			grid = grid("Pod body");
			// A booster at level 3, and in it an assembly without a part: its grid is empty.
			d.add(grid);
			d.add(new Chunk(new VerticalPositionMark(), (3 - 1) * 10, false));
			d.add(ITextHelper.createPhrase("Booster set: Boosters"));
			grid = emptyGrid();
			d.add(grid);
			d.add(new Chunk(new VerticalPositionMark(), (4 - 1) * 10, false));
			d.add(ITextHelper.createPhrase("Pod set: Empty pods"));
			grid = emptyGrid();
			// The next stage at level 1: no tab, the phrase goes on the open line.
			d.add(grid);
			d.add(ITextHelper.createPhrase("Stage: Booster"));
			grid = grid("Body tube");
			d.add(grid);
			// What follows the parts detail: a new page (PrintController.java:113).
			d.newPage();
			PrintUtilities.addText(d, PrintUtilities.BIG_BOLD, "Parts Detail");
			d.add(ITextHelper.createPhrase("Stage: A stage whose name is long enough to need a second line "
					+ "on a page as narrow as this one"));
			d.add(grid("Nose cone"));
			d.add(ITextHelper.createPhrase("Stage: Last"));
		});
	}

	static PdfPTable emptyGrid() {
		PdfPTable grid = new PdfPTable(7);
		grid.setWidthPercentage(100);
		grid.setHorizontalAlignment(Element.ALIGN_LEFT);
		return grid;
	}

	/** A grid with one row: an empty icon cell, a name over two columns and four cells with a bottom border. */
	static PdfPTable grid(String name) {
		PdfPTable grid = emptyGrid();
		PdfPCell icon = new PdfPCell();
		icon.setHorizontalAlignment(PdfPCell.ALIGN_CENTER);
		icon.setVerticalAlignment(PdfPCell.ALIGN_MIDDLE);
		icon.setBorder(PdfPCell.NO_BORDER);
		grid.addCell(icon);
		grid.addCell(nameCell(name, 2, null));
		grid.addCell(ITextHelper.createCell("Cardboard", PdfPCell.BOTTOM));
		grid.addCell(ITextHelper.createCell());
		grid.addCell(ITextHelper.createCell("Len: 10 cm", PdfPCell.BOTTOM));
		grid.addCell(ITextHelper.createCell("Mass: 12.5 g", PdfPCell.BOTTOM));
		return grid;
	}

	/** A parts detail row with its icon (PartsDetailVisitorStrategy.iconToImage(), 690-712) and middle-aligned cells. */
	static void partsDetailRow() throws Exception {
		run("parts-detail-row", PageSize.A4, (d, w) -> {
			PdfPTable grid = emptyGrid();
			for (int[] iconSize : new int[][] {{32, 32}, {48, 24}, {20, 64}}) {
				// iconToImage(): the icon scaled to 0.6 of its size in a cell of that fixed height.
				Image im = Image.getInstance(new BufferedImage(iconSize[0], iconSize[1], BufferedImage.TYPE_INT_RGB),
						null);
				im.scaleToFit(iconSize[0] * 0.6f, iconSize[1] * 0.6f);
				PdfPCell icon = new PdfPCell(im);
				icon.setFixedHeight(iconSize[1] * 0.6f);
				icon.setHorizontalAlignment(PdfPCell.ALIGN_CENTER);
				icon.setVerticalAlignment(PdfPCell.ALIGN_MIDDLE);
				icon.setBorder(PdfPCell.NO_BORDER);
				grid.addCell(icon);
				grid.addCell(nameCell("Shock cord", 3, iconSize[0] == 48 ? "Estes SC-1" : null));
				grid.addCell(ITextHelper.createCell("Elastic cord", PdfPCell.BOTTOM));
				// The shock cord's empty cell (285-296): middle-aligned, a bottom padding of 12.
				PdfPCell cell = ITextHelper.createCell();
				cell.setVerticalAlignment(PdfPCell.ALIGN_MIDDLE);
				cell.setPaddingBottom(12.0f);
				grid.addCell(cell);
				grid.addCell(ITextHelper.createCell("Len: 40 cm", PdfPCell.BOTTOM));
				grid.addCell(ITextHelper.createCell("Mass: 1.2 g", PdfPCell.BOTTOM));
			}
			// A mass object's row (347-360): the name cell middle-aligned with a bottom padding of 12.
			PdfPCell cell = ITextHelper.createCell();
			cell.setVerticalAlignment(PdfPCell.ALIGN_MIDDLE);
			cell.setPaddingBottom(12.0f);
			PdfPCell noIcon = new PdfPCell();
			noIcon.setHorizontalAlignment(PdfPCell.ALIGN_CENTER);
			noIcon.setVerticalAlignment(PdfPCell.ALIGN_MIDDLE);
			noIcon.setBorder(PdfPCell.NO_BORDER);
			grid.addCell(noIcon);
			PdfPCell nameCell = nameCell("Mass component", 3, null);
			nameCell.setVerticalAlignment(PdfPCell.ALIGN_MIDDLE);
			nameCell.setPaddingBottom(12.0f);
			grid.addCell(nameCell);
			grid.addCell(cell);
			grid.addCell(ITextHelper.createCell("Dia 2.5 cm", PdfPCell.BOTTOM));
			grid.addCell(cell);
			grid.addCell(ITextHelper.createCell("Mass: 12.5 g", PdfPCell.BOTTOM));
			d.add(grid);
		});
	}

	// ---- the parts detail's document level at its edges (Milestone 8 run 2, part M4)

	/**
	 * Two paragraphs of one line each, the second with the baseline {@code used} points below the top margin and a
	 * leading of 16, as the parts detail's title and phrases have it: the page filled so far.
	 */
	static void fill(Document d, float used) throws Exception {
		d.add(new Paragraph(used - 16, "Filled", PrintUtilities.NORMAL));
		d.add(new Paragraph(16, "to " + used, PrintUtilities.NORMAL));
	}

	/** The tab before an assembly's phrase at a level (PartsDetailVisitorStrategy.handle(), 160-163). */
	static Chunk tab(int level) {
		return new Chunk(new VerticalPositionMark(), (level - 1) * 10, false);
	}

	/**
	 * An assembly's phrase on the open line where the page ends. An A6 page has 348 points between its top and
	 * bottom margins; a grid's row is 44.5 high there.
	 */
	static void phraseAtThePageFoot() throws Exception {
		// The line does not fit when the grid ends it: 340 + 16 > 348.
		run("phrase-foot-line", PageSize.A6, (d, w) -> {
			fill(d, 340);
			d.add(tab(2));
			d.add(ITextHelper.createPhrase("Pod set: Pods"));
			d.add(grid("Pod body"));
		});
		// The line fits, the leading below it does not: 325 + 16 + 16 > 348.
		run("phrase-foot-leading", PageSize.A6, (d, w) -> {
			fill(d, 325);
			d.add(ITextHelper.createPhrase("Stage: Booster"));
			d.add(grid("Body tube"));
		});
		// The line and the leading fit, the grid's row does not: 310 + 16 + 16 + 44.5 > 348.
		run("phrase-foot-row", PageSize.A6, (d, w) -> {
			fill(d, 310);
			d.add(ITextHelper.createPhrase("Stage: Booster"));
			d.add(grid("Body tube"));
		});
		// Everything fits, to the point: 271.5 + 16 + 16 + 44.5 = 348.
		run("phrase-foot-fits", PageSize.A6, (d, w) -> {
			fill(d, 271.5f);
			d.add(ITextHelper.createPhrase("Stage: Booster"));
			d.add(grid("Body tube"));
		});
		// A line that no grid ends: the page's end writes it where it is, also below the bottom margin; what
		// follows the parts detail starts on a new page.
		run("phrase-foot-open", PageSize.A6, (d, w) -> {
			fill(d, 340);
			d.add(ITextHelper.createPhrase("Stage: Empty"));
			d.add(emptyGrid());
			d.newPage();
			PrintUtilities.addText(d, PrintUtilities.BIG_BOLD, "Parts Detail");
			d.add(ITextHelper.createPhrase("Stage: Another empty one"));
			d.add(emptyGrid());
		});
		// A phrase that wraps where the page ends: its first line does not fit.
		run("phrase-foot-wrap", PageSize.A6, (d, w) -> {
			fill(d, 340);
			d.add(ITextHelper.createPhrase("Stage: A stage whose name is long enough to need a second line "
					+ "on a page as narrow as this one"));
			d.add(grid("Nose cone"));
		});
		// The same with room for one line: the first stays, the second starts the next page.
		run("phrase-foot-wrap-second", PageSize.A6, (d, w) -> {
			fill(d, 330);
			d.add(ITextHelper.createPhrase("Stage: A stage whose name is long enough to need a second line "
					+ "on a page as narrow as this one"));
			d.add(grid("Nose cone"));
		});
		// Two phrases of different leadings on one line, 16 and then 10, where the line of 16 still fits and one
		// of 16 + 10 does not: 328 + 16 <= 348 < 328 + 26.
		run("phrase-foot-leadings", PageSize.A6, (d, w) -> {
			fill(d, 328);
			d.add(ITextHelper.createPhrase("Stage: Sixteen "));
			d.add(new Phrase(10f, "and ten", PrintUtilities.NORMAL));
			d.add(grid("Nose cone"));
		});
	}

	/** The open line's tabs, wraps, leadings and line feeds, and what ends it. */
	static void phraseTabsAndLeadings() throws Exception {
		run("phrase-tab-wrap", PageSize.A6, (d, w) -> {
			// A tab and a phrase that wraps: its first line starts at the tab, the second at the margin.
			d.add(tab(3));
			d.add(ITextHelper.createPhrase("Booster set: A booster whose name is long enough to need a second "
					+ "line on a page as narrow as this one"));
			d.add(grid("Body tube"));
			// A phrase after another whose first word does not fit what the line has left.
			d.add(ITextHelper.createPhrase("Stage: A name that takes most of it "));
			d.add(ITextHelper.createPhrase("Unbreakablewordthatdoesnotfit and more"));
			d.add(grid("Nose cone"));
			// A tab far to the right and a word longer than what is left of the line, then one longer than a line.
			d.add(new Chunk(new VerticalPositionMark(), 200, false));
			d.add(ITextHelper.createPhrase("Awordlongerthantherest of the line"));
			d.add(grid("Transition"));
			d.add(new Chunk(new VerticalPositionMark(), 200, false));
			d.add(ITextHelper.createPhrase("AnUnbreakableWordThatIsLongerThanAWholeLineOfThisNarrowPageIsWide"));
			d.add(grid("Fins"));
			// A tab behind a phrase: back over it, and forward.
			d.add(ITextHelper.createPhrase("Stage: Over"));
			d.add(tab(2));
			d.add(ITextHelper.createPhrase("printed"));
			d.add(tab(16));
			d.add(ITextHelper.createPhrase("and on"));
			d.add(grid("Launch lug"));
		});
		run("phrase-leadings", PageSize.A6, (d, w) -> {
			PrintUtilities.addText(d, PrintUtilities.BIG_BOLD, "Parts Detail");
			// Two phrases on one line, the second with a higher leading; then one with a lower leading.
			d.add(ITextHelper.createPhrase("Stage: Sixteen "));
			d.add(new Phrase(24f, "and twenty-four", PrintUtilities.NORMAL));
			d.add(grid("Nose cone"));
			d.add(new Phrase(24f, "Stage: Twenty-four ", PrintUtilities.NORMAL));
			d.add(new Phrase(10f, "and ten", PrintUtilities.NORMAL));
			d.add(grid("Body tube"));
			// A tab under one leading and a phrase with a lower one.
			d.add(new Phrase(24f, "Stage: Twenty-four", PrintUtilities.NORMAL));
			d.add(grid("Transition"));
			d.add(tab(2));
			d.add(new Phrase(10f, "Pod set: Ten", PrintUtilities.NORMAL));
			d.add(grid("Pod body"));
			// A paragraph ends the open line, and a phrase after it starts a new one.
			d.add(ITextHelper.createPhrase("Stage: Before a paragraph"));
			d.add(new Paragraph("A paragraph", PrintUtilities.NORMAL));
			d.add(ITextHelper.createPhrase("Stage: After it"));
			d.add(grid("Fins"));
		});
		run("phrase-empty", PageSize.A6, (d, w) -> {
			// A phrase without a chunk after a grid, and then a grid: nothing between them.
			d.add(grid("Nose cone"));
			d.add(new Phrase());
			d.add(grid("Body tube"));
			// The same after a paragraph.
			d.add(new Paragraph("A paragraph", PrintUtilities.NORMAL));
			d.add(new Phrase());
			d.add(grid("Transition"));
		});
		// A grid without a row between a phrase and a grid, which the parts detail never has (a phrase follows
		// every grid but the last).
		run("phrase-unprinted-grid", PageSize.A6, (d, w) -> {
			PrintUtilities.addText(d, PrintUtilities.BIG_BOLD, "Parts Detail");
			d.add(ITextHelper.createPhrase("Stage: Before two grids"));
			d.add(emptyGrid());
			d.add(grid("Nose cone"));
			d.add(new Paragraph("A paragraph", PrintUtilities.NORMAL));
		});
		run("phrase-line-feed", PageSize.A6, (d, w) -> {
			PrintUtilities.addText(d, PrintUtilities.BIG_BOLD, "Parts Detail");
			// A line feed in a name, at its end, and two of them.
			d.add(ITextHelper.createPhrase("Stage: Two\nlines"));
			d.add(grid("Nose cone"));
			d.add(ITextHelper.createPhrase("Stage: Ends with a line feed\n"));
			d.add(emptyGrid());
			d.add(tab(2));
			d.add(ITextHelper.createPhrase("Pod set: Next"));
			d.add(grid("Pod body"));
			d.add(ITextHelper.createPhrase("Stage: Ends with one before a grid\n"));
			d.add(grid("Body tube"));
			d.add(ITextHelper.createPhrase("Stage: Two\n\nline feeds"));
			d.add(grid("Transition"));
		});
	}

	// ---- the edges the review of Milestone 8 run 2 asked for

	/**
	 * A spacing before that moves to a new page and leaves the paragraph's line no room there: the page stays blank
	 * and the paragraph starts one more, without the spacing. A6 has 348 points between its margins.
	 */
	static void carriedSpacing() throws Exception {
		for (int before : new int[] {400, 340}) {
			run("spacing-at-page-foot/before-" + before + "-after-a-line", PageSize.A6, (d, w) -> {
				d.add(line("first", 13.5f, 0, 0));
				d.add(line("spaced", 13.5f, before, 0));
				d.add(line("next", 13.5f, 0, 0));
			});
		}
	}

	/** A word of {@code length} letters without a place to break it. */
	static String hugeWord(int length) {
		StringBuilder word = new StringBuilder();
		for (int i = 0; i < length; i++) {
			word.append((char) ('a' + i % 26));
		}
		return word.toString();
	}

	/** Cells that begin with a blank or hold nothing else, and words of more lines than a page has. */
	static void blanksAndHugeWords() throws Exception {
		// The first word does not fit behind the blank: the line stays empty, at the text's start as after a line
		// feed. Blanks alone are a line.
		run("wrapping-edges/cell-leading-blank", new Rectangle(72 + 4 + 68, 400), (d, w) -> {
			PdfPTable table = new PdfPTable(1);
			table.setWidthPercentage(100);
			for (String text : new String[] {" supercalifragilistic", " ", "   ", " a b", "\n supercalifragilistic", "a\n   "}) {
				table.addCell(bodyCell(text));
				table.addCell(ITextHelper.createCell(text, Rectangle.BOX));
			}
			table.addCell(bodyCell("next"));
			d.add(table);
		});
		run("wrapping-edges/page-huge-word", PageSize.A6, (d, w) -> {
			d.add(line("before", 13.5f, 0, 0));
			d.add(line(hugeWord(1500), 13.5f, 0, 0));
			d.add(line("next", 13.5f, 0, 0));
		});
		run("wrapping-edges/cell-huge-word", PageSize.A6, (d, w) -> {
			d.add(line("before", 13.5f, 0, 0));
			PdfPTable table = new PdfPTable(4);
			table.setWidthPercentage(100);
			table.addCell(bodyCell(hugeWord(700)));
			table.addCell(ITextHelper.createCell(hugeWord(300), Rectangle.BOX));
			table.addCell(bodyCell("short"));
			table.addCell(bodyCell("cell"));
			d.add(table);
			d.add(line("next", 13.5f, 0, 0));
		});
	}

	/**
	 * Below a header row (12 high), a row of which exactly the first line, exactly the first two lines, or a cell's
	 * first line beside another cell's higher one ends at the page's foot, 348 points below the top margin.
	 */
	static void oneLineAtTheFoot() throws Exception {
		run("tables-at-page-foot/header-one-line-exactly", PageSize.A6, (d, w) -> {
			// 16 + 308 + 12 + 12 = 348.
			d.add(line("first", 16, 0, 308));
			PdfPTable table = new PdfPTable(1);
			table.setWidthPercentage(100);
			table.addCell(bodyCell("head"));
			table.setHeaderRows(1);
			table.addCell(bodyCell("one\ntwo"));
			table.addCell(bodyCell("last row"));
			d.add(table);
			d.add(line("after the table", 13.5f, 0, 0));
		});
		run("tables-at-page-foot/header-two-lines-exactly", PageSize.A6, (d, w) -> {
			// 16 + 302 + 12 + 18 = 348.
			d.add(line("first", 16, 0, 302));
			PdfPTable table = new PdfPTable(1);
			table.setWidthPercentage(100);
			table.addCell(bodyCell("head"));
			table.setHeaderRows(1);
			table.addCell(bodyCell("one\ntwo\nthree"));
			table.addCell(bodyCell("last row"));
			d.add(table);
			d.add(line("after the table", 13.5f, 0, 0));
		});
		run("tables-at-page-foot/header-one-line-exactly-beside-another", PageSize.A6, (d, w) -> {
			// 16 + 302.5 + 12 + 17.5 = 348: the left cell's first line needs 17.5, the right one's 12.
			d.add(line("first", 16, 0, 302.5f));
			PdfPTable table = new PdfPTable(2);
			table.setWidthPercentage(100);
			table.addCell(bodyCell("head"));
			table.addCell(bodyCell("head"));
			table.setHeaderRows(1);
			table.addCell(ITextHelper.createCell("one\ntwo"));
			table.addCell(bodyCell("small one\nsmall two\nsmall three"));
			d.add(table);
			d.add(line("after the table", 13.5f, 0, 0));
		});
	}

	/** A table of one column whose rows hold {@code lines} lines each. */
	static PdfPTable rowsOfLines(int... lines) {
		PdfPTable table = new PdfPTable(1);
		for (int row = 0; row < lines.length; row++) {
			StringBuilder text = new StringBuilder("row " + row + " line 0");
			for (int i = 1; i < lines[row]; i++) {
				text.append("\nrow ").append(row).append(" line ").append(i);
			}
			PdfPCell cell = bodyCell(text.toString());
			cell.setBorder(Rectangle.BOX);
			table.addCell(cell);
		}
		return table;
	}

	/** A table in a cell with a row higher than a page (70 lines of 6 on 348 points), and what is beside it. */
	static void nestedRowHigherThanAPage() throws Exception {
		run("oversize-row/nested-row", PageSize.A6, (d, w) -> {
			d.add(line("before", 13.5f, 0, 0));
			PdfPTable table = new PdfPTable(1);
			table.setWidthPercentage(100);
			table.addCell(new PdfPCell(rowsOfLines(70, 1)));
			d.add(table);
			d.add(line("next", 13.5f, 0, 0));
		});
		run("oversize-row/nested-row-after-a-row", PageSize.A6, (d, w) -> {
			d.add(line("before", 13.5f, 0, 0));
			PdfPTable table = new PdfPTable(1);
			table.setWidthPercentage(100);
			table.addCell(new PdfPCell(rowsOfLines(1, 70, 1)));
			d.add(table);
			d.add(line("next", 13.5f, 0, 0));
		});
		run("oversize-row/nested-row-beside-lines", PageSize.A6, (d, w) -> {
			d.add(line("before", 13.5f, 0, 0));
			PdfPTable table = new PdfPTable(2);
			table.setWidthPercentage(100);
			table.addCell(new PdfPCell(rowsOfLines(70, 1)));
			StringBuilder text = new StringBuilder("beside 0");
			for (int i = 1; i < 40; i++) {
				text.append("\nbeside ").append(i);
			}
			table.addCell(bodyCell(text.toString()));
			d.add(table);
			d.add(line("next", 13.5f, 0, 0));
		});
		// QtRocket's fix of the heading left alone, where the table is higher than a page: the page its heading
		// starts is written here (ReportFlow::add(heading, table) decides it), the split is iText's.
		run("oversize-row/nested-below-its-heading", PageSize.A6.rotate(), (d, w) -> {
			lines(d, 2, 16);
			d.newPage();
			String[][] motors = new String[14][];
			for (int i = 0; i < motors.length; i++) {
				motors[i] = new String[] {"M" + i, "1 N", "2 s", "3 N", "4 Ns", "5:1", "6 g", "7 mm"};
			}
			designReportConfiguration(d, "[CFG-0]", 25, 12, motors, true, true);
			designReportConfiguration(d, "[CFG-1]", 25, 2, new String[][] {motors[0]}, false, true);
		});
	}

	/** An open line at a page's foot and the paragraph (or the picture) that ends it. */
	static void paragraphAfterAPhrase() throws Exception {
		// The line fits, the paragraph's leading below it does not: both go to the next page.
		run("phrase-foot-paragraph", PageSize.A6, (d, w) -> {
			fill(d, 325);
			d.add(ITextHelper.createPhrase("Stage: Booster"));
			d.add(line("next", 13.5f, 0, 0));
		});
		// Both fit: 317 + 16 + 13.5 <= 348.
		run("phrase-foot-paragraph-fits", PageSize.A6, (d, w) -> {
			fill(d, 317);
			d.add(ITextHelper.createPhrase("Stage: Booster"));
			d.add(line("next", 13.5f, 0, 0));
		});
		// With a spacing before: the line fits but the spacing below it does not, and both go on; a line that itself
		// does not fit stays, and the paragraph starts the next page without the spacing.
		run("phrase-foot-spaced-paragraph", PageSize.A6, (d, w) -> {
			fill(d, 330);
			d.add(ITextHelper.createPhrase("Stage: Booster"));
			d.add(line("next", 13.5f, 6, 0));
		});
		run("phrase-foot-spaced-paragraph-alone", PageSize.A6, (d, w) -> {
			fill(d, 340);
			d.add(ITextHelper.createPhrase("Stage: Booster"));
			d.add(line("next", 13.5f, 6, 0));
		});
		// The line of 16 fits, 328 + 16 <= 348, but under the leading of 10 that is current it needs 26: it stays.
		run("phrase-foot-spaced-paragraph-leadings", PageSize.A6, (d, w) -> {
			fill(d, 328);
			d.add(ITextHelper.createPhrase("Stage: Sixteen "));
			d.add(new Phrase(10f, "and ten", PrintUtilities.NORMAL));
			d.add(line("next", 13.5f, 6, 0));
		});
		// A picture does not end the line: iText draws it over the line. No report has this sequence, and QtRocket's
		// picture stands below the line.
		run("phrase-then-image", PageSize.A6, (d, w) -> {
			d.add(line("first", 16, 0, 0));
			d.add(ITextHelper.createPhrase("Stage: Sustainer"));
			d.add(image(100, 50));
			d.add(line("next", 13.5f, 0, 0));
		});
	}

	// ---- MonteCarloReport's private helpers (MonteCarloReport.java:263-390), line for line

	static void startNewPage(Document document, PdfWriter writer) {
		writer.setPageEmpty(false);
		document.newPage();
	}

	static PdfPTable table(int columns, float[] widths) throws Exception {
		PdfPTable table = new PdfPTable(columns);
		table.setWidthPercentage(100);
		table.setWidths(widths);
		table.setSpacingBefore(5);
		table.setSpacingAfter(10);
		return table;
	}

	static void addHeaderRow(PdfPTable table, String... values) {
		for (String value : values) {
			PdfPCell cell = new PdfPCell(new Phrase(value, PrintUtilities.SMALL));
			cell.setBorder(Rectangle.BOTTOM);
			cell.setPadding(3);
			cell.setHorizontalAlignment(Element.ALIGN_CENTER);
			table.addCell(cell);
		}
		table.setHeaderRows(1);
	}

	static void addLabelValue(PdfPTable table, String label, String value) {
		PdfPCell labelCell = new PdfPCell(new Phrase(label, PrintUtilities.BOLD));
		labelCell.setBorder(Rectangle.NO_BORDER);
		labelCell.setPadding(3);
		table.addCell(labelCell);
		table.addCell(bodyCell(value));
	}

	static PdfPCell bodyCell(String value) {
		PdfPCell cell = new PdfPCell(new Phrase(value, PrintUtilities.SMALL));
		cell.setBorder(Rectangle.NO_BORDER);
		cell.setPadding(3);
		return cell;
	}

	static void addTitle(Document document, String text) throws Exception {
		Paragraph paragraph = new Paragraph(text, PrintUtilities.BIG_BOLD);
		paragraph.setSpacingAfter(10);
		document.add(paragraph);
	}

	static void addHeading(Document document, String text) throws Exception {
		Paragraph paragraph = new Paragraph(text, PrintUtilities.BIG_BOLD);
		paragraph.setSpacingBefore(6);
		paragraph.setSpacingAfter(6);
		document.add(paragraph);
	}

	static void addSubheading(Document document, String text) throws Exception {
		Paragraph paragraph = new Paragraph(text, PrintUtilities.BOLD);
		paragraph.setSpacingBefore(8);
		paragraph.setSpacingAfter(3);
		document.add(paragraph);
	}

	static void addParagraph(Document document, String text) throws Exception {
		Paragraph paragraph = new Paragraph(text, PrintUtilities.NORMAL);
		paragraph.setSpacingAfter(8);
		document.add(paragraph);
	}

	// ---- running a case

	/** Text written straight onto the page (DesignReport.java:249-278), its baseline's start given y down. */
	static void absoluteText(PdfWriter writer, String text, float x, float yDown) {
		PdfContentByte canvas = writer.getDirectContent();
		canvas.beginText();
		canvas.setFontAndSize(ITextHelper.getBaseFont(), PrintUtilities.NORMAL_FONT_SIZE);
		canvas.moveText(x, writer.getPageSize().getHeight() - yDown);
		canvas.showText(text);
		canvas.endText();
	}

	static void run(String name, Rectangle pageSize, Body body) throws Exception {
		ByteArrayOutputStream out = new ByteArrayOutputStream();
		// PrintController.print(), 80-88.
		Document idoc = new Document(pageSize);
		PdfWriter writer = PdfWriter.getInstance(idoc, out);
		writer.setStrictImageSequence(true);
		writer.addViewerPreference(PdfName.PRINTSCALING, PdfName.NONE);
		writer.addViewerPreference(PdfName.PICKTRAYBYPDFSIZE, PdfBoolean.PDFTRUE);
		idoc.open();
		body.write(idoc, writer);
		idoc.close();
		System.out.println("== case " + name);
		for (String line : PdfReadBack.transcript(out.toByteArray())) {
			System.out.println(line);
		}
	}
}
