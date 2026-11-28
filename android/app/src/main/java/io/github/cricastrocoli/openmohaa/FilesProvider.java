package io.github.cricastrocoli.openmohaa;

import android.database.Cursor;
import android.database.MatrixCursor;
import android.os.CancellationSignal;
import android.os.ParcelFileDescriptor;
import android.provider.DocumentsContract.Document;
import android.provider.DocumentsContract.Root;
import android.provider.DocumentsProvider;
import android.webkit.MimeTypeMap;

import org.libsdl.app.R;

import java.io.File;
import java.io.FileNotFoundException;
import java.io.IOException;

// Shows the app's files (the root of GameData: game/ and home/) as a storage location in
// Android's Files app and in file managers that use the system picker, so mods, configs and
// saves can be copied, edited and deleted without reaching into Android/data (hidden from
// file managers since Android 11). Document ids are "root" and "root/<path under it>".
public final class FilesProvider extends DocumentsProvider {
    public static final String AUTHORITY = "io.github.cricastrocoli.openmohaa.files";
    public static final String ROOT_ID = "root";

    private static final String[] ROOT_COLUMNS = {Root.COLUMN_ROOT_ID, Root.COLUMN_FLAGS,
            Root.COLUMN_TITLE, Root.COLUMN_SUMMARY, Root.COLUMN_DOCUMENT_ID, Root.COLUMN_ICON,
            Root.COLUMN_AVAILABLE_BYTES, Root.COLUMN_MIME_TYPES};
    private static final String[] DOC_COLUMNS = {Document.COLUMN_DOCUMENT_ID,
            Document.COLUMN_DISPLAY_NAME, Document.COLUMN_MIME_TYPE, Document.COLUMN_FLAGS,
            Document.COLUMN_SIZE, Document.COLUMN_LAST_MODIFIED};

    @Override
    public boolean onCreate() {
        return true;
    }

    private File root() {
        File r = GameData.root(getContext());
        r.mkdirs();
        return r;
    }

    private File file(String id) throws FileNotFoundException {
        if (id.equals(ROOT_ID)) return root();
        if (!id.startsWith(ROOT_ID + "/")) throw new FileNotFoundException(id);
        String rel = id.substring(ROOT_ID.length() + 1);
        if (rel.equals("..") || rel.startsWith("../") || rel.contains("/../") || rel.endsWith("/.."))
            throw new FileNotFoundException(id);
        File f = new File(root(), rel);
        if (!f.exists()) throw new FileNotFoundException(id);
        return f;
    }

    private String id(File f) {
        String root = root().getAbsolutePath();
        String p = f.getAbsolutePath();
        return p.equals(root) ? ROOT_ID : ROOT_ID + p.substring(root.length());
    }

    @Override
    public Cursor queryRoots(String[] projection) {
        MatrixCursor c = new MatrixCursor(projection != null ? projection : ROOT_COLUMNS);
        File r = root();
        c.newRow()
                .add(Root.COLUMN_ROOT_ID, ROOT_ID)
                .add(Root.COLUMN_FLAGS, Root.FLAG_SUPPORTS_CREATE | Root.FLAG_SUPPORTS_IS_CHILD
                        | Root.FLAG_LOCAL_ONLY)
                .add(Root.COLUMN_TITLE, getContext().getString(R.string.app_name))
                .add(Root.COLUMN_SUMMARY, getContext().getString(R.string.provider_summary))
                .add(Root.COLUMN_DOCUMENT_ID, ROOT_ID)
                .add(Root.COLUMN_ICON, R.mipmap.ic_launcher)
                .add(Root.COLUMN_AVAILABLE_BYTES, r.getFreeSpace())
                .add(Root.COLUMN_MIME_TYPES, "*/*");
        return c;
    }

    @Override
    public Cursor queryDocument(String documentId, String[] projection) throws FileNotFoundException {
        MatrixCursor c = new MatrixCursor(projection != null ? projection : DOC_COLUMNS);
        addRow(c, file(documentId));
        return c;
    }

