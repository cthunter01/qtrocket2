# The lint tests (label lint): cmake -P scripts that check rules of the source tree the compiler cannot, with no build
# but for the last.
# lint.layers (cmake/CheckLayers.cmake): the include order of the core's subsystems and of the GUI's areas, the
#     Qt-free core and binding/, rocketplot's headers only in plot/, Qt's PDF writer only in the area print, the rules
#     of gui/ (makeChild() as the only `new`, no Q_SLOTS, no <windows.h>, no .ui or .qrc file) and the OpenGL
#     boundary (no system OpenGL header, no free OpenGL call or address of one, QOpenGLWidget, QOpenGLWindow,
#     QOpenGLContext and QOffscreenSurface only in the area figure3d and the gl suites, whose suites are named with
#     OpenGl).
# lint.no-qttest-macros (cmake/CheckNoQtTestMacros.cmake): none of QtTest's assertion macros in tests/gui.
# lint.ctest-names (cmake/CheckCtestNames.cmake): every value-parameterised test of the core's test program has a
#     ctest name of its own that stays from one build to the next: none named by the bytes of its parameter ("<N>-byte
#     object <...>": a parameter's type without a PrintTo()) or by an address, no two tests of one suite and test
#     named by one printed text, no ';', '#' or backslash in a printed text, and at least one such test listed;
#     lint.ctest-names-gui the same of the GUI's. Each runs its built program with --gtest_list_tests, as ctest's
#     discovery does; the GUI's carries the label gui too, so that each half of CI's split jobs (tidy-core and
#     tidy-gui, asan-core and asan-gui), which builds only its own programs, runs the one whose program it built.
# The GUI's smoke test (gui.version, tests/gui/CMakeLists.txt) carries the label too.
foreach(lint IN ITEMS layers no-qttest-macros)
    if(lint STREQUAL "layers")
        set(script ${PROJECT_SOURCE_DIR}/cmake/CheckLayers.cmake)
    else()
        set(script ${PROJECT_SOURCE_DIR}/cmake/CheckNoQtTestMacros.cmake)
    endif()
    add_test(NAME lint.${lint} COMMAND ${CMAKE_COMMAND} -DSOURCE_DIR=${PROJECT_SOURCE_DIR} -P ${script})
    set_tests_properties(lint.${lint} PROPERTIES LABELS lint)
endforeach()
add_test(NAME lint.ctest-names
    COMMAND ${CMAKE_COMMAND} "-DPROGRAM=$<TARGET_FILE:QtRocket_core_tests>"
        -P ${PROJECT_SOURCE_DIR}/cmake/CheckCtestNames.cmake)
set_tests_properties(lint.ctest-names PROPERTIES LABELS lint TIMEOUT 300)
if(TARGET QtRocket_gui_tests)
    add_test(NAME lint.ctest-names-gui
        COMMAND ${CMAKE_COMMAND} "-DPROGRAM=$<TARGET_FILE:QtRocket_gui_tests>"
            -P ${PROJECT_SOURCE_DIR}/cmake/CheckCtestNames.cmake)
    set_tests_properties(lint.ctest-names-gui PROPERTIES LABELS "gui;lint" TIMEOUT 300
        ENVIRONMENT QT_QPA_PLATFORM=offscreen)
endif()

# The lints run on planted trees too, written here into the build tree: a tree that keeps every rule (lint.*-pass-
# clean-tree), and one violation per tree, which the lint must name (a lint that could never fail would pass any
# tree). Plant contents hold no ';', '[' or ']'. The ctest-names lint reads a planted tree's listing.txt in place of a
# program's --gtest_list_tests.
set(plants ${CMAKE_CURRENT_BINARY_DIR}/plants)
file(REMOVE_RECURSE ${plants})

# lint_plant(<tree> <file> <content>): writes the file into the planted tree.
function(lint_plant tree path content)
    file(WRITE ${plants}/${tree}/${path} "${content}\n")
endfunction()

# lint_plant_test(<tree> <layers|no-qttest-macros|ctest-names> [<regular expression>]): runs the lint on the planted
# tree. With a regular expression, the lint's output must match it (the violation it reports) and then the lint must
# fail: its error (a CMake Error, which ends cmake -P with a failure; ctest ignores the exit code of a test that has a
# PASS_REGULAR_EXPRESSION, so the pattern asks for the error). Without, the lint must pass.
function(lint_plant_test tree lint)
    set(input -DSOURCE_DIR=${plants}/${tree})
    if(lint STREQUAL "layers")
        set(script ${PROJECT_SOURCE_DIR}/cmake/CheckLayers.cmake)
        set(failure "lint\\.layers: the layers are broken")
    elseif(lint STREQUAL "no-qttest-macros")
        set(script ${PROJECT_SOURCE_DIR}/cmake/CheckNoQtTestMacros.cmake)
        set(failure "lint\\.no-qttest-macros: QtTest's assertion macros")
    else()
        set(script ${PROJECT_SOURCE_DIR}/cmake/CheckCtestNames.cmake)
        set(input -DLISTING=${plants}/${tree}/listing.txt)
        set(failure "lint\\.ctest-names: tests of listing\\.txt named by what changes")
    endif()
    if(ARGC GREATER 2)
        set(name lint.${lint}-catches-${tree})
    else()
        set(name lint.${lint}-passes-${tree})
    endif()
    add_test(NAME ${name} COMMAND ${CMAKE_COMMAND} ${input} -P ${script})
    set_tests_properties(${name} PROPERTIES LABELS lint)
    if(ARGC GREATER 2)
        set_tests_properties(${name} PROPERTIES PASS_REGULAR_EXPRESSION "${ARGV2}.*CMake Error.*${failure}")
    endif()
