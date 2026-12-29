/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Kim Schultz (@kimschultz.jpg, kimschultz.com.br)
 * Midi: Android's MIDI service for midi_android.c. Outputs are what is plugged in (USB, then Bluetooth devices that are
 * already open, then other apps' ports), and last OTHER APPS: seq4all's own port (MidiPort), which a synth app can open. */
package br.com.kimschultz.seq4all;

import android.content.Context;
import android.content.pm.PackageManager;
import android.media.midi.MidiDevice;
import android.media.midi.MidiDeviceInfo;
import android.media.midi.MidiInputPort;
import android.media.midi.MidiManager;
import android.media.midi.MidiOutputPort;
import android.media.midi.MidiReceiver;
import android.os.Build;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.util.Log;
import java.io.Closeable;
import java.io.IOException;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.Collection;
import java.util.HashMap;
import java.util.HashSet;
import java.util.Iterator;
import java.util.List;
import java.util.Map;
import java.util.Set;

final class Midi {
    private static final String TAG = "seq4all";
    static final String OWN = "OTHER APPS";

    private static final class Port {
        final MidiDeviceInfo info; final int number; final String name;
        Port(MidiDeviceInfo info, int number, String name) { this.info = info; this.number = number; this.name = name; }
        boolean same(Port p) { return p != null && (info == null ? p.info == null : p.info != null && info.getId() == p.info.getId()) && number == p.number; }
    }
    private static MidiManager manager;
    private static Handler main;
    private static volatile int changes;
    static volatile boolean front = true;               /* what comes in while the app is away is not played later */
    private static List<Port> outs = new ArrayList<>(), ins = new ArrayList<>();
    private static Port out, in;                        /* wanted */
    private static final Map<Integer, MidiDevice> devices = new HashMap<>();
    private static final Set<Integer> asked = new HashSet<>();
    private static volatile MidiReceiver sender;        /* open */
    private static MidiOutputPort source;
    private static final byte[] message = new byte[3];

    private static native void received(byte[] data, int offset, int count);
    private static final MidiReceiver RECEIVER = new MidiReceiver() {
        @Override public synchronized void onSend(byte[] data, int offset, int count, long timestamp) {
            if (front) received(data, offset, count);
        }
    };

    static synchronized void start(Context c) {
        if (manager != null || !c.getPackageManager().hasSystemFeature(PackageManager.FEATURE_MIDI)) return;
        main = new Handler(Looper.getMainLooper());
        manager = (MidiManager) c.getApplicationContext().getSystemService(Context.MIDI_SERVICE);
        if (manager == null) return;
        MidiManager.DeviceCallback watch = new MidiManager.DeviceCallback() {
            @Override public void onDeviceAdded(MidiDeviceInfo d) { changes++; }
            @Override public void onDeviceRemoved(MidiDeviceInfo d) { gone(d); changes++; }
        };
        if (Build.VERSION.SDK_INT >= 33) manager.registerDeviceCallback(MidiManager.TRANSPORT_MIDI_BYTE_STREAM, c.getMainExecutor(), watch);
        else manager.registerDeviceCallback(watch, main);
    }
    private static synchronized void gone(MidiDeviceInfo d) {
        if (out != null && out.info != null && out.info.getId() == d.getId()) { closeOut(); out = null; }
        if (in != null && in.info.getId() == d.getId()) { closeIn(); in = null; }
        tidy();
    }
    static int changes() { return changes; }

    /* ---- what there is ---- */
    static synchronized String[] list(boolean output) {
        List<Port> l = new ArrayList<>();
        if (manager != null) {
            Collection<MidiDeviceInfo> all = Build.VERSION.SDK_INT >= 33
                ? manager.getDevicesForTransport(MidiManager.TRANSPORT_MIDI_BYTE_STREAM) : Arrays.asList(manager.getDevices());
            for (int type : new int[] { MidiDeviceInfo.TYPE_USB, MidiDeviceInfo.TYPE_BLUETOOTH, MidiDeviceInfo.TYPE_VIRTUAL })
                for (MidiDeviceInfo d : all) if (d.getType() == type) add(l, d, output);
            if (output) l.add(new Port(null, 0, OWN));
        }
        if (output) outs = l; else ins = l;
        String[] names = new String[l.size()];
        for (int i = 0; i < names.length; i++) names[i] = l.get(i).name;
        return names;
    }
    private static void add(List<Port> l, MidiDeviceInfo d, boolean output) {
        Bundle p = d.getProperties();
        String name = p.getString(MidiDeviceInfo.PROPERTY_NAME), product = p.getString(MidiDeviceInfo.PROPERTY_PRODUCT);
        if (d.getType() == MidiDeviceInfo.TYPE_VIRTUAL && "Kim Schultz".equals(p.getString(MidiDeviceInfo.PROPERTY_MANUFACTURER)) && "seq4all".equals(product)) return;
        if (name == null || name.isEmpty()) name = product;
        if (name == null || name.isEmpty()) name = "MIDI";
        int kind = output ? MidiDeviceInfo.PortInfo.TYPE_INPUT : MidiDeviceInfo.PortInfo.TYPE_OUTPUT;      /* their input is our output */
        int n = output ? d.getInputPortCount() : d.getOutputPortCount();
        for (MidiDeviceInfo.PortInfo i : d.getPorts())
            if (i.getType() == kind) l.add(new Port(d, i.getPortNumber(), (n > 1 ? name + " " + (i.getPortNumber() + 1) : name).toUpperCase(java.util.Locale.ROOT)));
    }

