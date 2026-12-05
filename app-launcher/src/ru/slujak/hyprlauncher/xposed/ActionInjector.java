package ru.slujak.hyprlauncher.xposed;

import android.content.Context;
import android.content.Intent;
import android.graphics.drawable.Drawable;
import android.util.Log;
import android.view.View;
import android.view.ViewGroup;
import android.widget.ImageView;
import android.widget.TextView;

import java.lang.reflect.Field;
import java.lang.reflect.InvocationHandler;
import java.lang.reflect.Method;
import java.lang.reflect.Proxy;
import java.util.List;

import ru.slujak.hyprlauncher.HyprlandStarter;

/** Adds a Hyprland row to SystemUI GlobalActionsDialogLite.mItems. */
final class ActionInjector {

    static final String TAG = "HyprlandPowerMenu";
    private static final String ACTION =
            "com.android.systemui.globalactions.GlobalActionsDialogLite$Action";
    private static final String LABEL = "Hyprland";

    private ActionInjector() {}

    @SuppressWarnings("unchecked")
    static void inject(Object dialog, ClassLoader cl) {
        List<Object> items = (List<Object>) field(dialog, "mItems");
        if (items == null) {
            Log.w(TAG, "mItems is null");
            return;
        }
        for (Object item : items) {
            if (item != null && Proxy.isProxyClass(item.getClass())
                    && Proxy.getInvocationHandler(item) instanceof HyprAction) {
                return;
            }
        }
        Object template = pickTemplate(items);
        if (template == null) {
            Log.w(TAG, "no template action, items=" + items.size());
            return;
        }
        Class<?> actionIface;
        try {
            actionIface = cl.loadClass(ACTION);
        } catch (ClassNotFoundException e) {
            Log.e(TAG, "Action interface missing", e);
            return;
        }
        Object action = Proxy.newProxyInstance(cl, new Class[]{actionIface},
                new HyprAction(dialog, template));
        int insertAt = insertIndex(items);
        items.add(insertAt, action);
        rebalance(dialog, items);
        Log.i(TAG, "added Hyprland action at " + insertAt + ", items=" + items.size());
    }

    private static Object pickTemplate(List<Object> items) {
        Object fallback = null;
        for (Object item : items) {
            if (item == null) continue;
            String n = item.getClass().getName();
            if (n.contains("Emergency") || n.contains("Silent")) continue;
            if (n.contains("Restart") || n.contains("ShutDown") || n.contains("Screenshot")
                    || n.contains("LockDown") || n.contains("LockAction")) {
                return item;
            }
            fallback = item;
        }
        return fallback;
    }

    private static int insertIndex(List<Object> items) {
        for (int i = 0; i < items.size(); i++) {
            Object item = items.get(i);
            if (item != null && item.getClass().getName().contains("Restart")) {
                return i + 1;
            }
        }
        return items.size();
    }

    @SuppressWarnings("unchecked")
    private static void rebalance(Object dialog, List<Object> items) {
        int max = maxShown(dialog);
        if (items.size() <= max) return;
        List<Object> overflow = (List<Object>) field(dialog, "mOverflowItems");
        if (overflow == null) return;
        while (items.size() > max) {
            overflow.add(0, items.remove(items.size() - 1));
        }
    }

    private static int maxShown(Object dialog) {
        try {
            Context ctx = (Context) field(dialog, "mContext");
            int rows = ident(ctx, "power_menu_lite_max_rows");
            int cols = ident(ctx, "power_menu_lite_max_columns");
            if (rows > 0 && cols > 0) return rows * cols;
        } catch (Throwable ignored) {
        }
        return 8;
    }

    private static int ident(Context ctx, String name) {
        int id = ctx.getResources().getIdentifier(name, "integer", ctx.getPackageName());
        return id != 0 ? ctx.getResources().getInteger(id) : 0;
    }

    static Object field(Object obj, String name) {
        for (Class<?> c = obj.getClass(); c != null; c = c.getSuperclass()) {
            try {
                Field f = c.getDeclaredField(name);
                f.setAccessible(true);
                return f.get(obj);
            } catch (NoSuchFieldException ignored) {
            } catch (Throwable t) {
                Log.w(TAG, "field " + name, t);
                return null;
            }
        }
        Log.w(TAG, "no field " + name + " on " + obj.getClass().getName());
        return null;
    }

    static Object call(Object obj, String name, Object... args) {
        Class<?>[] types = new Class<?>[args.length];
        for (int i = 0; i < args.length; i++) {
            types[i] = args[i] == null ? Object.class : args[i].getClass();
        }
        for (Class<?> c = obj.getClass(); c != null; c = c.getSuperclass()) {
            for (Method m : c.getDeclaredMethods()) {
                if (!m.getName().equals(name) || m.getParameterTypes().length != args.length) {
                    continue;
                }
                try {
                    m.setAccessible(true);
                    return m.invoke(obj, args);
                } catch (Throwable t) {
                    Log.w(TAG, "call " + name, t);
                }
            }
        }
        throw new RuntimeException("no method " + name);
    }

