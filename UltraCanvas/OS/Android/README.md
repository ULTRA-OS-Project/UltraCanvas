# OS/Android — Android platform backend

The full investigation and phased plan live in
[`Docs/UltraCanvas/AndroidPortInvestigation.md`](../../../Docs/UltraCanvas/AndroidPortInvestigation.md).
Implemented here: the window/application backend, lifecycle handling, the
EGL/GLES context manager, clipboard, soft keyboard and full IME (the window
laid out above the keyboard), multi-touch
with pinch/rotate gestures, message dialogs, SAF file opening and saving, and
APK asset extraction.

**Still open, and it gates everything: running it.** The cross-compiled
dependency sysroot builds in CI for `arm64-v8a` and `x86_64`, the core library
compiles against it, DemoApp links against that into `libUltraCanvasDemo.so`,
and `scripts/android-package-apk.sh` packages that into a debug-signed APK,
uploaded by `.github/workflows/android-build.yml` (a pull request builds
arm64-v8a only; main both), whose emulator job installs the x86_64 one and requires a first frame with something drawn
in it (`scripts/android-emulator-smoke.sh`). That is the whole of what is
observed so far on an emulator: the first frame (at 160 and 420 dpi), a tap
on the demo's tree filter field landing on it, a word typed into that field
reaching it, and an in-place rotation to landscape. The smoke test also
starts the demo as a person does - with its About window over the main one -
and requires a tap on that window's OK button to land on it and to bring the
main window back (seen passing at 160 and 420 dpi since 2026-12-06), also
after the display was turned on its side with that window open: the button
must be wholly on the screen both ways. Dialogs,
the IME's own composing path, gestures and everything else past that are
still designed and reviewed, not seen working. See
[`packaging/`](packaging/README.md), and
[`AndroidOnLinuxInvestigation.md`](../../../Docs/UltraCanvas/AndroidOnLinuxInvestigation.md)
for how to run the first APK on a Linux box rather than a phone (and what to
fix before that first run — the backend's `std::cerr` diagnostics go nowhere on
Android).

## What is here

