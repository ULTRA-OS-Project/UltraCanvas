# The history of every source file

What changed in a source file, newest first, one page per file:

```
UltraCanvas/include/UltraCanvasWindow.h     the file
FileHistory/UltraCanvas/include/UltraCanvasWindow.h.md     its history
```

`python3 scripts/file_history.py show <file>` prints it, with the notes that
have no number yet on top.

## Adding to it

A change writes one new file, `FileHistory/pending/<change>.md`:

```markdown
## UltraCanvas/include/UltraCanvasWindow.h
autoResizeToContent goes on following the content on X11

## Apps/ChatCube/ui/ChatCubeWindow.h
## Apps/ChatCube/ui/ChatCubeWindow.cpp
recovering the ID in a window of its own beside the chats
```

- One heading per source file, its path from the top of the repository.
  Headings above one another share the text under them.
- One or two sentences: what is new, and the names to look for.
- **No number and no date.** Both are added on `main` after the merge
  (`changelog-fold.yml`): the note moves to the file's page under its next
  number, and the pending file is deleted.
- Not every change needs one. A user reads the product's changelog
  (`changelog.d/`); this is for whoever opens the source file next.

`python3 scripts/file_history.py note <file>... -m "what changed"` writes it.

**Never** put a `// Version:` or `// Last Modified:` line in a file's head - its
comment, or the string a Python file starts with -, and never edit a page here
other than your own pending file.
`python3 scripts/file_history.py check` refuses both, in CI too.

## Why not in the files

Until the end of 2026 these notes were `// Version: 1.4.0 - what changed`
lines at the top of the source file itself. Every change wrote to the same
place, so any two branches that touched one file conflicted there, even when
their code had nothing to do with each other. A pull request that was green
conflicted as soon as another was merged, had to take `main` in, and waited
hours for its builds again.

A branch from before still has such lines. `python3 scripts/merge_main.py`
turns what it wrote into a pending note.

A file without a page has had no note since it was created: that is 1.0.0,
and its first note becomes 1.0.1.
