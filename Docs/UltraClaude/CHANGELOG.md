#### 2027-01-01 *0.4.6*
- **The corners are the framework's, and the person's choice.** Buttons, fields,
  lists and menus have the corners of every other application, 4, 8 and 3 px,
  and follow *Corners* (UOS-Settings > Appearance > Look): *Square*, *Soft* or
  *Round*.

#### 2026-12-13 *0.4.5*
- **A dark look.** Under a dark desktop, or with Theme set to Dark,
  UltraClaude kept its pale page, sidebar and status texts next to dark
  fields, with the chat titles dark on the dark list. The sign-in page, the
  chat list (titles and the line-count badges), the toolbar, the rules
  between the panels and the status lines now take the theme's colours
  under a dark look, and the whole window changes at once when the look
  does - the fields keep their text size through the change. The terracotta
  of the logo stays the colour of Log in, New chat, Send and the pending
  badge under both looks. The light look is unchanged.

#### 2026-12-12 *0.4.4*
- **A theme of its own: System, Light or Dark.** A Theme button in the toolbar opens the choice. System follows the desktop, Light and Dark hold for UltraClaude alone whatever the desktop shows; the choice applies at once and is kept for the next start (the framework's `SetAppLook`, kept in `Appearance.<App>.conf`).

#### 2026-11-11 *0.4.3*
- **The `claude` CLI connects through the proxy every ULTRA OS application
  shares.** It makes its own connections, so the proxy settings reached it
  only if its environment happened to name the same proxy. Now each run is
  started with them written in: an HTTP proxy chosen in the Proxy settings
  dialog as `HTTPS_PROXY` / `HTTP_PROXY` with its sign-in and `NO_PROXY` with
  the exceptions; *No proxy* removes the proxy variables; the system's
  setting leaves an environment that names a proxy alone and otherwise
  writes in what Windows' or macOS' settings (or a PAC script) give for the
  API's address. The programs Claude's tools run (git, curl) follow the same
  variables. A SOCKS proxy is given to those as `ALL_PROXY`; the CLI itself
  takes only an HTTP proxy, so its own connections then go directly.
  Test: `UltraClaudeProxyEnvironmentTest`.

#### 2026-10-15 *0.4.2*
- **No console window on Windows when it is started from the Start menu or
  Explorer.** `UltraClaude.exe` is a GUI program now. Beside it,
  `UltraClaude.com` is its console companion, which a prompt runs for the
  bare name: `UltraClaude --print` starts the `.exe`, waits for it and
  returns its exit code, as before. Typed as `UltraClaude.exe`, the prompt
  no longer waits (framework changelog: `windows-console-companions`).

#### 2026-10-12 *0.4.1*
- **One UltraClaude at a time.** Starting UltraClaude while it is already
  running brings the open window forward (restored if minimised; an open
  dialog comes forward with it) instead of opening a second copy. Two starts
  at the same moment cannot both stay, and a copy that does not answer is
  reported with *"UltraClaude is already running"*. Command-line modes
  (`--print`, `--list-chats`, `--count-lines`, `--help`, `--version`) are
  unaffected. Framework: `UltraCanvasSingleInstance` (framework changelog:
  `instance-lock`).

#### 2026-10-09 *0.4.0*
- **Each chat shows the lines not yet PRed.** A badge on the right of every
  row in the chat list counts the lines the chat's folder holds that its
  repository's default branch does not - committed, uncommitted and
  untracked, the number this repository's closing line uses
  (`git fetch`, `git diff --numstat` against the merge base with
  `origin/main` - or whatever `origin/HEAD` names - plus the lines of the
  untracked files). In the accent colour while there is work not in the
  default branch, grey `0` once everything is in; no badge for a folder that
  is no git repository, `…` while counting, `?` when git could not answer.
  The row's tooltip says what the number means and against which branch.
  - Folders are counted on one background thread when the list loads, when
    a chat is opened and after every turn; chats in one folder share the
    count. Git runs with its prompts off and network timeouts, so a remote
    that wants a password or does not answer costs seconds, never a hang,
    and the count then uses the default branch as last fetched. Closing the
    window does not wait for a running fetch.
  - `engine/RepoStatus` measures, `ui/ChatListView` is the list's model and
    delegate. `--count-lines [<folder>]` prints the badge's number.

#### 2026-10-08 *0.3.0*
- **A list of chats.** A sidebar on the left of the chat view lists every
  chat UltraClaude remembers, newest first, with *New chat* above it (moved
  from the toolbar) and *Delete chat* below. The first prompt of a new chat
  adds it, titled by that prompt's first line; every finished turn saves the
  transcript and moves the chat to the top. Picking a chat shows its
  transcript again and resumes its Claude Code session (`--resume`) in its own
  folder, with its model and permission mode; the session id follows whatever
  the CLI reports, so a resume that comes back under a new id is followed too.
  A chat's folder is locked once the chat exists, because the CLI keeps its
  sessions per folder. Switching waits until Claude has finished answering.
  - The list is kept in `chats.json` and each transcript in
    `transcripts/<chat>.md`, in the UltraCanvas settings folder under
    `UltraClaude` (`engine/ChatStore`). Both are written to a temporary file
    and renamed into place, and only ids UltraClaude made name a file.
  - `--list-chats` prints the list from the command line.

#### 2026-10-04 *0.2.0*
- **The message box takes several lines.** It is an `UltraCanvasTextArea`
  now: Enter sends, Shift+Enter starts a new line, and a long message wraps
  instead of scrolling sideways. The keys come through the text area's new
  `onBeforeKeyDown` hook (framework, `changelog.d/textarea-before-keydown.md`).
- **Login code box on the sign-in page.** While `claude auth login` waits,
  the page shows *Open sign-in page* - the URL the CLI printed, for when no
  browser opened - and a *Login code* field with Submit: when Anthropic's page
  ends on a code to paste back, it goes to the CLI through its standard input,
  which `ClaudeCliProcess` can now keep open (`InputMode::KeepOpen`,
  `WriteInput`, `CloseInput`). The code is trimmed of the spaces and line
  break it was copied with. A wrong code shows the CLI's answer ("Login
  failed: ...") and Log in can be chosen again. The long sign-in URL no longer
  replaces the status line.
- **Links in the sign-in messages open the browser.** claude.ai (after
  Create account) and claude.com/claude-code (when Claude Code is not
  installed) are underlined in the accent colour and open in the browser on a
  click, with the address as a tooltip - through `UltraCanvasLabel`'s text
  links. The not-found message no longer ends in a doubled ".).".
- The hidden code field no longer leaves its caret blinking on the page
  (framework fixes, `changelog.d/caret-left-by-hidden-input.md` and
  `changelog.d/hidden-container-keeps-focus.md`).

#### 2026-10-02 *0.1.0*
- **UltraClaude, a desktop chat window for Claude on a Claude subscription.**
  `Apps/UltraClaude` does not call Anthropic's API and holds no API key: it
  starts the official Claude Code CLI (`claude -p --input-format stream-json
  --output-format stream-json --verbose --include-partial-messages`) as a
  child process for every prompt, writes the prompt to its standard input and
  reads its output line by line, so usage runs on the Pro or Max subscription
  the CLI is signed in with. The session id the CLI reports is passed back
  with `--resume`, so a chat keeps its context.
  - **Sign-in page.** The app opens on a page laid out like UltraMail's start
    page: the logo, *Log in* and *Create account*. Log in runs
    `claude auth login --claudeai [--email <address>]`, which opens
    Anthropic's sign-in page in the browser; the email field only pre-fills
    that page, and UltraClaude never asks for or sees a password or token.
    Create account opens claude.ai. When the CLI is already signed in
    (`claude auth status`), the page says so and Log in becomes Continue.
  - **Chat view.** Model (Default / Opus / Sonnet / Haiku), Permissions (Ask,
    Accept edits, Plan only, Allow everything - the CLI's
    `--permission-mode`), the folder Claude works in, New chat and Log out
    (`claude auth logout`). The reply streams into a read-only markdown
    transcript; tool calls appear as one-line quotes, failed tool results and
    refused tool calls are reported, and the status line shows the time, the
    steps and the API-equivalent cost the subscription covers. Send turns
    into Stop while Claude answers, and Stop ends the CLI and the processes it
    started.
  - **`--print "<prompt>"`** runs the same engine without a window and writes
    the streamed reply to standard output (`--model`, `--cwd`,
    `--permission-mode`, `--claude <path>`).
