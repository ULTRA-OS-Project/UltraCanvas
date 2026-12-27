#!/usr/bin/env python3
"""Put the source archives of GNU and gitlab.freedesktop.org that a vcpkg
manifest needs where vcpkg looks for them first, fetched from other mirrors,
before vcpkg runs.

Why: vcpkg's GNU ports (gperf, libiconv, gettext, ...) download only from
ftpmirror.gnu.org and ftp.gnu.org. When both time out - as they did twice in
one morning for gperf, failing the Android arm64 sysroot after half an hour -
the whole build fails although dozens of other GNU mirrors serve the same
file. vcpkg takes an archive already in its downloads folder when the file's
SHA512 is the one the port names, so fetching it beforehand from any mirror
is enough, and the hash keeps it honest.

pixman, freetype and fontconfig have one address only, gitlab.freedesktop.org,
which refuses build machines from time to time: with 429 (pixman on pull
request #1622, freetype on #1691), or with a page in the archive's place
(pixman on #1691, which cost that run its macOS build). No other site has the
same archive file, but the archive is `git archive` of a tag through GNU gzip,
so the tag taken from a git mirror gives the same file, byte for byte - and
the port's SHA512 decides whether it did.

What it does:
  1. the ports the manifest needs: its dependencies (with the features asked
     for) and theirs, recursively, from the vcpkg checkout's ports/ and any
     overlay port folders - every dependency, platform-qualified or not, so
     the set is never too small;
  2. in each port's portfile.cmake, every vcpkg_download_distfile whose URLS
     name a GNU host, with its FILENAME and SHA512 (${VERSION} and the like
     filled in from the port's vcpkg.json), and every vcpkg_from_gitlab whose
     repository GIT_MIRRORS below lists;
  3. for each archive missing there, or there with another hash: a GNU one
     from the port's own URLs, then the same path on other GNU mirrors; a
     GitLab one made from the tag on each git mirror; until one gives the
     right SHA512. GitLab itself is not asked here: vcpkg does that for what
     is still missing.

Making an archive needs git and GNU gzip. The gzip macOS comes with is another
program, which compresses the same tar to another file: `brew install gzip`.

A failure here is never fatal: vcpkg then tries itself, as before.

Usage:
  vcpkg_seed_gnu_sources.py --vcpkg-root DIR --manifest DIR
                            (--downloads DIR | --asset-cache DIR)
                            [--feature NAME]... [--overlay DIR]... [--mirror URL]...
                            [--dry-run]
  --downloads    vcpkg's downloads folder: each archive under its file name
  --asset-cache  the folder of a file:// asset cache (X_VCPKG_ASSET_SOURCES):
                 each archive under its SHA512, as vcpkg keeps them. For a run
                 that fills such a cache: what vcpkg finds in its downloads
                 folder it does not add to the asset cache.
  --mirror       another GNU tree to try first (its URL ends in /gnu/), e.g. a
                 mirror near the runner
"""

import argparse
import hashlib
import json
import os
import re
import subprocess
import sys
import tempfile
import urllib.request
from functools import partial
from pathlib import Path

# The same tree on other hosts, tried after the port's own URLs: the GNU
# project's mirror list (https://www.gnu.org/prep/ftp.html), spread over
# continents and operators.
MIRRORS = [
    "https://mirrors.kernel.org/gnu/",
    "https://mirror.csclub.uwaterloo.ca/gnu/",
    "https://mirrors.ocf.berkeley.edu/gnu/",
    "https://ftp.fau.de/gnu/",
    "https://mirror.us-midwest-1.nexcess.net/gnu/",
    "https://mirrors.dotsrc.org/gnu/",
]
GNU_PATH = re.compile(r"https?://(?:ftpmirror\.gnu\.org|ftp\.gnu\.org/pub|ftp\.gnu\.org)/gnu/(.+)$")
DISTFILE = re.compile(r"vcpkg_download_distfile\s*\((.*?)\)", re.S)

