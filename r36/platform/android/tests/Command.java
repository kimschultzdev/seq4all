/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Kim Schultz (@kimschultz.jpg, kimschultz.com.br)
 * Command: adb shell am broadcast -n .../.Command --es do clear|dump|keys|listen|list [--es hex "90 24 64"] */
package br.com.kimschultz.seq4all.testsynth;

import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;
import android.media.midi.*;
import android.os.Handler;
import android.os.Looper;
import java.io.File;
import java.io.FileWriter;
import java.io.IOException;

public final class Command extends BroadcastReceiver {
    private static MidiDevice open;
    @Override public void onReceive(Context c, Intent i) {
        String what = i.getStringExtra("do");
        try {
            if ("clear".equals(what)) synchronized (Synth.LOG) { Synth.LOG.setLength(0); }
            if ("dump".equals(what)) try (FileWriter w = new FileWriter(new File(c.getExternalFilesDir(null), "log.txt"))) { synchronized (Synth.LOG) { w.write(Synth.LOG.toString()); } }
            if ("keys".equals(what)) {
                String[] h = i.getStringExtra("hex").split(" ");
                byte[] b = new byte[h.length];
                for (int k = 0; k < b.length; k++) b[k] = (byte) Integer.parseInt(h[k], 16);
                MidiReceiver[] to = Synth.me == null ? null : Synth.me.getOutputPortReceivers();
                if (to == null) throw new IOException("nobody has opened the test synth");
                to[0].send(b, 0, b.length);
            }
            MidiManager m = (MidiManager) c.getApplicationContext().getSystemService(Context.MIDI_SERVICE);
            StringBuilder all = new StringBuilder();
            for (MidiDeviceInfo d : m.getDevices()) {
                String name = d.getProperties().getString(MidiDeviceInfo.PROPERTY_PRODUCT);
                all.append(name).append(" in ").append(d.getInputPortCount()).append(" out ").append(d.getOutputPortCount()).append("; ");
                if ("listen".equals(what) && "seq4all".equals(name))
                    m.openDevice(d, x -> { open = x; x.openOutputPort(0).connect(new Synth.Recorder("listener")); }, new Handler(Looper.getMainLooper()));
            }
            setResult(0, "ok " + what + " | " + all, null);
        } catch (Exception e) { setResult(1, e.toString(), null); }
    }
}
