# CLAUDE.md

All assistant guidance for this repository lives in [AGENTS.md](AGENTS.md) —
read that file first.

Quick pointers:

- Module registry: `Masterfile_modules.md`
- Component docs (consult before using any widget): `Docs/UltraCanvas/`
- LLM-ready docs index: `llms.txt` (full corpus: `llms-full.txt`)
- After editing docs, run `python3 scripts/generate_doc_toc.py` (the
  `## Contents` inventory of every demo-app doc). Do not commit `llms.txt` /
  `llms-full.txt` - `main` regenerates them after the merge and CI refuses a
  pull request that changes them; after
  editing a component doc, `python3 scripts/check_doc_examples.py <doc>`
  compiles its C++ against the headers (CI runs it over every component doc
  and fails on any finding)
- Every file a user loads or saves goes through `UltraCanvasFileLoader`
  (dialogs, readers / writers, format inventory, save settings - a drawing
  to a bitmap is `SaveVectorDocument` with a size); only a program's own
  internal files (settings, caches, logs) are read and written directly -
  see *Core conventions* in `AGENTS.md`
- Text a person reads goes through `Tr` (`UltraLocalisation`); after adding
  one, run `python3 scripts/extract_ui_strings.py` (the English catalogues
  under `media/locale/en/`) and `python3 scripts/check_locale_catalogues.py
  --base origin/main`: a text a branch adds comes translated in every
  language, or the check fails (`python3 scripts/locale_gaps.py` lists what
  is missing, writes work lists and merges the translations);
  a catalogue there that conflicts in a merge is never merged by hand - merge
  the base, rerun `extract_ui_strings.py` (it rebuilds the conflicted file),
  `git add` it (`scripts/merge_main.py` does all of that, and the translated
  catalogues with it)
- A window that is not an application's first opens over the window it
  comes from, on that window's monitor: a parent (`config.parentWindow` /
  `SetTransientParent`) and `CenterOnParent`, or `CenterOnActiveWindow()` -
  never the platform's default place - see *Core conventions* in `AGENTS.md`
- File paths are UTF-8 in every application: convert with `PathToUtf8` /
  `PathFromUtf8` (`UltraCanvasPathUtf8.h`), never `p.string()` or
  `fs::path(str)` — see *Core conventions* in `AGENTS.md`
