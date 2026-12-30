package dev.nxnative.android;

import android.app.AlertDialog;
import android.content.ContentResolver;
import android.content.Context;
import android.content.Intent;
import android.database.Cursor;
import android.net.Uri;
import android.provider.OpenableColumns;
import android.widget.Toast;

import java.io.File;
import java.io.IOException;
import java.io.InputStream;
import java.util.ArrayList;
import java.util.List;
import java.util.Set;

/**
 * Game settings' Mods row for a game whose profile has the mods key: a sheet that lists the game's mods (a tap turns one on or off or removes it), imports a .zip as a new one
 * and sets the mods' save aside so the next start copies the player's again. The folders and the checks are Mods.java's and ModFit.java's; this class is the picker and the
 * dialogs. Only &lt;files&gt;/mods/&lt;title ID&gt;/ is written, never a dump or the player's save.
 */
final class ModsUi {
    private ModsUi() {}

    static final int PICK_MOD = 63;
    private static Game pendingFor;

    static File root(Context c, String titleId) { return Mods.root(c.getFilesDir(), titleId); }

    /** The row, into Game settings' Game options */
    static void row(MainActivity a, Game g, java.util.function.Consumer<Ui.Setting> add, Runnable again) {
        File root = root(a, g.titleId);
        int on = Mods.on(root, Prefs.modsOff(a, g.titleId)), all = Mods.list(root).size();
        add.accept(new Ui.Setting(a, "🧩", Tx.s(R.string.game_mods), v -> sheet(a, g, again))
                .value(all == 0 ? Tx.s(R.string.game_mods_none) : Tx.s(R.string.game_mods_on_of, on, all))
                .badge(Tx.s(R.string.game_experimental)).note(Tx.s(R.string.game_mods_note) + " " + Tx.s(R.string.game_mods_save_note)).chevron(a));
    }

    /** The save a start with a mod on plays (GameActivity.modSave) */
    static File save(Context c, String titleId) { return Mods.saveFolder(AppStorage.save(c, titleId)); }

    /** The Mods sheet: one line per mod, then Import, and the mods' save when there is one */
    static void sheet(MainActivity a, Game g, Runnable again) {
        File root = root(a, g.titleId);
        Set<String> off = Prefs.modsOff(a, g.titleId);
        List<File> mods = Mods.list(root);
        List<String> items = new ArrayList<>();
        for (File f : mods) items.add(f.getName() + "  ·  " + Tx.s(off.contains(f.getName()) ? R.string.game_off : R.string.game_mods_on));
        items.add(Tx.s(R.string.game_mods_import));
        if (SaveMigrate.hasSave(save(a, g.titleId))) items.add(Tx.s(R.string.game_mods_save_over));
        new PadFocus.Builder(a).setTitle(Tx.s(R.string.game_mods_title, g.name)).setItems(items.toArray(new String[0]), (d, w) -> {
            if (w == mods.size()) {
                pendingFor = g;
                a.startActivityForResult(new Intent(Intent.ACTION_OPEN_DOCUMENT).addCategory(Intent.CATEGORY_OPENABLE).setType("*/*"), PICK_MOD);
                return;
            }
            if (w > mods.size()) { saveOver(a, g, again); return; }
            File f = mods.get(w);
            boolean isOff = off.contains(f.getName());
            new PadFocus.Builder(a).setTitle(f.getName() + " · " + Tx.s(R.string.game_mods_files, Mods.countFiles(f)))
                    .setItems(new String[] {Tx.s(isOff ? R.string.game_mods_turn_on : R.string.game_mods_turn_off), Tx.s(R.string.game_mods_remove)}, (x, k) -> {
                        if (k == 0) { Prefs.modOff(a, g.titleId, f.getName(), !isOff); again.run(); return; }
                        new PadFocus.Builder(a).setTitle(Tx.s(R.string.game_mods_remove_q, f.getName())).setMessage(Tx.s(R.string.game_mods_remove_note))
                                .setPositiveButton(Tx.s(R.string.game_mods_remove), (y, z) -> { Mods.remove(root, f.getName()); Prefs.modOff(a, g.titleId, f.getName(), false); again.run(); })
                                .setNegativeButton(Tx.s(R.string.common_cancel), null).show();
                    }).setNegativeButton(Tx.s(R.string.common_cancel), null).show();
        }).setNegativeButton(Tx.s(R.string.common_close), null).show();
    }