endfunction()

# Every rule kept, with figure/ in the core (above file/) and plot/ (above figure/), rocketplot in plot/, the areas
# plot/ and flightconfig/ in their places (the GUI's plot/ also including the core's plot/), and words that only look
# like violations.
lint_plant(clean-tree src/figure/Shapes.cpp "#include \"QtRocket/file/GeneralRocketLoader.h\"")
lint_plant(clean-tree src/plot/PlotModel.cpp
    "#include \"QtRocket/figure/Shapes.h\"\n#include \"QtRocket/simulation/Simulation.h\"")
lint_plant(clean-tree src/cli/Cli.cpp "#include \"QtRocket/figure/Shapes.h\"\n#include <vector>")
lint_plant(clean-tree include/QtRocket/cli/Plots.h "#include \"QtRocket/plot/PlotModel.h\"")
lint_plant(clean-tree src/file/ZipArchive.cpp "#include \"MinizipHandle.h\"\n#include <minizip/mz.h>")
lint_plant(clean-tree src/file/MinizipHandle.h "#include <minizip/mz.h>")
lint_plant(clean-tree gui/src/app/MacSetup.mm "#import <AppKit/AppKit.h>\n#include \"QtRocket/gui/main/MainWindow.h\"")
lint_plant(clean-tree include/QtRocket/util/Text.h "#include <string>\n// QWidget, Q_SLOTS and new are words")
lint_plant(clean-tree gui/include/QtRocket/gui/util/MakeChild.h "#include <QObject>\nreturn new T(parent)")
lint_plant(clean-tree gui/include/QtRocket/gui/binding/DoubleBinding.h
    "#include \"QtRocket/gui/binding/ComponentSelection.h\"\n#include \"QtRocket/rocket/Rocket.h\"")
lint_plant(clean-tree gui/src/widgets/UnitSpinBox.cpp
    "#include <QWidget>\n#include \"QtRocket/gui/binding/DoubleBinding.h\"\n// a new value, Q_SLOTS\n/* new\nnew */\nauto text = QStringLiteral(\"new \")\nm_new = renew(newValue)\nX(const X&) = delete")
lint_plant(clean-tree gui/src/app/Application.cpp
    "#include \"QtRocket/gui/main/MainWindow.h\"\n#include \"QtRocket/figure/Shapes.h\"")
lint_plant(clean-tree gui/main.cpp "#include \"QtRocket/gui/app/Application.h\"")
lint_plant(clean-tree tests/gui/util/MakeChildTests.cpp "QTest::keyClicks(widget, text)\nEXPECT_EQ(QTestable, 1)")
lint_plant(clean-tree gui/include/QtRocket/gui/plot/ThrustCurvePlot.h
    "#include <rocketplot/PlotWidget.h>\n#include \"QtRocket/gui/widgets/UnitSpinBox.h\"")
lint_plant(clean-tree gui/src/plot/ThrustCurvePlot.cpp
    "#include <rocketplot/text.h>\n#include \"QtRocket/gui/plot/ThrustCurvePlot.h\"")
lint_plant(clean-tree gui/src/plot/SimulationPlot.cpp
    "#include <rocketplot/PlotWidget.h>\n#include \"QtRocket/plot/SimulationPlotModel.h\"")
lint_plant(clean-tree gui/src/tree/ComponentTreeModel.cpp "#include \"QtRocket/gui/plot/ThrustCurvePlot.h\"")
lint_plant(clean-tree gui/src/flightconfig/MotorConfigurationPanel.cpp
    "#include \"QtRocket/gui/dialogs/IgnitionSelectionDialog.h\"\n#include \"QtRocket/gui/plot/ThrustCurvePlot.h\"")
lint_plant(clean-tree gui/src/main/MainWindow.cpp
    "#include \"QtRocket/gui/flightconfig/FlightConfigurationPanel.h\"\n#include \"QtRocket/gui/simulation/SimulationPanel.h\"")
# The area simulation (between flightconfig and main), the subdirectories dialogs/simulation/ and dialogs/plot/ of the
# area dialogs, and the core's simulation/, which any area may include.
lint_plant(clean-tree gui/src/simulation/SimulationPanel.cpp
    "#include \"QtRocket/gui/dialogs/simulation/SimulationConfigDialog.h\"\n#include \"QtRocket/gui/flightconfig/FlightConfigurationPanel.h\"\n#include \"QtRocket/simulation/Simulation.h\"")
lint_plant(clean-tree gui/include/QtRocket/gui/dialogs/simulation/SimulationConfigDialog.h
    "#include \"QtRocket/gui/dialogs/plot/PlotDialog.h\"\n#include \"QtRocket/gui/plot/ThrustCurvePlot.h\"")
lint_plant(clean-tree gui/src/dialogs/plot/PlotDialog.cpp "#include \"QtRocket/gui/dialogs/ModalDialog.h\"")
lint_plant(clean-tree gui/src/flightconfig/FlightConfigurationEditing.cpp "#include \"QtRocket/simulation/Simulation.h\"")
# The 3D view (Milestone 6): the core's figure3d/ (after figure/, before plot/) and the GUI's area figure3d (after
# tree/, before figure/), which alone holds QOpenGLWidget, QOpenGLContext and QOffscreenSurface, as do the gl suites
# (tests/gui/ files named *OpenGl*); OpenGL called through the functions' members, also across a line, QtRocket's own
# glMatrix(), QSurfaceFormat and the QOpenGLFunctions classes elsewhere, and words that only look like OpenGL calls.
lint_plant(clean-tree src/figure3d/RocketMeshBuilder.cpp
    "#include \"QtRocket/figure/Shapes.h\"\n#include \"QtRocket/document/OpenRocketDocument.h\"")
