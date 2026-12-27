#!/usr/bin/env python3
"""QtRocket's fixes of the defects of OpenRocket's RockSim export that change the exported text, as edits of
OpenRocket's own sources (the family rocksim-export; README.md, "The family rocksim-export").

The family pins what QtRocket exports: OpenRocket's RockSim file (core file/rocksim/export, 30 sources), but where
QtRocket fixes one of the export's defects. A fix is an exact edit of a copy of OpenRocket's source at the goldens'
commit (EDITS below: the text the edit replaces, which must occur exactly once in the file at the time the edit is
made, and its replacement), behind a switch, RockSimExportFixes.on("<id>"), so that the generator can make
OpenRocket's own text (every switch off, which it compares with RockSimSaver.marshalToRockSim() itself), each fix
left out alone and QtRocket's (every switch on) in one run. The edit is the rule.

The other defects of the export that QtRocket fixes change no exported text (a save warning for what the format
cannot hold: rail buttons, a launch lug's instances, an override that covers subcomponents, the engines' filing, the
motors left out, numbers that are no numbers, the components inside a mass component, a mass override of the rocket
itself, a stage's override that does not cover its subcomponents: bugs 210, 215, 216, 218-220 and 255-257): they have
no switch here.

Run as a script, it copies the 30 sources of core/src/main/java/info/openrocket/core/file/rocksim/export into OUT_DIR
under their own names, changes only their package line (to interchange.rocksimexport, so that they compile against
OpenRocket's classes beside the originals), applies the edits, and writes OUT_DIR/fixes.txt: one line per fix, in
FIXES' order, its id, its bug, its title, where OpenRocket does it, what Java does and what QtRocket does, separated
by tabs.

usage: fixes.py OPENROCKET_DIR OUT_DIR
"""
import pathlib
import sys

EXPORT = "core/src/main/java/info/openrocket/core/file/rocksim/export"
ORIGINAL_PACKAGE = "package info.openrocket.core.file.rocksim.export;\n"
COPY_PACKAGE = "package interchange.rocksimexport;\n"
SOURCE_COUNT = 30

ON = 'RockSimExportFixes.on("{}")'

