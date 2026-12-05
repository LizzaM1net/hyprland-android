package ru.slujak.hyprlauncher;

import java.io.BufferedReader;
import java.io.InputStreamReader;
import java.util.concurrent.TimeUnit;

/**
 * Запуск hyprland.sh через su. Скрипт сам делает setsid-отвязку и захват дисплея.
 */
public final class HyprlandStarter {

    public static final String PREFIX = "/data/local/tmp/hypr";
    public static final String SCRIPT = PREFIX + "/hyprland.sh";
    public static final String BIN = PREFIX + "/bin/Hyprland";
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
        return su("setsid sh " + SCRIPT + " </dev/null >/dev/null 2>&1 &", 10);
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
