#!/usr/bin/env python3
"""A stand-in for GitHub's command-line tool gh, for run.py: it knows the calls that release.yml makes, and no other.

The repository is the file github.json of the directory $STANDIN; every call goes into calls.txt beside it. The job's
permissions are in $STANDIN_PERMISSIONS, and as on GitHub drafts are hidden from a token without contents: write.
$STANDIN_FAIL names a call that is to fail.
"""
import argparse
import hashlib
import json
import os
import re
import shutil
import subprocess
import sys
from pathlib import Path

HOME = Path(os.environ["STANDIN"])
PERMISSIONS = json.loads(os.environ["STANDIN_PERMISSIONS"])
FAIL = os.environ.get("STANDIN_FAIL", "")
REPOSITORY = json.loads((HOME / "github.json").read_text())


def save():
    (HOME / "github.json").write_text(json.dumps(REPOSITORY, indent=1))


def stop(message, code=1):
    print(f"gh: {message}", file=sys.stderr)
    sys.exit(code)


def need(scope, access):
    if PERMISSIONS.get(scope) not in (("read", "write") if access == "read" else ("write",)):
        stop(f"Resource not accessible by integration (HTTP 403): the job lacks {scope}: {access}")


def show(value, jq_filter):
    if jq_filter is None:
        print(json.dumps(value))
        return
    done = subprocess.run(["jq", "-r", "-c", jq_filter], input=json.dumps(value), text=True)
    if done.returncode != 0:
        stop(f"the filter fails: {jq_filter}")


def releases():
    drafts = PERMISSIONS.get("contents") == "write"
    return [release for release in REPOSITORY["releases"] if drafts or not release["draft"]]


def workflows(commit):
    """The checksum of .github/workflows in a commit: a case gives a commit other files than all others have."""
    return REPOSITORY.get("workflows", {}).get(commit, "the same in every commit")


def need_the_workflows_of_main(commit):
    """docs.github.com, "Create a release" and "Update a release": GITHUB_TOKEN cannot get the permission this needs."""
    if workflows(commit) != workflows(REPOSITORY["main"]):
        stop("Resource not accessible by integration (HTTP 403): the commit has other workflow files than main")


def of_tag(tag):
    found = [release for release in releases() if release["tag_name"] == tag]
    if not found:
        stop("release not found")
    return found[0]


def api(arguments):
    parser = argparse.ArgumentParser()
    parser.add_argument("path")
    parser.add_argument("--method", default="GET")
    parser.add_argument("--jq")
    parser.add_argument("--paginate", action="store_true")
    parser.add_argument("--silent", action="store_true")
    parser.add_argument("-f", action="append", default=[])
    options = parser.parse_args(arguments)
    prefix = f"repos/{os.environ['GITHUB_REPOSITORY']}/"
    if not options.path.startswith(prefix):
        stop(f"the stand-in does not know {options.path}")
    path = options.path.removeprefix(prefix)
    tags = REPOSITORY["tags"]
    need("contents", "read")

    def answer(value):
        if value is None:   # gh prints GitHub's answer, also when it is an error
            if not options.silent:
                print('{"message":"Not Found","status":"404"}')
            stop("Not Found (HTTP 404)")
        if not options.silent:
            show(value, options.jq)

    if options.method == "POST" and path == "git/refs":
        need("contents", "write")
        fields = dict(field.split("=", 1) for field in options.f)
        name = fields["ref"].removeprefix("refs/tags/")
        if name in tags:
            stop("Reference already exists (HTTP 422)")
        if FAIL == "tag":
            stop("Server Error (HTTP 502)")
        tags[name] = {"object": fields["sha"], "type": "commit", "commit": fields["sha"]}
        save()
        answer({"ref": fields["ref"]})
    elif options.method != "GET":
        stop(f"the stand-in does not know {options.method} {path}")
    elif found := re.fullmatch(r"git/matching-refs/tags/(.+)", path):
        answer([{"ref": f"refs/tags/{name}", "object": {"sha": tag["object"], "type": tag["type"]}}
                for name, tag in tags.items() if name.startswith(found[1])])
    elif found := re.fullmatch(r"commits/tags/(.+)", path):
        answer({"sha": tags[found[1]]["commit"]} if found[1] in tags else None)
    elif path == "git/ref/heads/main":
        answer({"object": {"sha": REPOSITORY["main"]}})
    elif found := re.fullmatch(r"contents/\.github\?ref=(.+)", path):
        answer([{"name": "release-notes.md", "type": "file", "sha": "0"},
                {"name": "workflows", "type": "dir", "sha": workflows(found[1])}])
    elif path == "releases?per_page=100" and options.paginate:
        answer(releases())
    elif found := re.fullmatch(r"releases/tags/(.+)", path):
        answer(next((r for r in releases() if r["tag_name"] == found[1] and not r["draft"]), None))
    elif found := re.fullmatch(r"releases/(\d+)", path):
        answer(next((r for r in releases() if r["id"] == int(found[1])), None))
    else:
        stop(f"the stand-in does not know {path}")


