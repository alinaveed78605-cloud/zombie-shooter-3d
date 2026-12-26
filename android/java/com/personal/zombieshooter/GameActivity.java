package com.personal.zombieshooter;

import android.app.NativeActivity;
import android.content.pm.ActivityInfo;
import android.os.Build;
import android.os.Bundle;
import android.view.View;
import android.view.WindowManager;

// Full screen without system bars, screen stays on, volume keys change the game sound.
public class GameActivity extends NativeActivity {
    // the 3D game keeps the player's choice in screen.txt: 1 = portrait, 0 = landscape; without the file the manifest decides
    private int savedChoice() {
        try (java.io.FileInputStream f = new java.io.FileInputStream(new java.io.File(getFilesDir(), "screen.txt"))) { return f.read(); } catch (java.io.IOException e) { return -1; }
    }
    private void apply(boolean portrait) { setRequestedOrientation(portrait ? ActivityInfo.SCREEN_ORIENTATION_SENSOR_PORTRAIT : ActivityInfo.SCREEN_ORIENTATION_SENSOR_LANDSCAPE); }
    public void turn(final boolean portrait) { runOnUiThread(new Runnable() { @Override public void run() { apply(portrait); } }); } // called by the game
    private void hideBars() {
        getWindow().getDecorView().setSystemUiVisibility(View.SYSTEM_UI_FLAG_LAYOUT_STABLE | View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION | View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN
            | View.SYSTEM_UI_FLAG_HIDE_NAVIGATION | View.SYSTEM_UI_FLAG_FULLSCREEN | View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY);
    }
    @Override protected void onCreate(Bundle b) {
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        if (Build.VERSION.SDK_INT >= 28) { WindowManager.LayoutParams p = getWindow().getAttributes(); p.layoutInDisplayCutoutMode = WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_SHORT_EDGES; getWindow().setAttributes(p); }
        setVolumeControlStream(android.media.AudioManager.STREAM_MUSIC);
        hideBars();
        int c = savedChoice(); if (c == '1') apply(true); else if (c == '0') apply(false);
        super.onCreate(b);
    }
    @Override public void onWindowFocusChanged(boolean f) { super.onWindowFocusChanged(f); if (f) hideBars(); }
}
