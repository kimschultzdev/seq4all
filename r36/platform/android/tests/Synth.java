/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Kim Schultz (@kimschultz.jpg, kimschultz.com.br)
 * Synth: a MIDI device for the tests. It notes every message with the time it came and the time
 * its sender put on it, and can play keys to who listens. */
package br.com.kimschultz.seq4all.testsynth;

import android.media.midi.MidiDeviceService;
import android.media.midi.MidiReceiver;

public final class Synth extends MidiDeviceService {
    static volatile Synth me;
    static final StringBuilder LOG = new StringBuilder();
    static final class Recorder extends MidiReceiver {
        final String who;
        Recorder(String who) { this.who = who; }
        @Override public void onSend(byte[] b, int from, int n, long time) {
            long now = System.nanoTime() / 1000;
            synchronized (LOG) {
                LOG.append(who).append(' ').append(now).append(' ').append(time / 1000);
                for (int i = 0; i < n; i++) LOG.append(String.format(" %02X", b[from + i]));
                LOG.append('\n');
            }
        }
    }
    @Override public void onCreate() { super.onCreate(); me = this; }
    @Override public void onDestroy() { me = null; super.onDestroy(); }
    @Override public MidiReceiver[] onGetInputPortReceivers() { return new MidiReceiver[] { new Recorder("synth") }; }
}