    /** The mods' save set aside (Mods.setAside: renamed, kept): the next start with a mod on makes a new copy of the player's */
    private static void saveOver(MainActivity a, Game g, Runnable again) {
        new PadFocus.Builder(a).setTitle(Tx.s(R.string.game_mods_save_over_q)).setMessage(Tx.s(R.string.game_mods_save_over_note))
                .setPositiveButton(Tx.s(R.string.game_mods_save_over_do), (d, w) -> {
                    if (SaveUi.gameRunning(a, g)) { a.error(Tx.s(R.string.err_game_running_stop_first, g.name)); return; }
                    File mod = save(a, g.titleId);
                    try (SaveStore.Lock l = SaveStore.lock(mod)) {
                        Mods.setAside(mod, SaveUi.stamp());
                    } catch (IOException e) {
                        a.error(e.getMessage());
                    }
                    again.run();
                }).setNegativeButton(Tx.s(R.string.common_cancel), null).show();
    }

    /** MainActivity.onActivityResult: the zip of Import mod…, unpacked off the main thread (a mod can be gigabytes) and fitted to the game's own file list */
    static boolean documentResult(MainActivity a, int request, Uri doc) {
        if (request != PICK_MOD) return false;
        Game g = pendingFor;
        pendingFor = null;
        if (g == null || doc == null) return true;
        ContentResolver cr = a.getContentResolver();
        File root = root(a, g.titleId);
        AlertDialog wait = new PadFocus.Builder(a).setMessage(Tx.s(R.string.game_mods_importing)).setCancelable(false).show();
        new Thread(() -> {
            Mods.Imported r = null;
            String err = null;
            try (InputStream in = cr.openInputStream(doc)) {
                if (in == null) throw new IOException("the file cannot be opened");
                r = Mods.importZip(in, root, name(cr, doc), files(g));
            } catch (IOException | RuntimeException e) {
                err = String.valueOf(e.getMessage());
            }
            Mods.Imported got = r;
            String why = err;
            a.runOnUiThread(() -> {
                if (a.isFinishing() || a.isDestroyed()) return;
                wait.dismiss();
                a.gameSettingsTop();
                if (got == null) a.error(Tx.s(R.string.game_mods_refused, why)); else imported(a, got);
            });
        }, "nx-mod").start();
        return true;
    }

    /** The game's own file list, null when it cannot be read: the zip is then taken as it is */
    private static ModFit.Tree files(Game g) {
        try {
            String romfs = Pack.read(new File(g.packDir)).romfsPath(new File(g.gameDir));
            return romfs == null ? null : GameTree.of(romfs);
        } catch (IOException | RuntimeException e) {
            return null;
        }
    }

    /** What the import found: how much of the mod the game takes, and what of it cannot do here what it does elsewhere */
    private static void imported(MainActivity a, Mods.Imported r) {
        if (r.fit == null) { Toast.makeText(a, Tx.s(R.string.game_mods_imported, r.dir.getName(), r.files), Toast.LENGTH_LONG).show(); return; }
        StringBuilder m = new StringBuilder(r.fit.replaced > 0 ? Tx.s(R.string.game_mods_done, r.fit.replaced) : "");
        if (r.fit.rules) m.append(m.length() > 0 ? "\n\n" : "").append(Tx.s(R.string.game_mods_done_rules));
        if (r.update) m.append("\n\n").append(Tx.s(R.string.game_mods_done_update));
        if (r.fit.extra > 0) m.append("\n\n").append(Tx.s(R.string.game_mods_done_extra, r.fit.extra, r.fit.extras.get(0)));
        if (r.programs > 0) m.append("\n\n").append(Tx.s(R.string.game_mods_done_programs, r.programs));
        int media = EldenMods.media(r.dir);
        if (media > 0) m.append("\n\n").append(Tx.s(R.string.game_mods_done_media, media));
        m.append("\n\n").append(Tx.s(R.string.game_mods_save_note));
        Ui.explain(a, Tx.s(r.update ? R.string.game_mods_done_title_update : R.string.game_mods_done_title, r.dir.getName()), m, null).setPositiveButton(android.R.string.ok, null).show();
    }

    private static String name(ContentResolver cr, Uri doc) {
        try (Cursor c = cr.query(doc, new String[] {OpenableColumns.DISPLAY_NAME}, null, null, null)) {
            if (c != null && c.moveToFirst() && !c.isNull(0)) return c.getString(0);
        } catch (RuntimeException ignored) { }
        String p = doc.getLastPathSegment();
        return p == null ? "mod" : p;
    }

    /** The overlay folders for a start: the mods that are on, "" when the game has none or the profile has no mods key */
    static String overlay(Context c, String titleId) {
        Profile p = Profile.of(titleId);
        return p == null || !p.mods ? "" : Mods.overlay(root(c, titleId), Prefs.modsOff(c, titleId));
    }
}
