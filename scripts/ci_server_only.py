#!/usr/bin/env python3
"""
ci_server_only - whether a pull request changes only the server packages
(Server/), so that the Build workflow can leave out the applications.

The services under Server/ are Python and have workflows of their own, which
run their tests. The applications are C++ and are not built from them - but for
the files in READ_BY_THE_BUILD. Until this check a one-line change to a server
took a Linux and a Windows runner for the better part of an hour each, after
waiting for them as long as any other.

build.yml's gate runs it on a pull request, in the checkout GitHub makes for
one: the merge of its head into its base, so what the pull request changes is
the difference to the merge's first parent. That is read from git and not from
GitHub's list of the files, which ends at 300 for a path filter.

It says true only when every changed file is one of
    - a file under Server/ that the build does not read,
    - the workflow of a server,
    - a note that goes with a change: Docs/.../changelog.d/*.md, FileHistory/,
at least one of them is a server's, and no label asks the Build for something
(ci:linux-x86_64, ci:macos, ci:UltraFIBU, ...). Anything else, a git error
included, is false: then everything is built, as for any pull request.

Usage (from the repository root):
    python3 scripts/ci_server_only.py                 # the merge checked out
    python3 scripts/ci_server_only.py --base origin/main   # a branch, by hand

Prints server_only=true or server_only=false for $GITHUB_OUTPUT, and why to
stderr. LABELS holds the pull request's labels as a JSON list.

scripts/tests/test_ci_server_only.py also looks for what the build reads of
Server/, so a new such file cannot be forgotten here.
"""
import argparse
import json
import os
import re
import subprocess
import sys

# What the applications and their tests take from Server/. A folder ends in "/".
READ_BY_THE_BUILD = (
    # The end-to-end tests of ChatCube run the relay (Tests/UltraIM), and
    # ChatCubeRulesTest reads its rules.
    "Server/ChatCubeRelay/",
    # Compiled into UltraFeedback: the products its form offers.
    "Server/UltraStorePortal/ultrastore_portal/feedback/products.json",
)

SERVER_WORKFLOWS = {
    f".github/workflows/{name}.yml"
    for name in ("chatcube-relay", "font-mirror", "font-mirror-publish", "oauth-callback",
                 "ultraai-model-server", "ultraai-pool", "ultrastore-portal")
}

NOTES = re.compile(r"Docs/(?:[^/]+/)+changelog\.d/[^/]+\.md|FileHistory/.+\.md")

# Labels of other workflows, which the Build does not read (its gate's `if`).
NOT_THE_BUILDS = {"ci:wasm", "ci:emulator", "ci:ios"}


def read_by_the_build(path):
    """Whether the applications or their tests read this file of Server/."""
    return any(path.startswith(known) if known.endswith("/") else path == known
               for known in READ_BY_THE_BUILD)


def is_a_servers(path):
    """A file of a server that the build does not read, or its workflow."""
    return (path.startswith("Server/") and not read_by_the_build(path)) or path in SERVER_WORKFLOWS


def decide(paths, labels=()):
    """(server only?, why) for the files a pull request changes."""
    asked = [l for l in labels if l.lower().startswith("ci:") and l.lower() not in NOT_THE_BUILDS]
    if asked:
        return False, "a label asks for the build: " + ", ".join(sorted(asked))
    other = [p for p in paths if not is_a_servers(p) and not NOTES.fullmatch(p)]
    if other:
        more = f" and {len(other) - 1} more" if len(other) > 1 else ""
        return False, f"more than server packages is changed: {other[0]}{more}"
    if not any(is_a_servers(p) for p in paths):
        return False, "no server package is changed"
    return True, f"{len(paths)} changed file(s), all of server packages no application is built from"


def git(*args):
    done = subprocess.run(["git", *args], capture_output=True)
    if done.returncode:
        raise RuntimeError(f"git {' '.join(args)}: {done.stderr.decode(errors='replace').strip()}")
    return done.stdout


def changed(base=None):
    """The files that differ from `base` - or, without one, from the first
    parent of the merge checked out. A file that moved is in the list twice,
    where it was and where it is: one that leaves an application's folder for
    Server/ changes the application."""
    if base:
        start = git("merge-base", base, "HEAD").decode().strip()
    else:
        git("rev-parse", "--verify", "--quiet", "HEAD^2")   # not a merge: nothing to go by
        start = "HEAD^1"
    out = git("diff", "--name-only", "--no-renames", "-z", start, "HEAD")
    return [p.decode("utf-8", "surrogateescape") for p in out.split(b"\0") if p]


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("--base", help="compare with where the branch left this ref")
    args = parser.parse_args()
    try:
        labels = json.loads(os.environ.get("LABELS") or "[]") or []
        only, why = decide(changed(args.base), labels)
    except (RuntimeError, ValueError) as error:
        only, why = False, f"cannot tell what is changed ({error})"
    print("server_only=" + ("true" if only else "false"))
    print(("::notice::The applications are not built: " if only else "The applications are built: ") + why,
          file=sys.stderr)


if __name__ == "__main__":
    main()
