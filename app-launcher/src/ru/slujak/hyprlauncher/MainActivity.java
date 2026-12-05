package ru.slujak.hyprlauncher;

import android.app.Activity;
import android.app.AlertDialog;
import android.graphics.Color;
import android.graphics.Typeface;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.view.Gravity;
import android.view.View;
import android.view.ViewGroup;
import android.widget.Button;
import android.widget.CheckBox;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.TextView;
import android.widget.Toast;

import java.io.BufferedReader;
import java.io.InputStreamReader;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;
import java.util.concurrent.TimeUnit;

/**
 * Лаунчер «режима Hyprland»: запускает /data/local/tmp/hypr/hyprland.sh через root (KernelSU).
 * Скрипт останавливает графический стек Android и отдаёт дисплей Hyprland'у; вместе с zygote
 * гаснет и это приложение — это нормально, скрипт от него не зависит (setsid).
 * Сборка без Gradle: aapt2 + javac + d8 + apksigner (см. build.sh).
 */
public class MainActivity extends Activity {

    private static final String R = "/data/local/tmp/hypr";

    private final ExecutorService io = Executors.newSingleThreadExecutor();
    private final Handler ui = new Handler(Looper.getMainLooper());

    private TextView statusView, feedback;
    private CheckBox cbTimeout, cbPointer, cbNoTakeover;
    private Button bStart, bLog, bRestore;
    private volatile boolean pollEnabled;

