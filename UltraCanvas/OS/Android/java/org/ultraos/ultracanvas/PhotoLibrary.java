// OS/Android/java/org/ultraos/ultracanvas/PhotoLibrary.java
// The phone's gallery for UltraCanvasPhotoLibrary (C++): the permission, the
// MediaStore's photos and videos, their thumbnails, an item's file, and the
// news that something changed.
//
// Called over JNI from the native glue thread, through the activity
// (UltraCanvasActivity.getPhotoLibrary). Every call returns at once; the work
// runs on threads of this class, and the answer goes back through the native
// methods at the end with the request's id. They are implemented in
// UltraCanvasAndroidPhotoLibrary.cpp.
//
// Version: 1.2.0 - perform: share, trash, favourite
// Version: 1.1.0 - large thumbnails from the photo itself (decodeScaled)
// Last Modified: 2026-12-27
// Author: UltraCanvas Framework

package org.ultraos.ultracanvas;

import android.Manifest;
import android.app.Activity;
import android.app.PendingIntent;
import android.content.ClipData;
import android.content.ContentResolver;
import android.content.ContentUris;
import android.content.Context;
import android.content.Intent;
import android.content.IntentSender;
import android.content.SharedPreferences;
import android.content.pm.PackageManager;
import android.database.ContentObserver;
import android.database.Cursor;
import android.graphics.Bitmap;
import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.ImageDecoder;
import android.graphics.Matrix;
import android.net.Uri;
import android.os.Build;
import android.os.Handler;
import android.os.Looper;
import android.os.SystemClock;
import android.provider.MediaStore;
import android.provider.Settings;
import android.util.Log;
import android.util.Size;

import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.util.ArrayList;
import java.util.List;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;

public final class PhotoLibrary {
    private static final String TAG = "UltraCanvas";

    // PhotoLibraryAccess (UltraCanvasPhotoLibrary.h), number by number.
    private static final int ACCESS_NOT_ASKED = 1;
    private static final int ACCESS_DENIED = 2;
    private static final int ACCESS_BLOCKED = 3;
    private static final int ACCESS_LIMITED = 4;
    private static final int ACCESS_FULL = 5;

    // Outside UltraCanvasActivity's own range (0x4000 to 0x7FFF).
    private static final int PERMISSION_REQUEST = 0x3A17;
    private static final int PERFORM_REQUEST = 0x3A18;

    // PhotoLibraryAction and PhotoLibraryResult, number by number.
    private static final int ACTION_SHARE = 0;
    private static final int ACTION_TRASH = 1;
    private static final int ACTION_FAVOURITE = 2;
    private static final int ACTION_UNFAVOURITE = 3;
    private static final int RESULT_FAILED = 0;
    private static final int RESULT_DONE = 1;
    private static final int RESULT_CANCELLED = 2;
    // Changes closer together than this are told once: a burst of photos.
    private static final long CHANGE_DELAY_MS = 700;
    // An answer sooner than this was given without a prompt.
    private static final long NO_PROMPT_MS = 300;

    // By their text, so that the class loads on Android versions before them.
    private static final String READ_IMAGES = "android.permission.READ_MEDIA_IMAGES";
    private static final String READ_VIDEO = "android.permission.READ_MEDIA_VIDEO";
    private static final String READ_SELECTED = "android.permission.READ_MEDIA_VISUAL_USER_SELECTED";
    // Columns the constants of which came later than the columns.
    private static final String DATE_TAKEN = "datetaken";
    private static final String ORIENTATION = "orientation";
    private static final String DURATION = "duration";
    private static final String BUCKET_NAME = "bucket_display_name";
    private static final String FAVORITE = "is_favorite";
    private static final String DATA = "_data";

    private final Activity activity;
    private final Handler handler = new Handler(Looper.getMainLooper());
    // The listing and an item's file: one after the other.
    private final ExecutorService worker = Executors.newSingleThreadExecutor();
    // Thumbnails wait mostly for the media provider, so a few at once.
    private final ExecutorService thumbnailers = Executors.newFixedThreadPool(3);
    // UI thread only: who waits for the prompt on the screen.
    private final List<Integer> waitingForAccess = new ArrayList<Integer>();
    private long askedAt;
    private ContentObserver observer;

