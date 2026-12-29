- **QRreader, a new application** (`Apps/QRreader`, `BUILD_QRREADER`): reads
  the QR code in a picture that is opened, dropped or pasted, shows where its
  link goes and opens it. In the Linux, Windows and macOS packages; left out
  of a build without zbar.
- **`QRCodeUtils::ScanQRCodePicture`: a still picture read thoroughly.** The
  scans for camera frames look once, against one threshold for the whole
  picture, and missed codes at one pixel per module, light on dark, in a pale
  print or in uneven light. The new one enlarges a small picture, brings a
  large photo down (and tries again larger), reads it against its local
  brightness and then as light on dark; QR codes only, corners in the
  picture's own pixels. Takes a `UCImage`. `ScanQRCodeFile` and
  `ScanQRCodeImage` are unchanged.
- **`UltraCanvasZoomPanImage::GetShownImageRect`**: where the picture lies in
  the element at the current zoom, for marks a subclass draws over it.
- **A dashed border goes round its rounded corners.** The four sides were
  stroked one by one along their straight parts, so every rounded drop zone
  had gaps at its corners.
- **Linux: a drop that brings no file ends the drag for the window.** A
  picture dragged out of a web page is offered as its address: the window had
  its `DragEnter` and `DragOver` and then heard nothing, so a drop highlight
  stayed lit until the next drag. It gets a `DragLeave` now, on X11 and on
  Wayland.
- **QRreader is an Android and an iOS app as well** (`libQRreader.so`,
  `QRreader.app`; `BUILD_QRREADER`). `android-build.yml` and `ios-build.yml`
  build and package it and run it on an emulator and on a simulator, where it
  must read a poster. zbar is in both sysroots now, from the macOS overlay
  port, so the framework's QR code reader works on Android and iOS. The
  Android app is attached to each release (`QRreader-Android-arm64.apk`).
- **`UltraCanvasApplicationBase::SetOpenFilesHandler`**: the files another
  app opens with this one or shares with it (`UltraCanvasApplication.h`).
  Android's `ACTION_VIEW`, `ACTION_SEND` and `ACTION_SEND_MULTIPLE` and iOS's
  "Open in" arrive as paths of copies, at the start and while the application
  runs. An app names its file types in its manifest or `Info.plist`.
- **`OpenAppSettings`** (`UltraCanvasUtils.h`): the app's own page in a
  phone's settings, for a permission that was refused.
- **iOS: opening a picture offers the photo library.** A file dialog whose
  filters name JPEG asks *Photo library* or *Files*; the library is the
  system's picker, which needs no permission and gives HEIC photos as JPEG.
  Until now only the Files app could be reached, where a phone's photos are
  not.
- **Android: closing the camera no longer freezes the application.** It did
  whenever a preview frame was just being read, in every application with a
  camera (`VideoBackendAndroidCapture.cpp`).
- **iOS: the camera's picture is upright** however the phone is held, in the
  preview and in a recording.
- **`UltraCanvasVideoRecorderElement` as a viewfinder**:
  `VideoRecorderStyle::previewFit` (the camera filling the element) and
  `cornerRadius`; without a record button, elapsed time and camera list there
  is no bar. "Starting camera…" and "Camera off" are translated and centred.
- **The camera's light and zoom**: `UltraCanvasVideoRecorder::HasTorch`,
  `SetTorch`, `GetMaxZoom`, `SetZoom`, for the preview and a recording, on
  Android and iOS (the light also on a Mac whose camera has one).
  `UltraCanvasVideoRecorderElement` zooms with two fingers on the preview
  (`onZoomChanged`, `VideoRecorderStyle::pinchZoomLimit`), in every
  application with a camera. New icon `media/icons/flashlight.svg`.
- **`SetCameraBackend`** (`IVideoBackend.h`): a test gives the application a
  camera of its own.
- **`RequestCameraPermission` answers on the UI thread** on every platform; on
  macOS and iOS the callback ran on a thread of the system's.
