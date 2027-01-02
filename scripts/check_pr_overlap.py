#!/usr/bin/env python3
"""Will this branch collide with the other open pull requests?

A conflict found on GitHub costs a merge, a regenerate and a full CI matrix
(two hours here) - and on a busy day it is found again an hour later, because
another pull request merged in the meantime. Most of those collisions were
predictable before the push: two branches editing the same lines, two branches
choosing the same version for one application. This predicts them.

    python3 scripts/check_pr_overlap.py                       # open PRs via gh, else recent branches
    python3 scripts/check_pr_overlap.py --branches claude/a claude/b
    python3 scripts/check_pr_overlap.py --days 7              # fallback window
    python3 scripts/check_pr_overlap.py --paths <file|dir> ...  # who else is in these files?

For every other branch it simulates the order GitHub will see: that branch
merged into the base first, then this branch merged on top (git merge-tree, so
nothing in the working tree is touched). It reports

  * CONFLICT - a file that would really conflict. Decide the merge order with
    the other author, or reshape the change: keep edits additive, put a
    change's own text in a file of its own (the changelog.d pattern), and do
    not reformat lines other branches are editing.
  * generated - a generated file (llms.txt, llms-full.txt, a page of the
    wiki's element reference) that conflicts. Not a real conflict, and never
    resolved by hand: they are written on main after the merge
    (llms-regenerate.yml), so a branch carrying them drops them.
  * rebuilt - an English locale catalogue (media/locale/en/*.json, not the
    hand-curated base/ sets) that conflicts. Not a real conflict either:
    whichever branch merges second merges the base and runs
    scripts/extract_ui_strings.py, which rebuilds a conflicted catalogue from
    both sides and the sources - never a hand-merge.
  * by rule - a file whose conflict scripts/merge_main.py resolves by
    itself: both branches added a `// Version:` line to one header history,
    or keys to one translated catalogue (media/locale/<language>/). Not a
    disagreement between the two changes: whichever branch merges second
    runs `python3 scripts/merge_main.py`, which keeps both sides.
  * migrations - both branches add Django migrations to the same application
    (<app>/migrations/0003_*.py). Git merges them without a word and Django
    then runs neither. Not a disagreement either: whichever branch merges
    second runs `python3 scripts/merge_main.py`, which puts its own after
    main's.
  * version collision - an application changelog both branches give the same
    top version (`#### date *x.y.z*`). Git may merge that with no conflict at
    all and ship two releases under one number; renumber one of them.
  * shared files - touched by both but merging cleanly; listed so a reviewer
    knows the branches meet there.

Exit code 1 for a real conflict or a version collision, 0 otherwise (shared
files, regenerations and conflicts resolved by rule alone are 0), so it can
gate a push.

Which branches are "the other open pull requests"? GitHub knows; git does
not. With `gh` installed and authenticated the open pull requests' heads are
asked for. An assistant without `gh` lists them with the GitHub tools
(`mcp__github__list_pull_requests`, state open) and passes their head
branches with --branches. Failing both, unmerged remote branches active in
the last --days days stand in (default 3) - a superset, since a branch whose
pull request was squash-merged or closed still looks unmerged to git.

--paths asks the earlier question, the one for the START of a task: which
open pull requests, and which branches pushed to in the last --days days
that have none yet, already change these files or anything under these
folders? Nothing of this branch is compared - it may
have no change yet - so there is no conflict to predict, only other work to
know about before doing it a second time: two sessions once built the same
decompression limit and the same five fuzz targets for a day, and learned of
each other when the second asked for its pull request (#1492). It lists each
such branch with the files it changes among those named, and exits 0; with
--strict, 1 when there is one. .claude/hooks/check-overlap.sh runs it for
every file a session edits for the first time.

It fetches the base and the compared branches first; --no-fetch skips that.
Standard library only.
"""

import argparse
import datetime
import json
import os
import re
import shutil
import subprocess
import sys

# Whole files written by a generator: a conflict in one is never resolved by
# hand. llms.txt / llms-full.txt and the wiki's element reference
# (scripts/generate_wiki.py: Elements/, Groups/, the two indexes and the
# sidebar - not the hand-written guide pages) are written on main after the
# merge (llms-regenerate.yml), so a branch that still carries them drops them.
GENERATED = {"llms.txt", "llms-full.txt"}
GENERATED_WIKI = re.compile(
    r"^Docs/Wiki/(?:(?:Elements|Groups)/[^/]+\.md|Element-Index\.md|Callback-Index\.md|_Sidebar\.md)$")


