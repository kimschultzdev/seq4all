/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Kim Schultz (@kimschultz.jpg, kimschultz.com.br)
 * MidiPort: seq4all as a MIDI device that other apps can open. Android starts it when one does. */
package br.com.kimschultz.seq4all;

import android.media.midi.MidiDeviceService;
import android.media.midi.MidiReceiver;
import java.io.IOException;

public final class MidiPort extends MidiDeviceService {
    private static volatile MidiPort me;
    static final MidiReceiver OUT = new MidiReceiver() {
        @Override public void onSend(byte[] data, int offset, int count, long timestamp) throws IOException {
            MidiPort p = me;
            MidiReceiver[] to = p == null ? null : p.getOutputPortReceivers();
            if (to != null && to.length > 0) to[0].send(data, offset, count, timestamp);      /* without a listener it goes nowhere */
        }
    };
    @Override public void onCreate() { super.onCreate(); me = this; }
    @Override public void onDestroy() { me = null; super.onDestroy(); }
    @Override public MidiReceiver[] onGetInputPortReceivers() { return new MidiReceiver[0]; }
}
