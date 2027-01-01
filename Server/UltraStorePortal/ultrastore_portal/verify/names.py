"""Names compared: whether a register, VIES and an application mean the same
organisation, and whether a new name only looks like one that is confirmed.

Version: 0.1.0
"""

from __future__ import annotations

import re
import unicodedata
from difflib import SequenceMatcher

GERMAN = str.maketrans({"ä": "ae", "ö": "oe", "ü": "ue", "ß": "ss", "ø": "oe", "å": "aa", "æ": "ae", "œ": "oe", "ł": "l", "đ": "d"})
# What a name says about its legal form, which registers write in different ways.
LEGAL_FORMS = {
    "gmbh", "ggmbh", "mbh", "ug", "haftungsbeschraenkt", "ag", "kg", "kgaa", "ohg", "gbr", "egbr", "co", "ek", "ekfr", "ev", "eg", "partg", "partgmbb", "se",
    "sa", "sarl", "sas", "sasu", "eurl", "scop", "srl", "spa", "sapa", "snc", "bv", "nv", "vof", "bvba", "ltd", "limited", "llc", "llp", "inc", "plc", "corp",
    "oy", "oyj", "ab", "as", "asa", "aps", "sro", "doo", "dd", "ltda", "lda", "sl", "slu", "zoo", "sp", "kft", "zrt", "nyrt", "eood", "ood", "ead", "uab", "sia", "ou",
}
# Letters that are drawn alike, brought down to one of them.
LOOK_ALIKE = str.maketrans({
    "0": "o", "1": "l", "i": "l", "j": "l", "|": "l", "5": "s", "q": "g", "9": "g", "8": "b", "2": "z",
    # Cyrillic and Greek letters that look Latin.
    "а": "a", "е": "e", "о": "o", "р": "p", "с": "c", "у": "y", "х": "x", "к": "k", "м": "m", "т": "t", "н": "h", "в": "b", "і": "l", "ѕ": "s", "ԁ": "d", "ɡ": "g",
    "α": "a", "ο": "o", "ρ": "p", "ν": "v", "τ": "t", "κ": "k", "ι": "l", "ε": "e", "υ": "u", "χ": "x", "η": "n",
})
CLOSE = 0.88


def _accented(letter: str) -> bool:
    """Whether a sign on this letter is an accent, which names are written
    with and without. In other scripts it is a vowel, or makes another letter."""
    return unicodedata.name(letter, "").startswith(("LATIN ", "GREEK ", "CYRILLIC "))


def _without_accents(text: str) -> str:
    out, letter = [], ""
    for c in unicodedata.normalize("NFKD", text):
        if unicodedata.category(c)[0] != "M":
            letter = c
        elif _accented(letter):
            continue
        out.append(c)
    return "".join(out)


def plain(name: str) -> str:
    """Lower case, without accents and signs: "Müller & Söhne" is "mueller soehne"."""
    text = unicodedata.normalize("NFKC", name or "").casefold().translate(GERMAN)
    text = _without_accents(text)
    text = re.sub(r"(?<=\b\w)\.\s?(?=\w\b)", "", text)      # e. V., s.r.l.
    return " ".join("".join(c if unicodedata.category(c)[0] in "LMN" else " " for c in text).split())


def core(name: str) -> str:
    """The name without its legal form; a name that is nothing else stays whole."""
    words = plain(name).split()
    return " ".join([word for word in words if word not in LEGAL_FORMS] or words)


def same(first: str, second: str) -> bool:
    """Whether two records mean the same name."""
    return bool(core(first)) and core(first) == core(second)


def drawn(name: str) -> str:
    """The name as the eye takes it in at a glance: `Nordfertigunq` is `Nordfertigung`."""
    return core(name).replace(" ", "").translate(LOOK_ALIKE).replace("rn", "m").replace("vv", "w")


def close(first: str, second: str) -> bool:
    """Whether two values of `drawn` are close enough to be taken for each other."""
    if not first or not second:
        return False
    if first == second:
        return True
    if min(len(first), len(second)) < 5:   # short names differ by a letter all the time
        return False
    match = SequenceMatcher(None, first, second)
    return match.real_quick_ratio() >= CLOSE and match.quick_ratio() >= CLOSE and match.ratio() >= CLOSE
