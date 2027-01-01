#!/usr/bin/env python3
"""Generate llms.txt and llms-full.txt from the UltraCanvas docs corpus.

llms.txt      - index per the llms.txt convention (https://llmstxt.org):
                title, summary, and sections of markdown links with one-line
                descriptions extracted from each document.
llms-full.txt - concatenation of the full corpus for direct LLM ingestion.

Run from anywhere; paths are resolved relative to the repository root.
Deterministic output (stable ordering). Standard library only.

llms.txt and llms-full.txt are written on main, not by branches:
.github/workflows/llms-regenerate.yml runs this script after every docs change
lands and commits the result, and source-checks.yml refuses a pull request that
changes them - two docs pull requests that each carried them always conflicted
there. The README mirrors (MIRRORED_READMES) it also rewrites are still
committed with the change that edits their source.
"""

import os
import re
import sys
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parent.parent

# Module READMEs that live with their code and are mirrored into the docs
# tree, where the corpus and the Docs/Modules convention expect them. The
# module copy is the one to edit; this script rewrites the mirror (relative
# links adjusted to the new location) and CI fails when the mirror is stale,
# exactly as for llms.txt. Before this, each pair was edited by hand and
# drifted apart: the UltraAI copies disagreed on the adapters, UltraNet's
# module copy fell two weeks behind the docs copy, and VirtualFS's two copies
# each had a section the other lacked.
MIRRORED_READMES = {
    "UltraAI/README.md":   "Docs/Modules/UltraAI/README.md",
    "UltraNet/README.md":  "Docs/Modules/UltraNet/README.md",
    "VirtualFS/README.md": "Docs/Modules/VirtualFS/README.md",
    # The setup application's README lives with its code, like a module's.
    "Apps/UltraCanvasStart/README.md": "Docs/UltraCanvasStart/README.md",
}
MIRROR_NOTICE = ("<!-- Generated from {source} by scripts/generate_llms_txt.py; "
                 "edit that file, then rerun the script. -->")
LINK_RE = re.compile(r"\]\(([^)\s]+)\)")
RAW_BASE = "https://raw.githubusercontent.com/ULTRA-OS-Project/UltraCanvas/main"

# Files excluded from both outputs: changelogs are long and low-value for
# code-writing agents; proposals/plans describe unbuilt work.
EXCLUDE_NAMES = {"CHANGELOG.md"}
EXCLUDE_PATTERNS = ("Proposal", "Plan", "DesignVariants")

# Per-application doc directories under Docs/ to index. Only Docs/*.md,
# Docs/UltraCanvas/ and Docs/Modules/ are walked otherwise, so an app's docs
# are invisible to the corpus until its directory is listed here.
#
# This is an allowlist rather than a glob over Docs/*/ on purpose: several
# sibling directories (Research, Video, VideoScripts) hold material that is
# not developer documentation, and sweeping them in would dilute the corpus.
# Add a directory here when its contents are meant for the LLM-facing docs.
# Docs/Legal holds the privacy declarations: they describe each product's
# data flows from its source, which is exactly what an assistant asked "what
# does UltraMail send, and to whom?" should find, so they are indexed.
APP_DOC_DIRS = ("UltraAuthenticator", "UltraAccount", "UltraAffiliates", "UltraVerify", "UltraFeedback", "UltraFeedbackAdmin", "UltraAdminSupport", "UltraNewsAdmin", "UltraCloudAdmin", "UltraPassword", "UltraClipboard", "UltraNotifications", "UltraAlbum", "UltraSnip", "FontFinder", "UltraCharMap", "QRreader", "UltraToDo", "UltraPaint", "ArtCreator", "DeviceExplorer",
                "UltraDesktop", "UltraCanvasStart", "UltraMail", "UltraVideo", "UltraPress", "Legal")

SUMMARY = (
    "UltraCanvas is a modular cross-platform C++20 UI and rendering framework "
    "(Windows, Linux, macOS, WebAssembly, ULTRA OS) with sibling modules for "
    "AI capabilities (UltraAI), networking (UltraNet), databases "
    "(UltraDatabase), file loading (FileLoader) and a plugin system. "
    "Identifiers use PascalCase; widgets are std::shared_ptr-managed and "
    "created via factory helpers; consult the per-component document before "
    "using any widget."
)

METADATA_RE = re.compile(r"^\*\*(Version|Last Modified|Author|Status|Date)\b")


def is_excluded(path: Path) -> bool:
    if path.name in EXCLUDE_NAMES:
        return True
    return any(p in path.name for p in EXCLUDE_PATTERNS)