lint_plant(clean-tree src/plot/PlotScene.cpp "#include \"QtRocket/figure3d/RocketMeshBuilder.h\"")
lint_plant(clean-tree gui/include/QtRocket/gui/figure3d/GlSceneWidget.h
    "#include <QOpenGLWidget>\n#include <QtGui/qopenglcontext.h>\n#include \"QtRocket/gui/tree/ComponentTreeModel.h\"\nclass GlSceneWidget : public QOpenGLWidget")
lint_plant(clean-tree gui/src/figure3d/GlSceneWidget.cpp
    "#include <QOffscreenSurface>\n#include <QOpenGLFunctions_3_2_Core>\n#include \"QtRocket/figure3d/RocketMeshBuilder.h\"\nQOpenGLContext* const current = context()\nfunctions->glClear(GL_COLOR_BUFFER_BIT)\nm_functions.glDrawArrays(GL_TRIANGLES, 0, count)\nm_functions\n    ->glBindBuffer(GL_ARRAY_BUFFER, m_buffer)\nm_functions.\n    glUseProgram(m_program)\nm_functions->glDeleteProgram\n    (m_program)\nconst auto pointer = &QOpenGLFunctions_3_2_Core::glGetError\nQOpenGLWindow* const window = nullptr")
lint_plant(clean-tree gui/src/figure/RocketPanel.cpp
    "#include \"QtRocket/gui/figure3d/GlSceneWidget.h\"\n#include <QOpenGLFunctions_3_2_Core>\nQOpenGLFunctions_3_2_Core* functions = nullptr")
lint_plant(clean-tree gui/src/util/DefaultSurfaceFormat.cpp
    "#include <QSurfaceFormat>\nQSurfaceFormat::setDefaultFormat(format)\n// glClear() and QOpenGLWidget in a comment\n/* QOffscreenSurface\nglFinish() */\nauto text = QStringLiteral(\"glFlush() QOpenGLContext\")\nglyph(x)\ndialog.aglButton().click()")
lint_plant(clean-tree include/QtRocket/util/Transformation.h "#include <array>\nconstexpr Matrix glMatrix() const noexcept")
lint_plant(clean-tree tests/core/util/TransformationTests.cpp "EXPECT_EQ(t.glMatrix(), expected)\nconst auto m = glMatrix()")
lint_plant(clean-tree tests/gui/OpenGlTestSupport.h "#include <QOffscreenSurface>\n#include <QOpenGLContext>")
lint_plant(clean-tree tests/gui/figure3d/ShaderProgramOpenGlTests.cpp
    "using ShaderProgramOpenGl = OpenGlTest\nTEST_F(ShaderProgramOpenGl, Builds)\n{\nQOpenGLContext context\nQOffscreenSurface surface\nEXPECT_EQ(functions->glGetError(), GL_NO_ERROR)\n}\nTEST_F(OpenGlEnvironmentTest, MakesAContext)\n// TEST_F(InAComment, X)")
# The analysis tools (Milestone 7): componentanalysis/ after simulation/ (it computes with aero/ and keeps its values in
# simulation/'s DataBranch), document/ after it, optimization/ after document/ (the optimizer works on a copy of a
# document), and file/ and plot/ above both (the component analysis' CSV export and plot).
lint_plant(clean-tree src/componentanalysis/CAParameterSweep.cpp
    "#include \"QtRocket/aero/AerodynamicCalculator.h\"\n#include \"QtRocket/simulation/DataBranch.h\"")
lint_plant(clean-tree src/document/OpenRocketDocument.cpp "#include \"QtRocket/componentanalysis/CAParameters.h\"")
lint_plant(clean-tree src/optimization/RocketOptimizationFunction.cpp
    "#include \"QtRocket/document/OpenRocketDocument.h\"\n#include \"QtRocket/componentanalysis/CADataType.h\"")
lint_plant(clean-tree src/file/CsvExport.cpp
    "#include \"QtRocket/componentanalysis/CADataBranch.h\"\n#include \"QtRocket/optimization/OptimizationPoint.h\"")
lint_plant(clean-tree src/plot/CAPlotModel.cpp "#include \"QtRocket/componentanalysis/CADataBranch.h\"")
# Printing (Milestone 8): the core's print/ after plot/ (its templates draw with figure/'s geometry, its reports read
# the document and plot/'s chart models), below cli/, and any GUI area may include it.
lint_plant(clean-tree src/print/PrintableNoseCone.cpp
    "#include \"QtRocket/figure/TransitionShapes.h\"\n#include \"QtRocket/plot/MonteCarloMetricPlotModel.h\"\n#include \"QtRocket/document/OpenRocketDocument.h\"")
lint_plant(clean-tree include/QtRocket/print/PrintItem.h "#include \"QtRocket/figure/FigurePath.h\"")
lint_plant(clean-tree src/cli/Print.cpp "#include \"QtRocket/print/PrintItem.h\"")
lint_plant(clean-tree gui/src/figure/RocketFigurePainter.cpp "#include \"QtRocket/print/PrintItem.h\"")
# The GUI's area print (after figure, before configdialog), which alone writes PDFs, with figure/'s painter and the
# core's print/, and an area after it that includes it.
lint_plant(clean-tree gui/src/print/PdfDocument.cpp
    "#include <QPdfWriter>\n#include \"QtRocket/gui/figure/RocketFigurePainter.h\"\n#include \"QtRocket/print/TemplatePrintPlan.h\"")
