/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Kim Schultz (@kimschultz.jpg, kimschultz.com.br)
 * Seq4all: the Android side. It says where the files go, keeps the picture out from under a camera hole, and starts MIDI.
 * Everything else is the same program as elsewhere. */
package br.com.kimschultz.seq4all;

import android.os.Build;
import android.os.Bundle;
import android.view.DisplayCutout;
import java.io.File;
import org.libsdl.app.SDLActivity;

public final class Seq4all extends SDLActivity {
    @Override protected void onCreate(Bundle state) {
        Midi.start(this);
        super.onCreate(state);
        if (Build.VERSION.SDK_INT >= 28 && mLayout != null)
            mLayout.setOnApplyWindowInsetsListener((v, insets) -> {
                DisplayCutout c = insets.getDisplayCutout();
                if (c == null) v.setPadding(0, 0, 0, 0);
                else v.setPadding(c.getSafeInsetLeft(), c.getSafeInsetTop(), c.getSafeInsetRight(), c.getSafeInsetBottom());
                return insets;
            });
    }
    @Override protected void onResume() { Midi.front = true; super.onResume(); }
    @Override protected void onPause() { Midi.front = false; super.onPause(); }
    /* The program's variables live as long as the process, so a new start gets a new process. Only when Android makes the
       window anew (another font, another theme) main() runs again in this one. SDL would then finish the new window along
       with the old: its thread calls finish() at the end. */
    private volatile boolean anew;
    @Override protected void onDestroy() {
        boolean over = isFinishing();
        anew = !over;
        super.onDestroy();                              /* waits until the program has saved and ended */
        if (over) Runtime.getRuntime().exit(0);
    }
    @Override public void finish() { if (!anew) super.finish(); }

    Class<?> midiClass() { return Midi.class; }

    /* SDL calls this on the program's own thread, just before main() */
    @Override protected String[] getArguments() {
        File home = getExternalFilesDir(null);          /* reachable from a computer over USB */
        if (home == null) home = getFilesDir();
        nativeSetenv("S4A_DATA", home.getAbsolutePath());
        nativeSetenv("S4A_HANDHELD", "1");
        return new String[0];
    }
}
