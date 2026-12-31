# The proof of the Windows package (included by packaging/ProvePackage.cmake): one .zip with both programs. Every test
# here must hold on a fresh Windows, which GitHub's machines are not: they have Microsoft's C++ runtime. So the check of
# the imports decides whether a DLL is missing, and the starts show the rest.
find_package_file(zip "QtRocket-[0-9]*.zip")

# Unpacked where a user might: a path with a space and with letters of two other alphabets.
set(root "${WORK_DIR}/Größe 測試")
file(MAKE_DIRECTORY "${root}")
file(ARCHIVE_EXTRACT INPUT "${zip}" DESTINATION "${root}")

prove_data("zip" "${root}/share/QtRocket")
prove_files("zip" "${root}" bin/QtRocket.exe bin/QtRocket_cli.exe
    share/doc/QtRocket/LICENSE share/doc/QtRocket/NOTICE share/doc/QtRocket/README.md share/doc/rocketplot/LICENSE)
# Qt starts without most of its plugins and says nothing: the look of Windows, JPEG and GIF pictures (textures, decals). Not
# qsvg: Package.cmake. A Qt without Qt6Core.dll is linked into the program, its plugins too (build-qt.ps1 -Mode static); if
# the DLL is only missing, the next check says so.
if(EXISTS "${root}/bin/Qt6Core.dll")
    prove_files("zip: Qt's plugins" "${root}/plugins" platforms/qoffscreen.dll platforms/qwindows.dll
        styles/qmodernwindowsstyle.dll imageformats/qgif.dll imageformats/qico.dll imageformats/qjpeg.dll
        iconengines/qsvgicon.dll)
else()
    message(NOTICE "        no Qt6Core.dll: Qt's plugins cannot be looked for")
endif()
prove_absent("zip" "${root}" "*qsvg.*")
find_program(POWERSHELL NAMES pwsh powershell REQUIRED)
prove_command("zip: the DLLs its programs and DLLs need" "${POWERSHELL}" -NoProfile -ExecutionPolicy Bypass
    -File "${CMAKE_CURRENT_LIST_DIR}/check-imports.ps1" -Folder "${root}")

# Only Windows' own folders on PATH: a compiler's or another program's DLLs there would hide that one is missing.
file(TO_CMAKE_PATH "$ENV{SystemRoot}" windows_directory)
set(ENV{PATH} "$ENV{SystemRoot}\\System32;$ENV{SystemRoot}")
prove_tool("zip: tool" "${root}/bin/QtRocket_cli.exe" "${root}/share/QtRocket")
prove_gui_version("zip: program" "${root}/bin/QtRocket.exe")
# The offscreen platform looks for fonts beside Qt, where the package has none.
prove_gui_start("zip: start offscreen" "${root}/bin/QtRocket.exe"
    QT_QPA_PLATFORM=offscreen QT_QPA_FONTDIR=${windows_directory}/Fonts)
prove_gui_start("zip: start on the desktop" "${root}/bin/QtRocket.exe")