# Each fix: its id (the switch), the number of the OpenRocket bug it fixes, the bug's title, where OpenRocket makes
# it, what Java does and what QtRocket does. The edits of the copies follow (EDITS: file, old text, new text).
FIXES = [
    {
        "id": "stage-cg",
        "bug": "183",
        "title": "The computed CG is written as Stage3CG, which the import takes as a stage override",
        "source": "RockSimSaver.java:129-140 (toRocketDesignDTO) with StageDTO.java:59-90",
        "java": "The CG of the whole structure (MassCalculator.calculateStructure() of the empty configuration) is "
                "written as Stage3CG (one stage, or more than three), Stage32CG (two) or Stage321CG (three); the "
                "import reads a Stage3CG above zero as a CG override of the stage that covers its subcomponents.",
        "qtrocket": "The computed CG goes to none of Stage3CG, Stage32CG and Stage321CG (it is not computed): "
                    "Stage3CG, Stage2CGAlone and Stage1CGAlone come only from a stage's own CG override "
                    "(StageDTO), else 0.0.",
    },
    {
        "id": "stage-count",
        "bug": "213",
        "title": "A design of more than three stages is exported with its real StageCount but three stages",
        "source": "RockSimSaver.java:143 (toRocketDesignDTO)",
        "java": "StageCount is the number of the rocket's axial stages, of which only the first three are exported: "
                "a design of four stages says 4 and holds three.",
        "qtrocket": "StageCount is min(count, 3).",
    },
    {
        "id": "mass-object-location-mode",
        "bug": "211",
        "title": "A mass object is exported without its LocationMode",
        "source": "MassObjectDTO.java:33-41 with BasePartDTO.java:136-188",
        "java": "A mass component or shock cord is written with LocationMode 0 whatever its axial method, while "
                "its Xb follows that method (negated from the bottom, as it is for an absolute one): one placed "
                "from the bottom or absolutely, and every one in a tube coupler, comes back elsewhere.",
        "qtrocket": "LocationMode is RockSimLocationMode.toCode() of the axial method, as for the other kinds.",
    },
    {
        "id": "shock-cord",
        "bug": "212",
        "title": "A shock cord is exported as a plain mass object",
        "source": "MassObjectDTO.java:18 and :33-41",
        "java": "A shock cord is written as a plain mass object: TypeCode 0, Len its packed length, no material, "
                "Density 0.0 and DensityType 0; it comes back a mass component.",
        "qtrocket": "A ShockCord gets TypeCode 1, Len the cord length in mm, Material the cord material's name "
                    "without the prefix 'RS: ', Density its density times ROCKSIM_TO_OPENROCKET_LINE_DENSITY and "
                    "DensityType 2 (a line).",
    },
    {
        "id": "streamer-length",
        "bug": "217",
        "title": "A streamer's Len is its packed length, not its strip's",
        "source": "StreamerDTO.java:45-52 with BasePartDTO.java:128-130",
        "java": "A streamer's Len is its packed length (RocketComponent.getLength()), which the import reads as "
                "the strip's length: the strip, its area, mass and drag are lost.",
        "qtrocket": "Len is the strip length in mm.",
    },
    {
        "id": "forbidden-characters",
        "bug": "214",
        "title": "A character XML 1.0 forbids in a name makes an export no reader opens",
        "source": "RockSimSaver.java:48-64 (marshalToRockSim: JAXB's default escaping)",
        "java": "JAXB writes a character XML 1.0 forbids in a document (one below U+0020 other than tab, line "
                "feed and carriage return, U+FFFE, U+FFFF) as it is: no XML reader opens the file.",
        "qtrocket": "Those characters are removed (here from the marshalled text, where JAXB wrote them raw; "
                    "QtRocket's writer drops them from each text and counts them for a save warning).",
    },
    {
        "id": "cluster-radial-place",
        "bug": "258",
        "title": "A cluster in a pod or a booster is exported with the pod's distance from the axis counted twice",
        "source": "InnerBodyTubeDTO.java:123-140 (handleCluster)",
        "java": "Each tube of a cluster gets its RadialLoc and RadialAngle from getComponentLocations(), its place in "
                "the rocket's frame, while the file's reader takes them from the axis of the part that holds the "
                "tube: in a pod, a booster or an inner tube off its parent's axis that part's distance is counted "
                "twice.",
        "qtrocket": "The places are getInstanceOffsets(), from the axis of the part that holds the cluster, as a "
                    "single inner tube's getRadialPosition() and getRadialDirection() are.",
    },
    {
        "id": "cluster-coupler-place",
        "bug": "259",
        "title": "The parts in a tube coupler of a clustered tube are exported at a wrong place along the rocket",
        "source": "TubeCouplerDTO.java:67-68 with InnerBodyTubeDTO.java:123-140 (handleCluster)",
        "java": "Each tube of a cluster is exported from a copy that is in no tree, and there "
                "setAxialMethod(AxialMethod.ABSOLUTE) of a tube coupler's child measures its place from the front of "
                "that copy, which the file says is from the tip of the nose: the child comes back too far forward by "
                "the clustered tube's distance from the tip.",
        "qtrocket": "The children of every tube coupler below the cluster are placed absolutely before the cluster is "
                    "split, while it is in the rocket; the copies keep those places.",
    },
    {
        "id": "launch-lug-angle",
        "bug": "260",
        "title": "A launch lug whose angle and its pod's exceed half a turn is exported at half a turn",
        "source": "PodSetDTO.java:129-141 (addAngleOffsetToChildren) with LaunchLug.java:106-118",
        "java": "The pod's angle is added to a launch lug's with setAngleOffset(), which clamps the sum to [-pi, pi]: "
                "a sum beyond half a turn, as of the default lug (at pi) on every pod with an angle above 0, is "
                "written as pi or -pi.",
        "qtrocket": "The sum is reduced to the same angle within half a turn (MathUtil.reducePi()), as fin sets and "
                    "tube fin sets reduce theirs; a sum that is half a turn but for rounding keeps its sign.",
    },
]

