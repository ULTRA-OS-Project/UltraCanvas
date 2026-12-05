- **Bold off in a heading left the text bold.** A heading is bold whatever
  its runs say, so `UCRichDocumentEditor` read text that only the heading made
  bold as not bold (the Bold button showed off, and pressing it set the runs
  bold - no change), and bold off only cleared a run's own bold. The format
  state now reads a heading's text as bold unless it is set regular
  (`RichTextRun::notBold`), and bold off in a heading sets it regular; bold on
  makes it bold again and clearing the formatting gives it back to the
  heading. New: `UCRichDocumentEditor::CaretInBoldParagraph`.
