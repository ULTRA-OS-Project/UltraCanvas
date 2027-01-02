#### 2027-01-01 *0.1.4*
- **The corners are the framework's, and the person's choice.** Buttons, fields,
  lists and menus have the corners of every other application, 4, 8 and 3 px,
  and follow *Corners* (UOS-Settings > Appearance > Look): *Square*, *Soft* or
  *Round*.

#### 2027-01-01 *0.1.3*
- **Any picture, drawing or 3D model for a post.** *Add a picture...* offered PNG, JPEG and WebP only. It now offers everything FileLoader makes a picture of; what the portal does not take is sent as a PNG or JPEG made of it.

#### 2026-12-26 *0.1.2*
- **Help with signing in.** The sign-in window has a *Help with signing in*
  link that opens the guide's *Signing in* in the web browser: who may sign
  in, how an account at the UltraStore portal becomes an operator's, the
  second factor, and what each refusal means. The guide gained those steps
  and a table of the refusals.

#### 2026-12-26 *0.1.1*
- **No longer in the public downloads.** It is the team's own tool, but unlike
  the other admin tools it was built with the standard build and went out with
  the Windows package and the SDK. It is now in the `admin` group: the Build
  workflow builds and tests it on a pull request labelled `ci:admin`, and the
  Windows packager leaves it out whatever the build tree holds. The team
  builds it from the source.
- **Windows: no console window beside it.** A release build started as a
  console program, so a console window could open with it. `--help` and
  `--version` still print at a prompt.
- **A change of theme emptied the editor.** Choosing *Light* or *Dark*, or the
  desktop changing its look, put an empty new post in place of the open one,
  and what was typed and not saved was lost. The post now stays open with
  everything as it was typed, a time still being written too.

#### 2026-12-16 *0.1.0*
- **ULTRA OS News Admin: the team writes the news here.** A window of its
  own for the posts the desktop's *ULTRA OS News* widget, the store's news
  page and its Atom feed show. The posts in a list - every one, the drafts
  and the scheduled ones too - filtered by state (draft, scheduled, live,
  ended) and category and searched; the one chosen in an editor: title,
  address, category, summary, the post itself, a *Read more* link, pinned,
  when it is published and when it leaves the lists, in the person's own
  time. *New post*, *Save*, *Save and publish now*, *Withdraw*, *Delete*
  and *Open on the web*.
- **A preview beside the editor**, drawn again with every key: the post as
  the desktop's *ULTRA OS News* widget draws it and as the news page shows
  it, and whether it is a draft, scheduled or ended. *Preview* hides it.
- **Pictures.** A saved post takes PNG, JPEG and WebP pictures, each with
  a caption: one is its *Cover* (on top of its page, in the feeds, beside
  a pinned post in the widget - the first one added by itself), any stands
  in the text where *Put in the text* puts its line,
  `![caption](picture:12)`. The editor and the preview show them.
- **Signed in with the operator's account at the UltraStore portal**, as
  UltraFeedback Admin is: the same session (`POST /v1/operators/signin`,
  with the second factor where the account has one), kept in the
  application's data folder for the user alone. An administrator and a
  reviewer write; support and an auditor read.
- **Its icon: UOS in large letters over a smaller NEWS on a band.**
