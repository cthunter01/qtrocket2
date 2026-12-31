# The proof of the macOS packages (included by packaging/ProvePackage.cmake): the disk image with QtRocket.app and the
# command-line tool's archive, both for Apple's and Intel's processors.
#
# What it leaves in the variable proved_3d_view, for the last line of the proof: what of the 3D view was tried. No start
# here opens it.
set(oldest_macos 14.4)
file(STRINGS "${source_dir}/CMakeLists.txt" application_id REGEX "^set[(]QTROCKET_APPLICATION_ID [^)]+[)]")
string(REGEX REPLACE "^set[(]QTROCKET_APPLICATION_ID ([^)]+)[)].*$" "\\1" application_id "${application_id}")

# note(<text>)
# Something worth knowing that fails nothing: it stands in the log only.
function(note text)
    string(STRIP "${text}" text)
    string(REPLACE "\n" "\n          " text "${text}")
    message(NOTICE "note    ${text}")
endfunction()

# prove_names(<what> <directory> <name>...)
# The directory holds these files and directories and no other one. The hidden ones macOS makes on a volume do not
# count.
function(prove_names what directory)
    file(GLOB found LIST_DIRECTORIES true RELATIVE "${directory}" "${directory}/*")
    list(FILTER found EXCLUDE REGEX "^[.](DS_Store|fseventsd|Spotlight-V100|TemporaryItems|Trashes)$")
    list(SORT found)
    set(expected ${ARGN})
    list(SORT expected)
    list(JOIN found ", " found)
    list(JOIN expected ", " expected)
    if(found STREQUAL expected)
        proof_passed("${what}: ${expected}")
    else()
        proof_failed("${what}: ${directory} holds ${found}, expected ${expected}")
    endif()
endfunction()

# prove_same_file(<what> <file> <expected file>)
function(prove_same_file what file expected)
    execute_process(COMMAND "${CMAKE_COMMAND}" -E compare_files "${file}" "${expected}"
        RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE output)
    if(result STREQUAL "0")
        proof_passed("${what}")
    else()
        proof_failed("${what}: ${file} is not ${expected}\n${output}")
    endif()
endfunction()

# prove_info_plist(<what> <Info.plist> <version>)
# The values macOS goes by, and that no placeholder is left. An expected line is the way to the value, the keys and the
# positions in the arrays with a comma between them, then the value.
function(prove_info_plist what file version)
    file(STRINGS "${source_dir}/NOTICE" copyright REGEX "^Copyright [(]C[)] " LIMIT_COUNT 1)
    execute_process(COMMAND /usr/bin/plutil -convert json -o - "${file}"
        RESULT_VARIABLE result OUTPUT_VARIABLE json ERROR_VARIABLE error)
    if(NOT result STREQUAL "0")
        proof_failed("${what}: plutil cannot read ${file}: ${result}\n${error}")
        return()
    endif()
    set(problems "")
    foreach(line IN ITEMS
            "CFBundlePackageType=APPL"
            "CFBundleName=QtRocket"
            "CFBundleExecutable=QtRocket"
            "CFBundleIdentifier=${application_id}"
            "CFBundleVersion=${version}"
            "CFBundleShortVersionString=${version}"
            "LSMinimumSystemVersion=${oldest_macos}"
            "NSHumanReadableCopyright=${copyright}"
            "CFBundleIconFile=QtRocket.icns"
            "NSPrincipalClass=NSApplication"
            "NSHighResolutionCapable=ON"   # string(JSON) says ON for true
            "CFBundleDocumentTypes,0,CFBundleTypeRole=Editor"
            "CFBundleDocumentTypes,0,LSHandlerRank=Alternate"
            "CFBundleDocumentTypes,0,LSItemContentTypes,0=info.openrocket.ork"
            "UTImportedTypeDeclarations,0,UTTypeIdentifier=info.openrocket.ork"
            "UTImportedTypeDeclarations,0,UTTypeTagSpecification,public.filename-extension,0=ork")
        string(REGEX MATCH "^([^=]+)=(.*)$" unused "${line}")
        set(expected "${CMAKE_MATCH_2}")
        string(REPLACE "," ";" way "${CMAKE_MATCH_1}")
        string(JSON value ERROR_VARIABLE error GET "${json}" ${way})
        if(expected STREQUAL "" OR NOT value STREQUAL expected)
            string(APPEND problems "\n          ${CMAKE_MATCH_1} is '${value}', expected '${expected}'")
        endif()
    endforeach()
    if(json MATCHES "[$]{|@[A-Za-z_]+@")
        string(APPEND problems "\n          a placeholder is left: ${CMAKE_MATCH_0}")
    endif()
    if(problems STREQUAL "")
        proof_passed("${what}: Info.plist: version ${version}, ${application_id}, macOS ${oldest_macos}, .ork files")
    else()
        proof_failed("${what}: Info.plist:${problems}")
    endif()
