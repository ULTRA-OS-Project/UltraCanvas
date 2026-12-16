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
is not on the desktops: a draft, scheduled from a time, or ended. The day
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