SAVER_EDITS = [
    # forbidden-characters: the marshalled text without the characters XML 1.0 forbids.
    ("RockSimSaver.java",
     "\t\t\tmarshaller.marshal(toRockSimDocumentDTO(doc), sw);\n"
     "\t\t\treturn sw.toString();\n",
     "\t\t\tmarshaller.marshal(toRockSimDocumentDTO(doc), sw);\n"
     "\t\t\t// QtRocket's fix (forbidden-characters): RockSimExportFixes.marshalled() removes the characters XML\n"
     "\t\t\t// 1.0 forbids when the switch is on.\n"
     "\t\t\treturn RockSimExportFixes.marshalled(sw.toString());\n"),
    # stage-cg: the computed CG is neither computed nor written.
    ("RockSimSaver.java",
     "\t\tfinal FlightConfiguration configuration = rocket.getEmptyConfiguration();\n"
     "\t\tfinal RigidBody spentData = MassCalculator.calculateStructure(configuration);\n"
     "\t\tfinal double cg = spentData.cm.getX() * RockSimCommonConstants.ROCKSIM_TO_OPENROCKET_LENGTH;\n"
     "\n"
     "\t\tint stageCount = axialStages.size();\n"
     "\t\tif (stageCount == 3) {\n"
     "\t\t\tresult.setStage321CG(cg);\n"
     "\t\t} else if (stageCount == 2) {\n"
     "\t\t\tresult.setStage32CG(cg);\n"
     "\t\t} else {\n"
     "\t\t\tresult.setStage3CG(cg);\n"
     "\t\t}\n",
     "\t\tint stageCount = axialStages.size();\n"
     "\t\t// QtRocket's fix of OpenRocket bug 183 (stage-cg): the computed CG goes to none of the stage CG fields,\n"
     "\t\t// which StageDTO fills from a stage's own CG override alone.\n"
     "\t\tif (!" + ON.format("stage-cg") + ") {\n"
     "\t\t\tfinal FlightConfiguration configuration = rocket.getEmptyConfiguration();\n"
     "\t\t\tfinal RigidBody spentData = MassCalculator.calculateStructure(configuration);\n"
     "\t\t\tfinal double cg = spentData.cm.getX() * RockSimCommonConstants.ROCKSIM_TO_OPENROCKET_LENGTH;\n"
     "\n"
     "\t\t\tif (stageCount == 3) {\n"
     "\t\t\t\tresult.setStage321CG(cg);\n"
     "\t\t\t} else if (stageCount == 2) {\n"
     "\t\t\t\tresult.setStage32CG(cg);\n"
     "\t\t\t} else {\n"
     "\t\t\t\tresult.setStage3CG(cg);\n"
     "\t\t\t}\n"
     "\t\t}\n"),
    # stage-count: no more stages than the file holds.
    ("RockSimSaver.java",
     "\t\tresult.setStageCount(stageCount);\n",
     "\t\t// QtRocket's fix (stage-count): the count of the stages the file holds, three at most.\n"
     "\t\tresult.setStageCount(" + ON.format("stage-count") + " ? Math.min(stageCount, 3) : stageCount);\n"),
]

