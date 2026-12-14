- **UltraAI can install colibri.** The colibri adapter (`UltraAIColibri.h`)
  gains three blocking calls with progress and cancel:
  `InstallColibriRuntime` (a Python 3.10 or newer - the system's, else a
  portable CPython 3.13 from python-build-standalone, downloaded, checked
  against its built-in SHA-256 and unpacked into colibri's setup home - and
  colibri's prebuilt release, checked against its `SHA256SUMS.txt` and
  unpacked where colibri's own setup puts one), `ListColibriModels` (colibri's
  catalogue as it fits this computer) and `RunColibriSetup` (colibri's own
  setup for one model, its progress read from `install-state.json`, stopped
  through a lease that also ends it when the application goes away; a
  stopped download goes on where it stopped). `StartColibriServer` and
  `StopColibriServer` then use the installed Python first.
  `ColibriCanInstall()` says whether the build has what it needs (UltraNet,
  UltraCrypt, VirtualFS); new test `ultraai.colibri_install`.