    @Override
    public Cursor queryChildDocuments(String parentId, String[] projection, String sortOrder)
            throws FileNotFoundException {
        MatrixCursor c = new MatrixCursor(projection != null ? projection : DOC_COLUMNS);
        File[] kids = file(parentId).listFiles();
        if (kids != null) for (File k : kids) addRow(c, k);
        return c;
    }

    private void addRow(MatrixCursor c, File f) {
        int flags;
        if (f.isDirectory()) {
            flags = Document.FLAG_DIR_SUPPORTS_CREATE;
        } else {
            flags = Document.FLAG_SUPPORTS_WRITE;
        }
        boolean isRoot = id(f).equals(ROOT_ID);
        if (!isRoot) flags |= Document.FLAG_SUPPORTS_DELETE | Document.FLAG_SUPPORTS_RENAME;
        c.newRow()
                .add(Document.COLUMN_DOCUMENT_ID, id(f))
                .add(Document.COLUMN_DISPLAY_NAME, isRoot ? getContext().getString(R.string.app_name) : f.getName())
                .add(Document.COLUMN_MIME_TYPE, mime(f))
                .add(Document.COLUMN_FLAGS, flags)
                .add(Document.COLUMN_SIZE, f.isDirectory() ? null : f.length())
                .add(Document.COLUMN_LAST_MODIFIED, f.lastModified());
    }

    private static String mime(File f) {
        if (f.isDirectory()) return Document.MIME_TYPE_DIR;
        String name = f.getName();
        int dot = name.lastIndexOf('.');
        if (dot >= 0) {
            String ext = name.substring(dot + 1).toLowerCase();
            // Text the game reads: configs, scripts, and the like open in a text editor.
            switch (ext) {
                case "cfg": case "txt": case "scr": case "log": case "shader": case "tik": case "st":
                    return "text/plain";
                case "pk3":
                    return "application/zip";
            }
            String m = MimeTypeMap.getSingleton().getMimeTypeFromExtension(ext);
            if (m != null) return m;
        }
        return "application/octet-stream";
    }

    @Override
    public String getDocumentType(String documentId) throws FileNotFoundException {
        return mime(file(documentId));
    }

    @Override
    public ParcelFileDescriptor openDocument(String documentId, String mode, CancellationSignal signal)
            throws FileNotFoundException {
        return ParcelFileDescriptor.open(file(documentId), ParcelFileDescriptor.parseMode(mode));
    }

    @Override
    public boolean isChildDocument(String parentId, String documentId) {
        return documentId.equals(parentId) || documentId.startsWith(parentId + "/");
    }

    @Override
    public String createDocument(String parentId, String mimeType, String displayName)
            throws FileNotFoundException {
        File dir = file(parentId);
        String name = displayName.replace('/', '_');
        File f = new File(dir, name);
        // A name that is taken gets a number, as Android's own storage does.
        int dot = name.lastIndexOf('.');
        String stem = dot > 0 ? name.substring(0, dot) : name, ext = dot > 0 ? name.substring(dot) : "";
        for (int i = 1; f.exists(); i++) f = new File(dir, stem + " (" + i + ")" + ext);
        try {
            boolean ok = Document.MIME_TYPE_DIR.equals(mimeType) ? f.mkdir() : f.createNewFile();
            if (!ok) throw new FileNotFoundException("create " + f);
        } catch (IOException e) {
            throw new FileNotFoundException(e.getMessage());
        }
        return id(f);
    }

    @Override
    public void deleteDocument(String documentId) throws FileNotFoundException {
        File f = file(documentId);
        if (id(f).equals(ROOT_ID) || !delete(f)) throw new FileNotFoundException("delete " + documentId);
    }

    private static boolean delete(File f) {
        File[] kids = f.isDirectory() ? f.listFiles() : null;
        if (kids != null) for (File k : kids) if (!delete(k)) return false;
        return f.delete();
    }

    @Override
    public String renameDocument(String documentId, String displayName) throws FileNotFoundException {
        File f = file(documentId);
        File to = new File(f.getParentFile(), displayName.replace('/', '_'));
        if (id(f).equals(ROOT_ID) || to.exists() || !f.renameTo(to))
            throw new FileNotFoundException("rename " + documentId);
        return id(to);
    }
}
