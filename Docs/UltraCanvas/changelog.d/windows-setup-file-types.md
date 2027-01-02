- **Windows setup: our applications open the file types they are for.** The
  installers registered none, so a double-click on a Markdown file, in Explorer
  or UltraFiler, did not open UltraTexter. The suite's setup and an
  application's own now register each application for what its desktop entry
  names: it takes the double-click of the types nothing else opens. Markdown
  goes to UltraTexter also where another program only offers itself; Explorer
  may then ask once. A program that is the default keeps its types, and Windows
  does not ask about them. So does one the user chose, with ours in *Open
  with*.
  - Uninstalling removes only these registrations. With the suite and an
    application's own setup both installed, they pass to the one that stays.
  - `FileAssociations` on Windows goes by the default a type names where the
    shell would ask, so UltraFiler and UltraMail open the file.
  - `scripts/windows_file_types.py` makes the list and holds the MSIX package's
    as well; building an installer now needs Python 3.
