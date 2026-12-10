- **iOS: UltraFiler runs as an iOS app.** On iOS `main()` is
  `ultracanvas_app_main`, which the framework calls once UIKit has launched,
  as in DemoApp; the window opens the app's container. The branches that
  took every Apple system for macOS are macOS only now: Open prompt and Share
  by e-mail say an iOS app cannot start another program instead of looking
  for Terminal.app, Mail.app and `/Applications`; an `.app` folder is never a
  bundle to launch or hide from the tree; no pre-1.72.4 settings folder is
  looked for; no RAM disc is offered.