| File | Role |
|---|---|
| `UltraCanvasAndroidApplication.{h,cpp}` | All `UltraCanvasApplicationBase` pure virtuals + `GetInstance()`. `CollectAndProcessNativeEvents` pumps the glue's `ALooper` (activity commands + input); cross-thread wakeup is `ALooper_wake` (no eventfd needed). Touch → mouse translation (pointer 0, with double-tap synthesis), `AKEYCODE_*` → `UCKeys` mapping with layout-aware Unicode text via JNI `KeyCharacterMap` (US-ASCII derivation kept as fallback), back button → `WindowCloseRequest`, fontconfig/Pango bundled-font registration, Roboto / Droid Sans Mono defaults. Soft keyboard: `Show/HideSoftKeyboard()` (JNI `InputMethodManager` — the NDK's `ANativeActivity_showSoftInput` is unreliable by long-standing platform bug), driven automatically by `UltraCanvasCaret::onTextEditingChanged` with hides deferred one loop turn so focus moves between text widgets don't flicker the IME. Cursor + mouse-capture virtuals are folded in as accepted no-ops (no separate cursor file). |
| `UltraCanvasAndroidJni.{h,cpp}` | Shared JNI plumbing: lazy `AttachCurrentThread` for the glue thread (detached once at shutdown), activity handle, exception clear+log, UTF-8 ↔ jstring both ways (`ToStdString` / `ToJString`: real UTF-8, not JNI's modified UTF-8, so emoji survive and malformed bytes become U+FFFD instead of aborting under CheckJNI). Never use `NewStringUTF` for anything but a literal. |
| `UltraCanvasAndroidClipboard.{h,cpp}` | `UltraCanvasClipboardBackend` over JNI `ClipboardManager`. Text both ways; images and files can be **pasted** (the clip's `content://` items are copied into the app cache through `UltraCanvasActivity`, as the file picker does) but not **copied** — see Clipboard below. `GetAvailableFormats` reports what the clip actually advertises, in the same MIME spelling the Linux backend uses. Change detection via `ClipDescription.getTimestamp()` (API 26+). Android 10+ denies reads while the app lacks input focus; callers just see "nothing there" then. |
| `UltraCanvasAndroidWindow.{h,cpp}` | All `UltraCanvasWindowBase` pure virtuals. Cairo **image** surface at physical px (the Windows backend's model), presented via `ANativeWindow_lock` → xRGB→RGBX row copy → `unlockAndPost`. `QueryNativeDeviceScale()` = `AConfiguration_getDensity`/160. Handles `APP_CMD_INIT_WINDOW`/`TERM_WINDOW`/`WINDOW_RESIZED` surface lifecycle (see Lifecycle below); a phone window reports its creation, `Show`, `RaiseAndFocus`, `Hide` and destruction to the application's stack of phone windows (see *Phone mode: one surface, a stack of windows* below) and presents only while it is the top one; the other desktop window-management calls are no-ops. |
| `UltraCanvasAndroidDesktop.{h,cpp}` | **Desktop mode** (below): every window after `Enable()` one of [`UltraCanvasEmbeddedWindowManager`](../../../Docs/UltraCanvas/UltraCanvasEmbeddedWindowManager.md)'s, composited onto an external display's `Presentation` surface or the phone's own; the captured mouse, an uncaptured one and a touchpad driving its pointer; the desktop shell's embedded host (window list, screen, hosted applications). JNI entry points for the external surface and the captured pointer. |
| `UltraCanvasAndroidMain.cpp` | `android_main()` on top of `android_native_app_glue` (compiled from the NDK by CMake). Exports `HOME`/`TMPDIR`/`XDG_CACHE_HOME` into the app sandbox, unpacks the APK's assets (below), waits for the first surface, then calls the app-provided `extern "C" int ultracanvas_app_main(int argc, char** argv)` — an app's existing `main()` under a different name; its arguments after `argv[0]` are the launching intent's `ultracanvas.args` string extra split on whitespace (`am start -e ultracanvas.args "--no-about" ...`), none from the launcher (`Apps/DemoApp/main.cpp` is the worked example; [`packaging/`](packaging/README.md#the-app-library) has the CMake side). |
| `UltraCanvasAndroidLog.{h,cpp}` | stdout/stderr → logcat pump, installed by `android_main` before anything can log. A native app's stdio goes to `/dev/null`, so without it every warning from cairo/Pango/fontconfig and every `std::cout`/`std::cerr` call site in shared framework code is discarded. The framework's own `debugOutput` does **not** come through here — it reaches logcat directly (see Diagnostics below). |
| `UltraCanvasAndroidNativeDialogs.cpp` | All `UltraCanvasNativeDialogs` statics. Message dialogs, input dialogs and file *opening* are real (AlertDialog / SAF through the bridge below); `SaveFile` and `SelectFolder` stay logged "Cancel" stubs — **Dialogs** below explains why those two are blocked on an API decision rather than unfinished. |
| `UltraCanvasAndroidDialogBridge.{h,cpp}` | Sync-over-async bridge to the Java dialogs: shows the dialog, then pumps activity commands on the glue thread until the Java UI thread delivers the answer. Falls back cleanly when the app runs a plain `NativeActivity`. |
| `java/org/ultraos/ultracanvas/UltraCanvasActivity.java` | Optional `NativeActivity` subclass hosting everything that needs a real Activity on the Java UI thread: `AlertDialog` (message and text-input), the SAF picker with its `onActivityResult`, and the invisible input view whose `InputConnection` gives the IME something to compose into. Compiled against `android.jar` in CI by `scripts/android-java-check.sh`. |
| `UltraCanvasAndroidTextInput.cpp` | JNI entry points for that `InputConnection`: committed text, the text being composed, key events routed through the input view, and `deleteSurroundingText` replayed as Backspace presses. They arrive on the Java UI thread and are queued, in order, for the glue thread (`DrainImeQueue`). |
| `UltraCanvasAndroidAssets.{h,cpp}` | Unpacks the APK's `assets/` tree into `$HOME/share` on the first launch after an install or update (stamped against the APK's mtime+size). Inside an APK nothing is on the filesystem, so without this every path-based `fopen` for a font, icon or media file fails. Uses Java `AssetManager.list()` to walk the tree — the NDK's `AAssetDir` cannot see subdirectories — and the native `AAssetManager` to read contents. |
| `UltraCanvasAndroidPermissions.{h,cpp}` | Runtime permissions (`IsGranted`, `Request` with the answer posted to the UI thread) and the display rotation, over JNI. The rotation is also kept as an atomic value any thread can read (`CurrentDisplayRotationDegrees`), updated by `UltraCanvasActivity`'s display listener and on each configuration change. `Request` needs `UltraCanvasActivity`, whose `onRequestPermissionsResult` carries the answer back. Used by the video backend for CAMERA and RECORD_AUDIO. Access to every file on the shared storage, as a file manager needs it: `HasAllFilesAccess`, `RequestAllFilesAccess` (Android 11 on: Settings' *All files access* switch, opened on the phone - no answer comes, the user comes back; before: the storage permission prompt) and `SharedStoragePath` (`/storage/emulated/0`); the manifest declares `MANAGE_EXTERNAL_STORAGE` and `WRITE_EXTERNAL_STORAGE` up to API 29 (MobilePC's UltraFiler). |
| `packaging/` | Manifest + Gradle **scaffolding** for building an APK, and the vcpkg manifest for the dependency sysroot. |
| `UltraCanvasAndroidFileLoader.cpp` | `NotifyRecentFile` no-op. |
| `GLContextManagerEGL_Android.cpp` | EGL + **OpenGL ES** context manager (ES 3 preferred, ES 2 fallback) behind the same `CreateGLContextManagerEGL()` factory symbol the dispatcher uses on Linux. Same offscreen model as the Linux EGL manager: 1×1 pbuffer made current, all real rendering into FBOs (`GLFramebuffer.cpp` compiles against `<GLES3/gl3.h>` on Android, and `ICompositeStrategy.cpp` reads back `GL_RGBA` + swizzles to Cairo's word order, since core GLES has no `GL_BGRA` readback). `GLSurfaceConfig`'s desktop fields (`glVersionMajor/Minor`, `coreProfile`) are ignored. Note: the FBO layer uses ES 3 sized formats (`GL_RGBA8`), so the ES 2 fallback context is best-effort only — every `minSdk 26` device ships ES 3.x. |

**Not copied here on purpose:** UltraNet's platform glue. `OS/Linux/UltraNetSupport.cpp`
(getenv proxy detection) and `OS/Linux/UltraNetTlsImpl.cpp` (OpenSSL) are
bionic-compatible as-is — their `#ifdef __linux__` guards are satisfied on
Android — so the Android UltraNet build reuses those files directly
(`UltraCanvas/CMakeLists.txt`, UltraNet section) instead of committing copies
that would drift. DNS always goes through **c-ares** (`ULTRANET_HAS_CARES` is
mandatory for Android; bionic has no `res_n*`/libresolv).

`UltraNetTlsImpl.cpp` needed one genuinely Android-only thing, and it lives
there rather than here for the same anti-drift reason: **trust roots**. There
is no `/etc/ssl` in an app sandbox, so `SSL_CTX_set_default_verify_paths()`
leaves the store empty and every verification fails with "unable to get local
issuer certificate" on every host. The Android arm reads the platform's own
roots from `/apex/com.android.conscrypt/cacerts` (Android 14+) or
`/system/etc/security/cacerts`, parsed once per process and added to each
`SSL_CTX`. They are **enumerated, not handed to OpenSSL as a hash directory**:
Android names those files with the pre-1.0 subject hash
(`openssl x509 -subject_hash_old`), so a modern `X509_LOOKUP_hash_dir` computes
a different name, finds nothing, and reports no error — the exact silent-empty
failure this replaces. If the store still ends up empty and the caller asked
for verification, `Wrap()` fails with a message naming that cause instead of
letting the handshake fail obscurely; verification is never quietly disabled.

## Desktop mode: a TV or monitor

`UltraCanvasAndroidDesktop::Get().Enable()` turns the one-window phone backend
into a desktop: every window made afterwards is a window of
[`UltraCanvasEmbeddedWindowManager`](../../../Docs/UltraCanvas/UltraCanvasEmbeddedWindowManager.md)
- placed, stacked, focused, moved by a title bar
(`UltraCanvasEmbeddedWindowFrame`, a window of its own made at its first
`Show`) and resized by its edges - and they are composited onto one output.
MobilePC (`Apps/MobilePC`) is built on it. Without `Enable()` none of it runs.

- **The output** is the external display when there is one, else the phone's
  screen. `UltraCanvasActivity` (`setDesktopMode`) puts a `Presentation` on
  the first display `DisplayManager` lists under
  `DISPLAY_CATEGORY_PRESENTATION` - a monitor on a USB-C cable or dock, an OEM
  wireless display, the emulator's *Simulate secondary displays* - and hands
  its `SurfaceView`'s surface over (`nativeOnExternalSurface`, through
  `ANativeWindow_fromSurface`); displays coming and going are followed through
  the display listener. The Presentation is `FLAG_NOT_FOCUSABLE`, so keys and
  the keyboard's text stay with the activity. Changing the output rescales and
  re-lays every window and moves nothing else; `onOutputChanged` tells the
  application.
- **The scale** on an external display goes by its number of lines, not its
  density (a 55-inch TV has a low one): 1 up to 1080 lines, then in quarter
  steps (1.25 at 1440, 2 at 2160), or what `SetExternalScale` says. On the
  phone's screen it is the density's, as in phone mode.
- **The phone's own window** is the one made with `CreatePhoneWindow`: it is
  the classic full-surface window, shown while the desktop is on the external
  display (MobilePC's control pad) and not presented while the desktop is on
  the phone. Without one the phone's screen is a touchpad for the desktop.
- **The pointer** is drawn by the window manager. On an external display a
  mouse is captured (`setPointerCaptureWanted`, the input view's
  `requestPointerCapture`), and its relative motion, buttons and wheel arrive
  through `nativeOnCapturedPointer` - whichever display Android would have put
  its own pointer on; a mouse that is not captured moves it by its motion on
  the phone. `TouchpadInput` is a touchpad's gestures: one finger moves, a tap
  clicks, two fingers' tap right-clicks, two fingers scroll, tap-and-press
  drags. On the phone's screen a finger or a mouse points where it is.
- **Keys** and the IME's text go to the window manager's focused window
  (`GetKeyboardWindow`); the back button is Escape there.
- **Compositing** happens once a turn of the event loop, before it waits:
  only the damaged rectangles, into a full-size image surface kept between
  frames, then the rectangle `ANativeWindow_lock` hands back is copied. The
  first frame on each output is logged (`desktop frame presented on ...`) for
  `scripts/android-mobilepc-smoke.sh`, which the `emulator-mobilepc` job runs
  with a simulated second display.
- **What a window became** is logged too: `desktop window '<title>':
  minimized | maximized | restored` and `desktop window '<title>' closed, N
  window(s)` (windows with a title bar only). After each frame in which they
  moved, `desktop title bar of '<title>': minimize at X,Y maximize at X,Y
  close at X,Y px` says where the buttons of the focused window's title bar
  are in the output's pixels (the topmost window with a title bar when the
  focus is on none; not during a drag). The last such line is the bar as it
  is on screen: the smoke test, once the desktop is back on the phone's own
  screen, taps maximize twice, minimize, and close on the window that then
  has the focus, and requires each line. Until 2026-12-06 a press on one of
  these buttons was taken for a press on the title, and nothing pressed them
  in a test. Its first run found the buttons off the phone's 320-point
  screen: squeezed past the bar's edge by a long title, on windows that kept
  their cascade from the TV - both fixed in the core (the title bar, and the
  window manager's `SetOutputSize`). Its second found a modal dialog with the
  focus whose title bar took no press: the core blocked it like any window
  that is not the modal one. The application now answers
  `WindowDecoratedBy` from `ClientOfFrame`, and the test closes such a dialog
  by its close button first.
- **The desktop shell** (`UltraCanvasDesktopShell`) is answered from here
  through its embedded host: the window list, activating, minimising and
  closing, window bounds, the one screen, reserved bar strips, the shell
  monitor and the applications of
  [`UltraCanvasHostedApps`](../../../Docs/UltraCanvas/UltraCanvasHostedApps.md).

Open: a foreground service and the behaviour while the phone is locked, the
popups of a window drawn beyond its edges (they are cut at it, as in phone
mode), screen capture of the desktop, the GLES compositor that 4K wants, and
the wireless stream for phones without a presentation display - see
[`Docs/Research/MobilePCDesignProposal.md`](../../../Docs/Research/MobilePCDesignProposal.md).

## Phone mode: one surface, a stack of windows

An activity has one surface, and every phone window fills it. An application
that opens a second window - a dialog, the demo's About window over its main
window - therefore has several windows the size of the screen, and exactly
one of them can be seen. `UltraCanvasAndroidApplication` keeps them as a
stack (`phoneWindows`, an `UltraCanvasScreenWindowStack` from
`UltraCanvas/include/` - the class the iOS backend keeps its windows in too,
tested without a device by `Tests/ScreenWindowStackTest.cpp`):

- **The topmost visible window is the screen.** It alone presents
  (`PresentSurface` returns early for every other one, so a window beneath
  cannot paint over the one a person sees), and it is what
  `GetPrimaryWindow()` returns - the window that receives touches, keys, the
  IME's text and the back button.
- **`Show()` and `RaiseAndFocus()` put a window on top**; `Hide()` and closing
  uncover the one beneath, which is repainted in full and, while the activity
  has the input focus, sent `WindowFocus`. Each change writes one logcat line,
  `phone screen: window '<title>'`.
- **A gesture stays with the window it began in**: the moves and the release
  of a touch go where its `ACTION_DOWN` went, even if that press closed the
  window or opened another.
- **The back button** asks the top window to close (`WindowCloseRequest`), so
  it closes a dialog before it closes the application.
- **The surface's lifecycle reaches every window** (below): each one keeps its
  own Cairo surface and render context at the surface's size, so a window that
  was beneath during a rotation has the right size when it is uncovered.

Until 2026-12-06 the first window made was the one that received every touch
and key, whatever was shown over it. The core's modal check then discarded
the tap, because it was not aimed at the modal window: the demo's About
window was drawn and its OK button could not be pressed. The emulator smoke
test had always started the demo with `--no-about`; its last step now starts
it without - once turning the display on its side while the About window
is open, once upright. The About window
scrolls its text above an OK button that stays in view (2026-12-31): a
phone gives the window its screen, and on one turned on its side the button
lay below the bottom edge.

Not handled: a window made while the surface is gone (the application is in
the background) fails to create, as before; and a window smaller than the
screen is still stretched to it - there are no floating windows in phone mode
(desktop mode has them).

## System bars

`UltraCanvasActivity` runs in sticky immersive mode: the status bar and the
navigation bar are hidden, and a swipe from the screen's edge shows them over
the app for a moment. NativeActivity's surface spans the whole window, which
spans the display, so without it the bars covered the app's top and bottom
rows and took the taps there. A plain `NativeActivity` (no Java) still has
that problem.

## Lifecycle (background / foreground / rotation)

`Run()` survives the whole activity lifecycle; only `APP_CMD_DESTROY`
(observed as `destroyRequested`) exits it.

Each command below goes to every phone window, not only the one on screen.

- **Backgrounding** (`APP_CMD_TERM_WINDOW`): the presentation surface is
  destroyed and the window auto-hides, so `UpdateAndRender` stops doing
  per-frame work (timers still run). The offscreen render context survives.
  `UpdateAndRender` in the core additionally early-outs for any window whose
  `nativeSurface` is gone, so a stray dirty rect can never composite into a
  missing surface.
- **Foregrounding** (`APP_CMD_INIT_WINDOW`): the surface is rebuilt at the
  current size/density, the window re-shows itself, and a full-window
  composite is queued. A rotation that happened while backgrounded arrives
  as a size mismatch and runs the normal resize path.
- **In-place rotation / fold change** (`APP_CMD_CONFIG_CHANGED` /
  `WINDOW_RESIZED`): handled as a resize. The window's new size is read after
  restoring its own buffer geometry (`setBuffersGeometry(window, 0, 0, ...)`):
  once the backend has set a buffer size, the window reports that size rather
  than its own (Android's `Surface` answers the width query with the size the
  app asked for), so a plain read could not see the rotation. A resize rebuilds
  the surface without presenting it; the repaint that follows does. The emulator smoke test
  turns the display to landscape and requires a frame at the new size that
  fills the window. For this path to be used, the app's
  manifest **must** keep the activity alive across configuration changes:

  ```xml
  <activity android:name="org.ultraos.ultracanvas.UltraCanvasActivity"
            android:configChanges="orientation|screenSize|screenLayout|keyboardHidden|density|uiMode|fontScale">
  ```

  Without that attribute Android destroys and recreates the NativeActivity on
  every rotation: the glue raises `destroyRequested`, `Run()` exits, and the
  app restarts from `android_main` — functional, but state is lost.
- `APP_CMD_PAUSE`/`STOP`/`START`/`RESUME` need no backend work beyond the
  above; `GAINED_FOCUS`/`LOST_FOCUS` map to `WindowFocus`/`WindowBlur`.

## Dialogs and the optional Java activity

`java/org/ultraos/ultracanvas/UltraCanvasActivity.java` is the Java half of the
backend: a `NativeActivity` subclass supplying what only a real Activity on the
Java UI thread can (an `AlertDialog`, `startActivityForResult` for SAF
and an `InputConnection` for the IME). Declare it in the manifest
*instead of* `android.app.NativeActivity`:

```xml
<activity android:name="org.ultraos.ultracanvas.UltraCanvasActivity"
          android:configChanges="orientation|screenSize|screenLayout|keyboardHidden|density|uiMode|fontScale">
    <meta-data android:name="android.app.lib_name" android:value="YourAppLib"/>
</activity>
```

It is **optional**. The C++ side looks every bridge method up by name and
degrades when it is absent — dialogs return "cancelled", and the soft keyboard
is raised against the decor view without an IME session — so an app that needs
neither native dialogs nor composed text input can ship with no Java at all.

**Calls from Java back into C++** (a dialog's answer, typed text, a permission
answer, a display turn) are `native` methods resolved by name, and that works
only because `UltraCanvasActivity.onCreate` loads the app's library through
`System.loadLibrary` before `NativeActivity` does. `NativeActivity` opens the
library with a plain `OpenNativeLibrary` (`dlopen`), and ART looks `native`
methods up only in libraries loaded through `System.loadLibrary` /
`System.load`. Without that call every one of them would throw
`UnsatisfiedLinkError` on the UI thread, which crashes the app on the first
keystroke. Both loads go through the same class-loader linker namespace, so
the library is one copy, not two. Two checks keep this honest:

- `scripts/android-java-check.sh` (CI) fails when a `native` method has no C++
  definition. It generates the exact JNI names with `javac -h` and looks each
  up in `OS/Android/*.cpp`.
- On a device, `android_main` asks the activity whether the bridge works and
  logs the answer (see *Diagnostics*).

Message dialogs (`ShowInfo` / `ShowWarning` / `ShowError` / `ShowQuestion` /
`ShowMessage` / `Confirm` / `ConfirmYesNo`), input dialogs (`InputText` /
`InputPassword` / `GetInput` / `GetPassword`) and **opening** files
(`OpenFile` / `OpenMultipleFiles`) go through it for real, as does saving via
`SaveContent`. `SaveFile` and `SelectFolder` are still stubs — see below for
why those are not merely unfinished.

Input dialogs are an `AlertDialog` with a single-line `EditText`: the caret
starts after any default value (the usual case is editing a suggested name,
not replacing it), `InputPassword` masks the field and never pre-fills it, and
the dialog raises the soft keyboard with itself — an input dialog the user has
to tap before typing reads as broken on a phone. Only the OK button produces a
value; every other way out delivers none, so an empty string the user typed
deliberately stays distinguishable from a dialog they dismissed. The buttons
use the platform's own localised OK/Cancel.

### Opening files: SAF, and why you get a copy

`OpenFile` launches the system document picker (`ACTION_OPEN_DOCUMENT`), which
answers with a `content://` URI. No POSIX call can open one, and the
framework's API is path-based — callers `fopen` whatever the dialog returns.
So the Java side **copies the chosen document into the app cache** and returns
that path. Copying is the only approach that works for every provider,
including ones streaming from the network with no underlying file, and the
copy runs off the UI thread (the native thread is parked in its pump anyway).

The consequence to know about: callers read a *snapshot*. Edits written back
to that path stay in the cache and never reach the original document.

Filters are mapped extension → MIME type, since SAF filters by MIME. Any
unmapped extension or a wildcard widens the picker to everything rather than
risk hiding a file the user asked for.

### Saving: use `SaveContent`, not `SaveFile`

`SaveFile` is still a stub on Android, and cannot be anything else. Its
contract — hand back a path, let the caller write to it afterwards — has no
Android implementation: SAF yields a `content://` URI rather than a path, and
nothing tells the framework when the caller has finished writing, so there is
no moment at which the bytes could be delivered to the document
(`NotifyRecentFile` fires *before* the caller writes one). A bridged `SaveFile`
would silently drop the user's work.

`UltraCanvasNativeDialogs::SaveContent(data, size, options)` closes that gap by
taking the content up front, which removes the ambiguity entirely:

```cpp
FileDialogOptions opts;
opts.SetTitle("Export").SetDefaultFileName("notes.txt");
bool saved = UltraCanvasNativeDialogs::SaveContent(text, opts);
```

On Android it runs `ACTION_CREATE_DOCUMENT` and writes through the
`ContentResolver`; on every desktop backend it is exactly `SaveFile()` followed
by a write, so portable code can call it everywhere. It reports success only if
the user chose a destination *and* the stream closed cleanly — a provider only
sees the document as complete on close, so a failed close is a failed save.

The MIME type SAF needs is derived from `defaultFileName`'s extension. Content
is passed to Java as a `byte[]`, so it is briefly held twice; this API suits
documents, not multi-gigabyte exports.

**`SelectFolder`** remains a stub: `ACTION_OPEN_DOCUMENT_TREE` returns a tree
URI that callers would enumerate and write through, which no single filesystem
path can stand in for.

### Opening a web address: `OpenURL`

`OpenURL` hands an `http`/`https` address to the browser the user chose: the
activity's `openUrl` starts an `ACTION_VIEW` intent in the `BROWSABLE`
category on the Java UI thread. Bytes outside ASCII are percent-encoded on
the way (`Uri.parse` takes a URI, not an IRI). Without `UltraCanvasActivity`,
or with no browser installed, nothing opens and the reason is in logcat
(`UltraCanvas` tag). An address that starts with `-` or holds a control
character is refused before it gets that far, as on every platform.

### Opening the app's settings: `OpenAppSettings`

After a second refusal Android shows no permission prompt any more.
`OpenAppSettings` (`UltraCanvasUtils.h`) opens the app's own page in the
phone's settings, where the permission can be given
(`ACTION_APPLICATION_DETAILS_SETTINGS`). No answer comes: the person returns
to the app.

### Files from other apps: `SetOpenFilesHandler`

An app whose manifest has intent filters for `ACTION_VIEW`, `ACTION_SEND` or
`ACTION_SEND_MULTIPLE` is offered by other apps' *Open with* and *Share*.
The activity copies what the intent names into the app cache, off the UI
thread, as it does for a picked document, and the application gets the paths
through `UltraCanvasApplicationBase::SetOpenFilesHandler` - those it was
started with once it has a handler, later ones as they come (`onNewIntent`:
the activity must be `singleTask` or `singleTop`).
`Apps/QRreader/android/AndroidManifest.xml` is an example.

## Touch input

Every finger is delivered as `TouchStart` / `TouchMove` / `TouchEnd`, carrying
`UCEvent::pointerId` (stable for that finger's whole life — ids are reused
only after it lifts, so never assume 0 is still the finger you saw earlier)
and `touchPointCount`. The core routes each one to the element under *that*
finger, with bubbling and element-local `pointer` coordinates, and without any
hover, cursor or capture handling — a second finger must not disturb the state
the first one established.

On top of that, the **primary finger is also translated to mouse events**
(`MouseDown`/`MouseMove`/`MouseUp`, plus synthesized `MouseDoubleClick`), which
is what makes every existing mouse-written widget work untouched on a
touchscreen. The two streams are mutually exclusive per gesture:

- One finger → touch events **and** mouse events.
- The moment a second finger lands → a final `MouseUp` closes the mouse
  interaction (so no widget is left believing a button is held) and mouse
  synthesis stays off until *every* finger has lifted. A pinch therefore
  cannot also drag whatever the first finger happened to be on.

So a widget that only handles mouse events keeps working; one that handles
touch events sees complete, unambiguous multi-finger input.

### Pinch and rotate

Two fingers moving together are recognised **in the core**, not here — the
touch stream is platform-neutral and so is the geometry, so every future touch
backend gets this from one implementation. The recogniser emits `PinchZoom` to
the element under the midpoint between the fingers, carrying:

- `scale` — 1.0 at the start of the gesture, 2.0 when the fingers are twice as
  far apart as they were.
- `rotation` — radians, positive clockwise, wrapped to (-π, π].
- `pointer` — the midpoint, in element-local coordinates as usual.

Both are measured against **the moment the gesture began**, not the previous
event, so a handler can map them directly onto a zoom or rotation anchored at
that point without accumulating drift over a long gesture.

The raw `TouchMove` events are still delivered first, so a widget doing its own
finger tracking has already had its say before any gesture is reported. A third
finger suspends recognition rather than guessing which pair to measure, and a
finger landing or lifting re-establishes the baseline instead of reporting the
discontinuity as a huge jump. A widget handling
both should treat `touchPointCount >= 2` as "this is a gesture, not a click".
`ACTION_CANCEL` (the system taking the gesture over, e.g. a system-gesture
swipe) ends every finger with `TouchEnd`, so no widget keeps a dangling touch.

### Scrolling with a finger

The primary finger's mouse events are marked `UCEvent::fromTouch`. That lets
the core (`HandleTouchScroll` in `DispatchEvent`) turn a press that drags more
than 10 pixels over a scroll view into scrolling: a scrollable container, list
view, tree view or text area follows the finger, and a quick release flings
it on. The press it began ends with a release far outside, so the button under
the finger does not click. A slider along its axis, a scrollbar and the
drawing and panning canvases keep the drag as their own (`ClaimsTouchDrag`).
The `MouseUp` sent when a second finger lands carries `touchPointCount`, so a
pinch that starts mid-scroll ends it without a fling, and one that starts on a
button does not click it: the core ends that press far outside too. What a
finger drags (`ClaimsTouchDrag`) is let go where the first finger was. Desktop mode's touchpad
is a mouse, not a finger, and never scrolls this way.

## Text input (soft keyboard and IME)

The framework-wide "text editing started/stopped" signal is the caret:
`UltraCanvasCaret::onTextEditingChanged` (a core hook that stays null on
desktop) fires when a widget claims the caret with no previous owner or the
last owner releases it. The Android application maps that to
`ShowSoftKeyboard()` / `HideSoftKeyboard()`, with hides deferred one event-loop
turn so focus moving between two text widgets does not flicker the keyboard,
and for as long as a finger is down. A button takes the focus when the finger
lands on it and may hand it to another field when the finger lifts (a form's
**Next**). Hidden in between and asked for again a moment later, the keyboard
went and stayed gone; now the tap's release decides, so the keyboard stays up
for the field the button focused, and goes when it focused none.

A tap on the field that already has the caret asks for the keyboard again
while it is down (`ShowKeyboardForTapOnCaret`), as an Android text box does.
Put away with the back button, the keyboard otherwise stayed away for as long
as that field kept the caret: the caret's owner did not change, so
`onTextEditingChanged` never fired. The check runs at the next loop turn, once
the framework has handled the tap; a tap counts when the finger lifts within
the double-tap distance of where it landed, on the caret's owner or on a part
of it (`UltraCanvasCaret::GetOwner()`). A tap anywhere else leaves the
keyboard down.

**With `UltraCanvasActivity`** the keyboard is raised against an invisible,
focusable input view that supplies a real `InputConnection`. That binding is
what makes an IME an IME: autocorrect, the suggestion bar, gesture typing, and
every language where a word is composed from several keystrokes or picked from
candidates. Committed text arrives as `UCEvent::text` (UTF-8); the soft
keyboard's backspace, which arrives as `deleteSurroundingText` rather than a
key event, is replayed as Backspace presses so existing text widgets handle it
unchanged. While the input view holds focus it forwards key events to the
native side itself, so a hardware keyboard keeps working during editing.

**The word being composed is shown inline** by an element that draws
compositions itself (`DrawsTextComposition()`: `UltraCanvasTextInput`,
`UltraCanvasTextArea` and `UltraCanvasRichTextEdit` when editable):
`setComposingText` reaches it as `TextComposition` events, the same events the
Linux (XIM) and Windows (IMM) backends send, and it draws the word at its
caret. Any other element sees nothing until the word is committed, and the
suggestion bar shows the candidates meanwhile. The InputConnection runs on the
Java UI thread, so every call is queued and applied on the glue thread, where
the focused element can be asked. All calls share one queue: a composition
overtaking the commit that ends it would leave a stale pre-edit on screen.

What happens to a composition:

- **`commitText`** replaces it. The pre-edit is ended first, then the text
  arrives as typed.
- **`finishComposingText`** keeps it as typed. A keyboard does this when it
  closes mid-word; before, that word was lost.
- **A tap** keeps it as typed where it was, before the tap can move focus or
  the caret, as Android's own text fields do. The input session is then
  restarted so the keyboard composes afresh. The old `InputConnection` ignores
  everything from then on, so it cannot commit the same word twice.
- **`setComposingRegion`** (re-composing a word already typed, which keyboards
  do when backspace reaches it) is refused. The region is measured in the
  connection's local `Editable`. That only knows what the keyboard typed in
  this session, not where the user has since moved the caret, so mirroring it
  would erase whatever text sits before the native caret. Refused, the
  keyboard composes fresh text at the caret. Before, the word was typed a
  second time after the copy already there.

**With a plain `NativeActivity`** there is no editor for the IME to attach to,
so the keyboard is raised against the decor view and only committed key events
arrive. Printable keys — soft and physical alike — are still translated through
the device's `KeyCharacterMap` into `UCEvent::text`, so non-US layouts type
correctly. Dead-key composition needs the `InputConnection` path.

### Room for the keyboard

The activity runs full screen (immersive), so the system does not resize its
window when the soft keyboard comes up: without help the keyboard covers the
bottom of every window, and a phone's message field is hidden while typing in
it. So the backend makes the room itself:

- `UltraCanvasActivity` measures the keyboard on the Java UI thread - the IME
  insets on API 30 and later, the visible part of the decor view before that -
  and passes each new height to `nativeOnKeyboardHeight`.
- That stores it in an atomic and wakes the glue thread, which (after the IME
  queue, in `CollectAndProcessNativeEvents`) logs `keyboard: N px` and asks
  each phone window to lay itself out again
  (`UltraCanvasAndroidWindow::HandleKeyboardHeightChanged`).
- The window is laid out in the part of the screen above the keyboard: its
  logical height is the screen's less the keyboard's, so a bottom bar (a
  composer) sits just above the keyboard, as on a phone's own apps. A
  "keyboard" of four fifths of the screen or more is taken as none (a
  full-screen IME).
- The buffer handed to the compositor stays the window's own size, so it is
  never stretched: the strip under the keyboard is filled with the frame's
  last row, which is what shows while the keyboard slides in or out. The
  presented-frame line in logcat says so: `resized frame presented:
  1080x2400, window 1080x2400, scale 2.625, keyboard 790 px, laid out in
  1080x1610, with content`.
- Not on the desktop of a phone (`DesktopOnPhone`), which has its own layout.

`scripts/android-emulator-chatcube.sh` checks it on the emulator: with the
keyboard up, ChatCube's composer must end above it, in a frame that still
fills the window.

## Clipboard: pasting works, copying does not

Reading a copied image or file is implemented: the clip's items are
`content://` URIs, so `UltraCanvasActivity` copies each through this app's
`ContentResolver` into the cache and the backend hands back paths (image bytes
for `GetClipboardImage`). It is the same copy-to-cache bargain the SAF picker
makes, for the same reason — no POSIX call opens a `content://` URI, and some
providers stream from the network with no file behind them — so the caller
reads a snapshot.

`SetClipboardImage` and `SetClipboardFiles` return false, and that is a
deliberate stopping point rather than an unfinished one. Putting a file on the
Android clipboard means publishing a `content://` URI that *other* apps may
read, which requires a `ContentProvider` declared in the **application's**
manifest. Framework code cannot supply one on an app's behalf, and the
plausible-looking alternative — putting the filesystem path on the clipboard —
would produce a string no other app can open, which is worse than a clean
"no": it looks like the copy worked.

Whoever implements it needs a `ContentProvider` subclass (`openFile` plus
`OpenableColumns` in `query`), a `<provider>` entry in the app manifest with
`android:grantUriPermissions="true"`, and `FLAG_GRANT_READ_URI_PERMISSION` on
the `ClipData` — hand-written rather than AndroidX's `FileProvider`, since the
Java here is compiled against `android.jar` alone.

## Video: playback, thumbnails and the camera

The video backend lives with the other platforms' in
`libspecific/Video/VideoBackendAndroid*.cpp` and is **on by default**: it uses
only the NDK's own libraries (`mediandk`, `camera2ndk`, `aaudio`, all present
at minSdk 28), so unlike most of the stack it does not wait on the
cross-compiled sysroot.

- **Playback.** `AMediaExtractor` demuxes; `AMediaCodec` decodes the video
  into an `AImageReader` as YUV_420_888, a layout every decoder can produce
  whatever its private one is. Frames are converted to BGRA, cropped to the
  picture and turned upright by the track's rotation (phones record sideways
  and say so in metadata). Audio is decoded to PCM and played through AAudio.
  A session clock decides when each frame is shown, and is re-anchored to the
  audio device's own timestamps while sound plays, so picture follows what is
  heard. Local files are opened by descriptor; `http(s)://` goes to the
  platform's data source. Seeking is frame-accurate (decode from the previous
  sync frame, drop up to the target), and a paused session shows the frame it
  seeked to.
