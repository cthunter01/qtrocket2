package probe;

import java.io.File;
import java.lang.reflect.InvocationTargetException;
import java.lang.reflect.Method;
import java.nio.file.Files;
import java.util.List;

import com.google.inject.AbstractModule;
import com.google.inject.Guice;
import com.google.inject.Module;
import com.google.inject.util.Modules;

import info.openrocket.core.ServicesForTesting;
import info.openrocket.core.appearance.DecalImage;
import info.openrocket.core.document.Attachment;
import info.openrocket.core.document.OpenRocketDocument;
import info.openrocket.core.document.OpenRocketDocumentFactory;
import info.openrocket.core.file.FileSystemAttachmentFactory;
import info.openrocket.core.plugin.PluginModule;
import info.openrocket.core.preferences.ApplicationPreferences;
import info.openrocket.core.startup.Application;
import info.openrocket.swing.gui.util.EditDecalHelper;
import info.openrocket.swing.gui.util.GraphicsEditorChooser;
import info.openrocket.swing.gui.util.SwingPreferences;
import info.openrocket.swing.gui.watcher.FileWatcher;
import info.openrocket.swing.gui.watcher.WatchEvent;
import info.openrocket.swing.gui.watcher.WatchService;
import info.openrocket.swing.gui.watcher.WatchServiceImpl;

/**
 * Milestone 5 run 2, part A4 (from the M5 appearance scout's EditorProbe): what OpenRocket's decal editor
 * (EditDecalHelper) and its helpers do, headless on OpenRocket's core with ServicesForTesting and SwingPreferences
 * of a fresh store: the command line of a "Command Line" editor (the private buildCustomEditorCommand() and
 * splitCommand(), by reflection) for a table of commands and files, on Linux and with os.name set to macOS's
 * (SystemInfo.getPlatform() reads it on every call); GraphicsEditorChooser's private quoteIfNeeded(); a FileWatcher's
 * monitor() over a file whose modification time the probe sets (missing, made, unchanged, later, earlier, gone,
 * back); the decal editor preference's setters and getters (SwingPreferences); and the temporary file the private
 * launchEditor() exports an image to (its name's prefix and suffix, whether it holds the image's bytes and becomes
 * the image's decal file), for image names with and without an extension, run with the command "true" (which
 * ends at once). No graphics editor and no window is started. Paths below the probe's temporary directory are
 * printed from "<tmp>". tests/gui/util/EditorCommandLineTests.cpp, PollingDecalFileWatcherTests.cpp,
 * DecalEditorTests.cpp and tests/gui/settings/DecalEditorPreferencesTests.cpp pin what it prints by hand.
 */
public final class DecalEditorProbe {

	static EditDecalHelper helper;
	static String tmp;

	public static void main(String[] args) throws Exception {
		Module swing = new AbstractModule() {
			@Override
			protected void configure() {
				bind(ApplicationPreferences.class).to(SwingPreferences.class);
				bind(WatchService.class).to(WatchServiceImpl.class);
			}
		};
		Application.setInjector(Guice.createInjector(Modules.override(new ServicesForTesting()).with(swing),
				new PluginModule()));
		helper = Application.getInjector().getInstance(EditDecalHelper.class);
		tmp = new File(System.getProperty("java.io.tmpdir")).getCanonicalPath();

		commandLines();
		quoting();
		watcher();
		preferences();
		temporaryFiles();
		System.exit(0);
	}

	static String text(Object value) {
		return String.valueOf(value).replace(tmp, "<tmp>");
	}

	// ------------------------------------------------------------------ command lines

