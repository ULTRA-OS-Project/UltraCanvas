# UltraVerify

## Overview

UltraVerify proves once who somebody is, how old they are, or for which
organisation they may act, so that a service which needs to know asks here and
not for a document. The application is the person's side of it: it ships as
`Apps/UltraVerify`, built from UltraCanvas elements, and does what the pages
under `/verify/` of the store portal do in the browser. Either can be used, on
the same account.

- Version: its own, from the first line of
  [`Docs/UltraVerify/CHANGELOG.md`](CHANGELOG.md). `--version` prints it.
- Service: the UltraStore portal
  ([`Server/UltraStorePortal`](../../Server/UltraStorePortal/README.md),
  *UltraVerify*), under `/v1/verify/`. The default is
  `https://store.ultraos.eu`; `--service URL` or `ULTRAVERIFY_SERVICE` names
  another one, `--account URL` another account service (an `http://` address
  only on `127.0.0.1` / `localhost`, for development).
- Files: `keys.json` in the application's data folder - the service's public
  keys, for checking a code without a network. The session is UltraAccount's
  `session.json` ([`Docs/UltraAccount/README.md`](../UltraAccount/README.md)).
  What the service answers is not kept, and neither is a picture of a document.
- One window for a person: a second start brings the first one forward.

The service has to be switched on (`ULTRASTORE_PORTAL_VERIFY=1`). Where it is
not, the window says that there is no UltraVerify at the moment. The design and
what is still to come:
[`Docs/Research/UltraVerifyDesignProposal.md`](../Research/UltraVerifyDesignProposal.md).

## Signing in

With the UltraAccount, in the browser: the window has no password field. The
session is the machine's, so whoever is signed in in another ULTRA OS
application is signed in here. UltraVerify asks for a permission of its own
(the scope `verify`); a session from before it was asked for does not carry it,
and the window asks to sign in once more. *Check* needs no account.

## The pages

- **My proofs** - the identity, the age and the telephone number, each with how
  it was proven and until when. *Show it to somebody* makes a QR code out of
  one statement - 18 or older, their identity was checked, whom they may act
  for - with the first name and an initial, good for five minutes; the page
  counts them down. Below it: the mark *Identity checked* beside the name under
  reviews, which an adult may switch on; the checks that are open or were
  decided; and every service that was told something, with what and when.
  *No more* ends it: the service asks again before it learns anything.
- **Check** - reads the code somebody shows, with the camera, from a picture or
  from the address a telephone's camera read. The answer is *Good* with the
  statement, the name and how it was checked, or why it is not: run out,
  changed, signed by nobody we know, from the future (a clock is wrong). It is
  decided on the device; nothing of the code is kept or sent. The name is there
  to be asked for - a code can be shown on somebody else's telephone.
- **Organisation** - a company, an association, a school, a university or an
  authority the person acts for: whether it is confirmed and until when, its
  public page, who acts for it, whom it asked to, and the line or the file that
  proves its website. Whoever has asked to have one confirmed enters the code
  from the letter here.
- **Get verified** - the identity, in a video call with our staff or with a
  picture of the document; the telephone number with a code by text; an
  organisation with what its register says. A check that is open shows where it
  stands, what it waits for, the questions and the replies.

## The picture of a document

It is prepared on the device before anything is sent (`core/DocumentPicture.h`):

1. It is drawn anew, at most 2400 pixels long. What a camera writes beside a
   picture - the place, the device, the time - stays behind.
2. *Copy for UltraVerify* and the date go across it, so that it is of no use
   anywhere else.
3. What nobody is to see is covered with black boxes: dragged with the mouse
   or a finger, or with the keyboard (Enter puts one in the middle, the arrow
   keys move it, with Shift they change its size, Delete takes it away). A box
   is part of the picture that is sent, not a layer over it. It is sent only
   with a box on it, or when the person has said of this picture that no number
   is to be seen. Whether the box is over the number nobody checks here: the
   verifier sees it, and the picture is deleted with the decision.

The picture is held in memory only, and the file dialog's small previews are
not kept on the disk in this application. The service makes the picture anew
once more and deletes it with the decision.

## In the code

| | |
|---|---|
| `core/VerifyClient.h` | the service: one call for each address, `Result<T>` back. No window, no thread |
| `core/ShownCode.h` | the check of a code: Ed25519 over the code as it was shown, the five minutes, the keys as this machine keeps them |
| `core/DocumentPicture.h` | the picture of a document: drawn anew, marked, covered, written as JPEG |
| `ui/VerifyUi.h` | how statements, states, days and verdicts are said |
| `ui/VerifyWindow.h` | the window: who is signed in, which page, the calls on worker threads |
| `ui/VerifyProofs.cpp`, `ui/VerifyCheck.cpp`, `ui/VerifyOrganisation.cpp`, `ui/VerifyGet.cpp` | the four pages |
| `ui/CoverPicture.h` | the element the document is covered in |

The sign-in is `UltraAccountCore`, the tables and forms are those of
UltraAffiliates (`UltraAffiliatesCore`, `ui/AffiliateUi.h`), the signature is
checked with UltraCrypt. Without one of them CMake leaves the application out
(`-DBUILD_ULTRAVERIFY=OFF` does, too).

`Tests/UltraVerifyClientTests.cpp` runs the core against answers, a key and
codes of the real service, without a network; the service itself is tested in
`Server/UltraStorePortal/tests/test_verify.py` and `test_verify_people.py`. To
try the window against a service on the same machine:

```bash
cd Server/UltraStorePortal
ULTRASTORE_PORTAL_DEBUG=1 ULTRASTORE_PORTAL_VERIFY=1 python manage.py runserver 8000
```

```bash
UltraVerify --service http://127.0.0.1:8000 --account http://127.0.0.1:8000
```

## What it does not do yet

- No proof from an identity wallet or from the chip of a document.
- No page for parents: children and pupils are the next phase.
- No message when a check goes on, here; the service writes a mail.
