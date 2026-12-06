#!/usr/bin/env python3
"""QtRocket's fixes of OpenRocket's 3D materials, as edits of OpenRocket's own sources (the gui-pins family
figure3d-materials; README.md, "figure3d-materials").

The family pins the values OpenRocket's material binder binds for each object of the 3D view in each mode
(DefaultMaterialBinder.bind(), with TransparencyPolicy's rules), but where QtRocket fixes one of OpenRocket's bugs
115-117 (plan section 13.4). The binder sets GL uniforms, so the probe runs a copy of it whose GL calls record what
they would set (INSTRUMENTS below: the probe's instruments, always applied, which change no value), and each fix is an
exact edit of the copies behind a switch, probe.MaterialFixes.on(<id>) (FIXES below), so that the probe can bind
Java's values, QtRocket's (every switch on) and each fix alone. The edit is the rule: run 2's material model makes the
"on" branch.

Run as a script, it copies OpenRocket's DefaultMaterialBinder and TransparencyPolicy (swing gui/figure3d/rendering)
into OUT_DIR, moves them into the package probe.fixedmaterials (the rest of the rendering package stays OpenRocket's,
reached by a wildcard import that the copies of the same package shadow), applies the instruments' and the fixes'
edits (the text an edit replaces must occur exactly as often as it says, once unless "count" says otherwise), and
writes OUT_DIR/fixes.txt, the switches' ids, one per line, in FIXES' order.

usage: fixes.py OPENROCKET_DIR OUT_DIR
"""
import pathlib
import sys

RENDERING = "swing/src/main/java/info/openrocket/swing/gui/figure3d/rendering"
PACKAGE = "info.openrocket.swing.gui.figure3d.rendering"
SOURCES = ["DefaultMaterialBinder.java", "TransparencyPolicy.java"]

# The probe's instruments in the binder's copy: its GL calls record the values instead (probe.BindRecorder), and the
# unfinished mode's class defaults come from AppearanceFactory's default texture cache, whose loader the probe stubs
# (probe.MaterialPinsProbe.defaultAppearance()). Each: the file, the text, its replacement, how often it occurs.
INSTRUMENTS = [
    ("DefaultMaterialBinder.java",
     "import static org.lwjgl.opengl.GL11.glBindTexture;\n"
     "import static org.lwjgl.opengl.GL11.glGetInteger;\n",
     "", 1),
    ("DefaultMaterialBinder.java", "import static org.lwjgl.opengl.GL13.glActiveTexture;\n", "", 1),
    ("DefaultMaterialBinder.java",
     "import static org.lwjgl.opengl.GL33.glUniform1f;\n"
     "import static org.lwjgl.opengl.GL33.glUniform1i;\n"
     "import static org.lwjgl.opengl.GL33.glUniform3f;\n",
     "import static probe.BindRecorder.glUniform1f;\n"
     "import static probe.BindRecorder.glUniform1i;\n"
     "import static probe.BindRecorder.glUniform3f;\n", 1),
    ("DefaultMaterialBinder.java", "\t\t\t\t\t MainShaderUniforms uniforms,\n",
     "\t\t\t\t\t probe.ProbeUniforms uniforms,\n", 1),
    ("DefaultMaterialBinder.java", "shader.setUniformMatrix4f(", "probe.BindRecorder.setUniformMatrix4f(", 2),
    ("DefaultMaterialBinder.java", "shader.setUniformMatrix3f(", "probe.BindRecorder.setUniformMatrix3f(", 1),
    ("DefaultMaterialBinder.java",
     "\t\tint activeTextureUnit = glGetInteger(GL_ACTIVE_TEXTURE);\n"
     "\t\tint boundTexture = glGetInteger(GL_TEXTURE_BINDING_2D);\n"
     "\t\tfinal Appearance3D[] appearance = new Appearance3D[1];\n"
     "\t\ttry {\n"
     "\t\t\tAppearanceFactory.withDecalTextureCache(decalTextureCache,\n"
     "\t\t\t\t\t() -> appearance[0] = AppearanceFactory.createDefaultFrom(component));\n"
     "\t\t\treturn appearance[0];\n"
     "\t\t} finally {\n"
     "\t\t\tglActiveTexture(activeTextureUnit);\n"
     "\t\t\tglBindTexture(GL_TEXTURE_2D, boundTexture);\n"
     "\t\t}\n",
     "\t\treturn probe.MaterialPinsProbe.defaultAppearance(component);\n", 1),
    ("DefaultMaterialBinder.java",
     "\tprivate static ORColor getFigureSourceColor(RocketComponent component) {\n",
     "\t/** The probe's: forgets the class defaults the x-ray colour cached (a case starts from none). */\n"
     "\tpublic static void clearFigureDefaultColorCache() {\n"
     "\t\tFIGURE_DEFAULT_COLOR_CACHE.clear();\n"
     "\t}\n"
     "\n"
     "\tprivate static ORColor getFigureSourceColor(RocketComponent component) {\n", 1),
]

