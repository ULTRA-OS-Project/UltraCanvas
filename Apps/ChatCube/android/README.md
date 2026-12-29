# ChatCube for Android

**Status: built by CI (the `chatcube` job of
`.github/workflows/android-build.yml`) and run on an emulator (its
`emulator-chatcube` job), not yet on a phone.** The emulator run makes an ID
on a relay started on the runner, goes through the phone layout's pages
with the soft keyboard, taps a link in a message and double-taps a word
(*Tried on the emulator*, below); calls, pictures,
files and the other networks are designed, not observed.

ChatCube for Android is the desktop ChatCube's code, built as the shared
library `libChatCube.so` that the framework's activity loads
(`UltraCanvas/OS/Android/README.md`). Nothing in `ui/` is Android-only
except two small `#if defined(__ANDROID__)` arms (the permissions and the
back key).

## What is different from the desktop

| | Desktop | Android |
|---|---|---|
| Entry point | `main()` | `ultracanvas_app_main()`, called by `android_main()` |
| Networks | modules in `Plugins/UltraIM`, loaded on demand | linked into the library, registered at start (`../linked/ChatCubeLinkedProviders.cpp`, shared with iOS) |
| Telegram, Signal | yes | no: TDLib and signal-cli do not run there; their buttons are hidden |
| Matrix end-to-end encryption | yes, with cargo | no: vodozemac has no Android cross-build yet (`ULTRAIM_MATRIX_E2EE` is off); encrypted rooms say they cannot be read |
| Video calls | VP8 through FFmpeg | sound only: FFmpeg is not in the Android sysroot |
| Finding people on the local network | the mDNS plug-in | not yet: it is an UltraNet module, and none is loaded on Android |
| Files over 64 MB (the ULTRA OS Cloud) | sent and fetched | fetched; sending them is not yet: the sign-in in the browser is to come |
| One copy at a time | `UltraCanvasSingleInstance` | the activity's `singleTask` launch mode |
| Microphone, camera | the system asks by itself | asked for at the first recording or call (`HaveMediaPermission`) |
| Layout | side by side, one column on a narrow window | one column (the compact layout, below 640 logical px wide), with the phone's pages and sheets |
| Press and hold | - | opens what a right click opens: a message's or a chat's menu |

The compact layout is not Android's: any ChatCube window narrower than
640 logical pixels uses it, so it can be tried on the desktop by making the
window narrow. It is the phone layout the iPhone has too: *Chats*, *Me*,
*New chat* and *Messengers* are pages with a back arrow, the composer keeps
the emoji, the text and a microphone that turns into Send, the rest is in the
**+** sheet, and menus rise from the bottom as sheets
([`../ios/README.md`](../ios/README.md), *On an iPhone*). The Android back
key closes a sheet first, then leaves the chat, then goes a page back.

## Building

```sh
export ANDROID_NDK_HOME=/path/to/android-ndk      # r25 or later
scripts/android-bootstrap-sysroot.sh --with-chatcube x86_64
```

then the `cmake` line the script prints (it adds
`-DULTRACANVAS_ENABLE_NET=ON -DULTRACANVAS_ENABLE_DATABASE=ON`), and

```sh
cmake --build build-android --target ChatCube
scripts/android-package-apk.sh --abi x86_64 \
    --lib build-android/lib/libChatCube.so \
    --out ChatCube-x86_64.apk --ndk "$ANDROID_NDK_HOME" \
    --manifest Apps/ChatCube/android/AndroidManifest.xml \
    --assets Apps/ChatCube/android/assets.txt \
    --icon media/appicon/ChatCube.png \
    --version-name "$(head -1 Docs/ChatCube/CHANGELOG.md | grep -o '\*[0-9][0-9.]*\*' | tr -d '*')"
adb install ChatCube-x86_64.apk
```

