- **A form with a note of several lines is as tall as it needs to be.** A
  dialog asks a form for its height before it gives it its width, and the grid
  under the form (`display: grid` with `fr` columns) counted a wrapping text as
  one line then. The form came out too short, and its last field was cut off
  or lay under what follows. It counts the lines at the width it will have. The
  same holds for hints under a field, cards in equal columns and grids in HTML
  pages.
