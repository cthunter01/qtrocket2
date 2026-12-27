package interchange;

import java.io.StringWriter;
import java.lang.reflect.Method;
import java.util.ArrayList;
import java.util.List;

import jakarta.xml.bind.JAXBContext;
import jakarta.xml.bind.Marshaller;

/**
 * The input text-rules of the family rocksim-export (README.md, "The family rocksim-export"): two trees of the
 * export's data transfer objects made by hand and marshalled as RockSimSaver.marshalToRockSim() marshals a
 * document's (a JAXB fragment, formatted). They show the text JAXB writes whatever a design holds: the layout, the
 * elements of an empty tree, how a text and a double are written.
 * <p>
 * A tree is made twice, of OpenRocket's own classes and of the copies fixes.py edits, by name ({@link Dtos}): the
 * generator compares the two texts as it does a design's.
 */
final class RockSimTextRules {

	static final String NAME = "text-rules";
	static final String DESCRIPTION = "two trees of the export's data transfer objects made by hand, marshalled as"
			+ " RockSimSaver marshals a document's: the layout and defaults of a nearly empty tree, and how JAXB"
			+ " writes texts (quotes, tab, line feed, carriage return, & < >, ]]>, outer blanks, an empty and a null"
			+ " text, non-ASCII characters, U+007F, U+0085 and the characters XML 1.0 forbids, which QtRocket's fix"
			+ " removes) and doubles (zeros, the bounds of the plain notation, the smallest, NaN and the infinities)";

	static final String OPENROCKET_PACKAGE = "info.openrocket.core.file.rocksim.export";
	static final String COPIES_PACKAGE = "interchange.rocksimexport";

	/** A tree: the file its text goes to and what it shows. */
	record Tree(String file, String description) {
	}

	static final List<Tree> TREES = List.of(
			new Tree("hand-made.rkt", "the tree of RockSimDocumentDTOTest.testDTO() (a design named Test whose first"
					+ " stage holds a nose cone with a base diameter of 10 and a calculated CG of 1.3) after"
					+ " BasePartDTO.resetCurrentSerialNumber(): the fields of a part and of a design at Java's"
					+ " defaults, the empty stages and the absent simulation list"),
			new Tree("texts.rkt", "a design whose first stage holds a nose cone per rule, the rule's text as its"
					+ " name and the rule's double as its base diameter; the design's own name and a material"
					+ " show that the rules are every text's"));

	/** A nose cone of texts.rkt: its name (null for none) and its base diameter. */
	private record Cone(String name, double baseDia) {
	}

	private RockSimTextRules() {
	}

	/** The characters of the code points {@code codePoints} (non-ASCII text without escapes in the source). */
	private static String chars(int... codePoints) {
		return new String(codePoints, 0, codePoints.length);
	}

	/** The nose cones of texts.rkt, in their order. */
	private static List<Cone> cones() {
		List<Cone> cones = new ArrayList<>();
		cones.add(new Cone("Plain", 0.0));
		cones.add(new Cone("\"double\" and 'single' quotes", -0.0));
		cones.add(new Cone("a tab\tinside", 1.0E-4));
		cones.add(new Cone("a line\nfeed", 0.001));
		cones.add(new Cone("a carriage\rreturn and a pair\r\nof both", 9999999.0));
		cones.add(new Cone("fish & chips <b>bold</b> a > b", 1.0E7));
		cones.add(new Cone("the end of a CDATA section ]]> in a text", Double.MIN_VALUE));
		cones.add(new Cone("  outer blanks  ", Double.NaN));
		cones.add(new Cone("", Double.POSITIVE_INFINITY));
		cones.add(new Cone(null, Double.NEGATIVE_INFINITY));
		cones.add(new Cone("caf" + chars(0xe9), 1.0));
		cones.add(new Cone("rocket " + chars(0x1f680), -1.5));
		cones.add(new Cone("delete" + chars(0x7f) + "d", 0.1));
		cones.add(new Cone("next" + chars(0x85) + "line", 123456.789));
		cones.add(new Cone("start of heading" + chars(0x1) + "removed", 100.0));
		cones.add(new Cone("unit separator" + chars(0x1f) + "removed", 2.6E10));
		cones.add(new Cone("noncharacter FFFE" + chars(0xfffe) + "removed", 3.0E-4));
		cones.add(new Cone("noncharacter FFFF" + chars(0xffff) + "removed", 980.0));
		cones.add(new Cone("nul" + chars(0x0) + "removed", Double.MAX_VALUE));
		cones.add(new Cone("an entity &amp; a reference &#65; stay texts", -1.0E-4));
		return cones;
	}

