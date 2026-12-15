- **ChatCube for iPad and iPhone.** ChatCube now also builds as `ChatCube.app`,
  one bundle for iPad and iPhone, from the same code as the desktop. As on
  Android, the networks are linked into the app rather than loaded as modules
  (iOS loads no code at run time): ChatCube Direct, Matrix (without
  end-to-end encryption), Mastodon, Mattermost, Zulip, XMPP and IRC. Telegram
  and Signal are left out. On an iPad the chat list and the open chat sit side
  by side; on an iPhone held upright, or in a narrow Split View window, they
  take turns. iOS asks once before ChatCube connects straight to someone on
  the same network. The iOS build makes it for devices (unsigned, and signed
  `.ipa` files or a TestFlight upload when the repository has the signing
  secrets) and for the simulator, and starts it on an iPad simulator. It has
  not yet run on a real iPad. Building and installing it:
  `Apps/ChatCube/ios/README.md`.
  - The providers' registration (`linked/ChatCubeLinkedProviders.cpp`, until
    now `android/ChatCubeAndroidProviders.cpp`) is shared by Android and iOS.
    `-DCHATCUBE_LINK_PROVIDERS=ON` builds the same arrangement on the desktop.
