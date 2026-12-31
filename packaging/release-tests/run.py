#!/usr/bin/env python3
"""Runs .github/workflows/release.yml on this machine, without GitHub: nothing is sent, built, tagged or published.

    packaging/release-tests/run.py [--packages <directory>]

It does what GitHub does with the workflow: the jobs in their order and by their conditions, the shell steps as they stand
in the file, each job with its own permissions and an empty folder. In place of gh is gh.py, in place of curl a copy, in
place of the actions and the called workflows what they do to the files. The packages are made-up files, or those of the
directory given (all five, of the version in CMakeLists.txt). Each case below then compares how the jobs end, what they say
and what the repository looks like afterwards.

What this cannot show: whether GitHub behaves as gh.py does. It follows docs.github.com and the source of gh 2.102.0.
Needs bash, jq and Python with PyYAML.
"""
import argparse
import hashlib
import itertools
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
from fnmatch import fnmatch
from pathlib import Path

import yaml

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent.parent
NAME = "example/rocket"
MAIN = "a" * 40
OLD = "b" * 40
VERSION = "0.9.0"
TAG = f"v{VERSION}"
SOURCES = "packaging/licenses/release-sources.txt"


class World:
    """A repository on GitHub, and a working copy of it whose files a case may change."""

    def __init__(self, folder, packages):
        self.home = folder / "github"
        self.tree = folder / "tree"
        self.web = folder / "web"
        self.artifacts = folder / "artifacts"
        self.runner = folder / "runner"
        self.log = ""   # what all steps printed
        self.numbers = itertools.count(9001)   # of the runs
        for made in (self.home, self.web, self.artifacts, self.runner):
            made.mkdir(parents=True)
        for part in (".github", "packaging"):
            shutil.copytree(ROOT / part, self.tree / part, ignore=shutil.ignore_patterns("__pycache__"))
        self.version = VERSION
        if packages:
            self.version = re.search(r"^project\(QtRocket VERSION (\S+)", (ROOT / "CMakeLists.txt").read_text(), re.M)[1]
        self.tag = f"v{self.version}"
        self.edit("CMakeLists.txt", None, f"cmake_minimum_required(VERSION 3.28)\nproject(QtRocket VERSION {self.version}\n")
        self.qt = re.search(r"^  QT_RELEASE_VERSION: '(.+)'$", (self.tree / ".github/workflows/package.yml").read_text(), re.M)[1]
        self.make_sources()
        for name, size in {f"linux/QtRocket-{self.version}-linux-x86_64.AppImage": 41,
                           f"linux/QtRocket-cli-{self.version}-linux-x86_64.tar.gz": 9,
                           f"macos/QtRocket-{self.version}-macos-universal.dmg": 46,
                           f"macos/QtRocket-cli-{self.version}-macos-universal.tar.gz": 10,
                           f"windows/QtRocket-{self.version}-windows-x86_64.zip": 25}.items():
            file = self.artifacts / f"package-{name}"
            file.parent.mkdir(exist_ok=True)
            if packages:
                shutil.copyfile(packages / file.name, file)
            else:
                make_file(file, size)
        self.write(main=MAIN, tags={}, releases=[], runs=[])
        self.add_run("ci.yml", "push", "success")
        self.called = {"ci.yml": "success", "package.yml": "success"}
        self.fail = ""
        self.hooks = {}   # job: what happens on GitHub before it starts

    def make_sources(self):
        """The files that the list of the sources names, made up, and the list with their checksums."""
        self.sources, lines = [], []
        for line in (self.tree / SOURCES).read_text().splitlines():
            if line.strip() and not line.startswith("#"):
                _, name, address = line.split()
                assert Path(address).name not in self.sources, f"run.py cannot tell two addresses of {SOURCES} apart"
                self.sources.append(name)
                make_file(self.web / Path(address).name, 1)
                line = f"{checksum(self.web / Path(address).name)}  {name}  {address}"
            lines.append(line)
        self.edit(SOURCES, None, "\n".join(lines) + "\n")

    def edit(self, file, old, new):
        file = self.tree / file
        file.parent.mkdir(parents=True, exist_ok=True)
        if old is not None:
            assert old in file.read_text(), f"{file} does not hold {old}"
            new = file.read_text().replace(old, new)
        file.write_text(new)

    def read(self):
        return json.loads((self.home / "github.json").read_text())

    def write(self, **changes):
        state = self.read() if (self.home / "github.json").exists() else {}
        (self.home / "github.json").write_text(json.dumps(state | changes, indent=1))

    def add_run(self, workflow, event, conclusion, status="completed", artifacts=None):
        runs = self.read()["runs"]
        runs.append({"databaseId": next(self.numbers), "workflow": workflow, "branch": "main", "event": event,
                     "commit": self.read()["main"], "status": status, "conclusion": conclusion, "artifacts": artifacts or {}})
        self.write(runs=runs)

    def add_release(self, **values):
        releases = self.read()["releases"]
        releases.append({"id": 50 + len(releases), "tag_name": self.tag, "draft": True, "prerelease": True, "name": "",
                         "target_commitish": MAIN, "body": "", "assets": [], "html_url": f"https://example/{len(releases)}"}
                        | values)
        self.write(releases=releases)

    def release(self):
        found = [release for release in self.read()["releases"] if release["tag_name"] == self.tag]
        return found[0] if found else None

    def change_draft(self, change):
        """Changes the files of the draft as its owner could in a browser."""
        releases = self.read()["releases"]
        release = next(release for release in releases if release["tag_name"] == self.tag)
        folder = self.home / "assets" / str(release["id"])
        change(folder)
        release["assets"] = [{"name": file.name, "size": file.stat().st_size, "digest": f"sha256:{checksum(file)}"}
                             for file in sorted(folder.iterdir())]
        self.write(releases=releases)

    def calls(self):
        file = self.home / "calls.txt"
        return file.read_text() if file.exists() else ""


