package io.github.someoneisworking.zelda3d_revamped;

import android.content.Context;
import android.content.Intent;
import android.util.Log;

import io.github.someoneisworking.android.AndroidDocumentTree;

import java.io.IOException;
import java.util.ArrayList;
import java.util.HashMap;
import java.util.List;
import java.util.Map;

/**
 * The folders the player chose in Android's folder picker, and their files opened for native code.
 *
 * <p>Android grants a chosen folder to the document provider's callers and to no file path, and refuses to
 * open a provider's descriptor again through /proc/self/fd. So a file here is named
 * {@code content://chosen/<folder>/<path in it>}, and each opening asks the provider for a new descriptor,
 * with a position of its own. Nothing is copied.</p>
 *
 * <p>The static methods are called over JNI from any thread, by app/src/chosen_folders_android.cpp and,
 * under the names of its own Android frontend, by the core (common/android_utils.h).</p>
 */
final class ChosenFolders {
    private static final String TAG = "ChosenFolders";
    private static final String ROOT = "content://chosen/";
    /** Deeper files are left out: what counts is a dump in the folder or a mod's archive. */
    private static final int DEEPEST = 8;

    /** Each folder used since the start, by its name. */
    private static final Map<String, AndroidDocumentTree> TREES = new HashMap<>();
    private static Context context;

    private final GameActivity activity;
    private String asking;
    /** The answer to the last question, until it is taken: whether a folder was chosen. */
    private boolean answered;
    private boolean accepted;

    ChosenFolders(GameActivity activity) {
        this.activity = activity;
        synchronized (TREES) {
            context = activity.getApplicationContext();
        }
    }

    /** Opens the system's picker for the folder `name`. */
    synchronized void ask(String name) {
        asking = name;
        answered = false;
        activity.runOnUiThread(() -> {
            if (!AndroidDocumentTree.pick(activity, GameActivity.FOLDER_REQUEST, "Download")) {
                answer(false);
            }
        });
    }

    /** The picker's result, on the activity's thread. */
    synchronized void onResult(int resultCode, Intent data) {
        boolean chosen = false;
        try {
            AndroidDocumentTree tree = AndroidDocumentTree.accept(activity, resultCode, data, asking);
            if (tree != null) {
                synchronized (TREES) {
                    TREES.put(asking, tree);
                }
                chosen = true;
            }
        } catch (IOException error) {
            Log.e(TAG, "the folder is not kept", error);
        }
        answer(chosen);
    }

    private synchronized void answer(boolean chosen) {
        answered = true;
        accepted = chosen;
    }

    /** -1 while the question is open, then once 1 for a folder chosen or 0 for none. */
    synchronized int takeAnswer() {
        if (!answered) {
            return -1;
        }
        answered = false;
        return accepted ? 1 : 0;
    }

    /** A file or folder of a chosen folder: its tree, and its path there. */
    private static final class Place {
        final AndroidDocumentTree tree;
        final String path;

        private Place(AndroidDocumentTree tree, String path) {
            this.tree = tree;
            this.path = path;
        }

        /** Null for a name that is not ours, and when Android has taken the grant back. */
        static Place of(String uri) {
            if (!uri.startsWith(ROOT)) {
                return null;
            }
            String[] parts = uri.substring(ROOT.length()).split("/", 2);
            AndroidDocumentTree tree;
            synchronized (TREES) {
                tree = TREES.computeIfAbsent(parts[0], name -> AndroidDocumentTree.remembered(context, name));
            }
            return tree == null ? null : new Place(tree, parts.length == 2 ? parts[1] : "");
        }

        /** What AndroidDocumentTree.status gives: 1 first for a folder, then the size. Null for nothing there. */
        static long[] status(String uri) {
            Place place = of(uri);
            return place == null ? null : place.tree.status(place.path);
        }
    }

    /** A new descriptor of the file `uri` to read; -1 when it does not open. */
    public static int openContentUri(String uri, String mode) {
        Place place = Place.of(uri);
        if (place == null || !mode.equals("r")) {
            return -1;
        }
        return Math.max(place.tree.openDescriptor(place.path, "r", false, false), -1);
    }

    public static boolean fileExists(String uri) {
        return Place.status(uri) != null;
    }

    public static boolean isDirectory(String uri) {
        long[] status = Place.status(uri);
        return status != null && status[0] == 1;
    }

    public static long getSize(String uri) {
        long[] status = Place.status(uri);
        return status == null ? 0 : status[1];
    }

    /** The paths in the folder `uri` of every file under it; none when it cannot be read. */
    public static String[] files(String uri) {
        List<String> found = new ArrayList<>();
        Place place = Place.of(uri);
        if (place != null) {
            collect(place, "", 0, found);
        }
        return found.toArray(new String[0]);
    }

    private static void collect(Place root, String path, int depth, List<String> found) {
        String[] names = root.tree.children(join(root.path, path));
        if (names == null) {
            Log.w(TAG, "cannot list " + path);
            return;
        }
        for (String name : names) {
            String child = join(path, name);
            long[] status = root.tree.status(join(root.path, child));
            if (status == null) {
                continue;
            }
            if (status[0] != 1) {
                found.add(child);
            } else if (depth < DEEPEST) {
                collect(root, child, depth + 1, found);
            }
        }
    }

    private static String join(String folder, String name) {
        return folder.isEmpty() || name.isEmpty() ? folder + name : folder + "/" + name;
    }
}
