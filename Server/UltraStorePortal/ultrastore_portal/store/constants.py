"""The fixed lists the catalog is written from - the same words
Apps/UltraStore/core/Catalog.cpp reads (Docs/UltraStore/README.md, *The
admin backend's settings*). A word added here that the native store does
not know is refused or ignored there, so the lists move together.

Version: 0.4.0 - the store's own cloud storage as a kind (STORAGE)
Version: 0.3.0 - which processors go with which system (ARCHITECTURES_OF)
Version: 0.1.0
"""

from __future__ import annotations

import re

# The store's categories, in the order its browser shows them
# (StoreCategories(), Catalog.h).
CATEGORIES = [
    ("audio", "Music and audio"),
    ("video", "Video"),
    ("graphics", "Graphics and photos"),
    ("office", "Office"),
    ("communication", "Communication"),
    ("internet", "Internet"),
    ("development", "Developer tools"),
    ("education", "Education"),
    ("science", "Science"),
    ("finance", "Finance"),
    ("security", "Security"),
    ("games", "Games"),
    ("system", "System"),
    ("utilities", "Utilities"),
]
CATEGORY_NAMES = dict(CATEGORIES)

SOFTWARE_KINDS = [("app", "Application"), ("runtime", "Runtime"), ("library", "Library")]
# The shops' products are App rows too (shops/constants.py has them and their shops): the money and the
# publisher are one thing for every shop. The catalog the native store reads carries software only.
PRODUCT_KINDS = [("goods", "Goods"), ("offer", "Trade offer"), ("video", "Video"), ("album", "Album"), ("podcast", "Podcast"),
                 ("ebook", "E-book"), ("audiobook", "Audiobook")]
# The store's own cloud storage (storage/): one row, which every storage order names. It is in no list, no
# catalog and no checkout but its own page's, so it is neither software nor a product.
STORAGE = "storage"
KINDS = SOFTWARE_KINDS + PRODUCT_KINDS + [(STORAGE, "Cloud storage")]
SOFTWARE = tuple(k for k, _ in SOFTWARE_KINDS)
PRODUCTS = tuple(k for k, _ in PRODUCT_KINDS)
SELLABLE_KINDS = ("app",) + PRODUCTS
SHOP_OF_KIND = {"goods": "market", "offer": "trade", "video": "video", "album": "music", "podcast": "music", "ebook": "books", "audiobook": "books"}

OPERATING_SYSTEMS = [
    ("linux", "Linux"),
    ("windows", "Windows"),
    ("macos", "macOS"),
    ("ultraos", "ULTRA OS"),
    ("android", "Android"),
    ("ios", "iOS"),
    ("wasm", "WebAssembly"),
]
OS_NAMES = dict(OPERATING_SYSTEMS)

ARCHITECTURES = [
    ("x86_64", "x86_64 (Intel / AMD 64-bit)"),
    ("arm64", "arm64"),
    ("armv7", "armv7"),
    ("riscv64", "riscv64"),
    ("wasm32", "wasm32"),
    ("universal", "universal (a macOS fat binary)"),
    ("any", "any (no native code)"),
]

# Which processors go with which system, where it is not "any of them": a
# universal binary is a macOS fat binary, wasm32 is WebAssembly's and its only
# one (UltraStoreTypes.h). The package form offers and accepts only these.
ARCHITECTURES_OF = {"wasm": ("wasm32", "any")}
ARCHITECTURE_ONLY_FOR = {"universal": ("macos",), "wasm32": ("wasm",)}


def architecture_fits(system: str, arch: str) -> bool:
    return arch in ARCHITECTURES_OF.get(system, (arch,)) and system in ARCHITECTURE_ONLY_FOR.get(arch, (system,))


