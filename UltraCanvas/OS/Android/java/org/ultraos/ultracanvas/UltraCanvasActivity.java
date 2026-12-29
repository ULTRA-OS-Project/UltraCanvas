// OS/Android/java/org/ultraos/ultracanvas/UltraCanvasActivity.java
// The Java half of the Android backend.
//
// NativeActivity alone cannot host anything that needs a real Activity on the
// Java UI thread - AlertDialog, the Storage Access Framework's
// startActivityForResult/onActivityResult, an InputConnection for full IME,
// and the answer to a runtime permission request.
// This subclass supplies those, and the C++ side calls into it over JNI.
//
// Declare it in the manifest INSTEAD of android.app.NativeActivity:
//
//   <activity android:name="org.ultraos.ultracanvas.UltraCanvasActivity"
//             android:configChanges="orientation|screenSize|screenLayout|keyboardHidden|density">
//       <meta-data android:name="android.app.lib_name" android:value="YourAppLib"/>
//   </activity>
//
// It also carries desktop mode's Java half (UltraCanvasAndroidDesktop): a
// Presentation on an external display whose surface the desktop is drawn
// into, and the mouse captured while it shows (see DESKTOP MODE below).
//
// It is OPTIONAL: with a plain NativeActivity the C++ side finds no bridge
// methods and every dialog falls back to its "cancelled" stub, so an app that
// never opens a native dialog needs no Java at all.
//
// Version: 1.8.0 - files another app opens with this one or shares with it (ACTION_VIEW, ACTION_SEND):
//                  copied into the cache and reported (nativeOnOpenFiles); openAppSettings; a
//                  picked document without an extension gets its type's
// Version: 1.7.0 - the answer to the gallery's question (PhotoLibrary.perform)
// Version: 1.6.0 - getPhotoLibrary: the phone's gallery (PhotoLibrary.java), for UltraCanvasPhotoLibrary
// Version: 1.5.0 - openUrl: an address in the app the system has for it (ACTION_VIEW), for
//                  UltraCanvas::OpenURL
// Version: 1.4.0 - the soft keyboard's height is measured and reported (nativeOnKeyboardHeight):
//                  the native side lays its windows out above the keyboard
// Version: 1.3.0 - shared storage: hasAllFilesAccess, openAllFilesAccessSettings,
//                  getSharedStoragePath (a file manager's access to every file)
// Version: 1.2.0 - immersive: the system bars no longer cover the app's top and bottom
// Version: 1.1.0
// Author: UltraCanvas Framework

package org.ultraos.ultracanvas;

import android.app.AlertDialog;
import android.app.NativeActivity;
import android.app.Presentation;
import android.content.ClipData;
import android.content.ClipboardManager;
import android.content.DialogInterface;
import android.content.Intent;
import android.content.pm.ActivityInfo;
import android.content.pm.PackageManager;
import android.graphics.Rect;
import android.hardware.display.DisplayManager;
import android.os.Bundle;
import android.view.Display;
import android.view.InputDevice;
import android.view.MotionEvent;
import android.view.SurfaceHolder;
import android.view.SurfaceView;
import android.util.DisplayMetrics;
import android.database.Cursor;
import android.net.Uri;
import android.provider.OpenableColumns;

import android.content.Context;
import android.text.InputType;
import android.view.KeyEvent;
import android.view.View;
import android.view.ViewGroup;
import android.view.inputmethod.BaseInputConnection;
import android.view.inputmethod.EditorInfo;
import android.view.inputmethod.InputConnection;
import android.view.inputmethod.InputMethodManager;
import android.view.ViewTreeObserver;
import android.view.WindowInsets;
import android.view.WindowManager;
import android.widget.EditText;
import android.widget.FrameLayout;

import java.io.File;
import java.io.FileOutputStream;
import java.io.InputStream;
import java.io.OutputStream;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;

public class UltraCanvasActivity extends NativeActivity {

    // Result codes - keep in sync with AndroidDialogs::JavaResult (C++).
    private static final int RESULT_CANCEL = 0;
    private static final int RESULT_POSITIVE = 1;
    private static final int RESULT_NEGATIVE = 2;
    private static final int RESULT_NEUTRAL = 3;

    // Icon hints - keep in sync with AndroidDialogs::JavaIcon (C++).
    private static final int ICON_NONE = 0;
    private static final int ICON_INFO = 1;
    private static final int ICON_ALERT = 2;

    /**
     * Show a modal AlertDialog. Called from the native (glue) thread, which
     * blocks until exactly one result comes back through nativeOnDialogResult
     * - so every path out of the dialog, including the back button, MUST
     * deliver one. Returns immediately; the dialog itself is built on the UI
     * thread.
     *
     * A null button label omits that button.
     */
    public void showMessageDialog(final int requestId, final String title,
                                  final String message, final int icon,
                                  final String positive, final String negative,
                                  final String neutral) {
        runOnUiThread(new Runnable() {
            @Override
            public void run() {
                // One result per request, whichever way the dialog ends.
                final boolean[] delivered = { false };

                DialogInterface.OnClickListener onClick =
                        new DialogInterface.OnClickListener() {
                            @Override
                            public void onClick(DialogInterface dialog, int which) {
                                int result = RESULT_CANCEL;
                                if (which == DialogInterface.BUTTON_POSITIVE) {
                                    result = RESULT_POSITIVE;
                                } else if (which == DialogInterface.BUTTON_NEGATIVE) {
                                    result = RESULT_NEGATIVE;
                                } else if (which == DialogInterface.BUTTON_NEUTRAL) {
                                    result = RESULT_NEUTRAL;
                                }
                                if (!delivered[0]) {
                                    delivered[0] = true;
                                    nativeOnDialogResult(requestId, result, null);
                                }
                            }
                        };

                AlertDialog.Builder builder =
                        new AlertDialog.Builder(UltraCanvasActivity.this);
                builder.setTitle(title);
                builder.setMessage(message);
                if (icon == ICON_INFO) {
                    builder.setIcon(android.R.drawable.ic_dialog_info);
                } else if (icon == ICON_ALERT) {
                    builder.setIcon(android.R.drawable.ic_dialog_alert);
                }
                if (positive != null) builder.setPositiveButton(positive, onClick);
                if (negative != null) builder.setNegativeButton(negative, onClick);
                if (neutral != null) builder.setNeutralButton(neutral, onClick);

                // Covers the back button and any other dismissal: if no button
                // listener fired, the native thread still gets its one result
                // instead of waiting forever.
                builder.setOnDismissListener(new DialogInterface.OnDismissListener() {
                    @Override
                    public void onDismiss(DialogInterface dialog) {
                        if (!delivered[0]) {
                            delivered[0] = true;
                            nativeOnDialogResult(requestId, RESULT_CANCEL, null);
                        }
                    }
                });

                try {
                    builder.show();
                } catch (Throwable t) {
                    // Activity finishing / bad window token: never leave the
                    // native thread pumping for a result that cannot arrive.
                    if (!delivered[0]) {
                        delivered[0] = true;
                        nativeOnDialogResult(requestId, RESULT_CANCEL, null);
                    }
                }
            }
        });
    }

