# ChatCube for the Mac App Store

**Status: written, and built by CI, but not yet uploaded to App Store
Connect or reviewed by Apple.** Every macOS arm64 row of the build
(`.github/workflows/build.yml`) makes the store package: unsigned on a pull
request, which proves that the bundle is made, that it starts inside the App
Sandbox and that the installer package is built. It is signed for the store
once the repository has the secrets below. How ChatCube behaves in the
sandbox on a real Mac is designed, not observed.

The Mac App Store package is the suite's `ChatCube.app` (the DMG's, built by
`package-macos.sh`), cut out of the suite with a `Contents/Frameworks/` of its
own, as `--store-app` does for UltraStore, and then changed for the store:

| | DMG (`UltraCanvas` folder) | Mac App Store |
|---|---|---|
| Bundle identifier | `eu.ultraos.chatcube` | `eu.ultraos.chatcube`, exactly: the record **UltraChatCube** in App Store Connect is the iOS app's as well, and App Store Connect compares identifiers with their case (`mas_record_id` in `package-macos.sh`) |
| Version | the framework's | ChatCube's own (line 1 of `Docs/ChatCube/CHANGELOG.md`), with the CI run as the build number (`MAS_BUILD_NUMBER`) |
| Signature | Developer ID, hardened runtime, notarized | Apple Distribution, App Sandbox, the profile embedded as `Contents/embedded.provisionprofile`, no hardened runtime |
| Processors | arm64 and x86_64 (two DMGs) | arm64 only: the package is the arm64 row's, and TDLib has no build for Intel Macs here |
| Opening and saving files | ChatCube's own file dialog | macOS's open and save panels: in the sandbox they are the only way to the person's files (`RunsInMacAppSandbox`, `UltraCanvasFileLoader`) |
| Start when you sign in | a LaunchAgent, started with `--minimized` | the system's login item (`SMAppService`, macOS 13 and later), under System Settings > General > Login Items; macOS starts ChatCube with its window open |
| Links | `/usr/bin/open` | `NSWorkspace` |
| Edit in UltraPaint | yes | no: a program from the Mac App Store starts no other program, and UltraPaint is not in the store |
| Signal | yes, through signal-cli | no: signal-cli is a program outside the bundle, so its module is left out (`mas_left_out_of`) and *Add a messenger* does not offer Signal |

Everything else is the DMG's ChatCube: ChatCube Direct (with the people on
the same network, found by Bonjour), Matrix, Telegram, Mastodon, Mattermost,
Zulip, XMPP and IRC, calls, video and voice messages, locations, the
screenshot button.

## The sandbox

`mas_write_entitlements` writes what the bundle may do, from what ChatCube
does:

| Entitlement | Why |
|---|---|
| `com.apple.security.app-sandbox` | every Mac App Store program |
| `network.client` | the networks' servers, the relay, the map, TURN and STUN |
| `network.server` | ChatCube Direct accepts connections on the local network and in calls (ICE); Mastodon's sign-in waits on `127.0.0.1` for the browser |
| `files.user-selected.read-write` | the file a person sends, saves or exports, picked in the system's panel |
| `print` | printing a chat |
| `device.camera`, `device.audio-input` | calls, video and voice messages (`camera_usage`, `microphone_usage`) |
| `personal-information.location` | *My position* when sending a location (`location_usage`) |

The UltraFeedback companion in the bundle inherits ChatCube's sandbox
(`com.apple.security.inherit`). The store's signature adds
`com.apple.application-identifier` and `com.apple.developer.team-identifier`
from the profile; the ad hoc signature CI runs the bundle with leaves them
out, as macOS ends a program that claims them without a profile.

In the sandbox ChatCube's data, settings and caches are in its container,
`~/Library/Containers/eu.ultraos.chatcube/`, not shared with the other
UltraCanvas programs. A ChatCube installed from the DMG before keeps its own
data where it was; the store's ChatCube starts afresh.

## What has to exist once

At developer.apple.com, for the team the App ID is in (29638T25M9):

1. The App ID `eu.ultraos.chatcube` - there already, an explicit App ID for
   iOS and macOS.
2. An **Apple Distribution** certificate - the one the iOS App Store
   packages are signed with will do - and a **Mac Installer Distribution**
   certificate, which signs the installer package. Each with its private
   key, in Keychain Access.
3. A **Mac App Store** provisioning profile (*Distribution* > *Mac App
   Store Connect*) for `eu.ultraos.chatcube`, with the Apple Distribution
   certificate.

