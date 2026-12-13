- **Very large models through colibri.** Settings > Services > Colibri shows
  what colibri's setup chose (the model, the backend, its folder) and its
  server's state - not running, loading the model, ready with the model it
  serves and its context - with Refresh, Start, Stop and *Open colibri's
  chat*. *Add chat endpoint* adds an endpoint the chat and translation
  dialogs offer (no URL, model or key to type), *Use by default* makes
  colibri the default for chat and translation, and *Start colibri when a
  chat needs it* lets a colibri endpoint start the server on its first
  request. The endpoint editor's *Fetch models* asks a colibri server which
  model it serves. `--settings colibri` opens the page at start.
  *Open colibri's chat* is offered only while colibri's own chat page
  answers: a colibri started with `coli serve` has none, and the page then
  names the `coli ui` command that adds it.
- **The chat and translation dialogs say what colibri is doing while they
  wait.** Instead of "Contacting..." for the whole wait, the status line
  says that colibri is
  starting, loading its model or working on the answer, with the time so
  far ("colibri is loading its model - 1:20 so far; the largest take
  minutes.").
