- **A click on "Open with" opens the file in its default program again.** In the
  file display (UltraFiler) that entry has a list of programs and an action of
  its own. Pointing at it opens the list, which as the topmost popup got the
  click on the entry and dropped it, so nothing happened. A click on such a row
  now runs its action and closes the menu, in every menu and at any depth
  (`MenuItemData::Submenu` with an `onClick`).
