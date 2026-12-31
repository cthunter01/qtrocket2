# The proof of the Windows package (included by packaging/ProvePackage.cmake): one .zip with both programs. Every test
# here must hold on a fresh Windows, which GitHub's machines are not: they have Microsoft's C++ runtime. So the check of
# the imports decides whether a DLL is missing, and the starts show the rest.
find_package_file(zip "QtRocket-[0-9]*.zip")

# Unpacked where a user might: a path with a space and with letters of two other alphabets.
set(root "${WORK_DIR}/Größe 測試")
file(MAKE_DIRECTORY "${root}")
file(ARCHIVE_EXTRACT INPUT "${zip}" DESTINATION "${root}")

# The version of the source tree, which the packages come from.
file(STRINGS "${source_dir}/CMakeLists.txt" version REGEX "^project[(][A-Za-z]+ VERSION [0-9.]+" LIMIT_COUNT 1)
string(REGEX REPLACE "^.* VERSION ([0-9.]+).*$" "\\1" version "${version}")

# prove_read_me(<what> <file>)
# The file is packaging/windows/READ ME FIRST.txt.in with the version in it, line ends and all.
function(prove_read_me what file)
    set(PROJECT_VERSION "${version}")
    set(expected "${WORK_DIR}/expected.txt")
    configure_file("${source_dir}/packaging/windows/READ ME FIRST.txt.in" "${expected}" @ONLY NEWLINE_STYLE CRLF)
    if(NOT EXISTS "${file}")
        proof_failed("${what}: ${file} is not there")
        return()
    endif()
    file(SHA256 "${expected}" expected_hash)
    file(SHA256 "${file}" packed_hash)
    file(READ "${file}" text)
    if(NOT packed_hash STREQUAL expected_hash)
        proof_failed("${what}: ${file} is not packaging/windows/READ ME FIRST.txt.in with the version ${version}")
    elseif(NOT text MATCHES " ${version} for Windows" OR text MATCHES "@")
        proof_failed("${what}: ${file} does not name the version ${version}, or a name between two @ is left in it")
    else()
        proof_passed("${what}: the text, with the version ${version}")
    endif()
endfunction()

prove_data("zip" "${root}/share/QtRocket")
prove_read_me("zip: READ ME FIRST.txt" "${root}/READ ME FIRST.txt")
prove_files("zip" "${root}" bin/QtRocket.exe bin/QtRocket_cli.exe
    share/doc/QtRocket/LICENSE share/doc/QtRocket/NOTICE share/doc/QtRocket/README.md share/doc/rocketplot/LICENSE
    share/doc/QtRocket/LGPL-3.0.txt share/doc/QtRocket/QT-THIRD-PARTY-NOTICES.txt)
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
foreach(program QtRocket QtRocket_cli)
    prove_command("zip: the icon, version and manifest of ${program}.exe" "${POWERSHELL}" -NoProfile
        -ExecutionPolicy Bypass -File "${CMAKE_CURRENT_LIST_DIR}/check-resources.ps1"
        -Program "${root}/bin/${program}.exe" -Version "${version}")
endforeach()

# Only Windows' own folders on PATH: a compiler's or another program's DLLs there would hide that one is missing.
file(TO_CMAKE_PATH "$ENV{SystemRoot}" windows_directory)
set(ENV{PATH} "$ENV{SystemRoot}\\System32;$ENV{SystemRoot}")
prove_tool("zip: tool" "${root}/bin/QtRocket_cli.exe" "${root}/share/QtRocket")
prove_gui_version("zip: program" "${root}/bin/QtRocket.exe")
# The offscreen platform looks for fonts beside Qt, where the package has none.
prove_gui_start("zip: start offscreen" "${root}/bin/QtRocket.exe"
    QT_QPA_PLATFORM=offscreen QT_QPA_FONTDIR=${windows_directory}/Fonts)
prove_user_start("zip: start on the desktop" "${root}/bin/QtRocket.exe")

# What passes here says nothing about these. The variable is for the last line of the proof (ProvePackage.cmake).
set(proved_3d_view "not tried, as it needs OpenGL 3.2, which GitHub's Windows machines do not have")
message(NOTICE "        Not tried: what only a person sees, Windows' questions about a downloaded program and the look of the "
               "icon and of the window")