    /**
     * Show a modal text-input AlertDialog and deliver what the user typed.
     * Called from the native (glue) thread, which blocks until exactly one
     * result arrives - so, exactly as in showMessageDialog, every way out of
     * this dialog has to deliver one.
     *
     * Only RESULT_POSITIVE carries a value; every other outcome delivers null,
     * so a cancelled dialog can never be mistaken for a deliberately empty
     * string. Buttons use the platform's own OK/Cancel strings, which are
     * localised for the user's device.
     */
    public void showInputDialog(final int requestId, final String title,
                                final String prompt, final String defaultValue,
                                final boolean password) {
        runOnUiThread(new Runnable() {
            @Override
            public void run() {
                final boolean[] delivered = { false };

                final EditText input = new EditText(UltraCanvasActivity.this);
                input.setSingleLine(true);
                input.setInputType(password
                        ? (InputType.TYPE_CLASS_TEXT | InputType.TYPE_TEXT_VARIATION_PASSWORD)
                        : InputType.TYPE_CLASS_TEXT);
                if (defaultValue != null) {
                    input.setText(defaultValue);
                    // Caret after the text, not before it: the common case is
                    // editing a suggested name, not replacing it.
                    input.setSelection(input.getText().length());
                }

                // An EditText handed straight to setView sits flush against the
                // dialog's edges; the platform insets its own.
                final int inset =
                        (int) (getResources().getDisplayMetrics().density * 20);
                FrameLayout container = new FrameLayout(UltraCanvasActivity.this);
                FrameLayout.LayoutParams lp = new FrameLayout.LayoutParams(
                        FrameLayout.LayoutParams.MATCH_PARENT,
                        FrameLayout.LayoutParams.WRAP_CONTENT);
                lp.leftMargin = inset;
                lp.rightMargin = inset;
                container.addView(input, lp);

                DialogInterface.OnClickListener onClick =
                        new DialogInterface.OnClickListener() {
                            @Override
                            public void onClick(DialogInterface dialog, int which) {
                                if (delivered[0]) return;
                                delivered[0] = true;
                                if (which == DialogInterface.BUTTON_POSITIVE) {
                                    nativeOnDialogResult(requestId, RESULT_POSITIVE,
                                                         input.getText().toString());
                                } else {
                                    nativeOnDialogResult(requestId, RESULT_CANCEL, null);
                                }
                            }
                        };

                AlertDialog.Builder builder =
                        new AlertDialog.Builder(UltraCanvasActivity.this);
                builder.setTitle(title);
                if (prompt != null && prompt.length() > 0) {
                    builder.setMessage(prompt);
                }
                builder.setView(container);
                builder.setPositiveButton(getString(android.R.string.ok), onClick);
                builder.setNegativeButton(getString(android.R.string.cancel), onClick);

                builder.setOnDismissListener(new DialogInterface.OnDismissListener() {
                    @Override
                    public void onDismiss(DialogInterface dialog) {
                        if (!delivered[0]) {
                            delivered[0] = true;
                            nativeOnDialogResult(requestId, RESULT_CANCEL, null);
                        }
                    }
                });

                try {
                    AlertDialog dialog = builder.create();
                    // Raise the soft keyboard with the dialog. Without this the
                    // user has to tap the field before they can type, which on a
                    // phone reads as a broken dialog rather than a choice.
                    if (dialog.getWindow() != null) {
                        dialog.getWindow().setSoftInputMode(
                                WindowManager.LayoutParams.SOFT_INPUT_STATE_VISIBLE);
                    }
                    input.requestFocus();
                    dialog.show();
                } catch (Throwable t) {
                    if (!delivered[0]) {
                        delivered[0] = true;
                        nativeOnDialogResult(requestId, RESULT_CANCEL, null);
                    }
                }
            }
        });
    }

    // ===== FILE PICKING (Storage Access Framework) =====

    // The request currently awaiting onActivityResult, or 0 when idle.
    private int pendingPickRequestId = 0;

    /**
     * Launch the system document picker. Called from the native (glue) thread,
     * which blocks until nativeOnDialogResult arrives.
     *
     * mimeTypesCsv narrows the picker ("image/png,image/jpeg"); empty means
     * everything. On success the value is the newline-separated list of cache
     * file paths the documents were copied to - see copyToCache for why the
     * caller gets a real path rather than a content:// URI.
     */
    public void showOpenDocument(final int requestId, final String mimeTypesCsv,
                                 final boolean allowMultiple) {
        runOnUiThread(new Runnable() {
            @Override
            public void run() {
                try {
                    Intent intent = new Intent(Intent.ACTION_OPEN_DOCUMENT);
                    intent.addCategory(Intent.CATEGORY_OPENABLE);
                    intent.setType("*/*");
                    if (mimeTypesCsv != null && mimeTypesCsv.length() > 0) {
                        intent.putExtra(Intent.EXTRA_MIME_TYPES, mimeTypesCsv.split(","));
                    }
                    if (allowMultiple) {
                        intent.putExtra(Intent.EXTRA_ALLOW_MULTIPLE, true);
                    }
                    pendingPickRequestId = requestId;
                    startActivityForResult(intent, requestId);
                } catch (Throwable t) {
                    // No picker installed, or the activity is finishing. Never
                    // leave the native thread pumping for a result.
                    pendingPickRequestId = 0;
                    nativeOnDialogResult(requestId, RESULT_CANCEL, null);
                }
            }
        });
    }

    /**
     * Launch the system "create document" picker and write `content` to
     * whatever the user chooses. Called from the native (glue) thread, which
     * blocks until nativeOnDialogResult arrives.
     *
     * The bytes come in up front because SAF has no path to hand back: the new
     * document is reachable only through its content:// URI and this app's
     * ContentResolver, so the write has to happen on this side.
     */
    public void showSaveDocument(final int requestId, final String mimeType,
                                 final String suggestedName, final byte[] content) {
        runOnUiThread(new Runnable() {
            @Override
            public void run() {
                try {
                    Intent intent = new Intent(Intent.ACTION_CREATE_DOCUMENT);
                    intent.addCategory(Intent.CATEGORY_OPENABLE);
                    intent.setType(mimeType != null && mimeType.length() > 0
                                   ? mimeType : "application/octet-stream");
                    if (suggestedName != null && suggestedName.length() > 0) {
                        intent.putExtra(Intent.EXTRA_TITLE, suggestedName);
                    }
                    pendingPickRequestId = requestId;
                    pendingSaveContent = content;
                    startActivityForResult(intent, requestId);
                } catch (Throwable t) {
                    pendingPickRequestId = 0;
                    pendingSaveContent = null;
                    nativeOnDialogResult(requestId, RESULT_CANCEL, null);
                }
            }
        });
    }

    // Non-null exactly while a showSaveDocument request is outstanding, which
    // is also how onActivityResult tells a save from an open.
    private byte[] pendingSaveContent;

