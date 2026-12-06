#!/usr/bin/env python3
"""QtRocket's fixes of OpenRocket's 3D geometry, as edits of OpenRocket's own sources (the gui-pins family
figure3d-meshes; README.md, "figure3d-meshes").

The family pins what QtRocket's 3D view draws: OpenRocket's meshes, but where QtRocket fixes one of OpenRocket's
bugs 104-114 (plan section 13.4) or follows decision O-M6-13 (the fin root segments in ascending order). Each fix is
an exact edit of one of OpenRocket's swing sources at the goldens' commit (FIXES below: the text the edit replaces,
which must occur exactly once in the file, and its replacement), behind a switch, probe.MeshFixes.on(<id>), so that
the probe can build Java's meshes, QtRocket's (every switch on) and each fix alone (one switch on), and the generator
can tell which fix changed which value. The edit is the rule: run 2's generators make the "on" branch.

Run as a script, it copies OpenRocket's RocketMeshBuilder and every generator of figure3d/geometry/basic and
figure3d/geometry/components into OUT_DIR (flat), moves them into the packages probe.fixed, probe.fixed.basic and
probe.fixed.components (their references to each other follow; Mesh, Vertex, IntList and RocketSceneSnapshot stay
OpenRocket's), applies the edits, and writes OUT_DIR/fixes.txt, the switches' ids, one per line, in FIXES' order.

usage: fixes.py OPENROCKET_DIR OUT_DIR
"""
import pathlib
import sys

GEOMETRY = "swing/src/main/java/info/openrocket/swing/gui/figure3d/geometry"
PACKAGE = "info.openrocket.swing.gui.figure3d.geometry"

