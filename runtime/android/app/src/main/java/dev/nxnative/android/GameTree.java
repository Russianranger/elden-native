package dev.nxnative.android;

import java.io.File;
import java.io.IOException;
import java.util.HashMap;
import java.util.Map;

/** The file list of a game's RomFS, for the import of a mod (ModFit.Tree). Names only: no file is read. No Android classes: GameTreeJvmTest runs it on the JVM */
final class GameTree {
    private GameTree() {}

    /** The files a start uses (Pack.romfsPath): a RomFS folder, or a package in a .nup (&lt;file&gt;.nup:&lt;selector&gt;/romfs) */
    static ModFit.Tree of(String romfs) throws IOException {
        Nup.Ref r = Nup.parse(romfs);
        if (r == null) {
            File dir = new File(romfs);
            return folder -> {
                File[] l = (folder.isEmpty() ? dir : new File(dir, folder)).listFiles();
                if (l == null) return null;
                Map<String, Boolean> m = new HashMap<>();
                for (File f : l) m.put(f.getName(), f.isDirectory());
                return m;
            };
        }
        Nup nup = Nup.open(new File(r.path));
        Nup.Pkg p = r.selector == null ? nup.newest() : nup.find(r.selector);
        if (p == null) throw new IOException(romfs + ": no such package");
        Map<String, Nup.Node> seen = new HashMap<>();   // the folders met so far: each is asked for after the one that holds it
        seen.put("", nup.lookup(p, r.sub.isEmpty() ? "romfs" : r.sub));
        return folder -> {
            Nup.Node at = seen.get(folder);
            if (at == null || !at.dir) return null;
            Map<String, Boolean> m = new HashMap<>();
            for (Nup.Node n : nup.children(at)) {
                m.put(n.name, n.dir);
                if (n.dir) seen.put(folder.isEmpty() ? n.name : folder + "/" + n.name, n);
            }
            return m;
        };
    }
}