def is_generated(path):
    return path in GENERATED or bool(GENERATED_WIKI.match(path))
# Written by scripts/extract_ui_strings.py from the Tr() sites: a conflict in
# one is resolved by merging and running it (it rebuilds a conflicted
# catalogue from both sides). The base sets under base/ are curated by hand.
REBUILT = re.compile(r"^media/locale/en/[^/]+\.json$")

TRANSLATED = re.compile(r"^media/locale/(?!en/)[^/]+/(?:base/)?[^/]+\.json$")

CHANGELOG_TOP = re.compile(r"^####\s+\d{4}-\d{2}-\d{2}\s+\*([0-9][0-9A-Za-z.\-]*)\*")


def git(*args, check=True, stdin=None):
    r = subprocess.run(["git", *args], capture_output=True, text=True, input=stdin)
    if check and r.returncode not in (0, 1):
        raise RuntimeError(f"git {' '.join(args)} failed: {r.stderr.strip()}")
    return r


def ref_exists(ref):
    return git("rev-parse", "--verify", "--quiet", ref + "^{commit}", check=False).returncode == 0


def repo_slug(remote):
    """owner/name of `remote` on GitHub, or None."""
    url = git("remote", "get-url", remote, check=False).stdout.strip()
    m = re.search(r"github\.com[:/]+([^/]+)/([^/]+?)(?:\.git)?/?$", url)
    return f"{m.group(1)}/{m.group(2)}" if m else None


def open_pr_heads(base, remote="origin"):
    """(head branch, number) of the open pull requests against `base`, or
    None when GitHub cannot be asked. `gh pr list` first; where that is
    refused (a session whose gh is allowed the REST API only), the REST list.
    Pull requests from forks are left out: their head is not on the remote."""
    if not shutil.which("gh"):
        return None
    r = subprocess.run(["gh", "pr", "list", "--state", "open", "--base", base,
                        "--limit", "200", "--json", "number,headRefName"],
                       capture_output=True, text=True)
    if r.returncode == 0:
        try:
            return [(item["headRefName"], item["number"]) for item in json.loads(r.stdout)]
        except (ValueError, KeyError, TypeError):
            pass
    slug = repo_slug(remote)
    if not slug:
        return None
    heads = []
    for page in range(1, 4):
        r = subprocess.run(["gh", "api", "-X", "GET", f"repos/{slug}/pulls", "-f", "state=open",
                            "-f", f"base={base}", "-f", "per_page=100", "-f", f"page={page}"],
                           capture_output=True, text=True)
        if r.returncode != 0:
            return None
        try:
            items = json.loads(r.stdout)
            heads += pr_heads_from_rest(items, slug)
        except (ValueError, KeyError, TypeError, AttributeError):
            return None
        if len(items) < 100:
            break
    return heads


def pr_heads_from_rest(items, slug):
    """(head branch, number) from the REST API's pull request list, without
    the pull requests whose head is in another repository (a fork)."""
    heads = []
    for item in items:
        head_repo = ((item.get("head") or {}).get("repo") or {}).get("full_name", "")
        if head_repo.lower() != slug.lower():
            continue
        heads.append((item["head"]["ref"], item["number"]))
    return heads


def touched_among(paths, theirs):
    """The files of `theirs` (what another branch changes) that are one of
    `paths` or lie under one of them. Paths are repository-relative, with
    forward slashes; "." or "" is the whole tree."""
    wanted = [p.strip("/") for p in paths]
    hits = []
    for path in sorted(theirs):
        for want in wanted:
            if want in ("", ".") or path == want or path.startswith(want + "/"):
                hits.append(path)
                break
    return hits


def normalise_paths(paths):
    """`paths` as given on the command line (relative to the current folder,
    or absolute) as repository-relative paths; those outside it are dropped."""
    top = git("rev-parse", "--show-toplevel").stdout.strip()
    out = []
    for path in paths:
        full = os.path.normpath(os.path.join(os.getcwd(), path))
        rel = os.path.relpath(full, top).replace(os.sep, "/")
        if rel == "..":
            continue
        if rel.startswith("../"):
            continue
        out.append(rel)
    return out


