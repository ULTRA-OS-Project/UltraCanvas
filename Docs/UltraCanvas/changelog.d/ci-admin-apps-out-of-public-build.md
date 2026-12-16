- **The team's admin tools are out of the public build.** UltraStoreAdmin,
  UltraFeedback Admin and UltraAI ServerAdmin are now the `admin` group of
  `.github/ci-apps.json`, marked `"packaged": false`: main and every release
  build leave them off, so they no longer reach the Windows package (which
  took every `.exe` of the build tree). They are built and tested on a pull
  request labelled `ci:admin`, or a Build dispatch whose `apps` names
  `admin`; the gate refuses a release dispatch that names it, and
  `package-win.sh` skips their programs by name whatever the build tree
  holds. UltraDBAdmin, a product for users, stays in the standard build.
- **The Windows package no longer carries test programs and team tools.**
  The 0.9.711 package held, besides the admin tools, five test programs the
  `*Test` filter did not catch (UltraRtcApiStatus, SystemPowerProbe,
  UltraDatabaseExitClose, VectorExportFixtures, ultraai_fake_engine) and
  three of the team's working tools (ultrastore-web, the publish preview;
  ultralocalisation-draft, the translation drafter; chatcube-peer, a second
  ChatCube identity for testing). `package-win.sh` skips them by name; CI
  still builds the team tools on every row.
