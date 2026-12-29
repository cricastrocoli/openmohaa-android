package io.github.cricastrocoli.openmohaa;

import android.content.ContentResolver;
import android.content.Context;
import android.database.Cursor;
import android.graphics.Bitmap;
import android.net.Uri;
import android.os.Build;
import android.os.Environment;
import android.provider.DocumentsContract;

import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.util.ArrayList;
import java.util.Enumeration;
import java.util.List;
import java.util.Random;
import java.util.zip.ZipEntry;
import java.util.zip.ZipFile;

// The game's files: where they go, what is there, importing them from a folder the player
// picks, and pictures from them.
//
// Everything lives under one folder, the root: game/ holds each game's data folder (main,
// mainta, maintt), home/ the player's settings, saves and mods. The root is one of:
//  - the app's own folder (Android/data/<app>/files), the default;
//  - OpenMoHAA on the internal storage, where any file manager reaches it (Android 11 and
//    later hide Android/data); that needs the permission to manage all files, and without it
//    the app's folder is used;
//  - the app's own folder on a memory card (no permission; like the internal one, Android
//    deletes it when the app is uninstalled). Without the card, the app's folder is used.

public final class GameData {
    // Data folders of Allied Assault, Spearhead and Breakthrough, and a file each must have.
    public static final String[] FOLDERS = {"main", "mainta", "maintt"};
    private static final String[] REQUIRED = {"pak0.pk3", "pak1.pk3", "pak1.pk3"};

    private GameData() {}

    public static final String SHARED_FOLDER = "OpenMoHAA";
    public static final int LOC_APP = 0, LOC_SHARED = 1, LOC_CARD = 2;
    // The folders under the root that hold the player's files (what a move takes along).
    static final String[] ROOT_FOLDERS = {"game", "home"};

    public static File appRoot(Context c) {
        File f = c.getExternalFilesDir(null);
        return f != null ? f : c.getFilesDir();
    }

    public static File sharedRoot() {
        return new File(Environment.getExternalStorageDirectory(), SHARED_FOLDER);
    }

    // Whether the app may use a folder of its own on the internal storage.
    public static boolean sharedAllowed(Context c) {
        if (Build.VERSION.SDK_INT >= 30) return Environment.isExternalStorageManager();
        return c.checkSelfPermission(android.Manifest.permission.WRITE_EXTERNAL_STORAGE)
                == android.content.pm.PackageManager.PERMISSION_GRANTED;
    }

    // The app's folder on a memory card that is in and ready, or null.
    public static File cardRoot(Context c) {
        File[] dirs = c.getExternalFilesDirs(null);
        for (int i = 1; i < dirs.length; i++) {
            File d = dirs[i];
            if (d != null && Environment.isExternalStorageRemovable(d)
                    && Environment.MEDIA_MOUNTED.equals(Environment.getExternalStorageState(d))) return d;
        }
        return null;
    }

    // A location's root, or null where it can't be used now (no card, no permission).
    public static File rootFor(Context c, int loc) {
        switch (loc) {
            case LOC_SHARED: return sharedAllowed(c) ? sharedRoot() : null;
            case LOC_CARD: return cardRoot(c);
            default: return appRoot(c);
        }
    }

    // Where the files are now.
    public static File root(Context c) {
        File r = rootFor(c, new Prefs(c).location());
        return r != null ? r : appRoot(c);
    }

    // The size of the player's files under a root, in bytes.
    public static long filesSize(File root) {
        List<File> files = new ArrayList<>();
        for (String f : ROOT_FOLDERS) listFiles(new File(root, f), files);
        long n = 0;
        for (File f : files) n += f.length();
        return n;
    }

    // Whether two folders are on the same storage (a move there is a rename, needing no room).
    public static boolean sameVolume(Context c, File a, File b) {
        android.os.storage.StorageManager sm = (android.os.storage.StorageManager) c.getSystemService(Context.STORAGE_SERVICE);
        android.os.storage.StorageVolume va = sm.getStorageVolume(a), vb = sm.getStorageVolume(b);
        if (va == null || vb == null) return false;
        String ua = va.getUuid(), ub = vb.getUuid();  // null: the internal storage
        return ua == null ? ub == null : ua.equals(ub);
    }

    public static File gameDir(Context c) {
        return new File(root(c), "game");
    }

    public static File homeDir(Context c) {
        return new File(root(c), "home");
    }

