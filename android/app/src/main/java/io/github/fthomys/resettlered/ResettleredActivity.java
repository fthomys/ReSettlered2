package io.github.fthomys.resettlered;

import android.Manifest;
import android.content.ContentResolver;
import android.content.Intent;
import android.content.pm.ApplicationInfo;
import android.content.pm.PackageManager;
import android.database.Cursor;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.os.Environment;
import android.provider.DocumentsContract;
import android.provider.DocumentsContract.Document;
import android.provider.Settings;
import android.system.ErrnoException;
import android.system.Os;
import android.util.Log;
import android.view.Display;
import android.view.Surface;

import java.io.File;
import java.io.FileOutputStream;
import java.io.InputStream;
import java.io.OutputStream;
import java.net.HttpURLConnection;
import java.net.URL;
import java.util.Arrays;
import java.util.List;
import java.util.Locale;

import org.libsdl.app.SDLActivity;

/* SDL runs the launcher window and the game. This class hands over a
 * command line, which an app does not have, picks the game folder and the
 * data folder, which SDL's dialogs cannot do on Android, asks for access
 * to the data folder, and fetches the update check's answer from GitHub. Test runs of a debug build pass a command line:
 *   adb shell am start -n io.github.fthomys.resettlered/.ResettleredActivity \
 *       --esa args --install,/data/user/0/io.github.fthomys.resettlered/files/import
 */
public class ResettleredActivity extends SDLActivity {
    private static final String TAG = "ReSettlered";
    private static final int PICK_GAME = 0x5232, PICK_DATA = 0x5233, ACCESS = 0x5234;
    private static final String STORAGE = "com.android.externalstorage.documents";

    /* RecompLauncher opens the app with this extra and brings its updates
     * itself. runtime/update.c looks for it in the environment, as on a
     * computer, which the native code reads after this. */
    @Override
    protected void onCreate(Bundle state) {
        if ("1".equals(getIntent().getStringExtra("RECOMPLAUNCHER"))) {
            try {
                Os.setenv("RECOMPLAUNCHER", "1", true);
            } catch (ErrnoException e) {
                Log.w(TAG, "cannot pass on RECOMPLAUNCHER", e);
            }
        }
        super.onCreate(state);
    }

    /* The activity is exported, so any app can start it with extras;
     * options such as --user-dir, --script or --gen would let it write
     * into the app's data or have TinyCC compile its code. */
    @Override
    protected String[] getArguments() {
        boolean debuggable = (getApplicationInfo().flags & ApplicationInfo.FLAG_DEBUGGABLE) != 0;
        String[] args = debuggable ? getIntent().getStringArrayExtra("args") : null;
        return args != null ? args : new String[0];
    }

    /* runtime/android.c: the answer, a folder of plain files the
     * installer can read, or null when the player cancelled or the copy
     * failed */
    private static native void folderChosen(String path);

    /* Called by runtime/android.c for the launcher's "choose the game
     * folder". The system's picker answers with a content:// tree, which
     * fopen cannot read. */
    public static void pickGameFolder() {
        final SDLActivity a = mSingleton;
        a.runOnUiThread(() -> a.startActivityForResult(
            new Intent(Intent.ACTION_OPEN_DOCUMENT_TREE), PICK_GAME));
    }

    /* runtime/android.c: whether the screen is upright under the app. A
     * phone turns for the app's landscape; a tablet from Android 16 on
     * shows it as a strip instead. The app's configuration says landscape
     * in that strip, so this asks the screen. In a split screen the
     * player chose the shape. */
    public static boolean isUpright() {
        if (mSingleton.isInMultiWindowMode())
            return false;
        Display d = mSingleton.getWindowManager().getDefaultDisplay();
        Display.Mode m = d.getMode();
        boolean uprightByNature = m.getPhysicalHeight() > m.getPhysicalWidth();
        int r = d.getRotation();
        return uprightByNature == (r == Surface.ROTATION_0 || r == Surface.ROTATION_180);
    }

