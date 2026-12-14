- **A Filer destroyed with its window while a copy, move or delete runs no
  longer crashes the program as it ends.** The widget's destructor stops a
  running operation and waits for it; ending it hid the busy pointer through
  the window, which a window releasing its elements has already half
  destroyed, and the process died in the cursor code. The destructor now
  forgets a window that is going (`UltraCanvasWindowBase::IsAlive`, new: whether
  a window's destruction has begun, told by the pointer alone), so the busy
  pointer, the compress dialog's key filter and the drag overlay are left
  alone, and it drops `onError` with `onBackgroundProgress`: the stopped
  operation's errors no longer reach a host that went before its windows.
  **FilerDeleteDialogTest** ends with a permanent delete of 3,000 files
  still running; the exit code is the check (it died with SIGSEGV after every
  check had passed). The same teardown with the progress window showing,
  a rename editor open or the compress options open ends cleanly too.
