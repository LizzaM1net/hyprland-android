package io.github.libxposed.api;

import java.lang.reflect.Executable;
import java.util.List;

/** compile-only stub; provided by Vector at runtime. */
public interface XposedInterface {
    int API_101 = 101;
    int API_102 = 102;

    enum ExceptionMode { DEFAULT, PROTECTIVE, PASSTHROUGH }

    interface Chain {
        Executable getExecutable();
        Object getThisObject();
        List<Object> getArgs();
        Object getArg(int index);
        Object proceed() throws Throwable;
    }

    interface Hooker {
        Object intercept(Chain chain) throws Throwable;
    }

    interface HookHandle {
        void unhook();
    }

    interface HookBuilder {
        HookBuilder setPriority(int priority);
        HookBuilder setExceptionMode(ExceptionMode mode);
        HookHandle intercept(Hooker hooker);
    }

    default HookBuilder hook(Executable origin) {
        throw new AssertionError("stub");
    }

    default void log(int priority, String tag, String msg) {}

    default void log(int priority, String tag, String msg, Throwable tr) {}
}
