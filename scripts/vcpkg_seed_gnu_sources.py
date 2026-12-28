#!/usr/bin/env python3
"""Put the GNU source archives a vcpkg manifest needs into vcpkg's download
cache, fetched from other GNU mirrors, before vcpkg runs - and the
gitlab.freedesktop.org archives that have a mirror on GitHub.

Why: vcpkg's GNU ports (gperf, libiconv, gettext, ...) download only from
ftpmirror.gnu.org and ftp.gnu.org. When both time out - as they did twice in
one morning for gperf, failing the Android arm64 sysroot after half an hour -
the whole build fails although dozens of other GNU mirrors serve the same
file. gitlab.freedesktop.org answers 429 (too many requests) for a while
once CI has asked it often - FreeType failed the Android arm64 sysroot of
pull request #1688 so - or sends a page in the archive's place, which cost
pull request #1691 its macOS build for want of pixman. FreeType's and
fontconfig's maintainers publish the same repository on GitHub, and others
keep pixman's there; GitHub's archive of a tag is the same file. vcpkg takes
an archive already in its downloads folder when the file's
SHA512 is the one the port names, so fetching it beforehand from any mirror
is enough, and the hash keeps it honest.

What it does:
  1. the ports the manifest needs: its dependencies (with the features asked
     for) and theirs, recursively, from the vcpkg checkout's ports/ and any
     overlay port folders - every dependency, platform-qualified or not, so
     the set is never too small;
  2. in each port's portfile.cmake, every vcpkg_download_distfile whose URLS
     name a GNU host, with its FILENAME and SHA512 (${VERSION} and the like
     filled in from the port's vcpkg.json);
  3. every vcpkg_from_gitlab on gitlab.freedesktop.org whose repository is
     in GITLAB_MIRRORS, with the file name vcpkg_from_gitlab gives it;
  4. for each archive missing from the downloads folder, or there with
     another hash: the GitHub mirrors first for a GitLab archive, then the
     port's own URLs, then the same path on other GNU mirrors, until one
     gives the right SHA512.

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
                 folder it does not add to the cache.
  --mirror       another GNU tree to try first (its URL ends in /gnu/), e.g. a
                 mirror near the runner
"""

import argparse
import hashlib
import json
import os
import re
import sys
import urllib.request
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
# gitlab.freedesktop.org repositories that are on GitHub too, by their GitHub
# names: their owners' own, or for pixman, which has none, copies others keep.
# The archive of a tag there is byte for byte the GitLab one (checked for
# FreeType VER-2-14-3, fontconfig 2.17.1 and pixman 0.46.4: the SHA512s
# vcpkg's ports name), if the copy has the same repository name - the archive's
# folder carries it, so X11Libre/mirror.fdo.pixman will not do. The hash check
# still decides, so a mirror that differs is never used.
GITLAB_HOST = "gitlab.freedesktop.org"
GITLAB_MIRRORS = {
    "freetype/freetype": ["freetype/freetype"],
    "fontconfig/fontconfig": ["fontconfig/fontconfig"],
    "pixman/pixman": ["NoMercy-CI-Mirrors/pixman", "sailfishos-mirror/pixman"],
}
# Checked and left out (2026-12-27), so nobody checks again blindly: libtiff's
# mirror (gitlab.com, not freedesktop.org) lacks the tag; cairo is a release
# tarball on cairographics.org alone.
GITLAB = re.compile(r"vcpkg_from_gitlab\s*\((.*?)\)", re.S)
STRING_REPLACE = re.compile(r'string\s*\(\s*REPLACE\s+"([^"]*)"\s+"([^"]*)"\s+(\w+)\s+"\$\{VERSION\}"\s*\)')
GNU_PATH = re.compile(r"https?://(?:ftpmirror\.gnu\.org|ftp\.gnu\.org/pub|ftp\.gnu\.org)/gnu/(.+)$")
DISTFILE = re.compile(r"vcpkg_download_distfile\s*\((.*?)\)", re.S)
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


