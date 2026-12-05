- **`check_pr_overlap.py --paths`: who else is working in these files, asked
  when a task starts.** The script compared a finished branch with the other
  open pull requests, which is the end of a task; two sessions built the same
  decompression limit and fuzz targets for a day before one asked. `--paths
  <file or folder> ...` lists the open pull requests, and the branches of the
  last days that have none yet, that change those files - on a branch with no
  change of its own. A new hook (`.claude/hooks/check-overlap.sh`) asks it the
  first time a session edits each file and tells the assistant, without
  blocking. The script also lists the open pull requests through the REST API
  where `gh pr list` is refused, instead of falling back to guessing from
  recent branches.
