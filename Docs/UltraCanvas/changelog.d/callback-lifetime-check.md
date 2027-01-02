- **A callback that can outlive its object is found before it crashes.**
  `scripts/check_callback_lifetime.py`, a step of the source checks, reports a
  lambda holding `this`, or a widget by raw pointer, that is handed to a
  dialog, a timer, `PostToUIThread`, a window or a list of listeners and
  neither asks whether the object is still there nor is taken off by the
  destructor. A new one fails the pull request. The 118 sites it found in the
  framework, DemoApp and twelve apps now ask, whether or not their object can
  go first today.
- **The screen area picker no longer crashes when it is closed by its owner
  with a key still on its way**, and the Script Editor and the spreadsheet's
  Chart properties may close before Open or the chart gallery is answered.
- **The Proxy page of a settings window no longer writes to a label that is
  gone.** Replaced while its dialog was open, the page was called by the
  dialog's OK. The settings are saved as before.
- **DemoApp: the QR code, ternary chart, performance matrix and multilingual
  editor pages no longer crash when another page is chosen while their Open or
  Save dialog is open.** The dialog's answer went to widgets of the page before.