    // Moves the player's files from one root to the other, file by file (a rename where
    // Android allows it, else a copy and delete, so the move needs little free space). Where
    // a file is on both sides (a folder left by an earlier install), the newer one stays.
    // Returns null when done, or what stopped it; a move can simply be run again.
    public static String moveRoot(File from, File to, Progress progress) {
        List<File> files = new ArrayList<>();
        for (String f : ROOT_FOLDERS) listFiles(new File(from, f), files);
        long total = 0;
        for (File f : files) total += f.length();
        long done = 0;
        byte[] buf = new byte[1 << 20];
        String base = from.getAbsolutePath() + "/";
        try {
            for (File src : files) {
                String rel = src.getAbsolutePath().substring(base.length());
                File dst = new File(to, rel);
                File parent = dst.getParentFile();
                if (parent != null && !parent.isDirectory() && !parent.mkdirs())
                    throw new IOException("mkdir " + parent);
                long size = src.length();
                if (progress != null) progress.update(done, total, rel);
                if (dst.exists() && dst.lastModified() >= src.lastModified()) {
                    if (!src.delete()) throw new IOException("delete " + src);
                } else if (!src.renameTo(dst)) {
                    File part = new File(dst.getPath() + ".moving");
                    try (InputStream in = new java.io.FileInputStream(src);
                         OutputStream out = new FileOutputStream(part)) {
                        int n;
                        while ((n = in.read(buf)) > 0) {
                            out.write(buf, 0, n);
                            done += n;
                            if (progress != null && (done & ((8 << 20) - 1)) < n) progress.update(done, total, rel);
                        }
                    }
                    part.setLastModified(src.lastModified());
                    if (dst.exists() && !dst.delete()) throw new IOException("delete " + dst);
                    if (!part.renameTo(dst)) throw new IOException("rename " + part);
                    if (!src.delete()) throw new IOException("delete " + src);
                    done -= size;
                }
                done += size;
            }
            for (String f : ROOT_FOLDERS) removeEmptyDirs(new File(from, f));
            for (String f : ROOT_FOLDERS) new File(to, f).mkdirs();
            if (progress != null) progress.update(total, total, "");
            return null;
        } catch (IOException e) {
            return e.getMessage() != null ? e.getMessage() : e.toString();
        }
    }

    private static void listFiles(File dir, List<File> out) {
        File[] kids = dir.listFiles();
        if (kids == null) return;
        for (File k : kids) {
            if (k.isDirectory()) listFiles(k, out);
            else out.add(k);
        }
    }

    private static void removeEmptyDirs(File dir) {
        File[] kids = dir.listFiles();
        if (kids != null) for (File k : kids) if (k.isDirectory()) removeEmptyDirs(k);
        dir.delete();  // only goes when empty
    }

    // Whether each game's files are there.
    public static boolean[] installed(Context c) {
        boolean[] r = new boolean[FOLDERS.length];
        File game = gameDir(c);
        for (int i = 0; i < FOLDERS.length; i++) {
            File dir = new File(game, FOLDERS[i]);
            String[] names = dir.list();
            if (names == null) continue;
            for (String n : names) if (n.equalsIgnoreCase(REQUIRED[i])) r[i] = true;
        }
        return r;
    }

    public static long sizeOnDisk(File f) {
        if (f.isFile()) return f.length();
        long s = 0;
        File[] kids = f.listFiles();
        if (kids != null) for (File k : kids) s += sizeOnDisk(k);
        return s;
    }

    // ---- Import ---------------------------------------------------------------------------

    public interface Progress {
        void update(long done, long total, String file);
    }

    public static final class ImportResult {
        public final int folders;      // game data folders copied
        public final String error;     // null if it went well
        ImportResult(int folders, String error) { this.folders = folders; this.error = error; }
    }

    private static final class Doc {
        final String id, name;
        final boolean dir;
        final long size;
        Doc(String id, String name, boolean dir, long size) {
            this.id = id; this.name = name; this.dir = dir; this.size = size;
        }
    }

    // Copies the game's data folders from a folder picked with the system picker: the game's
    // install folder (holding main, mainta, maintt) or the main folder itself. Only those
    // folders are copied (not the Windows programs). Runs on the calling thread.
    public static ImportResult importFrom(Context c, Uri tree, Progress progress) {
        ContentResolver cr = c.getContentResolver();
        try {
            String rootId = DocumentsContract.getTreeDocumentId(tree);
            List<Doc> top = children(cr, tree, rootId);
            List<Doc[]> sources = new ArrayList<>();  // {source folder, target name}
            for (Doc d : top) {
                for (String f : FOLDERS) {
                    if (d.dir && d.name.equalsIgnoreCase(f)) sources.add(new Doc[]{d, new Doc(null, f, true, 0)});
                }
            }
            if (sources.isEmpty()) {
                // The picked folder may be main itself.
                for (Doc d : top) {
                    if (!d.dir && d.name.equalsIgnoreCase("pak0.pk3")) {
                        sources.add(new Doc[]{new Doc(rootId, "main", true, 0), new Doc(null, "main", true, 0)});
                        break;
                    }
                }
            }
            if (sources.isEmpty()) {
                // The folder the GOG.com installer was downloaded to: install from it.
                List<Uri> uris = new ArrayList<>();
                List<String> names = new ArrayList<>();
                for (Doc d : top) {
                    String n = d.name.toLowerCase();
                    if (d.dir || !(n.endsWith(".exe") || n.endsWith(".bin"))) continue;
                    uris.add(DocumentsContract.buildDocumentUriUsingTree(tree, d.id));
                    names.add(d.name);
                }
                if (GogInstaller.isInstaller(names)) return GogInstaller.install(c, uris, names, progress);
                return new ImportResult(0, "nofiles");
            }

            long total = 0;
            for (Doc[] s : sources) total += treeSize(cr, tree, s[0].id);
            long[] done = {0};
            File game = gameDir(c);
            for (Doc[] s : sources) copyTree(cr, tree, s[0].id, new File(game, s[1].name), done, total, progress);
            return new ImportResult(sources.size(), null);
        } catch (IOException | RuntimeException e) {
            return new ImportResult(0, e.getMessage() != null ? e.getMessage() : e.toString());
        }
    }

