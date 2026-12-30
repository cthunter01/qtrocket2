# QtRocket_core: the Qt-free model, physics, simulation and file I/O. Each subsystem directory adds its sources
# with target_sources(). The executables (cli/, later gui/) and the tests link against it.
add_library(QtRocket_core STATIC)
add_library(QtRocket::core ALIAS QtRocket_core)
target_include_directories(QtRocket_core PUBLIC ${PROJECT_SOURCE_DIR}/include)
target_link_libraries(QtRocket_core PRIVATE pugixml::pugixml MINIZIP::minizip-ng SQLite::SQLite3 FastFloat::fast_float)
QtRocket_configure_target(QtRocket_core)
# The version goes to the one file that reads it, so that a new version compiles that file alone.
set_source_files_properties(util/Version.cpp PROPERTIES COMPILE_DEFINITIONS "QTROCKET_VERSION=\"${PROJECT_VERSION}\"")

# Subsystems, in dependency order (each may include only the ones before it). unit/ comes before
# logging/, a deviation from the plan's util -> logging -> unit order: OpenRocket's Warning formats
# its speeds and angles through UnitGroup, and unit/ needs nothing from logging/. motor/ comes
# before rocket/, another deviation: motor mounts and motor configurations hold motors, and the
# motor classes need nothing from the rocket model. MotorClusterState and ThrustState, which
# OpenRocket keeps in its simulation package, live in mass/: MassCalculation needs them, and
# simulation/ builds on mass/ (its steppers call MassCalculator), never the reverse. document/ (the
# document with its undo history, its attachments and its decal images) comes after simulation/
# and before file/: Simulation, which OpenRocket keeps in its document package, lives in
# simulation/ (the engine needs it), the document holds simulations, and the loaders and savers
# of file/ fill and read a document. So document/ never includes file/ (the attachments that read
# an archive are in file/), and simulation/ never includes document/.
# componentanalysis/ (OpenRocket's core package componentanalysis: the parameters of a component
# analysis, the sweep of one of them over its domain, and the tables of the analysis dialog) comes
# after simulation/ and before document/: it computes with aero/ and mass/ (the force and mass
# analyses of a configuration) and keeps its values in simulation/'s DataBranch, keyed by
# component ids, and needs no document; file/'s CsvExport and plot/'s component analysis plot read
# it. So simulation/ never includes componentanalysis/, and componentanalysis/ never includes
# document/.
# optimization/ (OpenRocket's core package optimization: the general optimizers, the rocket
# optimization's modifiers, parameters, goals and domains, and its services) comes after
# document/ and before file/: the optimizer works on a copy of a document (OpenRocketDocument::
# copy()) and flies its simulations, and plot/'s optimization plot reads its results. So document/
# never includes optimization/, and optimization/ never includes file/.
# figure/ (the geometry of the 2D rocket figure: the java.awt.geom shapes, the views and the
# shapes of each component, which OpenRocket keeps in its swing package) comes after file/. It
# reads the rocket model and the motors, so it includes only util/, motor/, rocket/ and the
# subsystems they build on, never aero/, mass/, simulation/, document/ or file/; the GUI's figure
# widgets and the figure goldens build on it.
# figure3d/ (the 3D view's CPU side: JOML's float math, the meshes of the components and their
# generators, the scene snapshot and objects keyed by component ids, the camera, picking, the
# material and light models and the 3D settings, which OpenRocket keeps in its swing package under
# gui/figure3d) comes after figure/: like the 2D figure it reads the rocket model and the motors (and
# the document's 3D preferences), and nothing of the core uses it. It sits after figure/ so that it
# may reuse the 2D figure's geometry and before plot/, which needs nothing from it (nor it from
# plot/). The GUI's 3D view (its area figure3d, which only uploads and draws what this builds) and the
# 3D goldens build on it.
# plot/ (the model of the simulation plots: what a plot shows, its automatic axes and ranges and
# its presets, which OpenRocket keeps in its swing package) comes after figure3d/: it reads
# simulations and their flight data (simulation/), the component analysis (componentanalysis/) and
# the optimizer's results (optimization/), and of the core only print/'s Monte Carlo report uses
# it. It needs nothing from figure/ either. The GUI's plots and the plot goldens build on it.
# print/ (Print design info: the paper sizes, orientations and print units, the print settings,
# the templates of the parts with the rule and the fin marking guide and their page layout, and
# the models of the three reports, which OpenRocket keeps in its swing package under gui/print and
# draws on iText's PDF Graphics2D) comes last, after plot/, and may include every subsystem before
# it: a template is a list of drawing items in PDF points that it computes from the rocket model
# with figure/'s geometry (the nose cone's outline is the 2D figure's), and the reports' models
# read the document, its simulations and plot/'s Monte Carlo chart models. A report is laid out
# here too, where OpenRocket leaves that to iText: its paragraphs, tables and pictures become the
# same drawing items, page by page, measured with the metrics of the bundled DejaVu Serif
# (data/fonts/dejavu/, read without a font library). It is Qt-free, as the whole core: the GUI's
# area print paints its items and writes the PDF with Qt, and nothing of the core uses it.
add_subdirectory(util)
add_subdirectory(unit)
add_subdirectory(logging)
add_subdirectory(preferences)
add_subdirectory(material)
add_subdirectory(motor)
add_subdirectory(rocket)
add_subdirectory(models)
add_subdirectory(mass)
add_subdirectory(aero)
add_subdirectory(simulation)
add_subdirectory(componentanalysis)
add_subdirectory(document)
add_subdirectory(optimization)
add_subdirectory(file)
add_subdirectory(figure)
add_subdirectory(figure3d)
add_subdirectory(plot)
add_subdirectory(print)

add_subdirectory(cli)