def extract_description(text: str, limit: int = 220) -> str:
    """First real prose paragraph, preferring the '## Overview' section."""
    # HTML comments are not rendered (`<!-- doc-check: ... -->` notes for
    # scripts/check_doc_examples.py), so they are never the description.
    text = re.sub(r"<!--.*?-->", "", text, flags=re.DOTALL)
    lines = text.splitlines()
    start = 0
    for i, line in enumerate(lines):
        if re.match(r"^##\s+Overview\b", line):
            start = i + 1
            break
    para: list[str] = []
    in_metadata = False
    for line in lines[start:]:
        s = line.strip()
        if not s:
            in_metadata = False
            if para:
                break
            continue
        if METADATA_RE.match(s):
            # A "**Field:** value" header may wrap onto the following lines.
            # Skip the whole run up to the next blank line, so a continuation
            # is not mistaken for the opening prose paragraph.
            in_metadata = True
            if para:
                break
            continue
        if in_metadata:
            continue
        if s.startswith(("#", "```", "|", "!", "---", ">", "<!--")):
            if para:
                break
            continue
        para.append(s)
    desc = " ".join(para)
    desc = re.sub(r"\*\*?", "", desc)               # strip bold/italic markers
    desc = re.sub(r"\[([^\]]*)\]\([^)]*\)", r"\1", desc)  # strip links
    desc = re.sub(r"\s+", " ", desc).strip()
    if len(desc) > limit:
        desc = desc[: limit - 1].rsplit(" ", 1)[0] + "…"
    return desc


def title_of(path: Path, text: str) -> str:
    m = re.search(r"^#\s+(.+)$", text, re.MULTILINE)
    return m.group(1).strip() if m else path.stem


def collect() -> dict[str, list[Path]]:
    sections: dict[str, list[Path]] = {
        "Framework overview": [],
        "Components and subsystems": [],
        "Modules": [],
        "Applications": [],
    }
    for name in ("README.md", "Masterfile_modules.md"):
        p = REPO_ROOT / name
        if p.exists():
            sections["Framework overview"].append(p)
    for p in sorted((REPO_ROOT / "Docs").glob("*.md")):
        if not is_excluded(p):
            sections["Framework overview"].append(p)
    for p in sorted((REPO_ROOT / "Docs" / "UltraCanvas").glob("*.md")):
        if not is_excluded(p):
            sections["Components and subsystems"].append(p)
    for p in sorted((REPO_ROOT / "Docs" / "Modules").rglob("*.md")):
        if not is_excluded(p):
            sections["Modules"].append(p)
    for name in APP_DOC_DIRS:
        for p in sorted((REPO_ROOT / "Docs" / name).rglob("*.md")):
            if not is_excluded(p):
                sections["Applications"].append(p)
    return sections


def relocate_links(text: str, source: Path, target: Path) -> str:
    """Rewrite the relative links of `source` so they resolve from `target`."""
    def fix(m: re.Match) -> str:
        href = m.group(1)
        if "://" in href or href.startswith(("#", "/", "mailto:")):
            return m.group(0)
        path, _, anchor = href.partition("#")
        resolved = (source.parent / path).resolve()
        rel = os.path.relpath(resolved, target.parent.resolve()).replace(os.sep, "/")
        return "](" + rel + ("#" + anchor if anchor else "") + ")"
    return LINK_RE.sub(fix, text)


def sync_mirrors() -> None:
    for src, dst in MIRRORED_READMES.items():
        source = REPO_ROOT / src
        target = REPO_ROOT / dst
        text = source.read_text(encoding="utf-8")
        mirrored = (MIRROR_NOTICE.format(source=src) + "\n" +
                    relocate_links(text, source, target))
        if not target.exists() or target.read_text(encoding="utf-8") != mirrored:
            target.write_text(mirrored, encoding="utf-8")
            print(f"{dst}: regenerated from {src}")


def main() -> int:
    sync_mirrors()
    sections = collect()

    index = ["# UltraCanvas", "", f"> {SUMMARY}", ""]
    full = [
        "# UltraCanvas — full documentation corpus",
        "",
        f"> {SUMMARY}",
        "",
        "Generated by scripts/generate_llms_txt.py — do not edit by hand.",
        "",
    ]
    count = 0
    for section, paths in sections.items():
        index += [f"## {section}", ""]
        for p in paths:
            text = p.read_text(encoding="utf-8", errors="replace")
            rel = p.relative_to(REPO_ROOT).as_posix()
            desc = extract_description(text) or title_of(p, text)
            index.append(f"- [{title_of(p, text)}]({RAW_BASE}/{rel}): {desc}")
            full += [
                "=" * 78,
                f"FILE: {rel}",
                "=" * 78,
                "",
                text.rstrip(),
                "",
            ]
            count += 1
        index.append("")

    (REPO_ROOT / "llms.txt").write_text("\n".join(index).rstrip() + "\n", encoding="utf-8")
    (REPO_ROOT / "llms-full.txt").write_text("\n".join(full).rstrip() + "\n", encoding="utf-8")
    size = (REPO_ROOT / "llms-full.txt").stat().st_size
    print(f"llms.txt: {count} documents indexed; llms-full.txt: {size/1024:.0f} KiB")
    return 0


if __name__ == "__main__":
    sys.exit(main())