# The archive formats the native installer unpacks (Installer.cpp), by the
# file name's ending - the longest first, so .tar.gz is not read as .gz.
PACKAGE_FORMATS = [
    (".tar.gz", "tar.gz"),
    (".tar.xz", "tar.xz"),
    (".tar.zst", "tar.zst"),
    (".tar.bz2", "tar.bz2"),
    (".tgz", "tgz"),
    (".tar", "tar"),
    (".zip", "zip"),
    (".7z", "7z"),
    (".appimage", "appimage"),
]

CHANNELS = [("stable", "Stable"), ("beta", "Beta")]

PRICING_MODELS = [("free", "Free"), ("one-time", "One-time purchase"), ("monthly", "Monthly subscription"), ("yearly", "Yearly subscription")]
UPDATE_PERIODS = [("always", "Always"), ("never", "The bought version only"), ("until", "Until a date")]
VISIBILITIES = [
    ("listed", "Listed - everyone finds it"),
    ("unlisted", "Unlisted - reachable by its link only"),
    ("hidden", "Hidden - served only to machines that have it"),
]
LIFECYCLES = [
    ("active", "Active"),
    ("deprecated", "Deprecated - installs with a notice"),
    ("withdrawn", "Withdrawn - no new installs"),
]
AGE_RATINGS = [("", "Everyone"), ("3", "3+"), ("7", "7+"), ("12", "12+"), ("16", "16+"), ("18", "18+")]

# The games shop (Docs/UltraStore/design/README.md, the Games pages): a game
# is an app in the `games` category with a `game` object in the catalog -
# its genre from this list, the PEGI content descriptors behind the age
# rating, how many play and whether at one screen, the controller, a
# trailer, what machine it needs, and whether the free download is a demo.
GENRES = [
    ("action", "Action"),
    ("3d", "3D"),
    ("simulation", "Simulation"),
    ("tactics", "Tactics"),
    ("adventure", "Adventure"),
    ("learning", "Learning"),
    ("retro", "Retro"),
    ("board", "Board games"),
    ("puzzle", "Puzzle"),
    ("racing", "Racing"),
    ("rpg", "Role-playing"),
    ("sports", "Sports"),
]
GENRE_NAMES = dict(GENRES)
# PEGI's content descriptors, by their ids.
DESCRIPTORS = [
    ("violence", "Violence"),
    ("bad-language", "Bad language"),
    ("fear", "Fear"),
    ("gambling", "Gambling"),
    ("sex", "Sex"),
    ("drugs", "Drugs"),
    ("discrimination", "Discrimination"),
    ("in-game-purchases", "In-game purchases"),
]
DESCRIPTOR_NAMES = dict(DESCRIPTORS)
CONTROLLERS = [("", "Not said"), ("none", "Keyboard and mouse only"), ("supported", "Controller supported"), ("required", "Controller required")]
CONTROLLER_NAMES = dict(CONTROLLERS)

REPORT_KINDS = [
    ("malware", "Malware or harmful behaviour"),
    ("broken", "Does not install or start"),
    ("misleading", "Misleading listing"),
    ("content", "Inappropriate content"),
    ("copyright", "Copyright or trademark"),
    ("other", "Something else"),
]

# Catalog.cpp, IsReverseDns: letters, digits, '.', '-', '_', at least one
# dot, none at an end. The portal is stricter about case and length.
APP_ID_PATTERN = re.compile(r"^[a-z0-9][a-z0-9_-]*(\.[a-z0-9][a-z0-9_-]*)+$")
VERSION_PATTERN = re.compile(r"^[0-9]+(\.[0-9]+){0,3}([a-z0-9.+-]*)$")
MIN_OS_PATTERN = re.compile(r"^[0-9]+(\.[0-9]+)*$")
HEX64_PATTERN = re.compile(r"^[0-9a-f]{64}$")


def package_format_of(file_name: str) -> str:
    """The format a file name names, or '' for one the store cannot unpack."""
    lower = file_name.lower()
    for ending, name in PACKAGE_FORMATS:
        if lower.endswith(ending):
            return name
    return ""