MASS_OBJECT_EDITS = [
    # shock-cord: the type code can be 1.
    ("MassObjectDTO.java",
     "    private final int typeCode = 0;\n",
     "    private int typeCode = 0;\n"),
    # mass-object-location-mode and shock-cord.
    ("MassObjectDTO.java",
     "        setKnownCG(getXb());\n"
     "        setUseKnownCG(1);\n"
     "    }\n",
     "        setKnownCG(getXb());\n"
     "        setUseKnownCG(1);\n"
     "        if (" + ON.format("mass-object-location-mode") + ") {\n"
     "            // QtRocket's fix (mass-object-location-mode): the mode Xb was computed for.\n"
     "            setLocationMode(info.openrocket.core.file.rocksim.RockSimLocationMode.toCode(mo.getAxialMethod()));\n"
     "        }\n"
     "        if (" + ON.format("shock-cord") + " && mo instanceof info.openrocket.core.rocketcomponent.ShockCord) {\n"
     "            // QtRocket's fix (shock-cord): RockSim's shock cord, with the cord's length and line material.\n"
     "            info.openrocket.core.rocketcomponent.ShockCord cord =\n"
     "                    (info.openrocket.core.rocketcomponent.ShockCord) mo;\n"
     "            typeCode = 1;\n"
     "            setLen(cord.getCordLength() * RockSimCommonConstants.ROCKSIM_TO_OPENROCKET_LENGTH);\n"
     "            String cordMaterial = cord.getMaterial().getName();\n"
     "            String prefix = info.openrocket.core.file.rocksim.importt.BaseHandler.ROCKSIM_MATERIAL_PREFIX;\n"
     "            if (cordMaterial.startsWith(prefix)) {\n"
     "                cordMaterial = cordMaterial.substring(prefix.length());\n"
     "            }\n"
     "            setMaterial(cordMaterial);\n"
     "            setDensity(cord.getMaterial().getDensity() * RockSimCommonConstants.ROCKSIM_TO_OPENROCKET_LINE_DENSITY);\n"
     "            setDensityType(info.openrocket.core.file.rocksim.RockSimDensityType.toCode(\n"
     "                    info.openrocket.core.material.Material.Type.LINE));\n"
     "        }\n"
     "    }\n"),
]

STREAMER_EDITS = [
    # streamer-length: the strip, not the packed streamer.
    ("StreamerDTO.java",
     "        setWidth(theORStreamer.getStripWidth() * RockSimCommonConstants.ROCKSIM_TO_OPENROCKET_LENGTH);\n",
     "        if (" + ON.format("streamer-length") + ") {\n"
     "            // QtRocket's fix (streamer-length): Len is the strip's length, as the import reads it.\n"
     "            setLen(theORStreamer.getStripLength() * RockSimCommonConstants.ROCKSIM_TO_OPENROCKET_LENGTH);\n"
     "        }\n"
     "        setWidth(theORStreamer.getStripWidth() * RockSimCommonConstants.ROCKSIM_TO_OPENROCKET_LENGTH);\n"),
]

CLUSTER_EDITS = [
    # cluster-radial-place and cluster-coupler-place: the places of the tubes and of what their couplers hold.
    ("InnerBodyTubeDTO.java",
     "\t\tCoordinateIF[] coords = it.getComponentLocations();\n",
     "\t\t// QtRocket's fix of OpenRocket bug 258 (cluster-radial-place): the places from the axis of the part that\n"
     "\t\t// holds the cluster, which the copies' radial position and direction are.\n"
     "\t\tCoordinateIF[] coords = " + ON.format("cluster-radial-place") + "\n"
     "\t\t\t\t? it.getInstanceOffsets() : it.getComponentLocations();\n"
     "\t\tif (" + ON.format("cluster-coupler-place") + ") {\n"
     "\t\t\tplaceCouplerChildrenAbsolutely(it);\n"
     "\t\t}\n"),
    ("InnerBodyTubeDTO.java",
     "\t@Override\n"
     "\tpublic void addAttachedPart(BasePartDTO part) {\n",
     "\t/**\n"
     "\t * QtRocket's fix of OpenRocket bug 259 (cluster-coupler-place): places what the tube couplers below the\n"
     "\t * component hold absolutely, as TubeCouplerDTO does, while the component is still in the rocket.\n"
     "\t */\n"
     "\tprivate static void placeCouplerChildrenAbsolutely(RocketComponent component) {\n"
     "\t\tfor (RocketComponent child : component.getChildren()) {\n"
     "\t\t\tif (component instanceof TubeCoupler) {\n"
     "\t\t\t\tchild.setAxialMethod(info.openrocket.core.rocketcomponent.position.AxialMethod.ABSOLUTE);\n"
     "\t\t\t}\n"
     "\t\t\tplaceCouplerChildrenAbsolutely(child);\n"
     "\t\t}\n"
     "\t}\n"
     "\n"
     "\t@Override\n"
     "\tpublic void addAttachedPart(BasePartDTO part) {\n"),
]

