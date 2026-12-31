#!/usr/bin/env python3
"""Fetch the small offline translation models the UltraAI `marian` adapter reads.

    python3 scripts/fetch_translation_models.py <folder> de ru
    python3 scripts/fetch_translation_models.py <folder> de-en
    python3 scripts/fetch_translation_models.py --copy <folder>
    python3 scripts/fetch_translation_models.py --release-tag

A language is both its directions, to and from English: de, fr, ja, zh-Hans ...
(a name it does not know prints them all). Any two of them are translated
through English. One direction alone is written source-target. Nothing is
fetched that is not named. Each direction lands in <folder>/<direction>/ as
model.bin and vocab.spm (or srcvocab.spm and trgvocab.spm, where each language
has its own), the layout the adapter expects. A file already there with the
right SHA-256 is kept.

The models are Mozilla's Firefox Translations models (MPL-2.0). The list of
them and the addresses they are read from, asked in turn, are the engine's own
(UltraAI/adapters/marian/src/MarianModels.cpp). Every file is checked against
its SHA-256, which is that of the attachment Mozilla publishes.

Mozilla's own hosting is provisioned for Firefox, so a shipped application has
to serve the files from a host of its own. ULTRA OS's is a release of this
repository, which .github/workflows/translation-models.yml makes; --release-tag
prints its name, read from the engine's first address. --copy makes the folder
for such a host: every file under the name the engine asks for, SHA256SUMS and a
README with the licence. Files --from names (a folder filled by this script) are taken from
there and not downloaded. --base-url names an address to read from instead, to
try a new copy.
"""

import argparse
import hashlib
import os
import re
import shutil
import sys
import time
import urllib.error
import urllib.request

# The one list of the models, and the mirror, are the engine's.
SOURCE = os.path.join(os.path.dirname(os.path.abspath(__file__)), os.pardir,
                      "UltraAI", "adapters", "marian", "src", "MarianModels.cpp")


def read_models(path=SOURCE):
    """The addresses and {direction: [(file here, file there, bytes, SHA-256)]}."""
    with open(path, encoding="utf-8") as handle:
        text = handle.read()
    models = {}
    for direction, name, remote, size, sha256 in re.findall(
            r'\{"([A-Za-z-]+)",\s*"([^"]+)",\s*"([^"]+)",\s*(\d+),\s*"([0-9a-f]{64})"\}', text):
        models.setdefault(direction, []).append((name, remote, int(size), sha256))
    listed = re.search(r'kMirrors\[\] = \{\n(.*?)\n\};', text, re.DOTALL)
    # An address may be written in several pieces; a comma ends it.
    lines = [line.strip() for line in (listed.group(1) if listed else "").splitlines()]
    code = "".join(line for line in lines if not line.startswith("//"))
    addresses = ["".join(pieces).replace('"', "") for pieces in re.findall(r'((?:"[^"]*"\s*)+)', code)]
    if not models or not addresses:
        raise RuntimeError(f"no list of models in {path}")
    return addresses, models


def release_tag(addresses):
    """The release of this repository the engine asks first."""
    named = re.fullmatch(r'https://github\.com/ULTRA-OS-Project/UltraCanvas/releases/download/([\w.-]+)',
                         addresses[0])
    if not named:
        raise RuntimeError(f"the first address is no release of this repository: {addresses[0]}")
    return named.group(1)


def sha256_of(path):
    digest = hashlib.sha256()
    with open(path, "rb") as handle:
        for block in iter(lambda: handle.read(1 << 20), b""):
            digest.update(block)
    return digest.hexdigest()


def open_with_retry(request, attempts=5):
    """Open a URL, waiting and asking again when the host is busy (429, 503)."""
    for attempt in range(attempts):
        try:
            return urllib.request.urlopen(request, timeout=60)
        except urllib.error.HTTPError as error:
            if error.code not in (429, 503) or attempt == attempts - 1:
                raise
            time.sleep(2 ** (attempt + 1))
    raise AssertionError("unreachable")


def fetch(url, target, size, sha256):
    """Download to a .part file, check it, then move it into place."""
    part = target + ".part"
    request = urllib.request.Request(url, headers={"User-Agent": "fetch-translation-models"})
    with open_with_retry(request) as response, open(part, "wb") as out:
        for block in iter(lambda: response.read(1 << 20), b""):
            out.write(block)
    got_size, got_sha256 = os.path.getsize(part), sha256_of(part)
    if (got_size, got_sha256) != (size, sha256):
        os.remove(part)
        raise RuntimeError(f"{url}: expected {size} bytes, SHA-256 {sha256}; "
                           f"got {got_size} bytes, {got_sha256}")
    os.replace(part, target)


