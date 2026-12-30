package info.openrocket.swing.gui.print.visitor;

import java.awt.Graphics;
import java.awt.Graphics2D;
import java.awt.Image;
import java.awt.image.BufferedImage;
import java.io.ByteArrayOutputStream;
import java.util.ArrayList;
import java.util.Iterator;
import java.util.List;
import java.util.Set;

import com.itextpdf.awt.PdfGraphics2D;
import com.itextpdf.text.Document;
import com.itextpdf.text.DocumentException;
import com.itextpdf.text.Rectangle;
import com.itextpdf.text.pdf.PdfBoolean;
import com.itextpdf.text.pdf.PdfContentByte;
import com.itextpdf.text.pdf.PdfName;
import com.itextpdf.text.pdf.PdfWriter;

import info.openrocket.core.rocketcomponent.CenteringRing;
import info.openrocket.core.rocketcomponent.FinSet;
import info.openrocket.core.rocketcomponent.InnerTube;
import info.openrocket.core.rocketcomponent.NoseCone;
import info.openrocket.core.rocketcomponent.Rocket;
import info.openrocket.core.rocketcomponent.RocketComponent;
import info.openrocket.core.rocketcomponent.Transition;
import info.openrocket.core.rocketcomponent.position.AxialMethod;
import info.openrocket.swing.gui.print.AbstractPrintable;
import info.openrocket.swing.gui.print.FixedFinMarkingGuide;
import info.openrocket.swing.gui.print.FixedPrintableCenteringRing;
import info.openrocket.swing.gui.print.FixedPrintableNoseCone;
import info.openrocket.swing.gui.print.ITextHelper;
import info.openrocket.swing.gui.print.PrintSettings;
import info.openrocket.swing.gui.print.PrintableComponent;
import info.openrocket.swing.gui.print.PrintableContext;
import info.openrocket.swing.gui.print.PrintableFinSet;
import info.openrocket.swing.gui.print.PrintableTransition;
import info.openrocket.swing.gui.print.components.Rule;
import printgoldens.PrintFixes;

/**
 * What OpenRocket's PrintController.print() makes of the template items (PrintController.java:77-183, its branches
 * NOSE_CONE_TEMPLATE, TRANSITION_TEMPLATE, CENTERING_RING_TEMPLATE, FIN_TEMPLATE and FIN_MARKING_GUIDE), as a real PDF,
 * with where every part went: the page-fit pages and each part's place on them, the tiles and each one's crop, the
 * fin marking guide's page. It sits in OpenRocket's package of the strategies to run their package-private code.
 * <p>
 * What runs is OpenRocket's own code: the iText document and writer as PrintController sets them up,
 * AbstractPrintStrategy.render() (the fit test, createImage() and ITextHelper.renderImageAcrossPages(), the new page),
 * PageFitPrintStrategy (the sort and the placement, through a subclass that notes each page) and the printables. What
 * is written again here, line for line, is the glue whose methods are private: PrintController's loop, the
 * strategies' goDeep() and render(), CenteringRingStrategy's findMotorMount() and overlaps() and
 * FinMarkingGuideStrategy's render(), fitsOnOnePage() and printOnOnePage(). The printables of the nose cones, the
 * centering rings and the guide are the family's copies (fixes.py), which are OpenRocket's with every switch off.
 * Each part goes to OpenRocket's code inside a wrapper ({@link Recorded}) that notes its place and hands out its image
 * inside a {@link RecordingImage}, which notes every crop renderImageAcrossPages() takes. The generator checks that
 * this driver, with every switch off, writes the PDF that PrintController.print() writes, page for page.
 * <p>
 * QtRocket's fixes of OpenRocket bugs 194 (the guide that draws nothing gets no page) and 198 (a ring supports every
 * tube it overlaps) are made here, each behind its switch (fixes.py has their rules).
 */
public final class TemplateLayoutDriver {

	/** A part made: its kind (QtRocket's TemplatePrintPlan::PartKind), its component (none for the guide and rule). */
	public static final class Part {
		public final String kind;
		public final RocketComponent component;
		public final int width;
		public final int height;

		Part(String kind, RocketComponent component, int width, int height) {
			this.kind = kind;
			this.component = component;
			this.width = width;
			this.height = height;
		}
	}

	/** A part drawn on a page: its index, where (TemplatePrintPlan::Placement) and, on a tile, the crop. */
	public static final class Placement {
		public final int part;
		public final int x;
		public final int y;
		public final int[] crop;