- **Playback rate.** Any rate works for the picture. Sound plays only at 1×:
  AAudio cannot change speed, and pitch-shifted sound is worse than none.
  Going back to 1× resynchronises the audio.
- **Thumbnails.** `GrabThumbnail` runs the same video pipeline for one frame,
  synchronously, without an audio device.
- **Camera.** Camera2 through the NDK. Cameras are listed with their YUV
  output sizes, and the first back-facing one is the default. Every preview
  frame is turned upright for the display as it is at that moment, so the
  preview follows the device as it turns, and it is mirrored for a front
  camera. The frames then swap width and height, so a consumer must not
  assume one size for the whole session. Recording feeds the camera straight into an H.264 or H.265 encoder
  through its input surface, records the microphone through AAudio into AAC,
  and writes **MP4** with `AMediaMuxer`, with the orientation as a hint so the
  file plays upright. `Pause`/`Resume` cut the pause out of the file. Other
  containers and codecs fail `Start()` with a message: the platform muxer
  writes MP4 and WebM, but Android has no Vorbis encoder and only newer
  releases an Opus one.
- **Light and zoom.** `SetTorch` and `SetZoom` set the flash mode and the zoom
  of the running session's request, for the preview and a recording. From
  Android 11 on the zoom is the camera's ratio, which also takes a phone from
  one lens to the next; before, the middle of the one sensor. Zooming out to
  an ultra-wide lens (below 1.0) is not offered.
