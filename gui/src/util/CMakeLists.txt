# GUI area util: helpers every other area may use (ownership, strings, icons, services and the like).
# Each source with its header (${gui_include_dir}/util/X.h): AUTOMOC reads only the headers listed here.
target_sources(QtRocket_gui PRIVATE
    BugReportText.cpp ${gui_include_dir}/util/BugReportText.h
    BuildInfo.cpp ${gui_include_dir}/util/BuildInfo.h
    CaliperColors.cpp ${gui_include_dir}/util/CaliperColors.h
    ColorConversion.cpp ${gui_include_dir}/util/ColorConversion.h
    ColorSchemeRequest.cpp ${gui_include_dir}/util/ColorSchemeRequest.h
    ComponentIcons.cpp ${gui_include_dir}/util/ComponentIcons.h
    ${gui_include_dir}/util/CsvOptionValues.h
    CustomFinImporter.cpp ${gui_include_dir}/util/CustomFinImporter.h
    DecalEditor.cpp ${gui_include_dir}/util/DecalEditor.h
    ${gui_include_dir}/util/DecalFileWatcher.h
    DefaultSurfaceFormat.cpp ${gui_include_dir}/util/DefaultSurfaceFormat.h
    DesignImageReader.cpp ${gui_include_dir}/util/DesignImageReader.h
    DesignScaling.cpp ${gui_include_dir}/util/DesignScaling.h
    EditorCommandLine.cpp ${gui_include_dir}/util/EditorCommandLine.h
    EnumText.cpp ${gui_include_dir}/util/EnumText.h
    ${gui_include_dir}/util/ExternalLauncher.h
    FileNames.cpp ${gui_include_dir}/util/FileNames.h
    Guard.cpp ${gui_include_dir}/util/Guard.h
    ${gui_include_dir}/util/GuiServices.h
    Icons.cpp ${gui_include_dir}/util/Icons.h
    LandingDispersionAnalysisCache.cpp ${gui_include_dir}/util/LandingDispersionAnalysisCache.h
    LicenseTexts.cpp ${gui_include_dir}/util/LicenseTexts.h
    ${gui_include_dir}/util/MakeChild.h
    MemoryPlotDefaults.cpp ${gui_include_dir}/util/MemoryPlotDefaults.h
    MenuText.cpp ${gui_include_dir}/util/MenuText.h
    OptimizationText.cpp ${gui_include_dir}/util/OptimizationText.h
    PersonalPaths.cpp ${gui_include_dir}/util/PersonalPaths.h
    ${gui_include_dir}/util/PlotDefaults.h
    PollingDecalFileWatcher.cpp ${gui_include_dir}/util/PollingDecalFileWatcher.h
    PollingSimulationExecutor.cpp ${gui_include_dir}/util/PollingSimulationExecutor.h
    ${gui_include_dir}/util/PreferencesOpener.h
    ${gui_include_dir}/util/PreferencesTab.h
    QtStrings.cpp ${gui_include_dir}/util/QtStrings.h
    SimulationBatch.cpp ${gui_include_dir}/util/SimulationBatch.h
    ${gui_include_dir}/util/SimulationDialogs.h
    ${gui_include_dir}/util/SimulationExecutor.h
    SimulationIcons.cpp ${gui_include_dir}/util/SimulationIcons.h
    SimulationStatusColors.cpp ${gui_include_dir}/util/SimulationStatusColors.h
    SimulationStatusText.cpp ${gui_include_dir}/util/SimulationStatusText.h
    StartupTimes.cpp ${gui_include_dir}/util/StartupTimes.h
    SvgIconEngine.cpp ${gui_include_dir}/util/SvgIconEngine.h
    SystemInformation.cpp ${gui_include_dir}/util/SystemInformation.h
    TableSortKeys.cpp ${gui_include_dir}/util/TableSortKeys.h
    TemporaryFiles.cpp ${gui_include_dir}/util/TemporaryFiles.h
    TextureCreationService.cpp ${gui_include_dir}/util/TextureCreationService.h
    ThemeColors.cpp ${gui_include_dir}/util/ThemeColors.h
    ${gui_include_dir}/util/ThemeController.h
    ThemePalettes.cpp ${gui_include_dir}/util/ThemePalettes.h
    UserPrompts.cpp ${gui_include_dir}/util/UserPrompts.h
    ${gui_include_dir}/util/View3DAvailability.h
    View3DBackend.cpp ${gui_include_dir}/util/View3DBackend.h
    ${gui_include_dir}/util/View3DFrame.h
    ${gui_include_dir}/util/View3DSurface.h
    ${gui_include_dir}/util/View3DSurfaceHost.h
    WaitCursor.cpp ${gui_include_dir}/util/WaitCursor.h
)
# How the program is packaged and its build type (the top-level CMakeLists.txt) go to the one file that reads them.
set_source_files_properties(BuildInfo.cpp TARGET_DIRECTORY QtRocket_gui PROPERTIES
    COMPILE_DEFINITIONS "QTROCKET_PACKAGED_AS=\"${QTROCKET_PACKAGED_AS}\";QTROCKET_BUILD_TYPE=\"$<CONFIG>\"")