	/**
	 * The text of {@code tree} made of the classes of {@code dtoPackage}, as RockSimSaver.marshalToRockSim() makes a
	 * document's: BasePartDTO's serial numbers from 1, a fragment, formatted.
	 */
	static String marshal(Tree tree, String dtoPackage) throws Exception {
		Dtos dtos = new Dtos(dtoPackage);
		dtos.resetSerialNumbers();
		try {
			Object document = switch (tree.file()) {
				case "hand-made.rkt" -> handMade(dtos);
				case "texts.rkt" -> texts(dtos);
				default -> throw new IllegalArgumentException("no tree " + tree.file());
			};
			JAXBContext binder = JAXBContext.newInstance(document.getClass());
			Marshaller marshaller = binder.createMarshaller();
			marshaller.setProperty(Marshaller.JAXB_FRAGMENT, Boolean.TRUE);
			marshaller.setProperty(Marshaller.JAXB_FORMATTED_OUTPUT, Boolean.TRUE);
			StringWriter text = new StringWriter();
			marshaller.marshal(document, text);
			return text.toString();
		} finally {
			dtos.resetSerialNumbers();
		}
	}

	/** RockSimDocumentDTOTest.testDTO()'s tree. */
	private static Object handMade(Dtos dtos) throws Exception {
		Object noseCone = dtos.make("NoseConeDTO");
		dtos.call(noseCone, "setBaseDia", 10.0d);
		dtos.call(noseCone, "setCalcCG", 1.3d);

		Object stage1 = dtos.make("StageDTO");
		dtos.call(stage1, "addExternalPart", noseCone);

		Object design2 = dtos.make("RocketDesignDTO");
		dtos.call(design2, "setName", "Test");
		dtos.call(design2, "setStage3", stage1);

		Object design = dtos.make("RockSimDesignDTO");
		dtos.call(design, "setDesign", design2);
		Object message = dtos.make("RockSimDocumentDTO");
		dtos.call(message, "setDesign", design);
		return message;
	}

	/** A design of one stage with a nose cone per rule. */
	private static Object texts(Dtos dtos) throws Exception {
		Object stage = dtos.make("StageDTO");
		List<Cone> cones = cones();
		for (int i = 0; i < cones.size(); i++) {
			Cone cone = cones.get(i);
			Object noseCone = dtos.make("NoseConeDTO");
			dtos.call(noseCone, "setName", cone.name());
			dtos.call(noseCone, "setBaseDia", cone.baseDia());
			if (i == 0) {
				dtos.call(noseCone, "setMaterial", "Oak & \"ash\" <ply>");
				dtos.call(noseCone, "setKnownMass", 12.5d);
				dtos.call(noseCone, "setKnownCG", -0.0d);
			}
			dtos.call(stage, "addExternalPart", noseCone);
		}

		Object rocket = dtos.make("RocketDesignDTO");
		dtos.call(rocket, "setName", "Texts & <doubles> \"as JAXB writes them\"");
		dtos.call(rocket, "setStage3", stage);
		dtos.call(rocket, "setStageCount", 1);
		dtos.call(rocket, "setLastSerialNumber", cones.size());

		Object design = dtos.make("RockSimDesignDTO");
		dtos.call(design, "setDesign", rocket);
		Object document = dtos.make("RockSimDocumentDTO");
		dtos.call(document, "setDesign", design);
		return document;
	}

	/** The data transfer objects of one package, OpenRocket's own or the copies', made and set by name. */
	private static final class Dtos {

		private final String dtoPackage;

		Dtos(String dtoPackage) {
			this.dtoPackage = dtoPackage;
		}

		/** A new object of the class {@code simpleName}, by its public constructor without arguments. */
		Object make(String simpleName) throws Exception {
			return Class.forName(dtoPackage + "." + simpleName).getConstructor().newInstance();
		}

		/** Calls the public method {@code name} of {@code target} that takes {@code argument}. */
		void call(Object target, String name, Object argument) throws Exception {
			Method found = null;
			for (Method method : target.getClass().getMethods()) {
				if (method.getName().equals(name) && method.getParameterCount() == 1
						&& accepts(method.getParameterTypes()[0], argument)) {
					if (found != null) {
						throw new IllegalStateException(name + " is ambiguous for " + argument);
					}
					found = method;
				}
			}
			if (found == null) {
				throw new IllegalStateException("no method " + name + " of " + target.getClass() + " for " + argument);
			}
			found.invoke(target, argument);
		}

		private static boolean accepts(Class<?> type, Object argument) {
			if (argument == null) {
				return !type.isPrimitive();
			}
			if (type == double.class) {
				return argument instanceof Double;
			}
			if (type == int.class) {
				return argument instanceof Integer;
			}
			return type.isInstance(argument);
		}

		/** BasePartDTO.resetCurrentSerialNumber() of the package. */
		void resetSerialNumbers() throws Exception {
			Class.forName(dtoPackage + ".BasePartDTO").getMethod("resetCurrentSerialNumber").invoke(null);
		}
	}
}
