# scripts/check_doc_examples.py

- **1.11.3** (2026-12-27) `extern "C"` is a definition at file scope, not a statement; the UltraIM module doc is checked (CHECKED_MODULE_DOCS)
- **1.11.1** the AudioFX module doc is checked (CHECKED_MODULE_DOCS)
- **1.11.0** a listed free function may be the global namespace's (the modules whose functions carry a prefix, not a namespace: all 66 of the UltraCrypt README's were reported as unknown); a constructor listed `= delete` is checked to be absent, not present; the UltraCrypt module docs are checked
- **1.10.2** the UltraMessage module doc is checked (CHECKED_MODULE_DOCS): two of its examples called functions of the reader's without declaring them
- **1.10.1** the UltraNet module docs are checked (CHECKED_MODULE_DOCS): its README's examples had six mistakes nothing compiled
- **1.10.0** UltraAI/include is on the include path and in the header index, for the UltraAI module docs
- **1.9.0** the baseline is signed per doc, and --update-baseline is the only way to write it: a hand-edited block fails --strict naming its doc; with docs named, --update-baseline replaces their entries and keeps the rest, so a partial run can update the file
- **1.8.0** a baseline key drops the UltraCanvas:: a clang writes before a type's name, so the file holds under clang 14 and 18 alike
- **1.7.0** the shared precompiled header is reused by what it was built from (the headers' content, the flags, clang), not by mtimes, and --pch-key prints that, so CI can cache it
- **1.6.0** a baseline entry no longer found fails --strict until the file is rewritten (--all also for a doc that is gone); the reported errors come from a -fno-spell-checking pass, so an undeclared name is one finding, not a chain of them in the terms of clang's guess at what was meant; a design doc's unknown type is a finding, not the reader's own type
- **1.5.0** a header's `// doc-check: example` comment is checked too
- **1.4.0** a name the checker declares is a member when a [this] lambda uses it; a name clang misreads as a template's (`name <`) is declared from the parse error that follows
- **1.3.1** --all covers the design documents too; their findings are baselined until their APIs exist
- **1.3.0** a member of a header class defined out of line goes in its namespace; a file-scope macro line is a definition; a listing may be in a top-level namespace the headers define; prose may name any framework header's function; `auto x = UltraCanvas::CreateX(...)` is typed
- **1.2.0** --all, --strict and the baseline, for CI
- **1.1.1** a copied type is checked against every type of its name, judged by the best match (BlendMode is three enums)
- **1.1.0** a snippet's #if blocks and #defines are kept in place, a doc-check comment can #define a macro, and prose may name what the doc's own headers and doc-check comment declare; `Name (` with a space is prose, not a call
- **1.0.1** a snippet's #include "..." is honoured, not only <...>
