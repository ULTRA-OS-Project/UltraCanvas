- **The Microsoft Store refused the package of one application as "a headless
  app".** `package-win-msix.sh --app <Program> --mode store` declared
  UltraFeedback, the program behind *Report a problem*, as a second
  application of the package, hidden from the Start menu
  (`AppListEntry="none"`). Partner Center refuses any hidden application,
  beside a visible one too, without a waiver from Microsoft.
  - The Store package now declares only the application itself.
    `UltraFeedback.exe` is still in it, and *Report a problem* starts it as a
    plain process. Its notifications are then headed with the application's
    name, and a click on one after it has quit does not start it again.
  - The `test` and `signed` packages are unchanged.
