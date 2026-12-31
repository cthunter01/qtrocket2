#!/bin/bash
# Checks the files of a release before anybody can download them. .github/workflows/release.yml runs it over the files that
# go into a draft, and again over the files of the draft that is to be published. By hand, for example over a draft's files
# downloaded with "gh release download":
#
#   packaging/check-release-files.sh <directory> <version> [<release page>]
#   packaging/check-release-files.sh --page <version> <release page>      the page alone, before there are files
#
# - These files are there and no other: QtRocket's packages, named with the version and of a plausible size, the sources
#   that the licences ask for (licenses/release-sources.txt), and SHA256SUMS.
# - SHA256SUMS lists every other file with its checksum, and the sources have the checksums of their own list.
# - The release page, a Markdown file, when it is given: no placeholder is left in it, the packages of the program and the
#   sources are named in it, and every file it names is there.
#
# Everything that is wrong is told before the script fails. It runs with macOS's bash 3.2 and tools, too.
set -euo pipefail
usage='usage: check-release-files.sh <directory>|--page <version> [<release page>]'
newline=$'\n'
directory=${1:?$usage}
version=${2:?$usage}
page=${3:-}
sources=$(cd "$(dirname "$0")" && pwd)/licenses/release-sources.txt

# Name, smallest and largest plausible size in MB. The first packages (0.2.0, December 2026) had 25, 46, 41, 9 and 10 MB. A
# program without Qt (12, 24 and 12 MB) and an archive of the tool without its data (4 and 5 MB) are below the limits. The
# upper ones, three times the first sizes, are to find what does not belong there, such as debugging information. Whether a
# package is complete these limits do not say (a program without its data is above them): packaging/ProvePackage.cmake does.
programs="QtRocket-$version-windows-x86_64.zip 15 75
QtRocket-$version-macos-universal.dmg 30 140
QtRocket-$version-linux-x86_64.AppImage 25 125"
tools="QtRocket-cli-$version-linux-x86_64.tar.gz 5 30
QtRocket-cli-$version-macos-universal.tar.gz 6 35"

failed=
if [[ -n ${GITHUB_ACTIONS:-} ]]; then mark='::error::'; else mark='WRONG: '; fi
wrong() { failed=1; echo "$mark$*"; }
checksum() {
    if command -v sha256sum > /dev/null; then sha256sum < "$1"; else shasum -a 256 < "$1"; fi | cut -d ' ' -f 1
}
listed() { grep -qxF -e "$1" <<< "$2"; }   # is $1 a line of $2?

if [[ $directory == --page ]]; then
    directory=
    : "${page:?$usage}"
elif [[ ! -d $directory ]]; then
    echo "$directory is no directory" >&2
    exit 2
fi
if [[ -n $page && ! -f $page ]]; then echo "There is no release page $page" >&2; exit 2; fi
if [[ ! -f $sources ]]; then echo "There is no $sources" >&2; exit 2; fi
if [[ ! $version =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]]; then wrong "The version '$version' has not three numbers"; fi

# The sources' list: "<sha256>  <file name>  <address>", with # for comments. GitHub replaces other characters in a name.
source_names=
while read -r sum name address rest || [[ -n $sum ]]; do
    if [[ -z $sum || $sum == '#'* ]]; then continue; fi
    if [[ ! $sum =~ ^[0-9a-f]{64}$ || ! $name =~ ^[A-Za-z0-9][A-Za-z0-9._-]*$ || $address != https://* || -n $rest ]]; then
        wrong "release-sources.txt has a line that is not '<sha256>  <file name>  <https address>': $sum $name $address $rest"
        continue
    fi
    source_names+=$name$newline
    if [[ -n $directory && -f $directory/$name && $(checksum "$directory/$name") != "$sum" ]]; then
        wrong "$name is not the file of release-sources.txt: its checksum is another one"
    fi
done < "$sources"
if [[ -z $source_names ]]; then wrong 'release-sources.txt lists no file'; fi

program_names=$(cut -d ' ' -f 1 <<< "$programs")
expected=$(printf '%s\n' "$program_names" "$(cut -d ' ' -f 1 <<< "$tools")" "${source_names%"$newline"}" SHA256SUMS)

if [[ -n $directory ]]; then
    there=$(shopt -s dotglob nullglob && cd "$directory" && printf '%s\n' *)

    while read -r name; do
        if [[ ! -f $directory/$name || -L $directory/$name ]]; then wrong "$name is missing"; fi
    done <<< "$expected"
    while read -r name; do
        if [[ -n $name ]] && ! listed "$name" "$expected"; then wrong "$name is no file of this release"; fi
    done <<< "$there"

    while read -r name smallest largest; do
        if [[ ! -f $directory/$name ]]; then continue; fi
        size=$(($(wc -c < "$directory/$name")))
        if ((size < smallest * 1000000 || size > largest * 1000000)); then
            wrong "$name has $size bytes; $smallest to $largest MB are plausible"
        fi
    done <<< "$programs$newline$tools"

    if [[ -f $directory/SHA256SUMS ]]; then
        while read -r name; do
            if [[ $name == SHA256SUMS || ! -f $directory/$name ]]; then continue; fi
            told=$(awk -v name="$name" '$2 == name { print $1 }' "$directory/SHA256SUMS")
            found=$(checksum "$directory/$name")
            if [[ -z $told ]]; then
                wrong "$name is not in SHA256SUMS"
            elif [[ $told != "$found" ]]; then
                wrong "$name is not the file of SHA256SUMS: its checksum is $found, not $told"
            fi
        done <<< "$there"
        while read -r name; do
            if ! listed "$name" "$there"; then wrong "SHA256SUMS lists '$name', which is not there"; fi
        done < <(awk '{ print $2 }' "$directory/SHA256SUMS")
    fi
fi

if [[ -n $page ]]; then
    # A placeholder is @NAME@. The page needs no other @: GitHub would take what follows for a person to thank.
    while read -r line; do
        wrong "A placeholder is left in the release page, line $line"
    done < <(grep -n '@' "$page" || true)
    named=$(grep -oE 'SHA256SUMS|[A-Za-z0-9][A-Za-z0-9._-]*\.(zip|dmg|AppImage|tar\.[a-z0-9]+)' "$page" | sort -u || true)
    while read -r name; do
        if [[ -n $name ]] && ! listed "$name" "$expected"; then
            wrong "The release page names $name, which is no file of this release"
        fi
    done <<< "$named"
    while read -r name; do
        if ! listed "$name" "$named"; then wrong "The release page does not name $name"; fi
    done <<< "$program_names$newline${source_names}SHA256SUMS"
fi

if [[ -n $failed ]]; then exit 1; fi
if [[ -z $directory ]]; then echo "The release page of QtRocket $version is complete"; exit; fi
echo "The files of QtRocket $version are complete and as SHA256SUMS lists them:"
(cd "$directory" && wc -c -- *)
