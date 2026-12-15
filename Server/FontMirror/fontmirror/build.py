"""Building the mirror: a checkout of google/fonts in, a static folder out.

    out/
      catalog.json          every family, its files, licences and previews
      catalog.json.sig      Ed25519 over catalog.json's exact bytes, hex
      files/ab/<sha256>.ttf  each font file under its own SHA-256
      licenses/<sha256>.txt  each licence text the same way
      previews/<sha256>.png  each family's name drawn in itself

Everything but the catalogue and its signature is named by its content, so
a file never changes once published: a CDN may cache it for ever, a client's
cache never goes stale, and a family updated upstream is new files beside
the old ones, which clients holding the previous catalogue still find. The
catalogue and its signature are written last, each by a rename, so a reader
never sees a catalogue that names a file not yet there.

The licence policy is the folder a family sits in and what its METADATA.pb
says, and both must agree: ofl/ (SIL Open Font License 1.1), apache/
(Apache License 2.0) and ufl/ (Ubuntu Font Licence 1.0). Each allows the
fonts to be redistributed unchanged with their licence text, which is what
the mirror does: the files are copied byte for byte (no subsetting, no
conversion - a modified OFL font may not keep a Reserved Font Name) and a
family without its licence text is left out.
"""

from __future__ import annotations

import hashlib
import json
import os
import re
import subprocess
import sys
import tempfile
import time
import unicodedata
from dataclasses import dataclass, field
from html.parser import HTMLParser
from pathlib import Path
from urllib.parse import quote

from . import fontfile, previews, textproto
from .signing import SigningKey

__all__ = ["BuildOptions", "BuildReport", "build_mirror", "CATALOG_FORMAT", "SCHEMA_VERSION"]

CATALOG_FORMAT = "ultraos-font-catalog"
SCHEMA_VERSION = 1
GOOGLE_FONTS_URL = "https://github.com/google/fonts"

# Folder -> (the METADATA.pb licence, its SPDX id, the licence texts, at least one required).
LICENSES = {
    "ofl": ("OFL", "OFL-1.1", ("OFL.txt",)),
    "apache": ("APACHE2", "Apache-2.0", ("LICENSE.txt",)),
    "ufl": ("UFL", "UFL-1.0", ("UFL.txt", "LICENCE.txt")),
}
# Published beside the licence where the family has them: Apache's NOTICE,
# and the copyright and trademark statements some families carry.
ACCOMPANYING = ("NOTICE", "NOTICE.txt", "COPYRIGHT.txt", "TRADEMARKS.txt")

CATEGORIES = {
    "SERIF": "serif",
    "SANS_SERIF": "sans-serif",
    "DISPLAY": "display",
    "HANDWRITING": "handwriting",
    "MONOSPACE": "monospace",
}
FONT_EXTENSIONS = (".ttf", ".otf", ".ttc", ".otc")
DESCRIPTION_LIMIT = 1200


@dataclass
class BuildOptions:
    source: Path                       # a google/fonts checkout
    out: Path                          # the mirror folder
    commit: str = ""                   # the checkout's commit; read from git when empty
    families: tuple = ()               # folder names ("playfairdisplay") to build alone
    exclude: tuple = ()                # "ofl/folder" entries left out
    with_previews: bool = True
    signing_key: SigningKey | None = None
    generated_at: str = ""             # ISO 8601; SOURCE_DATE_EPOCH or now when empty
    prune: bool = False                # delete files no longer named by the catalogue


@dataclass
class BuildReport:
    families: int = 0
    files: int = 0
    bytes: int = 0
    new_files: int = 0
    previews: int = 0
    pruned: int = 0
    skipped: list = field(default_factory=list)    # (folder, reason)
    signed: bool = False

    def as_dict(self) -> dict:
        return {
            "families": self.families, "files": self.files, "bytes": self.bytes,
            "newFiles": self.new_files, "previews": self.previews, "pruned": self.pruned,
            "signed": self.signed,
            "skipped": [{"folder": folder, "reason": reason} for folder, reason in self.skipped],
        }


class _Skip(Exception):
    """A family the mirror leaves out, and why."""