In App Store Connect, the record **UltraChatCube** has its macOS app (*1.0
Prepare for Submission*); the builds go there.

## The secrets

| Secret | What |
|---|---|
| `MACOS_APPSTORE_CERTIFICATES_P12` | the Apple Distribution and the Mac Installer Distribution identities, exported together from Keychain Access as one `.p12`, base64 (`base64 -i Certificates.p12`) |
| `MACOS_APPSTORE_CERTIFICATES_PASSWORD` | that file's password |
| `MACOS_APPSTORE_PROFILE` | the Mac App Store profile (`.provisionprofile`), base64 |
| `APPSTORE_API_KEY_ID`, `APPSTORE_API_ISSUER_ID`, `APPSTORE_API_PRIVATE_KEY` | the App Store Connect API key the iOS uploads use (`UltraCanvas/OS/iOS/README.md`) |

The certificates reach a runner only for a release build or a run that
uploads, as the Developer ID does.

## Uploading a build

*Actions* > *Build* > *Run workflow*, with **mac-app-store** ticked; tick
**macos-arm64** as well to build that row alone. The row signs the package,
uploads it with `xcrun altool --upload-app -t macos` and names it in the run's
summary; it then shows under the macOS app's TestFlight in App Store Connect,
once Apple has processed it. Nothing uploads without the box: an upload is a
build in App Store Connect, which cannot be taken back. Every run keeps the
package as the artifact `ChatCube-MacAppStore-<version>-arm64`.

## Export compliance

App Store Connect asks every build whether the app uses encryption, unless
its `Info.plist` answers. ChatCube's store bundle answers
`ITSAppUsesNonExemptEncryption` = `true` (`mas_export_compliance_of` in
`package-macos.sh`). The key is a declaration for the export rules, not a
limit on the app: ChatCube keeps its encryption. It encrypts with standard
algorithms that are its own rather than Apple's - TLS, its end-to-end
encryption (libsodium), Matrix's Olm and Megolm, Telegram's MTProto,
DTLS-SRTP in calls - which is what `true` says.

By Apple's table, *Export compliance documentation for encryption*, an app
with industry-standard algorithms not provided by Apple's operating system
needs one document: the **French encryption declaration**, and only where
it is sold in France. A US classification (CCATS) is for proprietary
algorithms, which ChatCube has none of. In the US ChatCube is mass-market
software (EAR 5D992.c, License Exception ENC 740.17(b)(1)), which since
March 2021 needs no yearly self-classification report; have the export
adviser confirm that for the company. The App Store Connect record holds
the documents, so they serve the iOS and the macOS app alike.

With `true` App Store Connect still asks the questions for each build until
it has the documents:

1. Answer them for the first build: standard encryption algorithms, and
   whether ChatCube is to be on the App Store in France.
2. For France, file the declaration with ANSSI and upload its receipt in App
   Store Connect (*App Information* > *App Encryption Documentation*) - or
   leave France out of the app's availability until then.
3. Once App Store Connect has approved the documents, it shows the value of
   `ITSEncryptionExportComplianceCode`. Put it after `true` in
   `mas_export_compliance_of` (`ChatCube) echo "true <code>" ;;`): every
   later build carries it, and the questions stop.

## Building it on a Mac

After a build of the suite (`build/`):

```bash
./package-macos.sh --no-sign --mas-app ChatCube
```

leaves `dist-mas/ChatCube-MacAppStore-<version>-arm64-unsigned.pkg`. With
the certificates in the keychain and the profile:

```bash
MAS_PROVISIONING_PROFILE=~/Downloads/ChatCube_Mac_App_Store.provisionprofile ./package-macos.sh --no-sign --mas-app ChatCube
```

it is `dist-mas/ChatCube-MacAppStore-<version>-arm64.pkg`, signed with the
identity whose certificate the profile names and with the team's Mac
Installer Distribution identity (`MAS_SIGN_ID`, `MAS_INSTALLER_ID` name
others). `--no-sign` is about the suite's Developer ID only. Upload it with
Transporter, or:

```bash
xcrun altool --upload-app -f dist-mas/ChatCube-MacAppStore-0.1.76-arm64.pkg -t macos --apiKey <key id> --apiIssuer <issuer id>
```

## Known gaps

- Not yet uploaded, installed from the store or reviewed by Apple.
- Not for Intel Macs.
- ChatCube's settings, and the appearance and language the UltraCanvas
  programs share, are ChatCube's own in its container.
- Started at sign-in, ChatCube opens its window: the system's login item
  takes no `--minimized`.
- No Signal, and no *Edit in UltraPaint*.
