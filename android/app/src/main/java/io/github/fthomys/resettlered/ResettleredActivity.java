package io.github.fthomys.resettlered;

import android.content.ContentResolver;
import android.content.Intent;
import android.content.pm.ApplicationInfo;
import android.database.Cursor;
import android.net.Uri;
import android.provider.DocumentsContract;
import android.provider.DocumentsContract.Document;
import android.util.Log;

import java.io.File;
import java.io.FileOutputStream;
import java.io.InputStream;
import java.io.OutputStream;
import java.net.HttpURLConnection;
import java.net.URL;

import org.libsdl.app.SDLActivity;

/* SDL runs the launcher window and the game. This class hands over a
 * command line, which an app does not have, and picks the game folder,
 * which SDL's dialogs cannot do on Android, and fetches the update check's
 * answer from GitHub. Test runs of a debug build pass a command line:
 *   adb shell am start -n io.github.fthomys.resettlered/.ResettleredActivity \
 *       --esa args --install,/data/user/0/io.github.fthomys.resettlered/files/import
 */
public class ResettleredActivity extends SDLActivity {
    private static final String TAG = "ReSettlered";
    private static final int PICK_GAME = 0x5232;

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

    @Override
    protected void onActivityResult(int requestCode, int resultCode, Intent data) {
        if (requestCode != PICK_GAME) {
            super.onActivityResult(requestCode, resultCode, data);
            return;
        }
        final Uri tree = resultCode == RESULT_OK && data != null ? data.getData() : null;
        if (tree == null) {
            folderChosen(null);
            return;
        }
        // The copy into the cache takes a few seconds for the game's
        // 40 MB; the launcher shows itself busy meanwhile. The installer
        // copies from there into the data folder, so the cache may go.
        new Thread(() -> {
            File dest = new File(getCacheDir(), "import");
            deleteTree(dest);
            try {
                copyTree(getContentResolver(), tree, DocumentsContract.getTreeDocumentId(tree), dest);
                folderChosen(dest.getPath());
            } catch (Exception e) {
                Log.w(TAG, "cannot copy the chosen folder", e);
                deleteTree(dest);
                folderChosen(null);
            }
        }).start();
    }

    private static void copyTree(ContentResolver cr, Uri tree, String id, File dest) throws Exception {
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
                File to = new File(dest, name);
                if (Document.MIME_TYPE_DIR.equals(mime)) {
                    copyTree(cr, tree, child, to);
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