    // Imports the game from files picked with the system picker: its GOG.com installer (the
    // .exe and its .bin parts), or a .zip of the game's folder.
    public static ImportResult importFiles(Context c, List<Uri> files, Progress progress) {
        List<String> names = new ArrayList<>();
        for (Uri u : files) names.add(displayName(c.getContentResolver(), u));
        if (GogInstaller.isInstaller(names)) return GogInstaller.install(c, files, names, progress);
        for (int i = 0; i < files.size(); i++) {
            if (names.get(i).toLowerCase().endsWith(".zip")) return importZip(c, files.get(i), progress);
        }
        return new ImportResult(0, "unsupported");
    }

    // Copies the game's data folders out of a .zip of the game's install folder (or of its main
    // folder): files under main / mainta / maintt, whatever folders come before; or, with none
    // of those, the files beside pak0.pk3, as main. Runs on the calling thread.
    public static ImportResult importZip(Context c, Uri zip, Progress progress) {
        ContentResolver cr = c.getContentResolver();
        // ZipFile needs a path: the picked file's descriptor gives one.
        try (android.os.ParcelFileDescriptor pfd = cr.openFileDescriptor(zip, "r");
             ZipFile z = new ZipFile("/proc/self/fd/" + pfd.getFd())) {
            List<ZipEntry> entries = new ArrayList<>();
            for (Enumeration<? extends ZipEntry> e = z.entries(); e.hasMoreElements(); ) {
                ZipEntry en = e.nextElement();
                if (!en.isDirectory()) entries.add(en);
            }
            // Where each file goes: "main/..." etc. under the game folder.
            List<String> targets = new ArrayList<>();
            boolean found = false;
            for (ZipEntry en : entries) {
                String t = placeInGame(en.getName());
                targets.add(t);
                if (t != null) found = true;
            }
            if (!found) {
                String mainDir = null;
                for (ZipEntry en : entries) {
                    String n = en.getName().replace('\\', '/');
                    if (n.toLowerCase().endsWith("pak0.pk3") && (n.length() == 8 || n.charAt(n.length() - 9) == '/')) {
                        mainDir = n.substring(0, n.length() - 8);
                        break;
                    }
                }
                if (mainDir == null) return new ImportResult(0, "nofiles");
                for (int i = 0; i < entries.size(); i++) {
                    String n = entries.get(i).getName().replace('\\', '/');
                    targets.set(i, n.startsWith(mainDir) ? "main/" + n.substring(mainDir.length()) : null);
                }
            }
            long total = 0;
            java.util.Set<String> games = new java.util.HashSet<>();
            for (int i = 0; i < entries.size(); i++) {
                String t = targets.get(i);
                if (t == null) continue;
                total += Math.max(0, entries.get(i).getSize());
                games.add(t.substring(0, t.indexOf('/')));
            }
            File game = gameDir(c);
            long done = 0;
            byte[] buf = new byte[1 << 20];
            for (int i = 0; i < entries.size(); i++) {
                String t = targets.get(i);
                if (t == null) continue;
                ZipEntry en = entries.get(i);
                File target = new File(game, t);
                String shown = t.substring(t.lastIndexOf('/') + 1);
                if (target.isFile() && target.length() == en.getSize()) {
                    done += en.getSize();
                    progress.update(done, total, shown);
                    continue;
                }
                File dir = target.getParentFile();
                if (!dir.isDirectory() && !dir.mkdirs()) throw new IOException("Can't create " + dir);
                File part = new File(dir, target.getName() + ".part");
                try (InputStream in = z.getInputStream(en); OutputStream out = new FileOutputStream(part)) {
                    int n;
                    long lastReport = 0;
                    while ((n = in.read(buf)) > 0) {
                        out.write(buf, 0, n);
                        done += n;
                        if (done - lastReport > (4 << 20)) {
                            progress.update(done, total, shown);
                            lastReport = done;
                        }
                    }
                }
                if (target.exists() && !target.delete()) throw new IOException("Can't replace " + target);
                if (!part.renameTo(target)) throw new IOException("Can't write " + target);
                progress.update(done, total, shown);
            }
            return new ImportResult(games.size(), null);
        } catch (IOException | RuntimeException e) {
            return new ImportResult(0, e.getMessage() != null ? e.getMessage() : e.toString());
        }
    }

    // "Some/Folder/MAIN/pak0.pk3" -> "main/pak0.pk3"; null when not under a game data folder.
    static String placeInGame(String entry) {
        String[] seg = entry.replace('\\', '/').split("/");
        for (int i = 0; i < seg.length - 1; i++) {
            for (String f : FOLDERS) {
                if (seg[i].equalsIgnoreCase(f)) {
                    String rest = join(seg, i + 1);
                    return rest.isEmpty() ? null : f + "/" + rest;
                }
            }
        }
        return null;
    }

    private static List<Doc> children(ContentResolver cr, Uri tree, String parentId) {
        List<Doc> r = new ArrayList<>();
        Uri uri = DocumentsContract.buildChildDocumentsUriUsingTree(tree, parentId);
        String[] cols = {DocumentsContract.Document.COLUMN_DOCUMENT_ID, DocumentsContract.Document.COLUMN_DISPLAY_NAME,
                DocumentsContract.Document.COLUMN_MIME_TYPE, DocumentsContract.Document.COLUMN_SIZE};
        try (Cursor cur = cr.query(uri, cols, null, null, null)) {
            while (cur != null && cur.moveToNext()) {
                boolean dir = DocumentsContract.Document.MIME_TYPE_DIR.equals(cur.getString(2));
                r.add(new Doc(cur.getString(0), cur.getString(1), dir, cur.isNull(3) ? 0 : cur.getLong(3)));
            }
        }
        return r;
    }