    private final Runnable tellChanged = new Runnable() {
        @Override
        public void run() {
            nativeOnChanged();
        }
    };

    PhotoLibrary(Activity activity) {
        this.activity = activity;
    }

    // ===== ACCESS =====

    private boolean holds(String permission) {
        return activity.checkSelfPermission(permission) == PackageManager.PERMISSION_GRANTED;
    }

    private static String[] permissionsToAsk() {
        if (Build.VERSION.SDK_INT >= 34) return new String[] { READ_IMAGES, READ_VIDEO, READ_SELECTED };
        if (Build.VERSION.SDK_INT >= 33) return new String[] { READ_IMAGES, READ_VIDEO };
        return new String[] { Manifest.permission.READ_EXTERNAL_STORAGE };
    }

    private SharedPreferences preferences() {
        return activity.getSharedPreferences("ultracanvas.photolibrary", Context.MODE_PRIVATE);
    }

    /** What the user allows now, as PhotoLibraryAccess. Any thread. */
    public int getAccess() {
        if (Build.VERSION.SDK_INT >= 33) {
            if (holds(READ_IMAGES) || holds(READ_VIDEO)) return ACCESS_FULL;
            if (Build.VERSION.SDK_INT >= 34 && holds(READ_SELECTED)) return ACCESS_LIMITED;
        } else if (holds(Manifest.permission.READ_EXTERNAL_STORAGE)) {
            return ACCESS_FULL;
        }
        if (!preferences().getBoolean("asked", false)) return ACCESS_NOT_ASKED;
        // "Should a reason be shown" is true after a first refusal and false
        // again after the second, when Android no longer asks. It is false
        // too when the prompt was closed without an answer, and then it can
        // be asked: only after a refusal has been seen is false for good.
        if (activity.shouldShowRequestPermissionRationale(permissionsToAsk()[0])) {
            if (!preferences().getBoolean("refused", false)) {
                preferences().edit().putBoolean("refused", true).apply();
            }
            return ACCESS_DENIED;
        }
        return preferences().getBoolean("refused", false) ? ACCESS_BLOCKED : ACCESS_DENIED;
    }

    /**
     * The permission prompt; while only chosen photos are allowed, the picker
     * for them. All the permissions in one request: that is what makes
     * Android 14 offer the choice and answer it as one.
     */
    public void requestAccess(final int requestId) {
        activity.runOnUiThread(new Runnable() {
            @Override
            public void run() {
                if (getAccess() == ACCESS_FULL) {
                    nativeOnAccess(requestId, ACCESS_FULL);
                    return;
                }
                waitingForAccess.add(requestId);
                if (waitingForAccess.size() > 1) return;   // the prompt is on the screen
                preferences().edit().putBoolean("asked", true).apply();
                askedAt = SystemClock.elapsedRealtime();
                activity.requestPermissions(permissionsToAsk(), PERMISSION_REQUEST);
            }
        });
    }

    /** The activity's onRequestPermissionsResult; true when the answer was for here. */
    boolean onPermissionsResult(int requestCode) {
        if (requestCode != PERMISSION_REQUEST) return false;
        // What is held now, not what the arrays say: with chosen photos both
        // media permissions come back refused, and that is not a refusal.
        int access = getAccess();
        if (access == ACCESS_DENIED && SystemClock.elapsedRealtime() - askedAt < NO_PROMPT_MS
                && !activity.shouldShowRequestPermissionRationale(permissionsToAsk()[0])) {
            // No one answers this fast: Android refused without a prompt.
            preferences().edit().putBoolean("refused", true).apply();
            access = ACCESS_BLOCKED;
        }
        List<Integer> waiting = new ArrayList<Integer>(waitingForAccess);
        waitingForAccess.clear();
        for (int requestId : waiting) nativeOnAccess(requestId, access);
        return true;
    }

    /** The app's page in Android's settings, where its permissions are. */
    public boolean openAccessSettings() {
        try {
            Intent intent = new Intent(Settings.ACTION_APPLICATION_DETAILS_SETTINGS,
                                       Uri.fromParts("package", activity.getPackageName(), null));
            activity.startActivity(intent);
            return true;
        } catch (RuntimeException e) {
            Log.w(TAG, "PhotoLibrary: no settings page: " + e);
            return false;
        }
    }

    // ===== THE LISTING =====

