#!/usr/bin/env python3
"""The file types Windows is told our applications open.

Two packages ask here, so they cannot disagree:

  - the installer (scripts/build-windows-installer.sh, the suite's and one
    application's): `windows_file_types.py --dist <folder> [--app <App>]`
    writes the list Windows/Installer/UltraCanvasFileTypes.nsh registers;
  - the MSIX package (scripts/make_msix_layout.py): PACKAGE_TYPES, because a
    package may claim an extension once and may not claim some at all.

What an application opens is said in its desktop entry (Apps/*/*.desktop,
MimeType=), which the Linux menus read too, and which application comes first
for a type in the ULTRA OS session's list
(Distro/packages/ultraos/session/ultraos-mimeapps.list). Windows goes by
extension and keeps no MIME database: EXTENSIONS translates. A new application
with a MimeType= needs nothing here unless it names a type that has no row -
scripts/tests/test_windows_file_types.py fails then and names it.
"""

import argparse
import glob
import os
import re
import sys
from dataclasses import dataclass
from typing import Dict, List, Tuple

REPO_ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SESSION_DEFAULTS = os.path.join("Distro", "packages", "ultraos", "session", "ultraos-mimeapps.list")


@dataclass
class FileTypes:
    """A group of file types an application opens (Explorer's "Open with")."""
    name: str                 # lower case [-_.a-z0-9]; unique in the package
    display_name: str
    extensions: List[str]


# Windows refuses a package that claims one of its reserved file types
# (.bat, .cmd, .js, .ps1, .reg, .vbs, ... - the ones that run code when
# opened), so those are not here even where Texter edits them. The installer
# leaves them out as well: what Windows runs is not ours to open.
TEXT_TYPES = FileTypes("ultracanvas.text", "Text and source code", [
    ".txt", ".text", ".log", ".md", ".markdown", ".ini", ".cfg", ".conf",
    ".json", ".xml", ".yaml", ".yml", ".toml", ".csv",
    ".c", ".h", ".cpp", ".hpp", ".cc", ".cxx", ".hxx", ".m", ".mm",
    ".py", ".ts", ".java", ".cs", ".rs", ".go", ".sh",
    ".cmake", ".css", ".html", ".htm",
])

MEDIA_TYPES = FileTypes("ultracanvas.media", "Images, video, audio and documents", [
    ".png", ".jpg", ".jpeg", ".gif", ".bmp", ".tif", ".tiff", ".webp",
    ".heic", ".heif", ".avif", ".ico", ".tga", ".psd", ".svg",
    ".mp4", ".mov", ".mkv", ".webm", ".avi",
    ".mp3", ".wav", ".flac", ".ogg", ".opus", ".m4a",
    ".pdf", ".epub", ".ucd",
    ".pptx", ".ppsx", ".odp", ".ppt", ".pps",
])

# Explorer's "Open with" in the MSIX package, by program: Texter and
# UltraViewer, the two package-macos.sh first declared document types for. An
# extension may be claimed once in a package. The installer registers these
# and everything the desktop entries name.
PACKAGE_TYPES: Dict[str, List[FileTypes]] = {
    "Texter": [TEXT_TYPES],
    "UltraViewer": [MEDIA_TYPES],
}

