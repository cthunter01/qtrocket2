# The proof of the macOS packages (included by packaging/ProvePackage.cmake): the disk image with QtRocket.app and the
# command-line tool's archive, both for Apple's and Intel's processors.
set(oldest_macos 14.4)

# prove_binaries(<what> <directory>)
# Every program and library below the directory holds both processors' code, runs on the oldest system, and names no
# library outside the bundle but the system's own.
function(prove_binaries what directory)
    file(GLOB_RECURSE files LIST_DIRECTORIES false "${directory}/*")
    set(count 0)
    set(problems "")
    foreach(file IN LISTS files)
        if(IS_SYMLINK "${file}")
            continue()   # a framework's links to its one library
        endif()
        execute_process(COMMAND /usr/bin/lipo -archs "${file}"
            RESULT_VARIABLE result OUTPUT_VARIABLE architectures ERROR_QUIET OUTPUT_STRIP_TRAILING_WHITESPACE)
        if(NOT result STREQUAL "0")
            continue()   # no program and no library
        endif()
        math(EXPR count "${count} + 1")
        if(NOT architectures MATCHES "arm64" OR NOT architectures MATCHES "x86_64")
            string(APPEND problems "\n          ${file} is for ${architectures} only")
        endif()
        execute_process(COMMAND /usr/bin/otool -L "${file}" OUTPUT_VARIABLE output)
        string(REGEX MATCHALL "\n\t[^\n]+ \\(compatibility" lines "${output}")
        foreach(line IN LISTS lines)
            string(REGEX REPLACE "^\n\t(.+) \\(compatibility$" "\\1" library "${line}")
            if(NOT library MATCHES "^(@rpath|@executable_path|@loader_path|/usr/lib|/System/Library)/")
                string(APPEND problems "\n          ${file} needs ${library}")
            endif()
        endforeach()
        execute_process(COMMAND /usr/bin/otool -l "${file}" OUTPUT_VARIABLE output)
        string(REGEX MATCHALL "minos [0-9.]+" lines "${output}")
        foreach(line IN LISTS lines)
            string(REPLACE "minos " "" minimum "${line}")
            if(minimum VERSION_GREATER oldest_macos)
                string(APPEND problems "\n          ${file} needs macOS ${minimum}")
            endif()
        endforeach()
    endforeach()
    if(count GREATER 0 AND problems STREQUAL "")
        proof_passed("${what}: ${count} programs and libraries for both processors and macOS ${oldest_macos}")
    else()
        proof_failed("${what}: ${count} programs and libraries, and:${problems}")
    endif()
endfunction()

find_package_file(disk_image "QtRocket-[0-9]*.dmg")
find_package_file(tool_archive "QtRocket-cli-*.tar.gz")

# As a user does: open the image, copy the program out, close the image.
set(volume "${WORK_DIR}/volume")
file(MAKE_DIRECTORY "${volume}")
execute_process(COMMAND /usr/bin/hdiutil attach -readonly -nobrowse -noautoopen -mountpoint "${volume}" "${disk_image}"
    RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE output)
if(NOT result STREQUAL "0")
    message(FATAL_ERROR "hdiutil attach: ${result}\n${output}")
endif()
file(MAKE_DIRECTORY "${WORK_DIR}/Applications")
execute_process(COMMAND /usr/bin/ditto "${volume}/QtRocket.app" "${WORK_DIR}/Applications/QtRocket.app"
    RESULT_VARIABLE copied ERROR_VARIABLE output)
execute_process(COMMAND /usr/bin/hdiutil detach "${volume}" -force OUTPUT_QUIET ERROR_QUIET)
if(NOT copied STREQUAL "0")
    message(FATAL_ERROR "The disk image has no QtRocket.app that can be copied: ${output}")
endif()
set(app "${WORK_DIR}/Applications/QtRocket.app")
file(ARCHIVE_EXTRACT INPUT "${tool_archive}" DESTINATION "${WORK_DIR}")
get_filename_component(tool_name "${tool_archive}" NAME)
string(REGEX REPLACE "[.]tar[.]gz$" "" tool_name "${tool_name}")
set(tool "${WORK_DIR}/${tool_name}")

# Where the bundle's data is (packaging/macos/Target.cmake).
set(bundled_data "${app}/Contents/Resources/QtRocket")
prove_data("app" "${bundled_data}")
prove_files("app" "${app}/Contents" Info.plist Resources/licenses/LICENSE Resources/licenses/NOTICE
    Resources/licenses/README.md Resources/licenses/rocketplot-LICENSE)
# Qt starts without most of its plugins and says nothing: the look of macOS, JPEG and GIF pictures (textures, decals). qsvg
# is there too, as macdeployqt cannot leave it out (Package.cmake).
prove_files("app: Qt's plugins" "${app}/Contents/PlugIns" platforms/libqcocoa.dylib styles/libqmacstyle.dylib
    imageformats/libqgif.dylib imageformats/libqjpeg.dylib)
# macdeployqt says nothing when the signing failed, and macOS then calls the program damaged.
prove_command("app: the signature" /usr/bin/codesign --verify --deep --strict --verbose=2 "${app}")
prove_binaries("app" "${app}")
prove_data("tool" "${tool}/share/QtRocket")
prove_files("tool" "${tool}" share/doc/QtRocket/LICENSE share/doc/QtRocket/NOTICE share/doc/QtRocket/README.md)
# Both halves, for either processor: codesign looks at all that are there.
prove_command("tool: the signature" /usr/bin/codesign --verify --strict --verbose=2 "${tool}/bin/QtRocket_cli")
prove_binaries("tool" "${tool}/bin")

prove_tool("tool" "${tool}/bin/QtRocket_cli" "${tool}/share/QtRocket")
prove_tool("app: tool" "${app}/Contents/MacOS/QtRocket_cli" "${bundled_data}")
# As the tool of a bundle is put on PATH.
file(CREATE_LINK "${app}/Contents/MacOS/QtRocket_cli" "${WORK_DIR}/QtRocket_cli" SYMBOLIC)
prove_tool("app: tool through a link" "${WORK_DIR}/QtRocket_cli" "${bundled_data}")

prove_gui_version("app" "${app}/Contents/MacOS/QtRocket")
prove_gui_start("app: start on the desktop" "${app}/Contents/MacOS/QtRocket")