lint_plant(clean-tree gui/include/QtRocket/gui/print/PdfDocument.h "#include <QPageSize>\n#include <QtGui/qpdfwriter.h>")
lint_plant(clean-tree gui/src/dialogs/PrintProgressDialog.cpp
    "#include \"QtRocket/gui/print/PdfDocument.h\"\n// QPdfWriter is a word here")
lint_plant_test(clean-tree layers)
lint_plant_test(clean-tree no-qttest-macros)

# One violation per tree.
lint_plant(core-order src/rocket/BodyTube.cpp "#include \"QtRocket/aero/BarrowmanCalculator.h\"")
lint_plant_test(core-order layers "src/rocket/BodyTube\\.cpp:1: rocket includes aero")
lint_plant(file-before-figure include/QtRocket/file/Saver.h "\n#include \"QtRocket/figure/Shapes.h\"")
lint_plant_test(file-before-figure layers "include/QtRocket/file/Saver\\.h:2: file includes figure")
lint_plant(figure-before-plot src/figure/RocketFigureGeometry.cpp
    "#include \"QtRocket/plot/PlotConfiguration.h\"")
lint_plant_test(figure-before-plot layers "src/figure/RocketFigureGeometry\\.cpp:1: figure includes plot")
lint_plant(figure-before-figure3d src/figure/RocketFigureGeometry.cpp "#include \"QtRocket/figure3d/RocketMeshBuilder.h\"")
lint_plant_test(figure-before-figure3d layers "src/figure/RocketFigureGeometry\\.cpp:1: figure includes figure3d")
lint_plant(figure3d-before-plot include/QtRocket/figure3d/RocketMeshBuilder.h "#include \"QtRocket/plot/PlotModel.h\"")
lint_plant_test(figure3d-before-plot layers "include/QtRocket/figure3d/RocketMeshBuilder\\.h:1: figure3d includes plot")
lint_plant(plot-before-cli include/QtRocket/plot/PlotModel.h "#include \"QtRocket/cli/Cli.h\"")
lint_plant_test(plot-before-cli layers "include/QtRocket/plot/PlotModel\\.h:1: plot includes cli")
lint_plant(plot-before-print src/plot/MonteCarloMetricPlotModel.cpp "#include \"QtRocket/print/PrintItem.h\"")
lint_plant_test(plot-before-print layers "src/plot/MonteCarloMetricPlotModel\\.cpp:1: plot includes print")
lint_plant(figure-before-print include/QtRocket/figure/FigurePath.h "#include <vector>\n#include \"QtRocket/print/PageSize.h\"")
lint_plant_test(figure-before-print layers "include/QtRocket/figure/FigurePath\\.h:2: figure includes print")
lint_plant(print-before-cli include/QtRocket/print/PrintItem.h "#include \"QtRocket/cli/Cli.h\"")
lint_plant_test(print-before-cli layers "include/QtRocket/print/PrintItem\\.h:1: print includes cli")
lint_plant(core-before-cli src/document/Document.cpp "#include \"QtRocket/cli/Cli.h\"")
lint_plant_test(core-before-cli layers "src/document/Document\\.cpp:1: document includes cli")
lint_plant(simulation-before-componentanalysis src/simulation/Simulation.cpp
    "#include \"QtRocket/componentanalysis/CAParameters.h\"")
lint_plant_test(simulation-before-componentanalysis layers
    "src/simulation/Simulation\\.cpp:1: simulation includes componentanalysis")
lint_plant(componentanalysis-before-document include/QtRocket/componentanalysis/CAParameters.h
    "#include \"QtRocket/document/OpenRocketDocument.h\"")
lint_plant_test(componentanalysis-before-document layers
    "include/QtRocket/componentanalysis/CAParameters\\.h:1: componentanalysis includes document")
lint_plant(document-before-optimization src/document/OpenRocketDocument.cpp
    "#include \"QtRocket/optimization/OptimizationPoint.h\"")
lint_plant_test(document-before-optimization layers
    "src/document/OpenRocketDocument\\.cpp:1: document includes optimization")
lint_plant(optimization-before-file src/optimization/RocketOptimizationFunction.cpp
    "#include \"QtRocket/file/CsvExport.h\"")
lint_plant_test(optimization-before-file layers
    "src/optimization/RocketOptimizationFunction\\.cpp:1: optimization includes file")