    public void listItems(final int requestId) {
        worker.execute(new Runnable() {
            @Override
            public void run() {
                String listing = "";
                try {
                    listing = list();
                } catch (RuntimeException e) {
                    // No permission after all, or a provider that fails.
                    Log.w(TAG, "PhotoLibrary: listing failed: " + e);
                }
                nativeOnListed(requestId, listing);
            }
        });
    }

    // One line an item, the fields parted by tabs: what
    // PhotoLibraryDetail::ParseListing reads. One string across JNI, as a call
    // an item would be tens of thousands of calls.
    private String list() {
        List<String> columns = new ArrayList<String>();
        columns.add(MediaStore.Files.FileColumns._ID);          // 0
        columns.add(MediaStore.Files.FileColumns.MEDIA_TYPE);   // 1
        columns.add(DATE_TAKEN);                                // 2, ms
        columns.add(MediaStore.MediaColumns.DATE_MODIFIED);     // 3, s
        columns.add(MediaStore.MediaColumns.DATE_ADDED);        // 4, s
        columns.add(MediaStore.MediaColumns.WIDTH);             // 5
        columns.add(MediaStore.MediaColumns.HEIGHT);            // 6
        columns.add(ORIENTATION);                               // 7, degrees
        columns.add(DURATION);                                  // 8, ms
        columns.add(MediaStore.MediaColumns.SIZE);              // 9
        columns.add(MediaStore.MediaColumns.DISPLAY_NAME);      // 10
        columns.add(BUCKET_NAME);                               // 11
        if (Build.VERSION.SDK_INT >= 30) columns.add(FAVORITE); // 12

        String wanted = MediaStore.Files.FileColumns.MEDIA_TYPE + " IN ("
                + MediaStore.Files.FileColumns.MEDIA_TYPE_IMAGE + ","
                + MediaStore.Files.FileColumns.MEDIA_TYPE_VIDEO + ")";
        StringBuilder out = new StringBuilder(1 << 16);
        Cursor cursor = activity.getContentResolver().query(
                MediaStore.Files.getContentUri("external"),
                columns.toArray(new String[0]), wanted, null, null);
        if (cursor == null) return "";
        try {
            while (cursor.moveToNext()) {
                boolean video = cursor.getInt(1) == MediaStore.Files.FileColumns.MEDIA_TYPE_VIDEO;
                long modified = cursor.getLong(3);
                long taken = cursor.getLong(2);
                // A screenshot or a download has no date of its own.
                if (taken <= 0) taken = (modified > 0 ? modified : cursor.getLong(4)) * 1000L;
                int width = cursor.getInt(5);
                int height = cursor.getInt(6);
                if (cursor.getInt(7) % 180 != 0) {
                    int side = width;
                    width = height;
                    height = side;
                }
                out.append(cursor.getLong(0)).append('\t')
                   .append(video ? '1' : '0').append('\t')
                   .append(taken).append('\t')
                   .append(modified).append('\t')
                   .append(width).append('\t')
                   .append(height).append('\t')
                   .append(cursor.getLong(8)).append('\t')
                   .append(columns.size() > 12 && cursor.getInt(12) != 0 ? '1' : '0').append('\t')
                   .append(cursor.getLong(9)).append('\t');
                appendText(out, cursor.getString(10));
                out.append('\t');
                appendText(out, cursor.getString(11));
                out.append('\n');
            }
        } finally {
            cursor.close();
        }
        return out.toString();
    }

    // A name may hold any character; a tab or a line end would part it.
    private static void appendText(StringBuilder out, String text) {
        if (text == null) return;
        for (int i = 0; i < text.length(); i++) {
            char c = text.charAt(i);
            out.append(c < ' ' ? ' ' : c);
        }
    }

    private static Uri uriOf(long id, boolean video) {
        return ContentUris.withAppendedId(video ? MediaStore.Video.Media.EXTERNAL_CONTENT_URI
                                                : MediaStore.Images.Media.EXTERNAL_CONTENT_URI, id);
    }

    // ===== THUMBNAILS =====