    private static long treeSize(ContentResolver cr, Uri tree, String id) {
        long s = 0;
        for (Doc d : children(cr, tree, id)) s += d.dir ? treeSize(cr, tree, d.id) : d.size;
        return s;
    }

    private static void copyTree(ContentResolver cr, Uri tree, String id, File to, long[] done, long total,
                                 Progress progress) throws IOException {
        if (!to.isDirectory() && !to.mkdirs()) throw new IOException("Can't create " + to);
        byte[] buf = new byte[1 << 20];
        for (Doc d : children(cr, tree, id)) {
            File target = new File(to, d.name);
            if (d.dir) {
                copyTree(cr, tree, d.id, target, done, total, progress);
                continue;
            }
            if (target.isFile() && target.length() == d.size) {  // already there
                done[0] += d.size;
                progress.update(done[0], total, d.name);
                continue;
            }
            File part = new File(to, d.name + ".part");
            try (InputStream in = cr.openInputStream(DocumentsContract.buildDocumentUriUsingTree(tree, d.id));
                 OutputStream out = new FileOutputStream(part)) {
                if (in == null) throw new IOException("Can't read " + d.name);
                int n;
                long lastReport = 0;
                while ((n = in.read(buf)) > 0) {
                    out.write(buf, 0, n);
                    done[0] += n;
                    if (done[0] - lastReport > (4 << 20)) {
                        progress.update(done[0], total, d.name);
                        lastReport = done[0];
                    }
                }
            }
            if (!part.renameTo(target)) throw new IOException("Can't write " + target);
            progress.update(done[0], total, d.name);
        }
    }

    // ---- Mods ------------------------------------------------------------------------------
    //
    // Mods are .pk3 files in the player's folder for each game (home/main, home/mainta,
    // home/maintt), which the engine reads after, and so over, the game's own. A mod that is
    // switched off is renamed to .pk3.off.

    public static final String OFF = ".off";

    public static File modsDir(Context c, int game) {
        return new File(homeDir(c), FOLDERS[game]);
    }

    // A mod made of several .pk3 files (from one .zip) is listed once, as its group file,
    // "<mod>.modgroup" (".off" too when off), which names its .pk3 files one per line.
    public static final String GROUP = ".modgroup";

    public static List<File> mods(Context c, int game) {
        List<File> r = new ArrayList<>();
        File[] files = modsDir(c, game).listFiles();
        if (files == null) return r;
        java.util.Set<String> inGroups = new java.util.HashSet<>();
        for (File f : files) {
            if (isGroup(f)) {
                r.add(f);
                for (String m : groupMembers(f)) inGroups.add(m.toLowerCase());
            }
        }
        for (File f : files) {
            String n = f.getName().toLowerCase();
            if (f.isFile() && (n.endsWith(".pk3") || n.endsWith(".pk3" + OFF)) && !inGroups.contains(modName(f).toLowerCase())) {
                r.add(f);
            }
        }
        r.sort((a, b) -> modName(a).compareToIgnoreCase(modName(b)));
        return r;
    }

    public static boolean isGroup(File f) {
        String n = f.getName().toLowerCase();
        return n.endsWith(GROUP) || n.endsWith(GROUP + OFF);
    }

    // A group's .pk3 file names (as when on).
    public static List<String> groupMembers(File group) {
        List<String> r = new ArrayList<>();
        try (java.io.BufferedReader in = new java.io.BufferedReader(new java.io.FileReader(group))) {
            for (String l; (l = in.readLine()) != null; ) {
                l = l.trim();
                if (!l.isEmpty() && !l.contains("/")) r.add(l);
            }
        } catch (IOException ignored) {
        }
        return r;
    }

    public static boolean modOn(File f) {
        return !f.getName().endsWith(OFF);
    }

    // The name shown: a group's without its ending ("Kriegs Europa"), a .pk3's as it is.
    public static String modName(File f) {
        String n = f.getName();
        if (!modOn(f)) n = n.substring(0, n.length() - OFF.length());
        if (n.toLowerCase().endsWith(GROUP)) n = n.substring(0, n.length() - GROUP.length());
        return n;
    }

    public static boolean setModOn(File f, boolean on) {
        if (modOn(f) == on) return true;
        boolean ok = true;
        if (isGroup(f)) {
            for (String m : groupMembers(f)) {
                if (!on && inOtherGroup(f.getParentFile(), m, modName(f), true)) continue;
                File from = new File(f.getParentFile(), on ? m + OFF : m);
                if (from.exists()) ok &= from.renameTo(new File(f.getParentFile(), on ? m : m + OFF));
            }
        }
        String base = modOn(f) ? f.getName() : f.getName().substring(0, f.getName().length() - OFF.length());
        return f.renameTo(new File(f.getParentFile(), on ? base : base + OFF)) && ok;
    }

    // Removes a mod: a group's .pk3 files too.
    public static boolean removeMod(File f) {
        boolean ok = true;
        if (isGroup(f)) {
            for (String m : groupMembers(f)) {
                if (inOtherGroup(f.getParentFile(), m, modName(f), false)) continue;
                File a = new File(f.getParentFile(), m), b = new File(f.getParentFile(), m + OFF);
                if (a.exists()) ok &= a.delete();
                if (b.exists()) ok &= b.delete();
            }
        }
        return f.delete() && ok;
    }