    /* ---- open: the answer comes later, on the main thread. Android opens a device only once at a time, so an output and
       an input of the same synth share it ---- */
    static synchronized void open(boolean output, int index) {
        List<Port> l = output ? outs : ins;
        Port p = index >= 0 && index < l.size() ? l.get(index) : null;
        if (p != null && p.same(output ? out : in) && (output ? sender != null : source != null)) {        /* it is open: not a gap in the notes */
            if (output) out = p; else in = p;
            return;
        }
        if (output) { closeOut(); out = p; } else { closeIn(); in = p; }
        tidy();
        if (p == null || manager == null) return;
        if (p.info == null) sender = MidiPort.OUT;
        else if (devices.containsKey(p.info.getId())) connect();
        else ask(p.info, 3);
    }
    private static void ask(MidiDeviceInfo info, int tries) {
        if (!asked.add(info.getId())) return;           /* the answer is on its way */
        try {
            manager.openDevice(info, d -> opened(info, d, tries), main);
        } catch (RuntimeException e) { asked.remove(info.getId()); Log.w(TAG, "midi: open", e); }
    }
    private static synchronized void opened(MidiDeviceInfo info, MidiDevice d, int tries) {
        asked.remove(info.getId());
        if (d == null) {
            Log.w(TAG, "midi: a device does not open, tries left " + (tries - 1));
            if (tries > 1) main.postDelayed(() -> { synchronized (Midi.class) { if (wanted(info.getId())) ask(info, tries - 1); } }, 700);
            return;
        }
        devices.put(info.getId(), d);
        connect();
        tidy();                                         /* another was chosen in the meantime */
    }
    private static boolean wanted(int id) { return out != null && out.info != null && out.info.getId() == id || in != null && in.info.getId() == id; }
    private static void connect() {
        MidiDevice d = out == null || out.info == null || sender != null ? null : devices.get(out.info.getId());
        if (d != null) {
            sender = d.openInputPort(out.number);
            Log.i(TAG, "midi out " + (sender != null ? "open: " : "is used by another app: ") + out.name);
        }
        d = in == null || source != null ? null : devices.get(in.info.getId());
        if (d != null && (source = d.openOutputPort(in.number)) != null) {
            source.connect(RECEIVER);
            Log.i(TAG, "midi in open: " + in.name);
        }
    }
    private static void tidy() {
        for (Iterator<Map.Entry<Integer, MidiDevice>> i = devices.entrySet().iterator(); i.hasNext(); ) {
            Map.Entry<Integer, MidiDevice> e = i.next();
            if (!wanted(e.getKey())) { close(e.getValue()); i.remove(); }
        }
    }
    private static void closeOut() {
        if (sender instanceof MidiInputPort) close((MidiInputPort) sender);
        sender = null;
    }
    private static void closeIn() {
        if (source != null) { source.disconnect(RECEIVER); close(source); }
        source = null;
    }
    private static void close(Closeable c) { try { c.close(); } catch (IOException e) { Log.w(TAG, "midi: close", e); } }

    /* (the open output + 1) << 8 | (the open input + 1) */
    static synchronized int state() {
        int o = 0, i = 0;
        if (sender != null) for (int k = 0; k < outs.size(); k++) if (outs.get(k).same(out)) o = k + 1;
        if (source != null) for (int k = 0; k < ins.size(); k++) if (ins.get(k).same(in)) i = k + 1;
        return o << 8 | i;
    }

    /* the timing thread, or the main one with the same lock held */
    static void send(int m, int n) {
        MidiReceiver s = sender;
        if (s == null) return;
        message[0] = (byte) m;
        message[1] = (byte) (m >> 8);
        message[2] = (byte) (m >> 16);
        try { s.send(message, 0, n, System.nanoTime()); } catch (IOException e) { Log.w(TAG, "midi: send " + e.getMessage()); }
    }
}
