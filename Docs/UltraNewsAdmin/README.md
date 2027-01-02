# ULTRA OS News Admin

## Overview

ULTRA OS News Admin is where the ULTRA OS team writes **ULTRA OS News** -
the project's own announcements: a release, an update, a security notice,
an event, something from the community. What is published here is shown by
the desktop's *ULTRA OS News* widget (UltraDesktop's widget board), on the
store's news page (`https://store.ultraos.eu/news/`) and in its Atom feed.
It ships as `Apps/UltraNewsAdmin`, a window built from UltraCanvas
elements, on `UltraNewsAdminCore` (`NewsAdminClient`, `NewsAdminSettings`
in `Apps/UltraNewsAdmin/core/NewsAdminClient.h`). It is an internal tool
of the team's.

- Version: its own, from the first line of
  [`Docs/UltraNewsAdmin/CHANGELOG.md`](CHANGELOG.md). `--version` prints it.
- Service: the UltraStore portal
  ([`Server/UltraStorePortal`](../../Server/UltraStorePortal/README.md),
  *ULTRA OS News*), the `/v1/admin` calls under its `/news/`. The posts are
  rows of the portal's database. `--service URL` or `ULTRANEWS_ADMIN_URL`
  names another; the default is `https://store.ultraos.eu/news`.
- Files: `settings.json` in the application's data folder (`UltraNewsAdmin`
  under the platform's application data root), written for the user alone:
  the two service addresses, the session and the email last signed in with.

## Signing in

With an **operator's account at the UltraStore portal** - the account made
an operator there with a role (the portal's README, *The operator's
staff*), the same one UltraFeedback Admin signs in with. The window sends
the email and the password, and the code of the authenticator app when the
account has two-factor sign-in, to the portal (`POST /v1/operators/signin`;
`--signin-service URL` or `ULTRANEWS_ADMIN_SIGNIN_URL` names the portal's
root, the default is `https://store.ultraos.eu`) and keeps the session it
gets. The session lasts some hours; when it is over, the window asks for
the sign-in again. *Sign out* ends it at the portal too.

What the role may do there is what it may do here: an **administrator** and
a **reviewer** write the news (the portal's permission `news.post`);
**support** and an **auditor** read the posts, and the editor's fields and
buttons stay closed to them.

*Help with signing in*, at the foot of the sign-in window, opens this
section in the web browser.

**Becoming an operator.** Once per person, at the portal:

1. The person registers an ordinary account at `https://store.ultraos.eu`
   and confirms its email address.
2. An operator who is a superuser opens the portal's admin site
   (`/admin/`, *Users*, the account, *Permissions*), ticks *Operator* and
   chooses the role - **admin** or **reviewer** to write the news. The very
   first operator is made on the server with `ultrastore-portal
   createsuperuser`.
3. The person should turn on two-factor sign-in
   (`/account/two-factor/`, any authenticator app such as
   UltraAuthenticator); the window then asks for its six digits, or one of
   the recovery codes, in *Code*.

**When the sign-in is refused:**

| The window says | Because |
|---|---|
| the email or the password is wrong | they are - or the address is not confirmed yet, or the account is closed |
| the account is not an operator's | *Operator* is not ticked on it in `/admin/` |
| the account has two-factor sign-in | *Code* was empty or the code wrong: enter the authenticator's current six digits |
| too many tries | ten failed tries in a quarter of an hour: wait a little |
| the service cannot be reached | *News service* or *Sign-in service* names the wrong address, or the machine is offline |

A script can skip the window: `ULTRANEWS_ADMIN_TOKEN` gives an operator's
session (the `token` of `POST /v1/operators/signin`) to use.

## Writing a post

- **New post** opens an empty editor. **Title** is what the widget shows
  in bold, **Summary** - one or two sentences - what it shows under it on
  the news page. **The post** is the whole text, plain, an empty line
  starting a paragraph.
- **Address** is the post's place on the web, `/news/<address>/`, made
  from the title when it is left empty; once the post is published it is
  kept, because the desktops and the feed readers link to it.
- **Category**: Announcement, Release, Update, Security, Event or
  Community. The widget colours a security notice red, a release green, an
  update blue and an event purple.
- **Read more at**: where a click on the post leads instead of its own
  page - the release notes, an event's site.
- **Pinned**: the post comes first in every list while it is live.
- **Published from**: empty is a draft. A time - `YYYY-MM-DD HH:MM`, in the
  computer's own time - publishes it then; a time to come schedules it, and
  it appears by itself when the time is there.
- **Off the lists from**: a post that is over (a maintenance window, an
  event) leaves the widget and the lists then; its page stays.

**Pictures.** Once a post is saved it takes pictures: **Add a picture...**
chooses any picture, drawing or 3D model - a PNG, JPEG or WebP file is sent as
it is, anything else as a PNG or JPEG made of it, at most 1920 pixels on its
longer side - which the portal converts (a WebP master
and smaller WebP / AVIF files - the file itself is never published). Each
picture has a row: a small view of it, its **caption** - read out in place
of the picture and shown under it in the text; it is kept when the field
is left or Enter is pressed - and three buttons:

- **Cover** makes it the post's cover, on top of the post's page, in the
  news service and the feed, and small beside the title of a pinned post
  in the desktop's widget. The first picture added becomes the cover by
  itself; the cover's own button takes it away again.
- **Put in the text** puts its line where the cursor is in **The post**,
  on a line of its own: `![The new desktop](picture:12)`. The page draws the
  picture there, as wide as the text, with the caption under it.
- **Remove** removes it after a question; a line that names it then draws
  nothing, and a cover removed leaves the post without one.

These take effect at once; the text with a picture's line in it is saved
with **Save**.

**Save** keeps the post as the fields say. **Save and publish now**
publishes a draft or a scheduled post at once. **Withdraw** makes a
published post a draft again: it leaves the widget, the lists and its page.
**Delete** removes it after a question. **Open on the web** shows a
published post's page in the browser. Every change is written to the
portal's audit log under the operator's name.

**The preview** beside the editor shows the post while it is written,
drawn again with every key: **On the desktop** as the *ULTRA OS News*
widget draws it - the category and the day in the category's colour, the
title as the link a click follows (pointing at it shows the summary) - and
**On the news page** as the page shows it, with the summary, the
paragraphs, the *Read more* link and the author. A line above says when it
is not on the desktops: a draft, scheduled from a time, or ended. The
pictures show in it as they will: the cover small beside a pinned post's
title in the widget and on top of the page, the pictures of the text where
their lines are (a line naming a picture the post does not have says so). The day
is the one it is published, today for a draft. **Preview** in the top bar
hides it and gives the editor the room, and shows it again.

The list on the left shows every post, the newest first, with its state -
*Draft*, *Scheduled*, *Live*, *Ended* - and *Pinned*; it is filtered by
state and category, and the search box finds words in the titles,
summaries and texts. A desktop reads the news again every half hour or so,
and the news service answers it within five minutes of a change.

## Building

`BUILD_ULTRANEWSADMIN` (on by default) builds it wherever UltraFeedback is
built (`BUILD_ULTRAFEEDBACK`, `BUILD_ULTRAACCOUNT`): it signs in through
UltraFeedback's core and uses its element helpers. The test
`UltraNewsAdminClientTest` checks the client against answers of the
service, without a network.

It is one of the team's admin tools (the `admin` group of
`.github/ci-apps.json`), so it is in no public package and not in the SDK.
The Build workflow builds and tests it on a pull request labelled
`ci:admin`; to run it, build it from the source.
