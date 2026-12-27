# QRreader for iPhone and iPad

The phone form of QRreader (`Docs/QRreader/README.md`, *On a phone*): the
desktop application's code, built as `QRreader.app`
(`../CMakeLists.txt`) on the framework's iOS backend, which supplies
`main()`, the window, touch and the camera (`UltraCanvas/OS/iOS/README.md`).
Building, signing and installing go as described there; the bundle identifier
is `<prefix>.QRreader`. CI builds it for devices and for the simulator
(`.github/workflows/ios-build.yml`), and has it read the poster of
`Tests/QRreader` on an iPhone simulator.

An iPad shows the same pages; where the window is wider than high, the picture
and its codes stand side by side.

## Where a picture comes from

| | |
|---|---|
| The camera | *Scan with the camera*. iOS asks the first time (`NSCameraUsageDescription`) |
| The photo library | *Open picture > Photo library*: the system's picker, which needs no permission and gives QRreader the chosen photo and no other. A HEIC photo arrives as JPEG |
| The Files app, Mail and others | *Open picture > Files*, or *Open in* / *Share > QRreader* there (`CFBundleDocumentTypes`: `public.image`) |
| The clipboard | *Paste* |

## Known gaps

- **The Photos app's share sheet does not offer QRreader.** Photos shares
  with apps that bring a share extension, a second program inside the app,
  which QRreader has not. *Open picture > Photo library* reaches the same
  photos.
- iOS's question for the camera gives its reason in English only
  (`NSCameraUsageDescription`; the other languages need `InfoPlist.strings`
  in the bundle).
- The camera has no light switch and no zoom yet.
- The camera is compiled but has not been seen working: a simulator has none,
  and CI has no iPhone.
