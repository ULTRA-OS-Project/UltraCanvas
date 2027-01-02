#### 2027-01-02 *0.1.6*
- **A lost connection is explained in the system's language** when a model
  server does not answer, no longer in the network library's English.

#### 2027-01-01 *0.1.5*
- **The corners are the framework's, and the person's choice.** Buttons, fields,
  lists and menus have the corners of every other application, 4, 8 and 3 px,
  and follow *Corners* (UOS-Settings > Appearance > Look): *Square*, *Soft* or
  *Round*.

#### 2026-12-12 *0.1.4*
- **A dark look.** Under a dark desktop, or with Connection > Display > Theme
  set to Dark, the server admin kept its white cards and black sidebar icons
  next to dark controls. Its pages, cards, tables, status line, buttons and
  the sidebar's line icons now take the theme's colours under a dark look,
  and the whole window changes at once when the look does. The light look is
  unchanged.

#### 2026-12-12 *0.1.3*
- **A theme of its own: System, Light or Dark.** Display > Theme on the Connection page. System follows the desktop, Light and Dark hold for UltraAI ServerAdmin alone whatever the desktop shows; the choice applies at once and is kept for the next start (the framework's `SetAppLook`, kept in `Appearance.<App>.conf`).

#### 2026-11-26 *0.1.2*
- **Every text in 29 languages.** The application had no translation, so
  it showed English whatever the language; its whole catalogue is now
  translated into all 29 (machine drafts, reviewed by -; Brazilian
  Portuguese uses the Portuguese).

#### 2026-11-12 *0.1.1*
- The Connection page shows the key the server signs its lists with, to
  give to users who want to check what their client pinned.
- Every text of the window goes through `Tr` (`media/locale/<lang>/UltraAIServerAdmin.json`).

#### 2026-11-06 *0.1.0*
- **UltraAI ServerAdmin, the super administrator's tool for an UltraAI model
  server** (`Server/UltraAIModelServer`): which AI models UltraAI clients may
  install from the server. A window and a command line
  (`ultraai-serveradmin <command>`) on one client of the server's admin API.
  - *Models*: every model with its state (draft, published, withdrawn); the
    form with everything the catalogue carries (service, engine, licence,
    memory and GPU memory needed, context window, tool calls, pictures,
    tags, engine arguments); its files, uploaded from this computer (hashed
    first, verified by the server, one it already has not sent again) or
    hosted elsewhere by address; what still stands in the way of
    publishing; Publish, Withdraw, Delete.
  - *Topics*: what each kind of work (chat, code, translation, summaries,
    pictures, search, or a topic of your own) is offered, best first, with
    its default.
  - *Engines* (the gallery's bundles, as JSON), *Uploads* (delete the ones
    no model uses), *Administrators* (editor and super accounts, a new token
    shown once) and the *Audit log*.
