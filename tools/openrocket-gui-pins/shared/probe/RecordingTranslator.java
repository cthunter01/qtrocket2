package probe;

import info.openrocket.core.l10n.L10N;
import info.openrocket.core.l10n.ResourceBundleTranslator;
import info.openrocket.core.l10n.Translator;

import java.util.ArrayList;
import java.util.LinkedHashSet;
import java.util.List;
import java.util.Locale;
import java.util.MissingResourceException;
import java.util.Set;

/**
 * OpenRocket's translator (swing's ServicesForTesting's: messages.properties through a ResourceBundleTranslator, in
 * en_US) that records every key it is asked for and has (Milestone 5, run 1, part N3): a probe binds it as the
 * injector's Translator, so that the families design-tab, appearance-panel and materials can tell which of the keys of a text's
 * English the widgets they walk were made from (SwingFacts.window: the keys asked for while a surface was made).
 * OpenRocket's ClassBasedTranslator asks for "&lt;class&gt;.&lt;key&gt;" before "&lt;key&gt;"; only the keys the
 * bundle has are recorded, those of get(base, text) too ("&lt;base&gt;.&lt;normalized text&gt;", as
 * ResourceBundleTranslator looks them up). SwingFacts.keysOf() gives a text no key the translator was never asked for:
 * a text OpenRocket does not translate (an example design's title) gets none, even where messages.properties has its
 * English.
 */
public final class RecordingTranslator implements Translator {

	public static final RecordingTranslator INSTANCE = new RecordingTranslator();

	private final Translator translator;
	private final List<String> requested = new ArrayList<>();

	private RecordingTranslator() {
		Locale.setDefault(Locale.US);
		translator = new ResourceBundleTranslator("l10n.messages");
	}

	/** The position of the next key asked for (a mark for since()). */
	public synchronized int mark() {
		return requested.size();
	}

	/** The keys asked for since @p mark, each once. */
	public synchronized Set<String> since(int mark) {
		return new LinkedHashSet<>(requested.subList(mark, requested.size()));
	}

	@Override
	public String get(String key) {
		String text = translator.get(key);
		synchronized (this) {
			requested.add(key);
		}
		return text;
	}

	@Override
	public String get(String base, String text) {
		// The key ResourceBundleTranslator.get(base, text) looks up (the materials' names: "material.<name>"),
		// recorded when the bundle has it.
		String translated = translator.get(base, text);
		String key = base + "." + L10N.normalize(text);
		if (translator.checkIfKeyExists(key)) {
			synchronized (this) {
				requested.add(key);
			}
		}
		return translated;
	}

	@Override
	public String getBaseText(String base, String translation) {
		return translator.getBaseText(base, translation);
	}

	@Override
	public boolean checkIfKeyExists(String key) {
		try {
			get(key);
			return true;
		} catch (MissingResourceException e) {
			return false;
		}
	}
}