endfunction()

# prove_signature(<what> <bundle>)
# The bundle is as it was sealed. macdeployqt says nothing when the signing failed, and macOS then calls the program
# damaged. The signature is macdeployqt's, for the whole bundle, and ad hoc: not the one the linker gave the program
# alone (linker-signed), and without the hardened runtime, which would refuse Qt's frameworks.
function(prove_signature what bundle)
    prove_command("${what}: the seal" /usr/bin/codesign --verify --deep --strict --verbose=2 "${bundle}")
    execute_process(COMMAND /usr/bin/codesign --display --verbose=2 "${bundle}"
        RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE output)
    if(result STREQUAL "0" AND output MATCHES "Identifier=([^\n]+)\n" AND CMAKE_MATCH_1 STREQUAL application_id
       AND output MATCHES "flags=0x[0-9a-f]+[(]([a-z,-]+)[)]" AND CMAKE_MATCH_1 STREQUAL "adhoc")
        proof_passed("${what}: signed ad hoc as ${application_id}, without the hardened runtime")
    else()
        proof_failed("${what}: not signed ad hoc as ${application_id}: ${result}\n${output}")
    endif()
endfunction()

# prove_binaries(<what> <directory>)
# Every program and library below the directory holds both processors' code, and each half runs on the oldest system and
# names no library outside the bundle but the system's own. otool is asked for each half by its name: unasked it shows
# its own machine's only, and LLVM's shows one half for "-arch all" too.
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
        foreach(processor IN ITEMS arm64 x86_64)
            if(NOT architectures MATCHES "${processor}")
                string(APPEND problems "\n          ${file} has no code for ${processor}")
                continue()
            endif()
            execute_process(COMMAND /usr/bin/otool -arch ${processor} -L "${file}" OUTPUT_VARIABLE output)
            string(REGEX MATCHALL "\n\t[^\n]+ \\(compatibility" lines "${output}")
            if(lines STREQUAL "")
                string(APPEND problems "\n          otool names no library that ${file} (${processor}) needs")
            endif()
            foreach(line IN LISTS lines)
                string(REGEX REPLACE "^\n\t(.+) \\(compatibility$" "\\1" library "${line}")
                if(NOT library MATCHES "^(@rpath|@executable_path|@loader_path|/usr/lib|/System/Library)/")
                    string(APPEND problems "\n          ${file} (${processor}) needs ${library}")
                endif()
            endforeach()
            execute_process(COMMAND /usr/bin/otool -arch ${processor} -l "${file}" OUTPUT_VARIABLE output)
            if(NOT output MATCHES "minos ([0-9.]+)")
                string(APPEND problems "\n          ${file} (${processor}) does not say which macOS it needs")
            elseif(CMAKE_MATCH_1 VERSION_GREATER oldest_macos)
                string(APPEND problems "\n          ${file} (${processor}) needs macOS ${CMAKE_MATCH_1}")
            endif()
        endforeach()
    endforeach()
    if(count GREATER 0 AND problems STREQUAL "")
        proof_passed("${what}: ${count} programs and libraries for both processors and macOS ${oldest_macos}")
    else()
        proof_failed("${what}: ${count} programs and libraries, and:${problems}")
    endif()