	static final String[][] COMMANDS = {
			{ "gimp %%", "/tmp/OR_graphics1.png" },
			{ "gimp", "/tmp/OR_graphics1.png" },
			{ "  gimp  ", "/tmp/OR_graphics1.png" },
			{ "", "/tmp/OR_graphics1.png" },
			{ "   ", "/tmp/OR_graphics1.png" },
			{ "\"\"", "/tmp/OR_graphics1.png" },
			{ "''", "/tmp/OR_graphics1.png" },
			{ "%%", "/tmp/OR_graphics1.png" },
			{ "\"%%\"", "/tmp/a b.png" },
			{ "gimp --new %% --x=%%", "/tmp/f.png" },
			{ "gimp a%%b", "/tmp/f.png" },
			{ "gimp %%%", "/tmp/f.png" },
			{ "\"C:\\\\Program Files\\\\X\\\\x.exe\" \"%%\"", "/tmp/a b.png" },
			{ "C:\\GIMP\\gimp.exe %%", "C:\\t\\f.png" },
			{ "'it''s' %%", "/tmp/f.png" },
			{ "\"a 'b' c\" 'd \"e\" f'", "/tmp/f.png" },
			{ "a\\ b %%", "/tmp/f.png" },
			{ "'a\\ b' %%", "/tmp/f.png" },
			{ "\"a\\\" b\" %%", "/tmp/f.png" },
			{ "x\\", "/tmp/f.png" },
			{ "a\tb\nc\u000Bd\u001Ce\u2003f\u00A0g\u2007h\u202Fi", "/tmp/f.png" },
			{ "gimp", "" },
			{ "", "" },
			{ "open -a Preview %%", "/tmp/f.png" },
			{ "open -a", "/tmp/f.png" },
			{ "open", "/tmp/f.png" },
			{ "\"open\" -a gimp", "/tmp/f.png" },
	};

	static String escaped(String s) {
		StringBuilder b = new StringBuilder();
		for (char c : s.toCharArray()) {
			if (c < 0x20 || c > 0x7E) {
				b.append(String.format("\\u%04X", (int) c));
			} else {
				b.append(c);
			}
		}
		return b.toString();
	}

	static String tokens(List<?> list) {
		StringBuilder b = new StringBuilder("[");
		for (int i = 0; i < list.size(); i++) {
			if (i > 0) {
				b.append(", ");
			}
			b.append('<').append(escaped(String.valueOf(list.get(i)))).append('>');
		}
		return b.append(']').toString();
	}

	static void commandLines() throws Exception {
		Method build = EditDecalHelper.class.getDeclaredMethod("buildCustomEditorCommand", String.class,
				String.class);
		build.setAccessible(true);
		Method split = EditDecalHelper.class.getDeclaredMethod("splitCommand", String.class);
		split.setAccessible(true);
		String linux = System.getProperty("os.name");
		System.out.println("== command lines");
		for (String[] command : COMMANDS) {
			System.setProperty("os.name", linux);
			List<?> unix = (List<?>) build.invoke(helper, command[0], command[1]);
			System.setProperty("os.name", "Mac OS X");
			List<?> mac = (List<?>) build.invoke(helper, command[0], command[1]);
			System.setProperty("os.name", "Windows 10");
			List<?> windows = (List<?>) build.invoke(helper, command[0], command[1]);
			System.setProperty("os.name", linux);
			List<?> parts = (List<?>) split.invoke(helper, command[0]);
			System.out.println("command <" + escaped(command[0]) + "> file <" + escaped(command[1]) + ">");
			System.out.println("  split   " + tokens(parts));
			System.out.println("  unix    " + tokens(unix));
			System.out.println("  windows " + tokens(windows));
			System.out.println("  macos   " + tokens(mac));
		}
	}

	// ------------------------------------------------------------------ quoting

	static void quoting() throws Exception {
		Method quote = GraphicsEditorChooser.class.getDeclaredMethod("quoteIfNeeded", String.class);
		quote.setAccessible(true);
		System.out.println("== chooser quoting");
		for (String path : new String[] { "", "/usr/bin/gimp", "/Applications/GIMP 2.app", "C:\\GIMP\\gimp.exe",
				"C:\\Program Files\\GIMP 2\\bin\\gimp.exe", "/a\tb", "/a\"b c", "/a\"b" }) {
			System.out.println("<" + escaped(path) + "> -> <" + escaped((String) quote.invoke(null, path)) + ">");
		}
	}

	// ------------------------------------------------------------------ the watcher

