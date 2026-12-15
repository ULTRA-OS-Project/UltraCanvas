- **`scripts/merge_main.py`: a pull request that `main` overtook takes `main`
  in with one command.** Most of what conflicts then is two changes written
  into the same place rather than two changes that disagree, and was
  resolved by hand each time, for another whole CI run each time (#1519:
  three times in eight hours). The script merges `origin/main` (or goes on
  with a merge in progress) and resolves by rule:
  - a header history both branches added a `// Version:` line to - both
    sides' entries are kept, the branch's on top; where `main`'s history went
    past its numbers they are renumbered by replaying their steps (patch,
    minor, major) on `main`'s newest, each renumbering printed; the later
    `Last Modified` date. The rest of the file is merged by git as before,
    and a real conflict in the code stays, alone, for a person;
  - the English catalogues, rebuilt by `extract_ui_strings.py` once no source
    file conflicts any more, and each translated catalogue, merged key by
    key from its three versions in the English catalogue's order;
  - generated files (`llms.txt`, the wiki's element reference): `main`'s copy.

  It exits 1 with the files a person has to decide, commits only with `-m`,
  and never pushes. Replayed on #1519's three merges it reproduces the first
  (31 catalogues) byte for byte, resolves the second (three header
  histories), and leaves the third with its one real conflict.
- **`check_pr_overlap.py` reports a conflict the script resolves as *by
  rule*, not as a conflict.** Two pull requests that each add a Version line
  to one file, or keys to one translated catalogue, no longer fail the check
  and ask for a merge order: whichever merges second runs `merge_main.py`.
