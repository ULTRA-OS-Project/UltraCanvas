- **CI: iOS is built only for a mobile app.** A push to `main` starts the iOS
  build when it changes an app made for iPhone or iPad (today ChatCube) or
  code only iOS apps are made of, no longer for every change to shared code,
  `CMakeLists.txt` or DemoApp. It takes two of the few Macs GitHub gives the
  project, and its waiting jobs held up the other builds. A pull request gets
  it with the label `ci:ios`, for the same changes or when somebody asks for
  an iOS build; it can still be started by hand on any branch.