lint_plant(unknown-subsystem include/QtRocket/widgets/Spinner.h "#include <string>")
lint_plant_test(unknown-subsystem layers "'widgets' is not a subsystem of the core's layer order")
lint_plant(qt-in-core include/QtRocket/util/Text.h "#include <string>\n#include <QString>")
lint_plant_test(qt-in-core layers "include/QtRocket/util/Text\\.h:2: the core includes the Qt header <QString>")
lint_plant(gui-in-core src/rocket/Rocket.cpp "#include \"QtRocket/gui/util/MakeChild.h\"")
lint_plant_test(gui-in-core layers "src/rocket/Rocket\\.cpp:1: the core includes the GUI header")
lint_plant(gui-order gui/src/tree/ComponentTreeModel.cpp "#include \"QtRocket/gui/main/MainWindow.h\"")
lint_plant_test(gui-order layers "gui/src/tree/ComponentTreeModel\\.cpp:1: tree includes main")
lint_plant(unknown-area gui/src/plots/Plot.cpp "#include <QWidget>")
lint_plant_test(unknown-area layers "'plots' is not an area of the GUI's layer order")
lint_plant(widgets-before-plot gui/src/widgets/Panel.cpp "#include \"QtRocket/gui/plot/PlotColors.h\"")
lint_plant_test(widgets-before-plot layers "gui/src/widgets/Panel\\.cpp:1: widgets includes plot")
lint_plant(plot-before-tree gui/include/QtRocket/gui/plot/Plot.h "#include \"QtRocket/gui/tree/ComponentTreeModel.h\"")
lint_plant_test(plot-before-tree layers "gui/include/QtRocket/gui/plot/Plot\\.h:1: plot includes tree")
lint_plant(tree-before-figure3d gui/src/tree/ComponentTreeView.cpp "#include \"QtRocket/gui/figure3d/GlSceneWidget.h\"")
lint_plant_test(tree-before-figure3d layers "gui/src/tree/ComponentTreeView\\.cpp:1: tree includes figure3d")
lint_plant(figure3d-before-figure gui/include/QtRocket/gui/figure3d/View3D.h
    "#include <QWidget>\n#include \"QtRocket/gui/figure/RocketPanel.h\"")
lint_plant_test(figure3d-before-figure layers "gui/include/QtRocket/gui/figure3d/View3D\\.h:2: figure3d includes figure")
lint_plant(gui-figure-before-print gui/src/figure/RocketPanel.cpp
    "#include <QWidget>\n#include \"QtRocket/gui/print/PdfDocument.h\"")
lint_plant_test(gui-figure-before-print layers "gui/src/figure/RocketPanel\\.cpp:2: figure includes print")
lint_plant(gui-print-before-dialogs gui/include/QtRocket/gui/print/PdfDocument.h
    "#include \"QtRocket/gui/dialogs/ModalDialog.h\"")
lint_plant_test(gui-print-before-dialogs layers
    "gui/include/QtRocket/gui/print/PdfDocument\\.h:1: print includes dialogs")
lint_plant(dialogs-before-flightconfig gui/src/dialogs/IgnitionSelectionDialog.cpp
    "#include \"QtRocket/gui/flightconfig/FlightConfigurationPanel.h\"")
lint_plant_test(dialogs-before-flightconfig layers
    "gui/src/dialogs/IgnitionSelectionDialog\\.cpp:1: dialogs includes flightconfig")
lint_plant(flightconfig-before-main gui/src/flightconfig/FlightConfigurationPanel.cpp
    "#include \"QtRocket/gui/main/MainWindow.h\"")
lint_plant_test(flightconfig-before-main layers
    "gui/src/flightconfig/FlightConfigurationPanel\\.cpp:1: flightconfig includes main")
lint_plant(flightconfig-before-simulation gui/src/flightconfig/FlightConfigurationPanel.cpp
    "#include \"QtRocket/gui/simulation/SimulationPanel.h\"")
lint_plant_test(flightconfig-before-simulation layers
    "gui/src/flightconfig/FlightConfigurationPanel\\.cpp:1: flightconfig includes simulation")
lint_plant(dialogs-before-simulation gui/src/dialogs/simulation/SimulationConfigDialog.cpp
    "#include \"QtRocket/gui/simulation/SimulationTableModel.h\"")
lint_plant_test(dialogs-before-simulation layers
    "gui/src/dialogs/simulation/SimulationConfigDialog\\.cpp:1: dialogs includes simulation")
lint_plant(simulation-before-main gui/include/QtRocket/gui/simulation/SimulationPanel.h
    "#include \"QtRocket/gui/main/MainWindow.h\"")
lint_plant_test(simulation-before-main layers
    "gui/include/QtRocket/gui/simulation/SimulationPanel\\.h:1: simulation includes main")
lint_plant(rocketplot-outside-plot gui/src/dialogs/ThrustCurveMotorPlotDialog.cpp
    "#include <QDialog>\n#include <rocketplot/PlotWidget.h>")
lint_plant_test(rocketplot-outside-plot layers
    "gui/src/dialogs/ThrustCurveMotorPlotDialog\\.cpp:2: <rocketplot/PlotWidget\\.h>: rocketplot's headers are included only in plot/")
lint_plant(rocketplot-in-a-header-outside-plot gui/include/QtRocket/gui/widgets/Chart.h "#include <RocketPlot/Axis.h>")
lint_plant_test(rocketplot-in-a-header-outside-plot layers
    "gui/include/QtRocket/gui/widgets/Chart\\.h:1: <RocketPlot/Axis\\.h>: rocketplot's headers")
lint_plant(rocketplot-in-the-application gui/main.cpp "#include <rocketplot/text.h>")
lint_plant_test(rocketplot-in-the-application layers "gui/main\\.cpp:1: <rocketplot/text\\.h>: rocketplot's headers")
lint_plant(rocketplot-in-core src/motor/ThrustCurve.cpp "#include <rocketplot/text.h>")
lint_plant_test(rocketplot-in-core layers
    "src/motor/ThrustCurve\\.cpp:1: the core includes rocketplot's header <rocketplot/text\\.h>")
lint_plant(rocketplot-in-core-plot src/plot/SimulationPlotModel.cpp "#include <rocketplot/text.h>")
lint_plant_test(rocketplot-in-core-plot layers
    "src/plot/SimulationPlotModel\\.cpp:1: the core includes rocketplot's header <rocketplot/text\\.h>")
