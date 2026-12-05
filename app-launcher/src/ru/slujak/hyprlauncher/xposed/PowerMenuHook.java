package ru.slujak.hyprlauncher.xposed;

import android.util.Log;

import java.lang.reflect.Method;

import io.github.libxposed.api.XposedInterface;
import io.github.libxposed.api.XposedModule;
import io.github.libxposed.api.XposedModuleInterface;

/**
 * Vector libxposed entry: пункт Hyprland в стоковом меню выключения Pixel.
 */
public class PowerMenuHook extends XposedModule {

    private static final String SYSUI = "com.android.systemui";
    private static final String DIALOG =
            "com.android.systemui.globalactions.GlobalActionsDialogLite";

    private volatile boolean hooked;

    @Override
    public void onModuleLoaded(XposedModuleInterface.ModuleLoadedParam param) {
        Log.i(ActionInjector.TAG, "onModuleLoaded process=" + param.getProcessName());
        log(Log.INFO, ActionInjector.TAG, "onModuleLoaded process=" + param.getProcessName());
        tryHook(PowerMenuHook.class.getClassLoader());
        try {
            tryHook(Class.forName(DIALOG).getClassLoader());
        } catch (Throwable ignored) {
        }
    }

    @Override
    public void onPackageReady(XposedModuleInterface.PackageReadyParam param) {
        Log.i(ActionInjector.TAG, "onPackageReady pkg=" + param.getPackageName());
        log(Log.INFO, ActionInjector.TAG, "onPackageReady pkg=" + param.getPackageName());
        if (SYSUI.equals(param.getPackageName()) || !hooked) {
            tryHook(param.getClassLoader());
        }
    }

    private void tryHook(ClassLoader cl) {
        if (hooked || cl == null) return;
        try {
            Class<?> dialog = cl.loadClass(DIALOG);
            Method method = dialog.getDeclaredMethod("createActionItems");
            method.setAccessible(true);
            final ClassLoader targetLoader = dialog.getClassLoader();
            hook(method)
                    .setExceptionMode(XposedInterface.ExceptionMode.PROTECTIVE)
                    .intercept(new XposedInterface.Hooker() {
                        @Override
                        public Object intercept(XposedInterface.Chain chain) throws Throwable {
                            Object result = chain.proceed();
                            try {
                                ActionInjector.inject(chain.getThisObject(), targetLoader);
                            } catch (Throwable t) {
                                Log.e(ActionInjector.TAG, "inject failed", t);
                            }
                            return result;
                        }
                    });
            hooked = true;
            Log.i(ActionInjector.TAG, "hooked createActionItems via " + cl);
            log(Log.INFO, ActionInjector.TAG, "hooked createActionItems");
        } catch (ClassNotFoundException e) {
            // not this loader
        } catch (Throwable t) {
            Log.e(ActionInjector.TAG, "hook failed via " + cl, t);
            log(Log.ERROR, ActionInjector.TAG, "hook failed", t);
        }
    }
}