		Placement(int part, int x, int y, int[] crop) {
			this.part = part;
			this.x = x;
			this.y = y;
			this.crop = crop;
		}
	}

	/** A page: its kind (TILE, ONE_PAGE, PAGE_FIT), its number in the PDF and its placements. */
	public static final class Page {
		public final String kind;
		public final int number;
		public final List<Placement> placements = new ArrayList<>();

		Page(String kind, int number) {
			this.kind = kind;
			this.number = number;
		}
	}

	/** The pages of an item, or (item null) the page-fit pages. */
	public static final class Section {
		public final String item;
		public final List<Page> pages = new ArrayList<>();

		Section(String item) {
			this.item = item;
		}
	}

	/** What print() made: the parts in order, the sections in order, and the PDF. */
	public static final class Layout {
		public final List<Part> parts = new ArrayList<>();
		public final List<Section> sections = new ArrayList<>();
		public byte[] pdf;
	}

	private TemplateLayoutDriver() {
	}

	/**
	 * PrintController.print(doc, context, out, settings, 0, false) for the template items of {@code context}, on the
	 * rocket {@code rocket}.
	 */
	public static Layout print(Rocket rocket, PrintableContext context, PrintSettings settings) throws Exception {
		Recorder rec = new Recorder();
		ByteArrayOutputStream outputFile = new ByteArrayOutputStream();
		Document idoc = new Document(settings.getPaperOrientation().orient(settings.getPaperSize().getSize()));
		PdfWriter writer = PdfWriter.getInstance(idoc, outputFile);
		rec.writer = writer;
		writer.setStrictImageSequence(true);

		writer.addViewerPreference(PdfName.PRINTSCALING, PdfName.NONE);
		writer.addViewerPreference(PdfName.PICKTRAYBYPDFSIZE, PdfBoolean.PDFTRUE);
		idoc.open();

		// Used to combine multiple components onto fewer sheets of paper
		PageFitPrintStrategy pageFitPrint = new RecordingPageFit(idoc, writer, rec);

		boolean addRule = false;

		Iterator<PrintableContext> toBePrinted = context.iterator();
		while (toBePrinted.hasNext()) {
			PrintableContext printableContext = toBePrinted.next();

			Set<Integer> stages = printableContext.getStageNumber();
			rec.section(printableContext.getPrintable().name());

			switch (printableContext.getPrintable()) {
			case FIN_TEMPLATE:
				new FinSets(idoc, writer, stages, pageFitPrint, rec).writeToDocument(rocket);
				addRule = true;
				break;
			case TRANSITION_TEMPLATE:
				if (new Transitions(idoc, writer, stages, pageFitPrint, false, rec).writeToDocument(rocket)) {
					addRule = true;
				}
				break;
			case NOSE_CONE_TEMPLATE:
				if (new Transitions(idoc, writer, stages, pageFitPrint, true, rec).writeToDocument(rocket)) {
					addRule = true;
				}
				break;
			case CENTERING_RING_TEMPLATE:
				new Rings(idoc, writer, stages, pageFitPrint, rec).writeToDocument(rocket);
				addRule = true;
				break;
			case FIN_MARKING_GUIDE:
				renderFinMarkingGuide(rocket, idoc, writer, rec);
				idoc.newPage();
				addRule = true;
				break;
			default:
				throw new IllegalArgumentException("not a template item: " + printableContext.getPrintable());
			}
		}

		rec.section(null);
		if (addRule) {
			//Add a ruler to the output.
			pageFitPrint.addComponent(rec.part("RULE", null, new Rule(Rule.Orientation.BOTTOM)));
		}

		// Write out parts that we are going to combine onto single sheets of paper
		pageFitPrint.writeToDocument();
		idoc.newPage();

		//Stupid iText throws a really nasty exception if there is no data when close is called.
		if (writer.getCurrentDocumentSize() <= 140) {
			writer.setPageEmpty(false);
		}
		writer.close();
		idoc.close();
		rec.layout.pdf = outputFile.toByteArray();
		return rec.layout;
	}

	/** The nose cones (noseCones) or other transitions below root, in TransitionStrategy.goDeep()'s order. */
	public static List<Transition> transitionsToPrint(RocketComponent root, boolean noseCones) {
		List<Transition> out = new ArrayList<>();
		collectTransitions(root.getChildren(), noseCones, out);
		return out;
	}

