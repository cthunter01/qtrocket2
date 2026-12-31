# The proof of the Linux packages (included by packaging/ProvePackage.cmake): the AppImage and the command-line tool's
# archive. start-clean.sh prepares a clean container for it.
#
#   -DDISPLAYS=<list>  where to start the program besides offscreen: xcb (the X server DISPLAY names) and wayland (the
#                      compositor WAYLAND_DISPLAY names); by default those whose variable is set.

# Every library that a file below the directory names is found, by the loader of this very system.
function(prove_libraries what directory)
    file(GLOB_RECURSE files LIST_DIRECTORIES false "${directory}/*.so" "${directory}/*.so.*" "${directory}/bin/*")
    set(problems "")
    foreach(file IN LISTS files)
        execute_process(COMMAND ldd "${file}" OUTPUT_VARIABLE output ERROR_VARIABLE output)
        string(REGEX MATCHALL "[^\n]*not found[^\n]*" lines "${output}")
        foreach(line IN LISTS lines)
            string(STRIP "${line}" line)
            string(APPEND problems "\n          ${line} (${file})")
        endforeach()
    endforeach()
    list(LENGTH files count)
    if(count GREATER 0 AND problems STREQUAL "")
        proof_passed("${what}: every library of ${count} files is found")
    else()
        proof_failed("${what}: ${count} files, and not found:${problems}")
    endif()
endfunction()

# prove_licences(<what> <documents directory> <library directory>)
# Qt's licence and notices, and the licences of all that the AppImage brings along besides Qt: the texts of
# packaging/licenses/appimage, whose index README.txt names every library that is not Qt's.
function(prove_licences what documents libraries)
    set(licenses "${source_dir}/packaging/licenses")
    file(GLOB texts RELATIVE "${licenses}" "${licenses}/appimage/*.txt")
    prove_files("${what}: the licences of its parts" "${documents}" LGPL-3.0.txt QT-THIRD-PARTY-NOTICES.txt
        ${texts})
    set(index "")
    if(EXISTS "${documents}/appimage/README.txt")
        file(READ "${documents}/appimage/README.txt" index)
    endif()
    file(GLOB files RELATIVE "${libraries}" "${libraries}/*.so*")
    list(FILTER files EXCLUDE REGEX "^libQt6")
    # By the name others ask for: libicuuc.so.73, a link to libicuuc.so.73.2 beside it.
    list(TRANSFORM files REPLACE "^(lib[^.]+[.]so[.][0-9]+)[.].*$" "\\1")
    list(REMOVE_DUPLICATES files)
    set(unnamed "")
    foreach(file IN LISTS files)
        string(FIND "${index}" "${file}" position)
        if(position EQUAL -1)
            list(APPEND unnamed "${file}")
        endif()
    endforeach()
    list(LENGTH files count)
    list(JOIN unnamed ", " unnamed)
    if(count GREATER 0 AND unnamed STREQUAL "")
        proof_passed("${what}: appimage/README.txt names each of the ${count} libraries that are not Qt's")
    else()
        proof_failed("${what}: ${count} libraries that are not Qt's, and appimage/README.txt does not name: ${unnamed}")
    endif()
endfunction()

find_package_file(appimage "QtRocket-[0-9]*.AppImage")
find_package_file(tool_archive "QtRocket-cli-*.tar.gz")

# A container has no FUSE to mount the AppImage with, so it is unpacked by its own start program.
file(COPY "${appimage}" DESTINATION "${WORK_DIR}" FILE_PERMISSIONS OWNER_READ OWNER_WRITE OWNER_EXECUTE)
get_filename_component(appimage_name "${appimage}" NAME)
execute_process(COMMAND "${WORK_DIR}/${appimage_name}" --appimage-extract WORKING_DIRECTORY "${WORK_DIR}"
    RESULT_VARIABLE result OUTPUT_QUIET ERROR_VARIABLE errors)
set(root "${WORK_DIR}/squashfs-root")
if(NOT result STREQUAL "0" OR NOT IS_DIRECTORY "${root}/usr")
    message(FATAL_ERROR "${appimage_name} --appimage-extract: ${result}\n${errors}")
endif()
file(ARCHIVE_EXTRACT INPUT "${tool_archive}" DESTINATION "${WORK_DIR}")
get_filename_component(tool_name "${tool_archive}" NAME)
string(REGEX REPLACE "[.]tar[.]gz$" "" tool_name "${tool_name}")
set(tool "${WORK_DIR}/${tool_name}")

# The files of the desktop, each named after the program's identifier, which the entry at the AppImage's top shows.
file(GLOB entries RELATIVE "${root}" "${root}/*.desktop")
if(NOT entries MATCHES "^([^;]+)[.]desktop$")
    message(FATAL_ERROR "${appimage_name} has not one desktop entry at its top, but: ${entries}")
endif()
set(application_id "${CMAKE_MATCH_1}")

