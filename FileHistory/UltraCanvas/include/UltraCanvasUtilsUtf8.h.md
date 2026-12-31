# UltraCanvas/include/UltraCanvasUtilsUtf8.h

- **1.3.0** (2026-10-01) utf8_lower - a string lower-cased as the case-insensitive searches compare it, for a caller that searches the same text many times
- **1.2.0** utf8_find_all / utf8_replace_all - every match in one linear pass, for search highlighting, match counting and Replace All on large documents.
- **1.1.0** byte-offset boundary helpers (utf8_align_boundary / utf8_prev_boundary / utf8_next_boundary / utf8_boundaries / utf8_bytes_for_chars) plus utf8_make_valid, for buffers that address text by byte offset and must not split a character in half.
