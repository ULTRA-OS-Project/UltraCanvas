- **The team's admin tools are out of the public build.** UltraStoreAdmin,
  UltraFeedback Admin and UltraAI ServerAdmin are now the `admin` group of
  `.github/ci-apps.json`, marked `"packaged": false`: main and every release
  build leave them off, so they no longer reach the Windows package (which
  took every `.exe` of the build tree). They are built and tested on a pull
  request labelled `ci:admin`, or a Build dispatch whose `apps` names
  `admin`; the gate refuses a release dispatch that names it, and
  `package-win.sh` skips their programs by name whatever the build tree
  holds. UltraDBAdmin, a product for users, stays in the standard build.
