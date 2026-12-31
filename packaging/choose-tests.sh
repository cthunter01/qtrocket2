#!/bin/bash
# What .github/workflows/package.yml is to do, by what started it:
#   all       build everything, run all tests against the Qt that ships, make the packages and prove them
#   programs  build the programs only, make the packages and prove them
#   nothing   the change is not about packaging: it reaches the packages with the next weekly run
#
#   packaging/choose-tests.sh <event> <branch> <commit before, or empty> <all, programs or empty>
#
# The last argument is the choice of whoever starts the workflow by hand or calls it. The checked-out commit is compared
# with the commit before it; when that cannot be found, the packages are made: too often rather than not at all.
set -euo pipefail
event=$1 branch=$2 before=$3 chosen=$4

if [ -n "$chosen" ]; then
    echo "$chosen"
    exit
fi
case "$event" in
    schedule) echo all; exit ;;
    push)
        # A branch made to try the packaging: its first run on Windows and macOS is what it is for.
        if [[ $branch == packaging/* ]]; then echo all; exit; fi
        ;;
esac

# What decides how the packages are made, whether they start and find their data, and what the workflow checks them with:
# these files, whatever changes in them.
packaging_files='^(packaging/|cmake/|\.github/workflows/package\.yml$|CMakePresets\.json$|CMakeLists\.txt$)'
packaging_files+='|^(gui|src|src/cli)/CMakeLists\.txt$|^src/cli/DataDirectory\.cpp$|^gui/src/app/DataPaths\.cpp$'
packaging_files+='|^src/util/ShippedDataDirectory\.cpp$|^include/QtRocket/util/ShippedDataDirectory\.h$'
packaging_files+='|^gui/main\.cpp$|^tests/core/cli/RunCli\.cmake$|^tools/qt-notices/|^NOTICE$'
packaging_files+='|^gui/(src|include/QtRocket/gui)/util/DefaultSurfaceFormat\.(cpp|h)$'
# The splash and the rest of the start before the first window: on Windows and macOS only the proofs show it on a desktop.
packaging_files+='|^gui/(src|include/QtRocket/gui)/app/(Startup[A-Za-z]*|SplashWindow)\.(cpp|h)$'
# And what the install() rules take from the source tree as it is, when a file comes or goes: another text in one of them
# is packed like the old one.
shipped_files='^(data/|gui/resources/icons/app/|(LICENSE|README\.md)$)'
# --no-renames: a file that moves away counts under its old name too.
changed_files() { git diff --name-only --no-renames "$@" "$before" HEAD; }

if [ -z "$before" ] || ! git cat-file -e "$before^{commit}" 2> /dev/null; then
    echo "The commit before ('$before') is not here to compare with" >&2
    echo programs
    exit
fi
all=$(changed_files)
come_or_gone=$(changed_files --diff-filter=AD)
decisive=$(grep -E "$packaging_files" <<< "$all" || true; grep -E "$shipped_files" <<< "$come_or_gone" || true)
if [ -n "$decisive" ]; then
    echo "$decisive" >&2
    echo programs
else
    echo nothing
fi