lint_plant(quoted-rocketplot gui/src/plot/ThrustCurvePlot.cpp "#include \"rocketplot/PlotWidget.h\"")
lint_plant_test(quoted-rocketplot layers
    "gui/src/plot/ThrustCurvePlot\\.cpp:1: \"rocketplot/PlotWidget\\.h\": a quoted include is")
# A PDF is written only by the area print: the writer's header in another area, by each of its names.
lint_plant(pdf-writer-outside-print gui/src/main/Export.cpp "#include <QWidget>\n#include <QPdfWriter>")
lint_plant_test(pdf-writer-outside-print layers
    "gui/src/main/Export\\.cpp:2: <QPdfWriter>: a PDF is written only by the area print \\(print/PdfDocument\\)")
lint_plant(pdf-writer-by-its-module gui/include/QtRocket/gui/figure/FigureExport.h "#include <QtGui/QPdfWriter>")
lint_plant_test(pdf-writer-by-its-module layers
    "gui/include/QtRocket/gui/figure/FigureExport\\.h:1: <QtGui/QPdfWriter>: a PDF is written only by the area print")
lint_plant(pdf-writer-header-in-the-application gui/main.cpp "#include <qpdfwriter.h>")
lint_plant_test(pdf-writer-header-in-the-application layers
    "gui/main\\.cpp:1: <qpdfwriter\\.h>: a PDF is written only by the area print")
lint_plant(new-outside-make-child gui/src/widgets/Panel.cpp "#include <QLabel>\n\nauto* label = new QLabel(this)")
lint_plant_test(new-outside-make-child layers "gui/src/widgets/Panel\\.cpp:3: `new`")
lint_plant(slots gui/include/QtRocket/gui/widgets/Panel.h "class Panel\npublic Q_SLOTS:")
lint_plant_test(slots layers "gui/include/QtRocket/gui/widgets/Panel\\.h:2: Q_SLOTS")
lint_plant(windows-header gui/src/app/DataPaths.cpp "#include <Windows.h>")
lint_plant_test(windows-header layers "gui/src/app/DataPaths\\.cpp:1: <Windows\\.h>")
lint_plant(ui-file gui/src/dialogs/Preferences.ui "<ui/>")
lint_plant_test(ui-file layers "gui/src/dialogs/Preferences\\.ui:1: a \\.ui file")
lint_plant(ui-file-in-upper-case gui/src/dialogs/Preferences.UI "<ui/>")
lint_plant_test(ui-file-in-upper-case layers "gui/src/dialogs/Preferences\\.UI:1: a \\.ui file")
lint_plant(qrc-file gui/resources/icons.qrc "<RCC/>")
lint_plant_test(qrc-file layers "gui/resources/icons\\.qrc:1: a \\.qrc file")
lint_plant(qt-in-binding gui/src/binding/DoubleBinding.cpp "#include <QObject>")
lint_plant_test(qt-in-binding layers "gui/src/binding/DoubleBinding\\.cpp:1: binding/ includes the Qt header <QObject>")
lint_plant(gui-area-in-binding gui/include/QtRocket/gui/binding/IntBinding.h
    "#include \"QtRocket/gui/util/MakeChild.h\"")
lint_plant_test(gui-area-in-binding layers "gui/include/QtRocket/gui/binding/IntBinding\\.h:1: binding/ includes")
lint_plant(relative-include gui/src/widgets/Panel.cpp "#include <QWidget>\n#include \"../main/MainWindow.h\"")
lint_plant_test(relative-include layers "gui/src/widgets/Panel\\.cpp:2: \"\\.\\./main/MainWindow\\.h\": a relative include")
lint_plant(relative-angle-include src/rocket/Rocket.cpp "#include <../aero/Barrowman.h>")
lint_plant_test(relative-angle-include layers "src/rocket/Rocket\\.cpp:1: \"\\.\\./aero/Barrowman\\.h\": a relative include")
lint_plant(path-of-its-own src/rocket/Rocket.cpp "#include \"aero/Barrowman.h\"")
lint_plant_test(path-of-its-own layers "src/rocket/Rocket\\.cpp:1: \"aero/Barrowman\\.h\": a quoted include is")
lint_plant(no-header-beside gui/src/app/Application.cpp "#include \"MainWindow.h\"")
lint_plant_test(no-header-beside layers "gui/src/app/Application\\.cpp:1: \"MainWindow\\.h\": not a header beside the file")
lint_plant(objective-c-import src/util/Bundle.mm "#import <Foundation/Foundation.h>\n#import <QString>")
lint_plant_test(objective-c-import layers "src/util/Bundle\\.mm:2: the core includes the Qt header <QString>")
lint_plant(cli-in-gui gui/main.cpp "#include \"QtRocket/cli/DataDirectory.h\"")
lint_plant_test(cli-in-gui layers "gui/main\\.cpp:1: the GUI includes \"QtRocket/cli/DataDirectory\\.h\"")
# The OpenGL boundary (rule 6): a system OpenGL header (in the core, the GUI and the tests, in any case), a free
# OpenGL call (also with '::', in a test, and QtRocket's own allowed name's neighbour), and QOpenGLWidget,
# QOpenGLContext or QOffscreenSurface outside the area figure3d and the gl suites (a test file named *OpenGL*, with
# a capital L, is no gl suite).
lint_plant(gl-header-in-core src/figure3d/RocketMeshBuilder.cpp "#include <vector>\n#include <GL/gl.h>")
lint_plant_test(gl-header-in-core layers
    "src/figure3d/RocketMeshBuilder\\.cpp:2: <GL/gl\\.h>: a system OpenGL header: QtRocket reaches OpenGL only through")