endfunction()

# prove_design_arguments(<what> <program>)
# The GUI opens the designs its command line names, OpenRocket's and RockSim's: both are then among the recent files.
# Without the splash, which the start on the desktop has shown.
function(prove_design_arguments what program)
    prove_run("${what}" PROGRAM "${program}"
        ARGS "${source_dir}/data/examples/A simple model rocket.ork"
             "${source_dir}/tests/data/rkt/rocksimTestRocket1.rkt"
        FILE settings/QtRocket/QtRocket.ini CONTENT "A simple model rocket[.]ork" "rocksimTestRocket1[.]rkt"
        ENVIRONMENT QT_FORCE_STDERR_LOGGING=1 QTROCKET_TEST_QUIT_AFTER_START=1
                    QTROCKET_TEST_SETTINGS_DIRECTORY=${WORK_DIR}/run/settings
                    QTROCKET_TEST_USER_DATA_DIRECTORY=${WORK_DIR}/run/user)
endfunction()

# prove_opengl_in_bundle(<what> <bundle> <variable>)
# What the 3D view needs of Qt, not the 3D view itself: the small program QtRocket_glprobe (packaging/glprobe) shows a
# QOpenGLWidget and reads its colour back. It is the one -DGLPROBE names, or else lies beside the packages. It runs in a
# copy of the bundle, beside the program: Qt finds its frameworks and plugins from the bundle of the running program, and
# the bundle under proof keeps its seal. The variable says how that ended.
#
# A failure counts on Apple silicon below macOS 26 only. From macOS 26 on Qt refuses the OpenGL of a Mac without a
# graphics processor (GlSupport::qtRefusesWidgets()), and nobody has seen yet what GitHub's Macs with Intel's processor
# draw.
function(prove_opengl_in_bundle what bundle variable)
    set(probe "${GLPROBE}")
    if(probe STREQUAL "")
        set(probe "${PACKAGE_DIR}/QtRocket_glprobe")
    endif()
    if(NOT EXISTS "${probe}")
        note("${what}: Qt's OpenGL in a window: not tried, as there is no ${probe}")
        set(${variable} "not tried" PARENT_SCOPE)
        return()
    endif()
    set(copy "${WORK_DIR}/glprobe/QtRocket.app")
    file(MAKE_DIRECTORY "${WORK_DIR}/glprobe")
    prove_command("${what}: a copy for QtRocket_glprobe" /usr/bin/ditto "${bundle}" "${copy}")
    # An artifact of GitHub loses the permission to run.
    file(COPY "${probe}" DESTINATION "${copy}/Contents/MacOS" FILE_PERMISSIONS OWNER_READ OWNER_WRITE OWNER_EXECUTE)
    set(ENV{QT_FORCE_STDERR_LOGGING} 1)
    execute_process(COMMAND "${copy}/Contents/MacOS/QtRocket_glprobe" TIMEOUT ${PROVE_TIMEOUT}
        RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE error OUTPUT_STRIP_TRAILING_WHITESPACE)
    unset(ENV{QT_FORCE_STDERR_LOGGING})
    execute_process(COMMAND /usr/bin/sw_vers -productVersion OUTPUT_VARIABLE system OUTPUT_STRIP_TRAILING_WHITESPACE)
    execute_process(COMMAND /usr/bin/uname -m OUTPUT_VARIABLE processor OUTPUT_STRIP_TRAILING_WHITESPACE)
    string(STRIP "${output}\n${error}" output)
    set(machine "macOS ${system}, ${processor}")
    if(result STREQUAL "0" AND output MATCHES "OpenGL")
        proof_passed("${what}: Qt's OpenGL in a window on ${machine}: ${output}")
        set(${variable} "not opened, but Qt draws with OpenGL in a window, on ${machine}" PARENT_SCOPE)
        return()
    endif()
    if(processor STREQUAL "arm64" AND system VERSION_LESS 26)
        proof_failed("${what}: Qt's OpenGL in a window on ${machine}: ${result}\n${output}")
    else()
        note("${what}: Qt's OpenGL in a window on ${machine}, where it may fail: ${result}\n${output}")
    endif()
    set(${variable} "not opened, and Qt does not draw with OpenGL in a window, on ${machine}" PARENT_SCOPE)