# A MIME type's extensions and what Explorer calls such a file. The first
# extension is the usual one. An empty row: the type is another one's alias,
# or none of Windows' (a folder, an address).
EXTENSIONS: Dict[str, Tuple[List[str], str]] = {
    "text/plain": ([".txt", ".text"], "Text document"),
    "text/markdown": ([".md", ".markdown", ".mkd"], "Markdown document"),
    "text/x-csrc": ([".c"], "C source file"),
    "text/x-chdr": ([".h"], "C header file"),
    "text/x-c++src": ([".cpp", ".cc", ".cxx"], "C++ source file"),
    "text/x-c++hdr": ([".hpp", ".hh", ".hxx"], "C++ header file"),
    "text/x-python": ([".py"], "Python file"),
    "text/css": ([".css"], "Style sheet"),
    "text/csv": ([".csv"], "CSV table"),
    "text/tab-separated-values": ([".tsv"], "TSV table"),
    "application/json": ([".json"], "JSON file"),
    "application/xml": ([".xml"], "XML document"),
    "application/x-shellscript": ([".sh"], "Shell script"),
    "application/x-yaml": ([".yaml", ".yml"], "YAML file"),

    "font/ttf": ([".ttf"], "TrueType font"),
    "font/otf": ([".otf"], "OpenType font"),
    "font/collection": ([".ttc", ".otc"], "Font collection"),
    "font/woff": ([".woff"], "Web font"),
    "font/woff2": ([".woff2"], "Web font"),
    "application/x-font-ttf": ([], ""),
    "application/x-font-otf": ([], ""),

    "application/vnd.oasis.opendocument.text": ([".odt"], "OpenDocument text"),
    "application/vnd.oasis.opendocument.spreadsheet": ([".ods"], "OpenDocument spreadsheet"),
    "application/vnd.oasis.opendocument.presentation": ([".odp"], "OpenDocument presentation"),
    "application/vnd.oasis.opendocument.presentation-template": ([".otp"], "OpenDocument presentation template"),
    "application/msword": ([".doc"], "Word document"),
    "application/vnd.openxmlformats-officedocument.wordprocessingml.document": ([".docx"], "Word document"),
    "application/vnd.ms-excel": ([".xls"], "Excel workbook"),
    "application/vnd.openxmlformats-officedocument.spreadsheetml.sheet": ([".xlsx"], "Excel workbook"),
    "application/vnd.ms-powerpoint": ([".ppt", ".pps"], "PowerPoint presentation"),
    "application/vnd.openxmlformats-officedocument.presentationml.presentation": (
        [".pptx"], "PowerPoint presentation"),
    "application/vnd.openxmlformats-officedocument.presentationml.slideshow": ([".ppsx"], "PowerPoint slide show"),
    "application/vnd.openxmlformats-officedocument.presentationml.template": ([".potx"], "PowerPoint template"),
    "application/vnd.ms-powerpoint.presentation.macroEnabled.12": ([".pptm"], "PowerPoint presentation with macros"),

    "application/pdf": ([".pdf"], "PDF document"),
    "application/postscript": ([".ps"], "PostScript document"),
    "application/epub+zip": ([".epub"], "E-book"),
    "application/x-fictionbook+xml": ([".fb2"], "E-book"),
    "application/x-mobipocket-ebook": ([".mobi"], "E-book"),
    "application/vnd.amazon.ebook": ([".azw"], "E-book"),
    "application/vnd.amazon.mobi8-ebook": ([".azw3"], "E-book"),

    "image/png": ([".png"], "PNG image"),
    "image/jpeg": ([".jpg", ".jpeg", ".jfif"], "JPEG image"),
    "image/gif": ([".gif"], "GIF image"),
    "image/bmp": ([".bmp"], "Bitmap image"),
    "image/webp": ([".webp"], "WebP image"),
    "image/tiff": ([".tif", ".tiff"], "TIFF image"),
    "image/heif": ([".heif"], "HEIF image"),
    "image/heic": ([".heic"], "HEIC image"),
    "image/avif": ([".avif"], "AVIF image"),
    "image/jxl": ([".jxl"], "JPEG XL image"),
    "image/qoi": ([".qoi"], "QOI image"),
    "image/x-tga": ([".tga"], "TGA image"),
    "image/x-portable-pixmap": ([".ppm"], "PPM image"),
    "image/x-portable-graymap": ([".pgm"], "PGM image"),
    "image/x-portable-bitmap": ([".pbm"], "PBM image"),
    "image/x-portable-anymap": ([".pnm"], "PNM image"),
    "image/x-xpixmap": ([".xpm"], "XPM image"),
    "image/x-xbitmap": ([".xbm"], "XBM image"),
    "image/vnd.adobe.photoshop": ([".psd"], "Photoshop image"),
    "image/vnd.microsoft.icon": ([".ico"], "Icon"),
    "image/x-icon": ([], ""),
    "image/x-exr": ([".exr"], "OpenEXR image"),
    "image/vnd.radiance": ([".hdr"], "Radiance HDR image"),
    "image/x-adobe-dng": ([".dng"], "Camera raw image"),
    "image/x-canon-cr2": ([".cr2"], "Camera raw image"),
    "image/x-nikon-nef": ([".nef"], "Camera raw image"),
    "image/x-sony-arw": ([".arw"], "Camera raw image"),
    "application/x-ultracanvas-raster": ([".ucraster"], "UltraPaint picture"),
    "image/x-ultracanvas-bitmap": ([".ucd"], "UltraCanvas layered image"),

    "image/svg+xml": ([".svg"], "SVG drawing"),
    "image/svg+xml-compressed": ([".svgz"], "SVG drawing (compressed)"),
    "application/x-xara": ([".xar"], "Xara drawing"),
    "image/x-emf": ([".emf"], "Enhanced metafile"),
    "image/x-wmf": ([".wmf"], "Windows metafile"),
    "image/vnd.dxf": ([".dxf"], "DXF drawing"),
    "image/vnd.dwg": ([".dwg"], "DWG drawing"),
    "image/x-eps": ([".eps"], "EPS drawing"),
    "application/illustrator": ([".ai"], "Illustrator drawing"),

    "model/stl": ([".stl"], "STL model"),
    "model/x.stl-ascii": ([], ""),
    "model/x.stl-binary": ([], ""),
    "model/obj": ([".obj"], "OBJ model"),
    "model/step": ([".step", ".stp"], "STEP model"),
    "model/vnd.collada+xml": ([".dae"], "COLLADA model"),
    "model/x3d+xml": ([".x3d"], "X3D model"),
    "model/x3d+vrml": ([".x3dv"], "X3D model"),
    "model/vrml": ([".wrl"], "VRML model"),
    "image/x-3ds": ([".3ds"], "3DS model"),
    "application/x-blender": ([".blend"], "Blender file"),

    "application/x-ultravideo": ([".ultravideo"], "UltraVideo project"),
    "video/mp4": ([".mp4", ".m4v"], "MP4 video"),
    "video/x-matroska": ([".mkv"], "Matroska video"),
    "video/webm": ([".webm"], "WebM video"),
    "video/quicktime": ([".mov"], "QuickTime video"),
    "video/x-msvideo": ([".avi"], "AVI video"),
    "video/mpeg": ([".mpg", ".mpeg"], "MPEG video"),
    "video/ogg": ([".ogv"], "Ogg video"),
    "audio/mpeg": ([".mp3"], "MP3 audio"),
    "audio/x-wav": ([".wav"], "WAV audio"),
    "audio/wav": ([], ""),
    "audio/flac": ([".flac"], "FLAC audio"),
    "audio/ogg": ([".ogg", ".oga"], "Ogg audio"),
    "audio/opus": ([".opus"], "Opus audio"),
    "audio/mp4": ([".m4a"], "MPEG-4 audio"),
    "audio/x-m4a": ([], ""),
    "audio/aac": ([".aac"], "AAC audio"),

    "inode/directory": ([], ""),
}

