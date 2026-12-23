# RockSim test files

RockSim design files (`.rkt`) for the tests of the RockSim import: OpenRocket's ten RockSim test
files, which its JUnit tests of the import read, and `apocdecals.rkt`, OpenRocket's own RockSim
export of its `apocalypse` test design, which OpenRocket keeps at the root of its repository (in
`test-writing/`, its manual tests of the file writers).

Every file is a byte-for-byte copy of the file in OpenRocket's checkout at the commit of the goldens
(5f164fd0e); nothing was edited. `.gitattributes` turns line-end conversion off for this directory
(`* -text`): the files are compared by their SHA-256. `tests/core/file/rocksim/rocksim_test_files_tests.cpp`
checks each file against this table (size, SHA-256, what the file starts and ends with) and that
the directory holds no other file. A file that is added or replaced needs its row here and its entry
there.

The files are OpenRocket's test designs, Copyright (C) 2007-2025 Sampo Niskanen and others, licensed
under the GNU General Public License version 3 or later (see `NOTICE`).

## The files

| File | Path in OpenRocket's repository | Size (bytes) | SHA-256 |
|---|---|---|---|
| `BodyTubeChildrenTest.rkt` | `core/src/test/resources/file/rocksim/importt/BodyTubeChildrenTest.rkt` | 24481 | `dfb8b976f12a2d3d185a502347226ed098f9339635b45c35dc674a9e2e398d72` |
| `FinsOnTransitions.rkt` | `core/src/test/resources/file/rocksim/importt/FinsOnTransitions.rkt` | 15546 | `88465f41883ab4561d624f6995401053bfa61745e103c02f4f33af3b6f6387ec` |
| `PodFins.rkt` | `core/src/test/resources/file/rocksim/importt/PodFins.rkt` | 20334 | `bec7c00c18c0204e3a0fe3245d96f7184e3b5e70d1193d704e4895c39bd548b9` |
| `PodTest.rkt` | `core/src/test/resources/file/rocksim/importt/PodTest.rkt` | 40493 | `3beec356a7062e969fc7c630c70babef7dd93a6bbdc67a2a537e00bc9987edd9` |
| `rocksimTestRocket1.rkt` | `core/src/test/resources/file/rocksim/importt/rocksimTestRocket1.rkt` | 25990 | `67e87cce6f1f549c20d0cf75478c8870c72135e990f5801043a76557390dc35d` |
| `rocksimTestRocket2.rkt` | `core/src/test/resources/file/rocksim/importt/rocksimTestRocket2.rkt` | 49605 | `44e50a474b140870ac0329d6dd7f5a33f551928e9afd19eb0a5c1e38d7beddec` |
| `rocksimTestRocket3.rkt` | `core/src/test/resources/file/rocksim/importt/rocksimTestRocket3.rkt` | 60924 | `a889996e6da2ad48cced551ed498f13f95bba9e353939cfc713e030722c94f6a` |
| `SubAssemblyTest.rkt` | `core/src/test/resources/file/rocksim/importt/SubAssemblyTest.rkt` | 53342 | `76c990f6552c0c804cd1aeb61a5f13926cbfe81b0213d95ae00bff03fd7f97f7` |
| `TubeFins1.rkt` | `core/src/test/resources/file/rocksim/importt/TubeFins1.rkt` | 38490 | `d21981ec175c9ad286d48da09283da15ba63026973620c69cf2edbe2a9720a5d` |
| `TubeFins2.rkt` | `core/src/test/resources/file/rocksim/importt/TubeFins2.rkt` | 38490 | `5f1e5044e62615714b1a4529e7463d88afb9afc57069f5ed1614156cff0df3eb` |
| `apocdecals.rkt` | `test-writing/apocdecals.rkt` | 44215 | `2df48e22fd96706664ab54f01641191c16cfe965656c646dde64b463cc438f2f` |

The ten files of `importt/` are 367,695 bytes together. All eleven are ASCII with `\n` line ends,
without a byte-order mark or an XML declaration: each starts with `<RockSimDocument>` at its first
byte, which is what OpenRocket's `GeneralRocketLoader` looks for (`<RockSimDoc`, the first 11
bytes). `BodyTubeChildrenTest.rkt` and `apocdecals.rkt` end with `</RockSimDocument>` without a
final line end, the others with one. The two are OpenRocket's own exports (`FileVersion` 4, numbers
as Java writes them, `0.0`); the eight others RockSim wrote (`FileVersion` 3 in the three
`rocksimTestRocket` files, 4 in the others).

## What they cover

The element counts are of the components' elements in the file; the JUnit test is the one of
OpenRocket's `RockSimLoaderTest` that reads the file (`TubeFins1.rkt`, `TubeFins2.rkt` and
`apocdecals.rkt` have none).