	static void watcher() throws Exception {
		System.out.println("== file watcher");
		File file = new File(tmp, "watched.png");
		final int[] events = { 0 };
		FileWatcher watcher = new FileWatcher(file) {
			@Override
			public void handleEvent(WatchEvent evt) {
				events[0]++;
			}
		};
		step(watcher, "missing");
		Files.write(file.toPath(), new byte[] { 1 });
		file.setLastModified(1_000_000_000_000L);
		step(watcher, "made at 1000000000000");
		step(watcher, "unchanged");
		file.setLastModified(1_000_000_002_000L);
		step(watcher, "later 1000000002000");
		step(watcher, "unchanged");
		file.setLastModified(1_000_000_001_000L);
		step(watcher, "earlier 1000000001000");
		file.setLastModified(1_000_000_003_000L);
		step(watcher, "later 1000000003000");
		file.delete();
		step(watcher, "gone");
		Files.write(file.toPath(), new byte[] { 2 });
		file.setLastModified(1_000_000_004_000L);
		step(watcher, "back at 1000000004000");
		file.delete();
	}

	static void step(FileWatcher watcher, String what) {
		WatchEvent event = watcher.monitor();
		System.out.println(what + ": " + event);
	}

	// ------------------------------------------------------------------ the preference

	static void preferences() {
		System.out.println("== preference");
		SwingPreferences prefs = (SwingPreferences) Application.getPreferences();
		state(prefs, "fresh store");
		prefs.setDecalEditorPreference(true, null);
		state(prefs, "set(true, null)");
		prefs.setDecalEditorPreference(true, "gimp %%");
		state(prefs, "set(true, gimp %%)");
		prefs.setDecalEditorPreference(false, "gimp %%");
		state(prefs, "set(false, gimp %%)");
		prefs.setDecalEditorPreference(false, "");
		state(prefs, "set(false, '')");
		prefs.setDecalEditorPreference(false, "<SYSTEM>");
		state(prefs, "set(false, <SYSTEM>)");
		prefs.setDecalEditorPreference(false, null);
		state(prefs, "set(false, null)");
		prefs.setDecalEditorPreference(false, "x");
		prefs.clearDecalEditorPreference();
		state(prefs, "clear()");
	}

	static void state(SwingPreferences prefs, String what) {
		System.out.println(what + ": set=" + prefs.isDecalEditorPreferenceSet() + " system="
				+ prefs.isDecalEditorPreferenceSystem() + " commandLine=" + prefs.getDecalEditorCommandLine()
				+ " stored=" + prefs.getString("decalEditorPreference", null));
	}

	// ------------------------------------------------------------------ the temporary files

	static void temporaryFiles() throws Exception {
		System.out.println("== temporary files");
		Method launch = EditDecalHelper.class.getDeclaredMethod("launchEditor", java.awt.Window.class,
				boolean.class, String.class, DecalImage.class);
		launch.setAccessible(true);
		OpenRocketDocument document = OpenRocketDocumentFactory.createNewRocket();
		File sources = new File(tmp, "sources");
		sources.mkdirs();
		for (String name : new String[] { "a.png", "noext", ".hidden", "b.tar.gz", "c." }) {
			File source = new File(sources, name);
			Files.write(source.toPath(), ("bytes of " + name).getBytes("UTF-8"));
			Attachment attachment = new FileSystemAttachmentFactory().getAttachment(source);
			DecalImage image = document.getDecalImage(attachment);
			try {
				launch.invoke(helper, null, false, "true", image);
				File file = image.getDecalFile();
				String fileName = file.getName();
				String digits = fileName.replaceAll("^OR_graphics(-?[0-9]+)(.*)$", "$1");
				String rest = fileName.replaceAll("^OR_graphics(-?[0-9]+)(.*)$", "$2");
				System.out.println("image " + image.getName() + ": file " + text(file.getParent()) + "/OR_graphics"
						+ (digits.matches("-?[0-9]+") ? "<digits>" : digits) + rest + " bytes="
						+ new String(Files.readAllBytes(file.toPath()), "UTF-8"));
			} catch (InvocationTargetException e) {
				System.out.println("image " + image.getName() + ": " + text(e.getCause()));
			}
		}
	}
}
