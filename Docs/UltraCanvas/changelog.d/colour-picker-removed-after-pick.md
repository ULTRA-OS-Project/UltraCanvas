- **A colour picker removed from a window that stays open is no longer called.**
  Once its pick button had been used, its event filter stayed on the window for
  good, and the window called it with the freed picker on every mouse and key
  event. The filter is on the window only while a pick runs now, and goes with
  the picker. A picker put back into a window, which took its filter for
  installed still, picks again.
- **A window's event filter may install and uninstall filters, itself included,
  while it runs.** That destroyed the filter being run and moved the list under
  the loop. One taken off is not called any more; one added has the next event.