    /** Результат команды через su. */
    static class Res {
        int code = -1;
        String out = "", err = "";
        boolean ok() { return code == 0; }
    }

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        buildUi();
    }

    @Override
    protected void onResume() {
        super.onResume();
        pollEnabled = true;
        pollStatus();
    }

    @Override
    protected void onPause() {
        pollEnabled = false;
        super.onPause();
    }

    // ---------------- UI ----------------

    private int dp(int v) {
        return Math.round(v * getResources().getDisplayMetrics().density);
    }

    private TextView text(String s, float sp, boolean bold, boolean mono, int color) {
        TextView t = new TextView(this);
        t.setText(s);
        t.setTextSize(sp);
        t.setTypeface(mono ? Typeface.MONOSPACE : (bold ? Typeface.DEFAULT_BOLD : Typeface.DEFAULT));
        t.setTextColor(color);
        return t;
    }

    private Button button(String s) {
        Button b = new Button(this);
        b.setText(s);
        b.setAllCaps(false);
        return b;
    }

    private void buildUi() {
        LinearLayout root = new LinearLayout(this);
        root.setOrientation(LinearLayout.VERTICAL);
        root.setPadding(dp(20), dp(24), dp(20), dp(20));
        root.setBackgroundColor(Color.parseColor("#FF10101A"));

        LinearLayout.LayoutParams wide = new LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
        LinearLayout.LayoutParams gapAfter = new LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
        gapAfter.setMargins(0, 0, 0, dp(10));

        root.addView(text("Hyprland", 26, true, false, Color.WHITE), gapAfter);
        root.addView(text("Прямой вывод композитора на панель (без Android UI).\n"
                + "После запуска интерфейс Android погаснет вместе с этим приложением — скрипт работает "
                + "автономно. Выход: громкость-вниз 5 с (keywatch) или кнопка ниже.", 13, false, false,
                Color.parseColor("#FF9AA0B5")), gapAfter);

        statusView = text("проверка…", 14, false, true, Color.WHITE);
        root.addView(statusView, gapAfter);

        cbTimeout = new CheckBox(this);
        cbTimeout.setText("Аварийный выход через 60 с (HYPR_TIMEOUT)");
        cbTimeout.setTextColor(Color.WHITE);
        root.addView(cbTimeout, gapAfter);

        cbPointer = new CheckBox(this);
        cbPointer.setText("Тач двигает курсор (AQUAMARINE_TOUCH_AS_POINTER)");
        cbPointer.setChecked(true);
        cbPointer.setTextColor(Color.WHITE);
        root.addView(cbPointer, gapAfter);

        cbNoTakeover = new CheckBox(this);
        cbNoTakeover.setText("Тест: не захватывать дисплей (HYPR_NO_TAKEOVER)");
        cbNoTakeover.setTextColor(Color.WHITE);
        root.addView(cbNoTakeover, wide);
        root.addView(verticalSpace(dp(8)), gapAfter);

        bStart = button("Запустить Hyprland");
        bStart.setOnClickListener(new View.OnClickListener() {
            @Override public void onClick(View v) { start(); }
        });
        root.addView(bStart, gapAfter);

        bLog = button("Показать лог");
        bLog.setOnClickListener(new View.OnClickListener() {
            @Override public void onClick(View v) { showLog(); }
        });
        root.addView(bLog, gapAfter);

        bRestore = button("Вернуть Android (restore.sh)");
        bRestore.setOnClickListener(new View.OnClickListener() {
            @Override public void onClick(View v) { runCmd("sh " + R + "/restore.sh", "restore.sh выполнен"); }
        });
        root.addView(bRestore, wide);
        root.addView(verticalSpace(dp(12)), gapAfter);

        feedback = text("", 12, false, true, Color.parseColor("#FF8BE08B"));
        root.addView(feedback, wide);

        ScrollView sc = new ScrollView(this);
        sc.addView(root);
        setContentView(sc);
    }

    private View verticalSpace(int h) {
        View v = new View(this);
        v.setLayoutParams(new ViewGroup.LayoutParams(1, h));
        return v;
    }

    private void setStatus(String hypr, String sf) {
        boolean hyprUp = "running".equals(hypr);
        boolean sfUp = "running".equals(sf);
        String s = "Hyprland: " + (hyprUp ? "работает" : "не запущен")
                + "\nAndroid UI: " + (sfUp ? "работает" : "остановлен" + (hyprUp ? " (дисплей у Hyprland)" : " (!)"));
        statusView.setText(s);
        statusView.setTextColor(hyprUp ? Color.parseColor("#FF8BE08B") : Color.WHITE);
        if (!hyprUp && !sfUp) {
            statusView.append("\nСтек Android не поднят и Hyprland нет — нажмите «Вернуть Android».");
            statusView.setTextColor(Color.parseColor("#FFFFB86C"));
        }
    }

    // ---------------- su ----------------

    private static String stripAnsi(String s) {
        return s.replaceAll("\u001B\\[[0-9;]*[A-Za-z]", "");
    }

    /** su -c <cmd> с таймаутом; stdout/stderr читаются потоками, чтобы не упереться в буферы. */
    private Res su(String cmd, int timeoutSec) {
        final Res r = new Res();
        // KernelSU может не подкладывать su в PATH процесса приложения — пробуем явные пути
        String[] candidates = {"/system/bin/su", "/system/xbin/su", "/data/adb/ksu/bin/su", "su"};
        for (String exe : candidates) {
            try {
                Process p = Runtime.getRuntime().exec(new String[]{exe, "-c", cmd});
                final StringBuilder so = new StringBuilder(), se = new StringBuilder();
                Thread t1 = new Thread(new Runnable() {
                    @Override public void run() { read(p, so); }
                });
                Thread t2 = new Thread(new Runnable() {
                    @Override public void run() { readErr(p, se); }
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
                // su отработал (или ответила оболочка) — дальше не ищем
                return r;
            } catch (Exception e) {
                r.err = exe + ": " + String.valueOf(e).replace("java.io.IOException: ", "");
                // пробуем следующий путь
            }
        }
        return r;
    }

    private static void read(Process p, StringBuilder sb) {
        try (BufferedReader br = new BufferedReader(new InputStreamReader(p.getInputStream()))) {
            char[] buf = new char[4096];
            int n;
            while ((n = br.read(buf)) > 0) sb.append(buf, 0, n);
        } catch (Exception ignored) {
        }
    }

    private static void readErr(Process p, StringBuilder sb) {
        try (BufferedReader br = new BufferedReader(new InputStreamReader(p.getErrorStream()))) {
            char[] buf = new char[4096];
            int n;
            while ((n = br.read(buf)) > 0) sb.append(buf, 0, n);
        } catch (Exception ignored) {
        }
    }

    private void say(final String s) {
        ui.post(new Runnable() {
            @Override public void run() { feedback.setText(s); }
        });
    }

    private void busy(boolean b) {
        bStart.setEnabled(!b);
        bLog.setEnabled(!b);
        bRestore.setEnabled(!b);
    }

    // ---------------- действия ----------------

    private void pollStatus() {
        if (!pollEnabled) return;
        io.execute(new Runnable() {
            @Override public void run() {
                final Res r = su("pgrep -x Hyprland >/dev/null 2>&1 && echo running || echo stopped; echo $(getprop init.svc.surfaceflinger)", 10);
                ui.post(new Runnable() {
                    @Override public void run() {
                        if (r.ok() && pollEnabled) {
                            String[] lines = r.out.trim().split("\n");
                            String hypr = lines.length > 0 ? lines[0].trim() : "?";
                            String sf = lines.length > 1 ? lines[1].trim() : "?";
                            setStatus(hypr, sf);
                        } else if (pollEnabled) {
                            statusView.setText("Нет root-доступа: " + (r.err.isEmpty() ? "su не ответил" : r.err.split("\n")[0])
                                    + "\nВыдай приложению root в KernelSU.");
                            statusView.setTextColor(Color.parseColor("#FFFF6B6B"));
                        }
                    }
                });
                if (pollEnabled) ui.postDelayed(new Runnable() {
                    @Override public void run() { pollStatus(); }
                }, 2000);
            }
        });
    }

    private void start() {
        busy(true);
        io.execute(new Runnable() {
            @Override public void run() {
                Res pre = su("[ -x " + R + "/bin/Hyprland ] && echo ok || echo missing", 10);
                if (!pre.out.contains("ok")) {
                    say("Hyprland не установлен: " + R + "/bin/Hyprland\n" + pre.out + pre.err);
                    ui.post(new Runnable() {
                        @Override public void run() { busy(false); }
                    });
                    return;
                }
                StringBuilder env = new StringBuilder("env");
                if (cbTimeout.isChecked()) env.append(" HYPR_TIMEOUT=60");
                if (!cbPointer.isChecked()) env.append(" AQUAMARINE_TOUCH_AS_POINTER=0");
                if (cbNoTakeover.isChecked()) env.append(" HYPR_NO_TAKEOVER=1");

                Res r = su(env + " setsid sh " + R + "/hyprland.sh </dev/null >/dev/null 2>&1 &", 10);
                say("Скрипт запущен" + (r.ok() ? "" : " (su вернул " + r.code + ": " + stripAnsi(r.err).trim()) + ")"
                        + "\nЕсли захвачен дисплей — приложение сейчас закроется вместе с Android UI. Это нормально.");
                // немного подождать и обновить статус
                try { Thread.sleep(3000); } catch (InterruptedException ignored) { }
                ui.post(new Runnable() {
                    @Override public void run() { busy(false); }
                });
                if (pollEnabled) pollStatus();
            }
        });
    }

    private void runCmd(final String cmd, final String okMsg) {
        busy(true);
        io.execute(new Runnable() {
            @Override public void run() {
                Res r = su(cmd, 20);
                say(okMsg + (r.ok() ? "" : "\ncode=" + r.code + "\n" + stripAnsi((r.out + "\n" + r.err).trim())));
                try { Thread.sleep(2500); } catch (InterruptedException ignored) { }
                ui.post(new Runnable() {
                    @Override public void run() { busy(false); }
                });
                if (pollEnabled) pollStatus();
            }
        });
    }

    private void showLog() {
        busy(true);
        io.execute(new Runnable() {
            @Override public void run() {
                final Res r = su("tail -n 150 " + R + "/hyprland.log", 20);
                ui.post(new Runnable() {
                    @Override public void run() {
                        busy(false);
                        String body = r.out.isEmpty() ? (r.err.isEmpty() ? "лог пуст" : r.err) : stripAnsi(r.out);
                        ScrollView sc = new ScrollView(MainActivity.this);
                        TextView t = text(body, 11, false, true, Color.parseColor("#FFD7DCE6"));
                        t.setTextIsSelectable(true);
                        sc.addView(t);
                        new AlertDialog.Builder(MainActivity.this)
                                .setTitle("hyprland.log (хвост)")
                                .setView(sc)
                                .setPositiveButton("Закрыть", null)
                                .show();
                    }
                });
            }
        });
    }
}
