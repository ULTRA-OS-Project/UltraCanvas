- **iOS: App Store Connect refused the ChatCube upload.** The app was built
  as `<prefix>.ChatCube` (`eu.ultraos.ChatCube` in CI), while its App ID and
  App Store Connect record are `eu.ultraos.chatcube`; App Store Connect
  compares the `.ipa`'s `CFBundleIdentifier` with its record in case too and
  refused it ("The bundle identifier cannot be changed from the current
  value"), whatever `altool --bundle-id` said. The identifier is now
  `<prefix>.chatcube`, lower case like the Android package
  (`org.ultraos.chatcube`); the simulator runs in `ios-build.yml` launch it
  by that name. A development build installed before sits beside the new one.