# What Explorer calls the files of TEXT_TYPES no MIME type above stands for.
# One without a row is named as Windows names it: "TOML file".
MORE_NAMES = {
    ".log": "Log file",
    ".ini": "Configuration file",
    ".cfg": "Configuration file",
    ".conf": "Configuration file",
    ".m": "Objective-C source file",
    ".mm": "Objective-C++ source file",
    ".ts": "TypeScript file",
    ".java": "Java source file",
    ".cs": "C# source file",
    ".rs": "Rust source file",
    ".go": "Go source file",
    ".cmake": "CMake file",
    ".html": "HTML document",
    ".htm": "HTML document",
}

# Types an application of ours takes the double-click of also where another
# one only offers itself for them: UltraTexter is the suite's Markdown editor.
# Never where somebody chose a program, nor where one is the default. Explorer
# asks once for such a type; UltraFiler goes by the default
# (UltraCanvasFileTypes.nsh).
OWN_TYPES = {".md", ".markdown", ".mkd"}


@dataclass
class Registration:
    """One file type of one program, as the installer registers it."""
    program: str       # the .exe's name without .exe
    extension: str     # ".md"
    name: str          # "Markdown document"
    takes: str         # "": never the double-click, another of ours comes
                       # first; "free": where nothing opens the type; "own":
                       # see OWN_TYPES


@dataclass
class Program:
    exe: str
    name: str          # Name= of its desktop entry
    comment: str       # Comment=
    mime_types: List[str]


def extensions_of(mime: str) -> List[str]:
    if mime not in EXTENSIONS:
        raise SystemExit(f"Error: {mime}, in a desktop entry's MimeType=, has no row in EXTENSIONS "
                         "(scripts/windows_file_types.py)")
    return EXTENSIONS[mime][0]