# Each fix: its id (the bug number), the source with the lines of OpenRocket's code it changes, what Java does, what
# QtRocket does, the rule run 2's material model follows, and the edits (file, text, replacement).
FIXES = [
    {
        "id": "115",
        "source": "DefaultMaterialBinder.java:117-121 (bind), AppearanceFactory.java:231-235 (updateTexture)",
        "java": "Appearance3D keeps two texture modes: REPEAT for a decal whose edge mode is \"Repeat\", STRETCH for "
                "any other (AppearanceFactory.java:231-235), and the binder wraps STRETCH as GL_CLAMP_TO_EDGE: "
                "\"Repeat & Mirror\" (MIRROR) and \"Sticker\" (STICKER) are drawn as \"Clamp Edge Pixels\" (CLAMP). "
                "OpenRocket's earlier renderer (removed in 710b8c896) wrapped them as GL_MIRRORED_REPEAT and "
                "GL_CLAMP_TO_BORDER.",
        "qtrocket": "Each edge mode is drawn as the Appearance tab names it.",
        "rule": "The material keeps the decal's edge mode, and the bound texture's wrap (S and T alike) follows it: "
                "REPEAT -> GL_REPEAT, MIRROR -> GL_MIRRORED_REPEAT, CLAMP -> GL_CLAMP_TO_EDGE, STICKER -> "
                "GL_CLAMP_TO_BORDER with the border colour (0, 0, 0, 0), transparent, so that the paint shows "
                "outside the image (the texture mixes by its alpha, fragment.glsl). The wrap is the bound "
                "material's: the class default's (always REPEAT) in '3D Unfinished', the object's own in '3D "
                "Finished'; '3D Figure' binds no texture.",
        "edits": [
            ("DefaultMaterialBinder.java",
             "\t\t\t\tint wrapMode = (textureMode == Appearance3D.TextureMode.STRETCH) ? GL_CLAMP_TO_EDGE : GL_REPEAT;\n",
             "\t\t\t\tint wrapMode = (textureMode == Appearance3D.TextureMode.STRETCH) ? GL_CLAMP_TO_EDGE : GL_REPEAT;\n"
             "\t\t\t\tif (probe.MaterialFixes.on(\"115\")) {\n"
             "\t\t\t\t\t// QtRocket's fix of OpenRocket bug 115: every edge mode has its own wrap.\n"
             "\t\t\t\t\twrapMode = probe.MaterialFixes.wrapOf(probe.MaterialPinsProbe.edgeModeOf(\n"
             "\t\t\t\t\t\t\tunfinishedMode ? unfinishedAppearance : appearance));\n"
             "\t\t\t\t}\n"),
            ("DefaultMaterialBinder.java",
             "\t\t\t\t\t\tGL_LINEAR_MIPMAP_LINEAR, GL_NEAREST);\n",
             "\t\t\t\t\t\tGL_LINEAR_MIPMAP_LINEAR, GL_NEAREST);\n"
             "\t\t\t\tif (probe.MaterialFixes.on(\"115\") && wrapMode == probe.MaterialFixes.GL_CLAMP_TO_BORDER) {\n"
             "\t\t\t\t\t// A sticker: a transparent border, the paint shows outside the image.\n"
             "\t\t\t\t\tprobe.BindRecorder.textureBorderColor(0.0f, 0.0f, 0.0f, 0.0f);\n"
             "\t\t\t\t}\n"),
        ],
    },
    {
        "id": "116",
        "source": "DefaultMaterialBinder.java:55-62 and :104-105 (bind), TransparencyPolicy.java:27-29 "
                  "(isTransparent), GeometryPass.java:114-117 and :203 (RocketMeshBuilder.java:163-167 groups a "
                  "motor's object under its mount)",
        "java": "A motor's scene object belongs to its mount (getRocketComponent(), for selection) and draws the "
                "motor's own appearance (no appearance source), but the mode rules read the mount: in '3D "
                "Unfinished' the motor is drawn with the mount class's default appearance (an Estes motor in an "
                "inner tube as spiral-wound tube, its texture lost) and, in a body tube, at the body tube's opacity "
                "0.2; in '3D Figure' a motor in a body tube or a transition is drawn at the x-ray opacity 0.1 with "
                "the x-ray flag.",
        "qtrocket": "A motor keeps its own material and opacity in '3D Unfinished' and '3D Figure'.",
        "rule": "Every mode rule that reads the object's component (TransparencyPolicy's effective opacity, "
                "isTransparent, mayProduceOpaqueTextureFragments and isTransparentBodyComponent; the binder's x-ray "
                "flag and unfinished material) reads the component whose appearance the object draws, which a "
                "motor has none of: a motor is never x-ray transparent or a transparent body shell, its effective "
                "opacity is its own material's in every mode (1), and in '3D Unfinished' its material is its own "
                "(the motor's default appearance with shine 0: colour, specular (shine, shine, shine), style, "
                "shine, texture, transform and wrap). Its '3D Figure' colour stays its mount's figure colour, as in "
                "OpenRocket (decided here: '3D Figure' draws each object in the figure colour of the component it "
                "belongs to, and a motor belongs to its mount; a motor has no figure colour of its own).",
        "edits": [
            ("DefaultMaterialBinder.java",
             "\t\t\t\tTransparencyPolicy.isFigureTransparentComponent(obj.getRocketComponent());\n",
             "\t\t\t\tTransparencyPolicy.isFigureTransparentComponent(policyComponent(obj));\n"),
            ("DefaultMaterialBinder.java",
             "\t\tAppearance3D unfinishedAppearance = unfinishedMode && obj.getRocketComponent() != null\n"
             "\t\t\t\t? unfinishedAppearanceCache.computeIfAbsent(\n",
             "\t\t// QtRocket's fix of OpenRocket bug 116: a motor (no appearance source) keeps its own material.\n"
             "\t\tAppearance3D unfinishedAppearance = unfinishedMode && probe.MaterialFixes.on(\"116\")\n"
             "\t\t\t\t&& obj.getRocketComponent() != null && obj.getAppearanceSourceComponent() == null\n"
             "\t\t\t\t? appearance\n"
             "\t\t\t\t: unfinishedMode && obj.getRocketComponent() != null\n"
             "\t\t\t\t? unfinishedAppearanceCache.computeIfAbsent(\n"),
            ("DefaultMaterialBinder.java",
             "\t\t\t\tTransparencyPolicy.getEffectiveOpacity(obj.getRocketComponent(), appearance, config));\n",
             "\t\t\t\tTransparencyPolicy.getEffectiveOpacity(policyComponent(obj), appearance, config));\n"),
            ("DefaultMaterialBinder.java",
             "\tprivate static Vector3f getFigureXrayBaseColor(ORColor figureColor) {\n",
             "\t/**\n"
             "\t * The component the transparency rules read: the object's (OpenRocket's), or with QtRocket's fix of\n"
             "\t * OpenRocket bug 116 the one whose appearance it draws (null for a motor).\n"
             "\t */\n"
             "\tpublic static RocketComponent policyComponent(SceneObject obj) {\n"
             "\t\treturn probe.MaterialFixes.on(\"116\") ? obj.getAppearanceSourceComponent() : obj.getRocketComponent();\n"
             "\t}\n"
             "\n"
             "\tprivate static Vector3f getFigureXrayBaseColor(ORColor figureColor) {\n"),
            ("TransparencyPolicy.java",
             "\t\treturn getEffectiveOpacity(object.getRocketComponent(), object.getAppearance(), config) < 1.0f;\n",
             "\t\t// QtRocket's fix of OpenRocket bug 116: a motor's own opacity, not its mount's rules.\n"
             "\t\treturn getEffectiveOpacity(DefaultMaterialBinder.policyComponent(object), object.getAppearance(), "
             "config) < 1.0f;\n"),
        ],
    },
    {
        "id": "117",
        "source": "DefaultMaterialBinder.java:39 and :132-141 (getFigureSourceColor)",
        "java": "'3D Figure' draws a component without a colour of its own in its class's default colour, which it "
                "keeps in a static map for the rest of the process: after 'Save as default style' (which stores the "
                "component's colour as its class's default and clears the component's, AppearancePanel.java:"
                "370-383) or 'Reset all preferences', the 2D figure shows the new default and '3D Figure' the old "
                "one until OpenRocket restarts.",
        "qtrocket": "'3D Figure' always draws the current default colour.",
        "rule": "No cache: the class's default colour is read from the preferences (getDefaultColor() of the "
                "component's class) each time the object is bound.",
        "edits": [
            ("DefaultMaterialBinder.java",
             "\t\t\tfigureColor = FIGURE_DEFAULT_COLOR_CACHE.computeIfAbsent(componentClass,\n"
             "\t\t\t\t\tkey -> ((SwingPreferences) Application.getPreferences()).getDefaultColor(key));\n",
             "\t\t\t// QtRocket's fix of OpenRocket bug 117: the default colour as the preferences hold it now.\n"
             "\t\t\tfigureColor = probe.MaterialFixes.on(\"117\")\n"
             "\t\t\t\t\t? ((SwingPreferences) Application.getPreferences()).getDefaultColor(componentClass)\n"
             "\t\t\t\t\t: FIGURE_DEFAULT_COLOR_CACHE.computeIfAbsent(componentClass,\n"
             "\t\t\t\t\tkey -> ((SwingPreferences) Application.getPreferences()).getDefaultColor(key));\n"),
        ],
    },
]