class _TextOf(HTMLParser):
    """The words of DESCRIPTION.en_us.html, paragraphs kept apart."""

    BLOCKS = {"p", "div", "br", "li", "h1", "h2", "h3", "h4", "ul", "ol"}

    def __init__(self) -> None:
        super().__init__(convert_charrefs=True)
        self.parts: list = []

    def handle_starttag(self, tag, attrs):
        if tag in self.BLOCKS:
            self.parts.append("\n")

    def handle_endtag(self, tag):
        if tag in self.BLOCKS:
            self.parts.append("\n")

    def handle_data(self, data):
        self.parts.append(data)

    def text(self) -> str:
        paragraphs = [" ".join(chunk.split()) for chunk in "".join(self.parts).split("\n")]
        return "\n\n".join(p for p in paragraphs if p)


def _description(folder: Path) -> str:
    path = folder / "DESCRIPTION.en_us.html"
    if not path.is_file():
        return ""
    parser = _TextOf()
    parser.feed(path.read_text(encoding="utf-8", errors="replace"))
    text = parser.text()
    if len(text) <= DESCRIPTION_LIMIT:
        return text
    cut = text[:DESCRIPTION_LIMIT]
    end = max(cut.rfind(". "), cut.rfind(".\n"))
    return cut[:end + 1] if end > DESCRIPTION_LIMIT // 2 else cut.rstrip() + "…"


def _slug(name: str) -> str:
    ascii_name = unicodedata.normalize("NFKD", name).encode("ascii", "ignore").decode("ascii")
    return re.sub(r"[^a-z0-9]+", "-", ascii_name.lower()).strip("-") or "family"


def _sha256(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def _write_once(path: Path, data: bytes) -> bool:
    """Writes a content-addressed file unless it is there already; whether it wrote."""
    if path.is_file() and path.stat().st_size == len(data):
        return False
    path.parent.mkdir(parents=True, exist_ok=True)
    fd, temporary = tempfile.mkstemp(dir=path.parent, prefix=".part-")
    with os.fdopen(fd, "wb") as handle:
        handle.write(data)
    os.replace(temporary, path)
    return True


def _write_atomically(path: Path, data: bytes) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    fd, temporary = tempfile.mkstemp(dir=path.parent, prefix=".part-")
    with os.fdopen(fd, "wb") as handle:
        handle.write(data)
    os.replace(temporary, path)


def _commit_of(source: Path) -> str:
    try:
        result = subprocess.run(["git", "-C", str(source), "rev-parse", "HEAD"],
                                capture_output=True, text=True, check=True)
    except (OSError, subprocess.CalledProcessError):
        return ""
    commit = result.stdout.strip()
    return commit if re.fullmatch(r"[0-9a-f]{40}", commit) else ""


def _generated_at(options: BuildOptions) -> str:
    if options.generated_at:
        return options.generated_at
    epoch = os.environ.get("SOURCE_DATE_EPOCH", "").strip()
    seconds = int(epoch) if epoch.isdigit() else int(time.time())
    return time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime(seconds))


def _regular(files: list) -> dict:
    """The face a preview is drawn in: upright, the weight nearest 400."""
    return min(files, key=lambda f: (f["style"] != "normal", abs(f["weight"] - 400), f["name"]))