    // Whether a .pk3 is listed by a group other than this one (null: by any), or by one that is
    // on. Versions up to 2.5.1 let two mods share a file of the same name.
    private static boolean inOtherGroup(File dir, String pk3, String group, boolean onlyOn) {
        File[] files = dir.listFiles();
        if (files == null) return false;
        for (File g : files) {
            if (!isGroup(g) || (onlyOn && !modOn(g)) || (group != null && modName(g).equalsIgnoreCase(group))) continue;
            for (String m : groupMembers(g)) if (m.equalsIgnoreCase(pk3)) return true;
        }
        return false;
    }

    // The name a mod's .pk3 goes in under: its own, or "name~2.pk3" (~3...) when that one is
    // another mod's, which must be neither overwritten nor removed with this one. The engine
    // reads "~2" after the plain name, so the mod installed last still wins. Installing the same
    // mod again updates its files: a group's by the names it had (before), a single .pk3 by name.
    static String storedName(File dir, String name, String group, List<String> before) {
        String stem = name.substring(0, name.length() - 4);
        if (group != null) {
            for (String m : before) {
                boolean mine = m.equalsIgnoreCase(name)
                        || m.replaceFirst("~\\d+(\\.[^.]*)$", "$1").equalsIgnoreCase(name);
                if (mine && !inOtherGroup(dir, m, group, false)) return m;
            }
        }
        String free = null;
        for (int n = 1; n < 100 || free == null; n++) {
            String s = n == 1 ? name : stem + "~" + n + ".pk3";
            if (inOtherGroup(dir, s, null, false)) continue;
            boolean there = new File(dir, s).exists() || new File(dir, s + OFF).exists();
            if (there && group == null) return s;  // this same mod, being updated
            if (!there && free == null) free = s;
        }
        return free;
    }

    // How many .pk3 files a group holds (0 for a single .pk3).
    public static int groupSize(File f) {
        return isGroup(f) ? groupMembers(f).size() : 0;
    }

    // Top-level folders of the game's data: a zip whose files sit under one of these (at its
    // root or below some folder of its own) is a mod made of loose files.
    private static final String[] ASSET_DIRS = {"global", "textures", "sound", "music", "maps", "models",
            "ui", "scripts", "fonts", "gfx", "ubersound", "env", "video", "anims", "static", "sprites",
            "effects", "skins", "players"};

    // Installs mods picked with the system file picker. A .pk3 goes in as it is. From a .zip:
    // the .pk3 files inside it; or, when it has none, its game files packed into a .pk3. In a
    // zip, files under main / mainta / maintt go to that game, whatever folders come before
    // ("MyMod/main/global/..."); others go to the chosen game, from their game data folder on
    // ("MyMod/global/..." becomes "global/..."); anything else (a readme) is left out.
    // Returns the number of mods installed, or -1 with nothing usable.
    public static int importMods(Context c, List<Uri> uris, int game) throws IOException {
        ContentResolver cr = c.getContentResolver();
        int count = 0;
        byte[] buf = new byte[1 << 20];
        for (Uri u : uris) {
            String name = displayName(cr, u);
            String lower = name.toLowerCase();
            if (lower.endsWith(".pk3")) {
                try (InputStream in = cr.openInputStream(u)) {
                    File dir = modsDir(c, game, true);
                    String to = storedName(dir, name, null, null);
                    copy(in, new File(dir, to), buf);
                    new File(dir, to + OFF).delete();  // a reinstall: the new one, on
                }
                count++;
            } else if (lower.endsWith(".zip")) {
                count += importModZip(c, cr, u, name.substring(0, name.length() - 4), game, buf);
            }
        }
        return count == 0 ? -1 : count;
    }

    // ---- Saves -----------------------------------------------------------------------------
    //
    // Saved games, brought from a PC or another device: .sav files (with their .ssv and .tga),
    // or a .zip holding them. They go where the engine keeps its saves, home/<game>/save/omconfig
    // ("save/" + the config's name). A zip's main/, mainta/ or maintt/ folders pick the game;
    // otherwise they belong to the chosen campaign. Copied by the app, so the game can write over
    // them later (files put there by other means may be read-only to it).

    private static final String SAVE_FOLDER = "save/omconfig";

    private static boolean isSaveFile(String name) {
        String l = name.toLowerCase();
        return l.endsWith(".sav") || l.endsWith(".ssv") || l.endsWith(".tga");
    }

