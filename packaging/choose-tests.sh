#!/bin/bash
# What .github/workflows/package.yml is to do, by what started it:
#   all       build everything, run all tests against the Qt that ships, make the packages and prove them
#   programs  build the programs only, make the packages and prove them
#   nothing   the change touches nothing that the packages are made of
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

# What decides how the packages are made and whether they start.
packaging_files='^(packaging/|cmake/|\.github/workflows/package\.yml$|CMakePresets\.json$|CMakeLists\.txt$)'
packaging_files+='|^(gui|src|src/cli)/CMakeLists\.txt$|^src/cli/DataDirectory\.cpp$|^gui/src/app/DataPaths\.cpp$'
packaging_files+='|^gui/main\.cpp$|^tests/core/cli/RunCli\.cmake$'
if [ -z "$before" ] || ! git cat-file -e "$before^{commit}" 2> /dev/null; then
    echo "The commit before ('$before') is not here to compare with" >&2
    echo programs
elif changed=$(git diff --name-only "$before" HEAD | grep -E "$packaging_files"); then
    echo "$changed" >&2
    echo programs
else
    echo nothing
fi