- **Permissions.** The camera needs `android.permission.CAMERA` in the manifest
  (see `packaging/AndroidManifest.xml`) and at runtime:
  `UltraCanvasVideoDevices::RequestCameraPermission` shows the system prompt
  through `UltraCanvasActivity`. `GetCameraPermission` reports `Granted` or
  `Undetermined`: Android cannot tell "never asked" from "refused but may ask
  again" without asking. Recording without `RECORD_AUDIO` records silently.

Limits to know:

- A recording keeps the orientation the device had when `Start()` ran: a file
  has one orientation hint, so turning the device mid-recording turns the
  picture in the file. The preview is unaffected and keeps following the
  device.
- The display rotation reaches the camera thread from `UltraCanvasActivity`'s
  display listener, which also sees 180-degree flips. With a plain
  `NativeActivity` it is re-read only on a configuration change or resize, and
  a 180-degree flip raises neither, so that turn is missed until the next one.
- Each recorded track starts at zero on its own clock. The camera's and the
  microphone's timestamps come from different clocks on many devices, so they
  cannot be compared directly. Sync is therefore as good as the two streams'
  start latencies are equal, which is typically within a frame.
- Playback, thumbnails and recording have not run on a device yet. The camera
  has on the emulator: CI's `emulator-qrreader` job is refused it, is then
  allowed it, gets the virtual camera's preview, upright and filling
  QRreader's page, reads the poster on the wall of its room, and opens and
  closes the camera six times more (Android 14, seen 2026-12-27).

