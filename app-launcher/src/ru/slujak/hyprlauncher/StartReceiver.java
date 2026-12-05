package ru.slujak.hyprlauncher;

import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;
import android.util.Log;

/**
 * Явный broadcast из пункта меню выключения (SystemUI). Процесс приложения
 * имеет грант su; SystemUI root не нужен.
 */
public class StartReceiver extends BroadcastReceiver {

    private static final String TAG = "HyprLauncher";

    @Override
    public void onReceive(Context context, Intent intent) {
        if (intent == null) return;
        if (intent.getAction() != null
                && !HyprlandStarter.ACTION_START.equals(intent.getAction())) {
            return;
        }

        final PendingResult pending = goAsync();
        new Thread(new Runnable() {
            @Override public void run() {
                try {
                    HyprlandStarter.Res r = HyprlandStarter.start();
                    Log.i(TAG, "start hyprland code=" + r.code
                            + (r.ok() ? "" : " err=" + r.err));
                } finally {
                    pending.finish();
                }
            }
        }, "hypr-start").start();
    }
}