	private static void collectTransitions(List<RocketComponent> children, boolean noseCones, List<Transition> out) {
		for (RocketComponent rocketComponent : children) {
			if (rocketComponent instanceof NoseCone) {
				if (noseCones) {
					out.add((Transition) rocketComponent);
				}
			} else if (rocketComponent instanceof Transition && !noseCones) {
				out.add((Transition) rocketComponent);
			} else if (rocketComponent.getChildCount() > 0) {
				collectTransitions(rocketComponent.getChildren(), noseCones, out);
			}
		}
	}

	/** The centering rings below root, in CenteringRingStrategy.goDeep()'s order. */
	public static List<CenteringRing> ringsToPrint(RocketComponent root) {
		List<CenteringRing> out = new ArrayList<>();
		collectRings(root.getChildren(), out);
		return out;
	}

	private static void collectRings(List<RocketComponent> children, List<CenteringRing> out) {
		for (RocketComponent rocketComponent : children) {
			if (rocketComponent instanceof CenteringRing) {
				out.add((CenteringRing) rocketComponent);
			} else if (rocketComponent.getChildCount() > 0) {
				collectRings(rocketComponent.getChildren(), out);
			}
		}
	}

	/** The fin sets below root (of every stage), in FinSetPrintStrategy.goDeep()'s order. */
	public static List<FinSet> finSetsToPrint(RocketComponent root) {
		List<FinSet> out = new ArrayList<>();
		collectFinSets(root.getChildren(), out);
		return out;
	}

	private static void collectFinSets(List<RocketComponent> children, List<FinSet> out) {
		for (RocketComponent rocketComponent : children) {
			if (rocketComponent instanceof FinSet) {
				out.add((FinSet) rocketComponent);
			} else if (rocketComponent.getChildCount() > 0) {
				collectFinSets(rocketComponent.getChildren(), out);
			}
		}
	}

	/**
	 * CenteringRingStrategy.findMotorMount() (CenteringRingStrategy.java:62-79): the inner tubes among the ring's
	 * siblings that it overlaps.
	 */
	public static List<InnerTube> findMotorMount(CenteringRing rc) {
		RocketComponent parent = rc.getParent();
		List<RocketComponent> siblings = parent.getChildren();

		List<InnerTube> mounts = new ArrayList<>();
		for (RocketComponent rocketComponents : siblings) {
			if (rocketComponents != rc) {
				if (rocketComponents instanceof InnerTube) {
					InnerTube it = (InnerTube) rocketComponents;
					if (overlaps(rc, it)) {
						mounts.add(it);
					}
				}
			}
		}

		return mounts;
	}

	/** CenteringRingStrategy.overlaps() (CenteringRingStrategy.java:89-102), with QtRocket's fix of bug 198. */
	static boolean overlaps(CenteringRing one, InnerTube two) {
		final double crTopPosition = one.getAxialOffset(AxialMethod.ABSOLUTE);
		final double mmTopPosition = two.getAxialOffset(AxialMethod.ABSOLUTE);
		final double crBottomPosition = one.getLength() + crTopPosition;
		final double mmBottomPosition = two.getLength() + mmTopPosition;

		if (PrintFixes.on("198")) {
			// QtRocket's fix of OpenRocket bug 198: the intervals intersect.
			return crTopPosition <= mmBottomPosition && crBottomPosition >= mmTopPosition;
		}
		if (crTopPosition >= mmTopPosition && crTopPosition <= mmBottomPosition) {
			return true;
		}
		if (crBottomPosition >= mmTopPosition && crBottomPosition <= mmBottomPosition) {
			return true;
		}
		return false;
	}