## Diagnostics: seeing anything at all

The single thing to set up before a first run on a device or emulator, because
without it a failure to start looks identical to a black screen.

Android gives a native app no console: `stdout` and `stderr` are `/dev/null`.
That is the same failure the runtime sink in `UltraCanvasDebug.h` was written
for on Windows (GUI-subsystem processes have no console either), so Android
uses the same mechanism with a different sink — **`debugOutput` writes straight
to logcat**, under the tag `UltraCanvas`. The backend's own 20 `debugOutput`
call sites, and every one in shared framework code, land there.

Anything that does *not* go through `debugOutput` — the dependency stack's
warnings (fontconfig with no cache dir, cairo failing a surface, Pango missing
a font), the EGL manager's messages, the ~50 legacy `std::cout`/`std::cerr`
sites in core — is captured by the stdio pump instead, under the tag
`UltraCanvas-stdio`.

```sh
adb logcat -s UltraCanvas:V UltraCanvas-stdio:V
```

The first line from a launch with `UltraCanvasActivity` says whether Java can
call into the library, logged at INFO/ERROR whatever the build type:

```
I UltraCanvas: Java->native bridge OK
E UltraCanvas: Java->native bridge BROKEN: ...
```

BROKEN means dialogs, the keyboard and permission requests will crash. The
usual cause is an `android.app.lib_name` that names a library other than the
one holding the backend. A plain `NativeActivity` logs neither line: it has
no Java half to check.