def substitute(text, spec, portfile=""):
    version = str(spec.get("version") or spec.get("version-semver") or spec.get("version-date")
                  or spec.get("version-string") or "")
    values = {"VERSION": version, "PORT": spec.get("name", "")}
    # A variable the portfile makes from the version, such as FreeType's
    # string(REPLACE "." "-" VERSION_HYPHEN "${VERSION}").
    for old, new, name in STRING_REPLACE.findall(portfile):
        values[name] = version.replace(old, new)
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
    """(file name, SHA512, [GitHub URL, ..., GitLab URL]) for each
    vcpkg_from_gitlab on gitlab.freedesktop.org with mirrors in GITLAB_MIRRORS."""
    spec = read_json(directory / "vcpkg.json") or {}
    try:
        portfile = (directory / "portfile.cmake").read_text(encoding="utf-8")
    except OSError:
        return []
    found = []
    for block in GITLAB.findall(portfile):
        block = substitute(block, spec, portfile)
        host = re.search(r"GITLAB_URL\s+\"?https?://([^/\s\"]+)", block)
        repo = re.search(r"REPO\s+\"?([\w.-]+/[\w.-]+)\"?", block)
        ref = re.search(r"REF\s+\"?([^\s\")]+)\"?", block)
        sha512 = re.search(r"SHA512\s+([0-9a-fA-F]{128})", block)
        if not (host and repo and ref and sha512) or host.group(1) != GITLAB_HOST:
            continue
        mirrors = GITLAB_MIRRORS.get(repo.group(1))
        if not mirrors or "${" in ref.group(1) or "FILE_DISAMBIGUATOR" in block:
            continue
        name = repo.group(1).split("/")[-1]
        tag = ref.group(1)
        # vcpkg_from_gitlab's own file name: the repository with "-" for "/",
        # the ref with "_-" for "/".
        filename = f"{repo.group(1).replace('/', '-')}-{tag.replace('/', '_-')}.tar.gz"
        urls = [f"https://github.com/{mirror}/archive/{tag}.tar.gz" for mirror in mirrors]
        urls.append(f"https://{GITLAB_HOST}/{repo.group(1)}/-/archive/{tag}/{name}-{tag}.tar.gz")
        found.append((filename, sha512.group(1).lower(), urls))
    return found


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
    downloads = Path(args.asset_cache or args.downloads)
    downloads.mkdir(parents=True, exist_ok=True)

    archives = {}
    for name in sorted(closure(manifest, args.feature, ports_roots)):
        directory = port_dir(name, ports_roots)
        if directory:
            for archive in gnu_archives(directory):
                archives[archive[0]] = (name,) + archive
            for filename, sha512, urls in gitlab_archives(directory):
                archives[filename] = (name, filename, sha512, urls, None)
    if not archives:
        log("the manifest needs no GNU archive and no mirrored GitLab one")
        return 0

    for filename, (port, _, sha512, urls, gnu_path) in sorted(archives.items()):
        target = downloads / (sha512 if args.asset_cache else filename)
        if target.is_file() and sha512_of(target) == sha512:
            log(f"{filename} ({port}): already there")
            continue
        if gnu_path is None:
            candidates = list(urls)  # a GitLab archive: its GitHub mirrors, then GitLab
        else:
            first = [m if m.endswith("/") else m + "/" for m in args.mirror]
            candidates = [m + gnu_path for m in first] + urls + [m + gnu_path for m in MIRRORS]
        if args.dry_run:
            log(f"{filename} ({port}): would fetch from {len(candidates)} places, first {candidates[0]}")
            continue
        partial = downloads / (filename + ".seed-part")
        for url in candidates:
            try:
                fetch(url, partial)
                if sha512_of(partial) != sha512:
                    log(f"{filename}: {url} gave another file; next mirror")
                    continue
                os.replace(partial, target)
                log(f"{filename} ({port}): from {url}")
                break
            except Exception as error:  # a mirror down, slow or refusing: the next one
                log(f"{filename}: {url} failed ({error.__class__.__name__}); next mirror")
        else:
            log(f"{filename} ({port}): no mirror had it; vcpkg will try itself")
        if partial.exists():
            partial.unlink()
    return 0


if __name__ == "__main__":
    sys.exit(main())