def read_programs(repo_root: str) -> List[Program]:
    """The applications whose desktop entry names file types.

    Not those that name only what has no extension (UltraFiler's folders,
    UltraStore's addresses).
    """
    programs = []
    for path in sorted(glob.glob(os.path.join(repo_root, "Apps", "*", "*.desktop"))):
        fields: Dict[str, str] = {}
        group = ""
        with open(path, encoding="utf-8") as f:
            for line in f:
                line = line.strip()
                if line.startswith("["):
                    group = line
                elif group == "[Desktop Entry]" and "=" in line:
                    key, _, value = line.partition("=")
                    fields.setdefault(key.strip(), value.strip())
        words = fields.get("Exec", "").split()
        types = [t for t in fields.get("MimeType", "").split(";")
                 if t and not t.startswith("x-scheme-handler/")]
        if words and any(extensions_of(t) for t in types):
            exe = os.path.basename(words[0])
            programs.append(Program(exe, fields.get("Name", exe), fields.get("Comment", "").rstrip("."), types))
    return programs


def read_session_defaults(repo_root: str) -> Dict[str, str]:
    """MIME type -> the program that comes first for it on ULTRA OS."""
    defaults = {}
    with open(os.path.join(repo_root, SESSION_DEFAULTS), encoding="utf-8") as f:
        for line in f:
            match = re.match(r"^([^#\[=\s]+)=([^;\s]+)\.desktop", line)
            if match:
                defaults[match.group(1)] = match.group(2)
    return defaults


def type_name(extension: str) -> str:
    for extensions, name in EXTENSIONS.values():
        if extension in extensions:
            return name
    return MORE_NAMES.get(extension, extension[1:].upper() + " file")


def first_choices(repo_root: str) -> Dict[str, str]:
    """Extension -> the program that comes first for it."""
    first = {}
    for program, groups in PACKAGE_TYPES.items():
        for group in groups:
            for extension in group.extensions:
                first[extension] = program
    for mime, program in read_session_defaults(repo_root).items():
        for extension in EXTENSIONS.get(mime, ([], ""))[0]:
            first[extension] = program
    return first


def registrations(programs: List[Program], repo_root: str) -> List[Registration]:
    """Every type of every program given, program by program.

    One program of them takes a type's double-click: the one that comes first
    on ULTRA OS, or, where that one is not among them, the first that opens
    the type.
    """
    opens: Dict[str, List[str]] = {}
    for program in programs:
        extensions: List[str] = []
        for mime in program.mime_types:
            extensions += extensions_of(mime)
        for group in PACKAGE_TYPES.get(program.exe, []):
            extensions += group.extensions
        opens[program.exe] = list(dict.fromkeys(extensions))

    first = first_choices(repo_root)
    taker: Dict[str, str] = {}
    for exe, extensions in opens.items():
        for extension in extensions:
            if extension not in taker or first.get(extension) == exe:
                taker[extension] = exe
    return [Registration(exe, extension, type_name(extension),
                         "" if taker[extension] != exe else "own" if extension in OWN_TYPES else "free")
            for exe, extensions in opens.items() for extension in extensions]


def nsis_string(text: str) -> str:
    """A text inside double quotes as makensis reads it."""
    return text.replace("$", "$$").replace('"', '$\\"')


def nsis_list(programs: List[Program], repo_root: str) -> str:
    lines = ["; Generated by scripts/windows_file_types.py"]
    types = registrations(programs, repo_root)
    for program in programs:
        lines.append(f'!insertmacro UC_FILE_PROGRAM "{program.exe}" "{nsis_string(program.name)}" '
                     f'"{nsis_string(program.comment)}"')
        lines += [f'!insertmacro UC_FILE_TYPE "{t.program}" "{t.extension}" "{nsis_string(t.name)}" "{t.takes}"'
                  for t in types if t.program == program.exe]
    return "\n".join(lines) + "\n"


def main() -> int:
    parser = argparse.ArgumentParser(description="The installer's list of file types")
    parser.add_argument("--dist", required=True, help="the packaged folder: a program without its .exe there is left out")
    parser.add_argument("--app", default="", help="only this program")
    parser.add_argument("--output", required=True, help="the .nsh to write")
    parser.add_argument("--repo-root", default=REPO_ROOT)
    args = parser.parse_args()

    programs = [p for p in read_programs(args.repo_root)
                if os.path.isfile(os.path.join(args.dist, p.exe + ".exe")) and (not args.app or p.exe == args.app)]
    with open(args.output, "w", encoding="utf-8", newline="\n") as f:
        f.write(nsis_list(programs, args.repo_root))
    types = registrations(programs, args.repo_root)
    taken = sum(1 for t in types if t.takes)
    print(f"  File types: {len(types)} for {', '.join(p.name for p in programs) or 'no application'}"
          f" ({taken} open with a double-click where nothing else does)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
