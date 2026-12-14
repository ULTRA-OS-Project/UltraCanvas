- **The Filer's delete question is drawn in the progress window's look.**
  The question no longer reads as a page of Markdown - a plain line, a
  folder path in red monospace, a bold *Size:* line and a grey note. It
  is the entry's own icon beside the question in bold, the folder the
  entries are in as breadcrumbs under it, and a strip of figures on the
  theme's well as the progress window has: *Type* / *Size* / *Modified* for
  a file, *Size* / *Files* / *Folders* for what goes with a folder (from the
  background walk, filled in as it lands), *Items* in front for several.
  The note on what can be undone sits in a tinted box with a glyph: the
  accent's beside a trash, the danger colour's when only *Delete
  permanently* is offered. The answers, the list and what each button does
  are unchanged, and the dialog keeps the question and its facts as its
  message and details. `OperationDialogSpec::noteTone`
  (`OperationNoteTone::Plain` / `Info` / `Caution`) gives any operation
  dialog the tinted note. One folder asked about alone is called one:
  `Delete folder "X"?` (new in the standard set, drafted in every
  language) - a file, a link to a folder and several entries keep
  `Delete "X"?` / `Delete 4 items?`. The other texts come from the
  standard set already. **FilerDeleteDialogTest** opens the question on
  a virtual display: its elements, the walk's figures filling in, Cancel
  keeping and *Delete permanently* deleting.