    @Override
    protected void onActivityResult(int requestCode, int resultCode, Intent data) {
        if (photoLibrary != null && photoLibrary.onActivityResult(requestCode, resultCode)) return;
        if (requestCode != pendingPickRequestId || pendingPickRequestId == 0) {
            super.onActivityResult(requestCode, resultCode, data);
            return;
        }
        final int requestId = pendingPickRequestId;
        final byte[] saveContent = pendingSaveContent;
        pendingPickRequestId = 0;
        pendingSaveContent = null;

        if (resultCode != RESULT_OK || data == null) {
            nativeOnDialogResult(requestId, RESULT_CANCEL, null);
            return;
        }

        if (saveContent != null) {
            final Uri target = data.getData();
            if (target == null) {
                nativeOnDialogResult(requestId, RESULT_CANCEL, null);
                return;
            }
            // Writing can be slow (a large document, a cloud provider), so it
            // stays off the UI thread. The native thread is parked in its pump
            // regardless.
            new Thread(new Runnable() {
                @Override
                public void run() {
                    boolean ok = writeToUri(target, saveContent);
                    nativeOnDialogResult(requestId,
                                         ok ? RESULT_POSITIVE : RESULT_CANCEL,
                                         ok ? displayNameOf(target) : null);
                }
            }, "UltraCanvas-SAF-save").start();
            return;
        }

        final ArrayList<Uri> uris = new ArrayList<Uri>();
        ClipData clip = data.getClipData();
        if (clip != null) {
            for (int i = 0; i < clip.getItemCount(); i++) {
                Uri uri = clip.getItemAt(i).getUri();
                if (uri != null) uris.add(uri);
            }
        } else if (data.getData() != null) {
            uris.add(data.getData());
        }

        if (uris.isEmpty()) {
            nativeOnDialogResult(requestId, RESULT_CANCEL, null);
            return;
        }

        // Copying can be slow (a large document, a cloud provider streaming it
        // in) and must not run on the UI thread. The native thread is parked in
        // its pump either way, so it costs nothing to take our time here.
        new Thread(new Runnable() {
            @Override
            public void run() {
                StringBuilder paths = new StringBuilder();
                for (Uri uri : uris) {
                    String path = copyToCache(uri);
                    if (path == null) continue;   // skip what we cannot read
                    if (paths.length() > 0) paths.append('\n');
                    paths.append(path);
                }
                if (paths.length() == 0) {
                    nativeOnDialogResult(requestId, RESULT_CANCEL, null);
                } else {
                    nativeOnDialogResult(requestId, RESULT_POSITIVE, paths.toString());
                }
            }
        }, "UltraCanvas-SAF-copy").start();
    }

    /**
     * Copy a picked document into the app cache and return its absolute path,
     * or null if it could not be read.
     *
     * The framework's file API is path-based (callers fopen what the dialog
     * returns), while SAF hands out content:// URIs that no POSIX call can
     * open. Copying is the one approach that works for every provider,
     * including those streaming from the network with no underlying file.
     * The cost is a copy, and edits land in the cache copy rather than the
     * original document - which is why only *opening* goes through here.
     */
    // ===== CLIPBOARD (content:// items) =====
    //
    // The C++ backend talks to ClipboardManager over JNI directly for text.
    // URI items cannot be handled that way: reading one means going through
    // this app's ContentResolver, and the framework's API is path-based. So
    // the same copy-to-cache treatment the document picker uses applies here,
    // and for the same reason - a content:// URI is not openable by any POSIX
    // call, and some providers stream from the network with no file behind
    // them at all.
    //
    // Consequence, identical to the picker's: the caller reads a snapshot.
    // Writing to the returned path does not reach the original document.

    /**
     * Copy every content:// item on the clipboard into the app cache and
     * return their paths, newline-separated. Returns null when the clipboard
     * holds no URI items, or cannot be read at all - which on Android 10+
     * includes every read taken while this app does not have input focus.
     */
    public String getClipboardUriPaths() {
        try {
            ClipboardManager manager =
                    (ClipboardManager) getSystemService(Context.CLIPBOARD_SERVICE);
            if (manager == null || !manager.hasPrimaryClip()) return null;
            ClipData clip = manager.getPrimaryClip();
            if (clip == null) return null;

            StringBuilder paths = new StringBuilder();
            for (int i = 0; i < clip.getItemCount(); i++) {
                Uri uri = clip.getItemAt(i).getUri();
                if (uri == null) continue;          // a text item among URIs
                String path = copyToCache(uri);
                if (path == null) continue;         // unreadable provider
                if (paths.length() > 0) paths.append('\n');
                paths.append(path);
            }
            return paths.length() > 0 ? paths.toString() : null;
        } catch (Throwable t) {
            return null;
        }
    }

    /**
     * MIME type the clipboard advertises for its first item, or null. Used to
     * tell "an image was copied" from "a file was copied" before paying for
     * the copy in getClipboardUriPaths.
     */
    public String getClipboardMimeType() {
        try {
            ClipboardManager manager =
                    (ClipboardManager) getSystemService(Context.CLIPBOARD_SERVICE);
            if (manager == null || !manager.hasPrimaryClip()) return null;
            ClipData clip = manager.getPrimaryClip();
            if (clip == null || clip.getDescription() == null) return null;
            if (clip.getDescription().getMimeTypeCount() < 1) return null;
            return clip.getDescription().getMimeType(0);
        } catch (Throwable t) {
            return null;
        }
    }

    // Synchronized: the files another app hands over are copied on a thread
    // of their own (takeFilesOf), and a name is chosen by looking which are
    // there.
    private synchronized String copyToCache(Uri uri) {
        InputStream in = null;
        OutputStream out = null;
        try {
            File dir = new File(getCacheDir(), "ultracanvas-picked");
            if (!dir.isDirectory() && !dir.mkdirs()) return null;

            File target = new File(dir, uniqueName(dir, withExtension(displayNameOf(uri), uri)));
            in = getContentResolver().openInputStream(uri);
            if (in == null) return null;
            out = new FileOutputStream(target);

            byte[] buffer = new byte[64 * 1024];
            int read;
            while ((read = in.read(buffer)) > 0) {
                out.write(buffer, 0, read);
            }
            out.flush();
            return target.getAbsolutePath();
        } catch (Throwable t) {
            return null;
        } finally {
            closeQuietly(in);
            closeQuietly(out);
        }
    }

    /**
     * Write bytes to a document the user just created. Returns false if any
     * part of it failed, so the caller never reports a save that did not
     * happen.
     */
    private boolean writeToUri(Uri uri, byte[] content) {
        OutputStream out = null;
        try {
            out = getContentResolver().openOutputStream(uri, "wt");
            if (out == null) return false;
            out.write(content);
            out.flush();
            return true;
        } catch (Throwable t) {
            return false;
        } finally {
            // The provider only sees the document as complete once the stream
            // is closed, so a failure to close is a failed save.
            if (out != null) {
                try {
                    out.close();
                } catch (Throwable t) {
                    return false;
                }
            }
        }
    }