class _Builder:
    def __init__(self, options: BuildOptions) -> None:
        self.options = options
        self.report = BuildReport()
        self.commit = options.commit or _commit_of(options.source)
        if not re.fullmatch(r"[0-9a-f]{40}", self.commit):
            raise ValueError("the source's commit is unknown: give --commit, or build from a git checkout")
        self.referenced: set = set()
        self.ids: set = set()

    # ----- one family -----

    def family(self, license_folder: str, folder: Path) -> dict:
        metadata_license, spdx, required_texts = LICENSES[license_folder]
        try:
            metadata = textproto.parse((folder / "METADATA.pb").read_text(encoding="utf-8"))
        except (OSError, UnicodeDecodeError, textproto.TextProtoError) as error:
            raise _Skip("METADATA.pb cannot be read: %s" % error)

        name = textproto.first(metadata, "name", "")
        if not name:
            raise _Skip("METADATA.pb names no family")
        declared = textproto.first(metadata, "license", "")
        if declared != metadata_license:
            raise _Skip("its licence %r does not match the folder %s/" % (declared, license_folder))

        license_files = []
        for text_name in required_texts + ACCOMPANYING:
            path = folder / text_name
            if path.is_file():
                data = path.read_bytes()
                digest = _sha256(data)
                relative = "licenses/%s.txt" % digest
                _write_once(self.options.out / relative, data)
                self.referenced.add(relative)
                license_files.append({"name": text_name, "path": relative, "sha256": digest})
        if not any(entry["name"] in required_texts for entry in license_files):
            raise _Skip("no licence text (%s)" % " or ".join(required_texts))

        files = []
        for entry in textproto.all_of(metadata, "fonts"):
            filename = textproto.first(entry, "filename", "")
            if not filename or "/" in filename or "\\" in filename or filename.startswith("."):
                raise _Skip("a font entry with no usable file name")
            if not filename.lower().endswith(FONT_EXTENSIONS):
                raise _Skip("%s is not a .ttf, .otf, .ttc or .otc file" % filename)
            path = folder / filename
            if not path.is_file():
                raise _Skip("%s is missing" % filename)
            data = path.read_bytes()
            try:
                info = fontfile.inspect_font(data)
            except fontfile.FontFileError as error:
                raise _Skip("%s: %s" % (filename, error))
            digest = _sha256(data)
            extension = Path(filename).suffix.lower()
            relative = "files/%s/%s%s" % (digest[:2], digest, extension)
            if _write_once(self.options.out / relative, data):
                self.report.new_files += 1
            self.referenced.add(relative)
            files.append({
                "name": filename,
                "style": textproto.first(entry, "style", "normal"),
                "weight": int(textproto.first(entry, "weight", 400)),
                "fullName": textproto.first(entry, "full_name", ""),
                "postScriptName": textproto.first(entry, "post_script_name", ""),
                "outlines": info.outlines,
                "path": relative,
                "sha256": digest,
                "size": len(data),
                "upstreamUrl": "https://raw.githubusercontent.com/google/fonts/%s/%s/%s/%s" % (
                    self.commit, license_folder, quote(folder.name), quote(filename)),
                "_local": str(path),
                "_variable": info.variable,
                "_data": data,
                "_info": info,
            })
        if not files:
            raise _Skip("METADATA.pb lists no font files")

        axes = [{"tag": textproto.first(axis, "tag", ""),
                 "min": textproto.first(axis, "min_value", 0.0),
                 "max": textproto.first(axis, "max_value", 0.0)}
                for axis in textproto.all_of(metadata, "axes")]
        family_id = _slug(name)
        if family_id in self.ids:
            family_id = "%s-%s" % (family_id, license_folder)
        self.ids.add(family_id)

        preview = None
        if self.options.with_previews and previews.available():
            regular = _regular(files)
            covered = fontfile.codepoints(regular["_data"], regular["_info"])
            text = previews.preview_text(name, covered)
            try:
                png, width, height = previews.render_preview(regular["_local"], text)
            except OSError as error:
                raise _Skip("its preview cannot be drawn: %s" % error)
            digest = _sha256(png)
            relative = "previews/%s.png" % digest
            _write_once(self.options.out / relative, png)
            self.referenced.add(relative)
            preview = {"path": relative, "text": text, "width": width, "height": height}
            self.report.previews += 1

        designers = []
        for value in textproto.all_of(metadata, "designer"):
            for person in str(value).split(","):
                person = person.strip()
                if person and person not in designers:
                    designers.append(person)
        categories = [CATEGORIES[c] for c in textproto.all_of(metadata, "category") if c in CATEGORIES]
        source = textproto.first(metadata, "source", {}) or {}

        family = {
            "id": family_id,
            "name": name,
            "category": categories,
            "designers": designers,
            "license": spdx,
            "licenseFiles": license_files,
            "dateAdded": textproto.first(metadata, "date_added", ""),
            "subsets": [s for s in textproto.all_of(metadata, "subsets") if s != "menu"],
            "primaryScript": textproto.first(metadata, "primary_script", ""),
            "variable": bool(axes) or any(f["_variable"] for f in files),
            "axes": axes,
            "description": _description(folder),
            "preview": preview,
            "repository": textproto.first(source, "repository_url", ""),
            "upstream": "%s/tree/%s/%s/%s" % (GOOGLE_FONTS_URL, self.commit, license_folder, quote(folder.name)),
            "size": sum(f["size"] for f in files),
            "files": [{k: v for k, v in f.items() if not k.startswith("_")} for f in files],
        }
        self.report.files += len(files)
        self.report.bytes += family["size"]
        return family

    # ----- the mirror -----

    def run(self) -> BuildReport:
        options = self.options
        options.out.mkdir(parents=True, exist_ok=True)
        wanted = set(options.families)
        excluded = set(options.exclude)
        families = []
        for license_folder in sorted(LICENSES):
            root = options.source / license_folder
            if not root.is_dir():
                continue
            for folder in sorted(p for p in root.iterdir() if p.is_dir()):
                if wanted and folder.name not in wanted:
                    continue
                key = "%s/%s" % (license_folder, folder.name)
                if key in excluded:
                    self.report.skipped.append((key, "excluded (exclude.txt)"))
                    continue
                if not (folder / "METADATA.pb").is_file():
                    continue
                try:
                    families.append(self.family(license_folder, folder))
                except _Skip as reason:
                    self.report.skipped.append((key, str(reason)))
        families.sort(key=lambda f: (f["name"].casefold(), f["id"]))
        self.report.families = len(families)

        catalog = {
            "format": CATALOG_FORMAT,
            "schemaVersion": SCHEMA_VERSION,
            "generatedAt": _generated_at(options),
            "sources": [{"name": "google/fonts", "url": GOOGLE_FONTS_URL, "commit": self.commit}],
            "licenses": sorted({f["license"] for f in families}),
            "previewScale": previews.SCALE,
            "families": families,
        }
        body = json.dumps(catalog, ensure_ascii=False, separators=(",", ":")).encode("utf-8")
        if options.signing_key:
            # The signature first: a reader that fetches the new catalogue
            # always finds the signature that goes with it; one that reads the
            # old catalogue in between is refused once and fetches again.
            _write_atomically(options.out / "catalog.json.sig",
                              (options.signing_key.sign_hex(body) + "\n").encode("ascii"))
            self.report.signed = True
        else:
            (options.out / "catalog.json.sig").unlink(missing_ok=True)
        _write_atomically(options.out / "catalog.json", body)

        if options.prune:
            for top in ("files", "licenses", "previews"):
                folder = options.out / top
                if not folder.is_dir():
                    continue
                for path in sorted(folder.rglob("*")):
                    relative = path.relative_to(options.out).as_posix()
                    if path.is_file() and relative not in self.referenced:
                        path.unlink()
                        self.report.pruned += 1
        return self.report