| File | Rocket | What it covers | JUnit test |
|---|---|---|---|
| `BodyTubeChildrenTest.rkt` | Body Tube Children Test | One stage: a nose cone and two body tubes whose attached parts are rings (a tube coupler, five centering rings, two of them placed from the back of their tube, an engine block), a streamer, two mass objects and five trapezoidal fin sets. Its `Stage3CG` (426.63 mm) is the CG OpenRocket's export wrote. | `testBodyTubeChildrenRocket` |
| `FinsOnTransitions.rkt` | FinsOnTransitions | Two conical transitions, one with a trapezoidal fin set (which the import makes a free-form fin set on a transition) and one with a custom fin set (a `PointList`). | `testFinsOnTransitions` |
| `PodFins.rkt` | (none: the import names it "Rocket") | A rocket design without a `<Name>`; a fin set on an inner tube and a fin set on a pod, which the import refuses (2 warnings); a detachable pod, an empty parallel stage. | `testFinsOnInnerTube` |
| `PodTest.rkt` | Pod Test | Four detachable pods, one inside another, on a body tube, a nose cone and a transition (the last two refused, with a fin set on a pod: 5 warnings); a bulkhead, a launch lug, mass objects. | `testPodRocket` |
| `rocksimTestRocket1.rkt` | FooBar Test | One stage: a conical nose cone with a known mass and CG, body tubes, a transition, a trapezoidal fin set and an inner tube; `<SimulationResultsList>` with one result (not imported). | `testLoadFromStream` |
| `rocksimTestRocket2.rkt` | Three Stage Everything Included Rocket | Three stages: an elliptical nose cone with a mass object, an inner tube, a parachute and rings (a sleeve placed from the back), centering rings, a tube coupler at -10 mm, an engine block, an inner tube placed from the tip of the nose (`LocationMode` 1), trapezoidal, elliptical and custom fin sets. | `testLoadFromStream` |
| `rocksimTestRocket3.rkt` | Three Stage Everything Included Rocket - Override Total Mass/CG | The design of `rocksimTestRocket2.rkt` with the stages' masses and CGs given (`Stage3Mass` 185 g, `Stage2Mass` 210 g, `Stage1Mass` 330 g; `Stage3CG` 300 mm, `Stage2CGAlone` 400 mm, `Stage1CGAlone` 500 mm), launch lugs, a detachable pod, tube fins, a streamer, a ring tail and a parachute spill hole (2 warnings). | `testLoadFromStream` |
| `SubAssemblyTest.rkt` | SubAssembly Test | Four sub-assemblies, on a nose cone, a body tube, a transition and the stage, holding parts of every kind: mass objects, a launch lug, rings of every usage, trapezoidal and custom fin sets, a parachute, a streamer, tube fins, transitions; a body tube on a nose cone and a transition on a transition, which the import refuses (2 warnings). | `testSubAssemblyRocket` |
| `TubeFins1.rkt` | Airplane Look-A-Like Design | One stage: tube fins of 6 tubes, a parachute, a shock cord given as a mass object (`TypeCode` 1), parts placed from the back of their tube (`LocationMode` 2), an ogive transition. | (none) |
| `TubeFins2.rkt` | Airplane Look-A-Like Design | `TubeFins1.rkt` with tube fins of 3 tubes of inner diameter 25.4 mm, with a known mass, at another place. | (none) |
| `apocdecals.rkt` | apocalypse | OpenRocket's own export of its `apocalypse` design: one stage, 31 components, twelve custom fin sets, two parachutes, tube couplers, an inner tube at `-0.0` from the back of its tube, a stage mass (`Stage3Mass` 4000 g) and the CG OpenRocket's export wrote (`Stage3CG` 1058.29 mm). No decal: OpenRocket's export dropped them, and none of the eleven files names a texture file (every `<Texture>` of the others is `file=()`). | (none) |

## What OpenRocket makes of them

Measured with OpenRocket at the commit of the goldens (5f164fd0e), `GeneralRocketLoader` with the
bundled motor database and component presets (the probe of the Milestone 8 scouting; its output is
not part of the repository). The import makes no simulation, motor or flight configuration of any
of them. "Stages" counts the axial and the parallel stages (`Rocket.getStageCount()`).

| File | Warnings | Stages |
|---|---|---|
| `BodyTubeChildrenTest.rkt` | none | 1 |
| `FinsOnTransitions.rkt` | none | 1 |
| `PodFins.rkt` | "Trapezoidal Fin Set can not be attached to Inner Tube, ignoring component.", "Trapezoidal Fin Set can not be attached to Pod Set, ignoring component." | 2 (the parallel stage inactive) |
| `PodTest.rkt` | "info.openrocket.core.rocketcomponent.PodSet can not be attached to Nose Cone, ignoring component.", the same of `ParallelStage`, "Trapezoidal Fin Set can not be attached to Pod Set, ignoring component.", the first two again for `Transition` | 3 |
| `rocksimTestRocket1.rkt` | none | 1 |
| `rocksimTestRocket2.rkt` | none | 3 |
| `rocksimTestRocket3.rkt` | "Parachute spill holes are not supported. Ignoring.", "Ring tails are not currently supported. Ignoring." | 4 |
| `SubAssemblyTest.rkt` | "info.openrocket.core.rocketcomponent.BodyTube can not be attached to Nose Cone, ignoring component.", "info.openrocket.core.rocketcomponent.Transition can not be attached to Transition, ignoring component." | 1 |
| `TubeFins1.rkt` | none | 1 |
| `TubeFins2.rkt` | none | 1 |
| `apocdecals.rkt` | none | 1 |

This is OpenRocket's result, not a specification of QtRocket's: the tests of QtRocket's RockSim
import and its golden family `rocksim` (`tools/openrocket-goldens`) pin what it makes of each file,
and say where that differs on purpose.
