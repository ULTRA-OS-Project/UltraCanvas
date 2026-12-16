- **ChatCube for iPad.** ChatCube now also builds as `ChatCube.app` for the
  iPad, from the same code as the desktop. It is for iPad only: there is no
  phone layout yet, so no iPhone is offered it. As on Android, the networks
  are linked into the app rather than loaded as modules (iOS loads no code at
  run time): ChatCube Direct, Matrix (without end-to-end encryption),
  Mastodon, Mattermost, Zulip, XMPP and IRC. Telegram and Signal are left out.
  The chat list and the open chat sit side by side, in landscape and portrait.
  iOS asks once before ChatCube connects straight to someone on the same
  network. The iOS build makes it for devices (unsigned, and signed `.ipa`
  files or a TestFlight upload when the repository has the signing secrets)
  and for the simulator, and starts it on an iPad simulator. It has not yet
  run on a real iPad. Building and installing it:
  `Apps/ChatCube/ios/README.md`.
  - The providers' registration (`linked/ChatCubeLinkedProviders.cpp`, until
    now `android/ChatCubeAndroidProviders.cpp`) is shared by Android and the
    iPad. `-DCHATCUBE_LINK_PROVIDERS=ON` builds the same arrangement on the
    desktop.