    public void requestThumbnail(final int requestId, final long id, final boolean video, final int side,
                                 final String outputPath) {
        thumbnailers.execute(new Runnable() {
            @Override
            public void run() {
                boolean ok = false;
                try {
                    Bitmap bitmap = loadThumbnail(id, video, side);
                    ok = bitmap != null && writeJpeg(bitmap, side, outputPath);
                } catch (IOException e) {
                    Log.w(TAG, "PhotoLibrary: no thumbnail of " + id + ": " + e);
                } catch (RuntimeException e) {
                    Log.w(TAG, "PhotoLibrary: no thumbnail of " + id + ": " + e);
                } catch (OutOfMemoryError e) {
                    Log.w(TAG, "PhotoLibrary: no memory for the thumbnail of " + id);
                }
                nativeOnThumbnail(requestId, ok);
            }
        });
    }

    @SuppressWarnings("deprecation")
    private Bitmap loadThumbnail(long id, boolean video, int side) throws IOException {
        ContentResolver resolver = activity.getContentResolver();
        if (!video && side > SYSTEM_THUMBNAIL_SIDE) {
            try {
                return decodeScaled(resolver, uriOf(id, false), side);
            } catch (IOException e) {
                // A format it cannot read, or a damaged file: what the system has.
                Log.w(TAG, "PhotoLibrary: " + id + " not decoded at " + side + ": " + e);
            }
        }
        if (Build.VERSION.SDK_INT >= 29) {
            // Fitted into the size, so twice the side leaves the shorter one
            // large enough up to a 2:1 picture. Upright already.
            return resolver.loadThumbnail(uriOf(id, video), new Size(side * 2, side * 2), null);
        }
        if (video) {
            return MediaStore.Video.Thumbnails.getThumbnail(resolver, id,
                    MediaStore.Video.Thumbnails.MINI_KIND, null);
        }
        Bitmap bitmap = MediaStore.Images.Thumbnails.getThumbnail(resolver, id,
                MediaStore.Images.Thumbnails.MINI_KIND, null);
        int degrees = bitmap == null ? 0 : orientationOf(id);
        if (degrees == 0) return bitmap;
        Matrix turn = new Matrix();
        turn.postRotate(degrees);
        return Bitmap.createBitmap(bitmap, 0, 0, bitmap.getWidth(), bitmap.getHeight(), turn, true);
    }

    // Android's own thumbnails are about half the screen's width large,
    // whatever is asked for: enough up to here.
    private static final int SYSTEM_THUMBNAIL_SIDE = 256;

    // The photo itself, upright, its shorter side at most `side` pixels.
    private static Bitmap decodeScaled(ContentResolver resolver, Uri uri, final int side) throws IOException {
        return ImageDecoder.decodeBitmap(ImageDecoder.createSource(resolver, uri),
                new ImageDecoder.OnHeaderDecodedListener() {
                    @Override
                    public void onHeaderDecoded(ImageDecoder decoder, ImageDecoder.ImageInfo info,
                                                ImageDecoder.Source source) {
                        // compress() reads the pixels, so not on the graphics card.
                        decoder.setAllocator(ImageDecoder.ALLOCATOR_SOFTWARE);
                        int width = info.getSize().getWidth();
                        int height = info.getSize().getHeight();
                        // A panorama: its longer side ends at four times.
                        float scale = Math.min((float) side / Math.min(width, height),
                                               4.0f * side / Math.max(width, height));
                        if (scale < 1.0f) {
                            decoder.setTargetSize(Math.max(1, Math.round(width * scale)),
                                                  Math.max(1, Math.round(height * scale)));
                        }
                    }
                });
    }

    private int orientationOf(long id) {
        Cursor cursor = activity.getContentResolver().query(uriOf(id, false), new String[] { ORIENTATION },
                                                            null, null, null);
        if (cursor == null) return 0;
        try {
            return cursor.moveToFirst() ? cursor.getInt(0) : 0;
        } finally {
            cursor.close();
        }
    }

