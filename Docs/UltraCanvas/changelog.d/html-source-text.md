- **HTMLReader: a line of text can be changed in the HTML source, and
  nothing else with it.** For editors of existing HTML files (UltraPress's
  new website editor).
  - `HTML::Node::sourceStart` / `sourceEnd`: the parser records where it
    read every text node and every start tag, as byte offsets into the text
    it was given.
  - `HTML::SourceText` (`HTMLReader/HTMLSourceText.h`): the nodes one line
    shows, mapped onto those bytes; `Text()` is the line as a text field
    shows it, `EditsFor(edited)` the fewest source ranges to rewrite -
    compared word by word, entities and markup kept, typed text escaped, a
    new line as the line's own `<br>`, `asciiOnly` for files that are not
    UTF-8. `ApplySourceEdits` and `EscapeSourceText` beside it.
  - `HTML::BuildResult::textRuns`: every label the element builder made from
    inline content, with the block it belongs to and the nodes it shows.
