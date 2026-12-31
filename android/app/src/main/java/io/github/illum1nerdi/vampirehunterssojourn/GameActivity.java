package io.github.illum1nerdi.vampirehunterssojourn;

import android.content.pm.ApplicationInfo;

import org.libsdl.app.SDLActivity;

/** SDL's activity, which runs the game in src/main.c. */
public class GameActivity extends SDLActivity {
    /** For tests, in a debug build: am start ... --es args "--no-crt" */
    @Override
    protected String[] getArguments() {
        boolean debug = (getApplicationInfo().flags & ApplicationInfo.FLAG_DEBUGGABLE) != 0;
        String args = debug ? getIntent().getStringExtra("args") : null;
        return args == null || args.isEmpty() ? new String[0] : args.split(" ");
    }

    @Override
    protected void onDestroy() {
        super.onDestroy();
        /* The game's memory would live on, and a new start would find the old game in it. */
        if (isFinishing()) System.exit(0);
    }
}