- End every reply that reports work with a `## Delivery` block, a
  `## Next Task` block and an `## Other recommendations` block — see
  *Reporting back* in `AGENTS.md`; a question or offer to the user goes in
  those blocks (an offer is the recommendation's own bullet), never in a
  separate paragraph under them
- `## Delivery` is not optional when code was written. Run
  `git status --short` before writing it and report what it says:
  1. **anything uncommitted?** — this container is thrown away when the
     session ends, so an uncommitted edit is lost, not pending. Commit it, or
     say in the block that it is uncommitted and will be lost.
  2. **how much, and pushed?** — files and `+/-` lines, branch and SHA, or
     that the commits are still local.
  3. **a pull request?** — its number and state, or the words "no pull
     request". Pushed is not in review, and the reader cannot tell the
     difference unless it is said.
- When a task starts, as soon as you know where it will work, run
  `python3 scripts/check_pr_overlap.py --paths <file or folder> ...`: it names
  the open pull requests and recent branches already changing those files, so
  the same work is not done twice (a hook asks again at the first edit of
  each file) - see rule 4 of *Branch and pull-request rules* in `AGENTS.md`
- What a change did to a single source file is a note:
  `python3 scripts/file_history.py note <file>... -m "what changed"` writes
  `FileHistory/pending/<branch>.md`. Never a `// Version:` or
  `// Last Modified:` line in the file's head (CI refuses it) - see
  *Versioning* in `AGENTS.md`
- Before opening a pull request and before every push to one, run
  `python3 scripts/check_pr_overlap.py` (or with `--branches` and the open
  PRs' heads from the GitHub tools): it predicts conflicts with the other open
  pull requests - see rule 4 of *Branch and pull-request rules* in `AGENTS.md`
- Work that comes in steps is one pull request, opened when it is
  complete: the steps are commits, verified where the session runs and
  pushed with no pull request open - a pull request builds on two or more
  machines at every push to it and cancels the build that was running - see
  rule 11 of *Branch and pull-request rules* in `AGENTS.md`
- When `main` has overtaken a branch (GitHub says the pull request
  conflicts), run `python3 scripts/merge_main.py`: it merges `origin/main`
  and resolves what a rule can - an older branch's `// Version:` lines, the
  catalogues in every language, generated files - and lists what is left for
  a person; it never pushes - see rule 4 of *Branch and pull-request rules*
  in `AGENTS.md`. A conflict where one side moved a block of `CMakeLists.txt`
  into a `cmake/*.cmake` file: carry the lines `main` added to the block into
  the moved file - `scripts/check_merge_drops.py` (run by `merge_main.py` and
  CI) refuses a merge that leaves a build-file line out
- A pull request that changes the browser build (`UltraCanvas/OS/WASM/`,
  the wasm sysroot, `EMSCRIPTEN` branches, or an app built as a page or on
  the runtime: UltraPaint, ArtCreator, UltraDBAdmin, the UltraStore web
  store, UltraWeb) gets the `ci:wasm` label, or the WebAssembly build first
  runs on `main` - see *Building and testing* in `AGENTS.md`
- A pull request whose change is platform-specific (a platform layer,
  packaging, a bundled library, or code that behaves differently on Windows /
  macOS / ARM - file names, paths, `#ifdef _WIN32`) gets the `ci:distro`
  label, or Linux arm64 and Windows ARM are not built (one row alone is its
  own label, `ci:linux-arm64`, `ci:windows-arm64`, ...); a left-out row still
  reads green in seconds, so count only the rows that built - see rule 8 of
  *Branch and pull-request rules* in `AGENTS.md`; an Android change also gets
  `ci:emulator` (x86_64 and the emulator jobs, which a pull request
  otherwise skips)
- A pull request that changes only server packages (`Server/`, but for the
  ChatCube relay and the portal's `feedback/products.json`) builds no
  application, and its Build is green in a minute: the servers' own workflows
  are its check - see *Building and testing* in `AGENTS.md`
- macOS is not in the standard build: a pull request builds it only with the
  `ci:macos` label (Apple silicon and Intel). Add it when the change touches
  macOS code or behaves differently there, or when the user asks - otherwise
  leave it off, and say in the report that macOS was not built - see
  *Building and testing* in `AGENTS.md`
- iOS is built only for iOS-only code: a pull request gets `ci:ios` only when
  it changes `UltraCanvas/OS/iOS/`, `scripts/ios-*` or `Tests/iOS/`, or when
  the user asks for an iOS build - never because it changes ChatCube or shared
  code an iOS app links - see *Building and testing* in `AGENTS.md`
- Apps listed in `.github/ci-apps.json` (UltraFIBU, UltraClaude, and the
  `admin` group) are outside the standard build: a pull request that changes
  one gets the label `ci:<app>` (`ci:UltraFIBU`, `ci:UltraClaude`,
  `ci:admin`), or CI never builds it. The admin tools (UltraStoreAdmin,
  UltraAdminSupport, ULTRA OS News Admin, UltraCloud
  Admin, UltraAI ServerAdmin) are never in a public package; a new admin app
  joins that group
  - see *Building and testing* in `AGENTS.md`
- When you open a pull request, rename the chat so its title starts with
  the PR number (`#<n> <title>`, via `set_session_title`) — see rule 7 of
  *Branch and pull-request rules* in `AGENTS.md`
- The last reply before the chat waits for the user ends with the line
  `Code needs to be PRed (N lines)` — `N` measured against the merge base
  with `origin/main` (committed + uncommitted + untracked), `(0 lines)` when
  nothing differs. See *The closing line* in `AGENTS.md`. The `Stop` hook
  measures `N` too and blocks a reply that ends on another line or number.
