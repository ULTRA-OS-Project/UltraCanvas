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
against the SHA-256 below, which is that of the attachment Mozilla publishes.
Mozilla's own hosting is provisioned for Firefox, so a shipped application has
to serve the files from a host of its own; --base-url names one with the
mirror's layout.
"""

import argparse
import hashlib
import os
import sys
import time
import urllib.error
import urllib.request

DEFAULT_BASE_URL = (
    "https://huggingface.co/seungduk/bergamot-translation-models/resolve/"
    "04f683efab044e5679099c73099dbef92e778dde/main-workspace/translations-models"
)

# direction -> (file here, file on the mirror, bytes, SHA-256)
MODELS = {
    "de-en": [
        ("model.bin", "f44b1b1b-9df6-4ece-971e-0e5ce96fae54.bin",
         31561787, "3e6f7c2c2425d10824797270b382bee718ff34af2cab9308841c82ca46dc6f20"),
        ("vocab.spm", "8ad4d93e-21e6-4862-81d5-c1c3a7d0767b.spm",
         810073, "69f730becafa48e3bb2c244eab66456877c08959a02f2bd5519b5a3088b62f9c"),
    ],
    "en-de": [
        ("model.bin", "23db71e7-b6d9-45eb-a47d-0290d7d8ef63.bin",
         31561787, "8df29d9494d19f47fd5d97c6a73474c6f657e9f81c1a607c431d02befdf3810f"),
        ("vocab.spm", "261225ea-5a52-455b-981c-7d09c6e6da3c.spm",
         810073, "69f730becafa48e3bb2c244eab66456877c08959a02f2bd5519b5a3088b62f9c"),
    ],
    "en-ru": [
        ("model.bin", "a6257317-71eb-4ca0-83ce-279c77f7b613.bin",
         42992955, "0ef9a209c5edc46692750e7505b3695655b1c7c3ec73058b641201ef18c481ce"),
        ("vocab.spm", "fcd0f93e-defa-4990-9592-370fb368e81d.spm",
         904455, "56ee63e14e8cb926c394242adc3ed7cc602644c3d33058cff2ce2959d52a6258"),
    ],
    "ru-en": [
        ("model.bin", "20260901210056--9781ee2a-d15e-4fe8-893d-687193373fff--37b65106-c6cd-4ed2-a28e-3acd72725429.bin",
         31561787, "aa0efa194b3dbd2da129ba0b8db8ef139126cb0914e57072f62061294746f1e2"),
        ("vocab.spm", "20260901210058--222363ca-4a98-48a9-9162-65acdffc2572--ba370dc8-709d-42cd-b68c-83b912bd3e38.spm",
         952371, "de8af5f87e231ee4016cec4bb482e6b584cb1ca34dcb624fc7b8398f25bb35df"),
    ],
    "en-es": [
        ("model.bin", "a4ba0e94-16de-4058-9a44-5bbbbb3c8640.bin",
         31561787, "3b1c399511c01c84c36fae5c0524df44096288efdc8236e182b5c97d7ad2244c"),
        ("vocab.spm", "170634fd-511a-4a28-b723-0a1025c67feb.spm",
         816054, "5ae254fa9b15aa182e70fd2a6186b1333c63a29a48043a9224c6aa4fcac058ad"),
    ],
    "en-fr": [
        ("model.bin", "e0d7f3ee-163a-4b0a-8e44-8b208b39477d.bin",
         31561787, "6322e296d4fecfe395a8d5723da4ec37ecbe6d7613bb1dfcf4b28e2a47498b68"),
        ("vocab.spm", "c7c1bcf3-71f6-425a-a6ed-403bd9a0a759.spm",
         814404, "783abf3abe075afdf8d85d233994bef2c3a064e935ab1bed946820aff6ac002a"),
    ],
    "en-pt": [
        ("model.bin", "357d1004-e004-4f93-bbb5-b6b90641e9b4.bin",
         31561787, "07892fd2544ee79dcb643615d8f2debb9793fae16842e87c328e27a3dd26a770"),
        ("vocab.spm", "e5688e52-a5c1-458b-9dbb-459fdcec0b7d.spm",
         816726, "d9f46182823d5bbc84201252b2dfcac28f63e561f0ec827ed858f241864c9def"),
    ],
    "es-en": [
        ("model.bin", "d7256ea9-7731-4f15-866c-62998eef93b9.bin",
         31561787, "4aed7734152ae0045d1a69ae49c86cfda18f53c61f90e95e1d1de1c7c7c3b033"),
        ("vocab.spm", "8695cc3d-7897-4c29-808b-bc983a93d1cd.spm",
         816054, "5ae254fa9b15aa182e70fd2a6186b1333c63a29a48043a9224c6aa4fcac058ad"),
    ],
    "fr-en": [
        ("model.bin", "8ef78b1c-df6c-49fc-8cae-cf8c0c2a6630.bin",
         31561787, "15f997bc0d13808b0b0fbd0786e684a3c8a52adcd8071844b76123fdacbf2b90"),
        ("vocab.spm", "11ecb9da-60dd-4b39-aa12-27883099294b.spm",
         814404, "783abf3abe075afdf8d85d233994bef2c3a064e935ab1bed946820aff6ac002a"),
    ],
    "pt-en": [
        ("model.bin", "6a2cb71f-cf08-431a-a4a2-22e450750408.bin",
         31561787, "7b854f1ec5a485dd33efd7c1bc01dd7d5a57f566957c5e47722af333f0ce9157"),
        ("vocab.spm", "9f79e7dc-18ca-4ee7-ad79-2935e46b7d9a.spm",
         816726, "d9f46182823d5bbc84201252b2dfcac28f63e561f0ec827ed858f241864c9def"),
    ],
}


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
    parser = argparse.ArgumentParser(description=__doc__.split("\n", 1)[0])
    parser.add_argument("folder")
    parser.add_argument("wanted", nargs="+", metavar="language",
                        help="a language (de) or one direction (de-en)")
    parser.add_argument("--base-url", default=DEFAULT_BASE_URL)
    args = parser.parse_args()

    languages = sorted({code for direction in MODELS for code in direction.split("-")} - {"en"})
    directions = []
    for wanted in args.wanted:
        found = [f"{wanted}-en", f"en-{wanted}"] if wanted in languages else [wanted]
        if found[0] not in MODELS:
            parser.error(f"no models for {wanted}; languages: {', '.join(languages)}; "
                         f"directions: {', '.join(sorted(MODELS))}")
        directions += [direction for direction in found if direction not in directions]

    for direction in directions:
        folder = os.path.join(args.folder, direction)
        os.makedirs(folder, exist_ok=True)
        for name, remote, size, sha256 in MODELS[direction]:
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