    private static final class HyprAction implements InvocationHandler {
        private final Object dialog;
        private final Object template;
        private Drawable icon;

        HyprAction(Object dialog, Object template) {
            this.dialog = dialog;
            this.template = template;
        }

        @Override
        public Object invoke(Object proxy, Method method, Object[] args) {
            String name = method.getName();
            if ("create".equals(name)) return createView(args);
            if ("getIcon".equals(name)) {
                return iconOf(args != null && args.length > 0 ? (Context) args[0] : context());
            }
            if ("getMessage".equals(name)) return LABEL;
            if ("getMessageResId".equals(name)) return 0;
            if ("isEnabled".equals(name) || "shouldShow".equals(name)
                    || "showBeforeProvisioning".equals(name)
                    || "showDuringKeyguard".equals(name)) {
                return true;
            }
            if ("onPress".equals(name)) {
                startHyprland();
                return null;
            }
            if ("toString".equals(name)) return "HyprlandAction";
            if ("hashCode".equals(name)) return System.identityHashCode(proxy);
            if ("equals".equals(name)) return proxy == args[0];
            Class<?> rt = method.getReturnType();
            if (rt == boolean.class) return false;
            if (rt == int.class) return 0;
            return null;
        }

        private View createView(Object[] args) {
            View v = (View) call(template, "create", args);
            Context ctx = args != null && args.length > 0 ? (Context) args[0] : context();
            TextView tv = findText(v);
            if (tv != null) tv.setText(LABEL);
            ImageView iv = findImage(v);
            Drawable d = iconOf(ctx);
            if (iv != null && d != null) {
                iv.setImageTintList(null);
                iv.setColorFilter(null);
                iv.setImageDrawable(d);
            }
            return v;
        }

        private Drawable iconOf(Context ctx) {
            if (icon != null) return icon;
            if (ctx == null) ctx = context();
            if (ctx == null) return null;
            try {
                Context ours = ctx.createPackageContext("ru.slujak.hyprlauncher",
                        Context.CONTEXT_IGNORE_SECURITY);
                int id = ours.getResources().getIdentifier("ic_hyprland", "drawable",
                        "ru.slujak.hyprlauncher");
                if (id != 0) {
                    icon = ours.getDrawable(id);
                    if (icon != null) icon = icon.mutate();
                    return icon;
                }
            } catch (Throwable t) {
                Log.w(TAG, "module icon", t);
            }
            try {
                icon = (Drawable) call(template, "getIcon", ctx);
            } catch (Throwable ignored) {
            }
            return icon;
        }

        private Context context() {
            try {
                return (Context) field(dialog, "mContext");
            } catch (Throwable t) {
                return null;
            }
        }

        private void startHyprland() {
            Context ctx = context();
            if (ctx == null) return;
            try {
                Intent i = new Intent(HyprlandStarter.ACTION_START);
                i.setClassName("ru.slujak.hyprlauncher",
                        "ru.slujak.hyprlauncher.StartReceiver");
                i.addFlags(Intent.FLAG_INCLUDE_STOPPED_PACKAGES | Intent.FLAG_RECEIVER_FOREGROUND);
                ctx.sendBroadcast(i);
                Log.i(TAG, "broadcast START");
            } catch (Throwable t) {
                Log.e(TAG, "broadcast failed", t);
            }
        }
    }

    private static TextView findText(View v) {
        if (v == null) return null;
        View byId = v.findViewById(android.R.id.message);
        if (byId instanceof TextView) return (TextView) byId;
        if (v instanceof TextView) return (TextView) v;
        if (v instanceof ViewGroup) {
            ViewGroup g = (ViewGroup) v;
            for (int i = 0; i < g.getChildCount(); i++) {
                TextView t = findText(g.getChildAt(i));
                if (t != null) return t;
            }
        }
        return null;
    }

    private static ImageView findImage(View v) {
        if (v == null) return null;
        View byId = v.findViewById(android.R.id.icon);
        if (byId instanceof ImageView) return (ImageView) byId;
        if (v instanceof ImageView) return (ImageView) v;
        if (v instanceof ViewGroup) {
            ViewGroup g = (ViewGroup) v;
            for (int i = 0; i < g.getChildCount(); i++) {
                ImageView im = findImage(g.getChildAt(i));
                if (im != null) return im;
            }
        }
        return null;
    }
}
