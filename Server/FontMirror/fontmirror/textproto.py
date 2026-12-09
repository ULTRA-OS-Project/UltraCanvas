"""Reading Google Fonts' METADATA.pb: protocol buffers in their text format.

Only what the format needs to be read without the schema - which the mirror
does not carry, so a field Google adds later is read like any other:

    name: "Playfair Display"           a scalar: string, number, enum, bool
    fonts {                            a message, braces, optionally "fonts: {"
      weight: 400
    }
    subsets: "latin"                   a field given twice is a list

Every field comes back as a list of its values in file order (a message as a
dict of the same shape), because the text alone cannot say whether a field
seen once is repeated. `first(...)` and `all_of(...)` read them.

Strings take C escapes, including octal and hex bytes, which protobuf uses
for UTF-8 outside ASCII ("S\\303\\270rensen"); the bytes are decoded as UTF-8.
Adjacent string literals are joined, as in C.
"""

from __future__ import annotations

import re

__all__ = ["TextProtoError", "parse", "first", "all_of"]


class TextProtoError(ValueError):
    """The text is not protobuf text format."""


_TOKEN = re.compile(
    r"""
    (?P<space>\s+|\#[^\n]*)
  | (?P<string>"(?:[^"\\\n]|\\.)*"|'(?:[^'\\\n]|\\.)*')
  | (?P<punct>[{}:;,<>\[\]])
  | (?P<word>[A-Za-z0-9_.+\-]+)
    """,
    re.VERBOSE,
)

_SIMPLE_ESCAPES = {
    "n": b"\n", "t": b"\t", "r": b"\r", "a": b"\a", "b": b"\b", "f": b"\f", "v": b"\v",
    "\\": b"\\", "'": b"'", '"': b'"', "?": b"?",
}


def _unescape(body: str) -> str:
    out = bytearray()
    i = 0
    while i < len(body):
        c = body[i]
        if c != "\\":
            out += c.encode("utf-8")
            i += 1
            continue
        i += 1
        if i >= len(body):
            raise TextProtoError("a string ends in a backslash")
        c = body[i]
        if c in _SIMPLE_ESCAPES:
            out += _SIMPLE_ESCAPES[c]
            i += 1
        elif c in "01234567":
            digits = re.match(r"[0-7]{1,3}", body[i:]).group(0)
            out.append(int(digits, 8) & 0xFF)
            i += len(digits)
        elif c in "xX":
            digits = re.match(r"[0-9A-Fa-f]{1,2}", body[i + 1:])
            if not digits:
                raise TextProtoError("\\x without hex digits")
            out.append(int(digits.group(0), 16))
            i += 1 + len(digits.group(0))
        elif c in "uU":
            width = 4 if c == "u" else 8
            digits = body[i + 1:i + 1 + width]
            if not re.fullmatch(r"[0-9A-Fa-f]{%d}" % width, digits):
                raise TextProtoError("a malformed \\%s escape" % c)
            out += chr(int(digits, 16)).encode("utf-8")
            i += 1 + width
        else:
            raise TextProtoError("an unknown escape \\%s" % c)
    try:
        return out.decode("utf-8")
    except UnicodeDecodeError as error:
        raise TextProtoError("a string that is not UTF-8") from error


def _scalar(word: str):
    lowered = word.lower()
    if lowered in ("true", "t"):
        return True
    if lowered in ("false", "f"):
        return False
    try:
        if re.fullmatch(r"[+-]?(0x[0-9a-fA-F]+|\d+)", word):
            return int(word, 0)
        if re.fullmatch(r"[+-]?(\d+\.?\d*|\.\d+)([eE][+-]?\d+)?[fF]?", word):
            return float(word.rstrip("fF"))
    except ValueError:
        pass
    return word   # an enum value: SANS_SERIF


def _tokens(text: str):
    position = 0
    line = 1
    while position < len(text):
        match = _TOKEN.match(text, position)
        if not match:
            raise TextProtoError("line %d: unexpected %r" % (line, text[position]))
        kind = match.lastgroup
        value = match.group(kind)
        if kind != "space":
            yield kind, value, line
        line += value.count("\n")
        position = match.end()


class _Parser:
    def __init__(self, text: str):
        self.tokens = list(_tokens(text))
        self.at = 0

    def peek(self):
        return self.tokens[self.at] if self.at < len(self.tokens) else (None, None, 0)

    def take(self):
        token = self.peek()
        self.at += 1
        return token

    def message(self, closing: str | None) -> dict:
        fields: dict = {}
        while True:
            kind, value, line = self.peek()
            if kind is None:
                if closing:
                    raise TextProtoError("the file ends inside a message")
                return fields
            if kind == "punct" and value == closing:
                self.take()
                return fields
            if kind == "punct" and value in ";,":
                self.take()
                continue
            if kind != "word":
                raise TextProtoError("line %d: a field name was expected, not %r" % (line, value))
            name = self.take()[1]
            kind, value, line = self.peek()
            if kind == "punct" and value == ":":
                self.take()
                kind, value, line = self.peek()
            if kind == "punct" and value in "{<":
                self.take()
                fields.setdefault(name, []).append(self.message("}" if value == "{" else ">"))
            elif kind == "punct" and value == "[":
                self.take()
                fields.setdefault(name, []).extend(self.list_values())
            else:
                fields.setdefault(name, []).append(self.value())

    def list_values(self) -> list:
        values = []
        while True:
            kind, value, line = self.peek()
            if kind == "punct" and value == "]":
                self.take()
                return values
            if kind == "punct" and value == ",":
                self.take()
                continue
            if kind == "punct" and value in "{<":
                self.take()
                values.append(self.message("}" if value == "{" else ">"))
            else:
                values.append(self.value())

    def value(self):
        kind, value, line = self.take()
        if kind == "string":
            text = _unescape(value[1:-1])
            while self.peek()[0] == "string":   # "a" "b" is "ab"
                text += _unescape(self.take()[1][1:-1])
            return text
        if kind == "word":
            return _scalar(value)
        raise TextProtoError("line %d: a value was expected, not %r" % (line, value))


def parse(text: str) -> dict:
    """The fields of a text-format message, each a list of values."""
    return _Parser(text).message(None)


def first(message: dict, name: str, default=None):
    """The first value of a field, or `default` when it is absent."""
    values = message.get(name)
    return values[0] if values else default


def all_of(message: dict, name: str) -> list:
    """Every value of a field, in file order (empty when absent)."""
    return list(message.get(name, []))
