- **The website upload of an older version's release now uses the current
  upload script.** The Build's `publish-sdk-website` job took
  `scripts/upload-sdk-website.sh` from the commit being released (`sha`),
  not from the commit the workflow runs from. A release of picked rows for
  a version made before `--keep-latest` existed would have got that
  version's copy of the script, which refuses the option. For example, the
  macOS Intel archives added to 0.9.730: the script would have printed its
  usage and stopped, and the Intel SDK would never have reached the
  website. The job now checks out the script alone, from the workflow's own
  commit (`github.workflow_sha`). The version still comes from the released
  commit's changelog, through `publish-sdk`.