def report_paths(paths, others, base_ref, remote):
    """--paths: the branches among `others` that change one of `paths`.
    Prints them; returns how many there are."""
    found = 0
    for name, number in others:
        ref = f"{remote}/{name}"
        if not ref_exists(ref):
            continue
        theirs = changed_files(base_ref, ref)
        if not theirs:
            continue
        hits = touched_among(paths, theirs)
        if not hits:
            continue
        found += 1
        label = (f"PR #{number} ({name})" if number else name)
        shown = ", ".join(hits[:8]) + (f" and {len(hits) - 8} more" if len(hits) > 8 else "")
        print(f"  {label} changes {shown}")
    return found


def recent_branches(remote, base_ref, days, current):
    cutoff = datetime.datetime.now(datetime.timezone.utc) - datetime.timedelta(days=days)
    out = git("for-each-ref", f"refs/remotes/{remote}", "--no-merged", base_ref,
              "--format=%(committerdate:iso-strict) %(refname:short)").stdout
    branches = []
    for line in out.splitlines():
        stamp, _, ref = line.partition(" ")
        name = ref.split("/", 1)[1] if "/" in ref else ref
        if name in ("HEAD", current) or ref == base_ref:
            continue
        try:
            when = datetime.datetime.fromisoformat(stamp)
        except ValueError:
            continue
        if when >= cutoff:
            branches.append((name, None))
    return branches


def changed_files(a, b):
    """The files `b` changes since it left `a`; None when the two share no
    history this clone can see (a shallow clone holding only the tips)."""
    base = git("merge-base", a, b, check=False)
    if base.returncode != 0 or not base.stdout.strip():
        return None
    out = git("diff", "--name-only", base.stdout.strip(), b).stdout
    return set(out.split())


def merge_conflicts(ours, theirs):
    """(clean, conflicted files, tree) for merging `theirs` into `ours`."""
    r = git("merge-tree", "--write-tree", "--name-only", "--no-messages", ours, theirs)
    lines = r.stdout.splitlines()
    tree = lines[0] if lines else ""
    files = sorted({l for l in lines[1:] if l.strip()})
    return r.returncode == 0, files, tree


_merge_main = None


def merge_main():
    """scripts/merge_main.py, whose rules say which conflicts resolve themselves."""
    global _merge_main
    if _merge_main is None:
        import importlib.util
        path = os.path.join(os.path.dirname(os.path.abspath(__file__)), "merge_main.py")
        spec = importlib.util.spec_from_file_location("merge_main", path)
        _merge_main = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(_merge_main)
    return _merge_main


def resolved_by_rule(path, base, ours, theirs):
    """Whether scripts/merge_main.py resolves the conflict in `path` by
    itself, given the file's three versions as text (None: not there)."""
    if base is None or ours is None or theirs is None:
        return False
    rules = merge_main()
    if TRANSLATED.match(path):
        try:
            _, both = rules.merge_catalogue(json.loads(base), json.loads(ours), json.loads(theirs))
        except ValueError:
            return False
        return not both
    if path.startswith("media/locale/"):
        return False
    if os.path.basename(path) == "pyproject.toml":
        # Whose version is above the other's does not matter here: the one
        # that merges second is the one to be above, or needs a new number.
        result = rules.merge_package(base, ours, theirs) or rules.merge_package(base, theirs, ours)
        return result is not None and result[1] == 0
    result = rules.merge_moved_history(path, base, ours, theirs) or rules.merge_history(base, ours, theirs)
    return result is not None and result[1] == 0


def new_migrations(ref, paths):
    """The Django migrations among a branch's changed files that `ref` does
    not have: {folder: {names}}."""
    added = [p for p in paths if p.endswith(".py") and "/migrations/" in f"/{p}"
             and git("cat-file", "-e", f"{ref}:{p}", check=False).returncode != 0]
    return {folder: names for folder, (_, names) in merge_main().migrations_in(added).items()}


def migrations_on_both(ours, theirs):
    """The folders both branches add migrations to, as {folder: {names}} of
    each: which have to be renumbered. The same one on both sides - a branch
    built on the other - is no second one."""
    return [folder for folder in sorted(ours.keys() & theirs.keys())
            if ours[folder] - theirs[folder] and theirs[folder] - ours[folder]]