	/** FinMarkingGuideStrategy.render(), :66-82, with fitsOnOnePage() (:92-100) and printOnOnePage() (:107-114). */
	private static void renderFinMarkingGuide(Rocket rocket, Document document, PdfWriter writer, Recorder rec)
			throws DocumentException {
		FixedFinMarkingGuide pfs = new FixedFinMarkingGuide(rocket);
		int part = rec.addPart("FIN_MARKING_GUIDE", null, pfs.getWidth(), pfs.getHeight());

		java.awt.Dimension size = pfs.getSize();
		if (PrintFixes.on("194") && (size.getWidth() <= 0 || size.getHeight() <= 0)) {
			// QtRocket's fix of OpenRocket bug 194: a guide that draws nothing gets no page.
			return;
		}
		final float pageWidth = document.getPageSize().getWidth();
		final float pageHeight = document.getPageSize().getHeight();
		if ((int) Math.ceil(size.getWidth() / pageWidth) <= 1.0d && (int) Math.ceil(size.getHeight() / pageHeight) <= 1.0d) {
			PdfContentByte cb = writer.getDirectContent();
			rec.page("ONE_PAGE").placements.add(new Placement(part, 0, 0, null));
			PdfGraphics2D g2 = new PdfGraphics2D(cb, pageWidth, pageHeight);
			pfs.print(g2);
			g2.dispose();
			document.newPage();
		} else {
			BufferedImage raster = (BufferedImage) pfs.createImage();
			if (PrintFixes.on("193")) {
				// QtRocket's fix of OpenRocket bug 193: the height ends a margin (18) below the last tab, so that the
				// raster's last row of tiles may start below the drawing: such a row gets no pages.
				final int step = (int) (pageHeight - 2 * 21);
				final int lastRow = (raster.getHeight() - 1) / step * step;
				if (lastRow > pfs.getHeight() - 18) {
					raster = raster.getSubimage(0, 0, raster.getWidth(), lastRow);
				}
			}
			BufferedImage image = rec.tiled(part, raster);
			ITextHelper.renderImageAcrossPages(new Rectangle(pageWidth, pageHeight), document, writer, image);
		}
	}

	/** What the driver has seen so far. */
	private static final class Recorder {
		final Layout layout = new Layout();
		PdfWriter writer;
		Section current;

		void section(String item) {
			current = new Section(item);
			layout.sections.add(current);
		}

		int addPart(String kind, RocketComponent component, int width, int height) {
			layout.parts.add(new Part(kind, component, width, height));
			return layout.parts.size() - 1;
		}

		Recorded part(String kind, RocketComponent component, PrintableComponent printable) {
			int index = addPart(kind, component, printable.getWidth(), printable.getHeight());
			return new Recorded(printable, index, this);
		}

		Page page(String kind) {
			Page page = new Page(kind, writer.getPageNumber());
			current.pages.add(page);
			return page;
		}

		RecordingImage tiled(int part, BufferedImage image) {
			return new RecordingImage(image, part, this);
		}
	}

	/** PageFitPrintStrategy, noting each page it starts (createGraphics(), once per page). */
	private static final class RecordingPageFit extends PageFitPrintStrategy {
		private final Recorder rec;

		RecordingPageFit(Document doc, PdfWriter writer, Recorder rec) {
			super(doc, writer);
			this.rec = rec;
		}

		@Override
		PdfGraphics2D createGraphics(float theWPage, float theHPage, PdfContentByte theCb) {
			rec.page("PAGE_FIT");
			return super.createGraphics(theWPage, theHPage, theCb);
		}
	}

	/**
	 * A part as OpenRocket's code sees it (its size, print(), createImage()), noting where the page fit places it and
	 * handing out its image in a {@link RecordingImage}.
	 */
	private static final class Recorded extends AbstractPrintable<PrintableComponent> {
		private PrintableComponent inner;
		private int index;
		private Recorder rec;

		Recorded(PrintableComponent inner, int index, Recorder rec) {
			super(inner);
			this.index = index;
			this.rec = rec;
		}

		@Override
		protected void init(PrintableComponent component) {
			inner = component;
			setSize(component.getSize());
		}

		@Override
		protected void draw(Graphics2D g2) {
			throw new UnsupportedOperationException("drawn through print() or createImage()");
		}

		@Override
		public void paintComponent(Graphics g) {
			throw new UnsupportedOperationException("drawn through print() or createImage()");
		}

		@Override
		public void setPrintOffset(int x, int y) {
			super.setPrintOffset(x, y);
			inner.setPrintOffset(x, y);
			Page page = rec.current.pages.get(rec.current.pages.size() - 1);
			page.placements.add(new Placement(index, x, y, null));
		}

		@Override
		public void print(Graphics g) {
			inner.print(g);
		}

		@Override
		public Image createImage() {
			return rec.tiled(index, (BufferedImage) ((AbstractPrintable<?>) inner).createImage());
		}
	}

	/**
	 * A part's image (its own raster) that notes every crop ITextHelper.renderImageAcrossPages() takes of it, each a
	 * page of its own.
	 */
	private static final class RecordingImage extends BufferedImage {
		private final int part;
		private final Recorder rec;

		RecordingImage(BufferedImage image, int part, Recorder rec) {
			super(image.getColorModel(), image.getRaster(), image.isAlphaPremultiplied(), null);
			this.part = part;
			this.rec = rec;
		}