def fetch_from_any(addresses, remote, target, size, sha256):
    """Fetch from the first address that gives the file."""
    for address in addresses:
        try:
            return fetch(f"{address.rstrip('/')}/{remote}", target, size, sha256)
        except (OSError, RuntimeError) as error:
            if address == addresses[-1]:
                raise
            print(f"{address}: {error}; asking the next", file=sys.stderr)


def make_copy(folder, addresses, models, have=None):
    """What a further address has to serve: a flat folder of every file."""
    os.makedirs(folder, exist_ok=True)
    sums, total = [], 0
    for direction in sorted(models):
        for name, remote, size, sha256 in models[direction]:
            target = os.path.join(folder, remote)
            if not (os.path.exists(target) and sha256_of(target) == sha256):
                here = os.path.join(have, direction, name) if have else None
                if here and os.path.exists(here) and sha256_of(here) == sha256:
                    shutil.copyfile(here, target)
                else:
                    fetch_from_any(addresses, remote, target, size, sha256)
            sums.append(f"{sha256}  {remote}\n")
            total += size
    with open(os.path.join(folder, "SHA256SUMS"), "w", encoding="utf-8", newline="\n") as out:
        out.writelines(sums)
    with open(os.path.join(folder, "README.txt"), "w", encoding="utf-8", newline="\n") as out:
        out.write(COPY_README + "".join(
            f"  {direction}  {name:<12} {remote}\n"
            for direction in sorted(models) for name, remote, _, _ in models[direction]))
    return len(sums), total


COPY_README = """Translation models for UltraAI's offline translator (ChatCube).

These are Mozilla's Firefox Translations models, unchanged. They are under the
Mozilla Public License 2.0: https://www.mozilla.org/MPL/2.0/
Their sources: https://github.com/mozilla/translations
SHA256SUMS lists every file.

"""


def main():
    addresses, models = read_models()
    parser = argparse.ArgumentParser(description=__doc__.split("\n", 1)[0])
    parser.add_argument("folder", nargs="?")
    parser.add_argument("wanted", nargs="*", metavar="language",
                        help="a language (de) or one direction (de-en)")
    parser.add_argument("--base-url", help="read from this address instead of the engine's")
    parser.add_argument("--copy", action="store_true",
                        help="make the folder a further address has to serve, with all languages")
    parser.add_argument("--from", dest="have", metavar="folder",
                        help="with --copy: a folder this script has filled before")
    parser.add_argument("--release-tag", action="store_true",
                        help="print the name of the release with ULTRA OS's own copy")
    args = parser.parse_args()
    if args.release_tag:
        print(release_tag(addresses))
        return 0
    if not args.folder:
        parser.error("name the folder")
    if args.base_url:
        addresses = [args.base_url]
    if args.copy == bool(args.wanted):
        parser.error("name the languages, or --copy for all of them" if not args.copy
                     else "--copy takes all languages, none is named")
    if args.copy:
        files, total = make_copy(args.folder, addresses, models, args.have)
        print(f"{args.folder}: {files} files, {total / 1e6:.0f} MB")
        return 0

    # "zh-Hans-en": English is on one side of every direction.
    languages = sorted({re.sub(r"^en-|-en$", "", direction) for direction in models})
    directions = []
    for wanted in args.wanted:
        found = [f"{wanted}-en", f"en-{wanted}"] if wanted in languages else [wanted]
        if found[0] not in models:
            parser.error(f"no models for {wanted}; languages: {', '.join(languages)}; "
                         f"directions: {', '.join(sorted(models))}")
        directions += [direction for direction in found if direction not in directions]

    for direction in directions:
        folder = os.path.join(args.folder, direction)
        os.makedirs(folder, exist_ok=True)
        for name, remote, size, sha256 in models[direction]:
            target = os.path.join(folder, name)
            if os.path.exists(target) and sha256_of(target) == sha256:
                print(f"{direction}/{name}: already there")
                continue
            fetch_from_any(addresses, remote, target, size, sha256)
            print(f"{direction}/{name}: {size / 1e6:.1f} MB")
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except (OSError, RuntimeError) as error:
        sys.exit(f"fetch_translation_models: {error}")