    /** The document's user-visible name, sanitised into a safe file name. */
    private String displayNameOf(Uri uri) {
        String name = null;
        Cursor cursor = null;
        try {
            cursor = getContentResolver().query(uri, null, null, null, null);
            if (cursor != null && cursor.moveToFirst()) {
                int column = cursor.getColumnIndex(OpenableColumns.DISPLAY_NAME);
                if (column >= 0) name = cursor.getString(column);
            }
        } catch (Throwable t) {
            // fall through to the default below
        } finally {
            if (cursor != null) {
                try { cursor.close(); } catch (Throwable ignored) { }
            }
        }
        if (name == null || name.length() == 0) name = "document";
        // '/' would escape the cache dir and '\n' would break the path list
        // the native side splits on.
        return name.replace('/', '_').replace('\\', '_')
                   .replace('\n', '_').replace('\r', '_');
    }

    /**
     * A provider may call a picture "1000000033": the extension its type has
     * goes behind a name without one, as the native side tells formats by it.
     */
    private String withExtension(String name, Uri uri) {
        if (name.lastIndexOf('.') > 0) return name;
        try {
            String type = getContentResolver().getType(uri);
            String extension = type == null ? null
                    : android.webkit.MimeTypeMap.getSingleton().getExtensionFromMimeType(type);
            return extension == null ? name : name + "." + extension;
        } catch (Throwable t) {
            return name;
        }
    }

    /** "notes.txt" -> "notes-2.txt" when the cache already holds that name. */
    private String uniqueName(File dir, String name) {
        if (!new File(dir, name).exists()) return name;
        String stem = name;
        String extension = "";
        int dot = name.lastIndexOf('.');
        if (dot > 0) {
            stem = name.substring(0, dot);
            extension = name.substring(dot);
        }
        for (int i = 2; i < 1000; i++) {
            String candidate = stem + "-" + i + extension;
            if (!new File(dir, candidate).exists()) return candidate;
        }
        return name;
    }

    private static void closeQuietly(java.io.Closeable c) {
        if (c == null) return;
        try { c.close(); } catch (Throwable ignored) { }
    }

    // ===== RUNTIME PERMISSIONS =====

    // Offset that keeps permission request codes clear of anything else the
    // activity may request; requestPermissions takes the low 16 bits only.
    private static final int PERMISSION_REQUEST_BASE = 0x4000;
    // UI thread only: request code -> the native side's request id, which
    // may outgrow the request code's 14 bits in a long-running app.
    private final android.util.SparseIntArray permissionRequests =
            new android.util.SparseIntArray();
    private int nextPermissionCode;

    /**
     * Open an address in the app the system has for it - the browser for a
     * web page (UltraCanvas::OpenURL, OpenURLAndroid on the native side).
     * Called from the native glue thread; the activity is started on the UI
     * thread. No app for it, or an address Android will not take, opens
     * nothing.
     */
    public void openUrl(final String url) {
        runOnUiThread(new Runnable() {
            @Override
            public void run() {
                try {
                    Intent intent = new Intent(Intent.ACTION_VIEW, Uri.parse(url));
                    intent.addCategory(Intent.CATEGORY_BROWSABLE);
                    startActivity(intent);
                } catch (android.content.ActivityNotFoundException e) {
                    android.util.Log.w("UltraCanvas", "no app opens " + url);
                } catch (RuntimeException e) {
                    android.util.Log.w("UltraCanvas", "openUrl: " + e);
                }
            }
        });
    }

    /**
     * This app's page in Android's settings, where its permissions are
     * (UltraCanvas::OpenAppSettings). Any thread.
     */
    public boolean openAppSettings() {
        try {
            startActivity(new Intent(android.provider.Settings.ACTION_APPLICATION_DETAILS_SETTINGS,
                                     Uri.fromParts("package", getPackageName(), null)));
            return true;
        } catch (RuntimeException e) {
            android.util.Log.w("UltraCanvas", "openAppSettings: " + e);
            return false;
        }
    }

    // ===== FILES FROM ANOTHER APP =====
    //
    // An app whose manifest has an intent filter for them (ACTION_VIEW,
    // ACTION_SEND, ACTION_SEND_MULTIPLE with a data type) is offered in the
    // "Open with" and share sheets. The content:// addresses it is started
    // with mean nothing to the native side, and the right to read them ends
    // with this activity: each is copied into the cache, as a picked document
    // is, and the copies' paths go to
    // UltraCanvasApplicationBase::DeliverOpenFiles.

    @Override
    protected void onNewIntent(Intent intent) {
        super.onNewIntent(intent);
        setIntent(intent);
        takeFilesOf(intent);
    }

    @SuppressWarnings("deprecation")   // getParcelableExtra without a class: up to API 32 the only one
    private void takeFilesOf(Intent intent) {
        if (intent == null) return;
        // Brought back from the list of recent apps with the intent of its
        // first start: those files were seen to then.
        if ((intent.getFlags() & Intent.FLAG_ACTIVITY_LAUNCHED_FROM_HISTORY) != 0) return;
        final ArrayList<Uri> files = new ArrayList<Uri>();
        try {
            String action = intent.getAction();
            if (Intent.ACTION_VIEW.equals(action)) {
                files.add(intent.getData());
            } else if (Intent.ACTION_SEND.equals(action)) {
                files.add((Uri) intent.getParcelableExtra(Intent.EXTRA_STREAM));
            } else if (Intent.ACTION_SEND_MULTIPLE.equals(action)) {
                ArrayList<Uri> several = intent.getParcelableArrayListExtra(Intent.EXTRA_STREAM);
                if (several != null) files.addAll(several);
            }
        } catch (RuntimeException e) {
            android.util.Log.w("UltraCanvas", "the files of " + intent.getAction() + ": " + e);
        }
        // Another app's content only. A file:// path would be opened with
        // this app's rights, which the app that names it does not have.
        for (int i = files.size() - 1; i >= 0; i--) {
            Uri file = files.get(i);
            if (file == null || !"content".equals(file.getScheme())) files.remove(i);
        }
        if (files.isEmpty()) return;
        // Off the UI thread: the provider may have to fetch a photo first.
        new Thread(new Runnable() {
            @Override
            public void run() {
                StringBuilder paths = new StringBuilder();
                for (Uri file : files) {
                    String path = copyToCache(file);
                    if (path == null) {
                        android.util.Log.w("UltraCanvas", "cannot read " + file);
                        continue;
                    }
                    if (paths.length() > 0) paths.append('\n');
                    paths.append(path);
                }
                if (paths.length() == 0) return;
                try {
                    nativeOnOpenFiles(paths.toString());
                } catch (UnsatisfiedLinkError e) {
                    // A library without the entry point: nothing to tell.
                }
            }
        }, "UltraCanvasOpenFiles").start();
    }

    /**
     * Ask for one runtime permission (CAMERA, RECORD_AUDIO, ...). Called from
     * the native glue thread; the answer goes back through
     * nativeOnPermissionResult with the same request id. Implemented by
     * UltraCanvasAndroidPermissions.cpp.
     */
    public void requestPermissionAsync(final String permission, final int requestId) {
        runOnUiThread(new Runnable() {
            @Override
            public void run() {
                if (checkSelfPermission(permission) == PackageManager.PERMISSION_GRANTED) {
                    nativeOnPermissionResult(requestId, true);
                    return;
                }
                int code = PERMISSION_REQUEST_BASE + (nextPermissionCode++ & 0x3FFF);
                permissionRequests.put(code, requestId);
                requestPermissions(new String[] { permission }, code);
            }
        });
    }

