package io.github.someoneisworking.zelda3d_revamped;

import android.content.Context;

import java.io.ByteArrayOutputStream;
import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.nio.file.Files;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;
import java.util.zip.ZipEntry;
import java.util.zip.ZipInputStream;

/**
 * Where the app's files lie and how z3d is started on them.
 *
 * <pre>
 * getExternalFilesDir      the player's data, laid out as the desktop's user folder
 * getFilesDir/package      the package folder (tools/z3dmods/package_android.py), unpacked from the APK
 *     kit/ assets/ fonts/ licenses/
 * </pre>
 */
final class AppFiles {
    private static final String ARCHIVE = "package.zip";
    /** Names the archive's contents; the unpacked folder holds a copy of the one it was made from. */
    private static final String STAMP = "package.stamp";
    /**
     * What the options' Auto resolution means here, 1600x960: a tablet's GPU draws interpolated frames
     * in time up to it, and not at the screen's own size (docs/plans/0092-android-and-touch.md).
     */
    private static final String RENDER_SCALE = "4";

    private final Context context;
    private final File user;
    private final File unpacked;

    AppFiles(Context context) throws IOException {
        this.context = context;
        user = context.getExternalFilesDir(null);
        if (user == null) {
            throw new IOException("the shared storage is not mounted");
        }
        unpacked = new File(context.getFilesDir(), "package");
    }

    /** z3d's command line for the title picker (tools/z3dmods/play.py picker_args). */
    List<String> arguments() {
        List<String> arguments = new ArrayList<>(
                List.of("--kit", new File(unpacked, "kit").getPath(), "--resolution", RENDER_SCALE));
        arguments.addAll(shared());
        return arguments;
    }

    /** z3d's command line with `given` in the picker's place. */
    List<String> directArguments(List<String> given) {
        List<String> arguments = new ArrayList<>(given);
        arguments.addAll(shared());
        return arguments;
    }

    private List<String> shared() {
        return List.of("--font", new File(unpacked, "fonts/OpenSans-Bold.ttf").getPath(),
                "--assets", new File(unpacked, "assets").getPath(), "--user", user.getPath());
    }

    /** Unpacks the APK's package folder, unless the folder there was made from the same one. */
    void unpack() throws IOException {
        byte[] stamp;
        try (InputStream in = context.getAssets().open(STAMP)) {
            stamp = readAll(in);
        }
        File made = new File(unpacked, STAMP);
        if (made.isFile() && Arrays.equals(Files.readAllBytes(made.toPath()), stamp)) {
            return;
        }
        File staging = new File(context.getFilesDir(), "package.partial");
        delete(staging);
        try (ZipInputStream archive = new ZipInputStream(context.getAssets().open(ARCHIVE))) {
            byte[] buffer = new byte[1 << 16];
            for (ZipEntry entry = archive.getNextEntry(); entry != null; entry = archive.getNextEntry()) {
                File file = new File(staging, entry.getName());
                Files.createDirectories(file.getParentFile().toPath());
                try (OutputStream out = new FileOutputStream(file)) {
                    for (int got = archive.read(buffer); got > 0; got = archive.read(buffer)) {
                        out.write(buffer, 0, got);
                    }
                }
            }
        }
        // The stamp goes in last: a folder with it is whole.
        Files.write(new File(staging, STAMP).toPath(), stamp);
        delete(unpacked);
        Files.move(staging.toPath(), unpacked.toPath());
    }

    private static byte[] readAll(InputStream in) throws IOException {
        ByteArrayOutputStream out = new ByteArrayOutputStream();
        byte[] buffer = new byte[4096];
        for (int got = in.read(buffer); got > 0; got = in.read(buffer)) {
            out.write(buffer, 0, got);
        }
        return out.toByteArray();
    }

    /** Removes `file` and what is in it; a link goes, not what it names. */
    static void delete(File file) throws IOException {
        File[] children = Files.isSymbolicLink(file.toPath()) ? null : file.listFiles();
        if (children != null) {
            for (File child : children) {
                delete(child);
            }
        }
        Files.deleteIfExists(file.toPath());
    }
}