    // Imports saved games: {imported, already here, then imported per game}, or null if there
    // were none. A saved game
    // is three files (name.sav, .ssv, .tga); the game numbers them per map (m1l2a0000,
    // m1l2a0001...), so another device's often have the same names as this one's. One that is
    // already here (the same .sav) is left alone; a different one with a name taken here gets
    // the next free number, so nothing of this device's is written over.
    public static int[] importSaves(Context c, List<Uri> uris, int game) throws IOException {
        ContentResolver cr = c.getContentResolver();
        byte[] buf = new byte[1 << 16];
        // First everything into a scratch folder per game, then into place by saved game.
        File tmp = new File(c.getCacheDir(), "saves-import");
        deleteTree(tmp);
        try {
            for (Uri u : uris) {
                String name = displayName(cr, u);
                if (isSaveFile(name)) {
                    try (InputStream in = cr.openInputStream(u)) {
                        copy(in, scratch(tmp, game, name), buf);
                    }
                } else if (name.toLowerCase().endsWith(".zip")) {
                    try (java.util.zip.ZipInputStream zin = new java.util.zip.ZipInputStream(cr.openInputStream(u))) {
                        for (ZipEntry e; (e = zin.getNextEntry()) != null; ) {
                            String en = e.getName().replace('\\', '/');
                            String file = en.substring(en.lastIndexOf('/') + 1);
                            if (e.isDirectory() || !isSaveFile(file)) continue;
                            int g = game;
                            for (String seg : en.split("/")) {
                                for (int i = 0; i < FOLDERS.length; i++) if (seg.equalsIgnoreCase(FOLDERS[i])) g = i;
                            }
                            copy(zin, scratch(tmp, g, file), buf);
                        }
                    }
                }
            }
            int imported = 0, had = 0;
            int[] perGame = new int[FOLDERS.length];
            for (int g = 0; g < FOLDERS.length; g++) {
                File[] files = new File(tmp, FOLDERS[g]).listFiles();
                if (files == null) continue;
                java.util.Arrays.sort(files);
                File dir = null;
                for (File sav : files) {
                    String n = sav.getName();
                    if (!n.toLowerCase().endsWith(".sav")) continue;
                    String base = n.substring(0, n.length() - 4);
                    if (dir == null) dir = saveDir(c, g);
                    File here = new File(dir, base + ".sav");
                    // Already here, under its name or another (imported before and renamed).
                    if (alreadyHere(dir, here, sav, buf)) { had++; continue; }
                    String to = base;
                    if (here.exists() || new File(dir, base + ".ssv").exists()) to = freeName(dir, base);
                    for (String ext : new String[]{"sav", "ssv", "tga"}) {
                        File from = new File(sav.getParentFile(), base + "." + ext);
                        if (!from.exists()) continue;
                        if (ext.equals("ssv") && !to.equals(base)) renameInSummary(from, to);
                        try (InputStream in = new java.io.FileInputStream(from)) {
                            copy(in, new File(dir, to + "." + ext), buf);
                        }
                    }
                    imported++;
                    perGame[g]++;
                }
            }
            if (imported + had == 0) return null;
            int[] r = new int[2 + FOLDERS.length];
            r[0] = imported;
            r[1] = had;
            System.arraycopy(perGame, 0, r, 2, FOLDERS.length);
            return r;
        } finally {
            deleteTree(tmp);
        }
    }

    private static int readFull(InputStream in, byte[] buf) throws IOException {
        int n = 0;
        for (int r; n < buf.length && (r = in.read(buf, n, buf.length - n)) > 0; ) n += r;
        return n;
    }

    private static void deleteTree(File f) {
        File[] kids = f.listFiles();
        if (kids != null) for (File k : kids) deleteTree(k);
        f.delete();
    }

    private static File scratch(File tmp, int game, String name) throws IOException {
        File dir = new File(tmp, FOLDERS[game]);
        if (!dir.isDirectory() && !dir.mkdirs()) throw new IOException("Can't create " + dir);
        return new File(dir, name);
    }

    // The next free name for a saved game: its map's name and the next number not taken here.
    private static String freeName(File dir, String base) {
        String map = base.matches(".*\\d{4}") ? base.substring(0, base.length() - 4) : base;
        for (int n = 0; n < 10000; n++) {
            String name = map + String.format(java.util.Locale.ROOT, "%04d", n);
            if (!new File(dir, name + ".sav").exists() && !new File(dir, name + ".ssv").exists()) return name;
        }
        return base + "_" + System.currentTimeMillis();
    }

    // A saved game's summary (.ssv) names the game it belongs to, which is what the game's
    // Load menu loads: renamed, that name follows (savegamestruct_t: saveName, 64 bytes at 140).
    private static void renameInSummary(File ssv, String name) throws IOException {
        try (java.io.RandomAccessFile f = new java.io.RandomAccessFile(ssv, "rw")) {
            if (f.length() < 204) return;
            byte[] field = new byte[64];
            byte[] b = name.getBytes(java.nio.charset.StandardCharsets.US_ASCII);
            System.arraycopy(b, 0, field, 0, Math.min(b.length, 63));
            f.seek(140);
            f.write(field);
        }
    }

    private static boolean alreadyHere(File dir, File here, File sav, byte[] buf) throws IOException {
        if (here.exists() && sameFile(here, sav, buf)) return true;
        File[] all = dir.listFiles();
        if (all == null) return false;
        for (File f : all) {
            if (f.getName().toLowerCase().endsWith(".sav") && f.length() == sav.length() && sameFile(f, sav, buf)) return true;
        }
        return false;
    }

    private static boolean sameFile(File a, File b, byte[] buf) throws IOException {
        if (a.length() != b.length()) return false;
        byte[] other = new byte[buf.length];
        try (InputStream x = new java.io.FileInputStream(a); InputStream y = new java.io.FileInputStream(b)) {
            while (true) {
                int n = readFull(x, buf), m = readFull(y, other);
                if (n != m) return false;
                if (n == 0) return true;
                for (int i = 0; i < n; i++) if (buf[i] != other[i]) return false;
            }
        }
    }

