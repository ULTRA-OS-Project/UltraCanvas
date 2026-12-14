- **Closing UltraFiler while a copy, move or delete is still running no longer
  crashes it on the way out.** The operation is stopped as its Cancel would
  stop it, and the program ends normally.