An APK inherits no environment, so `ULTRACANVAS_DEBUG_LOG` cannot be set on a
device. The Android knob is the system property:

```sh
adb shell setprop debug.ultracanvas.log 1        # on, to logcat
adb shell setprop debug.ultracanvas.log /sdcard/Download/uc.log
adb shell setprop debug.ultracanvas.log 0        # off
```

Read once, when the first line is logged — set it before launching the app.
`ULTRACANVAS_DEBUG_LOG` still wins where something does set it (a test
harness, a wrapper activity); the property is consulted only when it is unset.
Debug builds log by default (`ULTRACANVAS_DEBUG` is defined for
`CMAKE_BUILD_TYPE=Debug`), Release builds do not until asked — same rule as
every other platform.

Native crashes are separate: those go to the tombstone, and
`adb logcat | $ANDROID_NDK_HOME/ndk-stack -sym <obj dir>` symbolicates them.

## Building

Needs the NDK toolchain plus a cross-compiled dependency sysroot (cairo, pango,
glib, harfbuzz, fontconfig, freetype, tinyxml2, libvips) reachable through
`PKG_CONFIG_LIBDIR` — `scripts/android-bootstrap-sysroot.sh` builds it with
vcpkg and prints the configure line (investigation §4):

```sh
PKG_CONFIG_LIBDIR=$SYSROOT/lib/pkgconfig:$SYSROOT/share/pkgconfig \
cmake -G Ninja -B build-android \
  -DCMAKE_TOOLCHAIN_FILE=$NDK/build/cmake/android.toolchain.cmake \
  -DANDROID_ABI=arm64-v8a -DANDROID_PLATFORM=android-28 \
  -DCMAKE_FIND_ROOT_PATH=$SYSROOT -DPKG_CONFIG_ARGN=--static
```

