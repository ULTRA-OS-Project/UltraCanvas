#!/usr/bin/env python3
"""Fetch the small offline translation models the UltraAI `marian` adapter reads.

    python3 scripts/fetch_translation_models.py <folder> de ru
    python3 scripts/fetch_translation_models.py <folder> de-en

A language is both its directions, to and from English: de, es, fr, pt, ru.
Any two of them are translated through English. One direction alone is written
source-target. Nothing is fetched that is not named. Each direction lands in
<folder>/<direction>/ as model.bin and vocab.spm, the layout the adapter
expects. A file already there with the right SHA-256 is kept.

The models are Mozilla's Firefox Translations models (MPL-2.0). They are read
from a byte-identical mirror pinned to one revision, and every file is checked
against its SHA-256, which is that of the attachment Mozilla publishes. The
list of them is the engine's own (UltraAI/adapters/marian/src/MarianModels.cpp).
Mozilla's own hosting is provisioned for Firefox, so a shipped application has
to serve the files from a host of its own; --base-url names one with the
mirror's layout.
"""

import argparse
import hashlib
import os
import re
import sys
import time
import urllib.error
import urllib.request

# The one list of the models, and the mirror, are the engine's.
SOURCE = os.path.join(os.path.dirname(os.path.abspath(__file__)), os.pardir,
                      "UltraAI", "adapters", "marian", "src", "MarianModels.cpp")


def read_models(path=SOURCE):
    """The mirror's address and {direction: [(file here, file there, bytes, SHA-256)]}."""
    with open(path, encoding="utf-8") as handle:
        text = handle.read()
    models = {}
    for direction, name, remote, size, sha256 in re.findall(
            r'\{"([a-z]+-[a-z]+)",\s*"([^"]+)",\s*"([^"]+)",\s*(\d+),\s*"([0-9a-f]{64})"\}', text):
        models.setdefault(direction, []).append((name, remote, int(size), sha256))
    address = re.search(r'kDefaultBaseUrl =((?:\s*"[^"]*")+);', text)
    if not models or not address:
        raise RuntimeError(f"no list of models in {path}")
    return "".join(re.findall(r'"([^"]*)"', address.group(1))), models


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


def main():
    base_url, models = read_models()
    parser = argparse.ArgumentParser(description=__doc__.split("\n", 1)[0])
    parser.add_argument("folder")
    parser.add_argument("wanted", nargs="+", metavar="language",
                        help="a language (de) or one direction (de-en)")
    parser.add_argument("--base-url", default=base_url)
    args = parser.parse_args()

    languages = sorted({code for direction in models for code in direction.split("-")} - {"en"})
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
            fetch(f"{args.base_url}/{remote}", target, size, sha256)
            print(f"{direction}/{name}: {size / 1e6:.1f} MB")
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except (OSError, RuntimeError) as error:
        sys.exit(f"fetch_translation_models: {error}")