    // Every game's saved games in one zip, as <game folder>/save/omconfig/<file> (the layout
    // of a PC's OpenMoHAA home folder, and what importSaves reads back). Returns the number of
    // saved games (.sav) written.
    public static int exportSaves(Context c, java.io.OutputStream out) throws IOException {
        int count = 0;
        byte[] buf = new byte[1 << 16];
        try (java.util.zip.ZipOutputStream zout = new java.util.zip.ZipOutputStream(out)) {
            for (int g = 0; g < FOLDERS.length; g++) {
                File[] files = new File(modsDir(c, g), SAVE_FOLDER).listFiles();
                if (files == null) continue;
                java.util.Arrays.sort(files);
                for (File f : files) {
                    if (!f.isFile() || !isSaveFile(f.getName())) continue;
                    ZipEntry e = new ZipEntry(FOLDERS[g] + "/" + SAVE_FOLDER + "/" + f.getName());
                    e.setTime(f.lastModified());
                    zout.putNextEntry(e);
                    try (InputStream in = new java.io.FileInputStream(f)) {
                        for (int n; (n = in.read(buf)) > 0; ) zout.write(buf, 0, n);
                    }
                    zout.closeEntry();
                    if (f.getName().toLowerCase().endsWith(".sav")) count++;
                }
            }
        }
        return count;
    }

    // Whether any game has a saved game to export.
    public static boolean hasSaves(Context c) {
        for (int g = 0; g < FOLDERS.length; g++) {
            File[] files = new File(modsDir(c, g), SAVE_FOLDER).listFiles();
            if (files == null) continue;
            for (File f : files) if (f.getName().toLowerCase().endsWith(".sav")) return true;
        }
        return false;
    }

    private static File saveDir(Context c, int game) throws IOException {
        File dir = new File(modsDir(c, game), SAVE_FOLDER);
        if (!dir.isDirectory() && !dir.mkdirs()) throw new IOException("Can't create " + dir);
        return dir;
    }

    private static File modsDir(Context c, int game, boolean create) throws IOException {
        File dir = modsDir(c, game);
        if (create && !dir.isDirectory() && !dir.mkdirs()) throw new IOException("Can't create " + dir);
        return dir;
    }

    // Where a file in a mod zip belongs: {game, path inside the game's data}, or null.
    private static Object[] placeInMod(String entry, int game) {
        String[] seg = entry.replace('\\', '/').split("/");
        for (int i = 0; i < seg.length - 1; i++) {
            for (int g = 0; g < FOLDERS.length; g++) {
                if (seg[i].equalsIgnoreCase(FOLDERS[g])) return new Object[]{g, join(seg, i + 1)};
            }
        }
        for (int i = 0; i < seg.length - 1; i++) {
            for (String a : ASSET_DIRS) if (seg[i].equalsIgnoreCase(a)) return new Object[]{game, join(seg, i)};
        }
        return null;
    }

    private static String join(String[] seg, int from) {
        StringBuilder b = new StringBuilder();
        for (int i = from; i < seg.length; i++) {
            if (seg[i].isEmpty()) continue;
            if (b.length() > 0) b.append('/');
            b.append(seg[i]);
        }
        return b.toString();
    }

    private static int importModZip(Context c, ContentResolver cr, Uri u, String base, int game, byte[] buf)
            throws IOException {
        // First look: .pk3 files inside, or game files.
        boolean loose = false;
        java.util.Map<Integer, java.util.Set<String>> inside = new java.util.HashMap<>();
        try (java.util.zip.ZipInputStream zin = new java.util.zip.ZipInputStream(cr.openInputStream(u))) {
            for (ZipEntry e; (e = zin.getNextEntry()) != null; ) {
                if (e.isDirectory()) continue;
                String en = e.getName().replace('\\', '/');
                if (en.toLowerCase().endsWith(".pk3")) {
                    Object[] p = placeInMod(en, game);
                    inside.computeIfAbsent(p != null ? (Integer) p[0] : game, k -> new java.util.HashSet<>())
                            .add(en.substring(en.lastIndexOf('/') + 1).toLowerCase());
                } else if (placeInMod(e.getName(), game) != null) loose = true;
            }
        }
        boolean pk3s = !inside.isEmpty();
        if (!pk3s && !loose) return 0;
        // Several .pk3 files from one zip are one mod: listed, switched and removed together.
        java.util.Map<Integer, List<String>> before = new java.util.HashMap<>();  // the groups' files so far
        for (java.util.Map.Entry<Integer, java.util.Set<String>> ie : inside.entrySet()) {
            File dir = modsDir(c, ie.getKey(), true);
            File on = new File(dir, base + GROUP), off = new File(dir, base + GROUP + OFF);
            File old = on.exists() ? on : off;
            if (old.exists()) before.put(ie.getKey(), groupMembers(old));
            else if (ie.getValue().size() > 1) before.put(ie.getKey(), new ArrayList<>());
        }
        int count = 0;
        java.util.Map<Integer, java.util.zip.ZipOutputStream> packs = new java.util.HashMap<>();
        java.util.Map<Integer, java.util.Map<String, String>> stored = new java.util.HashMap<>();
        java.util.Map<Integer, File> parts = new java.util.HashMap<>();
        try (java.util.zip.ZipInputStream zin = new java.util.zip.ZipInputStream(cr.openInputStream(u))) {
            for (ZipEntry e; (e = zin.getNextEntry()) != null; ) {
                if (e.isDirectory()) continue;
                String en = e.getName().replace('\\', '/');
                if (pk3s) {
                    if (!en.toLowerCase().endsWith(".pk3")) continue;
                    Object[] p = placeInMod(en, game);
                    int g = p != null ? (Integer) p[0] : game;
                    String pn = en.substring(en.lastIndexOf('/') + 1);
                    File dir = modsDir(c, g, true);
                    java.util.Map<String, String> names = stored.computeIfAbsent(g, k -> new java.util.LinkedHashMap<>());
                    String to = names.get(pn.toLowerCase());
                    if (to == null) {
                        to = storedName(dir, pn, before.containsKey(g) ? base : null, before.get(g));
                        names.put(pn.toLowerCase(), to);
                    }
                    copy(zin, new File(dir, to), buf);
                    new File(dir, to + OFF).delete();  // a reinstall: the new one, on
                    continue;
                }
                Object[] p = placeInMod(en, game);
                if (p == null) continue;
                int g = (Integer) p[0];
                java.util.zip.ZipOutputStream out = packs.get(g);
                if (out == null) {
                    File part = new File(modsDir(c, g, true), base + ".pk3.part");
                    parts.put(g, part);
                    out = new java.util.zip.ZipOutputStream(new java.io.BufferedOutputStream(new FileOutputStream(part)));
                    packs.put(g, out);
                }
                out.putNextEntry(new ZipEntry((String) p[1]));
                int n;
                while ((n = zin.read(buf)) > 0) out.write(buf, 0, n);
                out.closeEntry();
            }
        } finally {
            for (java.util.zip.ZipOutputStream out : packs.values()) out.close();
        }
        for (java.util.Map.Entry<Integer, java.util.Map<String, String>> ge : stored.entrySet()) {
            count++;
            if (!before.containsKey(ge.getKey())) continue;
            File dir = modsDir(c, ge.getKey(), true);
            new File(dir, base + GROUP + OFF).delete();
            try (java.io.Writer w = new java.io.OutputStreamWriter(new FileOutputStream(new File(dir, base + GROUP)),
                    java.nio.charset.StandardCharsets.UTF_8)) {
                for (String n : ge.getValue().values()) w.write(n + "\n");
            }
        }
        for (java.util.Map.Entry<Integer, File> pe : parts.entrySet()) {
            File part = pe.getValue();
            File to = new File(part.getParentFile(), storedName(part.getParentFile(), base + ".pk3", null, null));
            if (to.exists() && !to.delete()) throw new IOException("Can't replace " + to);
            if (!part.renameTo(to)) throw new IOException("Can't write " + to);
            new File(to.getPath() + OFF).delete();
            count++;
        }
        return count;
    }