def run_list(arguments):
    parser = argparse.ArgumentParser()
    for name in ("workflow", "branch", "event", "commit", "status", "limit", "json", "jq"):
        parser.add_argument(f"--{name}")
    options = parser.parse_args(arguments)
    need("actions", "read")
    found = [run for run in REPOSITORY["runs"]
             if (run["workflow"], run["branch"], run["event"], run["commit"])
             == (options.workflow, options.branch, options.event, options.commit)
             and options.status in (None, run["status"], run["conclusion"])]
    show([{field: run[field] for field in options.json.split(",")} for run in found], options.jq)


def run_download(arguments):
    parser = argparse.ArgumentParser()
    parser.add_argument("run", type=int)
    parser.add_argument("--name")
    parser.add_argument("--dir")
    options = parser.parse_args(arguments)
    need("actions", "read")
    run = next(run for run in REPOSITORY["runs"] if run["databaseId"] == options.run)
    if options.name not in run["artifacts"]:
        stop("no artifact matches any of the names or patterns provided")
    shutil.copytree(run["artifacts"][options.name], options.dir, dirs_exist_ok=True)


def flag(text):
    return {"true": True, "false": False}[text]


def release_create(arguments):
    parser = argparse.ArgumentParser()
    parser.add_argument("tag")
    parser.add_argument("--draft", action="store_true", required=True)
    parser.add_argument("--target", required=True)
    parser.add_argument("--title", required=True)
    parser.add_argument("--prerelease", type=flag, required=True)
    parser.add_argument("--notes-file", required=True)
    parser.add_argument("files", nargs="+")
    options = parser.parse_args([argument for argument in arguments if argument != "--"])
    need("contents", "write")
    need_the_workflows_of_main(options.target)
    number = 1 + max([release["id"] for release in REPOSITORY["releases"]], default=100)
    release = {"id": number, "tag_name": options.tag, "draft": True, "prerelease": options.prerelease,
               "target_commitish": options.target, "name": options.title, "body": Path(options.notes_file).read_text(),
               "html_url": f"https://github.com/{os.environ['GITHUB_REPOSITORY']}/releases/tag/untagged-{number}",
               "assets": []}
    REPOSITORY["releases"].append(release)
    for file in map(Path, options.files):
        if FAIL == "upload" and len(release["assets"]) == 2:
            save()
            stop("HTTP 502: Bad Gateway")
        kept = HOME / "assets" / str(number) / file.name
        kept.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(file, kept)
        release["assets"].append({"name": file.name, "size": kept.stat().st_size,
                                  "digest": "sha256:" + hashlib.sha256(kept.read_bytes()).hexdigest()})
    save()
    print(release["html_url"])


def release_download(arguments):
    parser = argparse.ArgumentParser()
    parser.add_argument("tag")
    parser.add_argument("--dir", required=True)
    options = parser.parse_args(arguments)
    need("contents", "read")
    release = of_tag(options.tag)
    Path(options.dir).mkdir(exist_ok=True)
    for asset in release["assets"]:
        shutil.copyfile(HOME / "assets" / str(release["id"]) / asset["name"], Path(options.dir) / asset["name"])


def release_edit(arguments):
    parser = argparse.ArgumentParser()
    parser.add_argument("tag")
    parser.add_argument("--tag", dest="new_tag")
    parser.add_argument("--verify-tag", action="store_true")
    parser.add_argument("--draft", type=flag, required=True)
    parser.add_argument("--prerelease", type=flag, required=True)
    options = parser.parse_args(arguments)
    need("contents", "write")
    release = of_tag(options.tag)
    # As gh 2.102.0: without --tag, --verify-tag does nothing (pkg/cmd/release/edit/edit.go).
    if options.verify_tag and options.new_tag and options.new_tag not in REPOSITORY["tags"]:
        stop(f"tag {options.new_tag} doesn't exist in the repo")
    need_the_workflows_of_main(release["target_commitish"])
    if FAIL == "edit":
        stop("HTTP 502: Bad Gateway")
    REPOSITORY["tags"].setdefault(release["tag_name"], {"object": "made by the release", "type": "commit", "commit": "?"})
    release.update(draft=options.draft, prerelease=options.prerelease,
                   html_url=f"https://github.com/{os.environ['GITHUB_REPOSITORY']}/releases/tag/{options.tag}")
    save()
    print(release["html_url"])


COMMANDS = {("run", "list"): run_list, ("run", "download"): run_download, ("release", "create"): release_create,
            ("release", "download"): release_download, ("release", "edit"): release_edit}

if __name__ == "__main__":
    with (HOME / "calls.txt").open("a") as calls:
        calls.write(" ".join(sys.argv[1:]) + "\n")
    if not os.environ.get("GH_TOKEN"):
        stop("To use GitHub CLI in a GitHub Actions workflow, set the GH_TOKEN environment variable", 4)
    if sys.argv[1] == "api":
        api(sys.argv[2:])
    elif command := COMMANDS.get(tuple(sys.argv[1:3])):
        command(sys.argv[3:])
    else:
        stop(f"the stand-in does not know {sys.argv[1:3]}")