    private static boolean writeJpeg(Bitmap bitmap, int side, String outputPath) throws IOException {
        int shorter = Math.min(bitmap.getWidth(), bitmap.getHeight());
        if (shorter > side) {
            float scale = (float) side / shorter;
            bitmap = Bitmap.createScaledBitmap(bitmap, Math.max(1, Math.round(bitmap.getWidth() * scale)),
                                               Math.max(1, Math.round(bitmap.getHeight() * scale)), true);
        }
        if (bitmap.hasAlpha()) {
            // JPEG has no transparency and would write it black.
            Bitmap onWhite = Bitmap.createBitmap(bitmap.getWidth(), bitmap.getHeight(), Bitmap.Config.ARGB_8888);
            Canvas canvas = new Canvas(onWhite);
            canvas.drawColor(Color.WHITE);
            canvas.drawBitmap(bitmap, 0, 0, null);
            bitmap = onWhite;
        }
        // Under another name until it is whole: the cache may be read while
        // this runs, and the app can be stopped at any moment.
        File part = new File(outputPath + ".part");
        boolean ok;
        OutputStream out = new FileOutputStream(part);
        try {
            ok = bitmap.compress(Bitmap.CompressFormat.JPEG, 85, out);
        } finally {
            out.close();
        }
        if (ok) ok = part.renameTo(new File(outputPath));
        if (!ok && !part.delete()) Log.w(TAG, "PhotoLibrary: could not remove " + part);
        return ok;
    }

    // ===== SHARE, TRASH, FAVOURITE =====

    // UI thread only: who waits for the system's question, 0 = no one.
    private int performing;

    /** Whether perform can do `action` on this Android. Any thread. */
    public boolean canPerform(int action) {
        // Before Android 11 the gallery has neither a trash nor favourites.
        return action == ACTION_SHARE
                || (action >= ACTION_TRASH && action <= ACTION_UNFAVOURITE && Build.VERSION.SDK_INT >= 30);
    }

    /** `items`: "i12,v7" for the image 12 and the video 7. */
    public void perform(final int requestId, final int action, final String items) {
        activity.runOnUiThread(new Runnable() {
            @Override
            public void run() {
                try {
                    if (action == ACTION_SHARE) {
                        share(items);
                        nativeOnPerformed(requestId, RESULT_DONE);
                    } else if (performing != 0 || !canPerform(action)) {
                        nativeOnPerformed(requestId, RESULT_FAILED);
                    } else {
                        // Android asks the user itself; onPerformResult answers.
                        IntentSender question = questionFor(action, urisOf(items)).getIntentSender();
                        performing = requestId;
                        activity.startIntentSenderForResult(question, PERFORM_REQUEST, null, 0, 0, 0);
                    }
                } catch (IntentSender.SendIntentException e) {
                    performFailed(requestId, e);
                } catch (RuntimeException e) {
                    // No app to share with, a photo that is gone, a refusal.
                    performFailed(requestId, e);
                }
            }
        });
    }

    private void performFailed(int requestId, Exception e) {
        Log.w(TAG, "PhotoLibrary: not performed: " + e);
        if (performing == requestId) performing = 0;
        nativeOnPerformed(requestId, RESULT_FAILED);
    }

    /** The activity's onActivityResult; true when it was for here. */
    boolean onActivityResult(int requestCode, int resultCode) {
        if (requestCode != PERFORM_REQUEST) return false;
        int requestId = performing;
        performing = 0;
        if (requestId != 0) {
            nativeOnPerformed(requestId, resultCode == Activity.RESULT_OK ? RESULT_DONE : RESULT_CANCELLED);
        }
        return true;
    }

    private static ArrayList<Uri> urisOf(String items) {
        ArrayList<Uri> uris = new ArrayList<Uri>();
        for (String item : items.split(",")) {
            uris.add(uriOf(Long.parseLong(item.substring(1)), item.charAt(0) == 'v'));
        }
        return uris;
    }

    // Android 11 and later: canPerform.
    private PendingIntent questionFor(int action, List<Uri> uris) {
        ContentResolver resolver = activity.getContentResolver();
        if (action == ACTION_TRASH) return MediaStore.createTrashRequest(resolver, uris, true);
        return MediaStore.createFavoriteRequest(resolver, uris, action == ACTION_FAVOURITE);
    }

