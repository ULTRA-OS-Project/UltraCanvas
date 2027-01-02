# QRreader

QRreader reads the QR code in a picture and opens the link in it: a poster
you photographed, a screenshot, a code somebody sent you in a mail. On a
phone it reads the code through the camera, too. It shows you where the link
goes first.

## Contents

- [Using it](#using-it)
- [On a phone](#on-a-phone)
- [Installing it on an Android phone](#installing-it-on-an-android-phone)
- [What is shown about a code](#what-is-shown-about-a-code)
- [What can be opened](#what-can-be-opened)
- [Pictures it can read](#pictures-it-can-read)
- [Keys](#keys)
- [Command line](#command-line)
- [Building](#building)

## Using it

The start page is the place to drop a picture, with a QR code in a scanner's
frame on it. There are several ways to give it one:

| Way | How |
|---|---|
| Drag | drop a picture file anywhere on the window - on the start page or while another picture is shown |
| *Open picture* | choose a file; every picture type this build reads is offered |
| On a Mac | open the picture with QRreader in Finder, or drop it on its icon in the Dock |
| *Paste* | a picture you copied - *Copy image* in a browser, a screenshot - or a picture file you copied in the file manager |

The picture is then shown with an outline around each code found in it, and
beside it a card for each code. *Open link* opens the link in your browser;
*Copy* puts what the code says on the clipboard. The picture can be zoomed
with the wheel and moved by dragging; a double-click shows all of it again.
*Back* returns to the start page.

A picture dragged straight out of a web page is offered to other programs as
its address, not as a file, and cannot be read from there: copy the picture in
the browser and paste it.

Of several files dropped together, the first one that is a picture is shown.

The pictures are read on this computer and sent nowhere.

## On a phone

QRreader for Android and iOS opens with the same QR code in its frame, and
the buttons a phone needs:

| Way | How |
|---|---|
| *Scan with the camera* - or tap the QR code | hold the camera over the code. The frame in which it is found becomes the picture, and the camera is off again |
| *Open picture* | a photo or a screenshot. On an iPhone it asks where from: the photo library, or Files |
| *Paste* | a picture you copied |
| From another app | on Android *Share* or *Open with* in the gallery, on an iPhone *Open in* from Files or Mail |

Under the camera's picture are, where the phone's camera has them:

- **the zoom**, *1×*, *2×* and *4×*, for a code far away or a very small one.
  Two fingers moved apart on the picture zoom to anywhere between, up to 8×;
- **the light**, a flashlight button, for a code in the dark. It goes out when
  the code is found or the page is left.

The picture and its cards stand one below the other, and side by side when
the phone is held sideways. *Scan code* on that page opens the camera for the
next code; Android's back key, like the arrow at the top, goes to the start
page.

The phone asks whether QRreader may use the camera when you first scan. If
you said no, QRreader says so and *Open settings* takes you to where it can
be allowed; pictures can be opened without it.

The camera's picture is looked at on the phone and not kept. The Android app
has no permission to use the network at all: the link is opened by your
browser.

## Installing it on an Android phone

For a phone with Android 9 or later, 64-bit ARM (nearly every phone):

1. On the phone, open
   [the newest release's QRreader](https://github.com/ULTRA-OS-Project/UltraCanvas/releases/latest/download/QRreader-Android-arm64.apk).
   A release gets it about twenty minutes after it appears; until then the
   link finds nothing, and the
   [list of releases](https://github.com/ULTRA-OS-Project/UltraCanvas/releases)
   has the one before.
2. Open the downloaded file. The first time, Android asks to allow the
   browser to install apps.

A newer one installs over it.

## What is shown about a code

A QR code is a link nobody can read, so a forged one looks like any other.
QRreader opens nothing by itself, and shows on top of the card, in bold, the
site a link really goes to - which is not always the one it seems to:

| The code says | Shown on top |
|---|---|
| `https://www.example.com/menu?table=5` | **www.example.com** |
| `https://my-bank.example@other.example/login` | **other.example** |

Under it stands everything the code says, to read and to select. When a
picture has several codes, the outlines and the cards are numbered alike,
from the top down and from left to right; the same code twice in a picture is
one card.

## What can be opened

| Content | Opens |
|---|---|
| a web address: `https://...`, `http://...`, `www....`, `example.com/menu`, or one inside a longer text (the site on a business card) | the browser |
| a mail address: `mailto:...`, `MATMSG:...`, or the bare address | a new mail - with the subject and text the code gives, but never with a file attached |
| a phone number: `tel:...`, `sms:...`, `smsto:...` | the program for calls or messages, if there is one |

Everything else - a Wi-Fi password, a serial number, a text - is shown and
can be copied, but not opened. So is an address of any other kind (`file:`,
`javascript:` ...), and one that holds the invisible marks which turn the
reading direction around to make an address look like another.

## Pictures it can read

A code is found in a photo taken at an angle, in uneven light or with a
shadow across it, in a pale print, light on dark, on a transparent
background, small in a large picture, and at one pixel per square. The code
must be whole, with some of the empty margin around it.

When none is found QRreader says so. A sharper picture, or one with less
around the code, usually helps.

## Keys

| Key | Does |
|---|---|
| Ctrl+O | open a picture |
| Ctrl+V, Shift+Insert | paste one |
| Return | open the link, when there is one code |
| Esc | back to the start page |

On macOS, Cmd instead of Ctrl.

## Command line

```
QRreader                 the window, on the start page
QRreader <picture>       the window, on that picture and its codes
QRreader --phone         the phone's pages, in a window of a phone's shape
QRreader --version
```

## Building

QRreader is built with the framework (`BUILD_QRREADER`, on by default). It
needs the QR code reader of the framework, so it is left out where zbar was
not found. What a code's content is and what of it can be opened is the
`QRreaderCore` library, tested headless by `Tests/QRreaderTests.cpp`
(`ctest -R QRreaderTests`); the reading itself is
`QRCodeUtils::ScanQRCodePicture`, tested by `Tests/QRCodeScanImageTests.cpp`.
Both forms of the window are driven by `Tests/QRreaderWindowTest.cpp`, which
needs a display (`ctest -R QRreaderWindowTest`; with
`QRREADER_TEST_SHOTS=<folder>` it leaves pictures of the pages).

The phone apps are built from the same sources:
`Apps/QRreader/android/README.md` and `Apps/QRreader/ios/README.md`.
