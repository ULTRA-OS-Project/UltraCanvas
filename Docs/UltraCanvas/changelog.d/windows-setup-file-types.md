- **Windows setup: our applications open the file types they are for.** The
  installers registered none, so a double-click on a Markdown file, in Explorer
  or UltraFiler, did not open UltraTexter. The suite's setup and an
  application's own now register each application for what its desktop entry
  names: it is in *Open with* and *Default apps*, and takes the double-click of
  the types nothing else opens. Markdown goes to UltraTexter also where another
  program only offers itself. A program the user chose, or one that is the
  default, keeps its types.
  - Uninstalling removes only these registrations. With the suite and an
    application's own setup both installed, they pass to the one that stays.
  - `scripts/windows_file_types.py` makes the list and holds the MSIX package's
    as well; building an installer now needs Python 3.
