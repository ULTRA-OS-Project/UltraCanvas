- **A regular word in a heading survives DOCX and ODT.** The writers put a
  `RichTextRun::notBold` run in a heading as bold off (`<w:b w:val="0"/>`,
  `fo:font-weight="normal"`), and the readers read bold off in a heading back
  as `notBold`; before, it was written as plain text and came back bold.