lint_plant(gl-header-in-figure3d gui/src/figure3d/GlFunctions.cpp
    "#include <QOpenGLFunctions_3_2_Core>\n#include <OpenGL/gl3.h>")
lint_plant_test(gl-header-in-figure3d layers "gui/src/figure3d/GlFunctions\\.cpp:2: <OpenGL/gl3\\.h>: a system OpenGL header")
lint_plant(gl-header-in-a-test tests/gui/figure3d/ShaderProgramOpenGlTests.cpp "#include <gl/GLU.h>")
lint_plant_test(gl-header-in-a-test layers
    "tests/gui/figure3d/ShaderProgramOpenGlTests\\.cpp:1: <gl/GLU\\.h>: a system OpenGL header")
lint_plant(free-gl-call gui/src/figure3d/GlFunctions.cpp
    "#include <QOpenGLFunctions_3_2_Core>\n\nfunctions->glClear(GL_COLOR_BUFFER_BIT)\nglClear(GL_COLOR_BUFFER_BIT)")
lint_plant_test(free-gl-call layers
    "gui/src/figure3d/GlFunctions\\.cpp:4: glClear\\(\\): a free OpenGL call: QtRocket calls OpenGL only through")
lint_plant(qualified-gl-call-in-a-test tests/gui/figure3d/RenderTargetOpenGlTests.cpp
    "EXPECT_EQ(::glGetError(), GL_NO_ERROR)")
lint_plant_test(qualified-gl-call-in-a-test layers
    "tests/gui/figure3d/RenderTargetOpenGlTests\\.cpp:1: glGetError\\(\\): a free OpenGL call")
lint_plant(gl-call-beside-an-allowed-name src/util/Transformation.cpp
    "#include <array>\nconst auto m = glMatrix() glLoadMatrixd(m.data())")
lint_plant_test(gl-call-beside-an-allowed-name layers "src/util/Transformation\\.cpp:2: glLoadMatrixd\\(\\): a free OpenGL call")
lint_plant(gl-widget-outside-figure3d gui/src/figure/RocketPanel.cpp "#include <QWidget>\nQOpenGLWidget* view = nullptr")
lint_plant_test(gl-widget-outside-figure3d layers
    "gui/src/figure/RocketPanel\\.cpp:2: QOpenGLWidget: only the GUI area figure3d and the gl suites")
lint_plant(gl-context-header-in-a-test tests/gui/figure/RocketPanelTests.cpp "#include <QtGui/QOpenGLContext>")
lint_plant_test(gl-context-header-in-a-test layers
    "tests/gui/figure/RocketPanelTests\\.cpp:1: <QtGui/QOpenGLContext>: only the GUI area figure3d and the gl suites")
lint_plant(gl-surface-in-no-gl-suite tests/gui/OpenGLTestSupport.cpp "\nQOffscreenSurface surface")
lint_plant_test(gl-surface-in-no-gl-suite layers
    "tests/gui/OpenGLTestSupport\\.cpp:2: QOffscreenSurface: only the GUI area figure3d and the gl suites")
# The gaps of the first version (a review of Milestone 6 run 1): a free call with its '(' on a later line, the address
# of a free OpenGL function (with '::' and without, in a test), QOpenGLWindow outside the area figure3d, and a suite
# without OpenGl in its name in a gl suites' file, which gui.opengl would not run.
lint_plant(gl-call-across-lines gui/src/figure/Split.cpp "#include <QWidget>\nglClear\n\n        (GL_COLOR_BUFFER_BIT)")
lint_plant_test(gl-call-across-lines layers "gui/src/figure/Split\\.cpp:2: glClear\\(\\): a free OpenGL call")
lint_plant(gl-function-address gui/src/figure3d/GlErrors.cpp
    "#include <QOpenGLFunctions_3_2_Core>\nconst auto pointer = &::glGetError")
lint_plant_test(gl-function-address layers
    "gui/src/figure3d/GlErrors\\.cpp:2: &glGetError: the address of a free OpenGL function")
lint_plant(gl-function-address-in-a-test tests/gui/figure3d/GlErrorsTests.cpp "\nstd::function<GLenum()> error = &glGetError")
lint_plant_test(gl-function-address-in-a-test layers
    "tests/gui/figure3d/GlErrorsTests\\.cpp:2: &glGetError: the address of a free OpenGL function")
lint_plant(gl-window-outside-figure3d gui/src/figure/RocketPanel.cpp "#include <QWidget>\nQOpenGLWindow* window = nullptr")
lint_plant_test(gl-window-outside-figure3d layers
    "gui/src/figure/RocketPanel\\.cpp:2: QOpenGLWindow: only the GUI area figure3d and the gl suites")
lint_plant(regular-suite-in-a-gl-file tests/gui/figure3d/FooOpenGlTests.cpp
    "using FooTest = GuiTest\nTEST_F(FooTest, MakesAContext)\n{\n    QOpenGLContext context\n}")
lint_plant_test(regular-suite-in-a-gl-file layers
    "tests/gui/figure3d/FooOpenGlTests\\.cpp:2: FooTest: a suite in a gl suites' file")