		@Override
		public BufferedImage getSubimage(int x, int y, int w, int h) {
			// renderImageAcrossPages() draws each crop at (margin, margin), the margin (int) min(36, 21.6) = 21.
			rec.page("TILE").placements.add(new Placement(part, 21 - x, 21 - y, new int[] { x, y, w, h }));
			return super.getSubimage(x, y, w, h);
		}
	}

	/** TransitionStrategy (TransitionStrategy.java:51-93), with the family's nose cones. */
	private static final class Transitions extends AbstractPrintStrategy<Boolean> {
		private final boolean printNoseCones;
		private final Recorder rec;

		Transitions(Document doc, PdfWriter theWriter, Set<Integer> theStagesToVisit, PageFitPrintStrategy pageFit,
				boolean noseCones, Recorder rec) {
			super(doc, pageFit, theWriter, theStagesToVisit);
			this.printNoseCones = noseCones;
			this.rec = rec;
		}

		@Override
		protected Boolean goDeep(final List<RocketComponent> theRc) {
			boolean result = false;
			for (RocketComponent rocketComponent : theRc) {
				if (rocketComponent instanceof NoseCone) {
					if (printNoseCones) {
						result |= renderTransition((Transition) rocketComponent);
					}
				} else if (rocketComponent instanceof Transition && !printNoseCones) {
					result |= renderTransition((Transition) rocketComponent);
				} else if (rocketComponent.getChildCount() > 0) {
					result |= goDeep(rocketComponent.getChildren());
				}
			}
			return result;
		}

		private boolean renderTransition(final Transition component) {
			try {
				AbstractPrintable<?> pfs;
				if (component instanceof NoseCone) {
					pfs = new FixedPrintableNoseCone((NoseCone) component);
				} else {
					pfs = new PrintableTransition(component);
				}
				render(rec.part(component instanceof NoseCone ? "NOSE_CONE" : "TRANSITION", component, pfs));
			} catch (DocumentException e) {
				throw new IllegalStateException("Could not render the transition.", e);
			}
			return true;
		}
	}

	/** CenteringRingStrategy (CenteringRingStrategy.java:42-52, :110-119), with the family's rings. */
	private static final class Rings extends AbstractPrintStrategy<Void> {
		private final Recorder rec;

		Rings(Document doc, PdfWriter theWriter, Set<Integer> theStagesToVisit, PageFitPrintStrategy pageFit,
				Recorder rec) {
			super(doc, pageFit, theWriter, theStagesToVisit);
			this.rec = rec;
		}

		@Override
		protected Void goDeep(final List<RocketComponent> theRc) {
			for (RocketComponent rocketComponent : theRc) {
				if (rocketComponent instanceof CenteringRing) {
					renderRing((CenteringRing) rocketComponent);
				} else if (rocketComponent.getChildCount() > 0) {
					goDeep(rocketComponent.getChildren());
				}
			}
			return null;
		}

		private void renderRing(final CenteringRing component) {
			try {
				AbstractPrintable<CenteringRing> pfs = FixedPrintableCenteringRing.create(component,
						findMotorMount(component));
				render(rec.part("CENTERING_RING", component, pfs));
			} catch (DocumentException e) {
				throw new IllegalStateException("Could not render the centering ring.", e);
			}
		}
	}

	/** FinSetPrintStrategy (FinSetPrintStrategy.java:38-66). */
	private static final class FinSets extends AbstractPrintStrategy<Void> {
		private final Recorder rec;

		FinSets(Document doc, PdfWriter theWriter, Set<Integer> theStages, PageFitPrintStrategy pageFit, Recorder rec) {
			super(doc, pageFit, theWriter, theStages);
			this.rec = rec;
		}

		@Override
		protected Void goDeep(final List<RocketComponent> theRc) {
			for (RocketComponent rocketComponent : theRc) {
				if (rocketComponent instanceof FinSet) {
					renderFinSet((FinSet) rocketComponent);
				} else if (rocketComponent.getChildCount() > 0) {
					goDeep(rocketComponent.getChildren());
				}
			}
			return null;
		}

		private void renderFinSet(final FinSet finSet) {
			if (shouldPrintStage(finSet.getStageNumber())) {
				try {
					AbstractPrintable<FinSet> pfs = new PrintableFinSet(finSet);
					render(rec.part("FIN_SET", finSet, pfs));
				} catch (DocumentException e) {
					throw new IllegalStateException("Could not render fin.", e);
				}
			}
		}
	}
}