set(licences share/doc/QtRocket/LICENSE share/doc/QtRocket/NOTICE share/doc/QtRocket/README.md)
prove_data("AppImage" "${root}/usr/share/QtRocket")
prove_files("AppImage" "${root}/usr" ${licences} share/doc/rocketplot/LICENSE)
prove_licences("AppImage" "${root}/usr/share/doc/QtRocket" "${root}/usr/lib")
prove_files("AppImage: the desktop's files" "${root}" ${application_id}.desktop ${application_id}.png .DirIcon
    usr/share/applications/${application_id}.desktop usr/share/metainfo/${application_id}.metainfo.xml
    usr/share/mime/packages/${application_id}.xml
    usr/share/icons/hicolor/16x16/apps/${application_id}.png usr/share/icons/hicolor/48x48/apps/${application_id}.png
    usr/share/icons/hicolor/64x64/apps/${application_id}.png usr/share/icons/hicolor/128x128/apps/${application_id}.png
    usr/share/icons/hicolor/256x256/apps/${application_id}.png)
prove_libraries("AppImage" "${root}/usr")
# Qt starts without most of its plugins and says nothing. The lines: the platforms; the 3D view's OpenGL on X11 and on
# Wayland; a window and its frame on Wayland; JPEG and GIF pictures (textures, decals); the desktop's file dialogs; dead
# keys and input methods. Not qsvg: Package.cmake.
prove_files("AppImage: Qt's plugins" "${root}/usr/plugins"
    platforms/libqoffscreen.so platforms/libqwayland.so platforms/libqxcb.so
    xcbglintegrations/libqxcb-egl-integration.so xcbglintegrations/libqxcb-glx-integration.so
    wayland-graphics-integration-client/libqt-plugin-wayland-egl.so
    wayland-shell-integration/libxdg-shell.so wayland-decoration-client/libbradient.so
    imageformats/libqgif.so imageformats/libqjpeg.so
    platformthemes/libqxdgdesktopportal.so
    platforminputcontexts/libcomposeplatforminputcontextplugin.so
    platforminputcontexts/libibusplatforminputcontextplugin.so)
prove_absent("AppImage" "${root}/usr" "*qsvg.*")
prove_data("tool" "${tool}/share/QtRocket")
prove_files("tool" "${tool}" ${licences})
prove_libraries("tool" "${tool}")

prove_tool("tool" "${tool}/bin/QtRocket_cli" "${tool}/share/QtRocket")

# AppRun is a link to the program.
prove_gui_version("AppImage" "${root}/AppRun")
prove_gui_start("AppImage: start offscreen" "${root}/AppRun" QT_QPA_PLATFORM=offscreen)
# The file itself, as on a system without FUSE: its start program unpacks it into TMPDIR and starts the program. It is to
# remove what it unpacked, but the release 20251108 leaves it there.
prove_gui_start("AppImage: start of the file offscreen" "${WORK_DIR}/${appimage_name}" QT_QPA_PLATFORM=offscreen
    APPIMAGE_EXTRACT_AND_RUN=1 TMPDIR=${WORK_DIR})
if(NOT DEFINED DISPLAYS)
    set(DISPLAYS "")
    if(NOT "$ENV{DISPLAY}" STREQUAL "")
        list(APPEND DISPLAYS xcb)
    endif()
    if(NOT "$ENV{WAYLAND_DISPLAY}" STREQUAL "")
        list(APPEND DISPLAYS wayland)
    endif()
endif()
place_glprobe(glprobe "${root}/usr/bin")
# Each platform by its name, and then unnamed and with the splash, as a user starts the program: Qt picks the platform by
# the session.
set(x11_display "$ENV{DISPLAY}")
set(wayland_display "$ENV{WAYLAND_DISPLAY}")
foreach(platform IN LISTS DISPLAYS)
    unset(ENV{DISPLAY})
    unset(ENV{WAYLAND_DISPLAY})
    if(platform STREQUAL "xcb")
        set(ENV{DISPLAY} "${x11_display}")
        set(ENV{XDG_SESSION_TYPE} x11)
    else()
        set(ENV{WAYLAND_DISPLAY} "${wayland_display}")
        set(ENV{XDG_SESSION_TYPE} wayland)
    endif()
    prove_gui_start("AppImage: start on ${platform}" "${root}/AppRun" QT_QPA_PLATFORM=${platform})
    prove_user_start("AppImage: start on the ${platform} session" "${root}/AppRun")
    if(glprobe)
        prove_opengl("AppImage: OpenGL on ${platform}" "${glprobe}" ${platform} QT_QPA_PLATFORM=${platform})
        prove_opengl("AppImage: OpenGL on the ${platform} session" "${glprobe}" ${platform})
    endif()
endforeach()
if(glprobe AND DISPLAYS)
    list(JOIN DISPLAYS " and " platforms)
    set(proved_3d_view "not opened, but Qt draws with OpenGL in a window, on ${platforms}")
endif()
