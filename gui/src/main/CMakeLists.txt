# GUI area main: the main windows, their menus, actions and undo, the file operations.
# Each source with its header (${gui_include_dir}/main/X.h): AUTOMOC reads only the headers listed here.
target_sources(QtRocket_gui PRIVATE
    ComponentAddButtons.cpp ${gui_include_dir}/main/ComponentAddButtons.h
    ComponentButton.cpp ${gui_include_dir}/main/ComponentButton.h
    ComponentAnalysisRequests.cpp ${gui_include_dir}/main/ComponentAnalysisRequests.h
    ComponentEditing.cpp ${gui_include_dir}/main/ComponentEditing.h
    ConfigDialogRequests.cpp ${gui_include_dir}/main/ConfigDialogRequests.h
    CustomExpressionRequests.cpp ${gui_include_dir}/main/CustomExpressionRequests.h
    DecalExport.cpp ${gui_include_dir}/main/DecalExport.h
    DesignPanel.cpp ${gui_include_dir}/main/DesignPanel.h
    DesignSaveFlow.cpp ${gui_include_dir}/main/DesignSaveFlow.h
    DocumentFileOperations.cpp ${gui_include_dir}/main/DocumentFileOperations.h
    ExampleDesigns.cpp ${gui_include_dir}/main/ExampleDesigns.h
    ExampleDesignsMenu.cpp ${gui_include_dir}/main/ExampleDesignsMenu.h
    MainMenus.cpp ${gui_include_dir}/main/MainMenus.h
    MainWindow.cpp ${gui_include_dir}/main/MainWindow.h
    OpenRocketClipboard.cpp ${gui_include_dir}/main/OpenRocketClipboard.h
    OptimizationRequests.cpp ${gui_include_dir}/main/OptimizationRequests.h
    PrintDesignInfo.cpp ${gui_include_dir}/main/PrintDesignInfo.h
    PrintRequests.cpp ${gui_include_dir}/main/PrintRequests.h
    RecentFiles.cpp ${gui_include_dir}/main/RecentFiles.h
    RecentFilesMenu.cpp ${gui_include_dir}/main/RecentFilesMenu.h
    RocketActions.cpp ${gui_include_dir}/main/RocketActions.h
    RockSimExport.cpp ${gui_include_dir}/main/RockSimExport.h
    RockSimExportRequests.cpp ${gui_include_dir}/main/RockSimExportRequests.h
    SaveFileNames.cpp ${gui_include_dir}/main/SaveFileNames.h
    SplitPane.cpp ${gui_include_dir}/main/SplitPane.h
    SvgExport.cpp ${gui_include_dir}/main/SvgExport.h
    SvgExportRequests.cpp ${gui_include_dir}/main/SvgExportRequests.h
    UndoRedoActions.cpp ${gui_include_dir}/main/UndoRedoActions.h
    WidgetUserPrompts.cpp ${gui_include_dir}/main/WidgetUserPrompts.h
    ${gui_include_dir}/main/WindowEstimate.h
    WindowManager.cpp ${gui_include_dir}/main/WindowManager.h
)