    @Override
    public void onRequestPermissionsResult(int requestCode, String[] permissions,
                                           int[] grantResults) {
        if (photoLibrary != null && photoLibrary.onPermissionsResult(requestCode)) return;
        int index = permissionRequests.indexOfKey(requestCode);
        if (index < 0) {
            super.onRequestPermissionsResult(requestCode, permissions, grantResults);
            return;
        }
        int requestId = permissionRequests.valueAt(index);
        permissionRequests.removeAt(index);
        // An empty result means the request was interrupted (the activity
        // went away): that is a refusal, not silence, so the caller hears it.
        boolean granted = grantResults != null && grantResults.length > 0
                && grantResults[0] == PackageManager.PERMISSION_GRANTED;
        nativeOnPermissionResult(requestId, granted);
    }

    // The phone's gallery, made the first time it is asked for.
    private PhotoLibrary photoLibrary;

    /**
     * The phone's photos and videos. Called from the native glue thread by
     * UltraCanvasAndroidPhotoLibrary.cpp.
     */
    public synchronized PhotoLibrary getPhotoLibrary() {
        if (photoLibrary == null) photoLibrary = new PhotoLibrary(this);
        return photoLibrary;
    }

    /**
     * The display's clockwise rotation from the device's natural orientation,
     * in degrees - what a camera frame needs, with the sensor's orientation,
     * to come out upright.
     */
    @SuppressWarnings("deprecation")
    public int getDisplayRotationDegrees() {
        try {
            return getWindowManager().getDefaultDisplay().getRotation() * 90;
        } catch (Throwable t) {
            return 0;
        }
    }

    // ===== SHARED STORAGE =====

    /**
     * Whether the app may read and write every file on the shared storage
     * (/storage/emulated/0) by path, as a file manager must. From Android 11
     * that is "All files access" (MANAGE_EXTERNAL_STORAGE), which the user
     * switches on in Settings; before, the storage runtime permission.
     * Implemented for UltraCanvasAndroidPermissions.cpp; any thread.
     */
    public boolean hasAllFilesAccess() {
        try {
            if (android.os.Build.VERSION.SDK_INT >= 30) {
                return android.os.Environment.isExternalStorageManager();
            }
            return checkSelfPermission(android.Manifest.permission.WRITE_EXTERNAL_STORAGE)
                    == PackageManager.PERMISSION_GRANTED;
        } catch (Throwable t) {
            return false;
        }
    }

    /**
     * Android 11 and later: opens Settings at this app's "All files access"
     * switch - or the list of every app's, where a device has no page per
     * app. There is no answer to wait for: the user comes back, and
     * hasAllFilesAccess says what they chose. False before Android 11, where
     * the storage permission is asked for instead (requestPermissionAsync).
     */
    public boolean openAllFilesAccessSettings() {
        if (android.os.Build.VERSION.SDK_INT < 30) return false;
        runOnUiThread(new Runnable() {
            @Override
            public void run() {
                try {
                    startActivity(new Intent(
                            android.provider.Settings.ACTION_MANAGE_APP_ALL_FILES_ACCESS_PERMISSION,
                            Uri.parse("package:" + getPackageName())));
                } catch (Throwable t) {
                    try {
                        startActivity(new Intent(
                                android.provider.Settings.ACTION_MANAGE_ALL_FILES_ACCESS_PERMISSION));
                    } catch (Throwable ignored) {
                        // No Settings page for it on this device: nothing to open.
                    }
                }
            }
        });
        return true;
    }

    /** The shared storage's top folder (/storage/emulated/0 on most devices), "" when unknown. */
    @SuppressWarnings("deprecation")
    public String getSharedStoragePath() {
        try {
            return android.os.Environment.getExternalStorageDirectory().getAbsolutePath();
        } catch (Throwable t) {
            return "";
        }
    }

    // ===== DISPLAY ROTATION =====

