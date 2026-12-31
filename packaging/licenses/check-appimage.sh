#!/bin/bash
# Compares the versions that appimage/README.txt and NOTICE name with the parts the AppImage is made of on this machine,
# one that packaging/linux/setup.sh prepared. When one differs, a licence text here may be that of another version
# (README.md).
#
#   packaging/licenses/check-appimage.sh <directory of Qt>
set -euo pipefail
qt=${1:?usage: check-appimage.sh <directory of Qt>}
here=$(cd "$(dirname "$0")" && pwd)
index=$here/appimage/README.txt
linux=$here/../linux
problems=0
problem() { echo "check-appimage.sh: $*" >&2; problems=$((problems + 1)); }

# The libraries of the build machine. Their lines in the index: "<text>.txt  <library>, <library>: <name> <version>".
bundled=$(sed '/^#/d; /^$/d' "$linux/bundled-libraries.txt")
listed=$(sed -n 's/^[a-z0-9-]*\.txt  *\(lib[^:]*\.so\.[0-9]*\): \(.*\)$/\1: \2/p' "$index")
for library in $bundled; do
    named=$(grep -F "$library" <<< "$listed" || true)
    if [ -z "$named" ] || [ "$(wc -l <<< "$named")" != 1 ]; then
        problem "$library of bundled-libraries.txt is not in one line of the index"
        continue
    fi
    # As make-appimage.sh finds it.
    file=$(ldconfig -p | sed -n "s|^[[:space:]]*$library (libc6,x86-64.*) => ||p" | head -n 1)
    if [ -z "$file" ]; then
        problem "this machine has no $library"
        continue
    fi
    version=$(rpm -qf --queryformat '%{VERSION}\n' "$(readlink -f "$file")")
    if [ "${named##* }" = "$version" ]; then
        echo "$library: ${named#*: }"
    else
        problem "$library: from $(rpm -qf "$(readlink -f "$file")") here, but ${named#*: } in the index"
    fi
done
indexed=$(sed 's/:.*//; s/, /\n/g' <<< "$listed")
for library in $indexed; do
    grep -qxF "$library" <<< "$bundled" || problem "$library is in the index, but not in bundled-libraries.txt"
done

# ICU: the number at the end of its libraries' names.
icu=$(sed -n 's/^icu\.txt  *ICU \([0-9.]*\) .*/\1/p' "$index")
for part in data i18n uc; do
    if [ -n "$icu" ] && [ -f "$qt/lib/libicu$part.so.$icu" ]; then
        echo "libicu$part.so.$icu: ICU $icu"
    else
        problem "$qt/lib has no libicu$part.so.$icu, the ICU of the index, but:" "$qt/lib/libicu$part".so.*.*
    fi
done

# The start program: its release fixes what is linked into it, as setup.sh takes it by its SHA-256.
release=$(sed -n 's|.*/type2-runtime/releases/download/\([^/]*\)/runtime-x86_64.*|\1|p' "$linux/setup.sh")
if [ -n "$release" ] && grep -qF "the release $release of" "$index" &&
    grep -qF "LICENSE of the tag $release" "$index"; then
    echo "runtime-x86_64: type2-runtime $release"
else
    problem "setup.sh takes the release '$release' of type2-runtime, not that of the index"
fi
# The sources of the start program and of what it holds, which the release page carries.
fuse=$(sed -n 's/^libfuse\.txt  *libfuse \([0-9.]*\),.*/\1/p' "$index")
squashfuse=$(sed -n 's/^squashfuse\.txt  *squashfuse \([0-9.]*\) .*/\1/p' "$index")
for file in "type2-runtime-$release.tar.gz" "fuse-$fuse.tar.xz" "squashfuse-$squashfuse.tar.gz"; do
    if grep -qF "  $file  " "$here/release-sources.txt" && grep -qF "($file)" "$index"; then
        echo "$file: in release-sources.txt"
    else
        problem "$file is not in release-sources.txt, or its name is not in the index"
    fi
done

notice=$(tr -s '\n ' ' ' < "$here/../../NOTICE")
for words in "ICU $icu," "type2-runtime $release." "libfuse $fuse," "fuse-$fuse.tar.xz," \
    "type2-runtime-$release.tar.gz and squashfuse-$squashfuse.tar.gz."; do
    [[ $notice == *" $words"* ]] || problem "NOTICE does not say \"$words\""
done

# A text without its line in the index, and a line without its text.
texts=$(cd "$here/appimage" && printf '%s\n' *.txt | sed '/^README\.txt$/d')
lines=$(sed -n 's/^\([a-z0-9-]*\.txt\)  .*/\1/p' "$index")
differing=$(sort <(echo "$texts") <(echo "$lines") | uniq -u | paste -sd ' ')
[ -z "$differing" ] || problem "only a text or only a line of the index: $differing"

if [ "$problems" != 0 ]; then
    echo "check-appimage.sh: $problems problem(s). packaging/licenses/README.md says how to renew texts and index" >&2
    exit 1
fi
echo "The versions in appimage/README.txt and NOTICE are those of this machine"