# Git mirrors of the repositories vcpkg_from_gitlab ports name, the projects'
# own first. A mirror needs no trust: what its tag gives is used only when it
# is, byte for byte, the archive the port's SHA512 stands for.
GIT_MIRRORS = {
    "gitlab.freedesktop.org/freetype/freetype": [
        "https://github.com/freetype/freetype",
    ],
    "gitlab.freedesktop.org/fontconfig/fontconfig": [
        "https://github.com/fontconfig/fontconfig",
        "https://github.com/NoMercy-CI-Mirrors/fontconfig",
    ],
    "gitlab.freedesktop.org/pixman/pixman": [
        "https://github.com/X11Libre/mirror.fdo.pixman",
        "https://github.com/sailfishos-mirror/pixman",
        "https://github.com/NoMercy-CI-Mirrors/pixman",
    ],
}
FROM_GITLAB = re.compile(r"vcpkg_from_gitlab\s*\((.*?)\)", re.S)
STRING_REPLACE = re.compile(r'string\s*\(\s*REPLACE\s+"([^"]*)"\s+"([^"]*)"\s+(\w+)\s+"([^"]*)"\s*\)')
# Where GNU gzip may be: on PATH, or in Homebrew's own folder of the formula.
GZIPS = ["gzip", "/opt/homebrew/opt/gzip/bin/gzip", "/usr/local/opt/gzip/bin/gzip"]
TIMEOUT = 60


def log(message):
    print(f"vcpkg_seed_gnu_sources: {message}", file=sys.stderr)


def read_json(path):
    try:
        return json.loads(Path(path).read_text(encoding="utf-8"))
    except (OSError, ValueError):
        return None


def port_dir(name, ports_roots):
    for root in ports_roots:
        candidate = Path(root) / name
        if (candidate / "vcpkg.json").is_file():
            return candidate
    return None


def dependency_names(entries, chosen_features=()):
    """Names from a dependencies list; features named on a dependency count."""
    out = []
    for entry in entries or []:
        if isinstance(entry, str):
            out.append((entry, ()))
        elif isinstance(entry, dict) and "name" in entry:
            feats = [f if isinstance(f, str) else f.get("name", "") for f in entry.get("features", [])]
            out.append((entry["name"], tuple(f for f in feats if f)))
    return out


def closure(manifest, features, ports_roots):
    """Every port the manifest can pull in, with the features it asks of each."""
    wanted = {}
    queue = list(dependency_names(manifest.get("dependencies")))
    for feature in features:
        queue += dependency_names(manifest.get("features", {}).get(feature, {}).get("dependencies"))
    while queue:
        name, feats = queue.pop()
        base = name.split(":")[0]
        before = wanted.get(base)
        merged = set(before or ()) | set(feats)
        if before is not None and merged == before:
            continue
        wanted[base] = merged
        directory = port_dir(base, ports_roots)
        if not directory:
            continue
        spec = read_json(directory / "vcpkg.json") or {}
        queue += dependency_names(spec.get("dependencies"))
        names = set(merged)
        if before is None:
            names |= {f if isinstance(f, str) else f.get("name", "") for f in spec.get("default-features", [])}
        for feature in names:
            queue += dependency_names(spec.get("features", {}).get(feature, {}).get("dependencies"))
    return wanted


def substitute(text, spec, more=None):
    version = str(spec.get("version") or spec.get("version-semver") or spec.get("version-date")
                  or spec.get("version-string") or "")
    values = {"VERSION": version, "PORT": spec.get("name", ""), **(more or {})}
    return re.sub(r"\$\{(\w+)\}", lambda m: values.get(m.group(1), m.group(0)), text)