    // Reports every turn of the display to the native side, which the camera
    // preview reads from its own thread. A listener rather than
    // onConfigurationChanged: a 180-degree flip (landscape to the other
    // landscape) changes no configuration and would go unnoticed.
    private DisplayManager.DisplayListener displayListener;

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        loadLibraryForJni();
        super.onCreate(savedInstanceState);   // starts android_main
        // Not again when Android builds the activity a second time
        if (savedInstanceState == null) takeFilesOf(getIntent());
        hideSystemBars();
        watchKeyboardHeight();
        reportDisplayRotation();
        DisplayManager displays = (DisplayManager) getSystemService(Context.DISPLAY_SERVICE);
        if (displays == null) return;
        displayListener = new DisplayManager.DisplayListener() {
            @Override
            public void onDisplayAdded(int displayId) {
                if (desktopMode) updateExternalDisplay();
            }

            @Override
            public void onDisplayRemoved(int displayId) {
                if (desktopMode) updateExternalDisplay();
            }

            @Override
            public void onDisplayChanged(int displayId) {
                if (displayId == Display.DEFAULT_DISPLAY) reportDisplayRotation();
            }
        };
        displays.registerDisplayListener(displayListener, null);   // on this (UI) thread
    }

    // ===== SYSTEM BARS =====

    // NativeActivity hands the native side a surface the size of the whole
    // window, and the window spans the display: the status bar and the
    // navigation bar were drawn over the app's top and bottom rows, and a
    // tap there went to the bar (the emulator test's tap on the demo's
    // filter field, 24 px from the top, never arrived). Sticky immersive
    // mode hides both bars, so the window is the app's alone; a swipe from
    // the edge shows them over it for a moment. Kept the deprecated flags
    // rather than WindowInsetsController: they work on every level from
    // the APK's minimum (28) up. Applied again on each focus gain - a
    // dialog or the keyboard can bring the bars back.
    @SuppressWarnings("deprecation")
    private void hideSystemBars() {
        getWindow().getDecorView().setSystemUiVisibility(
                View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY
                | View.SYSTEM_UI_FLAG_LAYOUT_STABLE
                | View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION
                | View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN
                | View.SYSTEM_UI_FLAG_HIDE_NAVIGATION
                | View.SYSTEM_UI_FLAG_FULLSCREEN);
    }

    @Override
    public void onWindowFocusChanged(boolean hasFocus) {
        super.onWindowFocusChanged(hasFocus);
        if (hasFocus) hideSystemBars();
        // A focus loss ends a pointer capture; it is asked for again.
        if (hasFocus && pointerCaptureWanted) applyPointerCapture();
    }

    // ===== THE SOFT KEYBOARD'S HEIGHT =====
    //
    // The window is immersive (above), and the system does not shrink a
    // window laid out under the system bars when the keyboard comes up: it
    // draws the keyboard over the window's bottom, and a field there - a
    // messenger's composer - disappeared under it while it was typed in.
    // The keyboard is measured instead, each time the window's insets or
    // layout change, and its height reported to the native side, which lays
    // its windows out in the part of the screen above it
    // (UltraCanvasAndroidApplication::SetKeyboardHeightFromJava).

    // UI thread only. -1 until the first report.
    private int reportedKeyboardHeight = -1;

    private void watchKeyboardHeight() {
        final View decor = getWindow().getDecorView();
        // Insets change as the keyboard comes and goes, with no layout pass
        // when nothing in the window resizes - which is the case here.
        decor.setOnApplyWindowInsetsListener(new View.OnApplyWindowInsetsListener() {
            @Override
            public WindowInsets onApplyWindowInsets(View view, WindowInsets insets) {
                WindowInsets result = view.onApplyWindowInsets(insets);   // the default handling
                reportKeyboardHeight(keyboardHeightOf(view, insets));
                return result;
            }
        });
        // And after every layout pass (before API 30 the visible frame is
        // the only measure, and it is settled only then).
        decor.getViewTreeObserver().addOnGlobalLayoutListener(
                new ViewTreeObserver.OnGlobalLayoutListener() {
                    @Override
                    public void onGlobalLayout() {
                        reportKeyboardHeight(keyboardHeightOf(decor, decor.getRootWindowInsets()));
                    }
                });
    }

    /** How many pixels of the window's bottom the keyboard covers; 0 while it is down. */
    private static int keyboardHeightOf(View decor, WindowInsets insets) {
        if (android.os.Build.VERSION.SDK_INT >= 30) {
            if (insets == null) return 0;
            return Math.max(0, insets.getInsets(WindowInsets.Type.ime()).bottom);
        }
        // Before API 30: the window's part the user can see ends where the
        // keyboard begins. A navigation bar the system shows for a moment
        // (a swipe from the edge) is not a keyboard: so little is ignored.
        Rect visible = new Rect();
        decor.getWindowVisibleDisplayFrame(visible);
        int height = decor.getHeight() - visible.bottom;
        return height < decor.getHeight() / 8 ? 0 : height;
    }

    private void reportKeyboardHeight(int height) {
        if (height == reportedKeyboardHeight) return;
        reportedKeyboardHeight = height;
        try {
            nativeOnKeyboardHeight(height);
        } catch (UnsatisfiedLinkError e) {
            // A library without the entry point: the keyboard covers the
            // window's bottom, as before.
        }
    }

    // ===== DESKTOP MODE: AN EXTERNAL DISPLAY, AND THE MOUSE CAPTURED =====
    //
    // UltraCanvasAndroidDesktop turns it on (setDesktopMode). From then on the
    // first presentation display - a monitor on a USB-C cable or dock, a TV on
    // an OEM wireless display, the emulator's simulated secondary display -
    // gets a Presentation holding a SurfaceView, and that surface is handed to
    // the native side, which draws the desktop into it. The Presentation never
    // takes the input focus: keys, the IME and a mouse stay with this
    // activity, which passes them to the desktop's focused window. While the
    // desktop is on that display a mouse is captured (requestPointerCapture on
    // the input view), so its motion moves the desktop's pointer whichever
    // display Android would have put its own pointer on.

    private boolean desktopMode;               // UI thread only
    private DesktopPresentation presentation;  // UI thread only
    private boolean pointerCaptureWanted;      // UI thread only

    /** Called over JNI (any thread) when the app turns desktop mode on or off. */
    public void setDesktopMode(final boolean on) {
        runOnUiThread(new Runnable() {
            @Override
            public void run() {
                desktopMode = on;
                if (on) updateExternalDisplay();
                else dismissPresentation();
            }
        });
    }

    /** Called over JNI while the desktop moves to the external display or off it. */
    public void setPointerCaptureWanted(final boolean want) {
        runOnUiThread(new Runnable() {
            @Override
            public void run() {
                pointerCaptureWanted = want;
                applyPointerCapture();
            }
        });
    }

    /** UI thread only. */
    private void applyPointerCapture() {
        InputView view = ensureInputView();
        if (view == null) return;
        if (pointerCaptureWanted) {
            if (!view.hasFocus()) view.requestFocus();
            if (!view.hasPointerCapture()) view.requestPointerCapture();
        } else if (view.hasPointerCapture()) {
            view.releasePointerCapture();
        }
    }

    /** UI thread only: a Presentation on the first presentation display, or none. */
    @SuppressWarnings("deprecation")
    private void updateExternalDisplay() {
        DisplayManager displays = (DisplayManager) getSystemService(Context.DISPLAY_SERVICE);
        if (displays == null) return;
        final int own = getWindowManager().getDefaultDisplay().getDisplayId();
        Display target = null;
        for (Display display : displays.getDisplays(DisplayManager.DISPLAY_CATEGORY_PRESENTATION)) {
            if (display.getDisplayId() != own && display.getDisplayId() != Display.DEFAULT_DISPLAY) {
                target = display;
                break;
            }
        }
        if (presentation != null && target != null
                && presentation.getDisplay().getDisplayId() == target.getDisplayId()) {
            return;   // already there
        }
        dismissPresentation();
        if (target == null) return;
        try {
            presentation = new DesktopPresentation(this, target);
            presentation.show();
            android.util.Log.i("UltraCanvas", "desktop mode: presentation on display "
                    + target.getDisplayId() + " (" + target.getName() + ")");
        } catch (WindowManager.InvalidDisplayException e) {
            presentation = null;   // gone again before it could be shown
        }
    }

    /** UI thread only. Its surface's destruction tells the native side. */
    private void dismissPresentation() {
        if (presentation == null) return;
        DesktopPresentation gone = presentation;
        presentation = null;
        gone.dismiss();
    }

    /** The external display's window: one SurfaceView, never focused. */
    private static final class DesktopPresentation extends Presentation
            implements SurfaceHolder.Callback {
        DesktopPresentation(Context outerContext, Display display) {
            super(outerContext, display);
        }

        @Override
        protected void onCreate(Bundle savedInstanceState) {
            super.onCreate(savedInstanceState);
            getWindow().addFlags(WindowManager.LayoutParams.FLAG_NOT_FOCUSABLE
                               | WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
            SurfaceView view = new SurfaceView(getContext());
            view.getHolder().addCallback(this);
            setContentView(view);
        }

        @Override
        public void surfaceCreated(SurfaceHolder holder) { }

        @Override
        @SuppressWarnings("deprecation")   // getRealMetrics: the one call from API 28 on
        public void surfaceChanged(SurfaceHolder holder, int format, int width, int height) {
            DisplayMetrics metrics = new DisplayMetrics();
            getDisplay().getRealMetrics(metrics);
            try {
                nativeOnExternalSurface(holder.getSurface(), width, height, metrics.densityDpi);
            } catch (UnsatisfiedLinkError e) {
                // The app's library has no desktop mode; nothing is drawn here.
            }
        }

        @Override
        public void surfaceDestroyed(SurfaceHolder holder) {
            try {
                nativeOnExternalSurfaceGone();
            } catch (UnsatisfiedLinkError e) {
                // As above.
            }
        }
    }

    // ===== JNI: MAKING THE native METHODS RESOLVABLE =====

    /**
     * Load the app's library through System.loadLibrary - the library
     * NativeActivity is about to load itself, found the same way
     * (android.app.lib_name, default "main").
     *
     * Without this every `native` method in this class throws
     * UnsatisfiedLinkError: NativeActivity opens its library with a plain
     * OpenNativeLibrary (dlopen) call, and ART looks native methods up only
     * in libraries loaded through System.loadLibrary / System.load. The
     * library is not loaded twice: both go through this class loader's
     * linker namespace, which hands back the handle it already has.
     */
    private void loadLibraryForJni() {
        String libName = "main";   // NativeActivity's own default
        try {
            ActivityInfo info = getPackageManager().getActivityInfo(
                    getIntent().getComponent(), PackageManager.GET_META_DATA);
            if (info.metaData != null) {
                String name = info.metaData.getString(META_DATA_LIB_NAME);
                if (name != null) libName = name;
            }
        } catch (PackageManager.NameNotFoundException e) {
            // NativeActivity fails on this with its own message; let it.
        }
        try {
            System.loadLibrary(libName);
        } catch (UnsatisfiedLinkError e) {
            android.util.Log.e("UltraCanvas", "System.loadLibrary(\"" + libName
                    + "\") failed - dialogs, the keyboard and permissions will not reach"
                    + " native code", e);
        }
    }

    /**
     * The startup self-check (UltraCanvasAndroidJni.cpp,
     * CheckJavaToNativeBridge): can this class call into native code? Called
     * by the native side, which logs the answer, so a broken bridge is one
     * logcat line instead of a crash on the first keystroke.
     */
    public boolean checkNativeBridge() {
        try {
            return nativeBridgeEcho(0x5543) == 0x5543;
        } catch (UnsatisfiedLinkError e) {
            return false;
        }
    }

    /**
     * Guarded: this is the first call into native code an activity makes, at
     * launch, and an app must not die there if its library does not export
     * the entry point - the native side then reads the rotation itself.
     */
    private void reportDisplayRotation() {
        try {
            nativeOnDisplayRotationChanged(getDisplayRotationDegrees());
        } catch (UnsatisfiedLinkError e) {
            // Native side unreachable: it falls back to querying on demand.
        }
    }

    @Override
    protected void onDestroy() {
        dismissPresentation();
        if (photoLibrary != null) photoLibrary.close();
        if (displayListener != null) {
            DisplayManager displays = (DisplayManager) getSystemService(Context.DISPLAY_SERVICE);
            if (displays != null) displays.unregisterDisplayListener(displayListener);
            displayListener = null;
        }
        super.onDestroy();
    }

    // ===== TEXT INPUT (soft keyboard + IME) =====

    private InputView inputView;
    // UI thread only. Each InputConnection remembers the session it was made
    // for; restartInput() starts a new one.
    private int inputSession;

    /**
     * Raise the soft keyboard against our input view. Called over JNI from
     * UltraCanvasAndroidApplication::ShowSoftKeyboard when a widget starts
     * text editing.
     *
     * Focus has to move to the input view for the IME to bind to its
     * InputConnection - that binding is what turns a dumb key stream into
     * autocorrect, suggestions, gesture typing and CJK composition. While it
     * holds focus the view forwards key events to the native side itself, so
     * a hardware keyboard keeps working exactly as before.
     */
    public void showKeyboard() {
        runOnUiThread(new Runnable() {
            @Override
            public void run() {
                InputView view = ensureInputView();
                if (view == null) return;
                view.requestFocus();
                InputMethodManager imm = (InputMethodManager)
                        getSystemService(Context.INPUT_METHOD_SERVICE);
                if (imm != null) imm.showSoftInput(view, 0);
            }
        });
    }

    /**
     * Start a fresh input session on the input view. Called over JNI when a
     * tap lands while a word is being composed: the native side has already
     * kept that word as typed, so the IME must drop its composition and the
     * context it read back, which describe text before the old caret.
     * Bumping the session first makes the old InputConnection ignore whatever
     * the IME still sends it - committing that word again, say.
     */
    public void restartInput() {
        runOnUiThread(new Runnable() {
            @Override
            public void run() {
                inputSession++;
                if (inputView == null) return;
                InputMethodManager imm = (InputMethodManager)
                        getSystemService(Context.INPUT_METHOD_SERVICE);
                if (imm != null) imm.restartInput(inputView);
            }
        });
    }

    /** Lower the soft keyboard and release the input view's focus. */
    public void hideKeyboard() {
        runOnUiThread(new Runnable() {
            @Override
            public void run() {
                if (inputView == null) return;
                InputMethodManager imm = (InputMethodManager)
                        getSystemService(Context.INPUT_METHOD_SERVICE);
                if (imm != null) {
                    imm.hideSoftInputFromWindow(inputView.getWindowToken(), 0);
                }
                // A captured mouse needs the view focused.
                if (!pointerCaptureWanted) inputView.clearFocus();
            }
        });
    }

    /** UI thread only. */
    private InputView ensureInputView() {
        if (inputView != null) return inputView;
        try {
            inputView = new InputView(this);
            // Zero-sized and transparent: it exists purely to own the IME
            // session, and must never cover the NativeActivity's surface.
            addContentView(inputView, new ViewGroup.LayoutParams(0, 0));
        } catch (Throwable t) {
            inputView = null;
        }
        return inputView;
    }

    /**
     * An invisible, focusable editor. NativeActivity's own surface view is not
     * an editor, so without this the IME has nothing to attach to.
     */
    private final class InputView extends View {
        InputView(Context context) {
            super(context);
            setFocusable(true);
            setFocusableInTouchMode(true);
        }

        @Override
        public boolean onCheckIsTextEditor() {
            return true;
        }

        @Override
        public InputConnection onCreateInputConnection(EditorInfo outAttrs) {
            outAttrs.inputType = InputType.TYPE_CLASS_TEXT
                               | InputType.TYPE_TEXT_FLAG_MULTI_LINE;
            // No "Done" action and no full-screen editor: the app draws its
            // own text, so the IME must not take the screen over with an
            // extract view that the user would edit instead.
            outAttrs.imeOptions = EditorInfo.IME_FLAG_NO_EXTRACT_UI
                                | EditorInfo.IME_FLAG_NO_FULLSCREEN
                                | EditorInfo.IME_ACTION_NONE;
            return new UltraCanvasInputConnection(this);
        }

        // While this view holds focus it is the one receiving key events, so
        // it has to forward them or a hardware keyboard would go dead during
        // text editing.
        @Override
        public boolean onKeyDown(int keyCode, KeyEvent event) {
            if (keyCode == KeyEvent.KEYCODE_BACK) return super.onKeyDown(keyCode, event);
            nativeOnJavaKeyEvent(true, keyCode, event.getMetaState(),
                                 event.getUnicodeChar(event.getMetaState()));
            return true;
        }

        @Override
        public boolean onKeyUp(int keyCode, KeyEvent event) {
            if (keyCode == KeyEvent.KEYCODE_BACK) return super.onKeyUp(keyCode, event);
            nativeOnJavaKeyEvent(false, keyCode, event.getMetaState(), 0);
            return true;
        }

        // Desktop mode: the captured mouse. Its motion is relative - a delta
        // per sample, the batched history included - and goes to the
        // desktop's pointer with the buttons and the wheel.
        @Override
        public boolean onCapturedPointerEvent(MotionEvent event) {
            if (!event.isFromSource(InputDevice.SOURCE_MOUSE_RELATIVE)) return false;
            float dx = 0;
            float dy = 0;
            final int history = event.getHistorySize();
            for (int i = 0; i < history; i++) {
                dx += event.getHistoricalX(i);
                dy += event.getHistoricalY(i);
            }
            dx += event.getX();
            dy += event.getY();
            try {
                nativeOnCapturedPointer(event.getActionMasked(), event.getActionButton(),
                        event.getButtonState(), dx, dy,
                        event.getAxisValue(MotionEvent.AXIS_VSCROLL),
                        event.getAxisValue(MotionEvent.AXIS_HSCROLL));
            } catch (UnsatisfiedLinkError e) {
                return false;
            }
            return true;
        }

        @Override
        public void onPointerCaptureChange(boolean hasCapture) {
            // Lost while still wanted (another window took the focus for a
            // moment): asked for again once this window has it back.
            if (!hasCapture && pointerCaptureWanted && hasWindowFocus()) {
                post(new Runnable() {
                    @Override
                    public void run() {
                        applyPointerCapture();
                    }
                });
            }
        }
    }

    /**
     * Feeds the IME's output to the native side.
     *
     * Composition crosses too: the native side shows it inline in an element
     * that draws compositions (TextComposition events) and holds it back from
     * any other until it is committed. The superclass's local Editable is
     * still kept in step, because that is what the IME reads its context back
     * from.
     */
    private final class UltraCanvasInputConnection extends BaseInputConnection {
        private final int session = inputSession;

        UltraCanvasInputConnection(View targetView) {
            // fullEditor=true keeps a local Editable, which is what lets the
            // IME read back context for autocorrect and suggestions.
            super(targetView, true);
        }

        /** A connection from before restartInput(): its edits go nowhere. */
        private boolean stale() {
            return session != inputSession;
        }

        @Override
        public boolean commitText(CharSequence text, int newCursorPosition) {
            if (stale()) return false;
            // Forwarded even when empty: an empty commit still replaces (that
            // is, removes) the text being composed.
            nativeOnCommitText(text != null ? text.toString() : "");
            return super.commitText(text, newCursorPosition);
        }

        @Override
        public boolean setComposingText(CharSequence text, int newCursorPosition) {
            if (stale()) return false;
            String composing = text != null ? text.toString() : "";
            nativeOnComposingText(composing, caretBytes(composing, newCursorPosition));
            return super.setComposingText(text, newCursorPosition);
        }

        @Override
        public boolean finishComposingText() {
            if (stale()) return false;
            nativeOnFinishComposingText();
            return super.finishComposingText();
        }

        /**
         * Re-composing text already typed - what most keyboards do when
         * backspace reaches the end of a word - is refused. The region is
         * measured in this connection's local Editable, which only knows what
         * the IME typed since the session started and not where the user has
         * since moved the caret; mirroring it natively would erase whatever
         * text precedes the native caret. Refused, the IME composes fresh
         * text at the caret instead. An empty region only ends the
         * composition, which is safe.
         */
        @Override
        public boolean setComposingRegion(int start, int end) {
            if (stale()) return false;
            if (start != end) return false;
            nativeOnFinishComposingText();
            return super.setComposingRegion(start, end);
        }

        @Override
        public boolean deleteSurroundingText(int beforeLength, int afterLength) {
            if (stale()) return false;
            nativeOnDeleteSurroundingText(beforeLength, afterLength);
            return super.deleteSurroundingText(beforeLength, afterLength);
        }

        @Override
        public boolean sendKeyEvent(KeyEvent event) {
            if (stale()) return false;
            if (event != null) {
                if (event.getAction() == KeyEvent.ACTION_DOWN) {
                    nativeOnJavaKeyEvent(true, event.getKeyCode(),
                                         event.getMetaState(),
                                         event.getUnicodeChar(event.getMetaState()));
                } else if (event.getAction() == KeyEvent.ACTION_UP) {
                    nativeOnJavaKeyEvent(false, event.getKeyCode(),
                                         event.getMetaState(), 0);
                }
            }
            return true;
        }
    }

    /**
     * Delivers a dialog outcome to the waiting native thread. Implemented in
     * UltraCanvasAndroidDialogBridge.cpp; resolved by name, which works
     * because onCreate loaded the library through System.loadLibrary
     * (loadLibraryForJni).
     */
    private static native void nativeOnDialogResult(int requestId, int result, String value);

    // Implemented in UltraCanvasAndroidPermissions.cpp.
    private static native void nativeOnPermissionResult(int requestId, boolean granted);
    private static native void nativeOnDisplayRotationChanged(int degrees);
    private static native void nativeOnKeyboardHeight(int heightPx);

    // Implemented in UltraCanvasAndroidApplication.cpp: paths, one a line.
    private static native void nativeOnOpenFiles(String paths);

    // Implemented in UltraCanvasAndroidJni.cpp: returns its argument.
    private static native int nativeBridgeEcho(int value);

    /**
     * The composition's caret as a UTF-8 byte offset into it - the unit the
     * native event carries. setComposingText's newCursorPosition places the
     * editor's cursor relative to the composition (1 = just after it), so
     * clamped to the composition it is the caret inside it. Never splits a
     * surrogate pair.
     */
    private static int caretBytes(String composing, int newCursorPosition) {
        int length = composing.length();
        int caret = newCursorPosition > 0 ? length + newCursorPosition - 1
                                          : newCursorPosition;
        caret = Math.max(0, Math.min(length, caret));
        if (caret > 0 && caret < length
                && Character.isLowSurrogate(composing.charAt(caret))
                && Character.isHighSurrogate(composing.charAt(caret - 1))) {
            caret--;
        }
        return composing.substring(0, caret).getBytes(StandardCharsets.UTF_8).length;
    }

    // Implemented in UltraCanvasAndroidTextInput.cpp.
    private static native void nativeOnCommitText(String text);
    private static native void nativeOnComposingText(String text, int caretBytes);
    private static native void nativeOnFinishComposingText();
    private static native void nativeOnJavaKeyEvent(boolean down, int keyCode,
                                                    int metaState, int codePoint);
    private static native void nativeOnDeleteSurroundingText(int before, int after);

    // Implemented in UltraCanvasAndroidDesktop.cpp.
    private static native void nativeOnExternalSurface(android.view.Surface surface, int width,
                                                       int height, int densityDpi);
    private static native void nativeOnExternalSurfaceGone();
    private static native void nativeOnCapturedPointer(int action, int actionButton, int buttonState,
                                                       float dx, float dy, float vscroll,
                                                       float hscroll);
}
