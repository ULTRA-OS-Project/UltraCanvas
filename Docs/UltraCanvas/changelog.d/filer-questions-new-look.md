- **Every Filer file question in the delete question's look.** The paste and
  delete problems (could not be copied / moved / deleted, write-protected, in
  use, administrator permission, Trash), the name-taken questions of a paste
  and a rename, the extract folder-taken question, Run or open, the refusal to
  delete the program's own folder and the summary at the end now open with the
  entry's icon beside the question and the places as breadcrumbs
  (`BuildOperationHead`, new, private), the failure's reason - and who holds
  a file in use - in a strip of figures (`BuildOperationFigures`, new; the
  delete question's strip is built by it too), and their notes in the tinted
  box: the accent's for advice, the danger colour's for what cannot be undone.
  The summary takes its places as breadcrumbs (`OperationPlace`) instead of a
  Markdown line.
- **What German cut off in them fits.** The *Apply to all …* checkbox has a
  row of its own above the buttons: beside three or four of them its label was
  cut short and the last button pushed out of the window (*Stopp*, *Trotzdem
  löschen*). A note is as tall as it wraps to - measured with the display's
  render context, up to six lines - where a plain one had two lines of room.
  The list's label column (*Vorhanden*) and note column (*gleiches Datum*) are
  as wide as their texts, within the list, and a list of folders alone leaves
  the empty Size column out, short names leaving their spare room to the
  note. A question of two lines is measured in its bold font, where an
  estimate by characters cut the German *wird von einem anderen Programm
  verwendet* off at the top and bottom. In the compress and extract options
  the drag hint wraps onto a second line and each button is as wide as its
  label (*Komprimieren* ran past its 104 px).
- **The copy / move question's rows have their icons and dates**, read from
  disk as the delete question's are; they were grey and undated. The compress
  and extract options show the destination as breadcrumbs.
  **FilerDeleteDialogTest** checks a paste whose names are taken (the head,
  the breadcrumbs, the note box, the checkbox on its own row) and Run or open.
- **The old extract dialog's two texts leave the catalogues.** *Folder
  Already Exists* and *Choose where to extract "{0}":* were used only by the
  dialog the folder-taken question replaced; they are removed from
  `Standard.json` in English and the 29 translations.
