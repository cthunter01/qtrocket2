# GUI area 2, settings: the preferences stored with QSettings and the GUI's own preference keys.
# Each source with its header (${gui_include_dir}/settings/X.h): AUTOMOC reads only the headers listed here.
target_sources(QtRocket_gui PRIVATE
    CsvOptionPreferences.cpp ${gui_include_dir}/settings/CsvOptionPreferences.h
    DecalEditorPreferences.cpp ${gui_include_dir}/settings/DecalEditorPreferences.h
    ${gui_include_dir}/settings/GuiPreferenceKeys.h
    PrintSettingsPreferences.cpp ${gui_include_dir}/settings/PrintSettingsPreferences.h
    SettingsPreferences.cpp ${gui_include_dir}/settings/SettingsPreferences.h
    TableUiPreferences.cpp ${gui_include_dir}/settings/TableUiPreferences.h
    UiPreferences.cpp ${gui_include_dir}/settings/UiPreferences.h
    WindowGeometry.cpp ${gui_include_dir}/settings/WindowGeometry.h
)
