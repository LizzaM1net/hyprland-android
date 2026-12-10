package ru.slujak.hyprlauncher;

import java.io.BufferedReader;
import java.io.InputStreamReader;
import java.util.concurrent.TimeUnit;

/**
 * Запуск glibc-сессии через su: nsprivate поднимает приватный mount-namespace,
 * rootfs-launch.sh останавливает графический стек Android, chroot-ает Hyprland
 * из Arch-rootfs и возвращает Android на выходе.
 */
public final class HyprlandStarter {

    public static final String ROOTFS = "/data/local/tmp/rootfs";
    public static final String SCRIPT = "/data/local/tmp/rootfs-launch.sh";
    public static final String BIN = ROOTFS + "/usr/bin/Hyprland";
    public static final String ACTION_START = "ru.slujak.hyprlauncher.START";

    private static final String[] SU = {
            "/system/bin/su", "/system/xbin/su", "/data/adb/ksu/bin/su", "su"
    };

    static final class Res {
        int code = -1;
        String out = "";
        String err = "";
        boolean ok() { return code == 0; }
    }

    private HyprlandStarter() {}

    public static Res su(String cmd, int timeoutSec) {
        Res r = new Res();
        for (String exe : SU) {
            try {
                Process p = Runtime.getRuntime().exec(new String[]{exe, "-c", cmd});
                final StringBuilder so = new StringBuilder(), se = new StringBuilder();
                Thread t1 = new Thread(new Runnable() {
                    @Override public void run() { read(p, so, false); }
                });
                Thread t2 = new Thread(new Runnable() {
                    @Override public void run() { read(p, se, true); }
                });
                t1.start();
                t2.start();
                if (!p.waitFor(timeoutSec, TimeUnit.SECONDS)) {
                    p.destroy();
                    r.err = "timeout " + timeoutSec + "s";
                    return r;
                }
                t1.join(1000);
                t2.join(1000);
                r.code = p.exitValue();
                r.out = so.toString();
                r.err = se.toString();
                return r;
            } catch (Exception e) {
                r.err = exe + ": " + String.valueOf(e).replace("java.io.IOException: ", "");
            }
        }
        return r;
    }

    public static Res start() {
        Res pre = su("[ -x " + BIN + " ] && echo ok || echo missing", 10);
        if (!pre.out.contains("ok")) {
            if (pre.err == null) pre.err = "";
            pre.err = "Hyprland не установлен: " + BIN + "\n" + pre.out + pre.err;
            return pre;
        }
        return su("setsid /data/local/tmp/nsprivate /system/bin/sh " + SCRIPT
                + " </dev/null >/data/local/tmp/hyprland-glibc-outer.log 2>&1 &", 10);
    }

    private static void read(Process p, StringBuilder sb, boolean err) {
        try (BufferedReader br = new BufferedReader(new InputStreamReader(
                err ? p.getErrorStream() : p.getInputStream()))) {
            char[] buf = new char[4096];
            int n;
            while ((n = br.read(buf)) > 0) sb.append(buf, 0, n);
        } catch (Exception ignored) {
        }
    }
}
