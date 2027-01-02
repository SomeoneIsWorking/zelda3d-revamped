package io.github.someoneisworking.zelda3d_revamped;

import android.content.Intent;
import android.content.pm.ApplicationInfo;
import android.os.Bundle;
import android.os.PowerManager;
import android.view.InputDevice;
import android.view.KeyEvent;

import io.github.someoneisworking.android.AndroidActivity;

import java.io.IOException;
import java.util.Arrays;
import java.util.List;

/** The app's one activity: starts z3d as the desktop's launcher does (AppFiles) and turns Back into Escape. */
public final class GameActivity extends AndroidActivity {
    /** A debug build's own command line: {@code am start ... --esa z3d.args --rom,<path>,...}. */
    private static final String ARGUMENTS = "z3d.args";
    /** A debug build's own environment, as the tools' runs set it: {@code --esa z3d.env Z3D_SILENT=1,...}. */
    private static final String ENVIRONMENT = "z3d.env";
    static final int FOLDER_REQUEST = 1;
    /** Shorter than Android waits for an activity before it calls the app hung. */
    private static final int STOP_LIMIT_MS = 4000;
    /** The longest the phone is kept awake for a game that is still being written. */
    private static final int AWAKE_LIMIT_MS = 20000;

    private ChosenFolders folders;

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        folders = new ChosenFolders(this);
        super.onCreate(savedInstanceState);
    }

    @Override
    protected void onActivityResult(int requestCode, int resultCode, Intent data) {
        if (requestCode == FOLDER_REQUEST) {
            folders.onResult(resultCode, data);
            return;
        }
        super.onActivityResult(requestCode, resultCode, data);
    }

    /**
     * Android may end the app once this returns, and gives it less of the processor: the game that is being left is on
     * the disk by then (app/src/suspended_game.hpp). On a slow phone it is not: the phone stays awake until it is.
     */
    @Override
    protected void onStop() {
        super.onStop();
        if (awaitLeave(STOP_LIMIT_MS)) {
            return;
        }
        PowerManager.WakeLock awake = ((PowerManager) getSystemService(POWER_SERVICE))
                .newWakeLock(PowerManager.PARTIAL_WAKE_LOCK, "zelda3d-revamped:leaving");
        awake.acquire(AWAKE_LIMIT_MS);
        new Thread(() -> {
            awaitLeave(AWAKE_LIMIT_MS);
            if (awake.isHeld()) {
                awake.release();
            }
        }, "leaving").start();
    }

    /** Whether the game that is being left is on the disk, or none is, within the time. */
    private static native boolean awaitLeave(int limitMs);

    // For native code (app/src/chosen_folders_android.cpp).

    public void askFolder(String name) {
        folders.ask(name);
    }

    public int takeFolderAnswer() {
        return folders.takeAnswer();
    }

    @Override
    protected String[] getArguments() {
        // SDL asks on the thread the app runs on, so unpacking holds up no part of Android's own.
        try {
            AppFiles files = new AppFiles(this);
            files.unpack();
            List<String> arguments = files.arguments();
            // The recent apps list starts the app with the intent it was first started with: a tool's run is not repeated.
            boolean fromRecents = (getIntent().getFlags() & Intent.FLAG_ACTIVITY_LAUNCHED_FROM_HISTORY) != 0;
            if ((getApplicationInfo().flags & ApplicationInfo.FLAG_DEBUGGABLE) != 0 && !fromRecents) {
                for (String variable : given(ENVIRONMENT)) {
                    String[] parts = variable.split("=", 2);
                    nativeSetenv(parts[0], parts.length == 2 ? parts[1] : "");
                }
                List<String> command = given(ARGUMENTS);
                if (!command.isEmpty()) {
                    arguments = files.directArguments(command);
                }
            }
            return arguments.toArray(new String[0]);
        } catch (IOException error) {
            throw new IllegalStateException("the app's files cannot be unpacked", error);
        }
    }

    private List<String> given(String extra) {
        String[] words = getIntent().getStringArrayExtra(extra);
        return words == null ? List.of() : Arrays.asList(words);
    }

    /** The manifest holds the orientation; SDL would free it for a window that can be resized. */
    @Override
    public void setOrientationBis(int width, int height, boolean resizable, String hint) {
    }

    @Override
    public boolean dispatchKeyEvent(KeyEvent event) {
        // A pad's own Back is a button of the game's.
        if (event.getKeyCode() == KeyEvent.KEYCODE_BACK && !event.isFromSource(InputDevice.SOURCE_GAMEPAD)) {
            return super.dispatchKeyEvent(new KeyEvent(event.getDownTime(), event.getEventTime(), event.getAction(),
                    KeyEvent.KEYCODE_ESCAPE, event.getRepeatCount(), event.getMetaState(), event.getDeviceId(), 0,
                    event.getFlags(), InputDevice.SOURCE_KEYBOARD));
        }
        return super.dispatchKeyEvent(event);
    }
}