lint_plant(qverify tests/gui/util/MakeChildTests.cpp "TEST(MakeChild, Owns)\n{\n    QVERIFY(child != nullptr)")
lint_plant_test(qverify no-qttest-macros "tests/gui/util/MakeChildTests\\.cpp:3: QVERIFY in:")
lint_plant(qtry-compare tests/gui/GuiTestSupport.h "// QTRY_COMPARE_WITH_TIMEOUT(a, b, 50)")
lint_plant_test(qtry-compare no-qttest-macros "tests/gui/GuiTestSupport\\.h:1: QTRY_COMPARE_WITH_TIMEOUT in:")
# The ctest names (lint.ctest-names): listings as GoogleTest prints them (--gtest_list_tests). One that names every test
# by a printed text of its own, with a typed suite, a text that only speaks of bytes, a short hexadecimal number,
# quotes, and one text printed by two tests of a suite and by a test of another suite (three ctest names); then one
# violation per listing: two whose parameters print as their bytes (as 628 tests of the core did until Milestone 7
# gave their types a PrintTo()), one with Windows' line ends, one an address, one a text printed by two tests of one
# suite and test (one of them disabled: ctest drops DISABLED_), one a '#', one a backslash, and one without any
# parameterised test. A pattern names a ';' as '.' (a ';' in a test's property separates a list).
lint_plant(clean-listing listing.txt "Running main() from gtest_main.cc
SimulationOptions.
  DefaultsAreOpenRockets
Probe/GravityElements.
  LoadAsInOpenRocketButWhereStated/CondGravityConstant  # GetParam() = cond: gravity constant
Table/NonFiniteConditions.
  AreNotApplied/LaunchrodlengthNaN  # GetParam() = (launchrodlength, 0)
Typed/0.  # TypeParam = int
  Works
Sizes/ObjectSize.
  Holds/Eight  # GetParam() = an 8-byte object, 4-byte objects
  Fits/Eight  # GetParam() = an 8-byte object, 4-byte objects
  Holds/Colour  # GetParam() = colour 0xFF8800
  Holds/Quoted  # GetParam() = \"trapezoid.png\"
Sizes/OtherSize.
  Holds/Eight  # GetParam() = an 8-byte object, 4-byte objects")
lint_plant_test(clean-listing ctest-names)
lint_plant(bytes listing.txt "Probe/GravityElements.\r
  LoadAsInOpenRocketButWhereStated/CondGravityConstant  # GetParam() = cond: gravity constant\r
  LoadAsInOpenRocketButWhereStated/ExtSpherical  # GetParam() = 88-byte object <16-00 00-00 00-00 00-00 26-03 B8-03 00-00 00-00 9A-00 00-00 00-00 00-00 3D-03 B8-03 00-00 00-00 45-00 00-00 00-00 00-00>\r")
lint_plant_test(bytes ctest-names
    "Probe/GravityElements\\.LoadAsInOpenRocketButWhereStated/ExtSpherical: GetParam\\(\\) = 88-byte object <16-00 00-00")
lint_plant(tuple listing.txt "Table/NonFiniteConditions.
  AreNotApplied/LaunchrodlengthNaN  # GetParam() = (128-byte object <0F-00 00-00 00-00 00-00>, 0)")
lint_plant_test(tuple ctest-names
    "Table/NonFiniteConditions\\.AreNotApplied/LaunchrodlengthNaN: GetParam\\(\\) = \\(128-byte object <0F-00")
lint_plant(address listing.txt "Pointers/Holder.
  Holds/Null  # GetParam() = (0x55d4c8a0b2c0, 3)")
lint_plant_test(address ctest-names
    "Pointers/Holder\\.Holds/Null: GetParam\\(\\) = \\(0x55d4c8a0b2c0, 3\\) \\(an address")
lint_plant(duplicate listing.txt "Sizes/ObjectSize.
  Holds/First  # GetParam() = eight
  DISABLED_Holds/Second  # GetParam() = eight")
lint_plant_test(duplicate ctest-names
    "Sizes/ObjectSize\\.DISABLED_Holds/Second: GetParam\\(\\) = eight \\(the ctest name of Sizes/ObjectSize\\.Holds/First")
lint_plant(hash listing.txt "Cases/Numbered.
  Loads/Second  # GetParam() = case #2")
lint_plant_test(hash ctest-names
    "Cases/Numbered\\.Loads/Second: GetParam\\(\\) = case #2 \\(a '.', '#' or backslash")
lint_plant(backslash listing.txt "Cases/Paths.
  Loads/Windows  # GetParam() = C:\\cases")
lint_plant_test(backslash ctest-names
    "Cases/Paths\\.Loads/Windows: GetParam\\(\\) = C:.cases \\(a '.', '#' or backslash")
# A listing without any parameterised test fails the lint, as a program whose listing the lint could no longer read
# would; so does a test program that is not there (the real lints name a built program).
lint_plant(unparameterised listing.txt "SimulationOptions.
  DefaultsAreOpenRockets")
add_test(NAME lint.ctest-names-catches-unparameterised
    COMMAND ${CMAKE_COMMAND} -DLISTING=${plants}/unparameterised/listing.txt
        -P ${PROJECT_SOURCE_DIR}/cmake/CheckCtestNames.cmake)
set_tests_properties(lint.ctest-names-catches-unparameterised PROPERTIES LABELS lint
    PASS_REGULAR_EXPRESSION "CMake Error.*lint\\.ctest-names: no parameterised test listed by listing\\.txt")
add_test(NAME lint.ctest-names-catches-no-program
    COMMAND ${CMAKE_COMMAND} -DPROGRAM=${plants}/no-program/QtRocket_no_tests
        -P ${PROJECT_SOURCE_DIR}/cmake/CheckCtestNames.cmake)
set_tests_properties(lint.ctest-names-catches-no-program PROPERTIES LABELS lint
    PASS_REGULAR_EXPRESSION "CMake Error.*lint\\.ctest-names: no test program at.*QtRocket_no_tests")