def gnu_archives(directory):
    spec = read_json(directory / "vcpkg.json") or {}
    try:
        portfile = (directory / "portfile.cmake").read_text(encoding="utf-8")
    except OSError:
        return []
    found = []
    for block in DISTFILE.findall(portfile):
        block = substitute(block, spec)
        urls = re.findall(r'"(https?://[^"]+)"', block)
        filename = re.search(r"FILENAME\s+\"?([^\s\")]+)\"?", block)
        sha512 = re.search(r"SHA512\s+([0-9a-fA-F]{128})", block)
        paths = [m.group(1) for m in (GNU_PATH.match(u) for u in urls) if m]
        if not paths or not filename or not sha512 or "${" in filename.group(1) or "${" in paths[0]:
            continue
        found.append((filename.group(1), sha512.group(1).lower(), urls, paths[0]))
    return found


def gitlab_archives(directory):
    """(file name, sha512, git ref, folder in the archive, git mirrors) of every
    archive the port takes from a GitLab whose repository has mirrors."""
    spec = read_json(directory / "vcpkg.json") or {}
    try:
        portfile = (directory / "portfile.cmake").read_text(encoding="utf-8")
    except OSError:
        return []
    variables = {}  # freetype's tag: the version with its dots replaced
    for old, new, name, value in STRING_REPLACE.findall(portfile):
        variables[name] = substitute(value, spec, variables).replace(old, new)
    found = []
    for block in FROM_GITLAB.findall(portfile):
        block = substitute(block, spec, variables)
        values = {}
        for key in ("GITLAB_URL", "REPO", "REF", "SHA512"):
            match = re.search(rf'\b{key}\s+"?([^\s")]+)"?', block)
            values[key] = match.group(1) if match else ""
        host = re.sub(r"^https?://", "", values["GITLAB_URL"]).rstrip("/")
        repo, ref, sha512 = values["REPO"], values["REF"], values["SHA512"].lower()
        mirrors = GIT_MIRRORS.get(f"{host}/{repo}")
        if not mirrors or not ref or "${" in ref or not re.fullmatch(r"[0-9a-f]{128}", sha512):
            continue
        # The names vcpkg_from_gitlab.cmake gives the file and GitLab the folder.
        filename = f"{repo.replace('/', '-')}-{ref.replace('/', '_-')}.tar.gz"
        folder = f"{repo.rsplit('/', 1)[-1]}-{ref.replace('/', '-')}/"
        wanted = ref if re.fullmatch(r"[0-9a-f]{40}", ref) else f"refs/tags/{ref}"
        found.append((filename, sha512, wanted, folder, mirrors))
    return found


def gnu_gzip():
    """GNU gzip's command, or None: another program's file has another hash."""
    for command in GZIPS:
        try:
            said = subprocess.run([command, "--version"], capture_output=True, text=True, timeout=TIMEOUT)
        except (OSError, subprocess.SubprocessError):
            continue
        if re.match(r"gzip \d", said.stdout):
            return command
    return None


