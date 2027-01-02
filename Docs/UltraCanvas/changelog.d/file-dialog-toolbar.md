- **The file dialog has the buttons of UltraFiler's navigation row.** Before
  Up it has Back and Forward, which step through the folders shown, a clock
  (History) and a heart (Favorites): the files and folders used lately and the
  ones pinned in UltraFiler, in the listing's place, to open from there. Save
  and Select Folder list the folders alone.
- **The file dialog's Computer button opens the Computer page**, as UltraFiler
  has it - the home and cloud-storage folders, and a card for every drive with
  its used and free space - where it dropped down a list of drives. The
  breadcrumb's Computer and Up from a drive's root lead there too.
- **The file dialog's Home shows the home folder as UltraFiler does**: the main
  folders alone where UltraFiler is set to that (the default on Windows), their
  own pictures, and a line that says how many items are left out.
- **The file dialog has a Sort button**: name, size, type, date modified or date
  created, ascending or descending. The order is remembered for the next dialog.
- **The file dialog opens at 800 × 600** (was 900 × 560), and its folder tree is
  220 pixels wide (was 260). A size the user gave it is kept; the former
  default, which every close had written to the settings, is not taken for one.
- New elements `UltraCanvasComputerPage` and `UltraCanvasDriveCard`
  ([doc](UltraCanvasComputerPage.md)), and the headers UltraFiler and the dialog
  share: `UltraCanvasFilerHistory.h`, `UltraCanvasFilerHome.h`,
  `UltraCanvasVolumeSpace.h`, and `ReadFilerPins` in `UltraCanvasFilerPins.h`.
- A segmented control that is disabled is drawn greyed out; it looked usable.
- A file list kept in the order it was handed over (UltraFiler's History) shows
  no sort arrow in its Details header: the column is not what it is ordered by.