# Each fix: its id (a bug number, or the decision), the source file (relative to GEOMETRY) with the line of
# OpenRocket's code it changes, what Java does, what QtRocket does, the rule run 2 follows, and the edits.
FIXES = [
    {
        "id": "104",
        "source": "RocketMeshBuilder.java:462 (computeComponentModelMatrix)",
        "java": "A tube fin set's tube is drawn with its axis at the body radius (TubeFinSet.getInstanceOffsets(), "
                "core TubeFinSet.java:498-514), half inside the body tube; the 2D figure puts the axis at the body "
                "radius plus the tube's outer radius (TubeFinSetShapes.java:40).",
        "qtrocket": "The tube is drawn where the 2D figure draws it, touching the body.",
        "rule": "The model matrix of every instance of a TubeFinSet is post-multiplied by a translation of "
                "(0, (float) getOuterRadius(), 0) in mesh space (JOML's Matrix4f.translate(x, y, z), after the "
                "scale to world units): computeComponentModelMatrix() returns T(position) * Rx(-ax) * Ry(-ay) * "
                "Rz(-az) * S(20) * T(0, outerRadius, 0).",
        "edits": [
            ("RocketMeshBuilder.java",
             "import info.openrocket.core.rocketcomponent.Transition;\n",
             "import info.openrocket.core.rocketcomponent.Transition;\n"
             "import info.openrocket.core.rocketcomponent.TubeFinSet;\n"),
            ("RocketMeshBuilder.java",
             "\t\treturn new Matrix4f()\n"
             "\t\t\t\t.translate(positionInEngineCS)\n"
             "\t\t\t\t.mul(rotationMatrix)\n"
             "\t\t\t\t.scale(worldScale);\n",
             "\t\tMatrix4f modelMatrix = new Matrix4f()\n"
             "\t\t\t\t.translate(positionInEngineCS)\n"
             "\t\t\t\t.mul(rotationMatrix)\n"
             "\t\t\t\t.scale(worldScale);\n"
             "\t\tif (probe.MeshFixes.on(\"104\") && component instanceof TubeFinSet tubeFins) {\n"
             "\t\t\t// QtRocket's fix of OpenRocket bug 104: the tube touches the body, as in the 2D figure.\n"
             "\t\t\tmodelMatrix.translate(0, (float) tubeFins.getOuterRadius(), 0);\n"
             "\t\t}\n"
             "\t\treturn modelMatrix;\n"),
        ],
    },
    {
        "id": "105",
        "source": "FinSetGenerator.java:1036 (triangulateWithJTS)",
        "java": "A fin set whose outline has no area (a trapezoidal fin set of height 0, which the Height spinner "
                "allows: TrapezoidFinSetConfig.java:110) makes JTS throw IllegalStateException \"Unable to find a "
                "convex corner\"; RocketMeshBuilder.java:263-266 turns it into a BugException, and the whole 3D "
                "view fails with a bug report.",
        "qtrocket": "The fin set's faces get no triangles; everything else of the fin set (its edge bands, its "
                    "root and their connections) and every other component is drawn: a thin strip along the body, "
                    "where the 2D figure draws the degenerate outline as a line.",
        "rule": "Where the ear clipper finds no strictly convex corner in the welded outline (every corner "
                "collinear: an outline of zero area), the face triangulation returns no triangles instead of "
                "failing; the rest of FinSetGenerator.createShapeMesh() runs as for any other outline.",
        "edits": [
            ("FinSetGenerator.java",
             "\t\tList<Tri> triangles = new ConstrainedDelaunayTriangulator(polygon).getTriangles();\n",
             "\t\tList<Tri> triangles;\n"
             "\t\ttry {\n"
             "\t\t\ttriangles = new ConstrainedDelaunayTriangulator(polygon).getTriangles();\n"
             "\t\t} catch (IllegalStateException e) {\n"
             "\t\t\tif (!probe.MeshFixes.on(\"105\")) {\n"
             "\t\t\t\tthrow e;\n"
             "\t\t\t}\n"
             "\t\t\t// QtRocket's fix of OpenRocket bug 105: an outline without a convex corner has no face.\n"
             "\t\t\ttriangles = List.of();\n"
             "\t\t}\n"),
        ],
    },
    {
        "id": "106",
        "source": "MassObjectGenerator.java:57",
        "java": "A mass object's radial offset is baked into its mesh as (r cos d, r sin d) in mesh space, whose z is "
                "OpenRocket's z negated: an off-axis mass component, parachute, streamer or shock cord is drawn "
                "mirrored to (r cos d, -r sin d), where MassObject.java:192-193 and the 2D figure put it at "
                "(r cos d, r sin d).",
        "qtrocket": "The mass object is drawn on the side its radial direction says.",
        "rule": "zOffset = -(float) (getRadialPosition() * Math.sin(getRadialDirection())); yOffset unchanged.",
        "edits": [
            ("MassObjectGenerator.java",
             "\t\tfloat zOffset = (float) (massObject.getRadialPosition() * Math.sin(massObject.getRadialDirection()));\n",
             "\t\t// QtRocket's fix of OpenRocket bug 106: mesh space is OpenRocket's frame with z negated.\n"
             "\t\tfloat zOffset = probe.MeshFixes.on(\"106\")\n"
             "\t\t\t\t? -(float) (massObject.getRadialPosition() * Math.sin(massObject.getRadialDirection()))\n"
             "\t\t\t\t: (float) (massObject.getRadialPosition() * Math.sin(massObject.getRadialDirection()));\n"),
        ],
    },
    {
        "id": "107",
        "source": "RocketMeshBuilder.java:285 (collectComponent)",
        "java": "A motor is drawn in a mount whose \"This component is a motor mount\" box is unticked: "
                "collectComponent() takes getMotorConfig(fcid).getMotor() of every MotorMount without asking "
                "isMotorMount() (setMotorMount(false) keeps the configurations); the 2D figure draws "
                "getActiveMotors(), which does ask (FlightConfiguration.updateMotors()), and the simulation flies none.",
        "qtrocket": "Only a mount that is a motor mount shows its motor.",
        "rule": "The motor mesh (and with it every MotorInstance of the mount) is made only when "
                "((MotorMount) component).isMotorMount() is true.",
        "edits": [
            ("RocketMeshBuilder.java",
             "\t\tif (isMotorMount) {\n"
             "\t\t\tMotorConfiguration motorConfig = ((MotorMount) component).getMotorConfig(fcid);\n",
             "\t\t// QtRocket's fix of OpenRocket bug 107: no motor in a mount that is not a motor mount.\n"
             "\t\tif (isMotorMount && (!probe.MeshFixes.on(\"107\") || ((MotorMount) component).isMotorMount())) {\n"
             "\t\t\tMotorConfiguration motorConfig = ((MotorMount) component).getMotorConfig(fcid);\n"),
        ],
    },
    {
        "id": "108",
        "source": "RocketMeshBuilder.java:462 (computeComponentModelMatrix)",
        "java": "Canted fins are drawn without their cant: the model matrix carries the instance's rotation only "
                "(nothing in figure3d reads getCantAngle()); FinSet.getInstanceOffsets() moves the fin's origin as "
                "the cant about the mid-chord moves it (FinSet.java:1700-1721), and the 2D figure composes the "
                "instance's transformation with getCantRotation() (FinSetShapes.java:38-40).",
        "qtrocket": "Canted fins are drawn turned by their cant about their mid-chord, as in the 2D figure.",
        "rule": "The model matrix of every instance of a FinSet is post-multiplied by JOML's rotateY(-(float) "
                "getCantAngle()) (a rotation about OpenRocket's y by the cant is one about mesh y by minus the "
                "cant, since mesh space negates z), after 104's translation (which no fin set has).",
        "edits": [
            ("RocketMeshBuilder.java",
             "\t\treturn modelMatrix;\n\t}\n\n\tprivate static Mesh createComponentMesh(",
             "\t\tif (probe.MeshFixes.on(\"108\") && component instanceof FinSet fins) {\n"
             "\t\t\t// QtRocket's fix of OpenRocket bug 108: the fin turned by its cant, as in the 2D figure.\n"
             "\t\t\tmodelMatrix.rotateY(-(float) fins.getCantAngle());\n"
             "\t\t}\n"
             "\t\treturn modelMatrix;\n\t}\n\n\tprivate static Mesh createComponentMesh("),
        ],
    },
    {
        "id": "109",
        "source": "TubeGenerator.java:390, 397 (createFromProfile)",
        "java": "The wall normals of every profile (nose cones and transitions; the straight tubes have no slope) "
                "carry the profile's slope with the wrong sign: outside normalize(+slope, cos, sin), inside "
                "normalize(-slope, -cos, -sin), where the outward normal of r(x) is (-dr/dx, cos, sin); a nose "
                "cone is lit as if mirrored front to back (528 flipped triangles on \"Clustered motors\"' nose).",
        "qtrocket": "The wall normals are the surface's own.",
        "rule": "In createFromProfile()'s second pass, the outside normal is normalize(-avgOuterSlope, cos, sin) "
                "and the inside normal normalize(avgInnerSlope, -cos, -sin) (exactly Java's normalized normal with "
                "its x negated).",
        "edits": [
            ("TubeGenerator.java",
             "Vector3f nOuter = new Vector3f(avgOuterSlope, cos, sin).normalize();",
             "Vector3f nOuter = new Vector3f(probe.MeshFixes.on(\"109\") ? -avgOuterSlope : avgOuterSlope, "
             "cos, sin).normalize(); // QtRocket's fix of OpenRocket bug 109"),
            ("TubeGenerator.java",
             "Vector3f nInner = new Vector3f(-avgInnerSlope, -cos, -sin).normalize();",
             "Vector3f nInner = new Vector3f(probe.MeshFixes.on(\"109\") ? avgInnerSlope : -avgInnerSlope, "
             "-cos, -sin).normalize(); // QtRocket's fix of OpenRocket bug 109"),
        ],
    },
    {
        "id": "110",
        "source": "TubeGenerator.java:448 (createFromProfile)",
        "java": "The aft end cap of a filled profile (a filled body tube; a filled nose cone or transition without an "
                "aft shoulder) is made as a fore cap: normal -x, the fore winding, surface FORE, at x = +L/2; with "
                "back-face culling the aft end looks open from behind.",
        "qtrocket": "The aft cap faces aft.",
        "rule": "createFromProfile()'s filled aft cap passes isFore = false to generateFilledCap(): normal "
                "(+1, 0, 0), surface AFT, the triangles (centre, ring i, ring i + 1); its positions and UVs are "
                "Java's.",
        "edits": [
            ("TubeGenerator.java",
             "generateFilledCap(vertexList, indexList, lastPoint.radius, lastX, numSegments, true,",
             "generateFilledCap(vertexList, indexList, lastPoint.radius, lastX, numSegments, "
             "!probe.MeshFixes.on(\"110\"), // QtRocket's fix of OpenRocket bug 110\n"),
        ],
    },
    {
        "id": "111",
        "source": "FinSetGenerator.java:692 (createCurvedRootSurface)",
        "java": "The normals of a fin's root patch (the fin's bottom face, which follows the body's surface) point "
                "into the fin: normalize(0, y_drop + r, z), the body's outward normal, against the patch's winding.",
        "qtrocket": "The root patch's normals point out of the fin, into the body.",
        "rule": "createCurvedRootSurface()'s normal is normalize(0, -(y_drop + r), -z); every normal derived from "
                "it follows (the root-to-root zipper quads whose cross product vanishes take the sum of two of "
                "them, FinSetGenerator.java:903-907).",
        "edits": [
            ("FinSetGenerator.java",
             "Vector3f normal = new Vector3f(0, y_drop + r, z).normalize();",
             "Vector3f normal = (probe.MeshFixes.on(\"111\") ? new Vector3f(0, -(y_drop + r), -z) "
             ": new Vector3f(0, y_drop + r, z)).normalize(); // QtRocket's fix of OpenRocket bug 111"),
        ],
    },
    {
        "id": "112",
        "source": "TubeGenerator.java:242 (addShoulderConnector)",
        "java": "The inner connection plate between a hollow profile and its shoulder (surface INSIDE) has the normal "
                "(+1, 0, 0) at the fore end and (-1, 0, 0) at the aft end whatever its winding, which faces the "
                "other way whenever the shoulder's inner radius exceeds the profile's (most nose cones).",
        "qtrocket": "The plate's normal follows its winding.",
        "rule": "normalInner = ((isFore == (tubeInnerR >= shoulderInnerR)) ? 1 : -1, 0, 0): Java's normal when "
                "the shoulder's inner radius is at most the profile's, the opposite one when it is larger.",
        "edits": [
            ("TubeGenerator.java",
             "Vector3f normalInner = new Vector3f(isFore ? 1 : -1, 0, 0); // Faces opposite to the outer plate",
             "Vector3f normalInner = new Vector3f((probe.MeshFixes.on(\"112\") ? isFore == (tubeInnerR >= "
             "shoulderInnerR) : isFore) ? 1 : -1, 0, 0); // QtRocket's fix of OpenRocket bug 112"),
        ],
    },
    {
        "id": "113",
        "source": "MotorGenerator.java:207 (addConeRing)",
        "java": "The normal of the motor's recessed nozzle cone is (r x a) x r of the radial direction r and the "
                "direction a to the apex, which keeps a's axial part alone: (-1, 0, 0) on every ring, against the "
                "cone's winding; the nozzle is lit as if it faced forward.",
        "qtrocket": "The nozzle cone's normals are the cone's own, facing aft and towards the axis.",
        "rule": "addConeRing()'s normal is normalize(ringRadius, toApex.x * cosTheta, toApex.x * sinTheta), "
                "toApex = apex - p as Java computes it (its x is negative: the apex lies forward of the ring).",
        "edits": [
            ("MotorGenerator.java",
             "Vector3f normal = new Vector3f(radialDir).cross(toApex).cross(radialDir).normalize();",
             "Vector3f normal = probe.MeshFixes.on(\"113\") // QtRocket's fix of OpenRocket bug 113\n"
             "\t\t\t\t\t? new Vector3f(ringRadius, toApex.x * cosTheta, toApex.x * sinTheta).normalize()\n"
             "\t\t\t\t\t: new Vector3f(radialDir).cross(toApex).cross(radialDir).normalize();"),
        ],
    },
    {
        "id": "114",
        "source": "RailButtonGenerator.java:131 (addAnnulus)",
        "java": "The annulus under a rail button's flange is wound to face down (reversedWinding) but keeps the "
                "normal (0, 1, 0): it is lit as if it faced up.",
        "qtrocket": "The annulus under the flange faces down.",
        "rule": "addAnnulus()'s normal is (0, reversedWinding ? -1 : 1, 0).",
        "edits": [
            ("RailButtonGenerator.java",
             "\t\tVector3f normal = new Vector3f(0, 1, 0);\n",
             "\t\t// QtRocket's fix of OpenRocket bug 114: the annulus under the flange faces down.\n"
             "\t\tVector3f normal = new Vector3f(0, probe.MeshFixes.on(\"114\") && reversedWinding ? -1 : 1, 0);\n"),
        ],
    },
    {
        "id": "O-M6-13",
        "source": "FinSetGenerator.java:562 (createShapeMesh)",
        "java": "The fin's root segments are connected in the iteration order of a HashMap<Integer, CurvedRootInfo>: "
                "ascending for 88 of the 90 fin sets of the 66 designs; the legacy elliptical fins of v1.0 and v1.4 "
                "\"roll-stabilized\" (keys 31 to 54 in a table of 32 buckets) iterate 32..54, then 31. Only the "
                "order of the appended vertices and triangles differs; nothing is drawn otherwise.",
        "qtrocket": "The root segments are connected in ascending order (decision O-M6-13).",
        "rule": "createRootConnectionFaces() iterates the root segments in ascending segment index (a TreeMap).",
        "edits": [
            ("FinSetGenerator.java",
             "Map<Integer, CurvedRootInfo> curvedRootInfoMap = new HashMap<>();",
             "Map<Integer, CurvedRootInfo> curvedRootInfoMap = probe.MeshFixes.on(\"O-M6-13\") "
             "? new java.util.TreeMap<>() : new HashMap<>(); // QtRocket's decision O-M6-13"),
        ],
    },
]