    /* runtime/android.c: the answers for the data folder (docs/android.md,
     * Data folder). dataPicked gets the folder's path, or an error, or
     * neither when the player cancelled. */
    private static native void dataPicked(String path, String error);
    private static native void accessDone(boolean granted);

    /* The data folder lies in shared storage, where a file manager or a
     * computer over USB reaches it. The native code writes there with
     * plain paths, which only access to all files allows; Android 10 has
     * the storage permission with requestLegacyExternalStorage instead. */
    public static boolean hasAccess() {
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R)
            return Environment.isExternalStorageManager();
        return mSingleton.checkSelfPermission(Manifest.permission.WRITE_EXTERNAL_STORAGE)
            == PackageManager.PERMISSION_GRANTED;
    }

    public static void askAccess() {
        final SDLActivity a = mSingleton;
        a.runOnUiThread(() -> {
            if (Build.VERSION.SDK_INT < Build.VERSION_CODES.R) {
                a.requestPermissions(new String[]{Manifest.permission.WRITE_EXTERNAL_STORAGE}, ACCESS);
                return;
            }
            try {
                a.startActivityForResult(new Intent(Settings.ACTION_MANAGE_APP_ALL_FILES_ACCESS_PERMISSION,
                    Uri.parse("package:" + a.getPackageName())), ACCESS);
            } catch (Exception e) {
                // a system without the page for one app has the list of all
                try {
                    a.startActivityForResult(new Intent(Settings.ACTION_MANAGE_ALL_FILES_ACCESS_PERMISSION), ACCESS);
                } catch (Exception f) {
                    accessDone(false);
                }
            }
        });
    }

    public static String defaultDataFolder() {
        return new File(Environment.getExternalStoragePublicDirectory(Environment.DIRECTORY_DOCUMENTS),
            "ReSettlered2").getPath();
    }

    public static void pickDataFolder() {
        final SDLActivity a = mSingleton;
        a.runOnUiThread(() -> {
            try {
                a.startActivityForResult(new Intent(Intent.ACTION_OPEN_DOCUMENT_TREE).putExtra(
                    DocumentsContract.EXTRA_INITIAL_URI,
                    DocumentsContract.buildDocumentUri(STORAGE, "primary:" + Environment.DIRECTORY_DOCUMENTS)),
                    PICK_DATA);
            } catch (Exception e) {
                dataPicked(null, e.toString());
            }
        });
    }

    /* The picker answers with a document tree. On the device's own volumes
     * its id is the volume and the path below it; any other provider (a
     * cloud drive, Downloads' own) has no path, and null comes back. */
    private static String treePath(Uri tree) {
        if (!STORAGE.equals(tree.getAuthority()))
            return null;
        String id = DocumentsContract.getTreeDocumentId(tree);
        int colon = id.indexOf(':');
        if (colon < 0)
            return null;
        String volume = id.substring(0, colon), path = id.substring(colon + 1);
        File base = volume.equals("primary") ? Environment.getExternalStorageDirectory()
            : volume.equals("home") ? Environment.getExternalStoragePublicDirectory(Environment.DIRECTORY_DOCUMENTS)
            : new File("/storage", volume);
        return path.isEmpty() ? base.getPath() : new File(base, path).getPath();
    }

    @Override
    public void onRequestPermissionsResult(int requestCode, String[] permissions, int[] grantResults) {
        if (requestCode == ACCESS)
            accessDone(hasAccess());
        else
            super.onRequestPermissionsResult(requestCode, permissions, grantResults);
    }

    @Override
    protected void onActivityResult(int requestCode, int resultCode, Intent data) {
        if (requestCode == ACCESS) {
            accessDone(hasAccess());
            return;
        }
        if (requestCode == PICK_DATA) {
            Uri tree = resultCode == RESULT_OK && data != null ? data.getData() : null;
            String path = tree != null ? treePath(tree) : null;
            dataPicked(path, tree != null && path == null ? "remote" : null);
            return;
        }
        if (requestCode != PICK_GAME) {
            super.onActivityResult(requestCode, resultCode, data);
            return;
        }
        final Uri tree = resultCode == RESULT_OK && data != null ? data.getData() : null;
        if (tree == null) {
            folderChosen(null);
            return;
        }
        // The copy takes a few seconds for the game's 40 MB; the launcher
        // shows itself busy meanwhile and deletes the folder once the
        // installer has read it. Not in the cache: Android empties that
        // when storage runs low, also in the middle of an import.
        new Thread(() -> {
            File dest = new File(getFilesDir(), "import/game");
            deleteTree(dest);
            deleteTree(new File(getCacheDir(), "import"));  // left by builds up to v1.4.2
            try {
                copyTree(getContentResolver(), tree, DocumentsContract.getTreeDocumentId(tree), dest, true);
                folderChosen(dest.getPath());
            } catch (Exception e) {
                Log.w(TAG, "cannot copy the chosen folder", e);
                deleteTree(dest);
                folderChosen(null);
            }
        }).start();
    }

    /* What the installer takes from the chosen folder (runtime/install.c,
     * wanted). GOG's folder also holds a 279 MB CD image. */
    private static final List<String> GAME_PARTS = Arrays.asList(
        "S2.EXE", "SETUP.INI", "DATA", "GFX", "DRIVERS", "SAVE", "WORLDS", "__SUPPORT");

    private static void copyTree(ContentResolver cr, Uri tree, String id, File dest, boolean top) throws Exception {
        if (!dest.isDirectory() && !dest.mkdirs())
            throw new Exception("cannot create " + dest);
        Uri children = DocumentsContract.buildChildDocumentsUriUsingTree(tree, id);
        String[] columns = {Document.COLUMN_DOCUMENT_ID, Document.COLUMN_DISPLAY_NAME, Document.COLUMN_MIME_TYPE};
        try (Cursor c = cr.query(children, columns, null, null, null)) {
            if (c == null)
                throw new Exception("cannot list " + children);
            while (c.moveToNext()) {
                String child = c.getString(0), name = c.getString(1), mime = c.getString(2);
                if (name == null || name.contains("/") || name.equals("..") || name.equals("."))
                    continue;
                if (top && !GAME_PARTS.contains(name.toUpperCase(Locale.ROOT)))
                    continue;
                File to = new File(dest, name);
                if (Document.MIME_TYPE_DIR.equals(mime)) {
                    copyTree(cr, tree, child, to, false);
                    continue;
                }
                Uri doc = DocumentsContract.buildDocumentUriUsingTree(tree, child);
                try (InputStream in = cr.openInputStream(doc); OutputStream out = new FileOutputStream(to)) {
                    if (in == null)
                        throw new Exception("cannot open " + doc);
                    byte[] buf = new byte[1 << 16];
                    for (int n; (n = in.read(buf)) > 0; )
                        out.write(buf, 0, n);
                }
            }
        }
    }

    /* Called by runtime/update.c on its own thread: an app has no curl, so
     * the release's description comes through Android's own HTTPS. Writes
     * what url answers into path; null when that worked, else what went
     * wrong. */
    public static String fetch(String url, String path, String accept) {
        HttpURLConnection c = null;
        try {
            c = (HttpURLConnection) new URL(url).openConnection();
            c.setConnectTimeout(15000);
            c.setReadTimeout(30000);
            c.setRequestProperty("User-Agent", "ReSettlered2");
            c.setRequestProperty("Accept", accept);
            int code = c.getResponseCode();
            if (code / 100 != 2)
                return "HTTP " + code + " " + c.getResponseMessage();
            try (InputStream in = c.getInputStream(); OutputStream out = new FileOutputStream(path)) {
                byte[] buf = new byte[1 << 16];
                for (int n; (n = in.read(buf)) > 0; )
                    out.write(buf, 0, n);
            }
            return null;
        } catch (Exception e) {
            Log.w(TAG, "cannot fetch " + url, e);
            return e.toString();
        } finally {
            if (c != null)
                c.disconnect();
        }
    }

    private static void deleteTree(File f) {
        File[] list = f.listFiles();
        if (list != null)
            for (File g : list)
                deleteTree(g);
        f.delete();
    }
}