def build_mirror(options: BuildOptions) -> BuildReport:
    """Builds (or brings up to date) the mirror in options.out."""
    return _Builder(options).run()


def read_exclude_file(path: Path) -> tuple:
    """The "ofl/folder" lines of an exclude file; '#' starts a comment."""
    if not path.is_file():
        return ()
    entries = []
    for line in path.read_text(encoding="utf-8").splitlines():
        line = line.split("#", 1)[0].strip()
        if line:
            entries.append(line)
    return tuple(entries)


def verify_mirror(out: Path, public_hex: str | None) -> list:
    """What is wrong with a built mirror: the signature (when a key is given),
    and every file the catalogue names, by its size and hash. Empty when all
    is well."""
    from .signing import verify_signature

    problems = []
    catalog_path = out / "catalog.json"
    if not catalog_path.is_file():
        return ["catalog.json is missing"]
    body = catalog_path.read_bytes()
    if public_hex:
        signature = out / "catalog.json.sig"
        if not signature.is_file():
            problems.append("catalog.json.sig is missing")
        elif not verify_signature(body, signature.read_text(encoding="ascii"), public_hex):
            problems.append("the signature does not match catalog.json and that key")
    catalog = json.loads(body)
    if catalog.get("format") != CATALOG_FORMAT:
        problems.append("catalog.json is not a font catalogue")
    for family in catalog.get("families", []):
        entries = list(family.get("files", [])) + list(family.get("licenseFiles", []))
        for entry in entries:
            path = out / entry["path"]
            if not path.is_file():
                problems.append("%s: %s is missing" % (family["name"], entry["path"]))
            elif _sha256(path.read_bytes()) != entry["sha256"]:
                problems.append("%s: %s does not match its hash" % (family["name"], entry["path"]))
        preview = family.get("preview")
        if preview and not (out / preview["path"]).is_file():
            problems.append("%s: %s is missing" % (family["name"], preview["path"]))
    return problems


if __name__ == "__main__":  # pragma: no cover
    sys.exit("run: python3 -m fontmirror build ...")