def make_file(file, megabytes):
    with file.open("wb") as opened:
        opened.write(file.name.encode())
        opened.truncate(megabytes * 1_000_000)


def checksum(file):
    return hashlib.sha256(file.read_bytes()).hexdigest()


class Run:
    """One run of the workflow in a World."""

    def __init__(self, world, mode="draft", ref="refs/heads/main"):
        self.world = world
        self.workflow = yaml.safe_load((world.tree / ".github/workflows/release.yml").read_text())
        self.github = {"token": "a token", "repository": NAME, "ref": ref}
        self.sha = world.read()["main"]
        self.number = next(world.numbers)
        choice = self.workflow[True]["workflow_dispatch"]["inputs"]["mode"]   # PyYAML reads the key "on" as true
        assert mode in choice["options"] and choice["default"] == "draft"
        self.mode = mode
        self.results, self.outputs, self.artifacts, self.attested = {}, {}, {}, []
        self.output = ""
        self.go_on()

    def go_on(self):
        """All jobs, or after a failure those that did not succeed: "Re-run failed jobs"."""
        self.output = ""
        left = [name for name in self.workflow["jobs"] if self.results.get(name) not in ("success", "skipped")
                or any(self.results.get(need) not in ("success", "skipped") for need in self.needs(name))]
        for name in left:   # they stand in the file in the order of their needs
            assert all(need in self.results for need in self.needs(name))
            self.world.hooks.get(name, lambda world: None)(self.world)
            self.results[name] = self.run_job(name, self.workflow["jobs"][name])
        self.world.log += self.output
        done = "failure" if "failure" in self.results.values() else "success"
        # GitHub lists the run once it has ended.
        runs = [run for run in self.world.read()["runs"] if run["databaseId"] != self.number]
        runs.append({"databaseId": self.number, "workflow": "release.yml", "branch": self.github["ref"].removeprefix("refs/heads/"),
                     "event": "workflow_dispatch", "commit": self.sha, "status": "completed", "conclusion": done,
                     "artifacts": {name: str(folder) for name, folder in self.artifacts.items()}})
        self.world.write(runs=runs)
        return self

    def needs(self, name):
        needs = self.workflow["jobs"][name].get("needs", [])
        return [needs] if isinstance(needs, str) else needs

    def value(self, text, job=None, steps=None):
        """The value of a condition, or of a text with ${{ }} in it."""
        def look_up(match):
            path = match[0].split(".")
            if path[0] == "github":
                found = self.github[path[1]]
            elif path == ["inputs", "mode"]:
                found = self.mode
            elif path[0] == "needs" and path[1] in self.needs(job):
                found = self.results[path[1]] if path[2:] == ["result"] else self.outputs[path[1]].get(path[3], "")
            elif path[0] == "steps":
                found = steps[path[1]].get(path[3], "")
            else:
                raise KeyError(match[0])
            return repr(found)

        def evaluate(match):
            expression = re.sub(r"(?<!')\b[a-z]+(?:\.[\w-]+)+(?!')", look_up, match[1].strip())
            expression = expression.replace("&&", " and ").replace("||", " or ").replace("!cancelled()", "True")
            return str(eval(expression, {"__builtins__": {}}))   # noqa: S307 (the workflow is our own file)
        return re.sub(r"\$\{\{(.*?)\}\}", evaluate, str(text), flags=re.S)

    def condition(self, job, text, steps=None):
        return text is None or self.value("${{" + text + "}}", job, steps) == "True"

    def run_job(self, name, job):
        self.outputs[name] = {}
        fine = all(self.results[need] == "success" for need in self.needs(name))
        if (not fine and "cancelled()" not in job.get("if", "")) or not self.condition(name, job.get("if")):
            return "skipped"
        self.output += f"=== {name}\n"
        if "uses" in job:
            return self.call(job)
        folder = Path(tempfile.mkdtemp(dir=self.world.runner))
        steps, result = {}, "success"
        for number, step in enumerate(job["steps"]):
            if not self.condition(name, step.get("if"), steps):
                steps[step.get("id", number)] = {}
                continue
            self.output += f"--- {step.get('name', step.get('uses'))}\n"
            try:
                steps[step.get("id", number)] = (self.action if "uses" in step else self.shell)(name, job, step, steps, folder)
            except (subprocess.CalledProcessError, RuntimeError) as error:
                self.output += f"{error}\n"
                result = "failure"
                break
        if result == "success":
            self.outputs[name] = {key: self.value(text, name, steps) for key, text in job.get("outputs", {}).items()}
        return result

    def call(self, job):
        """A called workflow: its result is the case's. The packages are its artifacts."""
        file = Path(job["uses"]).name
        called = yaml.safe_load((self.world.tree / job["uses"]).read_text())
        assert set(job.get("with", {})) <= set((called[True]["workflow_call"] or {}).get("inputs", {}))
        assert set((called.get("permissions") or {}).items()) <= set(job["permissions"].items())
        if file == "package.yml" and self.world.called[file] == "success":
            assert job["with"]["tests"] == "all"
            self.artifacts |= {folder.name: folder for folder in self.world.artifacts.iterdir()}
        return self.world.called[file]

    def action(self, name, job, step, steps, folder):
        action, given = step["uses"].split("@")[0], {key: self.value(value, name, steps) for key, value in step.get("with", {}).items()}
        if action == "actions/checkout":
            assert job["permissions"].get("contents") in ("read", "write")
            assert given == {"persist-credentials": "False"}
            shutil.copytree(self.world.tree, folder, dirs_exist_ok=True)
        elif action == "actions/download-artifact":
            for artifact in [artifact for artifact in self.artifacts if fnmatch(artifact, given["pattern"])]:
                shutil.copytree(self.artifacts[artifact], folder / given["path"], dirs_exist_ok=True)
        elif action == "actions/upload-artifact":
            kept = Path(tempfile.mkdtemp(dir=self.world.runner))
            shutil.copy(folder / given["path"], kept)
            assert given["name"] not in self.artifacts or given["overwrite"] == "True"
            self.artifacts[given["name"]] = kept
        elif action == "actions/attest":
            assert (job["permissions"].get("id-token"), job["permissions"].get("attestations")) == ("write", "write")
            if self.world.fail == "attest":
                raise RuntimeError("the attestation fails")
            self.attested.append((folder / given["subject-checksums"]).read_text())
            with (self.world.home / "calls.txt").open("a") as calls:
                calls.write("attest\n")
        else:
            raise KeyError(action)
        return {}

    def shell(self, name, job, step, steps, folder):
        script = step["run"]
        assert "${{" not in script, f"an expression in the script of {name}: {step['name']}"
        file, output = folder / ".step.sh", folder / ".output"
        file.write_text(script)
        output.write_text("")
        texts = {**self.workflow["env"], **job.get("env", {}), **step.get("env", {})}
        environment = {key: self.value(text, name, steps) for key, text in texts.items()} | {
            "PATH": f"{self.world.runner}/bin:/usr/bin:/bin", "HOME": str(folder), "LANG": "C.UTF-8",
            "GH_CONFIG_DIR": str(folder / ".no-login"),
            "GITHUB_ACTIONS": "true", "GITHUB_REPOSITORY": NAME, "GITHUB_REF": self.github["ref"], "GITHUB_SHA": self.sha,
            "GITHUB_SERVER_URL": "https://github.com", "GITHUB_OUTPUT": str(output),
            "GITHUB_STEP_SUMMARY": str(self.world.runner / "summary.md"),
            "STANDIN": str(self.world.home), "STANDIN_FAIL": self.world.fail, "STANDIN_WEB": str(self.world.web),
            "STANDIN_PERMISSIONS": json.dumps(job["permissions"])}
        assert self.workflow["defaults"]["run"]["shell"] == "bash"
        done = subprocess.run(["bash", "--noprofile", "--norc", "-eo", "pipefail", str(file)], env=environment, text=True,
                              cwd=folder / step.get("working-directory", "."), stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        self.output += done.stdout
        file.unlink()
        done.check_returncode()
        return outputs_in(output.read_text())


def outputs_in(text):
    """What a step wrote into GITHUB_OUTPUT: "name=value", or "name<<END", lines and END."""
    values, lines = {}, iter(text.splitlines())
    for line in lines:
        if found := re.fullmatch(r"([\w-]+)<<(\S+)", line):
            values[found[1]] = "\n".join(iter(lambda: next(lines), found[2]))
        else:
            name, value = line.split("=", 1)
            values[name] = value
    return values


def stand_ins(world):
    """gh and curl for the steps, before the real ones on PATH."""
    folder = world.runner / "bin"
    folder.mkdir()
    (folder / "gh").write_text(f'#!/bin/sh\nexec "{sys.executable}" "{HERE / "gh.py"}" "$@"\n')
    (folder / "curl").write_text('#!/bin/bash\nwhile [[ $1 != -o ]]; do shift; done\ncp "$STANDIN_WEB/$(basename "$3")" "$2"\n')
    for file in folder.iterdir():
        file.chmod(0o755)


# The cases. Each gets a World with a green CI for main and all packages, and says what it expects.

CASES = []


def case(function):
    CASES.append(function)
    return function


def expect(run, results, *texts, absent=()):
    """How the jobs that were not skipped end, and what stands in the output."""
    ended = " ".join(f"{name}:{result}" for name, result in run.results.items() if result != "skipped")
    assert ended == results, f"expected {results}, got {ended}"
    for text in texts:
        assert text in run.output, f"the output lacks: {text}"
    for text in absent:
        assert text not in run.output, f"the output holds: {text}"
    assert "the stand-in does not know" not in run.output and "Traceback" not in run.output


def nothing_made(world):
    state = world.read()
    assert not state["releases"] and not state["tags"], "something was made"
    assert "release create" not in world.calls()


def not_public(world, run, attested=False):
    assert world.release()["draft"] and bool(run.attested) == attested
    assert attested or not world.read()["tags"]


def drafted(world):
    run = Run(world)
    expect(run, "gate:success package:success draft:success")
    return run


@case
def a_draft_is_made_when_ci_was_green(world):
    drafted(world)
    draft = world.release()
    assert (draft["draft"], draft["prerelease"], draft["target_commitish"]) == (True, True, MAIN)
    assert draft["name"] == "QtRocket " + world.version.removesuffix(".0")
    assert len(draft["assets"]) == 5 + len(world.sources) + 1 and "@" not in draft["body"]
    assert f"`QtRocket-{world.version}-windows-x86_64.zip`" in draft["body"] and f"Qt {world.qt} under" in draft["body"]
    assert not world.read()["tags"]


@case
def ci_runs_when_it_was_not_green(world):
    world.write(runs=[])
    world.add_run("ci.yml", "push", "failure")
    expect(Run(world), "gate:success ci:success package:success draft:success", absent=["CI is still running"])


@case
def ci_runs_again_while_it_still_runs(world):
    world.write(runs=[])
    world.add_run("ci.yml", "push", "", status="in_progress")
    expect(Run(world), "gate:success ci:success package:success draft:success", "CI is still running for this commit")


@case
def a_pull_requests_ci_does_not_count(world):
    world.write(runs=[])
    world.add_run("ci.yml", "pull_request", "success")
    expect(Run(world), "gate:success ci:success package:success draft:success")


@case
def a_failed_ci_makes_nothing(world):
    world.write(runs=[])
    world.called["ci.yml"] = "failure"
    expect(Run(world), "gate:success ci:failure package:success")
    nothing_made(world)


@case
def failed_packages_make_nothing_and_a_rerun_goes_on(world):
    world.called["package.yml"] = "failure"
    run = Run(world)
    expect(run, "gate:success package:failure")
    nothing_made(world)
    world.called["package.yml"] = "success"
    expect(run.go_on(), "gate:success package:success draft:success", absent=["=== gate"])


@case
def only_main_is_released(world):
    for mode in ("draft", "publish"):
        for ref in ("refs/heads/packaging/x", "refs/tags/main"):
            expect(Run(world, mode, ref), "gate:failure", f"::error::Release runs from main only, not from {ref}")
    nothing_made(world)


@case
def a_tag_stops_the_draft(world):
    world.write(tags={TAG: {"object": OLD, "type": "commit", "commit": OLD}})
    expect(Run(world), "gate:failure", f"{TAG} exists already. Raise VERSION", "There is a tag, but no public release",
           f"gh api --method DELETE repos/{NAME}/git/refs/tags/{TAG}")
    assert not world.release()


@case
def a_draft_stops_the_draft(world):
    world.add_release()
    expect(Run(world), "gate:failure", f"There is a draft for {TAG} already: https://example/0. Publish it")
    assert len(world.read()["releases"]) == 1


@case
def a_public_release_stops_the_draft(world):
    world.add_release(draft=False)
    world.write(tags={TAG: {"object": MAIN, "type": "commit", "commit": MAIN}})
    expect(Run(world), "gate:failure", f"{TAG} exists already. Raise VERSION", absent=["There is a tag, but no public release"])


@case
def other_versions_do_not_stop_the_draft(world):
    world.write(tags={f"{TAG}-rc1": {"object": OLD, "type": "commit", "commit": OLD}})
    world.add_release(tag_name="v0.9.00")
    world.add_release(tag_name="v0.8.0", draft=False)
    drafted(world)


@case
def the_token_must_be_allowed_to_see_drafts(world):
    world.add_release()
    world.edit(".github/workflows/release.yml", "contents: write   # nothing is written", "contents: read   # nothing is written")
    # What the gate would miss without the permission, the draft job, which has it, still finds.
    expect(Run(world), "gate:success package:success draft:failure", "There is a draft for")


@case
def a_draft_made_meanwhile_stops_the_draft(world):
    world.hooks["draft"] = lambda github: github.add_release()
    expect(Run(world), "gate:success package:success draft:failure", f"There is a draft for {TAG} already")
    assert "release create" not in world.calls()


@case
def a_missing_an_extra_and_an_implausible_package_stop_the_draft(world):
    (world.artifacts / "package-windows" / f"QtRocket-{VERSION}-windows-x86_64.zip").rename(
        world.artifacts / "package-windows" / "QtRocket-0.8.0-windows-x86_64.zip")
    make_file(world.artifacts / "package-macos" / f"QtRocket-{VERSION}-macos-universal.dmg", 3)
    (world.artifacts / "package-linux" / ".hidden").write_text("")
    expect(Run(world), "gate:success package:success draft:failure",
           f"::error::QtRocket-{VERSION}-windows-x86_64.zip is missing",
           "::error::QtRocket-0.8.0-windows-x86_64.zip is no file of this release", "::error::.hidden is no file of this release",
           f"::error::QtRocket-{VERSION}-macos-universal.dmg has 3000000 bytes; 30 to 140 MB are plausible")
    nothing_made(world)


@case
def a_placeholder_stops_the_draft(world):
    world.edit(".github/release-notes.md", "### Source code", "### Source code of @NAME@")
    expect(Run(world), "gate:failure", "A placeholder is left in the release page, line", "### Source code of @NAME@")
    nothing_made(world)


@case
def a_page_that_names_other_files_stops_the_draft(world):
    world.edit(".github/workflows/package.yml", f"QT_RELEASE_VERSION: '{world.qt}'", "QT_RELEASE_VERSION: '6.99.0'")
    expect(Run(world), "gate:failure",
           "The release page names qtbase-everywhere-src-6.99.0.tar.xz, which is no file of this release",
           f"The release page does not name qtbase-everywhere-src-{world.qt}.tar.xz")
    nothing_made(world)


@case
def a_wrong_source_stops_the_draft(world):
    make_file(world.web / world.sources[0], 2)
    expect(Run(world), "gate:success package:success draft:failure", "FAILED")
    nothing_made(world)


@case
def a_bad_or_missing_list_of_sources_stops_the_draft(world):
    file = world.tree / SOURCES
    lines = file.read_text()
    for text, message in (("# nothing\n", "release-sources.txt lists no file"),
                          (lines + f"{'0' * 64}  a name.zip  https://sources.example/a", "has a line that is not '<sha256>"),
                          (lines + f"{'0' * 64}  more.zip  https://sources.example/more.zip", "does not name more.zip")):
        file.write_text(text)   # the last two without a line end
        expect(Run(world), "gate:failure", message)
    file.unlink()
    expect(Run(world), "gate:failure", "There is no /")
    nothing_made(world)


@case
def a_version_has_three_numbers(world):
    world.edit("CMakeLists.txt", f"VERSION {VERSION}", "VERSION 0.9")
    expect(Run(world), "gate:failure", "The version '0.9' has not three numbers")


@case
def version_1_is_no_trial_and_no_prerelease(world):
    world.edit("CMakeLists.txt", f"VERSION {VERSION}", "VERSION 1.0.0")
    for folder in world.artifacts.iterdir():
        for file in folder.iterdir():
            file.rename(folder / file.name.replace(VERSION, "1.0.0"))
    expect(Run(world), "gate:failure", "The page of 1.0.0 still speaks of a trial version")
    world.edit(".github/release-notes.md", "This is a trial version.", "This is it.")
    world.version, world.tag = "1.0.0", "v1.0.0"
    drafted(world)
    assert world.release()["name"] == "QtRocket 1.0" and not world.release()["prerelease"]
    expect(Run(world, "publish"), "gate:success check:success attest:success publish:success")
    assert not world.release()["prerelease"]


@case
def an_interrupted_upload_is_told_and_repaired(world):
    world.fail = "upload"
    run = Run(world)
    expect(run, "gate:success package:success draft:failure", f"delete it (gh release delete {TAG} --yes), then re-run")
    expect(Run(world, "publish"), "gate:success check:failure", "SHA256SUMS is missing")
    world.fail = ""
    world.write(releases=[])
    expect(run.go_on(), "gate:success package:success draft:success", absent=["=== gate", "=== package"])
    expect(Run(world, "publish"), "gate:success check:success attest:success publish:success")


@case
def main_moves_on_while_the_draft_is_made(world):
    world.hooks["draft"] = lambda github: github.write(main=OLD)
    run = Run(world)
    expect(run, "gate:success package:success draft:success", f"main is at {OLD} now", "::warning::This draft can be looked at")
    world.hooks = {}
    published = Run(world, "publish")
    expect(published, "gate:success check:failure", f"The draft is of the commit {MAIN}, but main is at {OLD}")
    not_public(world, published)


def with_other_workflows(world):
    world.write(main=OLD, workflows={OLD: "others"})


@case
def other_workflow_files_on_main_stop_the_draft(world):
    world.hooks["draft"] = with_other_workflows
    expect(Run(world), "gate:success package:success draft:failure", f"main is at {OLD} now", "::error::main has other workflow",
           absent=["HTTP 403", "::warning::"])
    nothing_made(world)


@case
def main_moves_on_after_the_check(world):
    drafted(world)
    world.hooks["publish"] = lambda github: github.write(main=OLD)
    expect(Run(world, "publish"), "gate:success check:success attest:success publish:success", f"main is at {OLD} now",
           "This does not matter", absent=["::warning::"])
    assert not world.release()["draft"]


@case
def other_workflow_files_on_main_stop_the_publication_before_the_tag(world):
    drafted(world)
    world.hooks["publish"] = with_other_workflows
    run = Run(world, "publish")
    expect(run, "gate:success check:success attest:success publish:failure", "::error::main has other workflow files by now",
           absent=["HTTP 403"])
    not_public(world, run, attested=True)
    assert not world.read()["tags"] and "release edit" not in world.calls()


@case
def other_workflow_files_on_main_after_the_tag_need_a_new_draft(world):
    drafted(world)
    world.fail = "edit"
    run = Run(world, "publish")
    expect(run, "gate:success check:success attest:success publish:failure", "HTTP 502")
    world.fail = ""
    with_other_workflows(world)
    expect(run.go_on(), "gate:success check:success attest:success publish:failure", "::error::main has other workflow files",
           f"gh api --method DELETE repos/{NAME}/git/refs/tags/{TAG}", f"gh release delete {TAG} --yes",
           absent=["HTTP 403", "=== attest"])
    assert world.release()["draft"] and world.read()["tags"][TAG]["commit"] == MAIN
    world.write(tags={}, releases=[])   # as the message says
    expect(Run(world), "gate:success ci:success package:success draft:success")
    expect(Run(world, "publish"), "gate:success check:success attest:success publish:success")
    assert world.read()["tags"][TAG]["commit"] == world.release()["target_commitish"] == OLD


@case
def the_draft_is_published(world):
    drafted(world)
    run = Run(world, "publish")
    expect(run, "gate:success check:success attest:success publish:success", "The files are those of the run", "is public: https")
    release, state = world.release(), world.read()
    assert (release["draft"], release["prerelease"]) == (False, True)
    assert state["tags"] == {world.tag: {"object": MAIN, "type": "commit", "commit": MAIN}}
    subjects = dict(reversed(line.split("  ")) for line in run.attested[0].splitlines())
    assert len(run.attested) == 1 and len(subjects) == 5 and all(name.startswith("QtRocket-") for name in subjects)
    assert all(f"sha256:{subjects[asset['name']]}" == asset["digest"] for asset in release["assets"] if asset["name"] in subjects)
    calls = world.calls().splitlines()
    order = [next(i for i, call in enumerate(calls) if call.startswith(start))
             for start in ("release download", "attest", "api --method POST", "release edit")]
    assert order == sorted(order) and calls.count("release create") == 0
    expect(Run(world, "publish"), "gate:success check:failure", f"{world.tag} is public already")
    expect(Run(world), "gate:failure", f"{world.tag} exists already")


@case
def without_a_draft_nothing_is_published(world):
    expect(Run(world, "publish"), "gate:success check:failure", f"There is no draft for {TAG}")
    nothing_made(world)


@case
def two_drafts_are_not_published(world):
    drafted(world)
    world.add_release()
    run = Run(world, "publish")
    expect(run, "gate:success check:failure", f"There is more than one release for {TAG}", "https://example/1")
    not_public(world, run)


@case
def a_changed_missing_or_extra_file_is_not_published(world):
    drafted(world)
    appimage, zipped = f"QtRocket-{VERSION}-linux-x86_64.AppImage", f"QtRocket-{VERSION}-windows-x86_64.zip"
    original = world.home / "original"
    shutil.copytree(world.home / "assets" / str(world.release()["id"]), original)

    def restored(folder):
        shutil.rmtree(folder)
        shutil.copytree(original, folder)

    def listed(change):
        """Changes the text of SHA256SUMS."""
        return lambda folder: (folder / "SHA256SUMS").write_text(change((original / "SHA256SUMS").read_text()))

    def exchanged(name, megabytes):
        return lambda folder: make_file(folder / name, megabytes)

    def exchanged_with_its_checksum(name, megabytes):
        def change(folder):
            exchanged(name, megabytes)(folder)
            listed(lambda sums: sums.replace(checksum(original / name), checksum(folder / name)))(folder)
        return change
    source = world.sources[0]
    for change, text in ((exchanged(appimage, 42), f"{appimage} is not the file of SHA256SUMS"),
                         (lambda folder: (folder / zipped).unlink(), f"{zipped} is missing"),
                         (lambda folder: (folder / "more.zip").write_text("x"), "more.zip is no file of this release"),
                         (listed(lambda sums: sums.split("\n", 1)[1]), f"{appimage} is not in SHA256SUMS"),
                         (listed(lambda sums: sums + f"{'0' * 64}  more.zip\n"), "SHA256SUMS lists 'more.zip'"),
                         (exchanged_with_its_checksum(source, 2), f"{source} is not the file of release-sources.txt"),
                         (exchanged_with_its_checksum(appimage, 42), "No successful draft run of this commit made files")):
        world.change_draft(change)
        run = Run(world, "publish")
        expect(run, "gate:success check:failure", text)
        not_public(world, run)
        world.change_draft(restored)
    expect(Run(world, "publish"), "gate:success check:success attest:success publish:success")


@case
def a_draft_of_a_failed_run_is_not_published(world):
    drafted(world)
    world.write(runs=[run | {"conclusion": "failure"} for run in world.read()["runs"]])
    run = Run(world, "publish")
    expect(run, "gate:success check:failure", "No successful draft run of this commit")
    not_public(world, run)


@case
def a_page_with_a_placeholder_is_not_published(world):
    drafted(world)
    releases = world.read()["releases"]
    releases[0]["body"] += "\nThanks to @VERSION@"
    world.write(releases=releases)
    run = Run(world, "publish")
    expect(run, "gate:success check:failure", "A placeholder is left in the release page")
    not_public(world, run)


@case
def a_tag_of_another_commit_stops_the_publication(world):
    drafted(world)
    world.write(tags={TAG: {"object": "c" * 40, "type": "tag", "commit": OLD}})
    run = Run(world, "publish")
    expect(run, "gate:success check:failure", f"The tag {TAG} exists already and names the commit {OLD}, not the draft's, {MAIN}")
    assert world.release()["draft"] and not run.attested


@case
def a_tag_of_another_commit_set_after_the_check_stops_the_publication(world):
    drafted(world)
    world.hooks["publish"] = lambda github: github.write(tags={TAG: {"object": OLD, "type": "commit", "commit": OLD}})
    run = Run(world, "publish")
    expect(run, "gate:success check:success attest:success publish:failure", f"names the commit {OLD}, not {MAIN}. The draft was")
    assert world.release()["draft"]


@case
def a_failed_attestation_leaves_the_draft(world):
    drafted(world)
    world.fail = "attest"
    run = Run(world, "publish")
    expect(run, "gate:success check:success attest:failure")
    not_public(world, run)
    world.fail = ""
    expect(run.go_on(), "gate:success check:success attest:success publish:success", absent=["=== check"])


@case
def a_publication_that_stops_after_the_tag_goes_on(world):
    drafted(world)
    world.fail = "edit"
    run = Run(world, "publish")
    expect(run, "gate:success check:success attest:success publish:failure", "HTTP 502")
    not_public(world, run, attested=True)
    assert world.read()["tags"][TAG]["commit"] == MAIN
    world.fail = ""
    expect(run.go_on(), "gate:success check:success attest:success publish:success", "Reference already exists",
           absent=["=== check", "=== attest"])
    assert not world.release()["draft"] and len(run.attested) == 1


@case
def a_new_publication_accepts_the_tag_of_an_interrupted_one(world):
    drafted(world)
    world.write(tags={TAG: {"object": "c" * 40, "type": "tag", "commit": MAIN}})
    expect(Run(world, "publish"), "gate:success check:success attest:success publish:success")
    assert not world.release()["draft"]


@case
def without_its_tag_a_draft_stays_one(world):
    drafted(world)
    world.fail = "tag"
    run = Run(world, "publish")
    expect(run, "gate:success check:success attest:success publish:failure", "GitHub did not make the tag")
    not_public(world, run, attested=True)
    assert "release edit" not in world.calls()


@case
def a_file_exchanged_after_the_check_is_not_published(world):
    drafted(world)
    world.hooks["publish"] = lambda github: github.change_draft(
        lambda folder: make_file(folder / f"QtRocket-{VERSION}-windows-x86_64.zip", 26))
    run = Run(world, "publish")
    expect(run, "gate:success check:success attest:success publish:failure", "The files of the draft have changed")
    assert world.release()["draft"] and not world.read()["tags"]


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--packages", type=Path, help="a directory with the five packages of the version in CMakeLists.txt")
    parser.add_argument("--show", action="store_true", help="show what the steps print, and the calls of gh")
    parser.add_argument("cases", nargs="*", help="run these cases only")
    options = parser.parse_args()
    # The cases for real packages: the others break or rename them.
    chosen = [a_draft_is_made_when_ci_was_green, the_draft_is_published] if options.packages else CASES
    failed = 0
    for function in [one for one in chosen if not options.cases or one.__name__ in options.cases]:
        with tempfile.TemporaryDirectory(dir=os.environ.get("TMPDIR", "/var/tmp")) as folder:
            world = World(Path(folder), options.packages)
            stand_ins(world)
            try:
                function(world)
                print(f"ok      {function.__name__}")
            except AssertionError as error:
                failed += 1
                print(f"FAILED  {function.__name__}: {error}")
            if options.show:
                print(world.log, "=== the calls of gh", world.calls(), sep="\n")
    print(f"{failed} of {len(chosen)} failed" if failed else "all as expected")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