POD_EDITS = [
    # launch-lug-angle: a launch lug clamps what it is given.
    ("PodSetDTO.java",
     "                anglePositionable.setAngleOffset(anglePositionable.getAngleOffset() + angleOffset);\n",
     "                double childAngle = anglePositionable.getAngleOffset() + angleOffset;\n"
     "                if (" + ON.format("launch-lug-angle") + "\n"
     "                        && child instanceof info.openrocket.core.rocketcomponent.LaunchLug\n"
     "                        && !info.openrocket.core.util.MathUtil.equals(Math.abs(childAngle), Math.PI)) {\n"
     "                    // QtRocket's fix of OpenRocket bug 260 (launch-lug-angle): the same angle within half a\n"
     "                    // turn, which the lug does not clamp. A sum that is half a turn but for rounding is left\n"
     "                    // to the lug's clamp, which keeps its sign.\n"
     "                    childAngle = info.openrocket.core.util.MathUtil.reducePi(childAngle);\n"
     "                }\n"
     "                anglePositionable.setAngleOffset(childAngle);\n"),
]

EDITS = SAVER_EDITS + MASS_OBJECT_EDITS + STREAMER_EDITS + CLUSTER_EDITS + POD_EDITS


def copy_sources(openrocket):
    """The sources of OpenRocket's export package with the copies' package line: {file name: text}."""
    texts = {}
    for path in sorted((openrocket / EXPORT).glob("*.java")):
        text = path.read_text(encoding="utf-8")
        if "\r" in text:
            sys.exit(f"error: {path.name} has CR line ends")
        if text.count(ORIGINAL_PACKAGE) != 1 or not text.startswith(ORIGINAL_PACKAGE):
            sys.exit(f"error: {path.name} does not begin with its package line")
        if "info.openrocket.core.file.rocksim.export" in text[len(ORIGINAL_PACKAGE):]:
            sys.exit(f"error: {path.name} names its own package beyond the package line")
        texts[path.name] = COPY_PACKAGE + text[len(ORIGINAL_PACKAGE):]
    if len(texts) != SOURCE_COUNT:
        sys.exit(f"error: {len(texts)} sources in {EXPORT}, not {SOURCE_COUNT}")
    return texts


def apply_edits(texts):
    for file_name, old, new in EDITS:
        text = texts[file_name]
        count = text.count(old)
        if count != 1:
            sys.exit(f"error: {file_name}: the text an edit replaces occurs {count} times:\n{old}")
        texts[file_name] = text.replace(old, new)


def main():
    if len(sys.argv) != 3:
        sys.exit("usage: fixes.py OPENROCKET_DIR OUT_DIR")
    openrocket = pathlib.Path(sys.argv[1])
    out = pathlib.Path(sys.argv[2])
    out.mkdir(parents=True, exist_ok=True)
    texts = copy_sources(openrocket)
    apply_edits(texts)
    for file_name, text in texts.items():
        (out / file_name).write_text(text, encoding="utf-8", newline="\n")
    lines = []
    for fix in FIXES:
        fields = [fix["id"], fix["bug"], fix["title"], fix["source"], fix["java"], fix["qtrocket"]]
        for field in fields:
            if "\t" in field or "\n" in field:
                sys.exit(f"error: fix {fix['id']}: a tab or a line end in its texts")
        lines.append("\t".join(fields))
    (out / "fixes.txt").write_text("\n".join(lines) + "\n", encoding="utf-8", newline="\n")


if __name__ == "__main__":
    main()