`arm64-v8a` in place of `x86_64` for a phone. CI does all of this on
`main` and uploads `ChatCube-arm64-v8a` and `ChatCube-x86_64`
(signed with the project's key, so they install over each other); each GitHub
release carries the phone's as `ChatCube-Android-arm64.apk`
(`UltraCanvas/OS/Android/packaging/README.md`, *Signing*). A pull request labelled `ci:emulator` builds
`ChatCube-x86_64` and runs it on the emulator.

## Tried on the emulator

`scripts/android-emulator-chatcube.sh APK OUT_DIR RELAY_URL` installs the
APK on the emulator (or phone) `adb` has, starts ChatCube with
`--relay RELAY_URL`, and walks it as a person would, a screenshot of each
step:

1. sign-up's first step - a tap on the name field must bring up the soft
   keyboard - the name, **Next**, after which the keyboard must still be up
   for the e-mail field;
2. the second step: the e-mail address and phone number, **Create my
   ChatCube ID**;
3. the *Chats* page (the ID made on the relay), which has no chats yet and
   must say so (*No chats yet*, **Start a chat**), the *Me* page and back -
   and no tap may leave a tooltip up, then or later;
4. **Start a chat** opens *New chat*, its back arrow closes it, the pencil
   opens it again; *New group*, a group's name, **Create**;
5. the group's chat: with the keyboard up the composer must end above it,
   and the frame must still fill the window; a message is typed;
6. the back key puts the keyboard away, and the composer goes back down;
7. a link: an address is added to the message and it is sent (no one else
   is in the group, so it is not delivered, but its bubble shows the
   address as a link); a finger's drag from the link must open nothing and
   a tap on it must open it - ChatCube writes `ChatCube: link opened
   <address>` to the debug log - and ChatCube, brought back to the front if
   a browser came up, must still be running;
8. a double tap on the message's first word (the message was not sent, so
   it cannot be changed) must start *Select text* with that word chosen and
   show no report of why the message was not sent; **Done** ends it. The two
   taps come from one `monkey -f` script, 80 ms apart: on Android 11 each
   `adb shell input tap` starts a Java program, too slow for a double tap.

It taps where ChatCube says its controls are: with the debug log on
(`adb shell setprop debug.ultracanvas.log 1`, which the script sets)
ChatCube writes `ChatCube: <id> at x,y wxh` to logcat whenever one of them
moves (`cc-message-link` and `cc-message-word` are the first link and the
first word in the chat's messages, `ChatCube: selection <words>` the words
selected), and `ChatCube: tooltip shown` when a tooltip comes up
(`ChatCubeWindow::LogTestPlaces`). On the emulator the computer's own
`127.0.0.1` is `10.0.2.2`, so with a relay on your computer:

```sh
CHATCUBE_RELAY_HOST=127.0.0.1 CHATCUBE_RELAY_PORT=18790 chatcube-relay &
scripts/android-emulator-chatcube.sh ChatCube-x86_64.apk shots http://10.0.2.2:18790
```

CI's `emulator-chatcube` job runs exactly that on a phone-sized emulator
(1080x2400 at 420 dpi) and keeps `shots/` as the `android-emulator-chatcube`
artifact.

## Files

- `AndroidManifest.xml` - package `org.ultraos.chatcube`, library `ChatCube`,
  the network, microphone and camera permissions.
- `assets.txt` - what goes into the APK's `assets/` (fonts, icons, the logo,
  the translations), unpacked to `$HOME/share` at the first start.
- `../linked/ChatCubeLinkedProviders.h/.cpp` - the providers linked in,
  registered with UltraIM (shared with iOS, `../ios/README.md`).

## Known gaps

- Messages and calls arrive only while ChatCube is in the foreground: there
  is no background service or push notification yet. Someone calling rings
  (ChatCube's own ring, Settings > Calls and sounds > Sounds) and shows the
  call's bar, in front of any other ChatCube window, while ChatCube is open.
  A call that wakes the phone and shows over the lock screen, as WhatsApp's
  or Telegram's does, needs three things ChatCube does not have: the relay
  sending a push message for a call (Firebase Cloud Messaging, with a
  Firebase project of ULTRA OS's), a foreground service that receives it
  while ChatCube is not running, and a notification with a full-screen
  intent (`USE_FULL_SCREEN_INTENT`, `POST_NOTIFICATIONS`) from the
  framework's activity.
- Settings > Calls and sounds > Devices lists what the sound layer names on
  Android - usually the system's choice alone: the earpiece, the
  loudspeaker and a headset are the system's to switch between, and
  ChatCube has no button for that yet.
- Not run on a phone yet, only on the emulator; calls, voice and video
  notes, pictures and files have not been tried on either.
