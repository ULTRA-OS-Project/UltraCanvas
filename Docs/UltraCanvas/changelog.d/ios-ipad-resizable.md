- **iOS: an app on an iPad is resizable, and no longer declares
  `UIRequiresFullScreen`.** iPadOS 26 deprecates the key and will ignore it
  ([TN3192](https://developer.apple.com/documentation/technotes/tn3192-migrating-your-app-from-the-deprecated-uirequiresfullscreen-key)),
  and App Store Connect warns about it. `OS/iOS/packaging/Info.plist.in`
  drops it, so Split View, Slide Over, Stage Manager and iPadOS 26's windows
  resize the app; the backend already follows any size (`HandleViewResized`
  reaches every window), and every iPad orientation was already listed. The
  scene's smallest size is the smallest iPhone's, 320 x 480 points, which
  every application is laid out for (`OS/iOS/UltraCanvasiOSMain.mm`).