    private void share(String items) {
        ArrayList<Uri> uris = urisOf(items);
        boolean images = items.indexOf('i') >= 0;
        boolean videos = items.indexOf('v') >= 0;
        String type = images && videos ? "*/*" : videos ? "video/*" : "image/*";
        Intent intent;
        if (uris.size() == 1) {
            intent = new Intent(Intent.ACTION_SEND);
            intent.putExtra(Intent.EXTRA_STREAM, uris.get(0));
        } else {
            intent = new Intent(Intent.ACTION_SEND_MULTIPLE);
            intent.putParcelableArrayListExtra(Intent.EXTRA_STREAM, uris);
        }
        intent.setType(type);
        // The app that is picked may read these and nothing else. The grant
        // goes by the clip, which the chooser takes over.
        ClipData clip = new ClipData("photos", new String[] { type }, new ClipData.Item(uris.get(0)));
        for (int i = 1; i < uris.size(); i++) clip.addItem(new ClipData.Item(uris.get(i)));
        intent.setClipData(clip);
        intent.addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION);
        activity.startActivity(Intent.createChooser(intent, null));
    }

    // ===== AN ITEM'S OWN FILE =====

    public void requestFile(final int requestId, final long id, final boolean video, final String cacheFolder) {
        worker.execute(new Runnable() {
            @Override
            public void run() {
                String path = "";
                try {
                    path = fileOf(id, video, cacheFolder);
                } catch (IOException e) {
                    Log.w(TAG, "PhotoLibrary: cannot read " + id + ": " + e);
                } catch (RuntimeException e) {
                    Log.w(TAG, "PhotoLibrary: cannot read " + id + ": " + e);
                }
                nativeOnFile(requestId, path);
            }
        });
    }

    private String fileOf(long id, boolean video, String cacheFolder) throws IOException {
        Uri uri = uriOf(id, video);
        String path = null;
        String name = null;
        Cursor cursor = activity.getContentResolver().query(
                uri, new String[] { DATA, MediaStore.MediaColumns.DISPLAY_NAME }, null, null, null);
        if (cursor == null) return "";
        try {
            if (!cursor.moveToFirst()) return "";
            path = cursor.getString(0);
            name = cursor.getString(1);
        } finally {
            cursor.close();
        }
        if (path != null && opens(path)) return path;

        // Android 10 gives an app no path into the shared storage: a copy.
        // Only the name's last part, whatever a provider put into it.
        String safe = name == null ? "" : new File(name).getName();
        File copy = new File(cacheFolder, id + "-" + safe);
        File part = new File(cacheFolder, id + ".part");
        InputStream in = activity.getContentResolver().openInputStream(uri);
        if (in == null) return "";
        try {
            OutputStream out = new FileOutputStream(part);
            try {
                byte[] buffer = new byte[1 << 16];
                int count;
                while ((count = in.read(buffer)) > 0) out.write(buffer, 0, count);
            } finally {
                out.close();
            }
        } finally {
            in.close();
        }
        return part.renameTo(copy) ? copy.getPath() : "";
    }

    private static boolean opens(String path) {
        try {
            new FileInputStream(path).close();
            return true;
        } catch (IOException e) {
            return false;
        }
    }

    // ===== CHANGES =====

    /** Tell nativeOnChanged when the gallery changes. Once is enough. */
    public void watch() {
        activity.runOnUiThread(new Runnable() {
            @Override
            public void run() {
                if (observer != null) return;
                observer = new ContentObserver(handler) {
                    @Override
                    public void onChange(boolean selfChange) {
                        handler.removeCallbacks(tellChanged);
                        handler.postDelayed(tellChanged, CHANGE_DELAY_MS);
                    }
                };
                try {
                    ContentResolver resolver = activity.getContentResolver();
                    resolver.registerContentObserver(MediaStore.Images.Media.EXTERNAL_CONTENT_URI, true, observer);
                    resolver.registerContentObserver(MediaStore.Video.Media.EXTERNAL_CONTENT_URI, true, observer);
                } catch (RuntimeException e) {
                    Log.w(TAG, "PhotoLibrary: changes are not reported: " + e);
                }
            }
        });
    }

    /** The activity goes: nothing is told or started any more. */
    void close() {
        if (observer != null) {
            activity.getContentResolver().unregisterContentObserver(observer);
            observer = null;
        }
        handler.removeCallbacks(tellChanged);
        worker.shutdownNow();
        thumbnailers.shutdownNow();
    }

    // Implemented in UltraCanvasAndroidPhotoLibrary.cpp.
    private static native void nativeOnAccess(int requestId, int access);
    private static native void nativeOnListed(int requestId, String listing);
    private static native void nativeOnThumbnail(int requestId, boolean ok);
    private static native void nativeOnPerformed(int requestId, int result);
    private static native void nativeOnFile(int requestId, String path);
    private static native void nativeOnChanged();
}