endfunction()

# show_open_with(<what> <bundle> <design>)
# For the log only: whether macOS offers the program for .ork files, and with what it opens them by itself.
function(show_open_with what bundle design)
    set(services /System/Library/Frameworks/CoreServices.framework/Frameworks/LaunchServices.framework)
    execute_process(COMMAND ${services}/Support/lsregister -f "${bundle}" TIMEOUT 60 OUTPUT_QUIET ERROR_QUIET)
    set(script "${WORK_DIR}/open-with.js")
    file(WRITE "${script}" "ObjC.import('AppKit');
function run(arguments) {
    const file = $.NSURL.fileURLWithPath(arguments[0]);
    const programs = $.NSWorkspace.sharedWorkspace.URLsForApplicationsToOpenURL(file).js.map(url => url.path.js);
    const own = $.NSWorkspace.sharedWorkspace.URLForApplicationToOpenURL(file);
    return 'offered: ' + (programs.join(', ') || 'none') + '; by itself: ' + (own.isNil() ? 'none' : own.path.js);
}
")
    execute_process(COMMAND /usr/bin/osascript -l JavaScript "${script}" "${design}" TIMEOUT 60
        RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE output)
    note("${what}: programs for .ork files (${result}): ${output}")
endfunction()

# show_judgement(<what> <bundle>)
# For the log only: what macOS thinks of the program when it is marked as a browser marks a download. It is to refuse it
# for want of a signature it knows, not for a broken one: that is what the user can allow (Read me first.txt).
function(show_judgement what bundle)
    string(TIMESTAMP now "%s" UTC)
    math(EXPR now "${now}" OUTPUT_FORMAT HEXADECIMAL)
    string(SUBSTRING "${now}" 2 -1 now)
    execute_process(COMMAND /usr/bin/xattr -r -w com.apple.quarantine
            "0081;${now};Safari;00000000-0000-0000-0000-000000000000" "${bundle}"
        TIMEOUT 60 RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE output)
    if(NOT result STREQUAL "0")
        note("${what}: cannot be marked as downloaded: ${result}\n${output}")
    endif()
    execute_process(COMMAND /usr/sbin/spctl --status TIMEOUT 60
        OUTPUT_VARIABLE status ERROR_VARIABLE status OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_STRIP_TRAILING_WHITESPACE)
    execute_process(COMMAND /usr/sbin/spctl --assess --type execute --verbose=4 "${bundle}" TIMEOUT 60
        RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE output)
    note("${what}: macOS (${status}) on the program marked as downloaded: ${result}\n${output}")
endfunction()

find_package_file(disk_image "QtRocket-[0-9]*.dmg")
find_package_file(tool_archive "QtRocket-cli-*.tar.gz")
get_filename_component(version "${disk_image}" NAME)
string(REGEX REPLACE "^QtRocket-([0-9]+[.][0-9]+[.][0-9]+)-.*$" "\\1" version "${version}")

# As a user does: open the image, copy the program out, close the image. The text too, to read it afterwards.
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
prove_names("disk image" "${volume}" Applications QtRocket.app "Read me first.txt")
set(applications "")
if(IS_SYMLINK "${volume}/Applications")
    file(READ_SYMLINK "${volume}/Applications" applications)
endif()
if(EXISTS "${volume}/Read me first.txt")
    file(COPY "${volume}/Read me first.txt" DESTINATION "${WORK_DIR}")
endif()
execute_process(COMMAND /usr/bin/hdiutil detach "${volume}" -force OUTPUT_QUIET ERROR_QUIET)
if(NOT copied STREQUAL "0")
    message(FATAL_ERROR "The disk image has no QtRocket.app that can be copied: ${output}")
endif()
if(applications STREQUAL "/Applications")
    proof_passed("disk image: the link to /Applications")
else()
    proof_failed("disk image: Applications is no link to /Applications, but '${applications}'")
endif()
# The text is Read me first.txt.in with the version of the package, which its file name gives, in place of the one
# placeholder.
file(READ "${CMAKE_CURRENT_LIST_DIR}/Read me first.txt.in" text)
string(REPLACE "@VERSION@" "${version}" text "${text}")
file(WRITE "${WORK_DIR}/expected.txt" "${text}")
prove_same_file("disk image: Read me first.txt, for ${version}"
    "${WORK_DIR}/Read me first.txt" "${WORK_DIR}/expected.txt")

set(app "${WORK_DIR}/Applications/QtRocket.app")
file(ARCHIVE_EXTRACT INPUT "${tool_archive}" DESTINATION "${WORK_DIR}")
get_filename_component(tool_name "${tool_archive}" NAME)
string(REGEX REPLACE "[.]tar[.]gz$" "" tool_name "${tool_name}")
set(tool "${WORK_DIR}/${tool_name}")

# What Apple's rules for a bundle want where, and nothing beside it: a file in the wrong place can cost the seal.
prove_names("app" "${app}/Contents" Frameworks Info.plist MacOS PlugIns Resources _CodeSignature)
prove_names("app: programs" "${app}/Contents/MacOS" QtRocket QtRocket_cli)
prove_info_plist("app" "${app}/Contents/Info.plist" "${version}")
prove_same_file("app: the icon" "${app}/Contents/Resources/QtRocket.icns" "${CMAKE_CURRENT_LIST_DIR}/QtRocket.icns")
# Where a program of a bundle looks for its data (util/ShippedDataDirectory).
set(bundled_data "${app}/Contents/Resources/QtRocket")
prove_data("app" "${bundled_data}")
prove_files("app: licences" "${app}/Contents/Resources/licenses" LICENSE NOTICE README.md LGPL-3.0.txt
    QT-THIRD-PARTY-NOTICES.txt rocketplot-LICENSE)
# Qt starts without most of its plugins and says nothing: the look of macOS, JPEG and GIF pictures (textures, decals).
# qsvg is there too, as macdeployqt cannot leave it out (Package.cmake).
prove_files("app: Qt's plugins" "${app}/Contents/PlugIns" platforms/libqcocoa.dylib styles/libqmacstyle.dylib
    imageformats/libqgif.dylib imageformats/libqjpeg.dylib)
prove_signature("app" "${app}")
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
prove_run("app: tool: a RockSim design" PROGRAM "${app}/Contents/MacOS/QtRocket_cli"
    ARGS info "${source_dir}/tests/data/rkt/rocksimTestRocket1.rkt" STDOUT "Rocket: FooBar Test")

prove_gui_version("app" "${app}/Contents/MacOS/QtRocket")
prove_user_start("app: start on the desktop" "${app}/Contents/MacOS/QtRocket")
prove_design_arguments("app: start with an .ork and an .rkt file" "${app}/Contents/MacOS/QtRocket")
prove_opengl_in_bundle("app" "${app}" proved_3d_view)

show_open_with("app" "${app}" "${source_dir}/data/examples/A simple model rocket.ork")
# Last, as the mark stays on the program.
show_judgement("app" "${app}")