    private static String displayName(ContentResolver cr, Uri u) {
        try (Cursor cur = cr.query(u, new String[]{android.provider.OpenableColumns.DISPLAY_NAME}, null, null, null)) {
            if (cur != null && cur.moveToFirst() && !cur.isNull(0)) return cur.getString(0);
        }
        String p = u.getLastPathSegment();
        return p != null ? p.substring(p.lastIndexOf('/') + 1) : "mod.pk3";
    }

    // Copies without closing the input (it may be a zip entry); writes through a .part file.
    private static void copy(InputStream in, File to, byte[] buf) throws IOException {
        File part = new File(to.getParentFile(), to.getName() + ".part");
        try (OutputStream out = new FileOutputStream(part)) {
            int n;
            while ((n = in.read(buf)) > 0) out.write(buf, 0, n);
        }
        if (to.exists() && !to.delete()) throw new IOException("Can't replace " + to);
        if (!part.renameTo(to)) throw new IOException("Can't write " + to);
    }

    // ---- Pictures --------------------------------------------------------------------------

    // The pictures the game takes of the scene with each saved game (256x256, the whole screen
    // squeezed in), newest first, for the brightness preview. Saves made on a briefing screen
    // are left out: they show a menu, not the game.
    public static List<File> savePictures(Context c, int game, int max) {
        List<File> out = new ArrayList<>();
        File[] files = new File(modsDir(c, game), SAVE_FOLDER).listFiles();
        if (files == null) return out;
        for (File f : files) {
            String n = f.getName().toLowerCase();
            if (n.endsWith(".tga") && !n.startsWith("briefing") && f.length() > 18) out.add(f);
        }
        java.util.Collections.sort(out, (a, b) -> Long.compare(b.lastModified(), a.lastModified()));
        return out.size() > max ? new ArrayList<>(out.subList(0, max)) : out;
    }

    // A random mission briefing picture from the player's own Allied Assault files (main/
    // Pak1.pk3), for the launcher's background; null if there are none.
    public static Bitmap briefingPicture(Context c) {
        File main = new File(gameDir(c), "main");
        String[] names = main.list();
        if (names == null) return null;
        for (String n : names) {
            if (!n.equalsIgnoreCase("pak1.pk3")) continue;
            try (ZipFile zip = new ZipFile(new File(main, n))) {
                List<ZipEntry> pics = new ArrayList<>();
                for (Enumeration<? extends ZipEntry> e = zip.entries(); e.hasMoreElements(); ) {
                    ZipEntry z = e.nextElement();
                    String path = z.getName().toLowerCase();
                    if (path.startsWith("textures/mohmenu/briefing/") && path.endsWith(".tga")) pics.add(z);
                }
                if (pics.isEmpty()) return null;
                ZipEntry pick = pics.get(new Random().nextInt(pics.size()));
                try (InputStream in = zip.getInputStream(pick)) {
                    return Tga.decode(in);
                }
            } catch (IOException | RuntimeException e) {
                return null;
            }
        }
        return null;
    }
}