# The relocation of the copies into the probe's packages (applied before the fixes' edits, in this order).
RELOCATIONS = [
    ("package %s.basic;" % PACKAGE, "package probe.fixed.basic;"),
    ("package %s.components;" % PACKAGE, "package probe.fixed.components;"),
    ("package %s;" % PACKAGE, "package probe.fixed;\n\nimport %s.*;" % PACKAGE),
    ("import %s.basic." % PACKAGE, "import probe.fixed.basic."),
    ("import %s.components." % PACKAGE, "import probe.fixed.components."),
]


def fail(message):
    raise SystemExit("fixes.py: " + message)


def fix_ids():
    """The fixes' ids, in FIXES' order."""
    return [fix["id"] for fix in FIXES]


def prepare(openrocket, out):
    """Copies OpenRocket's geometry sources into @p out, relocated and edited (see the module comment)."""
    geometry = openrocket / GEOMETRY
    sources = [geometry / "RocketMeshBuilder.java"]
    sources += sorted((geometry / "basic").glob("*.java"))
    sources += sorted((geometry / "components").glob("*.java"))
    texts = {}
    for source in sources:
        if source.name in texts:
            fail("two sources named %s" % source.name)
        text = source.read_text(encoding="utf-8")
        for old, new in RELOCATIONS:
            text = text.replace(old, new)
        texts[source.name] = text
    for fix in FIXES:
        for name, old, new in fix["edits"]:
            if name not in texts:
                fail("fix %s edits %s, which is not copied" % (fix["id"], name))
            count = texts[name].count(old)
            if count != 1:
                fail("fix %s: the text it replaces occurs %d times in %s: %r" % (fix["id"], count, name, old))
            texts[name] = texts[name].replace(old, new)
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
