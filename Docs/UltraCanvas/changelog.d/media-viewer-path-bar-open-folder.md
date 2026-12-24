- **The media viewer's path bar has a right-click menu with *Open folder*.** It
  opens the folder under the pointer in the system's file manager; beside the
  nodes, the folder on show.
  - `BreadcrumbItem::contextMenuProvider` gives any breadcrumb item a
    right-click menu, and `FolderBreadcrumbOptions::folderMenu` every node of a
    folder path.
  - `FileAssociations::CanOpenFolders()` says whether the platform has a file
    manager to open a folder in.
- **On Linux a folder opens in the file manager.** `OpenWithDefaultApplication`
  went by the folder's name, so one called `Holiday.jpg` opened in the picture
  viewer. It takes the default set for folders, then an installed file manager,
  then `xdg-open`; not just any program that registers for folders.
  Where no program and no `xdg-open` is installed, opening says so instead of
  doing nothing.
