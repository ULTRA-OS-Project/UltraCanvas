- **A damaged Word file could fill the memory of the program that opened it.**
  An arc in a drawn shape (`a:arcTo`) is drawn as one curve for every quarter
  turn, and the file's angle had no limit: a .docx of 1 KB could ask for
  thousands of millions of curves, or for more than an `int` counts
  (undefined). An arc of more than two turns is now drawn once round plus what
  is left over: the same ellipse, ending at the same place, so what follows it
  stays where it was. One up to two turns is drawn as before. It is the fault
  the OpenDocument Drawing reader had.