def git_archive(url, ref, folder, gzip, target):
    """Write to target the .tar.gz GitLab makes of ref, from the mirror at url."""
    # Never a question for a login: a mirror that has gone is the next one's turn.
    env = dict(os.environ, GIT_TERMINAL_PROMPT="0", GIT_ASKPASS="true",
               GIT_HTTP_LOW_SPEED_LIMIT="1000", GIT_HTTP_LOW_SPEED_TIME="30")
    with tempfile.TemporaryDirectory(prefix="vcpkg-seed-") as repo:
        git = ["git", "-C", repo, "-c", "credential.helper=", "-c", "tar.umask=0002"]
        for step in (["init", "-q", "--bare"], ["fetch", "-q", "--depth", "1", "--no-tags", url, ref]):
            subprocess.run(git + step, env=env, check=True, timeout=2 * TIMEOUT, stdin=subprocess.DEVNULL,
                           stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        tar = Path(repo) / "archive.tar"
        subprocess.run(git + ["archive", "--format=tar", f"--prefix={folder}", "-o", str(tar), "FETCH_HEAD^{commit}"],
                       env=env, check=True, timeout=TIMEOUT, stderr=subprocess.DEVNULL)
        with open(tar, "rb") as source, open(target, "wb") as out:
            subprocess.run([gzip, "-n"], stdin=source, stdout=out, check=True, timeout=TIMEOUT)


def sha512_of(path):
    digest = hashlib.sha512()
    with open(path, "rb") as f:
        for chunk in iter(lambda: f.read(1 << 20), b""):
            digest.update(chunk)
    return digest.hexdigest()


def fetch(url, target):
    request = urllib.request.Request(url, headers={"User-Agent": "vcpkg-seed/1"})
    with urllib.request.urlopen(request, timeout=TIMEOUT) as response, open(target, "wb") as out:
        while True:
            chunk = response.read(1 << 20)
            if not chunk:
                break
            out.write(chunk)


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("--vcpkg-root", required=True)
    parser.add_argument("--manifest", required=True, help="the folder holding vcpkg.json")
    where = parser.add_mutually_exclusive_group(required=True)
    where.add_argument("--downloads", help="vcpkg's downloads folder")
    where.add_argument("--asset-cache", help="the folder of a file:// asset cache")
    parser.add_argument("--feature", action="append", default=[])
    parser.add_argument("--overlay", action="append", default=[], help="an overlay ports folder")
    parser.add_argument("--mirror", action="append", default=[], help="a GNU tree ending in /gnu/, tried first")
    parser.add_argument("--dry-run", action="store_true")
    args = parser.parse_args()

    manifest = read_json(Path(args.manifest) / "vcpkg.json")
    if manifest is None:
        log(f"no vcpkg.json in {args.manifest}; nothing to seed")
        return 0
    ports_roots = list(args.overlay) + [str(Path(args.vcpkg_root) / "ports")]
    place = Path(args.asset_cache or args.downloads)
    place.mkdir(parents=True, exist_ok=True)

    # file name: (port, sha512, [(where it comes from, what writes it to a path)])
    archives = {}
    gzip = gnu_gzip()
    first = [m if m.endswith("/") else m + "/" for m in args.mirror]
    for name in sorted(closure(manifest, args.feature, ports_roots)):
        directory = port_dir(name, ports_roots)
        if not directory:
            continue
        for filename, sha512, urls, gnu_path in gnu_archives(directory):
            candidates = [m + gnu_path for m in first] + urls + [m + gnu_path for m in MIRRORS]
            archives[filename] = (name, sha512, [(url, partial(fetch, url)) for url in candidates])
        for filename, sha512, ref, folder, mirrors in gitlab_archives(directory):
            if not gzip:
                log(f"{filename} ({name}): needs GNU gzip to make (brew install gzip); vcpkg will try itself")
                continue
            archives[filename] = (name, sha512, [
                (f"{url} {ref}", partial(git_archive, url, ref, folder, gzip)) for url in mirrors])
    if not archives:
        log("the manifest needs no archive this script has mirrors for")
        return 0

    for filename, (port, sha512, sources) in sorted(archives.items()):
        target = place / (sha512 if args.asset_cache else filename)
        if target.is_file() and sha512_of(target) == sha512:
            log(f"{filename} ({port}): already there")
            continue
        if args.dry_run:
            log(f"{filename} ({port}): would fetch from {len(sources)} places, first {sources[0][0]}")
            continue
        unchecked = place / (target.name + ".seed-part")
        for source, write in sources:
            try:
                write(unchecked)
                if sha512_of(unchecked) != sha512:
                    log(f"{filename}: {source} gave another file; next mirror")
                    continue
                os.replace(unchecked, target)
                log(f"{filename} ({port}): from {source}")
                break
            except Exception as error:  # a mirror down, slow or refusing: the next one
                log(f"{filename}: {source} failed ({error.__class__.__name__}); next mirror")
        else:
            log(f"{filename} ({port}): no mirror had it; vcpkg will try itself")
        if unchecked.exists():
            unchecked.unlink()
    return 0


if __name__ == "__main__":
    sys.exit(main())