# The relocation of the copies into the probe's package (applied first).
RELOCATIONS = [
    ("package %s;" % PACKAGE, "package probe.fixedmaterials;\n\nimport %s.*;" % PACKAGE),
]


def fail(message):
    raise SystemExit("fixes.py: " + message)


def fix_ids():
    """The fixes' ids, in FIXES' order."""
    return [fix["id"] for fix in FIXES]


def apply_edit(texts, name, old, new, count, what):
    if name not in texts:
        fail("%s edits %s, which is not copied" % (what, name))
    found = texts[name].count(old)
    if found != count:
        fail("%s: the text it replaces occurs %d times in %s, not %d: %r" % (what, found, name, count, old))
    texts[name] = texts[name].replace(old, new)


def prepare(openrocket, out):
    """Copies OpenRocket's sources into @p out, relocated, instrumented and edited (see the module comment)."""
    texts = {}
    for name in SOURCES:
        text = (openrocket / RENDERING / name).read_text(encoding="utf-8")
        for old, new in RELOCATIONS:
            text = text.replace(old, new)
        texts[name] = text
    for name, old, new, count in INSTRUMENTS:
        apply_edit(texts, name, old, new, count, "an instrument")
    for fix in FIXES:
        for name, old, new in fix["edits"]:
            apply_edit(texts, name, old, new, 1, "fix " + fix["id"])
    out.mkdir(parents=True, exist_ok=True)
    for name, text in texts.items():
        (out / name).write_text(text, encoding="utf-8", newline="\n")
    (out / "fixes.txt").write_text("".join(i + "\n" for i in fix_ids()), encoding="utf-8", newline="\n")


def main():
    if len(sys.argv) != 3:
        fail("usage: fixes.py OPENROCKET_DIR OUT_DIR")
    prepare(pathlib.Path(sys.argv[1]).resolve(), pathlib.Path(sys.argv[2]).resolve())


if __name__ == "__main__":
    main()