The root CMakeLists defaults everything except the core library OFF for
Android (apps, plugins, UltraNet, database, VirtualFS); libvips is part of
the core library, as on every platform, and comes from the sysroot;
each is an ordinary cache option that `-D...=ON` re-enables once its
dependency exists in the sysroot. GL surfaces stay ON: EGL and GLESv3 come
from the NDK sysroot itself (no pkg-config probing), wired through
`GLContextManagerEGL_Android.cpp`.

`.github/workflows/android-build.yml` builds that sysroot for `arm64-v8a` and
compiles the core library against it with exactly that configure line, for
`x86_64` as well, then packages the demo into an APK, which its emulator
jobs install and run (the top of this file says what they observe; MobilePC
is run the same way with a second display). **Nothing has run on a physical
device yet.** Everything here is compiled in CI against the real NDK, and the
Java against `android.jar`, so the code is type-checked continuously — but
treat the runtime behaviour this file describes beyond what the emulator jobs
check as designed and reviewed, not as observed. `packaging/`
holds the manifest, the Gradle scaffolding and the sysroot's vcpkg manifest.

## Still to come (phases 2–3, investigation §7)

A real APK build (the blocker for everything below, since nothing can be
observed until then), clipboard
images/files **copying** (pasting is done — it needs an app-declared
`ContentProvider`, see above), and PDF. **Video is on** (see Video above). **Audio is
on**: its backend is miniaudio, which is vendored rather than waiting on the
sysroot and speaks AAudio (with OpenSL ES beneath
it) natively — both runtime-linked, so there is nothing extra to link. Only
the optional codec libraries are missing from a minimal sysroot, which costs
formats rather than the backend. Playback needs no manifest permission;
capture needs `RECORD_AUDIO`. Like everything else here it is compiled, not
observed — the CI syntax check now builds the whole
`MINIAUDIO_IMPLEMENTATION` for aarch64.
