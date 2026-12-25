- **The path bars of the media viewer and the file dialogs have a right-click
  menu: *Open folder* and *Copy path*.** *Open folder* opens the folder under
  the pointer in the system's file manager; beside the nodes, both are for the
  folder on show. In the media viewer the file being viewed is selected there.
  - `BreadcrumbItem::contextMenuProvider` gives any breadcrumb item a
    right-click menu, `FolderBreadcrumbOptions::folderMenu` every node of a
    folder path, and `FolderPathMenu` is that menu ready made.
  - `FileAssociations::ShowInFileManager()` opens the folder of a file with the
    file selected: in Explorer, in Finder, and on Linux in UltraFiler or, over
    D-Bus, in the desktop's own file manager.
  - `FileAssociations::CanOpenFolders()` says whether the platform has a file
    manager to open a folder in.
- **On Linux a folder opens in the file manager.** `OpenWithDefaultApplication`
  went by the folder's name, so one called `Holiday.jpg` opened in the picture
  viewer. It takes the default set for folders, then an installed file manager,
  then UltraFiler beside the program, then `xdg-open`; not just any program
  that registers for folders. Where no program and no `xdg-open` is installed,
  opening says so instead of doing nothing.