def file_at(ref, path):
    r = git("show", f"{ref}:{path}", check=False)
    return r.stdout if r.returncode == 0 else None


def changelog_top(ref, path):
    r = git("show", f"{ref}:{path}", check=False)
    if r.returncode != 0:
        return None
    first = r.stdout.split("\n", 1)[0]
    m = CHANGELOG_TOP.match(first)
    return m.group(1) if m else None


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("--base", default="main")
    ap.add_argument("--remote", default="origin")
    ap.add_argument("--branches", nargs="*", help="other branches to compare (open PR heads)")
    ap.add_argument("--days", type=int, default=3,
                    help="fallback: unmerged remote branches active in the last N days")
    ap.add_argument("--no-fetch", action="store_true")
    ap.add_argument("--paths", nargs="+", metavar="PATH",
                    help="instead of comparing this branch: list the other branches that "
                         "change these files or anything under these folders")
    ap.add_argument("--strict", action="store_true",
                    help="with --paths: exit 1 when another branch changes one of them")
    args = ap.parse_args()

    current = git("rev-parse", "--abbrev-ref", "HEAD").stdout.strip()
    base_ref = f"{args.remote}/{args.base}"

    if args.branches:
        others = [(b, None) for b in args.branches if b != current]
        source = "the branches given"
    else:
        heads = open_pr_heads(args.base, args.remote)
        if heads is not None:
            others = [(b, n) for b, n in heads if b != current]
            source = "the open pull requests (gh)"
        else:
            others = None
            source = f"unmerged remote branches active in the last {args.days} days"

    # --paths looks at work that has no pull request yet as well - which is
    # what most work is while it is being done: the recent branches, with
    # the pull request's number on those that have one.
    numbers = {}
    if args.paths and not args.branches:
        numbers = dict(others or [])
        others = None
        source = (f"the open pull requests and the unmerged branches active in the last "
                  f"{args.days} days")

    if not args.no_fetch:
        refspecs = [f"+refs/heads/{args.base}:refs/remotes/{args.remote}/{args.base}"]
        if others is None:
            refspecs = [f"+refs/heads/*:refs/remotes/{args.remote}/*"]
        else:
            refspecs += [f"+refs/heads/{b}:refs/remotes/{args.remote}/{b}" for b, _ in others]
        r = git("fetch", "--quiet", args.remote, *refspecs, check=False)
        if r.returncode != 0:
            print(f"check_pr_overlap: fetch failed, comparing possibly stale refs ({r.stderr.strip()})")

    if others is None:
        others = recent_branches(args.remote, base_ref, args.days, current)
        if numbers:
            recent = {name for name, _ in others}
            others = [(name, numbers.get(name)) for name, _ in others]
            others += [(name, number) for name, number in numbers.items() if name not in recent]
    if not ref_exists(base_ref):
        print(f"check_pr_overlap: {base_ref} not found")
        return 2

    if args.paths:
        paths = normalise_paths(args.paths)
        if not paths:
            print("check_pr_overlap: none of the paths given is in this repository")
            return 2
        shown = ", ".join(paths[:4]) + (f" and {len(paths) - 4} more" if len(paths) > 4 else "")
        print(f"check_pr_overlap: who else changes {shown} - {source}: {len(others)} branch(es)")
        found = report_paths(paths, others, base_ref, args.remote)
        if not found:
            print("  nobody else")
            return 0
        print("\nRead what that work does before starting on the same thing: build on it, "
              "wait for it, or agree who does what - and say which in your reply.")
        return 1 if args.strict else 0

    mine = changed_files(base_ref, "HEAD")
    if mine is None:
        print(f"check_pr_overlap: {current} shares no visible history with {base_ref} - "
              f"a shallow clone; fetch more of it (git fetch --deepen=200 {args.remote} {args.base}) and run again")
        return 2
    print(f"check_pr_overlap: {current} ({len(mine)} files) against {source}: {len(others)} branch(es)")
    if not others:
        print("  nothing to compare - no other open work")
        return 0

    failing = False
    my_migrations = new_migrations(base_ref, mine)
    for name, number in others:
        ref = f"{args.remote}/{name}"
        label = f"{name}" + (f" (PR #{number})" if number else "")
        if not ref_exists(ref):
            print(f"  {label}: not found on {args.remote}")
            continue
        theirs = changed_files(base_ref, ref)
        if theirs is None:
            # A shallow clone sees the branch's tip but not where it left the
            # base: nothing to compare without more history.
            print(f"  {label}: no merge base with {base_ref} in this clone (shallow) - not compared; "
                  f"fetch more history (git fetch --deepen=200 {args.remote} {args.base} {name}) to include it")
            continue
        both = migrations_on_both(my_migrations, new_migrations(base_ref, theirs)) if my_migrations else []
        if both:
            print(f"  {label}: migrations on both sides, which git merges and Django refuses - {', '.join(both)}; "
                  f"whichever merges second: python3 scripts/merge_main.py (it puts its own after main's)")
        shared = sorted(mine & theirs)
        if not shared:
            continue

        # The order GitHub will see: the other branch lands first, then this
        # one on top. If the other branch does not merge into the base
        # cleanly itself, compare the two branches directly instead.
        clean, _, tree = merge_conflicts(base_ref, ref)
        if clean and tree:
            landed = git("commit-tree", tree, "-p", base_ref, "-p", ref,
                         stdin="check_pr_overlap simulation\n").stdout.strip()
            _, conflicted, _ = merge_conflicts(landed, "HEAD")
            note = ""
            other = landed
        else:
            _, conflicted, _ = merge_conflicts(ref, "HEAD")
            note = " (it does not merge into the base cleanly itself - likely stale)"
            other = ref

        # Only files both branches change can conflict between them. The
        # direct comparison of the fallback also sees what the other branch
        # conflicts with main over; that is its problem, not this branch's.
        conflicted = [f for f in conflicted if f in shared]
        real = [f for f in conflicted if not is_generated(f) and not REBUILT.match(f)]
        regen = [f for f in conflicted if is_generated(f)]
        rebuilt = [f for f in conflicted if REBUILT.match(f)]
        # What only looks like a conflict: two entries at the top of one
        # header history, two keys next to each other in one translation.
        by_rule = []
        if real:
            fork = git("merge-base", other, "HEAD", check=False).stdout.strip()
            if fork:
                by_rule = [f for f in real
                           if resolved_by_rule(f, file_at(fork, f), file_at("HEAD", f),
                                               file_at(other, f))]
                real = [f for f in real if f not in by_rule]

        collisions = []
        for path in shared:
            if not path.endswith("CHANGELOG.md"):
                continue
            ours_top, theirs_top = changelog_top("HEAD", path), changelog_top(ref, path)
            base_top = changelog_top(base_ref, path)
            if ours_top and ours_top == theirs_top and ours_top != base_top:
                collisions.append(f"{path} *{ours_top}*")

        if real:
            failing = True
            print(f"  {label}: CONFLICT in {', '.join(real)}{note}")
        if collisions:
            failing = True
            print(f"  {label}: version collision - both top {'; '.join(collisions)}")
        if regen:
            print(f"  {label}: generated, not a real conflict - {', '.join(regen)}; main "
                  f"regenerates them, drop them from the branch: git checkout {base_ref} -- "
                  f"{' '.join(regen)}")
        if by_rule:
            shown = ", ".join(by_rule[:6]) + (f" and {len(by_rule) - 6} more" if len(by_rule) > 6 else "")
            print(f"  {label}: by rule, not a real conflict - {shown}; whichever merges second: "
                  f"python3 scripts/merge_main.py (it keeps both sides' Version lines and "
                  f"merges a translated catalogue key by key)")
        if rebuilt:
            print(f"  {label}: rebuilt, not a real conflict - {', '.join(rebuilt)}; whichever "
                  f"merges second: merge {base_ref}, run python3 scripts/extract_ui_strings.py "
                  f"(never merge it by hand), git add it")
        quiet = [f for f in shared if f not in conflicted]
        if quiet and not real:
            shown = ", ".join(quiet[:6]) + (f" and {len(quiet) - 6} more" if len(quiet) > 6 else "")
            print(f"  {label}: shares {len(quiet)} file(s), merging cleanly - {shown}")

    if failing:
        print("\nAgree the merge order with the other branch's author, or reshape this change "
              "(additive edits, a change's text in a file of its own) before pushing.")
        return 1
    print("  no real conflicts")
    return 0


if __name__ == "__main__":
    sys.exit(main())
